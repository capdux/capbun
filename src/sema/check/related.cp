// Source: bun-v1.5.0 src/sema/check/related.rs | Eco: standalone

pub type FileId = u32;
pub type Sym = u32;
pub type DeclId = u32;

pub struct FileSpan { file: FileId, start: u32, end: u32 }
pub struct SpanRange { start: u32, end: u32 }
pub enum DeclKind: u8 { Other, Member, Property, EnumMember, Expando, ThisProperty }
pub struct Decl { kind: DeclKind = .Other, id: DeclId = 0 }
pub struct FileDecl { file: FileId, decl: Decl }
pub enum PropSourceKind: u8 { Literal, Symbol, Intersected, Copy, ReverseMapped, Mapped, Type }
pub struct PropSource { kind: PropSourceKind = .Type, file: FileId = 0, id: u32 = 0, parts: []const Prop = [] }
pub struct Prop { source: PropSource = PropSource{}, value_decl: PropSource? = null, modifier_parts: []const Prop = [] }
pub struct Reported { at: FileSpan, code: u32, name: []const u8 }

pub type SpanRangeOpt = SpanRange?;
pub type U32Opt = u32?;
pub type FileDeclOpt = FileDecl?;

pub struct RelatedSpanChecker {
    ctx: *!? = null,
    end_of_token_at: *const fn (*!?, FileId, u32) u32,
    end_of_name_at: *const fn (*!?, FileId, u32) u32,
    error_range_of_declaration: *const fn (*!?, FileId, Decl) SpanRangeOpt,
    declaration_name_start: *const fn (*!?, FileId, Decl) U32Opt,
    canonical_sym: *const fn (*!?, Sym) Sym,
    value_declaration: *const fn (*!?, Sym) FileDeclOpt,
    first_decl_of_sym: *const fn (*!?, Sym) FileDeclOpt,
    hir_node_pos: *const fn (*!?, FileId, u32) u32,

    fn span_of_token(file: FileId, start: u32): FileSpan {
        return FileSpan{ file: file, start: start, end: _.end_of_token_at(_.ctx, file, start) };
    }

    fn error_span_of_declaration(file: FileId, decl: Decl): FileSpan? {
        if (r := _.error_range_of_declaration(_.ctx, file, decl)) {
            return FileSpan{ file: file, start: r.start, end: r.end };
        }
        return _.span_of_declaration(file, decl);
    }

    fn span_of_declaration(file: FileId, decl: Decl): FileSpan? {
        const start_opt = _.declaration_name_start(_.ctx, file, decl);
        if (start_opt == null) return null;
        const start = start_opt.?;
        if (decl.kind == .Member || decl.kind == .Property || decl.kind == .EnumMember) {
            const name_end = _.end_of_name_at(_.ctx, file, start);
            const end = if (name_end > start) name_end else start;
            return FileSpan{ file: file, start: start, end: end };
        }
        return _.span_of_token(file, start);
    }

    fn span_of_symbol(sym: Sym): FileSpan? {
        const canon = _.canonical_sym(_.ctx, sym);
        if (fd := _.value_declaration(_.ctx, canon)) return _.span_of_declaration(fd.file, fd.decl);
        if (fd := _.first_decl_of_sym(_.ctx, sym)) return _.span_of_declaration(fd.file, fd.decl);
        return null;
    }

    fn span_of_prop(prop: Prop): FileSpan? {
        if (vd := prop.value_decl) {
            return switch (vd.kind) {
                .Literal => _.span_of_token(vd.file, _.hir_node_pos(_.ctx, vd.file, vd.id)),
                .Symbol => {
                    if (fd := _.value_declaration(_.ctx, vd.id)) {
                        if (fd.decl.kind == .Expando || fd.decl.kind == .ThisProperty) {
                            return _.span_of_token(fd.file, _.hir_node_pos(_.ctx, fd.file, fd.decl.id));
                        }
                    }
                    return _.span_of_symbol(vd.id);
                }
                .Type, .Intersected, .Mapped, .Copy, .ReverseMapped => null,
            };
        }
        return null;
    }

    fn span_of_first_prop_declaration(*_, prop: Prop): FileSpan? {
        return _.span_of_first_prop_declaration_within(prop, 0);
    }

    fn span_of_first_prop_declaration_within(*_, prop: Prop, depth: u32): FileSpan? {
        if (depth > 8) return null;
        return switch (prop.source.kind) {
            .Literal => _.error_span_of_declaration(prop.source.file, Decl{ kind: .Property, id: prop.source.id }),
            .Symbol => {
                if (fd := _.first_decl_of_sym(_.ctx, prop.source.id)) {
                    return _.error_span_of_declaration(fd.file, fd.decl);
                }
                return null;
            }
            .Intersected, .Copy, .ReverseMapped => {
                for (part of prop.source.parts) {
                    if (sp := _.span_of_first_prop_declaration_within(part, depth + 1)) return sp;
                }
                return null;
            }
            .Mapped => {
                for (part of prop.modifier_parts) {
                    if (sp := _.span_of_first_prop_declaration_within(part, depth + 1)) return sp;
                }
                return null;
            }
            .Type => null,
        };
    }

    fn declared_here(at: FileSpan, name: []const u8): Reported {
        return Reported{ at: at, code: 2728, name: name };
    }
}
