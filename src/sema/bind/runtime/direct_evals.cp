// Source: bun-v1.5.0 src/sema/bind/runtime/direct_evals.rs | Eco: standalone
//! Direct `eval` discovery, dynamic sloppy scope computation, and eval-visible symbol collection.

pub type ExprId = u32;
pub type ScopeId = u32;
pub type SymbolId = u32;
pub type FnId = u32;
pub type CallId = u32;
pub type Atom = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const UNREACHABLE: u32 = 0xFFFF_FFFF;
pub const KNOWN_EVAL: Atom = 1;

pub enum Chain: u8 { No, Start, Continue }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, StaticBlock }
pub enum GlobalCode: u8 { Script, Module }
pub enum BindingKind: u8 { Normal, SimpleCatchParameter, Import }
pub enum StmtTag: u8 { For, While, DoWhile, ForOf, ForIn, Other }

pub union(enum) CodeUnit { File, Function: FnId }
pub union(enum) Binding { Free, Symbol: SymbolId, CommonJs: u8, Arguments: CodeUnit }
pub union(enum) Parent { None, Expr: ExprId, Stmt: u32 }
pub union(enum) ScopeKind { File, Block, Fn: FnId, With: u32, FieldInitializer: u32, ClassDecorators: u32, Module: u32, Other }
pub union(enum) ExprKind { Ident: Atom, String: Atom, Call: CallId, As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Other }

pub struct IdList {
    start: u32,
    len: u32,
    static fn new(start: u32, len: u32): IdList { return IdList{ start: start, len: len }; }
}

pub struct DirectEval { call: ExprId, scope: ScopeId, is_sloppy: bool }
pub struct EvalScope { scope: ScopeId, symbols: IdList, file_symbols: IdList?, constructor_symbols: IdList, is_sloppy: bool }
pub struct EvalScopeEntry { call: ExprId, eval_scope: EvalScope }
pub struct KnownEval { start: u32, end: u32, in_global_scope: bool }
pub struct CallNode { callee: ExprId, args: IdList, chain: Chain, is_settled_eval: bool, known_evals: IdList }
pub struct ExprNode { kind: ExprKind, pos: u32 }
pub struct StmtNode { tag: StmtTag, start: u32, end: u32 }
pub struct FnNode { kind: FnKind, start: u32, param_end: u32, scope: ScopeId, has_arguments: bool }
pub struct LocalEntry { name: Atom, local: SymbolId }
pub struct AppendedEntry { scope: ScopeId, symbol: SymbolId }
pub struct Scope { kind: ScopeKind, parent: ScopeId, locals: IdList }
pub struct SymbolInfo { name: Atom, is_global_of_script: bool, has_container: bool }
pub struct IdentScope { ident: ExprId, scope: ScopeId }
pub struct RuntimeScopes { strict_scopes: []const u64, appended_bindings: []const AppendedEntry }
pub struct TypeOnlyCode { type_only_exprs: []const u64 }
pub struct AtomIntern { strings: []const string }

pub struct Buf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            let buf = (unsafe { std.heap.page_allocator.alloc(T, nc) }) catch return;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) buf[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = buf.ptr; _.cap = nc;
        }
        if (_.ptr != null) { let p = _.ptr.?; unsafe { p[_.len] = val; } _.len += 1; }
    }
}

pub struct File {
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    calls: []const CallNode,
    fns: []const FnNode,
    id_pool: []const u32,
    known_evals: []const KnownEval,

    fn ids(list: IdList): []const u32 {
        const s: usize = list.start;
        const e: usize = s + list.len;
        return if (e <= _.id_pool.len) _.id_pool[s..e] else [];
    }

    fn isSettledEval(site: CallId): bool { return site < _.calls.len && _.calls[site].is_settled_eval; }

    fn knownEvaluationsOf(site: CallId): []const KnownEval {
        if (site >= _.calls.len) return [];
        const r = _.calls[site].known_evals;
        const s: usize = r.start;
        const e: usize = s + r.len;
        return if (e <= _.known_evals.len) _.known_evals[s..e] else [];
    }

    fn typeAssertionOperand(e: ExprId): ExprId? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .As x => x, .Satisfies x => x, .AsConst x => x, .NonNull x => x, else => null,
        };
    }

    fn skipTypeAssertions(start: ExprId): ExprId {
        let cur = start;
        while (inner := _.typeAssertionOperand(cur)) cur = inner;
        return cur;
    }
}

pub struct BoundBuilder {
    scopes: []const Scope,
    symbols: []const SymbolInfo,
    local_table: []const LocalEntry,
    expr_parents: []const Parent,
    expr_flows: []const u32,
    binding_kinds: []const BindingKind,
    decorated_own: []const SymbolId,
    field_constructors: []const FnId,
    global_code_kind: GlobalCode,

    fn parentOfExpr(e: ExprId): Parent { return if (e < _.expr_parents.len) _.expr_parents[e] else .None; }
    fn flowOfExpr(e: ExprId): u32 { return if (e < _.expr_flows.len) _.expr_flows[e] else 0; }
    fn runtimeParentScope(at: ScopeId): ScopeId { return if (at < _.scopes.len) _.scopes[at].parent else NONE_ID; }

    fn table(span: IdList): []const LocalEntry {
        const s: usize = span.start;
        const e: usize = s + span.len;
        return if (e <= _.local_table.len) _.local_table[s..e] else [];
    }

    fn ownBindingOfDecoratedClass(sym: SymbolId): SymbolId? {
        if (sym >= _.decorated_own.len || _.decorated_own[sym] == NONE_ID) return null;
        return _.decorated_own[sym];
    }

    fn constructorOfFieldValue(scope: ScopeId): FnId? {
        if (scope >= _.field_constructors.len || _.field_constructors[scope] == NONE_ID) return null;
        return _.field_constructors[scope];
    }

    fn globalCodeOf(kind: ScopeKind): GlobalCode? {
        return switch (kind) { .File => _.global_code_kind, else => null };
    }
}

pub fn hasBit(bits: []const u64, idx: usize): bool {
    const word = idx >> 6;
    if (word >= bits.len) return false;
    const shift: u6 = @intCast(idx & 63);
    return (bits[word] & (@as(u64, 1) << shift)) != 0;
}

pub fn insertBit(bits: *Buf<u64>, idx: usize) {
    const word = idx >> 6;
    while (bits.len <= word) bits.push(0);
    const shift: u6 = @intCast(idx & 63);
    if (bits.ptr != null) { let p = bits.ptr.?; unsafe { p[word] |= (@as(u64, 1) << shift); } }
}

fn containsU32(list: []const u32, val: u32): bool {
    for (v of list) { if (v == val) return true; }
    return false;
}

fn isVarScope(kind: ScopeKind): bool {
    return switch (kind) { .File, .Fn, .Module => true, else => false };
}

fn isAmongParameters(hir: *const File, function: FnId, from_kind: ScopeKind, pos: u32): bool {
    if (function >= hir.fns.len || from_kind == .Block) return false;
    return pos >= hir.fns[function].start && pos <= hir.fns[function].param_end;
}

fn findOutermostCast(hir: *const File, bound: *const BoundBuilder, e: ExprId): ExprId {
    let outermost = e;
    while (true) {
        switch (bound.parentOfExpr(outermost)) {
            .Expr parent => { if (hir.typeAssertionOperand(parent) != null) { outermost = parent; continue; } },
            else => {},
        }
        break;
    }
    return outermost;
}

fn findEvaluatedLiteral(hir: *const File, call: ExprId): Atom? {
    if (call >= hir.exprs.len) return null;
    const site = switch (hir.exprs[call].kind) { .Call s => s, else => return null };
    if (site >= hir.calls.len) return null;
    const args = hir.ids(hir.calls[site].args);
    if (args.len == 0) return null;
    const first = hir.skipTypeAssertions(args[0]);
    if (first >= hir.exprs.len) return null;
    return switch (hir.exprs[first].kind) { .String text => text, else => null };
}

fn mayDeclareBytes(text: string, name: string): bool {
    return std.mem.indexOf(u8, text, name) != null
        || std.mem.indexOf(u8, text, "eval") != null
        || std.mem.indexOf(u8, text, "\\") != null;
}

pub fn findDirectEvals(
    hir: *const File,
    bound: *const BoundBuilder,
    idents: []const IdentScope,
    scopes: *const RuntimeScopes,
    type_only: *const TypeOnlyCode,
): Buf<DirectEval> {
    let out: Buf<DirectEval> = .{};
    for (entry of idents) {
        if (entry.ident >= hir.exprs.len) continue;
        const is_eval = switch (hir.exprs[entry.ident].kind) { .Ident n => n == KNOWN_EVAL, else => false };
        if (!is_eval || hasBit(type_only.type_only_exprs, entry.ident)) continue;
        if (call := findCallOfName(hir, bound, entry.ident)) {
            const settled = switch (hir.exprs[call].kind) { .Call s => hir.isSettledEval(s), else => false };
            if (!settled && !isNeverReached(hir, bound, entry.ident, call)) {
                out.push(DirectEval{ call: call, scope: entry.scope, is_sloppy: !hasBit(scopes.strict_scopes, entry.scope) });
            }
        }
    }
    return move out;
}

fn isNeverReached(hir: *const File, bound: *const BoundBuilder, name: ExprId, call: ExprId): bool {
    if (bound.flowOfExpr(name) != UNREACHABLE || call >= hir.exprs.len) return false;
    return switch (hir.exprs[call].kind) { .Call site => hir.knownEvaluationsOf(site).len == 0, else => false };
}

pub fn findCallOfName(hir: *const File, bound: *const BoundBuilder, ident: ExprId): ExprId? {
    const callee = findOutermostCast(hir, bound, ident);
    const parent = switch (bound.parentOfExpr(callee)) {
        .Expr p => if (p != NONE_ID) p else return null,
        else => return null,
    };
    if (parent >= hir.exprs.len) return null;
    const c = switch (hir.exprs[parent].kind) { .Call id => id, else => return null };
    if (c < hir.calls.len && hir.calls[c].callee == callee && hir.calls[c].chain == .No) return parent;
    return null;
}

pub struct ScopeLiteralEntry { scope: ScopeId, text: Atom }
pub struct OnlyEvalEntry { scope: ScopeId, call: CallId }
struct ScopeEvalCount { scope: ScopeId, call: CallId, count: usize }

pub struct DynamicScopes {
    scopes: Buf<u64> = .{},
    parameter_eval_scopes: Buf<u64> = .{},
    literal_scopes: Buf<ScopeId> = .{},
    literals: Buf<ScopeLiteralEntry> = .{},
    only_evals: Buf<OnlyEvalEntry> = .{},

    pub fn isInOnlyEval(hir: *const File, scope: ScopeId, pos: u32): bool {
        for (entry of _.only_evals.slice()) {
            if (entry.scope != scope) continue;
            for (it of hir.knownEvaluationsOf(entry.call)) {
                if (!it.in_global_scope && pos >= it.start && pos < it.end) return true;
            }
            return false;
        }
        return false;
    }

    pub fn mayDeclare(atoms: *const AtomIntern, scope: ScopeId, name: Atom): bool {
        if (!containsU32(_.literal_scopes.slice(), scope)) return true;
        const name_bytes = if (name < atoms.strings.len) atoms.strings[name] else "";
        for (entry of _.literals.slice()) {
            if (entry.scope != scope) continue;
            const txt = if (entry.text < atoms.strings.len) atoms.strings[entry.text] else "";
            if (mayDeclareBytes(txt, name_bytes)) return true;
        }
        return false;
    }
}

fn isInLoop(hir: *const File, function: FnId, pos: u32): bool {
    if (function >= hir.fns.len) return false;
    const fn_start = hir.fns[function].start;
    for (stmt of hir.stmts) {
        const is_loop = stmt.tag == .For || stmt.tag == .While || stmt.tag == .DoWhile
            || stmt.tag == .ForOf || stmt.tag == .ForIn;
        if (is_loop && pos >= stmt.start && pos < stmt.end && stmt.start > fn_start) return true;
    }
    return false;
}

pub fn computeDynamicScopes(
    hir: *const File,
    bound: *const BoundBuilder,
    direct_evals: []const DirectEval,
): DynamicScopes {
    let dynamic = DynamicScopes{};
    let idx: usize = 0;
    while (idx < bound.scopes.len) : (idx += 1) {
        switch (bound.scopes[idx].kind) { .With => insertBit(&dynamic.scopes, idx), else => {} }
    }
    let unknown: Buf<ScopeId> = .{};
    let evals_by_scope: Buf<ScopeEvalCount> = .{};
    let raw_literals: Buf<ScopeLiteralEntry> = .{};
    let candidate_scopes: Buf<ScopeId> = .{};

    for (eval of direct_evals) {
        if (!eval.is_sloppy) continue;
        let at = eval.scope;
        let from_kind: ScopeKind = .Block;
        while (at != NONE_ID && at < bound.scopes.len && !isVarScope(bound.scopes[at].kind)) {
            from_kind = bound.scopes[at].kind;
            at = bound.scopes[at].parent;
        }
        if (at == NONE_ID || at >= bound.scopes.len) continue;
        const in_params = switch (bound.scopes[at].kind) {
            .Fn f => eval.call < hir.exprs.len && isAmongParameters(hir, f, from_kind, hir.exprs[eval.call].pos),
            else => false,
        };
        if (in_params) insertBit(&dynamic.parameter_eval_scopes, at) else insertBit(&dynamic.scopes, at);
        if (eval.call < hir.exprs.len) {
            switch (hir.exprs[eval.call].kind) {
                .Call call => {
                    let found = false;
                    for (*ev of evals_by_scope.sliceMut()) {
                        if (ev.scope == at) { ev.count += 1; found = true; break; }
                    }
                    if (!found) evals_by_scope.push(ScopeEvalCount{ scope: at, call: call, count: 1 });
                },
                else => {},
            }
        }
        if (text := findEvaluatedLiteral(hir, eval.call)) {
            if (!containsU32(candidate_scopes.slice(), at)) candidate_scopes.push(at);
            raw_literals.push(ScopeLiteralEntry{ scope: at, text: text });
        } else if (!containsU32(unknown.slice(), at)) {
            unknown.push(at);
        }
    }
    for (sc of candidate_scopes.slice()) {
        if (!containsU32(unknown.slice(), sc)) dynamic.literal_scopes.push(sc);
    }
    for (entry of raw_literals.slice()) {
        if (!containsU32(unknown.slice(), entry.scope)) dynamic.literals.push(entry);
    }
    for (info of evals_by_scope.slice()) {
        if (info.scope >= bound.scopes.len || info.count != 1) continue;
        switch (bound.scopes[info.scope].kind) {
            .Fn function => {
                if (hir.knownEvaluationsOf(info.call).len > 0 && info.call < hir.calls.len) {
                    const callee = hir.calls[info.call].callee;
                    const pos = if (callee < hir.exprs.len) hir.exprs[callee].pos else 0;
                    if (!isInLoop(hir, function, pos)) {
                        dynamic.only_evals.push(OnlyEvalEntry{ scope: info.scope, call: info.call });
                    }
                }
            },
            else => {},
        }
    }
    return move dynamic;
}

struct ScopeCount { scope: ScopeId, count: usize }
struct AtomCount { name: Atom, count: usize }
struct SymbolListEntry { scope: ScopeId, symbols: IdList, constructor_symbols: IdList }

fn appendedLessThan(_: void, a: AppendedEntry, b: AppendedEntry): bool {
    if (a.scope != b.scope) return a.scope < b.scope;
    return a.symbol < b.symbol;
}

fn partitionPointAppended(list: []const AppendedEntry, at: ScopeId): usize {
    let lo: usize = 0;
    let hi: usize = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid].scope < at) lo = mid + 1 else hi = mid;
    }
    return lo;
}

fn addAtomCount(counts: *Buf<AtomCount>, name: Atom, delta: usize) {
    for (*entry of counts.sliceMut()) {
        if (entry.name == name) { entry.count += delta; return; }
    }
    counts.push(AtomCount{ name: name, count: delta });
}

pub struct ReferencePass {
    hir: *const File,
    bound: *const BoundBuilder,
    scopes: *const RuntimeScopes,
    direct_evals: []const DirectEval,
    first_eval_id: u32,
    eval_symbol_ids: Buf<SymbolId> = .{},
    eval_visible_symbols: Buf<u64> = .{},
    eval_scopes: Buf<EvalScopeEntry> = .{},
    has_direct_eval: Buf<FnId> = .{},
    uses_arguments: Buf<CodeUnit> = .{},

    pub fn collectEvalScopes(*_) {
        if (_.direct_evals.len == 0) return;
        let appended: Buf<AppendedEntry> = .{};
        for (e of _.scopes.appended_bindings) appended.push(e);
        const empty_ctx: void = undefined;
        std.mem.sort(AppendedEntry, appended.sliceMut(), empty_ctx, appendedLessThan);

        let evals_in_scope: Buf<ScopeCount> = .{};
        for (eval of _.direct_evals) {
            let found = false;
            for (*sc of evals_in_scope.sliceMut()) {
                if (sc.scope == eval.scope) { sc.count += 1; found = true; break; }
            }
            if (!found) evals_in_scope.push(ScopeCount{ scope: eval.scope, count: 1 });
        }

        let symbol_lists: Buf<SymbolListEntry> = .{};
        let evals_that_hide: Buf<AtomCount> = .{};
        const file_scope = _.findFileScope(_.direct_evals[0].scope);
        const names_of_file: []const LocalEntry = if (file_scope != NONE_ID && file_scope < _.bound.scopes.len)
            _.bound.table(_.bound.scopes[file_scope].locals)
        else
            [];

        for (eval of _.direct_evals) {
            let exists = false;
            for (sl of symbol_lists.slice()) { if (sl.scope == eval.scope) { exists = true; break; } }
            if (exists) continue;
            let seen: Buf<Atom> = .{};
            const symbols = _.appendEvalSymbols(eval, appended.slice(), &seen);
            let eval_count: usize = 0;
            for (sc of evals_in_scope.slice()) { if (sc.scope == eval.scope) { eval_count = sc.count; break; } }
            if (seen.len <= names_of_file.len) {
                for (name of seen.slice()) addAtomCount(&evals_that_hide, name, eval_count);
            } else {
                for (entry of names_of_file) {
                    if (containsU32(seen.slice(), entry.name)) addAtomCount(&evals_that_hide, entry.name, eval_count);
                }
            }
            const ctor_syms = _.appendConstructorSymbols(eval, appended.slice());
            symbol_lists.push(SymbolListEntry{ scope: eval.scope, symbols: symbols, constructor_symbols: ctor_syms });
        }

        let hidden_from_every_eval: Buf<Atom> = .{};
        for (entry of evals_that_hide.slice()) {
            if (entry.count == _.direct_evals.len) hidden_from_every_eval.push(entry.name);
        }
        const file_symbols = _.appendFileSymbols(file_scope, appended.slice(), &hidden_from_every_eval);

        for (eval of _.direct_evals) {
            for (pair of symbol_lists.slice()) {
                if (pair.scope != eval.scope) continue;
                const fs_opt: IdList? = if (!_.isInGlobalCode(eval.scope)) file_symbols else null;
                _.eval_scopes.push(EvalScopeEntry{
                    call: eval.call,
                    eval_scope: EvalScope{
                        scope: eval.scope,
                        symbols: pair.symbols,
                        file_symbols: fs_opt,
                        constructor_symbols: pair.constructor_symbols,
                        is_sloppy: eval.is_sloppy,
                    },
                });
                _.noteEvalFunctions(eval.scope);
                break;
            }
        }
    }

    fn appendEvalSymbols(*_, eval: DirectEval, appended: []const AppendedEntry, seen: *Buf<Atom>): IdList {
        const first = _.eval_symbol_ids.len;
        let at = eval.scope;
        let from_kind: ScopeKind = .Block;
        while (at != NONE_ID && at < _.bound.scopes.len && _.bound.scopes[at].kind != .File) {
            _.listNamesOfScope(at, from_kind, eval.is_sloppy, appended, seen);
            from_kind = _.bound.scopes[at].kind;
            if (_.bound.globalCodeOf(from_kind) != null) break;
            at = _.bound.runtimeParentScope(at);
        }
        return IdList.new(_.first_eval_id + @as(u32, @intCast(first)), @intCast(_.eval_symbol_ids.len - first));
    }

    fn isInGlobalCode(start: ScopeId): bool {
        let at = start;
        while (at != NONE_ID && at < _.bound.scopes.len) {
            if (_.bound.globalCodeOf(_.bound.scopes[at].kind) != null) return true;
            at = _.bound.runtimeParentScope(at);
        }
        return false;
    }

    fn findFileScope(start: ScopeId): ScopeId {
        let at = start;
        while (at != NONE_ID && at < _.bound.scopes.len && _.bound.scopes[at].kind != .File) {
            at = _.bound.runtimeParentScope(at);
        }
        return at;
    }

    fn appendFileSymbols(*_, file_scope: ScopeId, appended: []const AppendedEntry, hidden: *Buf<Atom>): IdList {
        const first = _.eval_symbol_ids.len;
        if (file_scope != NONE_ID && file_scope < _.bound.scopes.len) {
            _.listNamesOfScope(file_scope, .Block, false, appended, hidden);
        }
        return IdList.new(_.first_eval_id + @as(u32, @intCast(first)), @intCast(_.eval_symbol_ids.len - first));
    }

    fn listNamesOfScope(*_, at: ScopeId, from_kind: ScopeKind, is_sloppy: bool, appended: []const AppendedEntry, seen: *Buf<Atom>) {
        const scope = _.bound.scopes[at];
        const is_script = _.bound.globalCodeOf(scope.kind) == .Script;
        for (entry of _.bound.table(scope.locals)) {
            if (is_script && entry.local < _.bound.symbols.len && _.bound.symbols[entry.local].is_global_of_script) continue;
            const binding = Binding{ Symbol: entry.local };
            if (!containsU32(seen.slice(), entry.name) && !_.hasContainer(entry.local)) {
                if (!(is_sloppy && _.isSimpleCatchParameter(binding))) seen.push(entry.name);
                _.listEvalBinding(binding);
            }
        }
        let idx = partitionPointAppended(appended, at);
        while (idx < appended.len && appended[idx].scope == at) : (idx += 1) {
            const sym = appended[idx].symbol;
            if (sym >= _.bound.symbols.len) continue;
            const name = _.bound.symbols[sym].name;
            if (from_kind != .ClassDecorators && !containsU32(seen.slice(), name)) {
                seen.push(name);
                const resolved = _.bound.ownBindingOfDecoratedClass(sym) ?? sym;
                _.listEvalBinding(Binding{ Symbol: resolved });
            }
        }
    }

    fn appendConstructorSymbols(*_, eval: DirectEval, appended: []const AppendedEntry): IdList {
        const first = _.eval_symbol_ids.len;
        let around = eval.scope;
        while (around != NONE_ID && around < _.bound.scopes.len) {
            if (ctor := _.bound.constructorOfFieldValue(around)) {
                if (ctor < _.hir.fns.len) {
                    const at = _.hir.fns[ctor].scope;
                    if (at < _.bound.scopes.len) {
                        for (entry of _.bound.table(_.bound.scopes[at].locals)) {
                            _.listEvalBinding(Binding{ Symbol: entry.local });
                        }
                        let idx = partitionPointAppended(appended, at);
                        while (idx < appended.len && appended[idx].scope == at) : (idx += 1) {
                            _.listEvalBinding(Binding{ Symbol: appended[idx].symbol });
                        }
                    }
                }
                _.has_direct_eval.push(ctor);
            }
            around = _.bound.runtimeParentScope(around);
        }
        return IdList.new(_.first_eval_id + @as(u32, @intCast(first)), @intCast(_.eval_symbol_ids.len - first));
    }

    fn hasContainer(sym: SymbolId): bool { return sym < _.bound.symbols.len && _.bound.symbols[sym].has_container; }

    fn isSimpleCatchParameter(binding: Binding): bool {
        return switch (binding) {
            .Symbol s => s < _.bound.binding_kinds.len && _.bound.binding_kinds[s] == .SimpleCatchParameter,
            else => false,
        };
    }

    fn listEvalBinding(*_, binding: Binding) {
        const sym = switch (binding) { .Symbol s => s, else => { return; } };
        if (_.hasContainer(sym)) return;
        _.eval_symbol_ids.push(sym);
        insertBit(&_.eval_visible_symbols, sym);
    }

    fn noteEvalFunctions(*_, start: ScopeId) {
        let at = start;
        while (at != NONE_ID && at < _.bound.scopes.len) {
            const scope = _.bound.scopes[at];
            switch (scope.kind) {
                .Fn f => {
                    _.has_direct_eval.push(f);
                    if (f < _.hir.fns.len && _.hir.fns[f].kind != .Arrow) {
                        if (_.hir.fns[f].has_arguments) _.uses_arguments.push(CodeUnit{ Function: f });
                        return;
                    }
                },
                .File => { _.uses_arguments.push(.File); return; },
                .FieldInitializer => {
                    if (scope.parent >= _.bound.scopes.len || _.bound.scopes[scope.parent].kind != .ClassDecorators) return;
                },
                else => {},
            }
            at = _.bound.runtimeParentScope(at);
        }
    }
}
