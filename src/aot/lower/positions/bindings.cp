// Source: bun-v1.5.0 src/aot/lower/positions/bindings.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const Primitives = ir_types.Primitives;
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

pub struct Sym { file: FileId, id: SymbolId }
pub struct ClassRef { file: FileId, cls_id: ClassId }
pub struct FunctionRef { file: FileId, function: FnId }
pub struct PositionTypes<W, C> { written: W, checked: C }

fn is_const_written_as_zero(hir: auto, bound: auto, pattern: PatId): bool {
    const parent = bound.pat_parent[@as(usize, pattern)];
    const decl_id: VarDeclId = switch (parent) {
        .Var d => d,
        else => return false,
    };
    const written = hir.varDeclAt(decl_id);
    if (written.kind != .Const) return false;
    if (written.ty.is_some()) return false;
    if (!written.init.is_some()) return false;
    const init_expr = hir.exprAt(written.init);
    const is_zero = switch (init_expr.kind) {
        .Number index => @as(u64, @bitCast(hir.numbers[@as(usize, index)])) == 0,
        else => false,
    };
    if (!is_zero) return false;
    return !hir.is_ambient(hir.node(decl_id));
}

/// `const row = table[i]`, `const { x, y } = points`: what is read off a value says nothing of what it is.
/// The length of a list is known where the list is.
fn is_read_off_a_value(hir: auto, bound: auto, pattern: PatId): bool {
    const parent = bound.pat_parent[@as(usize, pattern)];
    switch (parent) {
        .Var decl_id => {
            const value = hir.varDeclAt(decl_id).init;
            if (!value.is_some()) return false;
            switch (hir.exprAt(value).kind) {
                .Dot dot => return dot.name != hir.known_length(),
                .Index => return true,
                else => return false,
            }
        }
        .Prop => return true,
        .Elem => return true,
        else => return false,
    }
}

/// `const x = row[i]`, `const [x, y] = point`.
fn is_element_of_a_value(hir: auto, bound: auto, pattern: PatId): bool {
    const parent = bound.pat_parent[@as(usize, pattern)];
    switch (parent) {
        .Var decl_id => {
            const init_val = hir.varDeclAt(decl_id).init;
            switch (hir.exprAt(init_val).kind) {
                .Index => return true,
                else => return false,
            }
        }
        .Elem => return true,
        else => return false,
    }
}

pub fn comes_from_elsewhere(hir: auto, bound: auto, pattern: PatId): bool {
    const parent = bound.pat_parent[@as(usize, pattern)];
    const decl_id: VarDeclId = switch (parent) {
        .Var d => d,
        else => return false,
    };
    let value = hir.varDeclAt(decl_id).init;
    if (value.is_none()) {
        return false;
    }
    while (true) {
        switch (hir.exprAt(value).kind) {
            .As a => value = a.expr,
            .Satisfies s => value = s.expr,
            .AsConst expr => value = expr,
            .NonNull expr => value = expr,
            .Await expr => value = expr,
            .Call => return true,
            .New => return true,
            .TaggedTemplate => return true,
            else => return false,
        }
    }
}

fn may_hold_string_literals(hir: auto, bound: auto, pattern: PatId): bool {
    const parent = bound.pat_parent[@as(usize, pattern)];
    const decl_id: VarDeclId = switch (parent) {
        .Var d => d,
        else => return false,
    };
    const decl_node = hir.varDeclAt(decl_id);
    if (decl_node.kind != .Const) return false;
    if (!decl_node.init.is_some()) return false;
    const unwrapped = hir.skip_type_assertions(decl_node.init);
    switch (hir.exprAt(unwrapped).kind) {
        .Index => return true,
        .Cond => return true,
        else => return false,
    }
}

fn is_list_written_out(hir: auto, bound: auto, pattern: PatId): bool {
    return list_written_out(hir, bound, pattern) != null;
}

fn list_written_out(hir: auto, bound: auto, pattern: PatId): ExprId? {
    const parent = bound.pat_parent[@as(usize, pattern)];
    const decl_id: VarDeclId = switch (parent) {
        .Var d => d,
        else => return null,
    };
    const value = hir.varDeclAt(decl_id).init;
    if (!value.is_some()) return null;
    switch (hir.exprAt(value).kind) {
        .Array => return value,
        else => return null,
    }
}

/// `let Node = class Node {}`
fn find_class_written_out(hir: auto, bound: auto, pattern: PatId): ClassId? {
    const parent = bound.pat_parent[@as(usize, pattern)];
    const decl_id: VarDeclId = switch (parent) {
        .Var d => d,
        else => return null,
    };
    const value_opt = hir.varDeclAt(decl_id).init.some();
    if (value_opt == null) return null;
    const unwrapped = hir.skip_type_assertions(value_opt.?);
    switch (hir.exprAt(unwrapped).kind) {
        .Class cls_id => return cls_id,
        else => return null,
    }
}

fn is_made_by_the_text_of_its_file(hir: auto, bound: auto, pattern: PatId): bool {
    const parent = bound.pat_parent[@as(usize, pattern)];
    const decl_id: VarDeclId = switch (parent) {
        .Var d => d,
        else => return false,
    };
    const value = hir.varDeclAt(decl_id).init;
    if (value.is_none()) return false;
    return is_made_by_its_file(hir, bound, value);
}

pub fn is_made_by_its_file(hir: auto, bound: auto, value: ExprId): bool {
    switch (hir.exprAt(value).kind) {
        .Object => return true,
        .Array => return true,
        .Call site => return is_file_local_callee(hir, bound, site),
        .New site => return is_file_local_callee(hir, bound, site),
        else => return false,
    }
}

fn is_file_local_callee(hir: auto, bound: auto, site: auto): bool {
    const callee = hir.callAt(site).callee;
    const named = bound.symbol_of_expr(callee);
    const is_ident = switch (hir.exprAt(callee).kind) { .Ident => true, else => false };
    if (!is_ident || named.is_none()) return false;
    const decls = bound.symbol(named).decls;
    if (decls.len != 1) return false;
    switch (decls[0]) { .Fn => return true, .Class => return true, else => return false }
}

pub fn compute_inferred_position(file: auto, symbol: Sym): DeclaredType {
    const files = file.queries.files();
    const declarations = files.decls_of(symbol);
    let found_file: FileId = 0;
    let found_pat: PatId? = null;
    for (entry of declarations) {
        if (file.declares_type_alone(entry.decl)) continue;
        switch (entry.decl) {
            .Var pattern => {
                found_file = entry.file;
                found_pat = pattern;
            }
            else => return DeclaredType.untyped(),
        }
        break;
    }
    if (found_pat == null || found_file != file.file) return DeclaredType.untyped();
    const pattern = found_pat.?;
    const is_made_by_the_text = is_made_by_the_text_of_its_file(file.hir, file.bound, pattern);
    const from_elsewhere = file.is_checked() && comes_from_elsewhere(file.hir, file.bound, pattern);
    if (!is_made_by_the_text && !from_elsewhere) {
        return DeclaredType.untyped();
    }
    const is_list = is_list_written_out(file.hir, file.bound, pattern);
    const list_pos = DeclaredType.initExpected(TypeTable.ARRAY, null, PositionFlags.default());
    if (is_list && !file.is_checked()) {
        return list_pos;
    }
    const written = file.queries.written_variable_type(symbol);
    const checked = file.queries.binding_type(pattern);
    const position = file.create_expected_position(
        PositionTypes(@TypeOf(written), @TypeOf(checked)){ written: written, checked: checked },
        is_made_by_the_text,
    );
    if (is_list && !position.is_expected()) {
        return list_pos;
    }
    return position;
}

/// The expected position of `const axis = axes[i]` where the checker finds a few string literals.
pub fn compute_literal_position(file: auto, symbol: Sym): DeclaredType {
    const files = file.queries.files();
    const declarations = files.decls_of(symbol);
    if (declarations.len != 1) {
        return DeclaredType.untyped();
    }
    const declaring_file = declarations[0].file;
    const pattern: PatId = switch (declarations[0].decl) {
        .Var p => p,
        else => return DeclaredType.untyped(),
    };
    if (declaring_file != file.file || !file.is_checked() || !may_hold_string_literals(file.hir, file.bound, pattern)) {
        return DeclaredType.untyped();
    }
    const written = file.queries.written_variable_type(symbol);
    const checked = file.queries.binding_type(pattern);
    const position = file.create_expected_position(
        PositionTypes(@TypeOf(written), @TypeOf(checked)){ written: written, checked: checked },
        false,
    );
    const ty = file.fragment.types.get(position.ty);
    const nullish = Primitives.UNDEFINED | Primitives.NULL;
    const has_only_literals = ty.strings.len != 0
        && (ty.primitives & ~nullish) == 0
        && ty.layouts.len == 0
        && ty.functions.len == 0;
    if (has_only_literals) {
        return position;
    }
    return DeclaredType.untyped();
}

fn expect_class_written_out(file: auto, target_file: FileId, pattern: PatId): DeclaredType? {
    const files = file.queries.files();
    const cls_opt = find_class_written_out(files.hir(target_file), files.bound(target_file), pattern);
    if (cls_opt == null) return null;
    const key_opt = find_lowered_constructor(file, ClassRef{ file: target_file, cls_id: cls_opt.? });
    if (key_opt == null) return null;
    const function = file.reference_function(key_opt.?);
    const ty = file.fragment.types.intern_function(function);
    const expected = DeclaredType.initExpected(ty, null, PositionFlags.default());
    return file.add_undefined(expected);
}

/// `let Node = class Node {}; exports.Node = Node = decorate(Node);`
pub fn expect_class_exported_as(file: auto, module: FileId, name: Atom): DeclaredType? {
    const files = file.queries.files();
    const hir = files.hir(module);
    const bound = files.bound(module);
    const scope = bound.scope_of_declaration(hir, .File);
    const sym_opt = bound.lookup(bound.scopes[@as(usize, scope)].locals, name);
    if (sym_opt == null) return null;
    const sym_id = sym_opt.?;
    const decls = bound.symbol(sym_id).decls;
    if (decls.len != 1) return null;
    const pattern: PatId = switch (decls[0]) {
        .Var p => p,
        else => return null,
    };
    if (bound.is_stable_binding(sym_id)) {
        return null;
    }
    return expect_class_written_out(file, module, pattern);
}

pub fn compute_variable_position(file: auto, symbol: Sym): DeclaredType {
    const cls_opt = file.queries.class_of_binding(symbol);
    const files = file.queries.files();
    const declarations = files.decls_of(symbol);
    if (cls_opt != null || is_function_binding(file, symbol, declarations)) {
        const ty = if (key := find_bound_function(file, symbol, cls_opt))
            file.fragment.types.intern_function(file.reference_function(key))
        else
            TypeTable.FUNCTION;
        const position = DeclaredType.from_compiler(ty);
        const starts_empty = symbol.file == file.file
            && file.scopes.function_made_at_first_read(symbol.id) != null;
        if (starts_empty) {
            return file.add_undefined(position);
        }
        return position;
    }
    let found_decl_idx: usize? = null;
    let idx: usize = 0;
    for (entry of declarations) {
        if (!file.declares_type_alone(entry.decl)) {
            found_decl_idx = idx;
            break;
        }
        idx += 1;
    }
    if (found_decl_idx == null) {
        return DeclaredType.untyped();
    }
    const declaring_file = declarations[found_decl_idx.?].file;
    const declaration = declarations[found_decl_idx.?].decl;
    const pattern: PatId = switch (declaration) {
        .Var p => p,
        .Require p => p,
        .Param p => p,
        .Enum => return compute_container_declaration_position(file, symbol, declaring_file, declaration, declarations.len),
        .Module => return compute_container_declaration_position(file, symbol, declaring_file, declaration, declarations.len),
        else => return DeclaredType.untyped(),
    };
    const decl_hir = files.hir(declaring_file);
    const decl_bound = files.bound(declaring_file);
    if (is_const_written_as_zero(decl_hir, decl_bound, pattern)) {
        file.types.positions.constant_zeros.insert(symbol);
    }
    const is_parameter = switch (decl_bound.pat_parent[@as(usize, pattern)]) {
        .Param => true,
        else => false,
    };
    const is_stored_again = !files.bound(symbol.file).is_stable_binding(symbol.id);
    const written = file.queries.written_variable_type(symbol);
    if (is_stored_again && declaring_file == file.file && written.written() == null) {
        if (cls_pos := expect_class_written_out(file, declaring_file, pattern)) {
            return cls_pos;
        }
    }
    const is_read = !is_stored_again
        && !is_parameter
        && !file.is_checked()
        && declaring_file == file.file
        && is_read_off_a_value(decl_hir, decl_bound, pattern);
    const is_element = is_read && is_element_of_a_value(decl_hir, decl_bound, pattern);
    const is_given_by_a_call = !is_stored_again
        && !is_parameter
        && !file.is_checked()
        && declaring_file == file.file
        && comes_from_elsewhere(decl_hir, decl_bound, pattern);
    const is_expected_by_its_uses = (is_read && file.queries.uses_say_what_read_is(pattern, is_element))
        || (is_given_by_a_call && file.queries.uses_say_list_of_lists(pattern));
    let holds_inferred_numbers = false;
    if (!is_stored_again && !is_parameter && declaring_file == file.file) {
        if (literal := list_written_out(file.hir, file.bound, pattern)) {
            holds_inferred_numbers = file.literal_holds_inferred_numbers(literal);
        }
    }
    const is_declared = is_parameter
        || is_stored_again
        || is_expected_by_its_uses
        || written.written() != null;
    if (holds_inferred_numbers && written.written() == null) {
        const checked_num = file.queries.binding_type(pattern);
        return file.create_expected_position(
            PositionTypes(@TypeOf(written), @TypeOf(checked_num)){ written: written, checked: checked_num },
            true,
        );
    }
    const checked = if (is_declared && declaring_file == file.file)
        file.queries.binding_type(pattern)
    else
        file.queries.unresolved_binding_type();
    const position = file.create_position(
        PositionTypes(@TypeOf(written), @TypeOf(checked)){ written: written, checked: checked },
    );
    if (starts_undefined(file, symbol, declaring_file, pattern)) {
        return file.add_undefined(position);
    }
    return position;
}

fn compute_container_declaration_position(
    file: auto,
    symbol: Sym,
    declaring_file: FileId,
    declaration: auto,
    decl_count: usize,
): DeclaredType {
    const files = file.queries.files();
    const bound = files.bound(symbol.file);
    const binding = bound.declared_symbol(declaration);
    const locals = bound.scopes[@as(usize, bound.symbol_scope(binding))].locals;
    const local_opt = bound.lookup(locals, bound.symbol(binding).name);
    const local = local_opt ?? binding;
    const exported = bound.exported_value(binding);
    const outer = bound.symbol(exported).parent;
    const left_out = file.inputs.library_functions.left_out_declarations();
    const hir = files.hir(declaring_file);
    const is_left_out = switch (declaration) {
        .Enum it => left_out.is_statement_left_out(declaring_file, hir.enumAt(it).stmt),
        .Module it => left_out.is_statement_left_out(declaring_file, hir.moduleAt(it).stmt),
        else => false,
    };
    const candidates: [3]SymbolId = [ local, binding, exported ];
    let all_clean = true;
    for (name_sym of candidates) {
        if (bound.symbol(name_sym).decls.len != 1
            || bound.has_refused_declarations(name_sym)
            || bound.stores_to(name_sym).len != 0
            || bound.is_visible_to_eval(name_sym))
        {
            all_clean = false;
            break;
        }
    }
    const holds_alone = declaring_file == symbol.file
        && !is_left_out
        && (outer.is_none() || outer == bound.file_symbol)
        && decl_count == 1
        && bound.makes_container_object(hir, declaration)
        && all_clean;
    if (holds_alone) {
        return container_position(file, symbol.file, exported);
    }
    return DeclaredType.untyped();
}

fn container_position(file: auto, target_file: FileId, merged: SymbolId): DeclaredType {
    const container = file.queries.canonical_symbol(target_file, merged);
    const layout = file.fragment.declare_layout(LayoutKey{ .Container = container });
    const ty = file.fragment.types.intern_layout(layout);
    const expected = DeclaredType.initExpected(ty, null, PositionFlags.default());
    return file.add_undefined(expected);
}

fn starts_undefined(file: auto, symbol: Sym, declaring_file: FileId, pattern: PatId): bool {
    const files = file.queries.files();
    if (files.bound(symbol.file).initial_state(symbol.id) == .Undefined) {
        return true;
    }
    const hir = files.hir(declaring_file);
    const bound = files.bound(declaring_file);
    switch (bound.pat_parent[@as(usize, pattern)]) {
        .Var decl_id => return hir.varDeclAt(decl_id).init.is_none() && !is_loop_head(hir, bound, decl_id),
        .Param parameter => return hir.paramAt(parameter).flags.is_optional(),
        else => return false,
    }
}

fn is_lowered_file(file: auto, other: FileId): bool {
    return file.inputs.files[@as(usize, other)] != null;
}

fn find_defined_function(file: auto, function: FunctionRef): FunctionKey? {
    const compiled_opt = file.queries.files().compiled(function.file);
    if (compiled_opt == null) return null;
    const decisions = compiled_opt.?.analysis.decisions;
    if (is_lowered_file(file, function.file) && !decisions.is_dead_function(function.function)) {
        return FunctionKey{ .Source = function };
    }
    return null;
}

fn is_dead_class(file: auto, cls_ref: ClassRef): bool {
    const files = file.queries.files();
    const compiled_opt = files.compiled(cls_ref.file);
    if (compiled_opt == null) return false;
    const decisions = compiled_opt.?.analysis.decisions;
    const owner = files.bound(cls_ref.file).class_owner[@as(usize, cls_ref.cls_id)];
    switch (owner) {
        .Expr expression => return decisions.is_dead_expr(expression),
        .Stmt statement => return decisions.is_dead_stmt(statement),
    }
}

pub fn class_object_position(file: auto, cls_id: ClassId): DeclaredType {
    const ty = if (key := find_lowered_constructor(file, file.own_class(cls_id)))
        file.fragment.types.intern_function(file.reference_function(key))
    else
        TypeTable.FUNCTION;
    return DeclaredType.from_compiler(ty);
}

fn find_lowered_constructor(file: auto, cls_ref: ClassRef): FunctionKey? {
    const left_out = file.inputs.library_functions.left_out_declarations();
    if (left_out.is_class_left_out(cls_ref.file, cls_ref.cls_id)) {
        return null;
    }
    const key_opt = find_class_constructor(file, cls_ref);
    if (key := key_opt) {
        if (is_in_program(file, key)) {
            return key;
        }
    }
    return null;
}

fn is_in_program(file: auto, key: FunctionKey): bool {
    const modules = file.inputs.modules;
    const home = key.home_file();
    return modules.load_failure(home) == null && !modules.is_placeholder(home);
}

fn find_bound_function(file: auto, symbol: Sym, cls_opt: ClassRef?): FunctionKey? {
    if (cls_ref := cls_opt) {
        return find_lowered_constructor(file, cls_ref);
    }
    const only_def = find_only_definition(file, symbol);
    if (only_def == null) return null;
    const defined_opt = find_defined_function(file, only_def.?);
    if (key := defined_opt) {
        if (is_in_program(file, key)) {
            return key;
        }
    }
    return null;
}

fn is_function_binding(file: auto, symbol: Sym, declarations: auto): bool {
    const files = file.queries.files();
    let has_body = false;
    for (entry of declarations) {
        const declaring_file = entry.file;
        const declaration = entry.decl;
        const function: FnId = switch (declaration) {
            .Fn f => f,
            else => {
                if (file.declares_type_alone(declaration)) continue;
                return false;
            }
        };
        const bound = files.bound(declaring_file);
        if (!bound.is_stable_binding(bound.declared_symbol(declaration))) {
            return false;
        }
        const fn_has_body = switch (files.hir(declaring_file).fnAt(function).body) {
            .None => false,
            .Block => true,
            .Expr => true,
        };
        if (fn_has_body) {
            has_body = true;
        }
    }
    return has_body && files.bound(symbol.file).initial_state(symbol.id) == .Initialized;
}

fn is_loop_head(hir: auto, bound: auto, decl_id: VarDeclId): bool {
    const statement = bound.var_stmt[@as(usize, decl_id)];
    const parent: StmtId = switch (bound.parent_of_stmt(statement)) {
        .Stmt p => p,
        else => return false,
    };
    switch (hir.stmtAt(parent).kind) {
        .ForIn f => return f.left == statement,
        .ForOf f => return f.left == statement,
        else => return false,
    }
}

fn find_only_definition(file: auto, symbol: Sym): FunctionRef? {
    const files = file.queries.files();
    const declarations = files.decls_of(symbol);
    let found: FunctionRef? = null;
    for (entry of declarations) {
        const function: FnId = switch (entry.decl) {
            .Fn f => f,
            else => continue,
        };
        const has_body = switch (files.hir(entry.file).fnAt(function).body) {
            .None => false,
            .Block => true,
            .Expr => true,
        };
        if (!has_body) continue;
        if (found != null) {
            return null;
        }
        found = FunctionRef{ file: entry.file, function: function };
    }
    return found;
}

fn find_class_constructor(file: auto, cls_ref: ClassRef): FunctionKey? {
    if (ctor := file.find_explicit_constructor(cls_ref)) {
        return find_defined_function(file, ctor);
    }
    if (is_lowered_file(file, cls_ref.file) && !is_dead_class(file, cls_ref)) {
        return FunctionKey{ .ImplicitConstructor = cls_ref };
    }
    return null;
}
