// Source: bun-v1.5.0 src/aot/lower/typescript/enum_values.rs | Eco: decouple

pub const Atom = u32;
pub const EnumId = u32;
pub const EnumMemberId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub union(enum) EnumMemberValue {
    Number: f64,
    String: Atom,
    Computed: ExprId,
    ComputedNumber: ExprId,
    ComputedString: ExprId,
    PreviousPlusOne,
    Missing,
}

pub struct EnumMemberEntry {
    member: EnumMemberId,
    value: EnumMemberValue,
}

pub struct MemberAndRoot {
    member: ExprId,
    root: ExprId,
}

pub enum KnownPrimitive {
    String,
    Null,
    Undefined,
    Other,

    static fn of_constant(constant: auto): KnownPrimitive {
        return switch (constant) {
            .String => KnownPrimitive.String,
            .Null => KnownPrimitive.Null,
            .Undefined => KnownPrimitive.Undefined,
            else => KnownPrimitive.Other,
        };
    }
}

pub union(enum) TranspilerConstant {
    KnownNumber: f64,
    KnownString: Atom,
    KnownOther,
    NumberLeftToRunTime,
    StringLeftToRunTime,
}

pub struct KnownMemberReadResult {
    value: u64,
    is_always_valid: bool,
}

pub fn find_enum_member_read(file: auto, access: ExprId): u64? {
    if (cached := file.enum_member_reads.get(access)) {
        return cached;
    }
    const found_opt = find_known_member_read(file, access);
    if (found_opt == null) return null;
    const found = found_opt.?;
    file.enum_member_reads.put(access, found.value);
    if (found.is_always_valid && is_value_written_by_bundling(file, access)) {
        file.record_value_written_in_place(access, found.value);
    }
    return found.value;
}

pub fn find_read_of_enum_member_of_this_file(file: auto, access: ExprId): u64? {
    const members = file.known_objects();
    const read_opt = members.find_read(file.file, access);
    if (read_opt == null) return null;
    if (read_opt.?.object.file != file.file) {
        return null;
    }
    return find_enum_member_read(file, access);
}

pub fn find_member_of_loaded_module(file: auto, access: ExprId): ExprId? {
    const pair_opt = find_member_and_root(file, access);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    const is_imported = if (name := file.symbol_named_by(pair.root)) blk: {
        const binding = file.inputs.modules.import_binding(file.file, name);
        break :blk switch (binding) {
            .Namespace => true,
            else => false,
        };
    } else false;
    if (!is_imported) {
        return pair.member;
    }
    return null;
}

fn is_value_written_by_bundling(file: auto, access: ExprId): bool {
    const pair_opt = find_member_and_root(file, access);
    if (pair_opt == null) {
        return true;
    }
    if (name := file.symbol_named_by(pair_opt.?.root)) {
        return file.bound.initial_state(name) != .Undefined;
    }
    return false;
}

fn find_member_and_root(file: auto, access: ExprId): MemberAndRoot? {
    const hir = file.hir;
    const modules = file.inputs.modules;
    const access_key = hir.member_key(access);
    if (access_key == null) return null;
    const member = file.skip_type_syntax(access_key.?.object);
    const member_key = hir.member_key(member);
    if (member_key == null) return null;
    let root = file.skip_type_syntax(member_key.?.object);
    if (modules.member_binding(file.file, member) == null && modules.member(file.file, member) == null) {
        return null;
    }
    while (next_key := hir.member_key(root)) {
        root = file.skip_type_syntax(next_key.object);
    }
    return MemberAndRoot{ member: member, root: root };
}

fn find_known_member_read(file: auto, access: ExprId): KnownMemberReadResult? {
    const members = file.known_objects();
    const read_opt = members.find_read(file.file, access);
    if (read_opt == null) return null;
    const read = read_opt.?;
    const is_always = switch (read.validity) {
        .Always => true,
        .WhileObjectIsNotHandedOn => false,
    };
    if (!is_always) {
        const left_out = file.inputs.library_functions.left_out_declarations();
        if (!left_out.is_object_never_handed_on(read.object.file, read.object.id)) {
            return null;
        }
    }
    return KnownMemberReadResult{
        value: read.value,
        is_always_valid: is_always,
    };
}

pub fn find_signed_enum_member(file: auto, expression: ExprId): f64? {
    const members = file.known_objects();
    const number_opt = members.find_signed_member_in_place(file.file, expression);
    if (number_opt == null) return null;
    const number = number_opt.?;
    file.record_number_written_in_place(file.hir.skip_type_assertions(expression), number);
    return number;
}

pub fn find_data_variable_read(file: auto, symbol: SymbolId): u64? {
    const members = file.known_objects();
    const found_opt = members.find_data_variable(file.file, symbol);
    if (found := found_opt) {
        return found.value;
    }
    return null;
}

/// A `const enum` of a runtime module that is named by its known members alone. In a program, the object is left out
/// where it is not reached.
pub fn is_const_enum_without_object(file: auto, declaration: EnumId): bool {
    const hir = file.hir;
    const bound = file.bound;
    const flags = hir.enumAt(declaration).flags;
    if (!file.source.is_runtime_dialect() || !flags.is_const() || flags.is_export()) {
        return false;
    }
    const symbol = bound.declared_enum_symbol(declaration);
    if (bound.symbol(symbol).decls.len != 1 || bound.is_visible_to_eval(symbol)) {
        return false;
    }
    for (stmt of hir.ids(hir.body)) {
        const is_export_ref = switch (hir.stmtAt(stmt).kind) {
            .ExportNamed export_id => blk: {
                const exp = hir.exportAt(export_id);
                break :blk !exp.type_only && !exp.has_module_specifier;
            },
            .ImportEquals => true,
            else => false,
        };
        if (is_export_ref) {
            return false;
        }
    }
    let ref_idx: u32 = 0;
    const expr_count = u32(hir.exprs.len);
    while (ref_idx < expr_count) : (ref_idx += 1) {
        const named_sym = file.symbol_named_by(ref_idx);
        if (named_sym == null || named_sym.? != symbol) {
            continue;
        }
        const is_read_of_known = switch (bound.parent_of_expr(ref_idx)) {
            .Expr access => blk: {
                const mk = hir.member_key(access);
                break :blk mk != null && mk.?.object == ref_idx && find_known_member_read(file, access) != null;
            },
            else => false,
        };
        if (!is_read_of_known) {
            return false;
        }
    }
    return true;
}

pub fn find_data_member_read(file: auto, access: ExprId): u64? {
    const members = file.known_objects();
    const read_opt = members.find_data_read(file.file, access);
    if (read_opt == null) return null;
    const read = read_opt.?;
    const left_out = file.inputs.library_functions.left_out_declarations();
    if (!left_out.is_object_never_handed_on(read.object.file, read.object.id)) {
        return null;
    }
    return read.value;
}

pub fn compute_enum_member_values(
    allocator: std.mem.Allocator,
    file: auto,
    declaration: EnumId,
): std.array_list.Managed(EnumMemberEntry)! {
    const hir = file.hir;
    let members = std.array_list.Managed(EnumMemberEntry).init(allocator);
    errdefer members.deinit();
    let iter = hir.enumAt(declaration).members.iter();
    while (member := iter.next()) {
        const data = hir.enumMemberAt(member);
        if (data.has_computed_name()) {
            continue;
        }
        const value: EnumMemberValue = if (initializer := data.init.some())
            classify_enum_initializer(file, member, initializer)
        else if (members.items.len == 0)
            EnumMemberValue{ Number: 0.0 }
        else switch (members.items[members.items.len - 1].value) {
            .Number number => EnumMemberValue{ Number: number + 1.0 },
            .ComputedNumber, .PreviousPlusOne => EnumMemberValue.PreviousPlusOne,
            else => EnumMemberValue.Missing,
        };
        members.append(EnumMemberEntry{ member: member, value: value })?;
    }
    return members;
}

fn find_transpiler_constant(file: auto, member: EnumMemberId): TranspilerConstant? {
    const members = file.known_objects();
    if (value := members.find_value_in_place(file.file, member)) {
        return switch (value) {
            .Number n => TranspilerConstant{ KnownNumber: n },
            .String s => TranspilerConstant{ KnownString: s },
            else => TranspilerConstant.KnownOther,
        };
    }
    const constant_opt = file.queries.enum_member_value(member) catch return null;
    if (constant_opt == null) return null;
    const constant = constant_opt.?;
    const is_left_to_run_time =
        constant.rests_on_inexact_power && !constant.reads_other_file_or_variable;
    if (!is_left_to_run_time) {
        return null;
    }
    return switch (constant.value) {
        .Number => TranspilerConstant.NumberLeftToRunTime,
        .String => TranspilerConstant.StringLeftToRunTime,
    };
}

fn classify_enum_initializer(
    file: auto,
    member: EnumMemberId,
    initializer: ExprId,
): EnumMemberValue {
    if (tc := find_transpiler_constant(file, member)) {
        return switch (tc) {
            .KnownNumber number => EnumMemberValue{ Number: number },
            .KnownString text => EnumMemberValue{ String: text },
            .NumberLeftToRunTime => EnumMemberValue{ ComputedNumber: initializer },
            .StringLeftToRunTime => EnumMemberValue{ ComputedString: initializer },
            .KnownOther => classify_by_known_primitive(file, initializer),
        };
    }
    return classify_by_known_primitive(file, initializer);
}

fn classify_by_known_primitive(file: auto, initializer: ExprId): EnumMemberValue {
    return switch (find_known_primitive(file, initializer)) {
        .String => EnumMemberValue{ ComputedString: initializer },
        else => EnumMemberValue{ Computed: initializer },
    };
}

fn find_known_primitive(file: auto, expression: ExprId): KnownPrimitive {
    if (file.queries.is_stack_low()) {
        return KnownPrimitive.Other;
    }
    switch (file.decisions().decision(expression)) {
        .Constant constant => return KnownPrimitive.of_constant(constant),
        else => {}
    }
    return switch (file.hir.exprAt(expression).kind) {
        .String, .Template => KnownPrimitive.String,
        .Null => KnownPrimitive.Null,
        .Unary u => switch (u.op) {
            .Typeof => KnownPrimitive.String,
            .Void => KnownPrimitive.Undefined,
            else => KnownPrimitive.Other,
        },
        .Binary b => find_binary_primitive(file, b.op, b.left, b.right),
        .Assign a => if (a.op == null) find_known_primitive(file, a.value) else KnownPrimitive.Other,
        .Cond c => blk: {
            const branches = file.hir.branches(c.branches);
            break :blk find_either_primitive(file, branches.yes, branches.no);
        },
        .As x => find_known_primitive(file, x.expr),
        .Satisfies x => find_known_primitive(file, x.expr),
        .AsConst expr => find_known_primitive(file, expr),
        .NonNull expr => find_known_primitive(file, expr),
        .Instantiation x => find_known_primitive(file, x.expr),
        .Ident, .Dot, .Index => blk: {
            const tc = find_inlined_enum_member(file, expression);
            if (tc == null) break :blk KnownPrimitive.Other;
            break :blk switch (tc.?) {
                .KnownString, .StringLeftToRunTime => KnownPrimitive.String,
                else => KnownPrimitive.Other,
            };
        },
        else => KnownPrimitive.Other,
    };
}

fn find_binary_primitive(file: auto, op: auto, left: ExprId, right: ExprId): KnownPrimitive {
    return switch (op) {
        .Add => blk: {
            const left_prim = find_known_primitive(file, left);
            const right_prim = find_known_primitive(file, right);
            if (left_prim == KnownPrimitive.String || right_prim == KnownPrimitive.String) {
                break :blk KnownPrimitive.String;
            }
            break :blk KnownPrimitive.Other;
        },
        .Comma => find_known_primitive(file, right),
        .And, .Or => find_either_primitive(file, left, right),
        .Nullish => blk: {
            if (file.decisions().is_dead_expr(right)) {
                break :blk find_known_primitive(file, left);
            }
            const left_prim = find_known_primitive(file, left);
            const right_prim = find_known_primitive(file, right);
            break :blk switch (left_prim) {
                .Null, .Undefined => right_prim,
                .String, .Other => left_prim,
            };
        },
        else => KnownPrimitive.Other,
    };
}

fn find_either_primitive(file: auto, first: ExprId, second: ExprId): KnownPrimitive {
    const decisions = file.decisions();
    const first_dead = decisions.is_dead_expr(first);
    const second_dead = decisions.is_dead_expr(second);
    if (first_dead) {
        return find_known_primitive(file, second);
    }
    if (second_dead) {
        return find_known_primitive(file, first);
    }
    const first_prim = find_known_primitive(file, first);
    const second_prim = find_known_primitive(file, second);
    if (first_prim == second_prim) {
        return first_prim;
    }
    return KnownPrimitive.Other;
}

fn find_inlined_enum_member(file: auto, reference: ExprId): TranspilerConstant? {
    const is_ident = switch (file.hir.exprAt(reference).kind) {
        .Ident => true,
        else => false,
    };
    if (!is_ident) {
        const member_opt = file.queries.accessed_enum_member(reference) catch return null;
        if (member := member_opt) {
            return find_transpiler_constant(file, member);
        }
        return null;
    }
    const bound = file.bound;
    const symbol = switch (bound.binding(reference)) {
        .Symbol s => s,
        else => return null,
    };
    const decls = bound.symbol(symbol).decls;
    if (decls.len != 1) return null;
    return switch (decls[0]) {
        .EnumMember member => find_transpiler_constant(file, member),
        else => null,
    };
}
