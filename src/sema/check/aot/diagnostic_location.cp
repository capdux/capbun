// Source: bun-v1.5.0 src/sema/check/aot/diagnostic_location.rs | Eco: standalone

pub type FileId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type PatId = u32;
pub type Node = u32;
pub type Sym = u64;

pub const NOWHERE_FILE: FileId = 0xFFFF_FFFF;

pub struct Reported { file: FileId = NOWHERE_FILE, start: u32 = 0, end: u32 = 0 }
pub struct SpanLocation { file: FileId, start: u32, end: u32 }
pub type SpanLocationOpt = SpanLocation?;
pub struct FileExpr { file: FileId, expr: ExprId }
pub struct FileFn { file: FileId, func: FnId }
pub struct FilePat { file: FileId, pattern: PatId }

pub union(enum) Query {
    Expr: FileExpr, ExprInFlowLoop: FileExpr, Call: FileExpr,
    Return: FileFn, ReturnAtFirstLook: FileFn,
    Pat: FilePat, ParameterSymbol: FilePat,
    Symbol: Sym, Declared: Sym, Bases: Sym, BaseConstructor: Sym,
    Other: void,
}

pub const FileU32PosFn = *const fn (*!?, FileId, u32) u32;
pub const FirstDeclLocationFn = *const fn (*!?, Sym) SpanLocationOpt;
pub const SpanOfNodeFn = *const fn (*!?, Node) SpanLocation;

pub struct DiagnosticLocator {
    ctx: *!? = null,
    is_compile_build: bool = false,
    stack: []const Query = [],
    current_node: Node? = null,
    current_source_element: Node? = null,
    start_of: FileU32PosFn,
    end_of_expr: FileU32PosFn,
    fn_start: FileU32PosFn,
    pat_pos: FileU32PosFn,
    first_decl_location: FirstDeclLocationFn,
    span_of_current_node: SpanOfNodeFn,

    fn locate_global_diagnostic(owner: Query?, diagnostic: *Reported) {
        if (diagnostic.file != NOWHERE_FILE || !_.is_compile_build) return;
        let loc: SpanLocation? = null;
        if (q := owner) {
            loc = _.query_location(q);
        }
        if (loc == null) {
            let i: usize = _.stack.len;
            while (i > 0) {
                i -= 1;
                if (found := _.query_location(_.stack[i])) {
                    loc = found;
                    break;
                }
            }
        }
        if (loc == null) {
            const cur = _.current_node ?? _.current_source_element;
            if (node := cur) {
                loc = _.span_of_current_node(_.ctx, node);
            }
        }
        if (found := loc) {
            diagnostic.file = found.file;
            diagnostic.start = found.start;
            diagnostic.end = found.end;
        }
    }

    fn query_location(query: Query): SpanLocation? {
        switch (query) {
            .Expr fe => return SpanLocation{ file: fe.file, start: _.start_of(_.ctx, fe.file, fe.expr), end: _.end_of_expr(_.ctx, fe.file, fe.expr) },
            .ExprInFlowLoop fe => return SpanLocation{ file: fe.file, start: _.start_of(_.ctx, fe.file, fe.expr), end: _.end_of_expr(_.ctx, fe.file, fe.expr) },
            .Call fe => return SpanLocation{ file: fe.file, start: _.start_of(_.ctx, fe.file, fe.expr), end: _.end_of_expr(_.ctx, fe.file, fe.expr) },
            .Return ff => return SpanLocation{ file: ff.file, start: _.fn_start(_.ctx, ff.file, ff.func), end: 0 },
            .ReturnAtFirstLook ff => return SpanLocation{ file: ff.file, start: _.fn_start(_.ctx, ff.file, ff.func), end: 0 },
            .Pat fp => return SpanLocation{ file: fp.file, start: _.pat_pos(_.ctx, fp.file, fp.pattern), end: 0 },
            .ParameterSymbol fp => return SpanLocation{ file: fp.file, start: _.pat_pos(_.ctx, fp.file, fp.pattern), end: 0 },
            .Symbol sym => return _.first_decl_location(_.ctx, sym),
            .Declared sym => return _.first_decl_location(_.ctx, sym),
            .Bases sym => return _.first_decl_location(_.ctx, sym),
            .BaseConstructor sym => return _.first_decl_location(_.ctx, sym),
            .Other => return null,
        }
    }
}
