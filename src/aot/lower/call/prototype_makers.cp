// Source: bun-v1.5.0 src/aot/lower/call/prototype_makers.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";
import written_operands from "./written_operands.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const ECMAMode = ir_generated.ECMAMode;
pub const Field = ir_generated.Field;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const FunctionSyntax = ir_generated.FunctionSyntax;
pub const Layout = ir_generated.Layout;
pub const LayoutFlags = ir_generated.LayoutFlags;
pub const LayoutKind = ir_generated.LayoutKind;
pub const LimitId = ir_generated.LimitId;
pub const OperandKind = ir_generated.OperandKind;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const CallId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const PropId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub const EXPR_NONE: ExprId = std.math.maxInt(u32);
pub const SCOPE_NONE: ScopeId = std.math.maxInt(u32);

pub struct Sym {
    file: FileId,
    id: SymbolId,
}

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct PrototypeMaker {
    prototype: ExprId,
    above: SymbolId?,
    names: std.array_list.Managed(Atom),
    is_always_initialized: bool,

    static fn init(allocator: std.mem.Allocator, prototype: ExprId, above: SymbolId?, is_always_initialized: bool): PrototypeMaker {
        return PrototypeMaker{
            prototype: prototype,
            above: above,
            names: std.array_list.Managed(Atom).init(allocator),
            is_always_initialized: is_always_initialized,
        };
    }

    ~init() {
        _.names.deinit();
    }

    fn containsName(name: Atom): bool {
        for (existing of _.names.items) {
            if (existing == name) return true;
        }
        return false;
    }

    fn addName(*_, name: Atom)! {
        _.names.append(name)?;
    }

    fn cloneNames(allocator: std.mem.Allocator): std.array_list.Managed(Atom)! {
        let out = std.array_list.Managed(Atom).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.names.items)?;
        return out;
    }
}

pub struct PrototypeMakers {
    of_variables: std.AutoHashMap(SymbolId, PrototypeMaker),
    variables_of_prototypes: std.AutoHashMap(ExprId, SymbolId),

    static fn init(allocator: std.mem.Allocator): PrototypeMakers {
        return PrototypeMakers{
            of_variables: std.AutoHashMap(SymbolId, PrototypeMaker).init(allocator),
            variables_of_prototypes: std.AutoHashMap(ExprId, SymbolId).init(allocator),
        };
    }

    ~init() {
        let it = _.of_variables.valueIterator();
        while (maker := it.next()) {
            maker.names.deinit();
        }
        _.of_variables.deinit();
        _.variables_of_prototypes.deinit();
    }

    fn containsVariable(variable: SymbolId): bool {
        return _.of_variables.contains(variable);
    }

    fn variableOfPrototype(literal: ExprId): SymbolId? {
        return _.variables_of_prototypes.get(literal);
    }

    fn removeVariable(*_, variable: SymbolId): bool {
        if (entry := _.of_variables.fetchRemove(variable)) {
            let removed = entry.value;
            * = _.variables_of_prototypes.remove(removed.prototype);
            removed.names.deinit();
            return true;
        }
        return false;
    }

    fn isEmpty(): bool {
        return _.of_variables.count() == 0;
    }
}

pub struct PrototypeOfFunction {
    function: FnId,
    owner: ExprId,
    is_held_in_variable: bool,
}

pub struct OwnerOfPrototype {
    owner: ExprId,
    function: FnId,
}

pub struct LiteralBelowVariable {
    literal: ExprId,
    variable: SymbolId,
}

pub struct PrototypeHeld {
    prototype: ExprId,
    above: SymbolId?,
}

pub struct PlainLiteralParent {
    parent: ExprId?,
}

pub struct NamedValue {
    name: u64,
    value: ValueId,
}

pub struct NamedValueList {
    items: std.array_list.Managed(NamedValue),
    parent: ValueId?,

    static fn init(allocator: std.mem.Allocator): NamedValueList {
        return NamedValueList{ items: std.array_list.Managed(NamedValue).init(allocator), parent: null };
    }

    ~init() {
        _.items.deinit();
    }
}

fn is_ascii_digit(byte: u8): bool {
    return byte >= '0' && byte <= '9';
}

pub fn find_function_held(file: auto, expression: ExprId, depth: u32): FnId? {
    const hir = file.hir;
    const bound = file.bound;
    const value = file.skip_type_syntax(expression);
    switch (hir.exprAt(value).kind) {
        .Fn func => return func,
        .Ident => {
            if (depth >= 4) return null;
            const variable_opt = find_variable_named(file, value);
            if (variable_opt == null) return null;
            const variable = variable_opt.?;
            if (!bound.is_stable_binding(variable)) return null;
            switch (bound.binding_initializer(hir, variable)) {
                .Function func => return func,
                .Expression init_val => return find_function_held(file, init_val, depth + 1),
                else => return null,
            }
        }
        .Binary bin => {
            if (bin.op == .Comma) return find_function_held(file, bin.right, depth);
            return null;
        }
        .Call number => {
            const call_node = hir.callAt(number);
            const callee = file.skip_type_syntax(call_node.callee);
            let factory: FnId = 0;
            switch (hir.exprAt(callee).kind) { .Fn f => factory = f, else => return null, }
            const fn_flags = hir.fnAt(factory).flags;
            if (fn_flags.isAsync() || fn_flags.isGenerator()) return null;
            let returns = bound.ids(bound.fnInfo(factory).returns);
            const first_ret = returns.next();
            const second_ret = returns.next();
            if (first_ret == null || second_ret != null) return null;
            const statement = first_ret.?;
            let returned: ExprId = EXPR_NONE;
            switch (hir.stmtAt(statement).kind) { .Return r => returned = r, else => return null, }
            if (returned == EXPR_NONE || depth >= 4) return null;
            return find_function_held(file, returned, depth + 1);
        }
        else => return null,
    }
}

pub fn find_owner_of_prototype(file: auto, expression: ExprId, known_prototype: Atom): OwnerOfPrototype? {
    const hir = file.hir;
    const value = file.skip_type_syntax(expression);
    switch (hir.exprAt(value).kind) { .Dot => {} else => return null, }
    const member_opt = hir.member_key(value);
    if (member_opt == null) return null;
    const member = member_opt.?;
    let name: Atom = 0;
    switch (member.key) { .Name n => name = n, else => return null, }
    const owner = file.skip_type_syntax(member.owner);
    if (name != known_prototype) return null;
    switch (hir.exprAt(owner).kind) { .Ident => {} else => return null, }
    const func_opt = find_function_held(file, owner, 0);
    if (func_opt == null) return null;
    return OwnerOfPrototype{ owner: owner, function: func_opt.? };
}

pub fn is_prototype_of_receiver(file: auto, user: FnId, expression: ExprId, mods: auto): bool {
    const hir = file.hir;
    const skipped = file.skip_type_syntax(expression);
    let number: CallId = 0;
    switch (hir.exprAt(skipped).kind) { .Call n => number = n, else => return false, }
    const site = hir.callAt(number);
    if (site.args.len() != 1 || site.chain != .No) return false;
    const receiver = file.skip_type_syntax(hir.id_at(site.args, 0));
    switch (hir.exprAt(receiver).kind) { .This => {} else => return false, }
    const fn_of_this = mods.aot_check.function_of_this(hir, receiver);
    if (fn_of_this == null || fn_of_this.? != user) return false;
    const locked = written_operands.find_locked_builtin(file, site.callee, mods);
    if (locked == null) return false;
    return locked.? == BuiltinId.ObjectGetPrototypeOf || locked.? == BuiltinId.ReflectGetPrototypeOf;
}

pub fn find_prototype_of_function(file: auto, user: FnId, call: ExprId, site: auto, known_prototype: Atom): PrototypeOfFunction? {
    const hir = file.hir;
    const bound = file.bound;
    if (file.is_checked()
        || site.args.len() != 1
        || site.chain != .No
        || is_evaluated_once(file, bound.fnInfo(user).scope))
    {
        return null;
    }
    if (stored := find_member_stored(file, call)) if (stored == known_prototype) return null;
    const parent = hir.id_at(site.args, 0);
    if (found := find_owner_of_prototype(file, parent, known_prototype)) {
        return PrototypeOfFunction{ function: found.function, owner: found.owner, is_held_in_variable: false };
    }
    const variable_opt = find_variable_named(file, parent);
    if (variable_opt == null) return null;
    const variable = variable_opt.?;
    if (!bound.is_stable_binding(variable)) return null;
    let init_val: ExprId = EXPR_NONE;
    switch (bound.binding_initializer(hir, variable)) { .Expression v => init_val = v, else => return null, }
    const found_opt = find_owner_of_prototype(file, init_val, known_prototype);
    if (found_opt == null) return null;
    const found = found_opt.?;
    const owner_var_opt = find_variable_named(file, found.owner);
    if (owner_var_opt == null) return null;
    const owner_variable = owner_var_opt.?;

    if (bound.symbol_scope(variable) != bound.symbol_scope(owner_variable)) return null;
    let is_of_file = false;
    switch (bound.code_unit(bound.symbol_scope(variable))) { .File => is_of_file = true, else => is_of_file = false, }
    if (!is_of_file) return null;

    let is_shared = false;
    if (placement := file.scopes.placement_symbol(owner_variable)) {
        switch (placement.storage) { .Variable => is_shared = true, else => is_shared = false, }
    }
    if (!is_shared) return null;

    return PrototypeOfFunction{ function: found.function, owner: found.owner, is_held_in_variable: true };
}

pub fn variable_of_prototype_literal(makers: *const PrototypeMakers, literal: ExprId): SymbolId? {
    return makers.variableOfPrototype(literal);
}

pub fn holds_prototype_of_maker(makers: *const PrototypeMakers, variable: SymbolId): bool {
    return makers.containsVariable(variable);
}

pub fn find_prototype_makers(
    allocator: std.mem.Allocator,
    file: auto,
    mods: auto,
    known_prototype: Atom,
    known_proto: Atom,
): PrototypeMakers! {
    let makers = PrototypeMakers.init(allocator);
    errdefer makers.~init();

    const may_run_again = file.inputs.modules.may_be_reevaluated(file.file);
    if (file.part != null || may_run_again || file.is_checked()) return makers;

    let members_above_opt: std.AutoHashMap(Atom, void)? = null;
    defer {
        if (*m := members_above_opt) m.deinit();
    }
    let held_above = std.AutoHashMap(SymbolId, void).init(allocator);
    defer held_above.deinit();

    const expr_count: u32 = @intCast(file.hir.exprsLen());
    let index: u32 = 0;
    while (index < expr_count) : (index += 1) {
        const expression: ExprId = index;
        let found: SymbolId? = null;
        let is_literal = false;
        switch (file.hir.exprAt(expression).kind) {
            .Call number => {
                const site = file.hir.callAt(number);
                if (v := find_variable_below(file, site, mods)) {
                    found = v;
                } else if (pair := find_literal_below_variable(allocator, file, site, mods, known_proto)?) {
                    found = pair.variable;
                }
            }
            .Object => {
                found = find_variable_in_literal(allocator, file, expression, mods, known_proto)?;
                is_literal = true;
            }
            else => {}
        }
        if (found == null) continue;
        const variable = found.?;

        if (member := find_member_stored(file, expression)) {
            if (members_above_opt == null) members_above_opt = find_members_above(allocator, file, known_prototype)?;
            if (members_above_opt.?.contains(member)) held_above.put(variable, undefined)?;
        }
        if (makers.of_variables.contains(variable)) continue;
        if (held := find_prototype_held(file, variable, 0, mods)?) {
            const always_init = is_always_initialized(file, variable, mods);
            if (is_literal && !always_init) continue;
            let maker = PrototypeMaker.init(allocator, held.prototype, held.above, always_init);
            errdefer maker.~init();
            makers.of_variables.put(variable, move maker)?;
            makers.variables_of_prototypes.put(held.prototype, variable)?;
        }
    }

    let held_it = held_above.keyIterator();
    while (var_ptr := held_it.next()) {
        * = makers.removeVariable(var_ptr.*);
    }

    while (true) {
        let missing: SymbolId? = null;
        let it = makers.of_variables.iterator();
        while (entry := it.next()) {
            if (above := entry.value_ptr.above) {
                if (!makers.of_variables.contains(above)) {
                    missing = entry.key_ptr.*;
                    break;
                }
            }
        }
        if (missing == null) break;
        * = makers.removeVariable(missing.?);
    }

    if (!makers.isEmpty()) list_names_of_makers(allocator, file, &makers, mods, known_proto)?;
    return makers;
}

pub fn find_member_stored(file: auto, created: ExprId): Atom? {
    const hir = file.hir;
    const bound = file.bound;
    let child_expr = created;
    while (true) {
        switch (bound.parent_of_expr(child_expr)) {
            .Expr parent => {
                if (op_expr := hir.type_assertion_operand(parent)) {
                    if (op_expr == child_expr) {
                        child_expr = parent;
                        continue;
                    }
                }
                switch (hir.exprAt(parent).kind) {
                    .Assign assign => {
                        if (assign.op == null && assign.value == child_expr) {
                            if (mk := hir.member_key(file.skip_type_syntax(assign.target))) {
                                switch (mk.key) {
                                    .Name name => return name,
                                    else => {
                                        child_expr = parent;
                                        continue;
                                    }
                                }
                            } else {
                                child_expr = parent;
                                continue;
                            }
                        }
                        return null;
                    }
                    else => return null,
                }
            }
            .Prop property => {
                switch (hir.runtime_property_key(property)) { .Name name => return name, else => return null, }
            }
            .MemberInit member => {
                switch (hir.runtime_member_key(member)) { .Name name => return name, else => return null, }
            }
            else => return null,
        }
    }
}

pub fn find_members_above(allocator: std.mem.Allocator, file: auto, known_prototype: Atom): std.AutoHashMap(Atom, void)! {
    const hir = file.hir;
    let members = std.AutoHashMap(Atom, void).init(allocator);
    errdefer members.deinit();

    const expr_count: u32 = @intCast(hir.exprsLen());
    let index: u32 = 0;
    while (index < expr_count) : (index += 1) {
        let number: CallId = 0;
        switch (hir.exprAt(index).kind) { .Call n => number = n, else => continue, }
        const site = hir.callAt(number);
        const callee_mk_opt = hir.member_key(file.skip_type_syntax(site.callee));
        if (callee_mk_opt == null) continue;
        let name: Atom = 0;
        switch (callee_mk_opt.?.key) { .Name n => name = n, else => continue, }
        if (std.mem.eql(u8, file.queries.atom_bytes(name), "create") && site.args.len() != 0) {
            const arg0 = file.skip_type_syntax(hir.id_at(site.args, 0));
            if (arg_mk := hir.member_key(arg0)) {
                switch (arg_mk.key) {
                    .Name member => {
                        if (member != known_prototype) members.put(member, undefined)?;
                    }
                    else => {}
                }
            }
        }
    }
    return members;
}

pub fn find_variable_below(file: auto, site: auto, mods: auto): SymbolId? {
    const callee_mk_opt = file.hir.member_key(file.skip_type_syntax(site.callee));
    if (callee_mk_opt == null) return null;
    let name: Atom = 0;
    switch (callee_mk_opt.?.key) { .Name n => name = n, else => return null, }
    if (!std.mem.eql(u8, file.queries.atom_bytes(name), "create")
        || site.args.len() != 1
        || site.chain != .No)
    {
        return null;
    }
    const variable_opt = find_variable_named(file, file.hir.id_at(site.args, 0));
    if (variable_opt == null) return null;
    const locked = written_operands.find_locked_builtin(file, site.callee, mods);
    if (locked != null && locked.? == BuiltinId.ObjectCreate) return variable_opt.?;
    return null;
}

pub fn find_literal_below_variable(
    allocator: std.mem.Allocator,
    file: auto,
    site: auto,
    mods: auto,
    known_proto: Atom,
): (LiteralBelowVariable?)! {
    const callee_mk_opt = file.hir.member_key(file.skip_type_syntax(site.callee));
    if (callee_mk_opt == null) return null;
    let name: Atom = 0;
    switch (callee_mk_opt.?.key) { .Name n => name = n, else => return null, }
    if (!std.mem.eql(u8, file.queries.atom_bytes(name), "setPrototypeOf")
        || site.args.len() != 2
        || site.chain != .No)
    {
        return null;
    }
    const literal = file.skip_type_syntax(file.hir.id_at(site.args, 0));
    const variable_opt = find_variable_named(file, file.hir.id_at(site.args, 1));
    if (variable_opt == null) return null;
    const plain_opt = find_parent_in_plain_literal(allocator, file, literal, mods, known_proto)?;
    if (plain_opt == null || plain_opt.?.parent != null) return null;
    const locked = written_operands.find_locked_builtin(file, site.callee, mods);
    if (locked != null && locked.? == BuiltinId.ObjectSetPrototypeOf) {
        return LiteralBelowVariable{ literal: literal, variable: variable_opt.? };
    }
    return null;
}

pub fn find_variable_in_literal(
    allocator: std.mem.Allocator,
    file: auto,
    literal: ExprId,
    mods: auto,
    known_proto: Atom,
): (SymbolId?)! {
    let props_range = file.hir.emptyPropRange();
    switch (file.hir.exprAt(literal).kind) { .Object properties => props_range = properties, else => return null, }
    let has_proto_setter = false;
    let prop_id = props_range.start;
    while (prop_id < props_range.end) : (prop_id += 1) {
        if (mods.hir.is_proto_setter(file.hir.propAt(prop_id))) {
            has_proto_setter = true;
            break;
        }
    }
    if (!has_proto_setter) return null;

    const plain_opt = find_parent_in_plain_literal(allocator, file, literal, mods, known_proto)?;
    if (plain_opt == null) return null;
    if (parent := plain_opt.?.parent) return find_variable_named(file, parent);
    return null;
}

pub fn find_variable_named(file: auto, expression: ExprId): SymbolId? {
    const name = file.skip_type_syntax(expression);
    switch (file.hir.exprAt(name).kind) { .Ident => {} else => return null, }
    const binding_opt = file.bound.static_binding(name);
    if (binding_opt == null) return null;
    let variable: SymbolId = 0;
    switch (binding_opt.?) { .Symbol s => variable = s, else => return null, }
    // `var exports` begins with the value that the wrapper of a CommonJS module hands in.
    for (entry of file.bound.runtime.redeclared_commonjs_variables()) {
        if (entry.symbol == variable) return null;
    }
    return variable;
}

pub fn find_parent_in_plain_literal(
    allocator: std.mem.Allocator,
    file: auto,
    literal: ExprId,
    mods: auto,
    known_proto: Atom,
): (PlainLiteralParent?)! {
    const hir = file.hir;
    let props_range = hir.emptyPropRange();
    switch (hir.exprAt(literal).kind) { .Object properties => props_range = properties, else => return null, }
    let parent: ExprId? = null;
    let names = std.AutoHashMap(Atom, void).init(allocator);
    defer names.deinit();

    let id = props_range.start;
    while (id < props_range.end) : (id += 1) {
        const property = hir.propAt(id);
        if (mods.hir.is_proto_setter(property)) {
            if (parent != null) return null;
            parent = property.value;
            continue;
        }
        let name: Atom = 0;
        switch (hir.runtime_property_key(id)) { .Name n => name = n, else => return null, }
        if (property.kind != .Init && property.kind != .Shorthand) return null;
        if (name == known_proto) return null;
        const gop = names.getOrPut(name)?;
        if (gop.found_existing) return null;
        const bytes = file.queries.atom_bytes(name);
        if (bytes.len == 0 || is_ascii_digit(bytes[0])) return null;
    }
    return PlainLiteralParent{ parent: parent };
}

pub fn is_evaluated_once(file: auto, scope: ScopeId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let unit = bound.code_unit(scope);
    while (true) {
        let func: FnId = 0;
        switch (unit) {
            .File => return true,
            .Function f => func = f,
            .FieldInitializer => return false,
        }
        let written: ExprId = EXPR_NONE;
        switch (bound.fnInfo(func).owner) { .Expr w => written = w, else => return false, }
        if (!bound.is_called_only_where_written(hir, func) || is_in_loop(file, written)) return false;
        const own_scope = bound.fnInfo(func).scope;
        if (own_scope == SCOPE_NONE) return false;
        const around = bound.scopeAt(own_scope).parent;
        if (around == SCOPE_NONE) return false;
        unit = bound.code_unit(around);
    }
}

pub fn is_in_loop(file: auto, expression: ExprId): bool {
    const hir = file.hir;
    let node = hir.node_expr(expression);
    while (true) {
        node = hir.parent(node);
        switch (hir.data(node)) {
            .None, .File => return false,
            .Expr expr => {
                switch (hir.exprAt(expr).kind) { .Fn => return false, else => {} }
            }
            .Stmt statement => {
                switch (hir.stmtAt(statement).kind) {
                    .Fn => return false,
                    .For, .ForIn, .ForOf, .While, .DoWhile => return true,
                    else => {}
                }
            }
            else => {}
        }
    }
}

pub fn is_always_initialized(file: auto, variable: SymbolId, mods: auto): bool {
    const hir = file.hir;
    const bound = file.bound;
    if (bound.binding_kind(variable) != .Var) return true;
    let body = hir.emptyStmtList();
    switch (bound.code_unit(bound.symbol_scope(variable))) {
        .File => {
            if (imports_files(file)) return false;
            body = hir.body;
        }
        .Function func => {
            switch (hir.fnAt(func).body) {
                .Block statements => body = statements,
                .Expr, .None => return false,
            }
        }
        .FieldInitializer => return false,
    }
    let stmts = hir.ids(body);
    while (statement := stmts.next()) {
        switch (hir.stmtAt(statement).kind) {
            .Empty, .Fn, .Interface, .TypeAlias, .Directive => {}
            .Expr directive => {
                switch (hir.exprAt(directive).kind) { .String => {} else => return false, }
            }
            .Var declarations => {
                let decl_id = declarations.start;
                while (decl_id < declarations.end) : (decl_id += 1) {
                    const decl = hir.varDeclAt(decl_id);
                    switch (hir.patAt(decl.pat).kind) { .Ident => {} else => return false, }
                    if (decl.init == EXPR_NONE) continue;
                    switch (bound.initialized_binding(decl.pat)) {
                        .Symbol sym => {
                            if (sym == variable) return stores_before_calls(file, variable, decl.init, mods);
                        }
                        else => {}
                    }
                    if (!calls_nothing_of_file(file, decl.init, 0, mods)) return false;
                }
            }
            else => return false,
        }
    }
    return false;
}

pub fn imports_files(file: auto): bool {
    const hir = file.hir;
    let stmts = hir.ids(hir.body);
    while (statement := stmts.next()) {
        switch (hir.stmtAt(statement).kind) {
            .Import, .ExportStar => return true,
            .ExportNamed export_id => {
                if (hir.exportNamedAt(export_id).has_module_specifier) return true;
            }
            else => {}
        }
    }
    return false;
}

pub fn stores_before_calls(file: auto, variable: SymbolId, initializer: ExprId, mods: auto): bool {
    const hir = file.hir;
    const bound = file.bound;
    let value = hir.skip_type_assertions(initializer);
    while (true) {
        switch (hir.exprAt(value).kind) {
            .Assign assign => {
                if (assign.op != null) break;
                if (!is_exports_path(file, assign.target)) return false;
                value = hir.skip_type_assertions(assign.value);
            }
            else => break,
        }
    }
    let number: CallId = 0;
    switch (hir.exprAt(value).kind) {
        .Call n => number = n,
        else => return evaluates_without_calls(file, value, mods),
    }
    const site = hir.callAt(number);
    if (find_variable_below(file, site, mods) != null) return true;
    const above_opt = find_assigned_literals(file, site, mods);
    if (above_opt == null) return false;
    const above = above_opt.?;
    let literal: ExprId = EXPR_NONE;
    switch (bound.binding_initializer(hir, above)) { .Expression expr => literal = expr, else => return false, }
    if (bound.symbol_scope(above) != bound.symbol_scope(variable)) return false;
    if (!is_literal_without(file, literal, .Setter)) return false;
    const arg_len = site.args.len();
    let idx: usize = 1;
    while (idx < arg_len) : (idx += 1) {
        const source = hir.id_at(site.args, idx);
        if (!is_literal_without(file, source, .Getter)
            || !evaluates_without_calls(file, source, mods))
        {
            return false;
        }
    }
    return true;
}

pub fn is_exports_path(file: auto, target: ExprId): bool {
    const mk_opt = file.hir.member_key(file.skip_type_syntax(target));
    if (mk_opt == null) return false;
    switch (mk_opt.?.key) { .Name => {} else => return false, }
    const owner = file.skip_type_syntax(mk_opt.?.owner);
    switch (file.hir.exprAt(owner).kind) {
        .Ident => {
            switch (file.bound.binding(owner)) {
                .CommonJs cjs => return cjs == .Module || cjs == .Exports,
                else => return false,
            }
        }
        else => return is_exports_path(file, owner),
    }
}

pub fn is_literal_without(file: auto, expression: ExprId, kind: auto): bool {
    const hir = file.hir;
    switch (hir.exprAt(hir.skip_type_assertions(expression)).kind) {
        .Object properties => {
            let id = properties.start;
            while (id < properties.end) : (id += 1) {
                if (hir.propAt(id).kind == kind) return false;
            }
            return true;
        }
        else => return false,
    }
}

fn is_pure_builtin_expr(file: auto, named: ExprId): bool {
    if (resolved := file.builtins.of_pure_expr(file.skip_type_syntax(named))) {
        switch (resolved) { .Builtin => return true, else => return false, }
    }
    return false;
}

pub fn evaluates_without_calls(file: auto, expression: ExprId, mods: auto): bool {
    const hir = file.hir;
    const value = hir.skip_type_assertions(expression);
    switch (hir.exprAt(value).kind) {
        .Missing, .Ident, .This, .Regex, .Fn => return true,
        .Array elements => {
            let elems = hir.ids(elements);
            while (elem := elems.next()) {
                if (!evaluates_without_calls(file, elem, mods)) return false;
            }
            return true;
        }
        .Object properties => {
            let id = properties.start;
            while (id < properties.end) : (id += 1) {
                const property = hir.propAt(id);
                let is_key_evaluated = false;
                switch (hir.runtime_property_key(id)) {
                    .Name => is_key_evaluated = true,
                    .Computed key => is_key_evaluated = is_pure_builtin_expr(file, key),
                    .None, .Private => is_key_evaluated = false,
                }
                if (!is_key_evaluated
                    || property.kind == .Spread
                    || mods.hir.is_proto_setter(property)
                    || !evaluates_without_calls(file, property.value, mods))
                {
                    return false;
                }
            }
            return true;
        }
        .Dot => {
            if (is_pure_builtin_expr(file, value)) return true;
        }
        .New number => {
            const new_node = hir.callAt(number);
            return new_node.args.len() == 0 && is_pure_builtin_expr(file, new_node.callee);
        }
        else => {}
    }
    switch (file.decisions().constant(hir, value)) {
        .Constant => return true,
        else => return calls_nothing_of_file(file, value, 0, mods),
    }
}

pub fn calls_nothing_of_file(file: auto, expression: ExprId, depth: u32, mods: auto): bool {
    const hir = file.hir;
    switch (hir.exprAt(hir.skip_type_assertions(expression)).kind) {
        .Null, .True, .False, .Fn, .String, .Number => return true,
        .Object properties => {
            if (depth >= 4) return false;
            let id = properties.start;
            while (id < properties.end) : (id += 1) {
                const property = hir.propAt(id);
                switch (hir.runtime_property_key(id)) { .Name => {} else => return false, }
                if (property.kind == .Spread
                    || mods.hir.is_proto_setter(property)
                    || !calls_nothing_of_file(file, property.value, depth + 1, mods))
                {
                    return false;
                }
            }
            return true;
        }
        .Call number => {
            const site = hir.callAt(number);
            if (!file.is_commonjs_module() || site.args.len() != 1) return false;
            switch (hir.exprAt(site.callee).kind) { .Ident => {} else => return false, }
            switch (file.bound.binding(site.callee)) { .CommonJs => {} else => return false, }
            switch (hir.exprAt(hir.id_at(site.args, 0)).kind) { .String => return true, else => return false, }
        }
        else => return false,
    }
}

pub fn find_prototype_held(file: auto, variable: SymbolId, depth: u32, mods: auto): (PrototypeHeld?)! {
    const hir = file.hir;
    const bound = file.bound;
    if (!bound.is_stable_binding(variable)
        || bound.binding_kind(variable) == .Import
        || !is_evaluated_once(file, bound.symbol_scope(variable))
        || file.is_exported_variable(VariableKey{ Symbol: .{ .file = file.file, .id = variable } }))
    {
        return null;
    }
    let init_val: ExprId = EXPR_NONE;
    switch (bound.binding_initializer(hir, variable)) { .Expression v => init_val = v, else => return null, }
    let literal = hir.skip_type_assertions(init_val);
    while (true) {
        switch (hir.exprAt(literal).kind) {
            .Assign assign => {
                if (assign.op != null) break;
                literal = hir.skip_type_assertions(assign.value);
            }
            else => break,
        }
    }
    if (is_in_loop(file, literal)) return null;
    let created = literal;
    switch (hir.exprAt(created).kind) {
        .Call number => {
            const site = hir.callAt(number);
            if (find_assigned_literals(file, site, mods) != null) {
                created = file.skip_type_syntax(hir.id_at(site.args, 0));
            }
        }
        else => {}
    }
    if (above := find_variable_of_created(file, created, mods)) {
        if (depth < 8 && above != variable) {
            const above_held = find_prototype_held(file, above, depth + 1, mods)?;
            if (above_held != null) {
                return PrototypeHeld{ prototype: created, above: above };
            }
        }
        return null;
    }
    let props_range = hir.emptyPropRange();
    switch (hir.exprAt(literal).kind) { .Object properties => props_range = properties, else => return null, }
    let has_function = false;
    let prop_id = props_range.start;
    while (prop_id < props_range.end) : (prop_id += 1) {
        const property = hir.propAt(prop_id);
        if (mods.hir.is_proto_setter(property) || property.kind == .Spread) return null;
        if (property.kind == .Method || property.kind == .Getter || property.kind == .Setter) {
            has_function = true;
        } else {
            switch (hir.exprAt(hir.skip_type_assertions(property.value)).kind) {
                .Fn => has_function = true,
                else => {}
            }
        }
    }
    if (!has_function) return null;
    return PrototypeHeld{ prototype: literal, above: null };
}

pub fn find_variable_of_created(file: auto, value: ExprId, mods: auto): SymbolId? {
    switch (file.hir.exprAt(file.skip_type_syntax(value)).kind) {
        .Call number => return find_variable_below(file, file.hir.callAt(number), mods),
        else => return null,
    }
}

pub fn find_assigned_literals(file: auto, site: auto, mods: auto): SymbolId? {
    if (site.args.len() <= 1) return null;
    const variable_opt = find_variable_of_created(file, file.hir.id_at(site.args, 0), mods);
    if (variable_opt == null) return null;
    const locked = written_operands.find_locked_builtin(file, site.callee, mods);
    if (locked != null && locked.? == BuiltinId.ObjectAssign) return variable_opt.?;
    return null;
}

fn add_maker_name(
    allocator: std.mem.Allocator,
    makers: *PrototypeMakers,
    names_map: *std.AutoHashMap(SymbolId, std.AutoHashMap(Atom, void)),
    variable: SymbolId,
    name: Atom,
)! {
    if (maker := makers.of_variables.getPtr(variable)) {
        const gop = names_map.getOrPut(variable)?;
        if (!gop.found_existing) gop.value_ptr.* = std.AutoHashMap(Atom, void).init(allocator);
        const name_gop = gop.value_ptr.getOrPut(name)?;
        if (!name_gop.found_existing) maker.addName(name)?;
    }
}

pub fn list_names_of_makers(allocator: std.mem.Allocator, file: auto, makers: *PrototypeMakers, mods: auto, known_proto: Atom)! {
    const hir = file.hir;
    const bound = file.bound;

    let methods = std.AutoHashMap(FnId, SymbolId).init(allocator);
    defer methods.deinit();

    let var_it = makers.of_variables.iterator();
    while (entry := var_it.next()) {
        const variable = entry.key_ptr.*;
        const maker = entry.value_ptr;
        switch (hir.exprAt(maker.prototype).kind) {
            .Object properties => {
                let prop_id = properties.start;
                while (prop_id < properties.end) : (prop_id += 1) {
                    const val = hir.skip_type_assertions(hir.propAt(prop_id).value);
                    switch (hir.exprAt(val).kind) { .Fn func => methods.put(func, variable)?, else => {} }
                }
            }
            else => {}
        }
    }

    const expr_count: u32 = @intCast(hir.exprsLen());
    let expr_idx: u32 = 0;
    while (expr_idx < expr_count) : (expr_idx += 1) {
        switch (hir.exprAt(expr_idx).kind) {
            .Call number => {
                const site = hir.callAt(number);
                if (find_assigned_literals(file, site, mods) != null) {
                    const created = file.skip_type_syntax(hir.id_at(site.args, 0));
                    const heir = makers.variables_of_prototypes.get(created);
                    const arg_len = site.args.len();
                    let arg_i: usize = 1;
                    while (arg_i < arg_len) : (arg_i += 1) {
                        const source = hir.id_at(site.args, arg_i);
                        switch (hir.exprAt(hir.skip_type_assertions(source)).kind) {
                            .Object properties => {
                                let prop_id = properties.start;
                                while (prop_id < properties.end) : (prop_id += 1) {
                                    const val = hir.skip_type_assertions(hir.propAt(prop_id).value);
                                    if (h := heir) {
                                        switch (hir.exprAt(val).kind) { .Fn func => methods.put(func, h)?, else => {} }
                                    }
                                }
                            }
                            else => {}
                        }
                    }
                }
            }
            .Assign assign => {
                if (assign.op == null) {
                    switch (hir.exprAt(hir.skip_type_assertions(assign.value)).kind) {
                        .Fn func => {
                            if (mk := hir.member_key(file.skip_type_syntax(assign.target))) {
                                switch (mk.key) {
                                    .Name => {
                                        if (variable := find_variable_named(file, mk.owner)) {
                                            if (makers.of_variables.contains(variable)) methods.put(func, variable)?;
                                        }
                                    }
                                    else => {}
                                }
                            }
                        }
                        else => {}
                    }
                }
            }
            else => {}
        }
    }

    let holders = std.AutoHashMap(SymbolId, SymbolId).init(allocator);
    defer holders.deinit();

    const decl_count: u32 = @intCast(hir.varDeclsLen());
    let decl_idx: u32 = 0;
    while (decl_idx < decl_count) : (decl_idx += 1) {
        const decl = hir.varDeclAt(decl_idx);
        if (decl.init == EXPR_NONE) continue;
        switch (hir.patAt(decl.pat).kind) { .Ident => {} else => continue, }
        let made = file.skip_type_syntax(decl.init);
        switch (hir.exprAt(made).kind) {
            .Call number => {
                const site = hir.callAt(number);
                if (find_assigned_literals(file, site, mods) != null) made = hir.id_at(site.args, 0);
            }
            else => {}
        }
        if (variable := find_variable_of_created(file, made, mods)) {
            switch (bound.initialized_binding(decl.pat)) {
                .Symbol holder => {
                    if (!makers.of_variables.contains(holder)) holders.put(holder, variable)?;
                }
                else => {}
            }
        }
    }

    let prototypes = std.AutoHashMap(ExprId, SymbolId).init(allocator);
    defer prototypes.deinit();
    let proto_it = makers.variables_of_prototypes.iterator();
    while (entry := proto_it.next()) {
        prototypes.put(entry.key_ptr.*, entry.value_ptr.*)?;
    }

    let names_map = std.AutoHashMap(SymbolId, std.AutoHashMap(Atom, void)).init(allocator);
    defer {
        let nm_it = names_map.valueIterator();
        while (set := nm_it.next()) {
            set.deinit();
        }
        names_map.deinit();
    }

    let index: u32 = 0;
    while (index < expr_count) : (index += 1) {
        const cur_expr: ExprId = index;
        switch (hir.exprAt(cur_expr).kind) {
            .Object properties => {
                const var_opt = find_variable_in_literal(allocator, file, cur_expr, mods, known_proto)?;
                if (var_opt == null) continue;
                const variable = var_opt.?;
                let id = properties.start;
                while (id < properties.end) : (id += 1) {
                    if (mods.hir.is_proto_setter(hir.propAt(id))) continue;
                    switch (hir.runtime_property_key(id)) {
                        .Name name => add_maker_name(allocator, makers, &names_map, variable, name)?,
                        else => {}
                    }
                }
            }
            .Call number => {
                const site = hir.callAt(number);
                if (pair := find_literal_below_variable(allocator, file, site, mods, known_proto)?) {
                    switch (hir.exprAt(pair.literal).kind) {
                        .Object properties => {
                            let id = properties.start;
                            while (id < properties.end) : (id += 1) {
                                switch (hir.runtime_property_key(id)) {
                                    .Name name => add_maker_name(allocator, makers, &names_map, pair.variable, name)?,
                                    else => {}
                                }
                            }
                        }
                        else => {}
                    }
                    continue;
                }
                const var_opt = find_assigned_literals(file, site, mods);
                if (var_opt == null) continue;
                const variable = var_opt.?;
                if (prototypes.contains(file.skip_type_syntax(hir.id_at(site.args, 0)))) continue;
                const arg_len = site.args.len();
                let arg_i: usize = 1;
                while (arg_i < arg_len) : (arg_i += 1) {
                    const source = hir.id_at(site.args, arg_i);
                    switch (hir.exprAt(hir.skip_type_assertions(source)).kind) {
                        .Object properties => {
                            let prop_id = properties.start;
                            while (prop_id < properties.end) : (prop_id += 1) {
                                switch (hir.propAt(prop_id).key) {
                                    .Name name => add_maker_name(allocator, makers, &names_map, variable, name)?,
                                    else => {}
                                }
                            }
                        }
                        else => {}
                    }
                }
            }
            .Assign assign => {
                if (assign.op != null) continue;
                const mk_opt = hir.member_key(file.skip_type_syntax(assign.target));
                if (mk_opt == null) continue;
                let name: Atom = 0;
                switch (mk_opt.?.key) { .Name n => name = n, else => continue, }
                const obj = file.skip_type_syntax(mk_opt.?.owner);
                let variable: SymbolId? = null;
                switch (hir.exprAt(obj).kind) {
                    .This => {
                        if (func := mods.aot_check.function_of_this(hir, obj)) variable = methods.get(func);
                    }
                    .Ident => {
                        switch (bound.binding(obj)) { .Symbol holder => variable = holders.get(holder), else => {} }
                    }
                    else => {}
                }
                if (v := variable) add_maker_name(allocator, makers, &names_map, v, name)?;
            }
            else => {}
        }
    }
}

pub fn declare_prototype_maker(allocator: std.mem.Allocator, file: auto, variable: SymbolId, mods: auto): FunctionId! {
    const key = FunctionKey{
        PrototypeMaker: .{
            .file = file.file,
            .id = variable,
        },
    };
    const maker = file.declare_prototype_maker_function(key, variable, mods);
    define_layout_of_maker(allocator, file, variable, maker, mods)?;
    return maker;
}

pub fn define_layout_of_maker(allocator: std.mem.Allocator, file: auto, variable: SymbolId, maker: FunctionId, mods: auto)! {
    const key = LayoutKey{
        PrototypeMaker: .{
            .file = file.file,
            .id = variable,
        },
    };
    const layout = file.fragment.declare_layout(key);
    if (file.fragment.is_layout_defined(layout)) return;
    const makers = file.prototype_makers();
    const listed = makers.of_variables.getPtr(variable).?;
    const position = file.hir.exprAt(listed.prototype).pos;
    const above_opt = listed.above;
    let names = listed.cloneNames(allocator)?;
    defer names.deinit();

    let base: LayoutId? = null;
    if (above := above_opt) {
        * = declare_prototype_maker(allocator, file, above, mods)?;
        const base_key = LayoutKey{
            PrototypeMaker: .{
                .file = file.file,
                .id = above,
            },
        };
        base = file.fragment.declare_layout(base_key);
        let next_var: SymbolId? = above;
        while (cur_var := next_var) {
            const cur_listed = file.prototype_makers().of_variables.getPtr(cur_var).?;
            let write_idx: usize = 0;
            for (n of names.items) {
                if (!cur_listed.containsName(n)) {
                    names.items[write_idx] = n;
                    write_idx += 1;
                }
            }
            names.shrinkRetainingCapacity(write_idx);
            next_var = cur_listed.above;
        }
    }

    const limit = file.inputs.limits.get(LimitId.FieldsInKeyOrder);
    let fields = std.array_list.Managed(Field).init(allocator);
    defer fields.deinit();
    for (name of names.items) {
        const prop_key = file.name_key(name);
        if (@as(u64, @intCast(fields.items.len)) < limit && mods.layouts.can_be_field(file, prop_key)) {
            let f = Field.default();
            f.key = prop_key;
            f.declared = ir_declared.declaredTypeUntyped();
            fields.append(f)?;
        }
    }

    let definition = Layout.default();
    definition.kind = LayoutKind.Instance;
    definition.module = file.module_id();
    definition.position = position;
    definition.constructor = maker;
    definition.base = base;
    definition.fields = fields.items;
    definition.flags = LayoutFlags.IS_CONSTRUCTOR_FUNCTION;
    file.fragment.define_layout(layout, definition);
}

pub fn lower_function_that_does_nothing(file: auto, function: FunctionId, mods: auto) {
    let lowering = mods.function_lowering.begin(file, function);
    const nothing = lowering.builder.undefined_val();
    lowering.emit_return(nothing, null);
    lowering.finish();
}

pub fn emit_prototype_maker(lowering: auto, variable: SymbolId): ValueId {
    const key = VariableKey{
        PrototypeMaker: .{
            .file = lowering.file.file,
            .id = variable,
        },
    };
    const held = lowering.file.ensure_variable(key);
    return lowering.builder.get_module_variable(held);
}

pub fn emit_prototype_of_maker(lowering: auto, variable: SymbolId, literal: ValueId, known_prototype: Atom): ValueId {
    const maker = emit_prototype_maker(lowering, variable);
    const prototype_name = lowering.constant_property_name(lowering.file.name_key(known_prototype));
    lowering.emit_set_in_mode(maker, prototype_name, literal, ECMAMode.Strict);
    return lowering.emit_get(maker, prototype_name);
}

pub fn emit_maker_of_initialized(lowering: auto, variable: SymbolId, prototype: ValueId, builtin: BuiltinId, mods: auto): ValueId {
    const maker_info = lowering.file.prototype_makers().of_variables.getPtr(variable).?;
    if (!maker_info.is_always_initialized) {
        const missing = lowering.create_block();
        const is_held = lowering.create_block();
        lowering.branch_if_undefined(prototype, missing);
        lowering.jump(is_held);

        lowering.continue_in(missing);
        let args_buf: [2]ValueId = undefined;
        let args_len: usize = 0;
        if (builtin == BuiltinId.ObjectSetPrototypeOf) {
            let empty_keys: [0]u32 = undefined;
            const layout = lowering.file.untyped_layout(empty_keys[0..0]);
            const literal = lowering.begin_object(layout);
            args_buf[args_len] = mods.object.finish_object(lowering, literal);
            args_len += 1;
        }
        args_buf[args_len] = lowering.builder.undefined_val();
        args_len += 1;
        const thrown = lowering.emit_builtin_call(builtin, args_buf[0..args_len]);
        lowering.builder.throw(thrown);

        lowering.continue_in(is_held);
    }
    return emit_prototype_maker(lowering, variable);
}

pub fn lower_object_made_by_maker(lowering: auto, call: ExprId, site: auto, mods: auto, known_prototype: Atom): ValueId? {
    const var_opt = find_variable_below(lowering.file, site, mods);
    if (var_opt == null) return null;
    const variable = var_opt.?;
    if (!holds_prototype_of_maker(lowering.file.prototype_makers(), variable)) return null;
    * = lowering.lower_expression(site.callee);
    const parent_expr = lowering.file.hir.id_at(site.args, 0);
    const parent = lowering.lower_expression(parent_expr);
    lowering.set_position(lowering.file.call_position(site));
    lowering.quote_if_next_fails(call);
    const maker = emit_maker_of_initialized(lowering, variable, parent, BuiltinId.ObjectCreate, mods);

    let made: ValueId = undefined;
    if (held := variable_of_prototype_literal(lowering.file.prototype_makers(), call)) {
        const prototype_name = lowering.constant_property_name(lowering.file.name_key(known_prototype));
        const above = lowering.emit_get(maker, prototype_name);
        let create_args: [1]ValueId = [above];
        const created = lowering.emit_builtin_call(BuiltinId.ObjectCreate, create_args[0..1]);
        made = emit_prototype_of_maker(lowering, held, created, known_prototype);
    } else {
        made = lowering.emit_construct_empty(maker);
    }
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return lowering.claim_call_result(call, made);
}

pub fn lower_object_below_constructor(lowering: auto, call: ExprId, site: auto, mods: auto, known_prototype: Atom): ValueId? {
    let user_fn: FnId = 0;
    switch (lowering.key) { .Source user => user_fn = user.function, else => return null, }
    if (layout := find_layout_of_receiver_copied(lowering, user_fn, call, site, mods, known_prototype)) {
        return emit_object_below_prototype_of_receiver(lowering, call, site, layout);
    }
    const found_opt = find_prototype_of_function(lowering.file, user_fn, call, site, known_prototype);
    if (found_opt == null) return null;
    const found = found_opt.?;
    const constructor_ref = FunctionRef{ file: lowering.file.file, function: found.function };
    if (!lowering.file.makes_plain_objects_fn(constructor_ref)) return null;
    const layout_opt = lowering.file.constructor_function_layout(constructor_ref);
    if (layout_opt == null) return null;
    const layout = layout_opt.?;

    let owner_name: Atom = 0;
    switch (lowering.file.hir.exprAt(found.owner).kind) { .Ident n => owner_name = n, else => return null, }
    const owner_var_opt = find_variable_named(lowering.file, found.owner);
    if (owner_var_opt == null) return null;
    const owner_var = owner_var_opt.?;

    * = lowering.lower_expression(site.callee);
    const parent = lowering.file.hir.id_at(site.args, 0);
    const other = lowering.create_unlikely_block();
    const made = lowering.create_block();
    const done = lowering.create_block();

    let constructor_val: ValueId = undefined;
    let prototype_val: ValueId = undefined;
    if (found.is_held_in_variable) {
        prototype_val = lowering.lower_expression(parent);
        lowering.branch_if_undefined(prototype_val, other);
        constructor_val = lowering.get_symbol_binding(owner_var, owner_name);
    } else {
        constructor_val = lowering.lower_expression(found.owner);
        lowering.set_position(lowering.file.hir.exprAt(parent).pos);
        const proto_name = lowering.constant_property_name(lowering.file.name_key(known_prototype));
        prototype_val = lowering.emit_get(constructor_val, proto_name);
    }

    const result = lowering.builder.create_variable(null);
    const claimed_ctor = lowering.claim_operand_kind(constructor_val, OperandKind.Object);
    const own = lowering.builder.get_construct_prototype(claimed_ctor, layout);
    const is_unchanged = lowering.builder.strict_eq(own, prototype_val);
    lowering.builder.branch(is_unchanged, lowering.edge_to(made), lowering.edge_to(other));

    lowering.continue_in(made);
    let empty_vals: [0]ValueId = undefined;
    const fast_obj = lowering.builder.new_object(layout, empty_vals[0..0], own, empty_vals[0..0]);
    lowering.file.fragment.note_allocation(layout);
    lowering.builder.write_variable(result, fast_obj);
    lowering.jump(done);

    lowering.continue_in(other);
    lowering.set_position(lowering.file.call_position(site));
    lowering.quote_if_next_fails(call);
    let slow_args: [1]ValueId = [prototype_val];
    const slow_obj = lowering.emit_builtin_call(BuiltinId.ObjectCreate, slow_args[0..1]);
    lowering.builder.write_variable(result, slow_obj);
    lowering.jump(done);

    lowering.continue_in(done);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const final_obj = lowering.builder.read_variable(result);
    return lowering.claim_call_result(call, final_obj);
}

pub fn find_layout_of_receiver_copied(
    lowering: auto,
    user: FnId,
    call: ExprId,
    site: auto,
    mods: auto,
    known_prototype: Atom,
): LayoutId? {
    const file = lowering.file;
    if (file.is_checked() || site.args.len() != 1 || site.chain != .No) return null;
    if (stored := find_member_stored(file, call)) if (stored == known_prototype) return null;
    if (!is_prototype_of_receiver(file, user, file.hir.id_at(site.args, 0), mods)) return null;
    return file.find_layout_of_plain_receiver(user);
}

pub fn emit_object_below_prototype_of_receiver(lowering: auto, call: ExprId, site: auto, layout: LayoutId): ValueId {
    * = lowering.lower_expression(site.callee);
    const parent = lowering.file.hir.id_at(site.args, 0);
    const prototype = lowering.lower_expression(parent);
    const made = lowering.create_block();
    const other = lowering.create_unlikely_block();
    const done = lowering.create_block();

    const result = lowering.builder.create_variable(null);
    const is_object = lowering.builder.type_test(prototype, TypeTable.OBJECT);
    lowering.builder.branch(is_object, lowering.edge_to(made), lowering.edge_to(other));

    lowering.continue_in(made);
    const above = lowering.claim_operand_kind(prototype, OperandKind.Object);
    let empty_vals: [0]ValueId = undefined;
    const fast_obj = lowering.builder.new_object(layout, empty_vals[0..0], above, empty_vals[0..0]);
    lowering.file.fragment.note_allocation(layout);
    lowering.builder.write_variable(result, fast_obj);
    lowering.jump(done);

    lowering.continue_in(other);
    lowering.set_position(lowering.file.call_position(site));
    lowering.quote_if_next_fails(call);
    let slow_args: [1]ValueId = [prototype];
    const slow_obj = lowering.emit_builtin_call(BuiltinId.ObjectCreate, slow_args[0..1]);
    lowering.builder.write_variable(result, slow_obj);
    lowering.jump(done);

    lowering.continue_in(done);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const final_obj = lowering.builder.read_variable(result);
    return lowering.claim_call_result(call, final_obj);
}

pub fn lower_literal_below_prototype(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    site: auto,
    mods: auto,
    known_proto: Atom,
): (ValueId?)! {
    const pair_opt = find_literal_below_variable(allocator, lowering.file, site, mods, known_proto)?;
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    if (!holds_prototype_of_maker(lowering.file.prototype_makers(), pair.variable)) return null;
    * = lowering.lower_expression(site.callee);
    let lowered = lower_values_below_prototype(allocator, lowering, pair.literal, mods)?;
    defer lowered.~init();
    const parent_expr = lowering.file.hir.id_at(site.args, 1);
    const parent = lowering.lower_expression(parent_expr);
    lowering.set_position(lowering.file.call_position(site));
    lowering.quote_if_next_fails(call);
    const maker = emit_maker_of_initialized(
        lowering,
        pair.variable,
        parent,
        BuiltinId.ObjectSetPrototypeOf,
        mods,
    );
    const made = emit_object_of_maker(lowering, maker, lowered.items.items);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return lowering.claim_call_result(call, made);
}

pub fn try_lower_literal_with_prototype(
    allocator: std.mem.Allocator,
    lowering: auto,
    literal: ExprId,
    mods: auto,
    known_proto: Atom,
): (ValueId?)! {
    const var_opt = find_variable_in_literal(allocator, lowering.file, literal, mods, known_proto)?;
    if (var_opt == null) return null;
    const variable = var_opt.?;
    const maker_ptr = lowering.file.prototype_makers().of_variables.getPtr(variable);
    if (maker_ptr == null || !maker_ptr.?.is_always_initialized) return null;
    let lowered = lower_values_below_prototype(allocator, lowering, literal, mods)?;
    defer lowered.~init();
    lowering.set_position(lowering.file.hir.exprAt(literal).pos);
    const maker = emit_prototype_maker(lowering, variable);
    return emit_object_of_maker(lowering, maker, lowered.items.items);
}

pub fn lower_values_below_prototype(allocator: std.mem.Allocator, lowering: auto, literal: ExprId, mods: auto): NamedValueList! {
    const hir = lowering.file.hir;
    let props_range = hir.emptyPropRange();
    switch (hir.exprAt(literal).kind) { .Object properties => props_range = properties, else => unreachable, }
    let out = NamedValueList.init(allocator);
    errdefer out.~init();

    let id = props_range.start;
    while (id < props_range.end) : (id += 1) {
        const property = hir.propAt(id);
        lowering.set_position(property.pos);
        if (mods.hir.is_proto_setter(property)) {
            out.parent = lowering.lower_expression(property.value);
            continue;
        }
        const key = hir.runtime_property_key(id);
        const name = lowering.lower_property_name(key);
        const given = lowering.name_under_property(&property, key, name);
        const val = lowering.lower_named_evaluation(property.value, given);
        out.items.append(NamedValue{ name: name.toRaw(), value: val })?;
    }
    return out;
}

pub fn emit_object_of_maker(lowering: auto, maker: ValueId, values: []const NamedValue): ValueId {
    const made = lowering.emit_construct_empty(maker);
    for (entry of values) {
        lowering.emit_define(made, lowering.property_name_from_raw(entry.name), entry.value);
    }
    return made;
}
