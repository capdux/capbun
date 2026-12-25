// Source: bun-v1.5.0 src/aot/lower/definitions_of_getters.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import known_helpers_mod from "../known_helpers/mod.cp";
import call_mod from "./call.cp";
import function_mod from "./function.cp";
import member_mod from "./member.cp";
import object_mod from "./object.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FunctionKind = ir_gen.FunctionKind;
pub const FunctionSyntax = ir_gen.FunctionSyntax;
pub const FunctionId = ir_ids.FunctionId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const EntryArguments = function_mod.EntryArguments;
pub const PropertyName = member_mod.PropertyName;
pub const Helper = known_helpers_mod.Helper;
pub const Shape = known_helpers_mod.Shape;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const EXPR_NONE: ExprId = std.math.maxInt(u32);

pub enum Descriptor {
    Fixed,
    Configurable,
    ConfigurableWithSetter,
}

pub struct GetterExprEntry { name: Atom, getter: ExprId }

pub struct GetterFnEntry { name: Atom, getter: FnId }

pub struct DefinitionOfGetters {
    object: ExprId,
    getters: std.array_list.Managed(GetterExprEntry),
    descriptor: Descriptor,

    ~init() {
        _.getters.deinit();
    }
}

pub struct CopyOfGetters {
    helper: FnId,
    getters: std.array_list.Managed(GetterFnEntry),

    ~init() {
        _.getters.deinit();
    }
}

struct PositionedLiteral { pos: u32, literal: ExprId }

struct DescriptorMatch { lists_lacking: bool, descriptor: Descriptor }

struct MemberEntry { key: PropertyKeyId, value: ValueId }

struct MemberKindEntry { key: PropertyKeyId, kind: u8 }

fn find_shape_of_helper_called(file: auto, callee: ExprId): Shape? {
    const files = file.queries.files();
    const helpers = file.inputs.known_helpers;
    if (known := helpers.certain_callee(files, file.file, callee)) { return known.shape; }
    if (known := helpers.callee_defined_ahead(files, file.file, callee)) { return known.shape; }
    const wrapped = file.inputs.modules.wrapped();
    if (known := wrapped.helper_of_member(files, file.file, callee)) { return known.shape; }
    return null;
}

fn find_plain_call(file: auto, expression: ExprId): u32? {
    const stripped = file.skip_type_syntax(expression);
    switch (file.hir.exprAt(stripped).kind) {
        .Call call_id => {
            const call_data = file.hir.callAt(call_id);
            if (call_data.chain != .No) return null;
            for (arg of file.hir.ids(call_data.args)) {
                switch (file.hir.exprAt(arg).kind) {
                    .Spread => return null,
                    else => {},
                }
            }
            return call_id;
        },
        else => return null,
    }
}

fn named_symbol(file: auto, expression: ExprId): SymbolId? {
    const stripped = file.skip_type_syntax(expression);
    switch (file.hir.exprAt(stripped).kind) {
        .Ident => {
            switch (file.bound.binding(stripped)) {
                .Symbol sym => return sym,
                else => return null,
            }
        },
        else => return null,
    }
}

fn names_exports(file: auto, expression: ExprId): bool {
    const stripped = file.skip_type_syntax(expression);
    switch (file.hir.exprAt(stripped).kind) {
        .Ident => { return file.bound.is_commonjs_exports(stripped); },
        else => return false,
    }
}

fn list_getters_of_literal(
    file: auto,
    allocator: std.mem.Allocator,
    literal: ExprId,
): std.array_list.Managed(GetterExprEntry)? {
    const hir = file.hir;
    const stripped = file.skip_type_syntax(literal);
    switch (hir.exprAt(stripped).kind) {
        .Object properties => {
            let getters = std.array_list.Managed(GetterExprEntry).init(allocator);
            errdefer getters.deinit();
            let names = std.AutoHashMap(Atom, void).init(allocator);
            defer names.deinit();

            let idx: usize = 0;
            while (idx < properties.len) : (idx += 1) {
                const prop_id = properties.at(idx);
                const prop = hir.propAt(prop_id);
                const key_kind = hir.runtime_property_key(prop_id);
                let name: Atom = 0;
                switch (key_kind) {
                    .Name atom_name => { name = atom_name; },
                    else => {
                        getters.deinit();
                        return null;
                    },
                }
                let is_function = false;
                switch (hir.exprAt(file.skip_type_syntax(prop.value)).kind) { .Fn => { is_function = true; }, else => {}, }
                const key = file.name_key(name);
                if (prop.kind != .Init
                    || !is_function
                    || hir.is_proto_setter(prop)
                    || file.find_element_index(key) != null
                    || names.contains(name))
                {
                    getters.deinit();
                    return null;
                }
                names.put(name, {}) catch { getters.deinit(); return null; };
                getters.append(GetterExprEntry{ name: name, getter: prop.value }) catch { getters.deinit(); return null; };
            }
            return getters;
        },
        else => return null,
    }
}

fn find_statement_of(file: auto, expression: ExprId): StmtId? {
    let cur = expression;
    while (true) {
        switch (file.bound.parent_of_expr(cur)) {
            .Expr outer => {
                if (outer == EXPR_NONE) { return null; }
                const operand_opt = file.hir.type_assertion_operand(outer);
                if (operand := operand_opt) {
                    if (operand != cur) { return null; }
                } else { return null; }
                cur = outer;
            },
            .Stmt stmt_id => return stmt_id,
            else => return null,
        }
    }
}

fn find_statement_in_order(file: auto, expression: ExprId, target: SymbolId): StmtId? {
    const hir = file.hir;
    let cur = expression;
    while (true) {
        switch (file.bound.parent_of_expr(cur)) {
            .Expr outer => {
                if (outer == EXPR_NONE) { return null; }
                let is_in_order = false;
                switch (hir.exprAt(outer).kind) {
                    .Binary b => {
                        if (b.op == .Comma) {
                            is_in_order = (b.left == cur) || calls_helpers_alone(file, b.left, target);
                        } else {
                            if (op_expr := hir.type_assertion_operand(outer)) { is_in_order = op_expr == cur; }
                        }
                    },
                    else => {
                        if (op_expr := hir.type_assertion_operand(outer)) { is_in_order = op_expr == cur; }
                    },
                }
                if (!is_in_order) { return null; }
                cur = outer;
            },
            .Stmt stmt_id => {
                switch (hir.stmtAt(stmt_id).kind) {
                    .Expr, .Return => return stmt_id,
                    else => return null,
                }
            },
            else => return null,
        }
    }
}

fn is_prop_function(hir: auto, prop: auto): bool {
    let has_name_key = false;
    switch (prop.key) { .Name => { has_name_key = true; }, else => {}, }
    if (!has_name_key) { return false; }
    if (prop.kind != .Init && prop.kind != .Method) { return false; }
    switch (hir.exprAt(prop.value).kind) { .Fn => return true, else => return false, }
}

fn calls_helpers_alone(file: auto, expression: ExprId, target: SymbolId): bool {
    const hir = file.hir;
    const stripped = file.skip_type_syntax(expression);
    switch (hir.exprAt(stripped).kind) {
        .Binary b => {
            if (b.op == .Comma) {
                return calls_helpers_alone(file, b.left, target)
                    && calls_helpers_alone(file, b.right, target);
            }
        },
        else => {},
    }
    const call_id_opt = find_plain_call(file, stripped);
    if (call_id_opt == null) return false;
    const call_data = hir.callAt(call_id_opt.?);
    const args = hir.ids(call_data.args);
    if (args.len == 0) { return false; }
    const obj_sym_opt = named_symbol(file, args[0]);
    if (obj_sym_opt == null) { return false; }
    const object = obj_sym_opt.?;

    let runs_no_code = true;
    let arg_idx: usize = 1;
    while (arg_idx < args.len) : (arg_idx += 1) {
        const table_expr = args[arg_idx];
        switch (hir.exprAt(table_expr).kind) {
            .Object entries => {
                let prop_idx: usize = 0;
                while (prop_idx < entries.len) : (prop_idx += 1) {
                    if (!is_prop_function(hir, hir.propAt(entries.at(prop_idx)))) {
                        runs_no_code = false;
                        break;
                    }
                }
            },
            else => { runs_no_code = false; },
        }
        if (!runs_no_code) { break; }
    }

    const shape_opt = find_shape_of_helper_called(file, call_data.callee);
    if (shape := shape_opt) {
        const helper = shape.helper();
        if (helper == Helper.MarkAsModule) {
            return runs_no_code && (object == target || begins_as_empty_object(file, object));
        }
        if (helper == Helper.Export) {
            return runs_no_code && object != target && begins_as_empty_object(file, object);
        }
    }
    return false;
}

fn is_empty_object_expr(hir: auto, expr_id: ExprId): bool {
    switch (hir.exprAt(expr_id).kind) {
        .Object properties => return properties.len == 0,
        else => return false,
    }
}

fn begins_as_empty_object(file: auto, object: SymbolId): bool {
    switch (file.bound.binding_initializer(file.hir, object)) {
        .Expression value => {
            return is_empty_object_expr(file.hir, value)
                && file.bound.is_stable_binding(object)
                && !file.bound.is_visible_to_eval(object);
        },
        else => return false,
    }
}

fn leaves_names_alone(file: auto, statement: StmtId, target: SymbolId): bool {
    const hir = file.hir;
    switch (hir.stmtAt(statement).kind) {
        .Directive, .Empty, .Fn => return true,
        .Var declarations => {
            let idx: usize = 0;
            while (idx < declarations.len) : (idx += 1) {
                const decl_id = declarations.at(idx);
                const decl = hir.varDeclAt(decl_id);
                switch (hir.patAt(decl.pat).kind) { .Ident => {}, else => return false, }
                const init_val = decl.init;
                if (init_val != EXPR_NONE) {
                    const ok_empty = is_empty_object_expr(hir, init_val);
                    let ok_fn = false;
                    switch (hir.exprAt(init_val).kind) { .Fn => { ok_fn = true; }, else => {}, }
                    if (!ok_empty && !ok_fn) { return false; }
                }
            }
            return true;
        },
        .Expr expression => return calls_helpers_alone(file, expression, target),
        else => return false,
    }
}

pub struct StmtRange { start: u32, len: u32 }

fn list_statements_of(file: auto, parent: auto): StmtRange? {
    switch (parent) {
        .File => return file.hir.body,
        .FnBody function_id => {
            switch (file.hir.fnAt(function_id).body) {
                .Block statements => return statements,
                else => return null,
            }
        },
        .Stmt block_id => {
            switch (file.hir.stmtAt(block_id).kind) {
                .Block statements => return statements,
                else => return null,
            }
        },
        else => return null,
    }
}

fn is_target_fresh(file: auto, target: SymbolId, call: ExprId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let value: ExprId = EXPR_NONE;
    switch (bound.binding_initializer(hir, target)) { .Expression expr_val => { value = expr_val; }, else => return false, }
    if (!is_empty_object_expr(hir, value)) { return false; }
    let decl_idx: usize = 0;
    switch (bound.parent_of_expr(value)) { .VarInit decl_id => { decl_idx = decl_id.idx(); }, else => return false, }
    if (!bound.is_stable_binding(target) || bound.is_visible_to_eval(target)) { return false; }
    const declared = bound.var_stmt[decl_idx];
    if (!leaves_names_alone(file, declared, target)) { return false; }
    const home = bound.parent_of_stmt(declared);
    let used = find_statement_in_order(file, call, target);
    while (true) {
        if (used == null) { return false; }
        const statement = used.?;
        const parent = bound.parent_of_stmt(statement);
        const statements_opt = list_statements_of(file, parent);
        if (statements_opt == null) { return false; }
        const stmt_ids = hir.ids(statements_opt.?);
        const is_home = parent.eql(home);
        let saw_declared = !is_home;
        for (it of stmt_ids) {
            if (it == statement) { break; }
            if (!saw_declared) {
                if (it == declared) { saw_declared = true; }
                continue;
            }
            if (!leaves_names_alone(file, it, target)) { return false; }
        }
        if (is_home) { return saw_declared; }
        let fn_id: FnId = 0;
        switch (parent) { .FnBody f => { fn_id = f; }, else => return false, }
        let written: ExprId = EXPR_NONE;
        switch (bound.fns[fn_id].owner) { .Expr e => { written = e; }, else => return false, }
        const fn_node = hir.fnAt(fn_id);
        if (fn_node.is_async_or_generator() || !bound.is_called_only_where_written(hir, fn_id)) { return false; }
        let callee = written;
        let around: ExprId = EXPR_NONE;
        while (true) {
            switch (bound.parent_of_expr(callee)) {
                .Expr outer => {
                    if (outer == EXPR_NONE) { return false; }
                    const op_opt = hir.type_assertion_operand(outer);
                    if (op_opt == null || op_opt.? != callee) {
                        around = outer;
                        break;
                    }
                    callee = outer;
                },
                else => return false,
            }
        }
        const around_call_opt = find_plain_call(file, around);
        if (around_call_opt == null) return false;
        const around_call = hir.callAt(around_call_opt.?);
        if (around_call.callee != callee || !around_call.args.is_empty()) { return false; }
        used = find_statement_in_order(file, around, target);
    }
}

fn match_getter_descriptor(shape: Shape): DescriptorMatch? {
    return switch (shape) {
        .ExportDefinesGetters => DescriptorMatch{ lists_lacking: false, descriptor: Descriptor.Fixed },
        .ExportDefinesConfigurableGetters => DescriptorMatch{ lists_lacking: false, descriptor: Descriptor.Configurable },
        .ExportDefinesGettersAndBoundSetters => DescriptorMatch{ lists_lacking: false, descriptor: Descriptor.ConfigurableWithSetter },
        .ExportGettersIfMissing => DescriptorMatch{ lists_lacking: true, descriptor: Descriptor.Fixed },
        else => null,
    };
}

fn find_getters_to_define(file: auto, allocator: std.mem.Allocator, call: ExprId): DefinitionOfGetters? {
    const hir = file.hir;
    const site_opt = find_plain_call(file, call);
    if (site_opt == null) return null;
    const site = hir.callAt(site_opt.?);
    if (site.args.len() != 2) { return null; }
    const object = hir.id_at(site.args, 0);
    const literal = hir.id_at(site.args, 1);
    switch (hir.exprAt(file.skip_type_syntax(literal)).kind) { .Object => {}, else => return null, }
    let shape_opt = find_shape_of_helper_called(file, site.callee);
    if (shape_opt == null) {
        const helpers = file.inputs.known_helpers;
        const files = file.queries.files();
        if (known := helpers.known_callee_in_any_file(files, file.file, site.callee)) { shape_opt = known.shape; }
    }
    if (shape_opt == null) { return null; }
    const desc_match_opt = match_getter_descriptor(shape_opt.?);
    if (desc_match_opt == null) { return null; }
    const desc_match = desc_match_opt.?;
    const target = named_symbol(file, object);
    if (target == null && !names_exports(file, object)) { return null; }
    if (file.inputs.options.counts_executions || file.inputs.names_lie_on_object_prototype()) { return null; }
    if (desc_match.lists_lacking) {
        if (sym := target) {
            if (!is_target_fresh(file, sym, call)) { return null; }
        } else { return null; }
    }
    const getters_opt = list_getters_of_literal(file, allocator, literal);
    if (getters_opt == null) { return null; }
    let getters = getters_opt.?;
    const es_module_atom = file.known_es_module_atom();
    for (entry of getters.items) {
        if (entry.name == es_module_atom) { getters.deinit(); return null; }
    }
    return DefinitionOfGetters{ object: object, getters: move getters, descriptor: desc_match.descriptor };
}

fn find_getter_of_copies(file: auto, callee: ExprId): FnId? {
    const helpers = file.inputs.known_helpers;
    const known_opt = helpers.certain_callee(file.queries.files(), file.file, callee);
    if (known_opt == null) { return null; }
    const known = known_opt.?;
    if (known.shape != Shape.ToCommonJsCopiesOntoNewMarkedObject) { return null; }
    let found_getter: FnId? = null;
    let found_count: usize = 0;
    for (reference of known.references) {
        switch (reference) {
            .Helper h => {
                const binding_opt = helpers.binding(file.file, h.symbol);
                if (binding_opt == null) { continue; }
                const binding = binding_opt.?;
                if (binding.functions.len != 1) { continue; }
                const copy_opt = helpers.function(file.file, binding.functions[0].definition);
                if (copy_opt == null) { continue; }
                const copy = copy_opt.?;
                if (copy.functions.len != 2) { continue; }
                const getter = copy.functions[1];
                const fn_node = file.hir.fnAt(getter);
                let is_expr_body = false;
                switch (fn_node.body) { .Expr => { is_expr_body = true; }, else => {}, }
                const is_read = fn_node.kind == .Arrow && fn_node.params.is_empty() && is_expr_body;
                if (is_read && copy.shape == Shape.CopyPropertiesDefinesGettersForOwnNamesTheTargetLacks) {
                    found_getter = getter;
                    found_count += 1;
                }
            },
            else => {},
        }
    }
    if (found_count == 1) { return found_getter; }
    return null;
}

fn find_plain_arrow(file: auto, getter: ExprId): FnId? {
    const stripped = file.skip_type_syntax(getter);
    switch (file.hir.exprAt(stripped).kind) {
        .Fn function_id => {
            const fn_node = file.hir.fnAt(function_id);
            const is_plain = fn_node.kind == .Arrow
                && !fn_node.is_async_or_generator()
                && file.scopes.captures_for_source(file.file, function_id).len == 0;
            if (is_plain) { return function_id; }
            return null;
        },
        else => return null,
    }
}

fn runs_first_in(file: auto, call: ExprId, statement: StmtId): bool {
    const hir = file.hir;
    let value: ExprId = EXPR_NONE;
    switch (hir.stmtAt(statement).kind) {
        .Expr expr_val => { value = expr_val; },
        .Var declarations => { value = hir.varDeclAt(declarations.at(0)).init; },
        else => return false,
    }
    while (value != EXPR_NONE && value != call) {
        switch (hir.exprAt(value).kind) {
            .Assign assign => {
                if (assign.op != null) { return false; }
                switch (hir.exprAt(assign.target).kind) {
                    .Ident => { value = assign.value; },
                    .Dot dot => {
                        let is_non_free_ident = false;
                        switch (hir.exprAt(dot.obj).kind) {
                            .Ident => {
                                if (sb := file.bound.static_binding(dot.obj)) { is_non_free_ident = sb != .Free; }
                            },
                            else => {},
                        }
                        if (!is_non_free_ident) { return false; }
                        value = assign.value;
                    },
                    else => return false,
                }
            },
            .Binary b => {
                if (b.op == .Comma) {
                    value = b.left;
                } else { value = hir.type_assertion_operand(value) ?? EXPR_NONE; }
            },
            else => { value = hir.type_assertion_operand(value) ?? EXPR_NONE; },
        }
    }
    return value == call;
}

fn runs_helpers_alone(file: auto, target: SymbolId, declared: StmtId, copied_by: StmtId): bool {
    const hir = file.hir;
    const body_stmts = hir.ids(hir.body);
    let in_range = false;
    for (stmt_id of body_stmts) {
        if (!in_range) {
            if (stmt_id == declared) {
                in_range = true;
            } else { continue; }
        }
        if (stmt_id == copied_by) { break; }
        if (leaves_names_alone(file, stmt_id, target)) { continue; }
        switch (hir.stmtAt(stmt_id).kind) {
            .Expr expression => {
                const call_opt = find_plain_call(file, expression);
                if (call_opt == null) return false;
                const call_data = hir.callAt(call_opt.?);
                const args = hir.ids(call_data.args);
                if (args.len == 0) { return false; }
                const sym_opt = named_symbol(file, args[0]);
                const shape_opt = find_shape_of_helper_called(file, call_data.callee);
                if (sym_opt == null || sym_opt.? != target) { return false; }
                if (shape_opt == null || shape_opt.? != Shape.ExportDefinesGetters) { return false; }
            },
            else => return false,
        }
    }
    return true;
}

fn sort_positioned_literals(items: []PositionedLiteral) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].pos > key.pos) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn find_getters_to_copy(file: auto, allocator: std.mem.Allocator, call: ExprId): CopyOfGetters? {
    const hir = file.hir;
    const bound = file.bound;
    const site_opt = find_plain_call(file, call);
    if (site_opt == null) return null;
    const site = hir.callAt(site_opt.?);
    if (site.args.len() != 1) { return null; }
    const helper_opt = find_getter_of_copies(file, site.callee);
    if (helper_opt == null) { return null; }
    const helper = helper_opt.?;
    if (file.inputs.options.counts_executions || file.inputs.names_lie_on_object_prototype()) { return null; }
    const target_opt = named_symbol(file, hir.id_at(site.args, 0));
    if (target_opt == null) { return null; }
    const target = target_opt.?;
    let value: ExprId = EXPR_NONE;
    switch (bound.binding_initializer(hir, target)) { .Expression expr_val => { value = expr_val; }, else => return null, }
    let decl_idx: usize = 0;
    switch (bound.parent_of_expr(value)) { .VarInit decl_id => { decl_idx = decl_id.idx(); }, else => return null, }
    const copied_by_opt = bound.statement_of_expr(call);
    if (copied_by_opt == null) { return null; }
    const copied_by = copied_by_opt.?;
    const declared = bound.var_stmt[decl_idx];
    const is_new = is_empty_object_expr(hir, value)
        && bound.is_stable_binding(target)
        && !bound.is_visible_to_eval(target)
        && bound.parent_of_stmt(declared) == .File
        && bound.parent_of_stmt(copied_by) == .File
        && hir.exprAt(value).end <= hir.stmtAt(copied_by).start
        && !file.compiled.analysis.reads_symbol_without_expression(hir, bound, target);
    if (!is_new) { return null; }
    const helpers_only = runs_first_in(file, call, copied_by)
        && runs_helpers_alone(file, target, declared, copied_by);

    let literals = std.array_list.Managed(PositionedLiteral).init(allocator);
    defer literals.deinit();

    let mention_idx: usize = 0;
    while (mention_idx < hir.exprs.len) : (mention_idx += 1) {
        const mention: ExprId = u32(mention_idx);
        if (!bound.is_evaluated_ident(mention)
            || !bound.is_symbol_binding(mention, target)
            || file.decisions().is_dead_expr(mention)
            || (helpers_only && hir.exprAt(mention).pos >= hir.stmtAt(copied_by).loc.end))
        {
            continue;
        }
        const argument = bound.outermost_type_assertion(hir, mention);
        let user: ExprId = EXPR_NONE;
        switch (bound.parent_of_expr(argument)) { .Expr u => { user = u; }, else => return null, }
        if (user == call) { continue; }
        const user_site_opt = find_plain_call(file, user);
        if (user_site_opt == null) return null;
        const user_site = hir.callAt(user_site_opt.?);
        const arguments = hir.ids(user_site.args);
        const stmt_opt = find_statement_of(file, user);
        if (stmt_opt == null || arguments.len == 0 || arguments[0] != argument) { return null; }
        const stmt_id = stmt_opt.?;
        switch (hir.stmtAt(stmt_id).kind) { .Expr => {}, else => return null, }
        if (bound.parent_of_stmt(stmt_id) != .File
            || hir.exprAt(user).pos < hir.exprAt(value).end)
        {
            return null;
        }
        const shape_opt = find_shape_of_helper_called(file, user_site.callee);
        if (shape_opt == null) { return null; }
        const shape = shape_opt.?;
        if (shape == Shape.ExportDefinesGetters
            && arguments.len == 2
            && hir.exprAt(user).end <= hir.stmtAt(copied_by).start)
        {
            literals.append(PositionedLiteral{
                pos: hir.exprAt(user).pos,
                literal: arguments[1],
            }) catch return null;
        } else if (shape == Shape.ReExportCopiesAllButDefault
            && hir.exprAt(user).pos >= hir.stmtAt(copied_by).loc.end)
        {
            // Allowed post-copy re-export
        } else { return null; }
    }

    sort_positioned_literals(literals.items);
    let getters = std.array_list.Managed(GetterFnEntry).init(allocator);
    errdefer getters.deinit();
    let names = std.AutoHashMap(Atom, void).init(allocator);
    defer names.deinit();
    names.put(file.known_es_module_atom(), {}) catch { getters.deinit(); return null; };

    for (entry of literals.items) {
        const lit_getters_opt = list_getters_of_literal(file, allocator, entry.literal);
        if (lit_getters_opt == null) { getters.deinit(); return null; }
        let lit_getters = lit_getters_opt.?;
        defer lit_getters.deinit();
        for (item of lit_getters.items) {
            if (names.contains(item.name)) { getters.deinit(); return null; }
            names.put(item.name, {}) catch { getters.deinit(); return null; };
            const arrow_opt = find_plain_arrow(file, item.getter);
            if (arrow_opt == null) { getters.deinit(); return null; }
            getters.append(GetterFnEntry{ name: item.name, getter: arrow_opt.? }) catch { getters.deinit(); return null; };
        }
    }
    return CopyOfGetters{ helper: helper, getters: move getters };
}

fn declare_export_setter(file: auto, call: ExprId): FunctionId {
    return file.declare_export_setter_function(call);
}

pub fn lower_copied_getter(file: auto, function_id: FunctionId, helper: FnId, getter: FnId) {
    const entered = file.reference_source_function(file.file, getter);
    let lowering = file.begin_function_lowering(function_id);
    switch (lowering.file.hir.fnAt(helper).body) {
        .Expr read_expr => { lowering.set_position(lowering.file.hir.exprAt(read_expr).pos); },
        else => {},
    }
    const result = lowering.emit_direct_call(entered, EntryArguments.empty());
    lowering.emit_return(result, null);
    lowering.finish();
}

pub fn try_lower_definition_of_getters(lowering: auto, allocator: std.mem.Allocator, call: ExprId): ValueId? {
    const def_opt = find_getters_to_define(lowering.file, allocator, call);
    if (def_opt == null) { return null; }
    let def = def_opt.?;
    defer def.~init();

    const target = lowering.lower_expression(def.object);
    const enumerable = lowering.file.text_key(lowering.file.intern_bytes("enumerable"));
    const get_key = lowering.file.text_key(lowering.file.intern_bytes("get"));
    const configurable = lowering.file.text_key(lowering.file.intern_bytes("configurable"));
    const set_key = lowering.file.text_key(lowering.file.intern_bytes("set"));

    let setter_opt: FunctionId? = null;
    if (def.descriptor == Descriptor.ConfigurableWithSetter) {
        setter_opt = declare_export_setter(lowering.file, call);
    }

    for (entry of def.getters.items) {
        const key = PropertyName{ Constant: lowering.file.name_key(entry.name) };
        const function_val = lowering.lower_named_evaluation(entry.getter, key);
        lowering.set_position(lowering.file.hir.exprAt(call).pos);
        const yes = lowering.builder.boolean(true);

        let members_buf: [4]MemberEntry = undefined;
        let members_len: usize = 2;
        members_buf[0] = MemberEntry{ key: enumerable, value: yes };
        members_buf[1] = MemberEntry{ key: get_key, value: function_val };
        if (def.descriptor != Descriptor.Fixed) {
            members_buf[members_len] = MemberEntry{ key: configurable, value: yes };
            members_len += 1;
        }
        if (setter_fn := setter_opt) {
            const empty_caps: [0]ValueId = undefined;
            const setter_val = lowering.builder.new_closure(setter_fn, empty_caps[0..0]);
            members_buf[members_len] = MemberEntry{ key: set_key, value: setter_val };
            members_len += 1;
        }
        emit_definition(lowering, target, entry.name, members_buf[0..members_len]);
    }
    lowering.file.known_helpers_lowered.calls += 1;
    return lowering.builder.@"undefined"();
}

fn emit_definition(lowering: auto, target: ValueId, name: Atom, members: []const MemberEntry) {
    let kinds_buf: [4]MemberKindEntry = undefined;
    let idx: usize = 0;
    while (idx < members.len) : (idx += 1) {
        kinds_buf[idx] = MemberKindEntry{ key: members[idx].key, kind: 0 };
    }
    const layout = lowering.file.untyped_layout(kinds_buf[0..members.len]);
    const define = lowering.emit_builtin_itself(BuiltinId.ObjectDefineProperty);
    const holder = lowering.emit_builtin_itself(BuiltinId.Object);
    let descriptor = lowering.begin_object(layout);
    for (member of members) {
        lowering.add_property(*descriptor, PropertyName{ Constant: member.key }, member.value, null);
    }
    const descriptor_val = object_mod.finish_object(lowering, move descriptor);
    const written = lowering.builder.string(lowering.file.intern_atom(name));
    const args: [3]ValueId = [target, written, descriptor_val];
    * = call_mod.emit_call(lowering, define, holder, args[0..3]);
}

pub fn try_lower_copy_of_getters(lowering: auto, allocator: std.mem.Allocator, call: ExprId): ValueId? {
    const copy_opt = find_getters_to_copy(lowering.file, allocator, call);
    if (copy_opt == null) { return null; }
    let copied = copy_opt.?;
    defer copied.~init();

    const enumerable = lowering.file.text_key(lowering.file.intern_bytes("enumerable"));
    const get_key = lowering.file.text_key(lowering.file.intern_bytes("get"));
    const value_key = lowering.file.text_key(lowering.file.intern_bytes("value"));
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const empty_kinds: [0]MemberKindEntry = undefined;
    const layout = lowering.file.untyped_layout_made_at(empty_kinds[0..0], call);
    let copy_obj = lowering.begin_object(layout);
    const copy_val = object_mod.finish_object(lowering, move copy_obj);
    const yes = lowering.builder.boolean(true);
    const mark_member: [1]MemberEntry = [MemberEntry{ key: value_key, value: yes }];
    emit_definition(lowering, copy_val, lowering.file.known_es_module_atom(), mark_member[0..1]);

    const empty_caps: [0]ValueId = undefined;
    for (entry of copied.getters.items) {
        const declared = lowering.file.declare_copied_getter_function(copied.helper, entry.getter);
        const function_val = lowering.builder.new_closure(declared, empty_caps[0..0]);
        const getter_members: [2]MemberEntry = [
            MemberEntry{ key: get_key, value: function_val },
            MemberEntry{ key: enumerable, value: yes },
        ];
        emit_definition(lowering, copy_val, entry.name, getter_members[0..2]);
    }
    lowering.file.known_helpers_lowered.calls += 1;
    return copy_val;
}
