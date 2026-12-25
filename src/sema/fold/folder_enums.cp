// Source: bun-v1.5.0 src/sema/fold/folder_enums.rs | Eco: standalone
//! Compile-time folding of TypeScript enum member initializers and member reads.

pub type Atom = u32;
pub type ExprId = u32;
pub type EnumId = u32;
pub type EnumMemberId = u32;
pub type SymbolId = u32;
pub type TableId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const SYM_NAMESPACE: u32 = 1 << 0;
pub const SYM_ENUM_MEMBER: u32 = 1 << 1;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn clear(*_) { _.len = 0; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    fn pop(*_): T? { if (_.len == 0) return null; _.len -= 1; return unsafe { _.ptr.?[_.len] }; }
    fn resizeFill(*_, count: usize, fill: T) {
        if (count == 0) { _.len = 0; return; }
        const mem = unsafe { std.heap.page_allocator.alloc(T, count) } catch return;
        if (old := _.ptr) { unsafe { std.heap.page_allocator.free(old[0.._.cap]); } }
        @memset(mem, fill);
        _.ptr = mem.ptr; _.len = count; _.cap = count;
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
}

pub enum BinOp: u8 { And, Or, Nullish, Comma, Other }
pub enum Effects: u8 { None, LeftOutUnderMinifySyntax, LeftOutByBunRun, Unknown }
pub union(enum) Constant { None, Number: f64, String: Atom }
pub union(enum) Value { Unknown, Known: Constant }

pub struct Folded {
    value: Value = .Unknown, effects: Effects = .Unknown,
    static fn new(value: Value, effects: Effects): Folded { return Folded{ value: value, effects: effects }; }
}

pub struct MemberValue { value: Constant = .None, needs_minify_syntax: bool = false }

pub struct PositionSet {
    words: VecBuf<u64> = VecBuf<u64>{}, bit_len: usize = 0,
    ~init() { _.words.~init(); }
    static fn init(bit_len: usize): PositionSet {
        let s = PositionSet{ bit_len: bit_len };
        if (bit_len > 0) s.words.resizeFill((bit_len + 63) / 64, 0);
        return move s;
    }
    fn insert(*_, index: usize) {
        const word = index / 64;
        if (word >= _.words.len) return;
        const shift: u6 = @intCast(index % 64);
        let w = _.words.sliceMut();
        w[word] |= (@as(u64, 1) << shift);
    }
    fn contains(index: usize): bool {
        const word = index / 64;
        const w = _.words.slice();
        if (word >= w.len) return false;
        const shift: u6 = @intCast(index % 64);
        return ((w[word] >> shift) & 1) != 0;
    }
}

pub struct EnumMembers {
    values: VecBuf<MemberValue?> = VecBuf<MemberValue?>{},
    folded_ahead: PositionSet = PositionSet{},
    reads: PositionSet = PositionSet{},
    reads_of_results: PositionSet = PositionSet{},
    ~init() { _.values.~init(); _.folded_ahead.~init(); _.reads.~init(); _.reads_of_results.~init(); }
    static fn none(): EnumMembers { return EnumMembers{}; }
    static fn init(member_count: usize, expr_count: usize): EnumMembers {
        let m = EnumMembers{
            folded_ahead: PositionSet.init(expr_count),
            reads: PositionSet.init(expr_count),
            reads_of_results: PositionSet.init(expr_count),
        };
        m.values.resizeFill(member_count, null);
        return move m;
    }
    fn isFoldedAhead(e: ExprId): bool { return _.values.len > 0 && _.folded_ahead.contains(@intCast(e)); }
}

pub struct IdRange { start: u32 = 0, len: u32 = 0 }
pub struct CondInfo { test_expr: ExprId = NONE_ID, yes: ExprId = NONE_ID, no: ExprId = NONE_ID }
pub struct BinInfo { op: BinOp = .Other, left: ExprId = NONE_ID, right: ExprId = NONE_ID }
pub union(enum) ExprKind { Ident: Atom, LiteralOrSimple, Dot, Index, Cond: CondInfo, Binary: BinInfo, Other }
pub union(enum) Binding { Free, Symbol: SymbolId, Arguments, CommonJs }
pub union(enum) Decl { Enum: EnumId, EnumMember: EnumMemberId, Other: u32 }
pub union(enum) TreeNode { Expr: ExprId, Other: u32 }
pub struct SymbolInfo { flags: u32 = 0, exports: TableId = NONE_ID, decls: IdRange = IdRange{} }
pub struct MemberKeyPair { object: ExprId = NONE_ID, key_name: Atom = NONE_ID }

pub type OptMemberKey = MemberKeyPair?;
pub type OptSymbolId = SymbolId?;
pub type OptEnumMemberId = EnumMemberId?;
pub type OptBool = bool?;
pub type OptExprId = ExprId?;

pub const PushChildrenFn = *const fn (*const void!, TreeNode, *VecBuf<TreeNode>) void;
pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const MemberKeyFn = *const fn (*const void!, ExprId) OptMemberKey;
pub const FindLinkFn = *const fn (*const void!, ExprId) OptMemberKey;
pub const BindingFn = *const fn (*const void!, ExprId) Binding;
pub const SymbolScopeFn = *const fn (*const void!, SymbolId) u32;
pub const ContainerParamFn = *const fn (*const void!, u32) SymbolId;
pub const DeclaredSymFn = *const fn (*const void!, Decl) SymbolId;
pub const ExportedValFn = *const fn (*const void!, SymbolId) SymbolId;
pub const LookupFn = *const fn (*const void!, TableId, Atom) OptSymbolId;
pub const LastEnumMemberFn = *const fn (*const void!, EnumMemberId) OptEnumMemberId;
pub const IsDeclaredAroundFn = *const fn (*const void!, IdRange, ExprId) bool;
pub const IsVisitedBeforeFn = *const fn (*const void!, EnumMemberId, ExprId) bool;
pub const HasStaticLookupFn = *const fn (*const void!, ExprId) bool;
pub const FoldAtFn = *const fn (*!?, ExprId) void;
pub const FoldedFn = *const fn (*const void!, ExprId) Folded;
pub const IsFoldedByBunRunFn = *const fn (*const void!, ExprId) bool;
pub const SetMinifyFn = *const fn (*!?, bool) bool;
pub const ToConstantFn = *const fn (*const void!, Constant) Constant;
pub const ExprFlagFn = *const fn (*const void!, ExprId) bool;
pub const ExprTriFn = *const fn (*const void!, ExprId) OptBool;
pub const MarkFoldedFn = *const fn (*!?, ExprId) void;
pub const WrittenInPlaceFn = *const fn (*const void!, ExprId) OptExprId;

pub struct EnumFolder {
    ctx: *const void!, mut_ctx: *!? = null,
    enums: []const IdRange = [], enum_member_inits: []const ExprId = [],
    exprs: []const ExprKind = [], symbols: []const SymbolInfo = [],
    decl_pool: []const Decl = [], folded_under_minify_syntax: []const u64 = [],
    enum_members: EnumMembers = EnumMembers{},
    push_children_fn: PushChildrenFn, skip_type_assertions_fn: SkipTypeAssertFn,
    member_key_fn: MemberKeyFn, find_link_fn: FindLinkFn, binding_fn: BindingFn,
    symbol_scope_fn: SymbolScopeFn, container_param_fn: ContainerParamFn,
    declared_symbol_fn: DeclaredSymFn, exported_value_fn: ExportedValFn,
    lookup_fn: LookupFn, last_made_enum_member_fn: LastEnumMemberFn,
    is_declared_around_fn: IsDeclaredAroundFn, is_member_visited_before_fn: IsVisitedBeforeFn,
    has_static_lookup_fn: HasStaticLookupFn, fold_at_fn: FoldAtFn, folded_fn: FoldedFn,
    is_folded_by_bun_run_fn: IsFoldedByBunRunFn, set_minify_syntax_fn: SetMinifyFn,
    to_constant_fn: ToConstantFn, is_assignment_target_fn: ExprFlagFn,
    is_delete_operand_fn: ExprFlagFn, is_test_truthy_fn: ExprTriFn,
    is_truthy_fn: ExprTriFn, is_nullish_fn: ExprTriFn,
    mark_folded_by_build_alone_fn: MarkFoldedFn, mark_folded_under_minify_fn: MarkFoldedFn,
    written_in_place_fn: WrittenInPlaceFn,

    ~init() { _.enum_members.~init(); }

    fn foldEnums(*_) {
        if (_.enums.len == 0) return;
        _.enum_members.~init();
        _.enum_members = EnumMembers.init(_.enum_member_inits.len, _.exprs.len);
        let parts = VecBuf<ExprId>{};
        for (enum_range of _.enums) {
            let next: MemberValue? = MemberValue{ value: Constant{ Number: 0.0 }, needs_minify_syntax: false };
            let m_idx = enum_range.start;
            const m_end = enum_range.start + enum_range.len;
            while (m_idx < m_end) : (m_idx += 1) {
                const init_expr = _.enum_member_inits[m_idx];
                const found: MemberValue? = if (init_expr != NONE_ID) _.foldInitializerAhead(init_expr, *parts) else next;
                next = null;
                if (f := found) {
                    switch (f.value) {
                        .Number n => next = MemberValue{ value: Constant{ Number: n + 1.0 }, needs_minify_syntax: f.needs_minify_syntax },
                        else => {},
                    }
                }
                let vals = _.enum_members.values.sliceMut();
                vals[m_idx] = found;
            }
        }
    }

    fn collectPartsKnownAhead(initializer: ExprId, parts: *VecBuf<ExprId>): bool {
        parts.clear();
        let stack = VecBuf<TreeNode>{};
        stack.push(TreeNode{ Expr: initializer });
        while (node := stack.pop()) {
            const part = switch (node) { .Expr e => e, .Other => return false };
            const known = switch (_.exprs[part]) {
                .Ident => switch (_.binding_fn(_.ctx, part)) {
                    .Free => true,
                    .Symbol sym => _.isEnumOrHoldsOne(sym),
                    .Arguments, .CommonJs => false,
                },
                .LiteralOrSimple, .Dot, .Index, .Cond, .Binary => true,
                .Other => false,
            };
            if (!known) return false;
            parts.push(part);
            _.push_children_fn(_.ctx, node, *stack);
        }
        const sort_ctx: void = undefined;
        std.mem.sortUnstable(ExprId, parts.sliceMut(), sort_ctx, std.sort.asc(ExprId));
        return true;
    }

    fn findEnumBehindParameterOfBlock(symbol: SymbolId): SymbolId {
        const range = _.symbols[symbol].decls;
        if (range.len == 1) {
            const d = _.decl_pool[range.start];
            if (d == .Enum && _.container_param_fn(_.ctx, _.symbol_scope_fn(_.ctx, symbol)) == symbol) {
                return _.declared_symbol_fn(_.ctx, d);
            }
        }
        return symbol;
    }

    fn isEnumOrHoldsOne(symbol: SymbolId): bool {
        const resolved = _.exported_value_fn(_.ctx, _.findEnumBehindParameterOfBlock(symbol));
        return (_.symbols[resolved].flags & (SYM_NAMESPACE | SYM_ENUM_MEMBER)) != 0;
    }

    fn foldInitializerAhead(*_, initializer: ExprId, parts: *VecBuf<ExprId>): MemberValue? {
        if (!_.collectPartsKnownAhead(initializer, parts)) return null;
        for (part of parts.slice()) {
            _.fold_at_fn(_.mut_ctx, part);
            _.enum_members.folded_ahead.insert(@intCast(part));
        }
        const val = switch (_.folded_fn(_.ctx, initializer).value) { .Known c => c, .Unknown => return null };
        const prev_minify = _.set_minify_syntax_fn(_.mut_ctx, true);
        const is_written = _.is_folded_by_bun_run_fn(_.ctx, initializer);
        * = _.set_minify_syntax_fn(_.mut_ctx, prev_minify);
        const needs_minify = !_.is_folded_by_bun_run_fn(_.ctx, initializer);
        const constant = _.to_constant_fn(_.ctx, val);
        return switch (constant) {
            .Number, .String => if (is_written) MemberValue{ value: constant, needs_minify_syntax: needs_minify } else null,
            .None => null,
        };
    }

    fn findEnumMember(path: ExprId): EnumMemberId? {
        let first = path;
        while (mk := _.member_key_fn(_.ctx, first)) { first = _.skip_type_assertions_fn(_.ctx, mk.object); }
        if (_.exprs[first] != .Ident) return null;
        const found = switch (_.binding_fn(_.ctx, first)) { .Symbol s => s, else => return null };
        if (!_.isEnumOrHoldsOne(_.exported_value_fn(_.ctx, found))) return null;
        let names: [16]Atom = undefined;
        let name_len: usize = 0;
        let link = path;
        while (_.member_key_fn(_.ctx, link) != null) {
            const pair_opt = _.find_link_fn(_.ctx, link);
            if (pair_opt == null || name_len >= names.len) return null;
            const pair = pair_opt.?;
            names[name_len] = pair.key_name;
            name_len += 1;
            link = _.skip_type_assertions_fn(_.ctx, pair.object);
        }
        return _.findEnumMemberBelow(first, found, names[0..name_len]);
    }

    fn findEnumMemberBelow(first: ExprId, symbol: SymbolId, names: []const Atom): EnumMemberId? {
        const root = _.exported_value_fn(_.ctx, _.findEnumBehindParameterOfBlock(symbol));
        if (!_.isEnumOrHoldsOne(root) || !_.has_static_lookup_fn(_.ctx, first)) return null;
        let found = root;
        let rem = names.len;
        while (rem > 0) {
            rem -= 1;
            const holder = _.symbols[found];
            if ((holder.flags & SYM_NAMESPACE) == 0) return null;
            const next_sym = _.lookup_fn(_.ctx, holder.exports, names[rem]);
            if (next_sym == null) return null;
            found = next_sym.?;
        }
        const decls = _.symbols[found].decls;
        if (decls.len != 1) return null;
        const member = switch (_.decl_pool[decls.start]) { .EnumMember m => m, else => return null };
        if (names.len > 0 && !_.is_declared_around_fn(_.ctx, _.symbols[root].decls, first)) return null;
        return _.last_made_enum_member_fn(_.ctx, member);
    }

    fn foldEnumMemberRead(*_, read: ExprId): Folded? {
        if (_.enum_members.values.len == 0) return null;
        const member_opt = _.findEnumMember(read);
        if (member_opt == null) return null;
        return _.foldReadOfEnumMember(read, member_opt.?);
    }

    fn foldEnumMemberNamed(*_, name: ExprId, symbol: SymbolId): Folded? {
        if (_.enum_members.values.len == 0) return null;
        const empty_names: []const Atom = [];
        const member_opt = _.findEnumMemberBelow(name, symbol, empty_names);
        if (member_opt == null) return null;
        return _.foldReadOfEnumMember(name, member_opt.?);
    }

    fn foldReadOfEnumMember(*_, read: ExprId, member: EnumMemberId): Folded? {
        const found_opt = _.enum_members.values.slice()[member];
        if (found_opt == null) return null;
        const found = found_opt.?;
        if (_.is_assignment_target_fn(_.ctx, read) || _.is_delete_operand_fn(_.ctx, read) || !_.is_member_visited_before_fn(_.ctx, member, read)) {
            return null;
        }
        _.enum_members.reads.insert(@intCast(read));
        if (found.needs_minify_syntax) {
            _.mark_folded_by_build_alone_fn(_.mut_ctx, read);
            _.mark_folded_under_minify_fn(_.mut_ctx, read);
        }
        return Folded.new(Value{ Known: found.value }, .LeftOutByBunRun);
    }

    fn isEnumMemberWrittenInPlace(initial_e: ExprId): bool {
        if (_.enum_members.values.len == 0) return false;
        let e = initial_e;
        while (true) {
            e = _.skip_type_assertions_fn(_.ctx, e);
            if (_.enum_members.reads.contains(@intCast(e))) return true;
            let next_opt: ExprId? = null;
            switch (_.exprs[e]) {
                .Cond c => { if (t := _.is_test_truthy_fn(_.ctx, c.test_expr)) { next_opt = if (t) c.yes else c.no; } },
                .Binary b => switch (b.op) {
                    .And => { if (t := _.is_truthy_fn(_.ctx, b.left)) { next_opt = if (t) b.right else b.left; } },
                    .Or => { if (t := _.is_truthy_fn(_.ctx, b.left)) { next_opt = if (t) b.left else b.right; } },
                    .Nullish => { if (n := _.is_nullish_fn(_.ctx, b.left)) { next_opt = if (n) b.right else b.left; } },
                    .Comma => next_opt = b.right,
                    .Other => {},
                },
                .Dot, .Index => next_opt = _.written_in_place_fn(_.ctx, e),
                else => {},
            }
            if (operand := next_opt) { e = operand; } else return false;
        }
    }

    fn collectConstantsUnderMinifySyntax(*_): PositionSet {
        let found = PositionSet.init(_.exprs.len);
        const prev_minify = _.set_minify_syntax_fn(_.mut_ctx, true);
        let word_idx: usize = 0;
        while (word_idx < _.folded_under_minify_syntax.len) : (word_idx += 1) {
            let bits = _.folded_under_minify_syntax[word_idx];
            while (bits != 0) {
                const bit: usize = @ctz(bits);
                const index = word_idx * 64 + bit;
                if (!_.isEnumMemberWrittenInPlace(@intCast(index))) found.insert(index);
                bits &= bits - 1;
            }
        }
        * = _.set_minify_syntax_fn(_.mut_ctx, prev_minify);
        return move found;
    }

    fn noteConstantOfEnumMember(*_, name: ExprId, initializer: ExprId): bool {
        const eff = _.folded_fn(_.ctx, initializer).effects;
        const left_out = eff == .LeftOutUnderMinifySyntax || eff == .LeftOutByBunRun;
        if (_.enum_members.values.len == 0 || !left_out) return false;
        const prev_minify = _.set_minify_syntax_fn(_.mut_ctx, true);
        const written = _.isEnumMemberWrittenInPlace(initializer);
        * = _.set_minify_syntax_fn(_.mut_ctx, prev_minify);
        if (written) { _.enum_members.reads.insert(@intCast(name)); return true; }
        let stack = VecBuf<TreeNode>{};
        stack.push(TreeNode{ Expr: initializer });
        while (node := stack.pop()) {
            switch (node) {
                .Expr part => {
                    const idx: usize = @intCast(part);
                    if (_.enum_members.reads.contains(idx) || _.enum_members.reads_of_results.contains(idx)) {
                        _.enum_members.reads_of_results.insert(@intCast(name));
                        return true;
                    }
                },
                .Other => {},
            }
            _.push_children_fn(_.ctx, node, *stack);
        }
        return false;
    }
}
