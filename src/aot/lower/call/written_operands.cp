// Source: bun-v1.5.0 src/aot/lower/call/written_operands.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const Layout = ir_generated.Layout;
pub const LayoutFlags = ir_generated.LayoutFlags;
pub const LayoutKind = ir_generated.LayoutKind;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;

pub const Atom = u32;
pub const CallId = u32;
pub const ExprId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub struct MakerObjectFound {
    made: ExprId,
    names: std.array_list.Managed(Atom),
    static fn init(made: ExprId, allocator: std.mem.Allocator): MakerObjectFound {
        return MakerObjectFound{
            made: made,
            names: std.array_list.Managed(Atom).init(allocator),
        };
    }
    ~init() { _.names.deinit(); }
}

pub struct ParentAndMap {
    parent: ExprId,
    map: ExprId?,
}

pub struct NamedExprItem {
    name: Atom,
    expr: ExprId,
}

pub struct NamedExprList {
    items: std.array_list.Managed(NamedExprItem),
    static fn init(allocator: std.mem.Allocator): NamedExprList {
        return NamedExprList{
            items: std.array_list.Managed(NamedExprItem).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

pub struct ExprList {
    items: std.array_list.Managed(ExprId),
    static fn init(allocator: std.mem.Allocator): ExprList {
        return ExprList{
            items: std.array_list.Managed(ExprId).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

pub struct ExprPairList {
    pairs: std.array_list.Managed(ExprList),
    static fn init(allocator: std.mem.Allocator): ExprPairList {
        return ExprPairList{
            pairs: std.array_list.Managed(ExprList).init(allocator),
        };
    }
    ~init() {
        for (*pair of _.pairs.items) { pair.items.deinit(); }
        _.pairs.deinit();
    }
}

pub struct ConstructParam {
    symbol: SymbolId,
    name: Atom,
}

pub struct PropertyValueItem {
    key: PropertyKeyId,
    value: ValueId,
}

pub struct MemberKindItem {
    key: PropertyKeyId,
    is_field: bool,
}

pub enum TreeNodeKind {
    Stmt,
    Expr,
}

pub struct WalkNode {
    kind: TreeNodeKind,
    id: u32,
}

pub fn find_object_created_for_maker(
    allocator: std.mem.Allocator,
    file: auto,
    pattern: PatId,
    initializer: ExprId,
    behind: auto,
    mods: auto,
): (MakerObjectFound?)! {
    const hir = file.hir;
    const bound = file.bound;
    let made = file.skip_type_syntax(initializer);
    while (true) {
        switch (hir.exprAt(made).kind) {
            .Assign assign => {
                if (assign.op == null) {
                    made = file.skip_type_syntax(assign.value);
                    continue;
                }
                break;
            }
            else => break,
        }
    }
    const is_literal_below_null = mods.object.is_empty_without_prototype(hir, made);
    let creates_object = false;
    switch (hir.exprAt(made).kind) {
        .Call number => {
            if (b := find_locked_builtin(file, hir.callAt(number).callee, mods)) {
                creates_object = b == BuiltinId.ObjectCreate;
            }
        }
        else => {},
    }
    if (!is_literal_below_null && !creates_object) { return null; }
    switch (hir.patAt(pattern).kind) {
        .Ident => {},
        else => return null,
    }
    const symbol: SymbolId = switch (bound.initialized_binding(pattern)) {
        .Symbol sym => sym,
        else => return null,
    };
    const end = behind.start + behind.len;
    const list = file.get_or_create_stores_by_name_list(end);
    if (behind.start < list.looked_at_from) {
        const added = mods.make_id_list(behind.start, list.looked_at_from - behind.start);
        note_stores_by_name_in(
            allocator,
            file,
            added,
            *list.last_store_of,
            *list.kept_plain_below_null,
            *list.names_stored_on,
            mods,
        )?;
        list.looked_at_from = behind.start;
    }
    let is_below_null = is_literal_below_null;
    let brings_map = false;
    switch (hir.exprAt(made).kind) {
        .Call number => {
            if (pm := find_parent_and_written_map(file, hir.callAt(number), mods)) {
                const parent_inner = file.skip_type_syntax(pm.parent);
                is_below_null = switch (hir.exprAt(parent_inner).kind) {
                    .Null => true,
                    else => false,
                };
                brings_map = pm.map != null;
            } else {
                is_below_null = false;
                brings_map = false;
            }
        }
        else => {},
    }
    if (is_below_null && list.kept_plain_below_null.contains(symbol)) { return null; }
    let should_return = brings_map;
    if (!should_return) {
        if (last := list.last_store_of.get(symbol)) {
            if (last >= behind.start) { should_return = true; }
        }
    }
    if (!should_return) return null;
    let result = MakerObjectFound.init(made, allocator);
    if (existing_names := list.names_stored_on.get(symbol)) { result.names.appendSlice(existing_names.items)?; }
    return move result;
}

fn note_stores_by_name_in(
    allocator: std.mem.Allocator,
    file: auto,
    statements: auto,
    last_store_of: auto,
    kept_plain_below_null: auto,
    names_stored_on: auto,
    mods: auto,
)! {
    const hir = file.hir;
    const bound = file.bound;
    let pending = std.array_list.Managed(WalkNode).init(allocator);
    defer pending.deinit();
    let inside_functions = std.array_list.Managed(WalkNode).init(allocator);
    defer inside_functions.deinit();
    let place: u32 = statements.start;
    const stmt_ids = hir.ids(statements);
    for (statement of stmt_ids) {
        pending.append(WalkNode{ kind: .Stmt, id: statement })?;
        while (pending.items.len > 0) {
            const node = pending.pop().?;
            if (node.kind == .Expr) {
                const expression: ExprId = node.id;
                note_what_keeps_plain(file, expression, kept_plain_below_null, mods)?;
                switch (hir.exprAt(expression).kind) {
                    .Fn, .Class => {
                        mods.push_children(hir, node, *inside_functions)?;
                        continue;
                    }
                    .Assign assign => {
                        if (assign.op == null) {
                            const target = file.skip_type_syntax(assign.target);
                            switch (hir.exprAt(target).kind) {
                                .Dot dot => {
                                    if (!mods.is_private_name_at(hir, hir.name_pos(target))) {
                                        const holder = file.skip_type_syntax(dot.obj);
                                        if (hir.isIdent(holder)) {
                                            switch (bound.binding(holder)) {
                                                .Symbol symbol => {
                                                    const gop = last_store_of.getOrPut(symbol)?;
                                                    if (!gop.found_existing || place > gop.value_ptr.*) {
                                                        gop.value_ptr.* = place;
                                                    }
                                                    const names_ptr = names_stored_on.getOrCreate(symbol)?;
                                                    let exists = false;
                                                    for (n of names_ptr.items) {
                                                        if (n == dot.name) {
                                                            exists = true;
                                                            break;
                                                        }
                                                    }
                                                    if (!exists) { names_ptr.append(dot.name)?; }
                                                }
                                                else => {},
                                            }
                                        }
                                    }
                                }
                                else => {},
                            }
                        }
                    }
                    .Call => {
                        if (symbol := find_holder_of_written_definition(file, expression, mods)) {
                            const gop = last_store_of.getOrPut(symbol)?;
                            if (!gop.found_existing || place > gop.value_ptr.*) { gop.value_ptr.* = place; }
                            * = names_stored_on.getOrCreate(symbol)?;
                        }
                    }
                    else => {},
                }
            }
            mods.push_children(hir, node, *pending)?;
        }
        place += 1;
    }
    while (inside_functions.items.len > 0) {
        const node = inside_functions.pop().?;
        if (node.kind == .Expr) { note_what_keeps_plain(file, node.id, kept_plain_below_null, mods)?; }
        mods.push_children(hir, node, *inside_functions)?;
    }
}

fn lays_value_or_getter(file: auto, descriptor: ExprId, mods: auto): bool {
    if (written := mods.written_descriptor_read(file.hir, file.decisions(), descriptor)) {
        return switch (written.part) {
            .Data data => data.value != null,
            .Accessor acc => acc.getter != null && acc.setter == null,
        };
    }
    return false;
}

fn is_map_of_values_and_getters(file: auto, map: ExprId, mods: auto): bool {
    const hir = file.hir;
    const inner = file.skip_type_syntax(map);
    const entries = switch (hir.exprAt(inner).kind) {
        .Object props => props,
        else => return false,
    };
    if (entries.len == 0) return false;
    for (entry_id of entries) {
        const entry = hir.propAt(entry_id);
        if (entry.kind != .Init
            || entry.name_kind != .Identifier
            || mods.is_proto_setter(entry)
            || !lays_value_or_getter(file, entry.value, mods))
        { return false; }
    }
    return true;
}

/// The names and the descriptors of a map whose reading runs no code and refuses nothing.
fn find_entries_of_written_map(allocator: std.mem.Allocator, file: auto, map: ExprId, mods: auto): (NamedExprList?)! {
    const hir = file.hir;
    const inner = file.skip_type_syntax(map);
    const properties = switch (hir.exprAt(inner).kind) {
        .Object props => props,
        else => return null,
    };
    const members: [6]Atom = [
        mods.known.value,
        mods.known.get,
        mods.known.set,
        mods.known.enumerable,
        mods.known.configurable,
        mods.known.writable,
    ];
    for (member of members) {
        if (file.is_name_on_object_prototype(member)) { return null; }
    }
    let names = std.AutoHashMap(Atom, void).init(allocator);
    defer names.deinit();
    let entries = NamedExprList.init(allocator);
    for (entry_id of properties) {
        const entry = hir.propAt(entry_id);
        const name: Atom = switch (entry.key) {
            .Name n => n,
            else => return null,
        };
        const is_plain = entry.kind == .Init
            && entry.name_kind == .Identifier
            && !mods.is_proto_setter(entry);
        const gop = names.getOrPut(name)?;
        if (!is_plain || gop.found_existing) { return null; }
        const written_opt = mods.written_descriptor_read(hir, file.decisions(), entry.value);
        if (written_opt == null) return null;
        const written = written_opt.?;
        const desc_inner = file.skip_type_syntax(entry.value);
        const desc_members = switch (hir.exprAt(desc_inner).kind) {
            .Object props => props,
            else => return null,
        };
        let is_written = false;
        switch (written.part) {
            .Data => { is_written = true; }
            .Accessor acc => {
                const getter_ok = if (g := acc.getter) hir.isFn(file.skip_type_syntax(g)) else true;
                const setter_ok = if (s := acc.setter) hir.isFn(file.skip_type_syntax(s)) else true;
                is_written = getter_ok && setter_ok;
            }
        }
        if (!is_written) return null;
        let named_keys = std.AutoHashMap(u64, void).init(allocator);
        defer named_keys.deinit();
        for (m_id of desc_members) {
            const key_hash = mods.prop_key_hash(hir.propAt(m_id).key);
            const mgop = named_keys.getOrPut(key_hash)?;
            if (mgop.found_existing) return null;
        }
        entries.items.append(NamedExprItem{ name: name, expr: entry.value })?;
    }
    if (entries.items.items.len == 0) return null;
    return move entries;
}

fn find_parent_and_written_map(file: auto, site: auto, mods: auto): ParentAndMap? {
    if (parent := find_only_argument(file, site)) {
        return ParentAndMap{ parent: parent, map: null };
    }
    const args = file.hir.ids(site.args);
    if (args.len != 2) return null;
    const parent = args[0];
    const map = args[1];
    const is_spread = file.hir.isSpread(parent);
    if (!is_spread && is_map_of_values_and_getters(file, map, mods)) {
        return ParentAndMap{ parent: parent, map: map };
    }
    return null;
}

fn is_first_operand_of_written_definition(file: auto, literal: ExprId, mods: auto): bool {
    let cur = literal;
    while (true) {
        switch (file.bound.parent_of_expr(cur)) {
            .Expr parent => {
                if (op := file.hir.type_assertion_operand(parent)) {
                    if (op == cur) {
                        cur = parent;
                        continue;
                    }
                }
                if (defined_on := find_operand_that_written_definition_defines_on(file, parent, mods)) {
                    return defined_on == literal;
                }
                return false;
            }
            else => return false,
        }
    }
}

fn find_holder_of_written_definition(file: auto, expression: ExprId, mods: auto): SymbolId? {
    const holder_opt = find_operand_that_written_definition_defines_on(file, expression, mods);
    if (holder_opt == null) return null;
    const holder = holder_opt.?;
    if (!file.hir.isIdent(holder)) return null;
    return switch (file.bound.binding(holder)) {
        .Symbol sym => sym,
        else => null,
    };
}

fn find_operand_that_written_definition_defines_on(file: auto, expression: ExprId, mods: auto): ExprId? {
    const hir = file.hir;
    const number = switch (hir.exprAt(expression).kind) {
        .Call n => n,
        else => return null,
    };
    const call_node = hir.callAt(number);
    const operands = hir.ids(call_node.args);
    if (operands.len == 0) return null;
    const holder = file.skip_type_syntax(operands[0]);
    const locked_opt = find_locked_builtin(file, call_node.callee, mods);
    if (locked_opt == null) return null;
    const locked = locked_opt.?;
    let is_written = false;
    if (locked == BuiltinId.ObjectDefineProperty || locked == BuiltinId.ReflectDefineProperty) {
        if (operands.len != 3) return null;
        const key_inner = file.skip_type_syntax(operands[1]);
        const is_str = switch (hir.exprAt(key_inner).kind) {
            .String => true,
            else => false,
        };
        is_written = is_str && lays_value_or_getter(file, operands[2], mods);
    } else if (locked == BuiltinId.ObjectDefineProperties) {
        if (operands.len != 2) return null;
        is_written = is_map_of_values_and_getters(file, operands[1], mods);
    }
    if (is_written) return holder;
    return null;
}

fn note_what_keeps_plain(file: auto, expression: ExprId, kept_plain_below_null: auto, mods: auto)! {
    const hir = file.hir;
    const bound = file.bound;
    if (find_holder_of_written_definition(file, expression, mods) != null) { return; }
    let named_opt: ExprId? = null;
    switch (hir.exprAt(expression).kind) {
        .Assign assign => {
            const target = file.skip_type_syntax(assign.target);
            switch (hir.exprAt(target).kind) {
                .Index idx => { named_opt = idx.obj; }
                else => {},
            }
        }
        .Call number => {
            const call_node = hir.callAt(number);
            if (locked := find_locked_builtin(file, call_node.callee, mods)) {
                if (locked == BuiltinId.ObjectCreate
                    || locked == BuiltinId.ObjectDefineProperty
                    || locked == BuiltinId.ObjectDefineProperties
                    || locked == BuiltinId.ReflectDefineProperty)
                {
                    const args = hir.ids(call_node.args);
                    if (args.len > 0) { named_opt = args[0]; }
                }
            }
        }
        else => {},
    }
    if (named := named_opt) {
        const holder = file.skip_type_syntax(named);
        if (hir.isIdent(holder)) {
            switch (bound.binding(holder)) {
                .Symbol sym => {
                    kept_plain_below_null.put(sym, {})?;
                }
                else => {},
            }
        }
    }
}

pub fn find_locked_builtin(file: auto, callee: ExprId, mods: auto): BuiltinId? {
    const inner = file.skip_type_syntax(callee);
    if (resolved := file.builtins.of_pure_expr(inner)) {
        switch (resolved) {
            .Builtin path => {
                if (locked := path.locked_builtin()) { return mods.table.canonical_id(locked); }
                return null;
            }
            .DynamicGlobal, .Intrinsic => return null,
        }
    }
    return null;
}

/// The first three parameters of the function, which hold what its `arguments` hold.
fn find_parameters_applied_to_construct(file: auto, key: FunctionKey, site: auto, mods: auto): ([3]ConstructParam)? {
    const hir = file.hir;
    const bound = file.bound;
    const callee = file.skip_type_syntax(site.callee);
    const dot = switch (hir.exprAt(callee).kind) {
        .Dot d => d,
        else => return null,
    };
    if (dot.name != mods.known.apply || site.args.len != 2) { return null; }
    const locked = find_locked_builtin(file, dot.obj, mods);
    if (locked == null || locked.? != BuiltinId.ReflectConstruct) { return null; }
    const receiver = hir.id_at(site.args, 0);
    const list = file.skip_type_syntax(hir.id_at(site.args, 1));
    const source = switch (key) {
        .Source s => s,
        else => return null,
    };
    const owner = switch (bound.binding(list)) {
        .Arguments unit => switch (unit) {
            .Function fn_id => fn_id,
            else => return null,
        },
        else => return null,
    };
    const is_receiver_null = switch (hir.exprAt(receiver).kind) {
        .Null => true,
        else => false,
    };
    const is_plain = is_receiver_null
        && hir.isIdent(list)
        && bound.dynamic_lookup_scope_expr(list) == null
        && source.function == owner
        && !bound.function_has_direct_eval(owner);
    if (!is_plain) return null;
    let mention_count: usize = 0;
    const expr_len = hir.exprCount();
    let idx: u32 = 0;
    while (idx < expr_len) : (idx += 1) {
        if (hir.isIdent(idx) && bound.binding_eql(idx, list)) {
            if (idx != list) return null;
            mention_count += 1;
            if (mention_count > 1) return null;
        }
    }
    if (mention_count != 1) return null;
    let params: [3]ConstructParam = undefined;
    let p_idx: usize = 0;
    while (p_idx < 3) : (p_idx += 1) {
        const param_opt = file.find_parameter(owner, p_idx);
        if (param_opt == null) return null;
        const param = param_opt.?;
        const written_opt = hir.fnParamAt(owner, p_idx);
        if (written_opt == null) return null;
        const written = written_opt.?;
        if (bound.stores_to(param.symbol).len > 0 || written.default != null || written.is_rest()) { return null; }
        params[p_idx] = ConstructParam{ symbol: param.symbol, name: param.name };
    }
    return params;
}

/// The names and values of the data descriptor, each name once.
fn find_descriptor_passed_to_variable(allocator: std.mem.Allocator, file: auto, site: auto, mods: auto): (NamedExprList?)! {
    const hir = file.hir;
    const bound = file.bound;
    const callee = file.skip_type_syntax(site.callee);
    const arguments = hir.ids(site.args);
    if (arguments.len != 3) return null;
    if (!hir.isIdent(callee)) return null;
    const symbol: SymbolId = switch (bound.binding(callee)) {
        .Symbol sym => sym,
        else => return null,
    };
    const target = arguments[0];
    const key = arguments[1];
    const descriptor = arguments[2];
    if (hir.isSpread(target) || hir.isSpread(key)) return null;
    // The default of a copy of exports, once an import: a definition that Link follows would give every default to each.
    const key_inner = file.skip_type_syntax(key);
    const is_default = switch (hir.exprAt(key_inner).kind) {
        .String name => name == mods.known.default,
        else => false,
    };
    if (is_default) return null;
    const init_opt = bound.binding_initializer(hir, symbol);
    const initializer: ExprId = switch (init_opt) {
        .Expression expr => expr,
        else => return null,
    };
    if (bound.dynamic_lookup_scope_expr(callee) != null) return null;
    const locked = find_locked_builtin(file, initializer, mods);
    if (locked == null || locked.? != BuiltinId.ObjectDefineProperty) return null;
    const desc_inner = file.skip_type_syntax(descriptor);
    const properties = switch (hir.exprAt(desc_inner).kind) {
        .Object props => props,
        else => return null,
    };
    let members = NamedExprList.init(allocator);
    for (prop_id of properties) {
        const prop = hir.propAt(prop_id);
        if (prop.kind != .Init && prop.kind != .Shorthand) return null;
        const name: Atom = switch (prop.key) {
            .Name n => n,
            else => return null,
        };
        const bytes = file.queries.atom_bytes(name);
        const is_member = std.mem.eql(u8, bytes, "value")
            || std.mem.eql(u8, bytes, "writable")
            || std.mem.eql(u8, bytes, "enumerable")
            || std.mem.eql(u8, bytes, "configurable");
        if (!is_member) return null;
        for (existing of members.items.items) { if (existing.name == name) return null; }
        members.items.append(NamedExprItem{ name: name, expr: prop.value })?;
    }
    if (members.items.items.len == 0) return null;
    return move members;
}

fn is_replaced_builtin(replaced: []const u32, place: BuiltinId): bool {
    const target: u32 = @intFromEnum(place);
    let lo: usize = 0;
    let hi: usize = replaced.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (replaced[mid] == target) return true;
        if (replaced[mid] < target) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return false;
}

pub fn is_fixed_method(file: auto, method: BuiltinId, mods: auto): bool {
    const replaced = file.inputs.replaced_builtins;
    return mods.table.entry(method).mutability == .AlwaysLocked
        && !is_replaced_builtin(replaced, method)
        && !is_replaced_builtin(replaced, mods.table.canonical_id(method));
}

pub fn is_array_iterator_protocol_intact(file: auto, mods: auto): bool {
    return is_fixed_method(file, BuiltinId.ArrayPrototypeSymbolIterator, mods)
        && is_fixed_method(file, BuiltinId.ArrayIteratorPrototypeNext, mods);
}

pub fn is_loose_iteration_intact(file: auto, mods: auto): bool {
    return is_array_iterator_protocol_intact(file, mods)
        && is_fixed_method(file, BuiltinId.FunctionPrototypeCall, mods)
        && is_fixed_method(file, BuiltinId.FunctionPrototypeBind, mods);
}

fn find_array_literal(file: auto, list: ExprId): ExprId? {
    const hir = file.hir;
    let current = list;
    while (true) {
        switch (hir.exprAt(current).kind) {
            .Array => return current,
            .Satisfies sat => { current = sat.expr; }
            .AsConst operand => { current = operand; }
            .NonNull operand => { current = operand; }
            else => return null,
        }
    }
}

fn find_written_elements(allocator: std.mem.Allocator, file: auto, list: ExprId): (ExprList?)! {
    const hir = file.hir;
    const literal_opt = find_array_literal(file, list);
    if (literal_opt == null) return null;
    const elem_ids = switch (hir.exprAt(literal_opt.?).kind) {
        .Array elems => elems,
        else => return null,
    };
    let elements = ExprList.init(allocator);
    for (element of hir.ids(elem_ids)) {
        switch (hir.exprAt(element).kind) {
            .Missing, .Spread => return null,
            else => { elements.items.append(element)?; }
        }
    }
    return move elements;
}

fn find_written_pairs(allocator: std.mem.Allocator, file: auto, list: ExprId): (ExprPairList?)! {
    let outer_opt = find_written_elements(allocator, file, list)?;
    if (outer_opt == null) return null;
    let outer = move outer_opt.?;
    let pairs = ExprPairList.init(allocator);
    for (pair_expr of outer.items.items) {
        let pair_opt = find_written_elements(allocator, file, pair_expr)?;
        if (pair_opt == null) return null;
        let pair = move pair_opt.?;
        if (pair.items.items.len < 2) return null;
        pairs.pairs.append(move pair)?;
    }
    return move pairs;
}

pub fn find_only_argument(file: auto, site: auto): ExprId? {
    const arguments = file.hir.ids(site.args);
    if (arguments.len != 1) return null;
    const argument = arguments[0];
    if (file.hir.isSpread(argument)) return null;
    return argument;
}

fn is_made_of_constants(file: auto, list: ExprId): bool {
    if (literal := find_array_literal(file, list)) { return file.decisions().is_data_literal(literal); }
    return false;
}

fn emit_method_call(lowering: auto, method: BuiltinId, receiver: ValueId, arguments: []const ValueId, mods: auto): ValueId {
    const callee = lowering.emit_builtin_itself(method);
    return mods.emit_call(lowering, callee, receiver, arguments);
}

fn lower_rest_of_pair(lowering: auto, pair: []const ExprId) {
    if (pair.len <= 2) return;
    for (unread of pair[2..]) { lowering.lower_taken_value_for_effect(unread); }
}

fn lower_object_from_entries(allocator: std.mem.Allocator, lowering: auto, call: ExprId, site: auto, is_tail: bool, mods: auto): (ValueId?)! {
    const list_opt = find_only_argument(lowering.file, site);
    if (list_opt == null) return null;
    let pairs_opt = find_written_pairs(allocator, lowering.file, list_opt.?)?;
    if (pairs_opt == null) return null;
    let pairs = move pairs_opt.?;
    if (pairs.pairs.items.len == 0
        || !lowering.may_wait_with(pairs.pairs.items.len)
        || !is_array_iterator_protocol_intact(lowering.file, mods))
    { return null; }
    * = lowering.emit_locked_builtin(BuiltinId.ObjectFromEntries);
    let entries = std.array_list.Managed(mods.PropertyEntry).init(allocator);
    defer entries.deinit();
    for (pair of pairs.pairs.items) {
        const key = lowering.lower_computed_key(pair.items.items[0]);
        const value = lowering.lower_expression(pair.items.items[1]);
        lower_rest_of_pair(lowering, pair.items.items);
        entries.append(mods.make_property_entry(key, value))?;
    }
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    let names = std.array_list.Managed(MemberKindItem).init(allocator);
    defer names.deinit();
    for (entry of entries.items) {
        switch (entry.key) {
            .Constant key_id => {
                names.append(MemberKindItem{ key: key_id, is_field: true })?;
            }
            else => {},
        }
    }
    if (names.items.len == entries.items.len) {
        const layout = lowering.file.untyped_layout(names.items);
        let made_obj = lowering.begin_object(layout);
        for (entry of entries.items) { lowering.add_property(*made_obj, entry.key, entry.value, null); }
        const finished = mods.object.finish_object(lowering, made_obj);
        return lowering.claim_call_result(call, finished);
    }
    const made = lowering.builder.new_dictionary();
    const outer = lowering.builder.set_tail_position(is_tail);
    lowering.set_position(lowering.file.call_position(site));
    for (entry of entries.items) { lowering.emit_define_inside(made, entry.key, entry.value, BuiltinId.ObjectFromEntries); }
    lowering.builder.set_tail_position(outer);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return lowering.claim_call_result(call, made);
}

fn lower_definition_by_descriptors(lowering: auto, call: ExprId, site: auto, mods: auto): ValueId? {
    const hir = lowering.file.hir;
    const arguments = hir.ids(site.args);
    if (arguments.len != 2) return null;
    const target_expr = arguments[0];
    const descriptors = arguments[1];
    if (hir.isSpread(target_expr)) return null;
    const desc_call_id = switch (hir.exprAt(descriptors).kind) {
        .Call cid => cid,
        else => return null,
    };
    const description = hir.callAt(desc_call_id);
    const locked = find_locked_builtin(lowering.file, description.callee, mods);
    if (description.chain != .No || locked == null || locked.? != BuiltinId.ObjectGetOwnPropertyDescriptors) { return null; }
    const source_expr_opt = find_only_argument(lowering.file, description);
    if (source_expr_opt == null) return null;
    * = lowering.emit_locked_builtin(BuiltinId.ObjectDefineProperties);
    const target = lowering.lower_expression(target_expr);
    * = lowering.emit_locked_builtin(BuiltinId.ObjectGetOwnPropertyDescriptors);
    const source = lowering.lower_expression(source_expr_opt.?);
    lowering.set_position(lowering.file.call_position(description));
    const single_src: [1]ValueId = [ source ];
    const described = lowering.emit_builtin_call(BuiltinId.CompilerHelpersDescribeUnlessOrdinary, single_src[0..]);
    let written: [2]ValueId = [ target, described ];
    lowering.convert_arguments(call, written[0..]);
    lowering.set_position(lowering.file.call_position(site));
    const define_fn = lowering.emit_builtin_itself(BuiltinId.CompilerHelpersDefinePropertiesFrom);
    const callee = mods.make_callee_without_key(define_fn, null, lowering.file.find_callee_name(site.callee));
    const call_args: [3]ValueId = [ written[0], written[1], source ];
    const defined = mods.emit_call_of_values(lowering, callee, call_args[0..]);
    lowering.set_position(hir.exprAt(call).pos);
    return lowering.claim_call_result(call, defined);
}

/// `Object.defineProperties(object, { a: { value: 1 }, b: { get() { .. } } })`: the map is not made, and each property is defined by itself once every descriptor is evaluated.
fn lower_definitions_of_written_map(allocator: std.mem.Allocator, lowering: auto, call: ExprId, site: auto, mods: auto): (ValueId?)! {
    const hir = lowering.file.hir;
    const arguments = hir.ids(site.args);
    if (arguments.len != 2) return null;
    const target_expr = arguments[0];
    const map_expr = arguments[1];
    if (!is_object_made_here(lowering, target_expr)) return null;
    let entries_opt = find_entries_of_written_map(allocator, lowering.file, map_expr, mods)?;
    if (entries_opt == null) return null;
    let entries = move entries_opt.?;
    // The receiver of each definition is the built-in that an error names.
    const map_builtin = lowering.emit_locked_builtin(BuiltinId.ObjectDefineProperties);
    const target = lowering.lower_expression(target_expr);
    let definitions = std.array_list.Managed(mods.NamedBuilderItem).init(allocator);
    defer definitions.deinit();
    for (item of entries.items.items) {
        append_members_of_descriptor(allocator, lowering, item.name, item.expr, *definitions, mods)?;
    }
    lowering.set_position(lowering.file.call_position(site));
    const define = lowering.emit_builtin_itself(BuiltinId.ObjectDefineProperty);
    for (def of definitions.items) {
        const descriptor = mods.object.finish_object(lowering, def.builder);
        const name = lowering.file.intern_atom(def.name);
        const key = lowering.builder.string(name);
        const args: [3]ValueId = [ target, key, descriptor ];
        * = mods.emit_call(lowering, define, map_builtin, args[0..]);
    }
    lowering.set_position(hir.exprAt(call).pos);
    return lowering.claim_call_result(call, target);
}

/// A definition on any other holder, `C.prototype` or what is handed in, opens the classes that may be behind it. The call does not.
fn is_object_made_here(lowering: auto, holder: ExprId): bool {
    const hir = lowering.file.hir;
    const inner = lowering.file.skip_type_syntax(holder);
    switch (hir.exprAt(inner).kind) {
        .Object => return true,
        .This => {
            const source = switch (lowering.key) {
                .Source s => s,
                else => return false,
            };
            switch (hir.fnAt(source.function).kind) {
                .Constructor => return true,
                .Decl, .Expr => {
                    return lowering.file.inputs.modules.wrapped().of_callback(source.file, source.function) == null
                        && lowering.file.queries.constructor_function_shape(source) != null;
                }
                else => return false,
            }
        }
        else => return false,
    }
}

/// The values are evaluated here. The object is made where it is finished.
fn append_members_of_descriptor(
    allocator: std.mem.Allocator,
    lowering: auto,
    name: Atom,
    descriptor: ExprId,
    definitions: auto,
    mods: auto,
)! {
    const hir = lowering.file.hir;
    const inner = lowering.file.skip_type_syntax(descriptor);
    const properties = switch (hir.exprAt(inner).kind) {
        .Object props => props,
        else => unreachable,
    };
    let members = std.array_list.Managed(MemberKindItem).init(allocator);
    defer members.deinit();
    for (prop_id of properties) {
        const prop_name: Atom = switch (hir.propAt(prop_id).key) {
            .Name n => n,
            else => unreachable,
        };
        members.append(MemberKindItem{ key: lowering.file.name_key(prop_name), is_field: true })?;
    }
    const layout = lowering.file.untyped_layout(members.items);
    let literal = lowering.begin_object(layout);
    for (prop_id of properties) { lowering.lower_property_of_written_literal(*literal, prop_id); }
    definitions.append(mods.make_named_builder(name, literal))?;
}

pub fn try_lower_builtin_call_in_place(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    site: auto,
    is_tail: bool,
    mods: auto,
): (ValueId?)! {
    if (site.chain != .No) return null;
    if (locked := find_locked_builtin(lowering.file, site.callee, mods)) {
        switch (locked) {
            .ObjectFromEntries => return lower_object_from_entries(allocator, lowering, call, site, is_tail, mods),
            .ObjectDefineProperties => {
                if (v := lower_definition_by_descriptors(lowering, call, site, mods)) return v;
                return lower_definitions_of_written_map(allocator, lowering, call, site, mods);
            }
            .ArrayFrom => return lowering.lower_array_from(call, site, is_tail),
            .Object => return lower_empty_object(lowering, call, site, mods),
            .ObjectCreate => {
                if (v := lowering.lower_object_made_by_maker(call, site)) return v;
                if (v := lowering.lower_object_below_constructor(call, site)) return v;
                return lower_object_created_below(allocator, lowering, call, site, is_tail, mods);
            }
            .ObjectSetPrototypeOf => return lowering.lower_literal_below_prototype(call, site),
            .ObjectAssign => {
                if (v := lowering.lower_assignment_to_new_object(call, site, is_tail)) return v;
                return lowering.lower_assignment_of_literals(call, site, is_tail);
            }
            else => return null,
        }
    }
    if (v := lowering.lower_call_that_may_assign(call, site, is_tail)) return v;
    if (v := lower_construct_by_arguments(lowering, call, site, mods)) return v;
    if (v := lower_definition_through_variable(allocator, lowering, call, site, mods)?) return v;
    return lowering.try_lower_method_call(call, site, is_tail);
}

/// `Reflect.construct.apply(null, arguments)`, where the first argument may be the Error constructor.
fn lower_construct_by_arguments(lowering: auto, call: ExprId, site: auto, mods: auto): ValueId? {
    const params_opt = find_parameters_applied_to_construct(lowering.file, lowering.key, site, mods);
    if (params_opt == null) return null;
    const params = params_opt.?;
    const callee = lowering.lower_callee(site.callee, null, null);
    const target = lowering.get_symbol_binding(params[0].symbol, params[0].name);
    const list = lowering.get_symbol_binding(params[1].symbol, params[1].name);
    const new_target = lowering.get_symbol_binding(params[2].symbol, params[2].name);
    const result = lowering.builder.create_variable(null);
    const written = lowering.create_block();
    const done = lowering.create_block();
    lowering.guard_builtin(callee.function, BuiltinId.FunctionPrototypeApply, written);
    const error_ctor = lowering.emit_builtin_itself(BuiltinId.Error);
    const is_error = lowering.builder.strict_eq(target, error_ctor);
    lowering.emit_guard(is_error, written);
    const undef = lowering.builder.@"undefined"();
    const has_no_new_target = lowering.builder.strict_eq(new_target, undef);
    const passed = lowering.create_block();
    lowering.builder.branch(has_no_new_target, mods.edge_to(written), mods.edge_to(passed));
    lowering.continue_in(passed);
    lowering.set_position(lowering.file.call_position(site));
    const rc_args: [3]ValueId = [ target, list, new_target ];
    const made = lowering.emit_builtin_call(BuiltinId.ReflectConstruct, rc_args[0..]);
    lowering.builder.write_variable(result, made);
    lowering.jump(done);
    lowering.continue_in(written);
    const arguments = lowering.lower_arguments(site.args);
    const fallback = lowering.emit_call_expression(call, callee, arguments, false);
    lowering.builder.write_variable(result, fallback);
    lowering.jump(done);
    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// `define(object, key, { value: 1 })`, where the variable `define` is initialized with Object.defineProperty.
fn lower_definition_through_variable(allocator: std.mem.Allocator, lowering: auto, call: ExprId, site: auto, mods: auto): (ValueId?)! {
    let members_opt = find_descriptor_passed_to_variable(allocator, lowering.file, site, mods)?;
    if (members_opt == null) return null;
    let members = move members_opt.?;
    const hir = lowering.file.hir;
    const callee = lowering.lower_callee(site.callee, null, null);
    const target = lowering.lower_expression(hir.id_at(site.args, 0));
    const key = lowering.lower_expression(hir.id_at(site.args, 1));
    let values = std.array_list.Managed(PropertyValueItem).init(allocator);
    defer values.deinit();
    for (item of members.items.items) {
        const key_id = lowering.file.name_key(item.name);
        const prop_name = mods.make_constant_property_name(key_id);
        const val = lowering.lower_named_evaluation(item.expr, prop_name);
        values.append(PropertyValueItem{ key: key_id, value: val })?;
    }
    lowering.set_position(lowering.file.call_position(site));
    const result = lowering.builder.create_variable(null);
    const other = lowering.create_block();
    const done = lowering.create_block();
    lowering.guard_builtin(callee.function, BuiltinId.ObjectDefineProperty, other);
    const descriptor = emit_data_descriptor(allocator, lowering, values.items, mods)?;
    const define = lowering.emit_builtin_itself(BuiltinId.ObjectDefineProperty);
    const holder = lowering.emit_builtin_itself(BuiltinId.Object);
    const def_args: [3]ValueId = [ target, key, descriptor ];
    const defined = mods.emit_call(lowering, define, holder, def_args[0..]);
    lowering.builder.write_variable(result, defined);
    lowering.jump(done);
    lowering.continue_in(other);
    const descriptor_other = emit_data_descriptor(allocator, lowering, values.items, mods)?;
    const other_args: [3]ValueId = [ target, key, descriptor_other ];
    const returned = lowering.emit_call_expression_values(call, callee, other_args[0..], false);
    lowering.builder.write_variable(result, returned);
    lowering.jump(done);
    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

fn emit_data_descriptor(allocator: std.mem.Allocator, lowering: auto, values: []const PropertyValueItem, mods: auto): ValueId! {
    let members = std.array_list.Managed(MemberKindItem).init(allocator);
    defer members.deinit();
    for (item of values) {
        members.append(MemberKindItem{ key: item.key, is_field: true })?;
    }
    const layout = lowering.file.untyped_layout(members.items);
    let descriptor = lowering.begin_object(layout);
    for (item of values) {
        lowering.add_property(*descriptor, mods.make_constant_property_name(item.key), item.value, null);
    }
    return mods.object.finish_object(lowering, descriptor);
}

fn lower_object_created_below(allocator: std.mem.Allocator, lowering: auto, call: ExprId, site: auto, is_tail: bool, mods: auto): (ValueId?)! {
    if (lowering.object_created_for_maker == null || lowering.object_created_for_maker.? != call) { return null; }
    const pm_opt = find_parent_and_written_map(lowering.file, site, mods);
    if (pm_opt == null) return null;
    const pm = pm_opt.?;
    const number: CallId = switch (lowering.file.hir.exprAt(call).kind) {
        .Call n => n,
        else => return null,
    };
    const written = lowering.file.skip_type_syntax(pm.parent);
    const is_prototype_of_function = switch (lowering.file.hir.exprAt(written).kind) {
        .Dot dot => std.mem.eql(u8, lowering.file.queries.atom_bytes(dot.name), "prototype"),
        else => false,
    };
    if (is_prototype_of_function) return null;
    const is_below_null = switch (lowering.file.hir.exprAt(written).kind) {
        .Null => true,
        else => false,
    };
    * = lowering.lower_expression(site.callee);
    const parent = lowering.lower_expression(pm.parent);
    let map_val: ValueId? = null;
    if (m := pm.map) { map_val = lowering.lower_expression(m); }
    lowering.set_position(lowering.file.call_position(site));
    lowering.quote_if_next_fails(call);
    const layout: LayoutId = if (is_below_null)
        layout_of_record_below_null(allocator, lowering, call)?
    else
        layout_of_created_object(lowering, call, number);
    lowering.file.fragment.note_allocation(layout);
    let empty_vals: [0]ValueId = undefined;
    let empty_props: [0]PropertyKeyId = undefined;
    const head = lowering.builder.new_object(layout, empty_vals[0..0], null, empty_props[0..0]);
    const outer = lowering.builder.set_tail_position(is_tail);
    lowering.builder.set_literal_prototype(head, parent, true);
    lowering.builder.set_tail_position(outer);
    const made = lowering.builder.finish_object(head);
    if (m_val := map_val) {
        const dp_args: [2]ValueId = [ made, m_val ];
        * = lowering.emit_builtin_call(BuiltinId.ObjectDefineProperties, dp_args[0..]);
    }
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return lowering.claim_call_result(call, made);
}

pub fn lower_literal_below_null_for_maker(allocator: std.mem.Allocator, lowering: auto, literal: ExprId, mods: auto): (ValueId?)! {
    let layout: LayoutId = undefined;
    if (lowering.object_created_for_maker != null && lowering.object_created_for_maker.? == literal) {
        layout = layout_of_record_below_null(allocator, lowering, literal)?;
    } else if (is_first_operand_of_written_definition(lowering.file, literal, mods)) {
        let empty_members: [0]MemberKindItem = undefined;
        layout = lowering.file.layout_of_names_made_at(literal, empty_members[0..0]);
    } else { return null; }
    const null_val = lowering.builder.null();
    lowering.file.fragment.note_allocation(layout);
    let empty_vals: [0]ValueId = undefined;
    let empty_props: [0]PropertyKeyId = undefined;
    const head = lowering.builder.new_object(layout, empty_vals[0..0], null, empty_props[0..0]);
    lowering.builder.set_literal_prototype(head, null_val, true);
    return lowering.builder.finish_object(head);
}

fn layout_of_record_below_null(allocator: std.mem.Allocator, lowering: auto, call: ExprId): LayoutId! {
    let members = std.array_list.Managed(MemberKindItem).init(allocator);
    defer members.deinit();
    for (name of lowering.names_that_maker_stores_under.items) {
        members.append(MemberKindItem{ key: lowering.file.name_key(name), is_field: true })?;
    }
    lowering.names_that_maker_stores_under.clearRetainingCapacity();
    return lowering.file.layout_of_names_made_at(call, members.items);
}

fn layout_of_created_object(lowering: auto, call: ExprId, number: CallId): LayoutId {
    const layout = lowering.file.fragment.declare_layout(LayoutKey.makeCreatedObject(lowering.file.file, number));
    if (!lowering.file.fragment.is_layout_defined(layout)) {
        const definition = Layout{
            kind: LayoutKind.Instance,
            module: lowering.file.module_id(),
            position: lowering.file.hir.exprAt(call).pos,
            flags: LayoutFlags.IS_OF_CREATED_OBJECT,
        };
        lowering.file.fragment.define_layout(layout, definition);
    }
    return layout;
}

fn emit_empty_collection(lowering: auto, expression: ExprId, site: auto, constructor: BuiltinId): ValueId {
    lowering.set_position(lowering.file.construct_position(expression));
    const function = lowering.emit_locked_builtin(constructor);
    const name = lowering.file.find_callee_name(site.callee);
    let empty_args: [0]ValueId = undefined;
    return lowering.emit_construct_values(function, empty_args[0..0], name);
}

fn lower_map_of_entries(allocator: std.mem.Allocator, lowering: auto, expression: ExprId, site: auto, mods: auto): (ValueId?)! {
    const list_opt = find_only_argument(lowering.file, site);
    if (list_opt == null) return null;
    const list = list_opt.?;
    if (is_made_of_constants(lowering.file, list)
        || !is_fixed_method(lowering.file, BuiltinId.MapPrototypeSet, mods)
        || !is_array_iterator_protocol_intact(lowering.file, mods))
    { return null; }
    let pairs_opt = find_written_pairs(allocator, lowering.file, list)?;
    if (pairs_opt == null) return null;
    let pairs = move pairs_opt.?;
    const map_val = emit_empty_collection(lowering, expression, site, BuiltinId.Map);
    for (pair of pairs.pairs.items) {
        const key = lowering.lower_expression(pair.items.items[0]);
        const value = lowering.lower_expression(pair.items.items[1]);
        lower_rest_of_pair(lowering, pair.items.items);
        lowering.set_position(lowering.file.construct_position(expression));
        const set_args: [2]ValueId = [ key, value ];
        * = emit_method_call(lowering, BuiltinId.MapPrototypeSet, map_val, set_args[0..], mods);
    }
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    return lowering.claim_call_result(expression, map_val);
}

fn lower_set_of_values(allocator: std.mem.Allocator, lowering: auto, expression: ExprId, site: auto, mods: auto): (ValueId?)! {
    const list_opt = find_only_argument(lowering.file, site);
    if (list_opt == null) return null;
    const list = list_opt.?;
    if (is_made_of_constants(lowering.file, list)
        || !is_fixed_method(lowering.file, BuiltinId.SetPrototypeAdd, mods)
        || !is_array_iterator_protocol_intact(lowering.file, mods))
    { return null; }
    let elements_opt = find_written_elements(allocator, lowering.file, list)?;
    if (elements_opt == null) return null;
    let elements = move elements_opt.?;
    const set_val = emit_empty_collection(lowering, expression, site, BuiltinId.Set);
    for (element of elements.items.items) {
        const value = lowering.lower_expression(element);
        lowering.set_position(lowering.file.construct_position(expression));
        const add_args: [1]ValueId = [ value ];
        * = emit_method_call(lowering, BuiltinId.SetPrototypeAdd, set_val, add_args[0..], mods);
    }
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    return lowering.claim_call_result(expression, set_val);
}

pub fn try_lower_builtin_construct_in_place(
    allocator: std.mem.Allocator,
    lowering: auto,
    expression: ExprId,
    site: auto,
    mods: auto,
): (ValueId?)! {
    const locked_opt = find_locked_builtin(lowering.file, site.callee, mods);
    if (locked_opt == null) return null;
    switch (locked_opt.?) {
        .Map => return lower_map_of_entries(allocator, lowering, expression, site, mods),
        .Set => return lower_set_of_values(allocator, lowering, expression, site, mods),
        .Object => return lower_empty_object(lowering, expression, site, mods),
        .Array => return lower_empty_array(lowering, expression, site),
        else => return null,
    }
}

fn lower_empty_array(lowering: auto, expression: ExprId, site: auto): ValueId? {
    if (site.args.len != 0) return null;
    const contents = lowering.file.array_literal_contents(expression);
    const position = lowering.file.hir.exprAt(expression).pos;
    let empty_exprs: [0]ExprId = undefined;
    let empty_vals: [0]ValueId = undefined;
    const made = lowering.lower_elements(contents, empty_exprs[0..0], empty_vals[0..0], position);
    return lowering.claim_call_result(expression, made);
}

fn lower_empty_object(lowering: auto, expression: ExprId, site: auto, mods: auto): ValueId? {
    if (site.args.len != 0) return null;
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    let empty_members: [0]MemberKindItem = undefined;
    const layout = lowering.file.untyped_layout(empty_members[0..0]);
    const made = lowering.begin_object(layout);
    return mods.object.finish_object(lowering, made);
}
