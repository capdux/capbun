// Source: bun-v1.5.0 src/aot/lower/object/emitted_enum.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import resolve_mod from "../../builtins/resolve.cp";

pub const ValueId = ir_ids.ValueId;
pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const VarDeclId = u32;

pub union(enum) EnumConstant {
    String: Atom,
    Number: f64,
}

pub struct EnumMember {
    name: Atom,
    value: EnumConstant,
    is_named_under_value: bool,
}

pub struct OwnEnumVariable {
    symbol: SymbolId,
    mentions: std.array_list.Managed(ExprId),

    ~init() { _.mentions.deinit(); }
}

pub struct EmittedEnum {
    function: FnId,
    literal: ExprId,
    stores: ExprId? = null,
    members: std.array_list.Managed(EnumMember),
    /// The variable that alone holds the enum, with its mentions in the call.
    own_variable: OwnEnumVariable? = null,

    ~init() {
        _.members.deinit();
        if (_.own_variable != null) {
            _.own_variable.?.~init();
        }
    }
}

pub struct AssignPair { target: ExprId, value: ExprId }
pub struct EnumEntryPair { key: EnumConstant, value: EnumConstant }
pub struct EnumLookupMatch { variable: SymbolId, value: EnumConstant }

pub const EnumsThatStayAsBorn = std.AutoHashMap(SymbolId, std.AutoHashMap(Atom, EnumConstant));

pub fn symbol_named_by(file: auto, expression: ExprId): SymbolId? {
    switch (file.hir.exprAt(expression).kind) { .Ident => {}, else => return null }
    return switch (file.bound.binding(expression)) { .Symbol symbol => symbol, else => null };
}

fn key_stored_under(file: auto, target: ExprId, object: SymbolId): ExprId? {
    switch (file.hir.exprAt(target).kind) {
        .Index idx => {
            if (idx.chain != .No) return null;
            if (sym := symbol_named_by(file, idx.obj)) { if (sym == object) return idx.index; }
            return null;
        }
        else => return null,
    }
}

fn name_stored_under(file: auto, target: ExprId, object: SymbolId): Atom? {
    switch (file.hir.exprAt(target).kind) {
        .Dot d => {
            if (d.chain != .No) return null;
            if (!file.hir.expr_flags(target).contains(.PRIVATE_NAME)) {
                if (sym := symbol_named_by(file, d.obj)) { if (sym == object) return d.name; }
            }
            return null;
        }
        else => {},
    }
    const key_expr = key_stored_under(file, target, object) ?? return null;
    return switch (file.hir.exprAt(key_expr).kind) { .String name => name, else => null };
}

fn plain_assignment(file: auto, expression: ExprId): AssignPair? {
    return switch (file.hir.exprAt(expression).kind) {
        .Assign assign => if (assign.op == null) AssignPair{ target: assign.target, value: assign.value } else null,
        else => null,
    };
}

fn number_written_as(file: auto, expression: ExprId): f64? {
    const hir = file.hir;
    let number: f64 = 0.0;
    switch (hir.exprAt(expression).kind) {
        .Number index => number = hir.numbers[index],
        .Unary u => {
            if (u.op != .Minus) return null;
            switch (hir.exprAt(u.operand).kind) {
                .Number index => {
                    const raw = hir.numbers[index];
                    number = -raw;
                }
                else => return null,
            }
        }
        else => return null,
    }
    const bits = @as(u64, @bitCast(number));
    const neg_zero_bits: u64 = (@as(u64, 1) << 63);
    if (std.math.isFinite(number) && bits != neg_zero_bits) return number;
    return null;
}

fn find_member_of_emitted_enum(file: auto, statement: ExprId, object: SymbolId): EnumMember? {
    const hir = file.hir;
    const pair = plain_assignment(file, statement) ?? return null;
    if (name := name_stored_under(file, pair.target, object)) {
        const value = switch (hir.exprAt(pair.value).kind) {
            .String text => EnumConstant.String(text),
            else => blk: {
                const num = number_written_as(file, pair.value) ?? return null;
                break :blk EnumConstant.Number(num);
            },
        };
        return EnumMember{ name: name, value: value, is_named_under_value: false };
    }
    const key = key_stored_under(file, pair.target, object) ?? return null;
    const inner_pair = plain_assignment(file, key) ?? return null;
    const name = name_stored_under(file, inner_pair.target, object) ?? return null;
    const again = switch (hir.exprAt(pair.value).kind) {
        .String text => text,
        else => return null,
    };
    const num = number_written_as(file, inner_pair.value) ?? return null;
    if (name == again) {
        return EnumMember{ name: name, value: EnumConstant.Number(num), is_named_under_value: true };
    }
    return null;
}

fn is_member_of_exports(file: auto, target: ExprId): bool {
    const obj = switch (file.hir.exprAt(target).kind) {
        .Dot d => if (d.chain == .No) d.obj else return false,
        else => return false,
    };
    switch (file.hir.exprAt(obj).kind) { .Ident => {}, else => return false }
    return switch (file.bound.binding(obj)) { .CommonJs cjs => cjs == .Exports, else => false };
}

fn stands_in_head_of_loop(hir: auto, bound: auto, declaration: VarDeclId): bool {
    const written = bound.var_stmt_of(declaration);
    return switch (bound.parent_of_stmt(written)) {
        .Stmt owner => switch (hir.stmtAt(owner).kind) {
            .ForIn fi => fi.left == written,
            .ForOf fo => fo.left == written,
            else => false,
        },
        else => false,
    };
}

fn is_undefined_until(file: auto, variable: SymbolId, store: ExprId?, call: ExprId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let statement: u32 = 0;
    let initialized: VarDeclId? = null;
    switch (bound.parent_of_expr(call)) {
        .Stmt stmt_id => {
            if (store == null) return false;
            switch (hir.stmtAt(stmt_id).kind) {
                .Expr written => {
                    if (written != call) return false;
                    statement = stmt_id;
                }
                else => return false,
            }
        }
        .VarInit declaration => {
            if (store != null) return false;
            statement = bound.var_stmt_of(declaration);
            initialized = declaration;
        }
        else => return false,
    }

    const unit = switch (bound.parent_of_stmt(statement)) {
        .File => bound.make_file_code_unit(),
        .FnBody function => bound.make_fn_code_unit(function),
        else => return false,
    };

    const declarations = file.queries.files().decls_of_sym(file.file, variable);
    let has_no_other_value = true;
    for (entry of declarations) {
        if (entry.file != file.file) {
            has_no_other_value = false;
            break;
        }
        switch (entry.decl) {
            .Var pattern => {
                switch (bound.pat_parent_of(pattern)) {
                    .Var declaration => {
                        let matches_init = false;
                        if (init_id := initialized) {
                            matches_init = declaration == init_id;
                        }
                        const is_empty_var = hir.varDeclAt(declaration).init == null && !stands_in_head_of_loop(hir, bound, declaration);
                        if (!matches_init && !is_empty_var) {
                            has_no_other_value = false;
                            break;
                        }
                    }
                    else => { has_no_other_value = false; break; },
                }
            }
            else => { has_no_other_value = false; break; },
        }
    }

    const runtime = bound.runtime;
    let is_filled_at_entry = false;
    for (it of runtime.redeclared_commonjs_variables()) {
        if (it.symbol == variable && resolve_mod.reads_what_wrapper_hands_in(hir, bound, variable)) {
            is_filled_at_entry = true;
            break;
        }
    }
    if (!is_filled_at_entry) {
        for (fn_entry of runtime.annex_b_functions()) {
            if (fn_entry.var_symbol == variable) { is_filled_at_entry = true; break; }
        }
    }
    if (!is_filled_at_entry) {
        for (copy of runtime.parameter_var_copies()) {
            if (copy.variable == variable) { is_filled_at_entry = true; break; }
        }
    }

    const stores = bound.stores_to(variable);
    let stores_ok = stores.len == 0;
    if (store_expr := store) {
        stores_ok = stores.len == 1 && stores[0].target == store_expr;
    }

    return has_no_other_value &&
        !is_filled_at_entry &&
        bound.binding_kind(variable) == .Var &&
        bound.code_unit(bound.symbol_scope(variable)).eql(unit) &&
        !bound.is_visible_to_eval(variable) &&
        stores_ok;
}

pub fn find_emitted_enum(allocator: std.mem.Allocator, file: auto, call: ExprId): EmittedEnum?! {
    const hir = file.hir;
    const bound = file.bound;
    const site_id = switch (hir.exprAt(call).kind) { .Call s => s, else => return null };
    const site = hir.callAt(site_id);
    const function = switch (hir.exprAt(site.callee).kind) { .Fn f => f, else => return null };
    const written = hir.fnAt(function);
    if ((written.kind != .Expr && written.kind != .Arrow) || site.chain != .No) return null;
    const body = switch (written.body) { .Block b => b, else => return null };
    const args = hir.ids(site.args);
    if (args.len != 1) return null;
    const argument = args[0];

    let literal = argument;
    let store: ExprId? = null;
    let stores: ExprId? = null;
    let named: SymbolId? = null;
    let own_names = std.array_list.Managed(ExprId).init(allocator);
    let own_names_moved = false;
    defer { if (!own_names_moved) own_names.deinit(); }
    let is_laid_on_exports = false;

    switch (hir.exprAt(argument).kind) {
        .Binary bin => {
            if (bin.op == .Or) {
                const variable = symbol_named_by(file, bin.left) ?? return null;
                named = variable;
                own_names.append(bin.left)?;
                literal = bin.right;
                while (assign := plain_assignment(file, literal)) {
                    const target_sym = symbol_named_by(file, assign.target);
                    if (target_sym != null && target_sym.? == variable && store == null) {
                        store = assign.target;
                        own_names.append(assign.target)?;
                    } else if (!is_member_of_exports(file, assign.target)) {
                        return null;
                    } else {
                        is_laid_on_exports = true;
                    }
                    literal = assign.value;
                }
                if ((store == null && literal != bin.right) || !is_undefined_until(file, variable, store, call)) {
                    return null;
                }
                if (store != null) stores = bin.right;
            }
        }
        else => {},
    }

    switch (hir.exprAt(literal).kind) {
        .Object properties => { if (properties.len() != 0) return null; }
        else => return null,
    }

    if (written.flags.contains(.ASYNC) ||
        written.flags.contains(.GENERATOR) ||
        written.params.len() != 1 ||
        bound.function_has_unusual_enum_flags(function))
    {
        return null;
    }

    const parameter = hir.paramAt(written.params.at(0)).pat;
    switch (hir.patAt(parameter).kind) { .Ident => {}, else => return null }
    const object = switch (bound.initialized_binding(parameter)) { .Symbol sym => sym, else => return null };

    let members = std.array_list.Managed(EnumMember).init(allocator);
    let members_moved = false;
    defer { if (!members_moved) members.deinit(); }
    let returns_object = false;
    for (stmt_id of hir.ids(body)) {
        if (returns_object) return null;
        switch (hir.stmtAt(stmt_id).kind) {
            .Expr expression => {
                const m = find_member_of_emitted_enum(file, expression, object) ?? return null;
                members.append(m)?;
            }
            .Return returned => {
                if (ret_expr := returned) {
                    const ret_sym = symbol_named_by(file, ret_expr);
                    if (ret_sym != null && ret_sym.? == object) {
                        returns_object = true;
                        continue;
                    }
                }
                return null;
            }
            else => return null,
        }
    }

    if (returns_object != (store == null) || members.items.len == 0) return null;

    let names = std.AutoHashMap(Atom, void).init(allocator);
    defer names.deinit();
    for (member of members.items) {
        if (!file.is_field_name(member.name) || file.is_name_on_object_prototype(member.name)) return null;
        if (names.contains(member.name)) return null;
        names.put(member.name, undefined)?;
    }

    let own_variable: OwnEnumVariable? = null;
    if (var_sym := named) {
        if (!is_laid_on_exports) {
            own_variable = OwnEnumVariable{ symbol: var_sym, mentions: own_names };
            own_names_moved = true;
        }
    }
    members_moved = true;
    return EmittedEnum{ function: function, literal: literal, stores: stores, members: members, own_variable: own_variable };
}

fn is_object_of_lookup(file: auto, name: ExprId): bool {
    const hir = file.hir;
    const bound = file.bound;
    const access = switch (bound.parent_of_expr(name)) {
        .Expr a => a,
        else => return false,
    };
    const is_object = switch (hir.exprAt(access).kind) {
        .Dot d => d.chain == .No && d.obj == name,
        .Index idx => idx.chain == .No && idx.obj == name,
        else => false,
    };
    const used = bound.outermost_type_assertion(hir, access);
    if (!is_object || bound.get_assignment_target(hir, used) != null) return false;
    return switch (bound.parent_of_expr(used)) {
        .Expr parent => switch (hir.exprAt(parent).kind) {
            .Unary u => u.op != .Delete,
            .Call call => hir.callAt(call).callee != used,
            .TaggedTemplate tmpl => hir.taggedTemplateAt(tmpl).callee != used,
            else => true,
        },
        else => true,
    };
}

pub fn list_enums_that_stay_as_born(allocator: std.mem.Allocator, file: auto): EnumsThatStayAsBorn! {
    const hir = file.hir;
    const expr_count: u32 = u32(hir.exprs.len);
    let own_names = std.AutoHashMap(ExprId, void).init(allocator);
    defer own_names.deinit();
    let listed = EnumsThatStayAsBorn.init(allocator);

    let call_idx: u32 = 0;
    while (call_idx < expr_count) : (call_idx += 1) {
        const is_written_fn_call = switch (hir.exprAt(call_idx).kind) {
            .Call site => switch (hir.exprAt(hir.callAt(site).callee).kind) {
                .Fn => true,
                else => false,
            },
            else => false,
        };
        if (!is_written_fn_call) continue;
        let found_opt = find_emitted_enum(allocator, file, call_idx)?;
        if (found_opt != null) {
            defer found_opt.?.~init();
            if (own_var := found_opt.?.own_variable) {
                for (expr_id of own_var.mentions.items) own_names.put(expr_id, undefined)?;
                let member_map = std.AutoHashMap(Atom, EnumConstant).init(allocator);
                for (member of found_opt.?.members.items) member_map.put(member.name, member.value)?;
                listed.put(own_var.symbol, member_map)?;
            }
        }
    }

    for (export_item of file.inputs.modules.exports(file.file)) {
        switch (export_item.binding) {
            .Variable exported => {
                if (exported.file == file.file) {
                    if (removed := listed.fetchRemove(exported.id)) {
                        let m = removed.value;
                        m.deinit();
                    }
                }
            }
            else => {},
        }
    }
    if (listed.count() == 0) return listed;

    let name_idx: u32 = 0;
    while (name_idx < expr_count) : (name_idx += 1) {
        if (variable := symbol_named_by(file, name_idx)) {
            if (listed.contains(variable) && !own_names.contains(name_idx) && !is_object_of_lookup(file, name_idx)) {
                if (removed := listed.fetchRemove(variable)) {
                    let m = removed.value;
                    m.deinit();
                }
            }
        }
    }
    return listed;
}

pub fn find_member_of_enum_that_stays_as_born(
    allocator: std.mem.Allocator,
    file: auto,
    access: ExprId,
): EnumLookupMatch?! {
    const hir = file.hir;
    let object: ExprId = 0;
    let name: Atom = 0;
    switch (hir.exprAt(access).kind) {
        .Dot d => {
            if (d.chain != .No) return null;
            object = d.obj;
            name = d.name;
        }
        .Index idx => {
            if (idx.chain != .No) return null;
            switch (hir.exprAt(idx.index).kind) {
                .String s => { object = idx.obj; name = s; }
                else => return null,
            }
        }
        else => return null,
    }
    const variable = symbol_named_by(file, object) ?? return null;
    if (file.bound.binding_kind(variable) != .Var || file.bound.stores_to(variable).len > 1) return null;
    if (!file.has_enums_that_stay_as_born()) {
        file.set_enums_that_stay_as_born(list_enums_that_stay_as_born(allocator, file)?);
    }
    if (value := file.lookup_enum_that_stays_as_born(variable, name)) {
        return EnumLookupMatch{ variable: variable, value: value };
    }
    return null;
}

pub fn find_emitted_enum_born_at(allocator: std.mem.Allocator, file: auto, literal: ExprId): EmittedEnum?! {
    const hir = file.hir;
    const bound = file.bound;
    let call = literal;
    while (true) {
        switch (hir.exprAt(call).kind) {
            .Call => break,
            else => {},
        }
        const is_on_the_way = call == literal || switch (hir.exprAt(call).kind) {
            .Assign => true,
            .Binary bin => bin.op == .Or,
            else => false,
        };
        const parent = switch (bound.parent_of_expr(call)) {
            .Expr p => p,
            else => return null,
        };
        if (!is_on_the_way) return null;
        call = parent;
    }
    let found_opt = find_emitted_enum(allocator, file, call)?;
    if (found_opt != null) {
        if (found_opt.?.literal == literal) return found_opt;
        found_opt.?.~init();
    }
    return null;
}

pub fn lower_call_of_emitted_enum(lowering: auto, found: *const EmittedEnum): ValueId {
    lowering.count_function(found.function);
    if (stores := found.stores) {
        lowering.lower_expression_for_effect(stores);
        return lowering.builder.@"undefined"();
    }
    return lowering.lower_expression(found.literal);
}

pub fn lower_object_of_emitted_enum(
    allocator: std.mem.Allocator,
    lowering: auto,
    found: *const EmittedEnum,
): ValueId! {
    const hir = lowering.file.hir;
    let keys = std.array_list.Managed(lowering.file.NameKindPair).init(allocator);
    defer keys.deinit();
    for (member of found.members.items) {
        keys.append(lowering.file.make_field_name_pair(lowering.file.name_key(member.name)))?;
    }
    const layout = lowering.file.layout_of_names(found.literal, keys.items);
    let entries = std.array_list.Managed(EnumEntryPair).init(allocator);
    defer entries.deinit();
    for (member of found.members.items) {
        entries.append(EnumEntryPair{ key: EnumConstant.String(member.name), value: member.value })?;
        if (member.is_named_under_value) {
            entries.append(EnumEntryPair{ key: member.value, value: EnumConstant.String(member.name) })?;
        }
    }
    lowering.set_position(hir.exprAt(found.literal).pos);
    return lowering.lower_data_of_object(found.literal, layout, entries.items);
}
