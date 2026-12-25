// Source: bun-v1.5.0 src/aot/lower/statement/declarations.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const SymbolId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const VarDeclId = u32;
pub const FileId = u32;
pub const LocalVariable = u32;

pub struct Sym {
    file: FileId,
    id: SymbolId,
}

pub struct IdList {
    start: u32,
    len: u32,

    static fn empty(): IdList {
        return IdList{ start: 0, len: 0 };
    }

    fn is_empty(): bool {
        return _.len == 0;
    }
}

pub struct PrintedStmtResult {
    stmt: StmtId,
    behind: IdList,
}

pub struct ReturnRowResult {
    behind: IdList,
    row: std.array_list.Managed(SymbolId),

    ~init() {
        _.row.deinit();
    }
}

pub struct MarkedTarget {
    held: LocalVariable,
    done: BlockId,
}

fn find_variable_named_once(file: auto, decl_id: VarDeclId): SymbolId? {
    const hir = file.hir;
    const bound = file.bound;
    const decl_node = hir.varDeclAt(decl_id);
    const kind = bound.variable_kind(hir, decl_id);
    const is_ident = switch (hir.patAt(decl_node.pat).kind) {
        .Ident => true,
        else => false,
    };
    const is_plain = (kind == .Let || kind == .Const)
        && is_ident
        && decl_node.init.is_some()
        && !decl_node.flags.is_ambient_or_export();
    if (!is_plain) return null;
    switch (bound.initialized_binding(decl_node.pat)) {
        .Symbol symbol => {
            if (file.scopes.is_named_once(symbol) && !bound.is_visible_to_eval(symbol)) {
                return symbol;
            }
            return null;
        }
        else => return null,
    }
}

fn find_printed_statement(file: auto, list: IdList): PrintedStmtResult? {
    const hir = file.hir;
    let index: usize = 0;
    for (statement of hir.ids(list)) {
        const is_ignored = switch (hir.stmtAt(statement).kind) {
            .Empty => true,
            .Interface => true,
            .TypeAlias => true,
            else => false,
        };
        if (!is_ignored) {
            const behind = file.statements_behind(list, @as(u32, @intCast(index)));
            return PrintedStmtResult{
                stmt: hir.id_at(list, index),
                behind: behind,
            };
        }
        index += 1;
    }
    return null;
}

fn is_any_named_where_never_reached(
    allocator: std.mem.Allocator,
    file: auto,
    list: IdList,
    symbols: []const SymbolId,
): bool! {
    const hir = file.hir;
    const bound = file.bound;
    const decisions = file.decisions();
    let pending = std.array_list.Managed(@TypeOf(file.stmt_tree_node(0))).init(allocator);
    defer pending.deinit();
    for (it of hir.ids(list)) {
        if (decisions.is_dead_stmt(it)) {
            pending.append(file.stmt_tree_node(it))?;
        }
    }
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Expr expression => {
                switch (hir.exprAt(expression).kind) {
                    .Ident => {
                        switch (bound.binding(expression)) {
                            .Symbol symbol => {
                                for (s of symbols) {
                                    if (s == symbol) return true;
                                }
                            }
                            else => {}
                        }
                    }
                    else => {}
                }
            }
            else => {}
        }
        file.push_children(hir, node, *pending)?;
    }
    return false;
}

/// The statements behind the `return` that `first` hands its value on to, and the variables on the way there.
fn find_row_up_to_return(
    allocator: std.mem.Allocator,
    file: auto,
    first: VarDeclId,
    behind_in: IdList,
): ReturnRowResult?! {
    const hir = file.hir;
    const bound = file.bound;
    let behind = behind_in;
    let row = std.array_list.Managed(SymbolId).init(allocator);
    errdefer row.deinit();
    let next_opt: VarDeclId? = first;
    while (decl_id := next_opt) {
        const sym_opt = find_variable_named_once(file, decl_id);
        if (sym_opt == null) {
            row.deinit();
            return null;
        }
        const symbol = sym_opt.?;
        row.append(symbol)?;
        const decls = switch (hir.stmtAt(bound.var_stmt[@as(usize, decl_id)]).kind) {
            .Var d => d,
            else => {
                row.deinit();
                return null;
            }
        };
        const pos_opt = decls.position_of(@as(usize, decl_id));
        if (pos_opt == null) {
            row.deinit();
            return null;
        }
        const place = pos_opt.? + 1;
        next_opt = if (place < decls.len()) decls.at(place) else null;
        let value: ExprId = 0;
        if (next_decl := next_opt) {
            value = hir.varDeclAt(next_decl).init;
        } else {
            const printed_opt = find_printed_statement(file, behind);
            if (printed_opt == null) {
                row.deinit();
                return null;
            }
            const printed = printed_opt.?;
            behind = printed.behind;
            switch (hir.stmtAt(printed.stmt).kind) {
                .Return v => value = v,
                .Var next_decls => {
                    const first_next = next_decls.first();
                    if (first_next == null) {
                        row.deinit();
                        return null;
                    }
                    next_opt = first_next;
                    value = hir.varDeclAt(first_next.?).init;
                }
                else => {
                    row.deinit();
                    return null;
                }
            }
        }
        const val_opt = value.some();
        if (val_opt == null || !file.is_name_of(file.skip_type_syntax(val_opt.?), symbol)) {
            row.deinit();
            return null;
        }
    }
    return ReturnRowResult{ behind: behind, row: row };
}

/// A bundle made with --minify-syntax prints `const made = () => {}; return made;` as `return () => {};`,
/// where the function gets no name.
fn loses_name_at_return(
    allocator: std.mem.Allocator,
    file: auto,
    first: VarDeclId,
    behind: IdList,
): bool! {
    if (file.source != .Program || !file.inputs.options.removable.leaves_out_unread_names()) {
        return false;
    }
    const initializer = file.skip_type_syntax(file.hir.varDeclAt(first).init);
    const is_ident = switch (file.hir.exprAt(initializer).kind) {
        .Ident => true,
        else => false,
    };
    if (is_ident
        || file.is_class_named_by_its_declaration(initializer)
        || file.stands_as_written(file.hir.exprAt(initializer).pos))
    {
        return false;
    }
    const row_opt = find_row_up_to_return(allocator, file, first, behind)?;
    if (row_opt != null) {
        const res = row_opt.?;
        let owned_row = res.row;
        defer owned_row.deinit();
        return !is_any_named_where_never_reached(allocator, file, res.behind, owned_row.items)?;
    }
    return false;
}

pub fn lower_variable_declaration(allocator: std.mem.Allocator, func: auto, decl_id: VarDeclId)! {
    lower_variable_declaration_in_list(allocator, func, decl_id, IdList.empty())?;
}

pub fn lower_variable_declaration_in_list(
    allocator: std.mem.Allocator,
    func: auto,
    decl_id: VarDeclId,
    behind: IdList,
)! {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const decl_node = hir.varDeclAt(decl_id);
    if (decl_node.flags.is_ambient() || is_unread_export(func, decl_node.pat)) {
        return;
    }
    const left_out = func.file.inputs.library_functions.left_out_declarations();
    if (left_out.is_declarator_left_out(func.file.file, decl_id)) {
        if (init_val := decl_node.init.some()) {
            switch (hir.exprAt(init_val).kind) {
                .Class cls_id => func.lower_checks_of_left_out_class(cls_id),
                else => {}
            }
        }
        return;
    }
    const init_opt = decl_node.init.some();
    if (init_opt == null) {
        if (bound.variable_kind(hir, decl_id) == .Let) {
            initialize_let_to_undefined(func, decl_node.pat);
        }
        return;
    }
    const initializer = init_opt.?;
    if (initialize_holder(func, decl_node.pat, initializer) || initialize_holder_of_copy(allocator, func, decl_node.pat)?) {
        return;
    }
    if (leaves_function_unmade(func, decl_node.pat)) {
        return;
    }
    if (!behind.is_empty()) {
        func.note_closing_loop(decl_node.pat, initializer, behind);
    }
    if (maker := func.file.find_object_created_for_maker(decl_node.pat, initializer, behind)) {
        func.object_created_for_maker = maker.made;
        func.names_that_maker_stores_under = maker.names;
    }
    const dynamic_scope = bound.dynamic_lookup_scope_pat(decl_node.pat);
    const target_opt = if (dynamic_scope != null) func.resolve_pattern_target(decl_node.pat) else null;
    let value: ValueId = undefined;
    switch (hir.patAt(decl_node.pat).kind) {
        .Ident name => {
            if (is_container_member(func, decl_node.pat) && !func.file.is_class_named_by_its_declaration(initializer)) {
                value = func.lower_expression(initializer);
            } else if (target_opt == null && !func.drops_returned_value() && loses_name_at_return(allocator, func.file, decl_id, behind)?) {
                value = func.lower_expression(initializer);
            } else {
                const binding = bound.initialized_binding(decl_node.pat);
                const given_name = func.file.name_given_by_binding(binding, name);
                value = func.lower_named_evaluation(initializer, given_name);
            }
        }
        .Object => {
            if (func.file.find_destructured_module(initializer) != null) {
                value = func.lower_destructured_module(decl_node.pat, initializer);
            } else {
                const raw = func.lower_expression(initializer);
                const position = func.file.annotation_position(decl_node.ty);
                func.set_position(hir.patAt(decl_node.pat).pos);
                value = func.convert_initializer(raw, position, initializer);
            }
        }
        else => {
            const raw = func.lower_expression(initializer);
            const position = func.file.annotation_position(decl_node.ty);
            func.set_position(hir.patAt(decl_node.pat).pos);
            value = func.convert_initializer(raw, position, initializer);
        }
    }
    if (target := target_opt) {
        func.set_position(hir.patAt(decl_node.pat).pos);
        func.set_identifier_target(target, value, initializer);
    } else {
        func.bind_pattern(decl_node.pat, value, initializer);
    }
}

fn leaves_function_unmade(func: auto, pattern: PatId): bool {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const name: Atom = switch (hir.patAt(pattern).kind) {
        .Ident n => n,
        else => return false,
    };
    const binding = bound.initialized_binding(pattern);
    const symbol: SymbolId = switch (binding) {
        .Symbol s => s,
        else => return false,
    };
    const is_only_a_name = func.file.scopes.is_never_named(symbol)
        && !bound.is_visible_to_eval(symbol)
        && bound.symbol(symbol).parent.is_none()
        && bound.is_stable_binding(symbol)
        && !func.file.inputs.modules.commonjs().is_exported_binding(func.file.file, symbol);
    if (!is_only_a_name) return false;
    const fn_opt = func.file.find_function_that_initializes(hir, bound, symbol);
    if (fn_opt == null) return false;
    const given = func.file.name_given_by_binding(binding, name);
    func.declare_function_named_by(fn_opt.?, given);
    return true;
}

fn initialize_holder(func: auto, pattern: PatId, initializer: ExprId): bool {
    const file = func.file;
    const name: Atom = switch (file.hir.patAt(pattern).kind) {
        .Ident n => n,
        else => return false,
    };
    const symbol: SymbolId = switch (file.bound.initialized_binding(pattern)) {
        .Symbol s => s,
        else => return false,
    };
    const call_opt = file.inputs.modules.call_of_holder(file.file, symbol);
    if (call_opt == null) return false;
    const expr_id = call_opt.?.some() ?? initializer;
    const held = func.lower_expression(expr_id);
    func.set_position(func.file.hir.patAt(pattern).pos);
    func.initialize_converted_symbol(symbol, name, held);
    return true;
}

fn initialize_holder_of_copy(allocator: std.mem.Allocator, func: auto, pattern: PatId): bool! {
    const file = func.file;
    const hir = file.hir;
    const name: Atom = switch (hir.patAt(pattern).kind) {
        .Ident n => n,
        else => return false,
    };
    const symbol: SymbolId = switch (file.bound.initialized_binding(pattern)) {
        .Symbol s => s,
        else => return false,
    };
    const modules = file.inputs.modules;
    const answer_alone = modules.holder_of_answer(file.file, symbol);
    const pair_opt = answer_alone ?? modules.holder_of_copy(file.file, symbol);
    if (pair_opt == null) return false;
    const required = pair_opt.?.required;
    const copy = pair_opt.?.copy;
    const holder = Sym{ file: file.file, id: symbol };

    if (copy.wraps_unmarked_answer) {
        const inputs = file.inputs;
        if (inputs.options.counts_executions && inputs.sources.is_in_coverage_report(holder.file)) {
            return false;
        }
        const assigned: ExprId = switch (hir.exprAt(copy.written).kind) {
            .Cond c => switch (hir.exprAt(c.test).kind) {
                .Binary b => b.left,
                else => return false,
            },
            else => required,
        };
        const answer = func.lower_expression(assigned);
        func.set_position(hir.exprAt(copy.written).pos);
        const held = lower_unmarked_answer(func, holder, answer, copy.written);
        func.set_position(func.file.hir.patAt(pattern).pos);
        func.initialize_converted_symbol(symbol, name, held);
        return true;
    }

    const site_id = switch (hir.exprAt(copy.written).kind) {
        .Call s => s,
        else => return false,
    };
    const site = hir.callAt(site_id);
    const helper = func.lower_expression(site.callee);
    const answer = func.lower_expression(required);
    let arguments = std.array_list.Managed(ValueId).init(allocator);
    defer arguments.deinit();
    arguments.append(answer)?;
    let arg_idx: usize = 0;
    for (argument of hir.ids(site.args)) {
        if (arg_idx > 0) {
            arguments.append(func.lower_expression(argument))?;
        }
        arg_idx += 1;
    }
    func.set_position(hir.exprAt(copy.written).pos);
    const reads_default_alone = answer_alone != null
        && func.file.inputs.modules.names_read_on_answer(holder.file, holder.id).len == 0;
    if (reads_default_alone) {
        const held = lower_default_of_copy(func, holder, answer, copy);
        func.set_position(func.file.hir.patAt(pattern).pos);
        func.initialize_converted_symbol(symbol, name, held);
        return true;
    }
    const held_var = func.builder.create_variable(null);
    const as_written = func.create_block();
    const done = func.create_block();
    store_plain_answer(func, holder, answer, copy.shows, as_written);
    if (answer_alone != null) {
        func.builder.write_variable(held_var, answer);
        func.jump(done);
    } else {
        func.jump(as_written);
    }

    func.continue_in(as_written);
    const made = func.emit_call(helper, null, arguments.items);
    func.builder.write_variable(held_var, made);
    func.jump(done);

    func.continue_in(done);
    const held_val = func.builder.read_variable(held_var);
    func.set_position(func.file.hir.patAt(pattern).pos);
    func.initialize_converted_symbol(symbol, name, held_val);
    return true;
}

/// What `import_a.default` finds on the copy, without the copy: nothing else is asked of it.
fn lower_default_of_copy(func: auto, holder: Sym, answer: ValueId, copy: auto): ValueId {
    const held = func.builder.create_variable(null);
    const shown = func.builder.create_variable(null);
    const plain = func.create_block();
    const is_shown = func.create_block();
    const done = func.create_block();
    if (copy.passes_over_marker) {
        func.jump(plain);
    } else {
        const marked = func.branch_if_nullish(answer, plain);
        const marker = func.emit_named_read(marked, func.file.known_es_module());
        go_on_if(func, marker, true, plain);
        const default_atom = func.file.known_default();
        const name_id = func.file.intern_atom(default_atom);
        const name_val = func.builder.string(name_id);
        const owns_default = emit_own_property_test(func, marked, name_val);
        const lacks_default = if (copy.reads_own_default) plain else func.create_block();
        go_on_if(func, owns_default, true, lacks_default);
        func.builder.write_variable(held, marked);
        func.jump(done);
        if (lacks_default.raw != plain.raw) {
            func.continue_in(lacks_default);
            const inherited = func.emit_named_read(marked, default_atom);
            func.builder.write_variable(shown, inherited);
            func.jump(is_shown);
        }
    }
    func.continue_in(plain);
    func.builder.write_variable(shown, answer);
    func.jump(is_shown);

    func.continue_in(is_shown);
    const variable = func.file.ensure_variable(VariableKey.required_answer(holder.file, holder.id));
    const shown_val = func.builder.read_variable(shown);
    func.builder.put_module_variable(variable, shown_val);
    func.builder.write_variable(held, answer);
    func.jump(done);

    func.continue_in(done);
    return func.builder.read_variable(held);
}

/// `answer && answer.__esModule ? answer : { default: answer }`, without the object where only its default is read.
fn lower_unmarked_answer(func: auto, holder: Sym, answer: ValueId, written: ExprId): ValueId {
    const held = func.builder.create_variable(null);
    const wraps = func.create_block();
    const is_plain = func.create_block();
    const done = func.create_block();
    const split = func.split_on_type(answer, TypeTable.FUNCTION);
    func.builder.switch_to(split.not_taken);
    hold_marked_answer(func, split.not_taken_value, MarkedTarget{ held: held, done: done }, wraps);
    func.continue_in(wraps);
    const wrapper = emit_wrapper(func, written, answer);
    func.builder.write_variable(held, wrapper);
    func.jump(done);
    func.builder.switch_to(split.taken);
    const fn_val = split.taken_value;
    hold_marked_answer(func, fn_val, MarkedTarget{ held: held, done: done }, is_plain);
    func.continue_in(is_plain);
    const variable = func.file.ensure_variable(VariableKey.required_answer(holder.file, holder.id));
    func.builder.put_module_variable(variable, fn_val);
    func.builder.write_variable(held, fn_val);
    func.jump(done);
    func.continue_in(done);
    return func.builder.read_variable(held);
}

fn hold_marked_answer(func: auto, answer: ValueId, target: MarkedTarget, otherwise: BlockId) {
    const split = func.split_on_truthiness(answer);
    func.builder.switch_to(split.not_taken);
    func.jump(otherwise);
    func.builder.switch_to(split.taken);
    const marker = func.emit_named_read(answer, func.file.known_es_module());
    go_on_if(func, marker, true, otherwise);
    func.builder.write_variable(target.held, answer);
    func.jump(target.done);
}

fn emit_wrapper(func: auto, written: ExprId, answer: ValueId): ValueId {
    const hir = func.file.hir;
    switch (hir.exprAt(written).kind) {
        .Cond c => return func.lower_expression(hir.branches(c.branches).no),
        else => {}
    }
    const name = func.file.name_key(func.file.known_default());
    const layout = func.file.layout_of_single_field_made_at(written, name);
    let wrapper = func.begin_object(layout);
    func.add_constant_property(*wrapper, name, answer, null);
    return func.finish_object(wrapper);
}

fn store_plain_answer(func: auto, holder: Sym, answer_in: ValueId, shown: auto, otherwise: BlockId) {
    const answer = func.branch_if_nullish(answer_in, otherwise);
    const get_proto = func.emit_locked_builtin(.ObjectGetPrototypeOf);
    const proto_args: [1]ValueId = [ answer ];
    const above = func.emit_call(get_proto, null, &proto_args);
    const is_known_above = func.create_block();
    const obj_proto = func.emit_locked_builtin(.ObjectPrototype);
    const is_obj_proto = func.builder.strict_eq(above, obj_proto);
    const split = func.split_on_truthiness(is_obj_proto);
    func.builder.switch_to(split.taken);
    func.jump(is_known_above);
    func.builder.switch_to(split.not_taken);
    const fn_proto = func.emit_locked_builtin(.FunctionPrototype);
    const is_fn_proto = func.builder.strict_eq(above, fn_proto);
    go_on_if(func, is_fn_proto, true, otherwise);
    func.jump(is_known_above);
    func.continue_in(is_known_above);

    const marker = func.file.atom_key(func.file.known_es_module());
    const has_marker = func.emit_has_constant(answer, marker);
    go_on_if(func, has_marker, false, otherwise);
    const modules = func.file.inputs.modules;
    for (entry of modules.names_read_on_answer(holder.file, holder.id)) {
        const name_id = func.file.intern_atom(entry.name);
        const name_val = func.builder.string(name_id);
        if (shown == .Own) {
            const has_name = emit_own_property_test(func, answer, name_val);
            go_on_if(func, has_name, true, otherwise);
            continue;
        }
        const describe = func.emit_locked_builtin(.ObjectGetOwnPropertyDescriptor);
        const desc_args: [2]ValueId = [ answer, name_val ];
        const description = func.emit_call(describe, null, &desc_args);
        const defined_desc = func.branch_if_undefined(description, otherwise);
        const writable = func.emit_named_read(defined_desc, func.file.known_writable());
        * = func.branch_if_undefined(writable, otherwise);
        if (shown == .OwnEnumerableWithValue) {
            const test_fn = func.emit_locked_builtin(.ObjectPrototypePropertyIsEnumerable);
            const enum_args: [1]ValueId = [ name_val ];
            const is_enum = func.emit_call(test_fn, answer, &enum_args);
            go_on_if(func, is_enum, true, otherwise);
        }
    }
    const variable = func.file.ensure_variable(VariableKey.required_answer(holder.file, holder.id));
    func.builder.put_module_variable(variable, answer);
}

pub fn emit_own_property_test(func: auto, object: ValueId, name: ValueId): ValueId {
    const test_fn = func.emit_locked_builtin(.ObjectPrototypeHasOwnProperty);
    const args: [1]ValueId = [ name ];
    return func.emit_call(test_fn, object, &args);
}

pub fn go_on_if(func: auto, value: ValueId, expected: bool, otherwise: BlockId) {
    const split = func.split_on_truthiness(value);
    const goes_on = if (expected) split.taken else split.not_taken;
    const leaves = if (expected) split.not_taken else split.taken;
    func.builder.switch_to(leaves);
    func.jump(otherwise);
    func.builder.switch_to(goes_on);
}

fn is_unread_export(func: auto, pattern: PatId): bool {
    const file = func.file;
    const unread = file.inputs.modules.unread_exports(file.file);
    if (unread.len == 0) return false;
    switch (file.hir.patAt(pattern).kind) {
        .Ident => {
            const symbol = file.bound.declared_var_symbol(pattern);
            return binary_search_u32(unread, symbol);
        }
        else => return false,
    }
}

fn is_container_member(func: auto, pattern: PatId): bool {
    const bound = func.file.bound;
    const symbol = bound.declared_var_symbol(pattern);
    return bound.binding_stability(symbol) == .ContainerMember;
}

fn initialize_let_to_undefined(func: auto, pattern: PatId) {
    const bound = func.file.bound;
    let name: Atom = 0;
    switch (func.file.hir.patAt(pattern).kind) {
        .Ident n => name = n,
        else => { return; }
    }
    if (is_container_member(func, pattern)) return;
    const symbol = bound.declared_var_symbol(pattern);
    const undef = func.builder.undefined_val();
    func.initialize_symbol_binding(symbol, name, undef);
}

pub fn lower_function_declaration(func: auto, function: FnId) {
    const hir = func.file.hir;
    const bound = func.file.bound;
    switch (hir.fnAt(function).body) {
        .None => { return; }
        else => {}
    }
    const name = hir.fnAt(function).name;
    store_namespace_export(func, .Fn, function, name);
    const copies = bound.runtime.annex_b_functions();
    const copy_opt = find_annex_b_copy(copies, function);
    if (copy_opt == null) return;
    const copy = copy_opt.?;
    const value = func.get_symbol_binding(copy.block_symbol, name);
    if (owner := copy.arguments_of) {
        func.set_arguments_binding(owner, name, value);
    } else {
        func.set_symbol_binding(copy.var_symbol, name, value);
    }
}

pub fn lower_class_statement(func: auto, statement: StmtId, cls_id: ClassId) {
    const hir = func.file.hir;
    if (hir.classAt(cls_id).flags.is_ambient()) return;
    const left_out = func.file.inputs.library_functions.left_out_declarations();
    if (left_out.is_class_left_out(func.file.file, cls_id)) {
        func.lower_checks_of_left_out_class(cls_id);
        return;
    }
    func.lower_class_declaration(cls_id);
    func.set_position(hir.stmtAt(statement).start);
    store_namespace_export(func, .Class, cls_id, hir.classAt(cls_id).name);
}

fn store_namespace_export(func: auto, kind: auto, id: u32, name: Atom) {
    const bound = func.file.bound;
    const binding_opt = bound.declared_symbol_of(kind, id).some();
    if (binding_opt == null) return;
    const binding = binding_opt.?;
    const member = bound.exported_value(binding);
    if (member == binding || !bound.is_exported_by_container_of(kind, id)) return;
    const value = func.get_symbol_binding(binding, name);
    func.initialize_symbol_binding(member, name, value);
}

fn binary_search_u32(items: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == needle) return true;
        if (items[mid] < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn find_annex_b_copy(copies: auto, function: FnId): (@TypeOf(copies[0]))? {
    let lo: usize = 0;
    let hi: usize = copies.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = copies[mid].function;
        if (cur == function) return copies[mid];
        if (cur < function) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
