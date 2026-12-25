// Source: bun-v1.5.0 src/aot/lower/scope/state.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_ssa from "../../ir/ssa.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const LocalVariable = ir_ssa.LocalVariable;
pub const Place = ir_ssa.Place;
pub const ValueId = ir_ids.ValueId;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const SCOPE_ID_NONE: ScopeId = 0xFFFF_FFFF;

pub enum DeadZone { Never, Uninitialized, Initialized, DecidedAtRunTime }
pub struct LocalBinding { variable: LocalVariable, dead_zone: DeadZone }
pub struct EnteredScope { scope: ScopeId, environment: LocalVariable? }
pub struct IdListSpan { start: u32, len: u32 }
pub struct SymbolSlot { symbol: SymbolId, binding: LocalBinding }

pub union(enum) BindingKey {
    Symbol: SymbolId,
    Slot: u64,
}

pub struct EnvironmentPutOff {
    scope: ScopeId,
    depth: usize,
    variable: LocalVariable,
    layout: LayoutId,
    fields: std.array_list.Managed(u32),
    values: std.array_list.Managed(ValueId),
    place: Place,
    list: IdListSpan,
    ~init() { _.fields.deinit(); _.values.deinit(); }
}

pub struct Locals {
    symbols: std.array_list.Managed(SymbolSlot?),
    symbol_count: usize,
    slots: std.AutoHashMap(u64, LocalBinding),

    static fn init(allocator: std.mem.Allocator): Locals {
        return Locals{
            symbols: std.array_list.Managed(SymbolSlot?).init(allocator),
            symbol_count: 0,
            slots: std.AutoHashMap(u64, LocalBinding).init(allocator),
        };
    }

    ~init() { _.symbols.deinit(); _.slots.deinit(); }

    fn place_of(symbol: SymbolId): usize {
        const mask = _.symbols.items.len - 1;
        let place = @as(usize, @intCast((symbol *% 0x9E37_79B1) >> 8)) & mask;
        while (entry := _.symbols.items[place]) {
            if (entry.symbol == symbol) break;
            place = (place + 1) & mask;
        }
        return place;
    }

    fn get(binding: BindingKey): LocalBinding? {
        return switch (binding) {
            .Symbol symbol => {
                if (_.symbols.items.len == 0) return null;
                if (entry := _.symbols.items[_.place_of(symbol)]) return entry.binding;
                return null;
            }
            .Slot slot_key => _.slots.get(slot_key),
        };
    }

    fn get_mut(*_, binding: BindingKey): (*LocalBinding)? {
        return switch (binding) {
            .Symbol symbol => {
                if (_.symbols.items.len == 0) return null;
                const place = _.place_of(symbol);
                if (_.symbols.items[place] != null) return &_.symbols.items[place].?.binding;
                return null;
            }
            .Slot slot_key => _.slots.getPtr(slot_key),
        };
    }

    fn insert(*_, binding: BindingKey, local: LocalBinding)! {
        const symbol = switch (binding) {
            .Symbol s => s,
            .Slot slot_key => { _.slots.put(slot_key, local)?; return; }
        };
        if ((_.symbol_count + 1) * 2 > _.symbols.items.len) _.grow()?;
        const place = _.place_of(symbol);
        if (_.symbols.items[place] == null) _.symbol_count += 1;
        _.symbols.items[place] = SymbolSlot{ symbol: symbol, binding: local };
    }

    fn grow(*_)! {
        const capacity = @max(_.symbols.items.len * 2, 8);
        let next = std.array_list.Managed(SymbolSlot?).init(_.symbols.allocator);
        errdefer next.deinit();
        next.appendNTimes(null, capacity)?;
        let smaller = move _.symbols;
        defer smaller.deinit();
        _.symbols = move next;
        for (entry_opt of smaller.items) {
            if (entry := entry_opt) _.symbols.items[_.place_of(entry.symbol)] = entry;
        }
    }
}

pub struct ScopeState {
    entered: std.array_list.Managed(EnteredScope),
    environments_put_off: std.array_list.Managed(EnvironmentPutOff),
    locals: Locals,
    entry_this: ValueId?,
    /// Values of `this` that hold an object: a parent constructor returned them, or they were checked.
    initialized_this: std.array_list.Managed(ValueId),
    allocated_instance: ValueId?,
    unpacked_captures: std.array_list.Managed(ValueId),
    created_functions: std.AutoHashMap(SymbolId, ValueId),

    static fn init(allocator: std.mem.Allocator): ScopeState {
        return ScopeState{
            entered: std.array_list.Managed(EnteredScope).init(allocator),
            environments_put_off: std.array_list.Managed(EnvironmentPutOff).init(allocator),
            locals: Locals.init(allocator),
            entry_this: null,
            initialized_this: std.array_list.Managed(ValueId).init(allocator),
            allocated_instance: null,
            unpacked_captures: std.array_list.Managed(ValueId).init(allocator),
            created_functions: std.AutoHashMap(SymbolId, ValueId).init(allocator),
        };
    }

    ~init() {
        _.entered.deinit();
        for (*env of _.environments_put_off.items) env.~init();
        _.environments_put_off.deinit();
        _.locals.~init();
        _.initialized_this.deinit();
        _.unpacked_captures.deinit();
        _.created_functions.deinit();
    }

    fn innermost_scope(): ScopeId {
        if (_.entered.items.len == 0) return SCOPE_ID_NONE;
        return _.entered.items[_.entered.items.len - 1].scope;
    }

    fn is_entered(scope: ScopeId): bool {
        for (entry of _.entered.items) if (entry.scope == scope) return true;
        return false;
    }

    fn find_environment(scope: ScopeId): LocalVariable? {
        let idx: usize = _.entered.items.len;
        while (idx > 0) {
            idx -= 1;
            if (_.entered.items[idx].scope == scope) return _.entered.items[idx].environment;
        }
        return null;
    }

    fn find_local(binding: BindingKey): LocalBinding? {
        return _.locals.get(binding);
    }

    fn end_dead_zone(*_, binding: BindingKey) {
        if (local := _.locals.get_mut(binding)) {
            if (local.dead_zone == .Uninitialized) local.dead_zone = .Initialized;
        }
    }
}
