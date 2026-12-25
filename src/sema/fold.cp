// Source: bun-v1.5.0 src/sema/fold.rs | Eco: standalone
//! Constant folding results (`Decisions`, `Constant`, `FoldedValue`, `Decision`, `NodeBits`),
//! fold error diagnostics, and standalone unary/binary/template folding entry points.

pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type NodeData = u32;
pub const KNOWN_LENGTH: Atom = 7;

pub enum UnOp: u8 { Void, Plus, Minus, BitNot, Not, Typeof, Delete, PreInc, PreDec, PostInc, PostDec }
pub enum BinOp: u8 {
    Add, Sub, Mul, Div, Rem, Pow, Shl, Shr, UShr, BitAnd, BitOr, BitXor,
    Lt, Le, Gt, Ge, EqEq, NotEq, EqEqEq, NotEqEq, In, Instanceof, And, Or, Nullish, Comma,
}
pub enum Chain: u8 { No, Optional }
pub enum CommonJsEvidence: u8 { Module, Exports, Require }
pub enum ImportSpecifier: u8 { Unknown, Static, Dynamic }
pub struct ImportedName { module: Atom = 0, name: Atom = 0 }

pub union(enum) DataValue {
    Undefined: void, Null: void, Boolean: bool, Number: f64, String: Atom, BigInt: Atom,
    Array: u32, Object: u32, Temporal: u32,
}

pub union(enum) Constant {
    Undefined: void, Null: void, Boolean: bool, Number: f64, String: Atom, BigInt: Atom,

    fn toDataValue(): DataValue {
        return switch (_) {
            .Undefined => DataValue{ Undefined: {} },
            .Null => DataValue{ Null: {} },
            .Boolean => |v| DataValue{ Boolean: v },
            .Number => |n| DataValue{ Number: n },
            .String => |s| DataValue{ String: s },
            .BigInt => |b| DataValue{ BigInt: b },
        };
    }

    fn isStringOrNumber(): bool {
        return switch (_) { .String, .Number => true, else => false };
    }
}

pub union(enum) FoldedValue { Unknown: void, Constant: Constant, ConstantOutsideDeadZone: Constant }
pub union(enum) FoldedData { Unknown: void, Known: DataValue }
pub struct LengthOfNamedText { name: ExprId = 0, length: Constant = Constant{ Undefined: {} }, name_runs_for_its_check: bool = false }

pub union(enum) Decision {
    Unknown: void,
    Constant: Constant,
    GlobalPath: []const Atom,
    Data: *const DataValue!,
    DeferredData: void,

    static fn ofData(data: *const DataValue!): Decision {
        const value = unsafe { data.* };
        return switch (value) {
            .Undefined => Decision{ Constant: Constant{ Undefined: {} } },
            .Null => Decision{ Constant: Constant{ Null: {} } },
            .Boolean => |v| Decision{ Constant: Constant{ Boolean: v } },
            .Number => |n| Decision{ Constant: Constant{ Number: n } },
            .String => |s| Decision{ Constant: Constant{ String: s } },
            .BigInt => |b| Decision{ Constant: Constant{ BigInt: b } },
            .Array, .Object => Decision{ Data: data },
            .Temporal => Decision{ Unknown: {} },
        };
    }
}

pub struct NodeBits {
    words: []const u64 = [],

    static fn empty(): NodeBits {
        let z: [0]u64 = undefined;
        return NodeBits{ words: z[0..0] };
    }

    static fn ofPositions(positions: []const usize, alloc_u64: *const fn (*!?, usize) []u64, ctx: *!?): NodeBits {
        if (positions.len == 0) return NodeBits.empty();
        let max_pos: usize = 0;
        for (pos of positions) { if (pos > max_pos) max_pos = pos; }
        let words = alloc_u64(ctx, max_pos / 64 + 1);
        for (*w of words) w.* = 0;
        for (pos of positions) { words[pos / 64] |= @as(u64, 1) << u6(pos % 64); }
        return NodeBits{ words: words };
    }

    fn has(index: usize): bool {
        const word_idx = index / 64;
        if (word_idx >= _.words.len) return false;
        return ((_.words[word_idx] >> u6(index % 64)) & 1) != 0;
    }

    fn iter(): NodeBitsIter {
        return NodeBitsIter{ words: _.words, word_idx: 0, rest: if (_.words.len > 0) _.words[0] else 0 };
    }

    fn eql(other: NodeBits): bool { return std.mem.eql(u64, _.words, other.words); }
}

pub struct NodeBitsIter {
    words: []const u64 = [], word_idx: usize = 0, rest: u64 = 0,

    fn next(*_): usize? {
        while (_.rest == 0) {
            _.word_idx += 1;
            if (_.word_idx >= _.words.len) return null;
            _.rest = _.words[_.word_idx];
        }
        const tz: usize = @ctz(_.rest);
        const pos = _.word_idx * 64 + tz;
        _.rest &= _.rest -% 1;
        return pos;
    }
}

pub struct DeadLinksIter {
    dead: []const u64 = [], links: []const u64 = [], word_idx: usize = 0, rest: u64 = 0,

    static fn init(dead: []const u64, links: []const u64): DeadLinksIter {
        const w0 = (if (dead.len > 0) dead[0] else 0) | (if (links.len > 0) links[0] else 0);
        return DeadLinksIter{ dead: dead, links: links, word_idx: 0, rest: w0 };
    }

    fn next(*_): ExprId? {
        const total = if (_.dead.len > _.links.len) _.dead.len else _.links.len;
        while (_.rest == 0) {
            _.word_idx += 1;
            if (_.word_idx >= total) return null;
            const d = if (_.word_idx < _.dead.len) _.dead[_.word_idx] else 0;
            const l = if (_.word_idx < _.links.len) _.links[_.word_idx] else 0;
            _.rest = d | l;
        }
        const tz: usize = @ctz(_.rest);
        const pos = _.word_idx * 64 + tz;
        _.rest &= _.rest -% 1;
        return u32(pos);
    }
}

pub struct FoldedConstant { expr: ExprId = 0, constant: Constant = Constant{ Undefined: {} }, checks_dead_zone: bool = false, is_known_to_bun_run: bool = false }
pub enum MadeByCall: u8 { WholePath, Part }
pub struct ExprDecision { expr: ExprId = 0, decision: Decision = Decision{ Unknown: {} } }
pub struct ExprConstant { expr: ExprId = 0, constant: Constant = Constant{ Undefined: {} } }
pub struct ExprSpecifier { expr: ExprId = 0, specifier: ImportSpecifier = .Unknown }
pub struct ExprAtom { expr: ExprId = 0, atom: Atom = 0 }
pub struct ExprMadeByCall { expr: ExprId = 0, made: MadeByCall = .Part }
pub struct BinaryExpr { left: ExprId = 0, right: ExprId = 0, op: BinOp = .Add }
pub struct DotExpr { obj: ExprId = 0, name: Atom = 0, chain: Chain = .No }
pub struct Branches { yes: ExprId = 0, no: ExprId = 0 }

pub union(enum) ExprKind {
    Null: void, True: void, False: void, Number: u32, String: Atom, BigInt: Atom,
    Ident: Atom, Dot: DotExpr, Binary: BinaryExpr, Cond: u32, Other: void,
}

pub struct ExprNode { kind: ExprKind = ExprKind{ Other: {} } }

pub struct HirFile {
    exprs: []const ExprNode = [], numbers: []const f64 = [], branches_list: []const Branches = [],

    fn getExpr(expr: ExprId): ExprNode? {
        const idx = usize(expr);
        if (idx >= _.exprs.len) return null;
        return _.exprs[idx];
    }

    fn branches(index: u32): Branches {
        const idx = usize(index);
        if (idx < _.branches_list.len) return _.branches_list[idx];
        return Branches{};
    }
}

pub struct Decisions {
    decided: []const ExprDecision = [],
    is_decided: NodeBits = NodeBits{},
    constants: []const FoldedConstant = [],
    is_constant: NodeBits = NodeBits{},
    strings_and_numbers_of_bun_run_alone: NodeBits = NodeBits{},
    strings_and_numbers_under_minify_syntax: NodeBits = NodeBits{},
    specifiers: []const ExprSpecifier = [],
    paths_from_own_directory: []const ExprId = [],
    paths_made_by_calls: []const ExprId = [],
    paths_written_from_own_directory: []const ExprAtom = [],
    names_made_by_calls: []const ExprMadeByCall = [],
    data_literals: NodeBits = NodeBits{},
    dead_exprs: NodeBits = NodeBits{},
    dead_stmts: NodeBits = NodeBits{},
    dead_functions: NodeBits = NodeBits{},
    dead_exprs_in_bun_run: NodeBits = NodeBits{},
    dead_stmts_in_bun_run: NodeBits = NodeBits{},
    dead_exprs_under_minify_syntax: NodeBits = NodeBits{},
    dead_stmts_under_minify_syntax: NodeBits = NodeBits{},
    short_circuited_links: NodeBits = NodeBits{},
    constant_reads: []const ExprConstant = [],
    constants_outside_dead_zones: []const ExprConstant = [],
    truthy_without_effects: NodeBits = NodeBits{},
    member_reads: NodeBits = NodeBits{},
    folded_under_minify_syntax: NodeBits = NodeBits{},
    goes_on_to_the_right: []const ExprId = [],
    stands_alone_in_bun_run: NodeBits = NodeBits{},

    fn isConstantUnderMinifySyntax(hir: HirFile, expr: ExprId): bool {
        return _.isConstantInBunRun(hir, expr) || _.folded_under_minify_syntax.has(usize(expr));
    }

    fn constantRead(expr: ExprId): Constant? {
        if (idx := binarySearchExprConstant(_.constant_reads, expr)) return _.constant_reads[idx].constant;
        return null;
    }

    fn constantOutsideDeadZone(expr: ExprId): Constant? {
        if (idx := binarySearchExprConstant(_.constants_outside_dead_zones, expr)) return _.constants_outside_dead_zones[idx].constant;
        return null;
    }

    fn decision(expr: ExprId): Decision {
        if (!_.is_decided.has(usize(expr))) return Decision{ Unknown: {} };
        if (idx := binarySearchExprDecision(_.decided, expr)) return _.decided[idx].decision;
        return Decision{ Unknown: {} };
    }

    fn findFoldedConstant(expr: ExprId): FoldedConstant? {
        if (!_.is_constant.has(usize(expr))) return null;
        return _.findListedConstant(expr);
    }

    fn findListedConstant(expr: ExprId): FoldedConstant? {
        if (idx := binarySearchFoldedConstant(_.constants, expr)) return _.constants[idx];
        return null;
    }

    fn constant(hir: HirFile, expr: ExprId): FoldedValue {
        const node_opt = hir.getExpr(expr);
        if (node_opt == null) return FoldedValue{ Unknown: {} };
        if (lit := literalConstant(hir, node_opt.?.kind)) return FoldedValue{ Constant: lit };
        if (entry := _.findFoldedConstant(expr)) {
            if (entry.checks_dead_zone) return FoldedValue{ ConstantOutsideDeadZone: entry.constant };
            return FoldedValue{ Constant: entry.constant };
        }
        return FoldedValue{ Unknown: {} };
    }

    fn lengthOfNamedText(hir: HirFile, read: ExprId): LengthOfNamedText? {
        const node_opt = hir.getExpr(read);
        if (node_opt == null) return null;
        const dot = switch (node_opt.?.kind) { .Dot => |d| d, else => return null };
        if (dot.chain != .No || dot.name != KNOWN_LENGTH) return null;
        const name_opt = hir.getExpr(dot.obj);
        if (name_opt == null) return null;
        switch (name_opt.?.kind) { .Ident => {}, else => return null }
        const name_is_str = switch (_.constant(hir, dot.obj)) {
            .Constant => |c| switch (c) { .String => true, else => false },
            .ConstantOutsideDeadZone => |c| switch (c) { .String => true, else => false },
            .Unknown => false,
        };
        if (!name_is_str) return null;
        return switch (_.constant(hir, read)) {
            .Constant => |c| switch (c) {
                .Number => LengthOfNamedText{ name: dot.obj, length: c, name_runs_for_its_check: false },
                else => null,
            },
            .ConstantOutsideDeadZone => |c| switch (c) {
                .Number => LengthOfNamedText{ name: dot.obj, length: c, name_runs_for_its_check: true },
                else => null,
            },
            .Unknown => null,
        };
    }

    fn foldsTextThat(pred: *const fn (*const void!, Atom) bool, pred_ctx: *const void!): bool {
        for (it of _.constants) {
            switch (it.constant) {
                .String => |text| { if (pred(pred_ctx, text)) return true; },
                else => {},
            }
        }
        return false;
    }

    fn isConstantInBunRun(hir: HirFile, expr: ExprId): bool {
        const node_opt = hir.getExpr(expr);
        if (node_opt == null) return false;
        if (literalConstant(hir, node_opt.?.kind) != null) return true;
        if (entry := _.findFoldedConstant(expr)) return entry.is_known_to_bun_run;
        return false;
    }

    fn isStringOrNumberInBunRun(hir: HirFile, expr: ExprId): bool {
        return switch (_.constant(hir, expr)) {
            .Constant => |c| c.isStringOrNumber() && _.isConstantInBunRun(hir, expr),
            .ConstantOutsideDeadZone => |c| c.isStringOrNumber() && _.isConstantInBunRun(hir, expr),
            .Unknown => _.strings_and_numbers_of_bun_run_alone.has(usize(expr)),
        };
    }

    fn isStringOrNumberUnderMinifySyntax(hir: HirFile, expr: ExprId): bool {
        return switch (_.constant(hir, expr)) {
            .Constant => |c| c.isStringOrNumber() && _.isConstantUnderMinifySyntax(hir, expr),
            .ConstantOutsideDeadZone => |c| c.isStringOrNumber() && _.isConstantUnderMinifySyntax(hir, expr),
            .Unknown => _.strings_and_numbers_under_minify_syntax.has(usize(expr)),
        };
    }

    fn specifier(argument: ExprId): ImportSpecifier {
        if (idx := binarySearchExprSpecifier(_.specifiers, argument)) return _.specifiers[idx].specifier;
        return .Unknown;
    }

    fn isPathFromOwnDirectory(argument: ExprId): bool { return binarySearchExprId(_.paths_from_own_directory, argument) != null; }
    fn pathsWrittenFromOwnDirectory(): []const ExprAtom { return _.paths_written_from_own_directory; }
    fn isPathMadeByCall(argument: ExprId): bool { return binarySearchExprId(_.paths_made_by_calls, argument) != null; }

    fn findWhatCallMade(argument: ExprId): MadeByCall? {
        if (idx := binarySearchExprMadeByCall(_.names_made_by_calls, argument)) return _.names_made_by_calls[idx].made;
        return null;
    }

    fn isDataLiteral(expr: ExprId): bool { return _.data_literals.has(usize(expr)); }
    fn isDeadExpr(expr: ExprId): bool { return _.dead_exprs.has(usize(expr)); }
    fn isDeadStmt(stmt: StmtId): bool { return _.dead_stmts.has(usize(stmt)); }
    fn decidedSlice(): []const ExprDecision { return _.decided; }
    fn deadExprs(): NodeBitsIter { return _.dead_exprs.iter(); }
    fn deadExprsAndShortCircuitedLinks(): DeadLinksIter { return DeadLinksIter.init(_.dead_exprs.words, _.short_circuited_links.words); }
    fn deadStmts(): NodeBitsIter { return _.dead_stmts.iter(); }
    fn operatorsThatGoOnToTheRight(): []const ExprId { return _.goes_on_to_the_right; }

    fn findOperandAloneInBunRun(hir: HirFile, operator_expr: ExprId): ExprId? {
        const node_opt = hir.getExpr(operator_expr);
        if (node_opt == null) return null;
        let left: ExprId = 0;
        let right: ExprId = 0;
        switch (node_opt.?.kind) {
            .Binary => |bin| { left = bin.left; right = bin.right; },
            .Cond => |branch_idx| { const b = hir.branches(branch_idx); left = b.yes; right = b.no; },
            else => return null,
        }
        if (_.stands_alone_in_bun_run.has(usize(left))) return left;
        if (_.stands_alone_in_bun_run.has(usize(right))) return right;
        return null;
    }

    fn hasSameCodeAndSpecifiers(other: Decisions): bool {
        if (!_.dead_exprs.eql(other.dead_exprs)) return false;
        if (!_.dead_stmts.eql(other.dead_stmts)) return false;
        if (!_.dead_exprs_in_bun_run.eql(other.dead_exprs_in_bun_run)) return false;
        if (!_.dead_stmts_in_bun_run.eql(other.dead_stmts_in_bun_run)) return false;
        if (!_.dead_exprs_under_minify_syntax.eql(other.dead_exprs_under_minify_syntax)) return false;
        if (!_.dead_stmts_under_minify_syntax.eql(other.dead_stmts_under_minify_syntax)) return false;
        if (!_.stands_alone_in_bun_run.eql(other.stands_alone_in_bun_run)) return false;
        if (_.specifiers.len != other.specifiers.len) return false;
        let i: usize = 0;
        while (i < _.specifiers.len) : (i += 1) {
            if (_.specifiers[i].expr != other.specifiers[i].expr
                || _.specifiers[i].specifier != other.specifiers[i].specifier) return false;
        }
        return true;
    }

    fn asFoldedByBunRun(): Decisions {
        let copy = _;
        copy.dead_exprs = _.dead_exprs_in_bun_run;
        copy.dead_stmts = _.dead_stmts_in_bun_run;
        return copy;
    }

    fn asFoldedUnderMinifySyntax(): Decisions {
        let copy = _;
        copy.dead_exprs = _.dead_exprs_under_minify_syntax;
        copy.dead_stmts = _.dead_stmts_under_minify_syntax;
        return copy;
    }

    fn isDeadFunction(func: FnId): bool { return _.dead_functions.has(usize(func)); }
    fn isShortCircuitedLink(expr: ExprId): bool { return _.short_circuited_links.has(usize(expr)); }
    fn isTruthyWithoutEffects(expr: ExprId): bool { return _.truthy_without_effects.has(usize(expr)); }
    fn readsMember(expr: ExprId): bool { return _.member_reads.has(usize(expr)); }
}

pub union(enum) FoldErrorKind {
    FeatureArgumentCount: void, FeatureArgumentNotString: void, FeatureFlagNotAscii: void,
    FeatureOutsideCondition: void, FeatureImportedTwice: void, UnknownBundleExport: Atom,
    ImportStatementInCommonJs: CommonJsEvidence, MacroInExportStar: void, MacroInExportFrom: void,
}

pub struct FoldError { kind: FoldErrorKind = FoldErrorKind{ FeatureArgumentCount: {} }, node: NodeData = 0 }

pub struct FoldResult {
    decisions: Decisions = Decisions{},
    errors: []const FoldError = [],
    strings_over_limit: []const ExprId = [],
    asks_for_main_module: bool = false,
    imported_names: []const ImportedName = [],
}

pub type OptConstant = Constant?;
pub const RunFolderFn = *const fn (*!?) FoldResult;
pub const EvalUnaryFn = *const fn (*const void!, UnOp, Constant) OptConstant;
pub const EvalBinaryFn = *const fn (*const void!, BinOp, Constant, Constant, usize) OptConstant;
pub const EvalIsBunRunFn = *const fn (*const void!, BinOp, Constant, Constant) bool;
pub const EvalTemplateFn = *const fn (*const void!, []const Atom, []const Constant, usize) OptConstant;

pub struct FoldHost {
    ctx: *!? = null, atoms_ctx: *const void!,
    run_folder: RunFolderFn? = null, eval_unary: EvalUnaryFn? = null,
    eval_binary: EvalBinaryFn? = null, eval_is_bun_run: EvalIsBunRunFn? = null, eval_template: EvalTemplateFn? = null,
}

pub fn foldFile(host: FoldHost): FoldResult {
    if (f := host.run_folder) return f(host.ctx);
    return FoldResult{};
}

pub fn applyUnary(host: FoldHost, op: UnOp, operand: Constant): Constant? {
    if (f := host.eval_unary) return f(host.atoms_ctx, op, operand);
    return null;
}

pub fn isComputedByTranspiler(host: FoldHost, op: BinOp, left: Constant, right: Constant): bool {
    if (f := host.eval_is_bun_run) return f(host.atoms_ctx, op, left, right);
    return false;
}

pub fn applyBinary(host: FoldHost, op: BinOp, left: Constant, right: Constant, max_string_bytes: usize): Constant? {
    if (op == .And || op == .Or || op == .Nullish || op == .Comma) return null;
    if (f := host.eval_binary) return f(host.atoms_ctx, op, left, right, max_string_bytes);
    return null;
}

pub fn applyTemplate(host: FoldHost, texts: []const Atom, substitutions: []const Constant, max_string_bytes: usize): Constant? {
    if (f := host.eval_template) return f(host.atoms_ctx, texts, substitutions, max_string_bytes);
    return null;
}

pub fn literalConstant(hir: HirFile, kind: ExprKind): Constant? {
    return switch (kind) {
        .Null => Constant{ Null: {} },
        .True => Constant{ Boolean: true },
        .False => Constant{ Boolean: false },
        .Number => |index| Constant{ Number: hir.numbers[usize(index)] },
        .String => |text| Constant{ String: text },
        .BigInt => |digits| Constant{ BigInt: digits },
        else => null,
    };
}

fn binarySearchExprId(slice: []const ExprId, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return mid;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn binarySearchExprConstant(slice: []const ExprConstant, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].expr == target) return mid;
        if (slice[mid].expr < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn binarySearchExprDecision(slice: []const ExprDecision, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].expr == target) return mid;
        if (slice[mid].expr < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn binarySearchFoldedConstant(slice: []const FoldedConstant, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].expr == target) return mid;
        if (slice[mid].expr < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn binarySearchExprSpecifier(slice: []const ExprSpecifier, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].expr == target) return mid;
        if (slice[mid].expr < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn binarySearchExprMadeByCall(slice: []const ExprMadeByCall, target: ExprId): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].expr == target) return mid;
        if (slice[mid].expr < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
