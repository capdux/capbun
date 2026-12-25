// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests.rs | Eco: decouple

pub struct ScopeId { raw: u32 }
pub struct SymbolId { raw: u32 }
pub struct FnId { raw: u32 }
pub struct StmtId { raw: u32 }
pub struct FileId { raw: u32 }
pub struct ClassId { raw: u32 }
pub struct FunctionKey { raw: u32 }

pub enum FnKind: u8 { Function, Arrow, Method }
pub enum ScopeSlot: u8 { This, Arguments, NewTarget, ClassSlot }
pub enum ArgumentsObject: u8 { None, Mapped, Unmapped }
pub enum BindingForm: u8 { Local, Parameter, Import, Function }

pub union(enum) BindingRef {
    Symbol: SymbolId,
    Slot: SlotBinding,
}

pub struct SlotBinding {
    scope: ScopeId,
    slot: ScopeSlot,
}

pub struct FieldStorage {
    scope: ScopeId,
    field: u32,
}

pub union(enum) Storage {
    Local: void,
    Field: FieldStorage,
    Variable: u32,
    Instance: u32,
}

pub struct Placement {
    storage: Storage,
    has_local: bool,
    is_immutable: bool,
    is_shared: bool,
}

pub union(enum) Capture {
    Value: BindingRef,
    Environment: ScopeId,
}

pub struct ClassRef {
    file: FileId,
    cls: ClassId,
}

pub const COPIED: Placement = Placement{
    storage: .Local,
    has_local: true,
    is_immutable: true,
    is_shared: true,
};

pub fn firstField(scope: ScopeId, is_immutable: bool): Placement {
    return Placement{
        storage: Storage{ .Field = FieldStorage{ scope: scope, field: 0 } },
        has_local: is_immutable,
        is_immutable: is_immutable,
        is_shared: true,
    };
}

pub fn isField(storage: Storage): bool {
    switch (storage) {
        .Field => return true,
        .Local, .Variable, .Instance => return false,
    }
}

pub struct NamedSymbol {
    name: []const u8,
    symbol: SymbolId,
    placement: Placement,
    form: BindingForm,
}

pub struct NamedFunction {
    name: []const u8,
    fn_id: FnId,
    kind: FnKind,
    top_scope: ScopeId,
    key: FunctionKey,
    arguments_obj: ArgumentsObject,
}

pub struct Probe {
    file: FileId,
    file_scope_id: ScopeId,
    symbols: []const NamedSymbol,
    functions: []const NamedFunction,
    class_scopes: []const ScopeId,
    captures_list: []const Capture,

    fn symbol(name: []const u8): SymbolId? {
        for (entry of _.symbols) {
            if (std.mem.eql(u8, entry.name, name)) return entry.symbol;
        }
        return null;
    }

    fn binding(name: []const u8): BindingRef? {
        if (sym := _.symbol(name)) {
            return BindingRef{ .Symbol = sym };
        }
        return null;
    }

    fn formOf(name: []const u8): BindingForm? {
        for (entry of _.symbols) {
            if (std.mem.eql(u8, entry.name, name)) return entry.form;
        }
        return null;
    }

    fn placementOf(name: []const u8): Placement? {
        for (entry of _.symbols) {
            if (std.mem.eql(u8, entry.name, name)) return entry.placement;
        }
        return null;
    }

    fn functionNamed(name: []const u8): FnId? {
        for (entry of _.functions) {
            if (std.mem.eql(u8, entry.name, name)) return entry.fn_id;
        }
        return null;
    }

    fn onlyFunction(kind: FnKind): FnId? {
        let found: FnId? = null;
        for (entry of _.functions) {
            if (entry.kind == kind) {
                if (found != null) return null;
                found = entry.fn_id;
            }
        }
        return found;
    }

    fn arrow(): FnId? {
        return _.onlyFunction(.Arrow);
    }

    fn topScope(fn_id: FnId): ScopeId? {
        for (entry of _.functions) {
            if (entry.fn_id.raw == fn_id.raw) return entry.top_scope;
        }
        return null;
    }

    fn topOf(name: []const u8): ScopeId? {
        if (fn_id := _.functionNamed(name)) {
            return _.topScope(fn_id);
        }
        return null;
    }

    fn fileScope(): ScopeId {
        return _.file_scope_id;
    }

    fn slot(fn_id: FnId, slot_kind: ScopeSlot): BindingRef? {
        if (sc := _.topScope(fn_id)) {
            return BindingRef{ .Slot = SlotBinding{ scope: sc, slot: slot_kind } };
        }
        return null;
    }

    fn fileSlot(slot_kind: ScopeSlot): BindingRef {
        return BindingRef{ .Slot = SlotBinding{ scope: _.file_scope_id, slot: slot_kind } };
    }

    fn argumentsObject(fn_id: FnId): ArgumentsObject {
        for (entry of _.functions) {
            if (entry.fn_id.raw == fn_id.raw) return entry.arguments_obj;
        }
        return .None;
    }

    fn copyOf(name: []const u8): Capture? {
        if (b := _.binding(name)) {
            return Capture{ .Value = b };
        }
        return null;
    }

    fn classRef(cls_index: u32): ClassRef {
        return ClassRef{
            file: _.file,
            cls: ClassId{ raw: cls_index },
        };
    }

    fn classScope(cls_index: u32): ScopeId? {
        const idx = @as(usize, cls_index);
        if (idx >= _.class_scopes.len) return null;
        return _.class_scopes[idx];
    }

    fn classSlot(cls_index: u32): BindingRef? {
        if (sc := _.classScope(cls_index)) {
            return BindingRef{ .Slot = SlotBinding{ scope: sc, slot: .ClassSlot } };
        }
        return null;
    }
}
