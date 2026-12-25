// Source: bun-v1.5.0 src/sema/check/related_expected.rs | Eco: standalone
//! Where a subexpression's expected type comes from (`elaborateError` related info).

pub type FileId = u32;
pub type TypeId = u32;
pub type Atom = u32;
pub type Sym = u32;

pub struct FileSpan { file: FileId, start: u32, end: u32 }
pub struct SpanRange { start: u32, end: u32 }
pub struct FileNode { file: FileId, node: u32 }
pub struct FileExpr { file: FileId, expr: u32 }
pub struct FileFunc { file: FileId, func: u32 }
pub struct FileMember { file: FileId, member: u32 }
pub union(enum) Decl { cls: u32, func: u32, other: u32 }
pub struct FileDecl { file: FileId, decl: Decl }
pub union(enum) PropertyLookup { missing, no_decl, span: FileSpan }
pub enum RangeKind: u8 { type_node, member }

pub union(enum) Origin {
    type_literal: FileNode, mapped: FileNode,
    object_literal: FileExpr, widened_literal: FileExpr,
    class_static: Sym, function: Sym, enum_object: Sym, module: Sym, namespace_mod: Sym,
    global_this,
}

pub union(enum) TypeData { ref_sym: Sym, fns_first: FileFunc?, anon: Origin, other }

pub struct Reported {
    span: FileSpan, code: u32, arg0: []const u8 = "", arg1: []const u8 = "",
    static fn bare(span: FileSpan, code: u32): Reported { return Reported{ span: span, code: code }; }
}

pub struct RelatedExpectedChecker {
    ctx: *!? = null,
    relation_too_complex: bool = false,
    is_lib_fn: *const fn (*!?, FileId) bool,
    is_symbol_name_fn: *const fn (*!?, Atom) bool,
    key_type_of_name_fn: *const fn (*!?, Atom) TypeId?,
    type_to_string_fn: *const fn (*!?, TypeId) []const u8,
    atom_text_fn: *const fn (*!?, Atom) []const u8,
    new_diagnostic_fn: *const fn (*!?, FileSpan, u32, []const u8, []const u8) Reported,
    hir_text_empty_fn: *const fn (*!?, FileId) bool,
    hir_type_node_pos_fn: *const fn (*!?, FileId, u32) u32,
    end_of_type_node_fn: *const fn (*!?, FileId, u32) u32,
    start_inside_parens_fn: *const fn (*!?, FileId, u32) u32,
    end_inside_parens_fn: *const fn (*!?, FileId, u32) u32,
    get_property_fn: *const fn (*!?, TypeId, Atom) u32?,
    span_of_prop_decl_fn: *const fn (*!?, u32) FileSpan?,
    type_data_fn: *const fn (*!?, TypeId) TypeData,
    span_of_sig_decl_fn: *const fn (*!?, FileId, u32) FileSpan,
    first_decl_of_fn: *const fn (*!?, Sym) FileDecl?,
    error_range_of_class_fn: *const fn (*!?, FileId, u32) SpanRange,
    span_of_decl_fn: *const fn (*!?, FileId, Decl) FileSpan?,
    reduced_apparent_type_fn: *const fn (*!?, TypeId) TypeId,
    structured_members_fn: *const fn (*!?, TypeId) u32?,
    applicable_index_decl_fn: *const fn (*!?, u32, TypeId) FileMember?,
    hir_member_start_fn: *const fn (*!?, FileId, u32) u32,
    error_range_of_member_fn: *const fn (*!?, FileId, u32) SpanRange,

    fn expectedProperty(*_, target: TypeId, name: Atom): Reported? {
        const too_complex = _.relation_too_complex;
        const related = _.relatedInfoForExpectedProperty(target, name);
        _.relation_too_complex = too_complex;
        return related;
    }

    fn relatedInfoForExpectedProperty(*_, target: TypeId, name: Atom): Reported? {
        const prop = _.firstDeclarationOfProperty(target, name);
        if (prop == .missing) {
            if (sig := _.declarationOfApplicableIndexSignature(target, name)) {
                if (!_.is_lib_fn(_.ctx, sig.file)) return Reported.bare(sig, 6501);
            }
        }
        let decl_span: FileSpan = undefined;
        switch (prop) {
            .span s => decl_span = s,
            .missing, .no_decl => {
                const opt = _.firstDeclarationOfTypeSymbol(target);
                if (opt == null) return null;
                decl_span = opt.?;
            },
        }
        if (_.is_lib_fn(_.ctx, decl_span.file)) return null;
        let prop_name: []const u8 = "";
        if (_.is_symbol_name_fn(_.ctx, name)) {
            const opt_key = _.key_type_of_name_fn(_.ctx, name);
            if (opt_key == null) return null;
            prop_name = _.type_to_string_fn(_.ctx, opt_key.?);
        } else prop_name = _.atom_text_fn(_.ctx, name);
        return _.new_diagnostic_fn(_.ctx, decl_span, 6500, prop_name, _.type_to_string_fn(_.ctx, target));
    }

    fn spanInFile(file: FileId, start: u32, kind: RangeKind, id: u32): FileSpan {
        if (_.hir_text_empty_fn(_.ctx, file)) return FileSpan{ file: file, start: start, end: start };
        const r = switch (kind) {
            .type_node => SpanRange{ start: start, end: _.end_of_type_node_fn(_.ctx, file, id) },
            .member => _.error_range_of_member_fn(_.ctx, file, id),
        };
        return FileSpan{ file: file, start: r.start, end: r.end };
    }

    fn firstDeclarationOfProperty(*_, ty: TypeId, name: Atom): PropertyLookup {
        const opt_prop = _.get_property_fn(_.ctx, ty, name);
        if (opt_prop == null) return .missing;
        if (span := _.span_of_prop_decl_fn(_.ctx, opt_prop.?)) return PropertyLookup{ span: span };
        return .no_decl;
    }

    fn firstDeclarationOfTypeSymbol(*_, ty: TypeId): FileSpan? {
        let sym: Sym = 0;
        switch (_.type_data_fn(_.ctx, ty)) {
            .ref_sym target => sym = target,
            .fns_first opt_fn => {
                if (opt_fn == null) return null;
                return _.span_of_sig_decl_fn(_.ctx, opt_fn.?.file, opt_fn.?.func);
            },
            .anon origin => switch (origin) {
                .type_literal fn_node, .mapped fn_node => {
                    const start = _.hir_type_node_pos_fn(_.ctx, fn_node.file, fn_node.node);
                    return _.spanInFile(fn_node.file, start, .type_node, fn_node.node);
                },
                .object_literal fe, .widened_literal fe => {
                    const start = _.start_inside_parens_fn(_.ctx, fe.file, fe.expr);
                    return FileSpan{ file: fe.file, start: start, end: _.end_inside_parens_fn(_.ctx, fe.file, fe.expr) };
                },
                .class_static s, .function s, .enum_object s, .module s, .namespace_mod s => sym = s,
                .global_this => return null,
            },
            .other => return null,
        }
        const opt_fd = _.first_decl_of_fn(_.ctx, sym);
        if (opt_fd == null) return null;
        const fd = opt_fd.?;
        return switch (fd.decl) {
            .cls c => blk: {
                const r = _.error_range_of_class_fn(_.ctx, fd.file, c);
                break :blk FileSpan{ file: fd.file, start: r.start, end: r.end };
            },
            .func f => _.span_of_sig_decl_fn(_.ctx, fd.file, f),
            .other => _.span_of_decl_fn(_.ctx, fd.file, fd.decl),
        };
    }

    fn declarationOfApplicableIndexSignature(*_, target: TypeId, name: Atom): FileSpan? {
        const ty = _.reduced_apparent_type_fn(_.ctx, target);
        const opt_members = _.structured_members_fn(_.ctx, ty);
        if (opt_members == null) return null;
        const opt_key = _.key_type_of_name_fn(_.ctx, name);
        if (opt_key == null) return null;
        const opt_fm = _.applicable_index_decl_fn(_.ctx, opt_members.?, opt_key.?);
        if (opt_fm == null) return null;
        const fm = opt_fm.?;
        return _.spanInFile(fm.file, _.hir_member_start_fn(_.ctx, fm.file, fm.member), .member, fm.member);
    }
}
