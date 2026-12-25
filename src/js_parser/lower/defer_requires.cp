// Source: bun-v1.5.0 src/js_parser/lower/defer_requires.rs | Eco: decouple

/// `Features::defers_requires`. Defers `require(...)` calls inside known linter/plugin packages
/// by rewriting them to `$Bun_defer(require, "a")` and `$Bun_lazy.set(exports, "k", ...)`.

pub const LOADS: []const u8 = "//#bun-loads ";

/// Packages whose required modules do not mutate other modules during load. Sorted.
pub const KNOWN_PACKAGES: [53][]const u8 = [
    "@babel/eslint-parser", "@babel/helper-compilation-targets", "@eslint-community/eslint-plugin-eslint-comments",
    "@eslint-community/eslint-utils", "@eslint/config-array", "@eslint/eslintrc", "@eslint/js", "@eslint/plugin-kit",
    "@next/eslint-plugin-next", "ajv", "array-includes", "array.prototype.findlast", "array.prototype.findlastindex",
    "array.prototype.flat", "array.prototype.flatmap", "array.prototype.tosorted", "browserslist",
    "call-bind-apply-helpers", "caniuse-lite", "core-js-compat", "es-abstract", "es-iterator-helpers", "eslint",
    "eslint-config-next", "eslint-import-resolver-node", "eslint-module-utils", "eslint-plugin-compat",
    "eslint-plugin-es-x", "eslint-plugin-flowtype", "eslint-plugin-import", "eslint-plugin-jest",
    "eslint-plugin-jsx-a11y", "eslint-plugin-promise", "eslint-plugin-react", "eslint-plugin-react-hooks",
    "eslint-plugin-sonarjs", "eslint-plugin-unicorn", "eslint-plugin-vue", "espree", "get-intrinsic", "jsx-ast-utils",
    "object.entries", "object.fromentries", "object.values", "parse-json", "postcss-selector-parser", "prop-types",
    "resolve", "semver", "tsconfig-paths", "typescript-eslint", "vue-eslint-parser", "zod",
];

fn isPathSep(b: u8): bool { return b == '/' || b == '\\'; }

/// Extracts the npm package name following the last `node_modules/` segment in `path`.
pub fn packageOf(path: []const u8): ([]const u8)? {
    const needle = "node_modules";
    if (path.len <= needle.len + 1) return null;
    let last_start: usize? = null;
    let i: usize = 0;
    while (i + needle.len < path.len) : (i += 1) {
        const before_ok = i == 0 || isPathSep(path[i - 1]);
        const after_idx = i + needle.len;
        if (before_ok && isPathSep(path[after_idx]) && std.mem.eql(u8, path[i..after_idx], needle)) {
            last_start = after_idx + 1;
        }
    }
    let start: usize = 0;
    if (s := last_start) { start = s; } else return null;
    if (start >= path.len) return null;

    let end = start;
    while (end < path.len && !isPathSep(path[end])) : (end += 1) {}
    if (end == start) return null;
    if (path[start] == '@') {
        if (end >= path.len) return null;
        end += 1;
        const pkg_start = end;
        while (end < path.len && !isPathSep(path[end])) : (end += 1) {}
        if (end == pkg_start) return null;
    }
    return path[start..end];
}

fn binarySearchKnownPackage(target: []const u8): bool {
    let lo: usize = 0;
    let hi: usize = KNOWN_PACKAGES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = std.mem.order(u8, KNOWN_PACKAGES[mid], target);
        if (ord == .eq) return true;
        if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

pub fn isInKnownPackage(path: []const u8): bool {
    if (pkg := packageOf(path)) {
        if (std.mem.startsWith(u8, pkg, "@typescript-eslint/")) return true;
        return binarySearchKnownPackage(pkg);
    }
    return false;
}

/// More is deferred in the module at `path`.
pub fn hasReactCompiler(path: []const u8): bool {
    if (pkg := packageOf(path)) {
        return std.mem.eql(u8, pkg, "eslint-plugin-react-hooks");
    }
    return false;
}

/// What compilers wrap a `require` in that has been an `import`.
pub fn isInteropHelper(name: []const u8): bool {
    return std.mem.eql(u8, name, "__importDefault") || std.mem.eql(u8, name, "__importStar")
        || std.mem.eql(u8, name, "__toESM") || std.mem.eql(u8, name, "_interopRequireDefault")
        || std.mem.eql(u8, name, "_interopRequireWildcard") || std.mem.eql(u8, name, "_interop_require_default")
        || std.mem.eql(u8, name, "_interop_require_wildcard") || std.mem.eql(u8, name, "_interopDefault")
        || std.mem.eql(u8, name, "_interopDefaultCompat") || std.mem.eql(u8, name, "_interopDefaultLegacy")
        || std.mem.eql(u8, name, "_interopNamespace") || std.mem.eql(u8, name, "_interopNamespaceCompat")
        || std.mem.eql(u8, name, "_interopNamespaceDefault") || std.mem.eql(u8, name, "getDefaultExportFromCjs");
}

/// To call what these export makes a value and changes nothing, except for `hasEffect`.
pub fn onlyMakesValues(specifier: []const u8): bool {
    return std.mem.eql(u8, specifier, "debug") || std.mem.eql(u8, specifier, "zod")
        || std.mem.eql(u8, specifier, "zod/v3") || std.mem.eql(u8, specifier, "zod/v4");
}

pub fn hasEffect(method: []const u8): bool {
    return std.mem.eql(u8, method, "add") || std.mem.eql(u8, method, "clear") || std.mem.eql(u8, method, "config")
        || std.mem.eql(u8, method, "disable") || std.mem.eql(u8, method, "enable") || std.mem.eql(u8, method, "load")
        || std.mem.eql(u8, method, "log") || std.mem.eql(u8, method, "parse") || std.mem.eql(u8, method, "parseAsync")
        || std.mem.eql(u8, method, "register") || std.mem.eql(u8, method, "remove") || std.mem.eql(u8, method, "save")
        || std.mem.eql(u8, method, "setErrorMap");
}

fn isCleanAsciiSpecifier(specifier: []const u8): bool {
    for (b of specifier) {
        if (b >= 0x80 || b == '\t' || b == '\r' || b == '\n') return false;
    }
    return true;
}

pub struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedVec<T> { return OwnedVec<T>{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn reserve(*_, min_cap: usize) {
        if (min_cap <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap;
        while (new_cap < min_cap) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap) _.reserve(if (_.cap == 0) 8 else _.cap * 2);
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    fn resize(*_, new_len: usize, fill: T) {
        if (new_len > _.len_val) {
            _.reserve(new_len);
            if (*p := _.ptr) {
                let i = _.len_val;
                while (i < new_len) : (i += 1) { unsafe { p[i] = fill; } }
            }
        }
        _.len_val = new_len;
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct Loc { start: i32 = -1, fn eql(other: Loc): bool { return _.start == other.start; } }

pub struct Ref {
    source_index: u32 = 0, inner_idx: u32 = 0, is_valid: bool = false,
    static fn none(): Ref { return Ref{}; }
    fn innerIndex(): usize { return _.inner_idx as usize; }
    fn eql(other: Ref): bool {
        return _.is_valid == other.is_valid && _.source_index == other.source_index && _.inner_idx == other.inner_idx;
    }
}

pub enum SymbolKind: u8 { Unbound, Hoisted, HoistedFunction, Class, Constant, Arguments, Other }
pub enum ImportKind: u8 { Stmt, Require, Dynamic, RequireResolve }
pub enum OpCode: u8 { BinAssign, BinComma, Other }
pub enum PropertyKind: u8 { Normal, Get, Set, Spread }
pub enum StrictModeKind: u8 { SloppyMode, ExplicitStrictMode, ImplicitStrictMode }
pub enum Origin: u8 { Unknown, Module, MakerOfValues }
pub enum PlaceKind: u8 { Declaration, Property, Export }
pub enum BindingKind: u8 { BIdentifier, BObject, Other }
pub enum ExprKind: u8 { Empty, ERequireString, EIdentifier, EDot, EBinary, ECall, EUnary, EFunction, EArrow, EObject, EArray, ENew, EString, ENumber, EBoolean, ENull, EUndefined, ERegExp, EIndex, Other }
pub enum StmtKind: u8 { SLocal, SBlock, SIf, SExpr, SReturn, SComment, Other }

pub struct Symbol {
    original_name: []const u8, kind: SymbolKind = .Other, use_count_estimate: u32 = 0,
    link: Ref? = null, assigned_to: bool = false, is_deferred_require: bool = false,
    fn hasLink(): bool { return _.link != null; }
    fn hasBeenAssignedTo(): bool { return _.assigned_to; }
    fn setIsDeferredRequire(*_, val: bool) { _.is_deferred_require = val; }
}

pub struct ImportRecord { path: []const u8, kind: ImportKind = .Stmt, is_unused: bool = false }
pub struct ObjProp { kind: PropertyKind = .Normal, key_idx: u32? = null, value_idx: u32? = null, is_computed: bool = false, is_spread: bool = false, is_deferred_require: bool = false }
pub struct BindingProp { key_idx: u32, value_binding_idx: u32, has_default: bool = false, is_computed: bool = false, is_spread: bool = false }
pub struct Binding { kind: BindingKind = .Other, ref_val: Ref = Ref.none(), props_start: u32 = 0, props_len: u32 = 0 }
pub struct Decl { binding_idx: u32 = 0, value_idx: u32? = null }
pub struct Part { stmts_start: u32 = 0, stmts_len: u32 = 0 }
pub struct InPlaceCall { loc: Loc, body_start: u32, body_len: u32 }
pub struct DeferredEntry { record: u32, kind: u8 }
pub struct Place { kind: PlaceKind, primary_idx: u32, secondary_idx: u32 }
pub struct UnusedValue { stmt_idx: u32, reads_start: u32, reads_len: u32 }
pub struct Names { defer_ref: Ref, lazy_ref: Ref, it_ref: Ref }

pub struct Expr {
    kind: ExprKind = .Empty, loc: Loc = Loc{}, ref_val: Ref = Ref.none(), text: []const u8 = "",
    is_utf8: bool = true, bool_val: bool = false, op: OpCode = .Other, optional_chain: bool = false,
    is_async: bool = false, is_generator: bool = false, has_name: bool = false, import_record_index: u32 = 0,
    child_idx: u32? = null, secondary_idx: u32? = null, list_start: u32 = 0, list_len: u32 = 0,
    body_stmts_start: u32 = 0, body_stmts_len: u32 = 0,
}

pub struct Stmt {
    kind: StmtKind = .Other, loc: Loc = Loc{}, is_export: bool = false, is_using: bool = false,
    expr_idx: u32? = null, yes_stmt_idx: u32? = null, no_stmt_idx: u32? = null,
    list_start: u32 = 0, list_len: u32 = 0,
}

pub struct WhileLoading {
    /// How many functions are around what is visited, not counting those called in place.
    functions_around: u32 = 0,
    /// The function that the call which is being visited calls.
    called: Loc? = null,
    /// By symbol.
    reads: OwnedVec<u32> = OwnedVec<u32>.init(),
    /// Import records required while loading.
    requires: OwnedVec<u32> = OwnedVec<u32>.init(),
    /// Those that are deferred, sorted by record index, each with its letter (`p` or `f`) for `LOADS`.
    deferred: OwnedVec<DeferredEntry> = OwnedVec<DeferredEntry>.init(),

    static fn init(): WhileLoading { return WhileLoading{}; }

    fn noteRead(*_, symbol: Ref) {
        const at = symbol.innerIndex();
        if (_.reads.len() <= at) _.reads.resize(at + 1, 0);
        let s = _.reads.sliceMut();
        s[at] += 1;
    }

    /// Returns what to take off `functions_around` after the function at `loc`.
    fn enterFunction(*_, loc: Loc): u32 {
        let matches_called = false;
        if (c := _.called) {
            if (c.eql(loc)) matches_called = true;
        }
        _.called = null;
        const counts: u32 = if (matches_called) 0 else 1;
        _.functions_around += counts;
        return counts;
    }
}

/// Where the function is that `call` calls, and its body, if written in place and runs to its end.
pub fn functionCalledInPlace(exprs: []const Expr, call: Expr): InPlaceCall? {
    let target_idx: u32 = 0;
    if (ti := call.child_idx) { target_idx = ti; } else return null;
    if ((target_idx as usize) >= exprs.len) return null;
    let target = exprs[target_idx as usize];
    if (target.kind == .EDot && (std.mem.eql(u8, target.text, "call") || std.mem.eql(u8, target.text, "apply"))) {
        if (inner := target.child_idx) {
            if ((inner as usize) < exprs.len) target = exprs[inner as usize];
        }
    }
    if (target.kind == .EFunction && !target.has_name && !target.is_async && !target.is_generator) {
        return InPlaceCall{ loc: target.loc, body_start: target.body_stmts_start, body_len: target.body_stmts_len };
    }
    if (target.kind == .EArrow && !target.is_async) {
        return InPlaceCall{ loc: target.loc, body_start: target.body_stmts_start, body_len: target.body_stmts_len };
    }
    return null;
}

pub struct Candidate {
    place: Place, record: u32? = null, loads: bool = false,
    bindings_start: u32 = 0, bindings_len: u32 = 0, reads_start: u32 = 0, reads_len: u32 = 0, is_deferred: bool = false,
}

pub struct Initializer {
    record: u32? = null, reads: OwnedVec<Ref> = OwnedVec<Ref>.init(),
    makes_value: bool = false, loads_bundled_module: bool = false,
    static fn init(): Initializer { return Initializer{}; }
}

pub struct Found {
    candidates: OwnedVec<Candidate> = OwnedVec<Candidate>.init(),
    binding_pool: OwnedVec<Ref> = OwnedVec<Ref>.init(),
    read_pool: OwnedVec<Ref> = OwnedVec<Ref>.init(),
    unused_values: OwnedVec<UnusedValue> = OwnedVec<UnusedValue>.init(),
    origins: OwnedVec<Origin> = OwnedVec<Origin>.init(),
    is_declared_again: OwnedVec<bool> = OwnedVec<bool>.init(),
    is_handed_on: OwnedVec<bool> = OwnedVec<bool>.init(),
    loads_bundled_module: OwnedVec<bool> = OwnedVec<bool>.init(),
    has_react_compiler: bool = false, longest_body: usize = 0, depth: u32 = 0,

    static fn init(sym_len: usize, react_compiler: bool, total_stmts: usize): Found {
        let f = Found{ has_react_compiler: react_compiler, longest_body: total_stmts };
        f.origins.resize(sym_len, .Unknown);
        f.is_declared_again.resize(sym_len, false);
        f.is_handed_on.resize(sym_len, false);
        f.loads_bundled_module.resize(sym_len, false);
        return move f;
    }
    fn appendBindings(*_, refs: []const Ref): u32 {
        const start = _.binding_pool.len() as u32;
        for (r of refs) { _.binding_pool.push(r); }
        return start;
    }
    fn appendReads(*_, refs: []const Ref): u32 {
        const start = _.read_pool.len() as u32;
        for (r of refs) { _.read_pool.push(r); }
        return start;
    }
    fn candidateBindings(c: Candidate): []const Ref {
        const s = _.binding_pool.slice();
        const start = c.bindings_start as usize;
        const end = start + (c.bindings_len as usize);
        return if (end <= s.len) s[start..end] else [];
    }
    fn candidateReads(c: Candidate): []const Ref {
        const s = _.read_pool.slice();
        const start = c.reads_start as usize;
        const end = start + (c.reads_len as usize);
        return if (end <= s.len) s[start..end] else [];
    }
}

fn sortU32(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}
fn binarySearchU32(items: []const u32, target: u32): bool {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == target) return true;
        if (items[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}
fn sortStrings(items: [][]const u8) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && std.mem.order(u8, items[j - 1], key) == .gt) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}
fn binarySearchStrings(items: []const []const u8, target: []const u8): bool {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = std.mem.order(u8, items[mid], target);
        if (ord == .eq) return true;
        if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}
fn sortDeferredEntries(items: []DeferredEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1].record > key.record) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}
fn lookupDeferredKind(items: []const DeferredEntry, record: u32): u8? {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].record == record) return items[mid].kind;
        if (items[mid].record < record) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn isRequireOfBundledModule(exprs: []const Expr, call: Expr, found: Found): bool {
    if (call.list_len != 0) return false;
    let target_idx: u32 = 0;
    if (ti := call.child_idx) { target_idx = ti; } else return false;
    if ((target_idx as usize) >= exprs.len) return false;
    const target = exprs[target_idx as usize];
    if (target.kind != .EIdentifier) return false;
    const idx = target.ref_val.innerIndex();
    const loaders = found.loads_bundled_module.slice();
    return idx < loaders.len && loaders[idx];
}

/// Replaces the `ERequireString` leaf inside an accepted `originOfChain` expression with `with_expr`.
pub fn replaceRequire(exprs: []Expr, root_idx: u32, with_expr: Expr) {
    let cur = root_idx as usize;
    let steps: usize = 0;
    while (cur < exprs.len && steps < 256) : (steps += 1) {
        const e = exprs[cur];
        if (e.kind == .EDot) {
            if (next := e.child_idx) { cur = next as usize; continue; }
            return;
        }
        if (e.kind == .EBinary) {
            if (rhs := e.secondary_idx) { cur = rhs as usize; continue; }
            return;
        }
        if (e.kind == .ECall) {
            if (e.list_len > 0 && (e.list_start as usize) < exprs.len && exprs[e.list_start as usize].kind == .ERequireString) {
                cur = e.list_start as usize;
                continue;
            }
            if (target := e.child_idx) { cur = target as usize; continue; }
            return;
        }
        exprs[cur] = with_expr;
        return;
    }
}

pub struct DeferRequiresPass {
    source_path: []const u8 = "", contains_direct_eval: bool = false,
    strict_mode: StrictModeKind = .SloppyMode, has_deferred_requires: bool = false,
    exports_ref: Ref = Ref.none(), require_ref: Ref = Ref.none(), module_ref: Ref = Ref.none(),
    filename_ref: Ref = Ref.none(), dirname_ref: Ref = Ref.none(),
    while_loading: WhileLoading = WhileLoading.init(),

    static fn init(source_path: []const u8): DeferRequiresPass { return DeferRequiresPass{ source_path: source_path }; }

    fn isExports(exprs: []const Expr, expr_idx: u32): bool {
        if ((expr_idx as usize) >= exprs.len) return false;
        const e = exprs[expr_idx as usize];
        if (e.kind == .EIdentifier) return e.ref_val.eql(_.exports_ref);
        if (e.kind == .EDot && std.mem.eql(u8, e.text, "exports")) {
            if (ti := e.child_idx) {
                if ((ti as usize) < exprs.len) {
                    const target = exprs[ti as usize];
                    return target.kind == .EIdentifier && target.ref_val.eql(_.module_ref);
                }
            }
        }
        return false;
    }

    fn populateBundledLoaders(symbols: []const Symbol, out: *OwnedVec<bool>) {
        let is_by_esbuild = false;
        let by_rollup = OwnedVec<[]const u8>.init();
        for (sym of symbols) {
            if (std.mem.eql(u8, sym.original_name, "__commonJS") || std.mem.eql(u8, sym.original_name, "__commonJSMin")) {
                is_by_esbuild = true;
            }
            if (std.mem.startsWith(u8, sym.original_name, "hasRequired")) {
                by_rollup.push(sym.original_name[11..]);
            }
        }
        sortStrings(by_rollup.sliceMut());
        const rollup_slice = by_rollup.slice();
        let flags = out.sliceMut();
        let i: usize = 0;
        while (i < symbols.len && i < flags.len) : (i += 1) {
            const sym = symbols[i];
            if (sym.kind == .Unbound || !std.mem.startsWith(u8, sym.original_name, "require")) {
                flags[i] = false;
                continue;
            }
            const rest = sym.original_name[7..];
            if (rest.len > 0 && rest[0] == '_' && is_by_esbuild) {
                flags[i] = true;
            } else {
                flags[i] = binarySearchStrings(rollup_slice, rest);
            }
        }
    }

    fn isCallOfInteropHelper(exprs: []const Expr, symbols: []const Symbol, call: Expr): bool {
        let target_idx: u32 = 0;
        if (ti := call.child_idx) { target_idx = ti; } else return false;
        if ((target_idx as usize) >= exprs.len) return false;
        const target = exprs[target_idx as usize];
        if (target.kind == .EIdentifier) {
            const idx = target.ref_val.innerIndex();
            return idx < symbols.len && isInteropHelper(symbols[idx].original_name);
        }
        // `tslib.__importDefault`, `_interop_require_default._`
        if (target.kind == .EDot) {
            if (base_idx := target.child_idx) {
                if ((base_idx as usize) < exprs.len && exprs[base_idx as usize].kind == .EIdentifier) {
                    if (isInteropHelper(target.text)) return true;
                    const sym_idx = exprs[base_idx as usize].ref_val.innerIndex();
                    return std.mem.eql(u8, target.text, "_") && sym_idx < symbols.len && isInteropHelper(symbols[sym_idx].original_name);
                }
            }
        }
        return false;
    }

    /// `Object.defineProperty(exports, "name", { get: function () { return module.name; } })`
    fn moduleExportedFrom(exprs: []const Expr, stmts: []const Stmt, props: []const ObjProp, expr_idx: u32): Ref? {
        if ((expr_idx as usize) >= exprs.len) return null;
        const call = exprs[expr_idx as usize];
        if (call.kind != .ECall || call.list_len != 3) return null;
        const a0 = call.list_start;
        const a2 = call.list_start + 2;
        if ((a2 as usize) >= exprs.len || !_.isExports(exprs, a0)) return null;
        const desc = exprs[a2 as usize];
        if (desc.kind != .EObject) return null;
        let i: u32 = 0;
        while (i < desc.list_len) : (i += 1) {
            const pi = (desc.list_start + i) as usize;
            if (pi >= props.len) break;
            if (val_idx := props[pi].value_idx) {
                if ((val_idx as usize) >= exprs.len) continue;
                const getter = exprs[val_idx as usize];
                if (getter.kind != .EFunction || getter.body_stmts_len == 0) continue;
                const si = getter.body_stmts_start as usize;
                if (si >= stmts.len || stmts[si].kind != .SReturn) continue;
                if (ret_idx := stmts[si].expr_idx) {
                    if ((ret_idx as usize) >= exprs.len) continue;
                    const member = exprs[ret_idx as usize];
                    if (member.kind != .EDot) continue;
                    if (ti := member.child_idx) {
                        if ((ti as usize) < exprs.len && exprs[ti as usize].kind == .EIdentifier) {
                            return exprs[ti as usize].ref_val;
                        }
                    }
                }
            }
        }
        return null;
    }

    fn isMereValue(exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, expr_idx: u32, found: Found, into: *Initializer, rec_depth: u32): bool {
        if (rec_depth > 128 || (expr_idx as usize) >= exprs.len) return false;
        const e = exprs[expr_idx as usize];
        switch (e.kind) {
            .ENull, .EUndefined, .EBoolean, .ENumber, .EString, .ERegExp, .EArrow, .EFunction => return true,
            .EIdentifier => {
                into.reads.push(e.ref_val);
                const idx = e.ref_val.innerIndex();
                if (idx >= symbols.len) return false;
                const sym = symbols[idx];
                const decl_again = found.is_declared_again.slice();
                const origins = found.origins.slice();
                const varies = sym.hasBeenAssignedTo() || (idx < decl_again.len && decl_again[idx]);
                const has_no_contents = sym.kind == .HoistedFunction || sym.kind == .Class
                    || (idx < origins.len && origins[idx] == .MakerOfValues);
                return sym.kind != .Arguments && (found.has_react_compiler || (!varies && has_no_contents));
            },
            .EDot => {
                if (!found.has_react_compiler) return false;
                if (ti := e.child_idx) return _.isMereValue(exprs, props, symbols, import_records, ti, found, into, rec_depth + 1);
                return false;
            },
            .EUnary => {
                if (ci := e.child_idx) return (ci as usize) < exprs.len && exprs[ci as usize].kind == .ENumber;
                return false;
            },
            .ENew => {
                let ti: u32 = 0;
                if (c := e.child_idx) { ti = c; } else return false;
                if ((ti as usize) >= exprs.len || exprs[ti as usize].kind != .EIdentifier) return false;
                const idx = exprs[ti as usize].ref_val.innerIndex();
                if (idx >= symbols.len) return false;
                const cls = symbols[idx];
                if (cls.kind != .Unbound || (!std.mem.eql(u8, cls.original_name, "Map") && !std.mem.eql(u8, cls.original_name, "Set"))) {
                    return false;
                }
                let a: u32 = 0;
                while (a < e.list_len) : (a += 1) {
                    if (!_.isMereValue(exprs, props, symbols, import_records, e.list_start + a, found, into, rec_depth + 1)) return false;
                }
                return true;
            },
            .EArray => {
                let a: u32 = 0;
                while (a < e.list_len) : (a += 1) {
                    if (!_.isMereValue(exprs, props, symbols, import_records, e.list_start + a, found, into, rec_depth + 1)) return false;
                }
                return true;
            },
            .EObject => {
                let p: u32 = 0;
                while (p < e.list_len) : (p += 1) {
                    const pi = (e.list_start + p) as usize;
                    if (pi >= props.len) return false;
                    const prop = props[pi];
                    if (prop.kind != .Normal || prop.is_computed) return false;
                    if (vi := prop.value_idx) {
                        if (!_.isMereValue(exprs, props, symbols, import_records, vi, found, into, rec_depth + 1)) return false;
                    } else return false;
                }
                return true;
            },
            .ECall => {
                const before = into.record;
                const orig = _.originOfChain(exprs, props, symbols, import_records, expr_idx, found, into, rec_depth + 1);
                let same_rec = false;
                if (b := before) {
                    if (a := into.record) { same_rec = (a == b); }
                } else {
                    same_rec = (into.record == null);
                }
                return orig == .MakerOfValues && same_rec;
            },
            else => return false,
        }
    }

    fn originOfChain(exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, expr_idx: u32, found: Found, into: *Initializer, rec_depth: u32): Origin? {
        if (rec_depth > 128 || (expr_idx as usize) >= exprs.len) return null;
        const e = exprs[expr_idx as usize];
        if (e.kind == .ERequireString && into.record == null) {
            into.record = e.import_record_index;
            const rec_idx = e.import_record_index as usize;
            if (rec_idx < import_records.len && onlyMakesValues(import_records[rec_idx].path)) {
                return .MakerOfValues;
            }
            return .Module;
        }
        if (e.kind == .EIdentifier) {
            const idx = e.ref_val.innerIndex();
            const origins = found.origins.slice();
            if (idx >= origins.len) return null;
            into.reads.push(e.ref_val);
            if (origins[idx] == .Unknown) return null;
            return origins[idx];
        }
        if (e.kind == .EDot && !e.optional_chain) {
            if (ti := e.child_idx) return _.originOfChain(exprs, props, symbols, import_records, ti, found, into, rec_depth + 1);
            return null;
        }
        // `(0, module.default)`
        if (e.kind == .EBinary && e.op == .BinComma) {
            if (lhs := e.child_idx) {
                if ((lhs as usize) < exprs.len && exprs[lhs as usize].kind == .ENumber) {
                    if (rhs := e.secondary_idx) {
                        return _.originOfChain(exprs, props, symbols, import_records, rhs, found, into, rec_depth + 1);
                    }
                }
            }
            return null;
        }
        if (e.kind == .ECall) {
            if (isRequireOfBundledModule(exprs, e, found)) {
                into.loads_bundled_module = true;
                return .Module;
            }
            if (e.optional_chain) return null;
            if (_.isCallOfInteropHelper(exprs, symbols, e)) {
                if (e.list_len == 0 || (e.list_start as usize) >= exprs.len) return null;
                const first = exprs[e.list_start as usize];
                let is_whole = false;
                if (first.kind == .ECall) {
                    is_whole = isRequireOfBundledModule(exprs, first, found);
                } else if (first.kind == .ERequireString || first.kind == .EIdentifier) {
                    is_whole = true;
                } else if (first.kind == .EDot && std.mem.eql(u8, first.text, "default")) {
                    if (ti := first.child_idx) {
                        is_whole = (ti as usize) < exprs.len && exprs[ti as usize].kind == .EIdentifier;
                    }
                }
                if (!is_whole) return null;
                let a: u32 = 1;
                while (a < e.list_len) : (a += 1) {
                    const ai = (e.list_start + a) as usize;
                    if (ai >= exprs.len) return null;
                    if (exprs[ai].kind != .ENumber && exprs[ai].kind != .EBoolean) return null;
                }
                return _.originOfChain(exprs, props, symbols, import_records, e.list_start, found, into, rec_depth + 1);
            }
            if (ti := e.child_idx) {
                if ((ti as usize) < exprs.len && exprs[ti as usize].kind == .EDot && hasEffect(exprs[ti as usize].text)) {
                    return null;
                }
                const origin = _.originOfChain(exprs, props, symbols, import_records, ti, found, into, rec_depth + 1);
                into.makes_value = true;
                if (origin != .MakerOfValues) return null;
                let a: u32 = 0;
                while (a < e.list_len) : (a += 1) {
                    if (!_.isMereValue(exprs, props, symbols, import_records, e.list_start + a, found, into, rec_depth + 1)) {
                        return null;
                    }
                }
                return origin;
            }
        }
        return null;
    }

    /// `null` unless all that evaluating `expr_idx` does is load a module or construct a pure value.
    fn originOf(exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, expr_idx: u32, found: Found, into: *Initializer): Origin? {
        if ((expr_idx as usize) >= exprs.len) return null;
        const e = exprs[expr_idx as usize];
        if (e.kind == .EIdentifier || e.kind == .EDot) {
            if (origin := _.originOfChain(exprs, props, symbols, import_records, expr_idx, found, into, 0)) {
                const loads = into.record != null || into.loads_bundled_module;
                if (loads || origin == .MakerOfValues) return origin;
            }
            return null;
        }
        if (e.kind == .EObject) {
            if (_.isMereValue(exprs, props, symbols, import_records, expr_idx, found, into, 0) && into.makes_value) {
                return .Unknown;
            }
            return null;
        }
        return _.originOfChain(exprs, props, symbols, import_records, expr_idx, found, into, 0);
    }

    fn isWrapperRef(r: Ref): bool {
        return r.eql(_.exports_ref) || r.eql(_.require_ref) || r.eql(_.module_ref)
            || r.eql(_.filename_ref) || r.eql(_.dirname_ref);
    }

    fn candidate(stmts: []const Stmt, decls: []const Decl, bindings: []const Binding, binding_props: []const BindingProp, exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, local_stmt_idx: u32, decl_offset: u32, found: *Found): Candidate? {
        const local = stmts[local_stmt_idx as usize];
        const di = (local.list_start + decl_offset) as usize;
        if (di >= decls.len) return null;
        const decl = decls[di];
        let val_idx: u32 = 0;
        if (vi := decl.value_idx) { val_idx = vi; } else return null;

        let initializer = Initializer.init();
        let origin: Origin = .Unknown;
        if (o := _.originOf(exprs, props, symbols, import_records, val_idx, found.*, &initializer)) {
            origin = o;
        } else return null;

        let bound = OwnedVec<Ref>.init();
        if ((decl.binding_idx as usize) >= bindings.len) return null;
        const b = bindings[decl.binding_idx as usize];
        if (b.kind == .BIdentifier) {
            bound.push(b.ref_val);
        } else if (b.kind == .BObject) {
            let i: u32 = 0;
            while (i < b.props_len) : (i += 1) {
                const bpi = (b.props_start + i) as usize;
                if (bpi >= binding_props.len) return null;
                const bp = binding_props[bpi];
                if (bp.has_default || bp.is_computed || bp.is_spread) return null;
                if ((bp.key_idx as usize) >= exprs.len || (bp.value_binding_idx as usize) >= bindings.len) return null;
                const key_e = exprs[bp.key_idx as usize];
                const val_b = bindings[bp.value_binding_idx as usize];
                if (key_e.kind != .EString || !key_e.is_utf8 || val_b.kind != .BIdentifier) return null;
                bound.push(val_b.ref_val);
            }
        } else return null;

        if (bound.isEmpty()) return null;
        const decl_again = found.is_declared_again.slice();
        for (r of bound.slice()) {
            const idx = r.innerIndex();
            if (idx >= symbols.len) return null;
            const sym = symbols[idx];
            const kind_ok = sym.kind == .Hoisted || sym.kind == .Constant || sym.kind == .Other;
            if (!kind_ok || sym.hasLink() || sym.hasBeenAssignedTo() || (idx < decl_again.len && decl_again[idx]) || _.isWrapperRef(r)) {
                return null;
            }
        }
        let origins = found.origins.sliceMut();
        for (r of bound.slice()) {
            const idx = r.innerIndex();
            if (idx < origins.len) origins[idx] = origin;
        }
        const b_start = found.appendBindings(bound.slice());
        const r_start = found.appendReads(initializer.reads.slice());
        return Candidate{
            place: Place{ kind: .Declaration, primary_idx: local_stmt_idx, secondary_idx: decl_offset },
            record: initializer.record, loads: initializer.record != null || initializer.loads_bundled_module,
            bindings_start: b_start, bindings_len: bound.len() as u32,
            reads_start: r_start, reads_len: initializer.reads.len() as u32, is_deferred: false,
        };
    }

    fn recordPropertyCandidate(exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, place: Place, value_idx: u32, found: *Found, rec_depth: u32) {
        let initializer = Initializer.init();
        if (_.originOfChain(exprs, props, symbols, import_records, value_idx, found.*, &initializer, 0) != .Module) {
            _.findProperties(exprs, props, symbols, import_records, value_idx, null, found, rec_depth + 1);
            return;
        }
        const r_start = found.appendReads(initializer.reads.slice());
        found.candidates.push(Candidate{
            place: place, record: initializer.record, loads: initializer.record != null || initializer.loads_bundled_module,
            bindings_start: 0, bindings_len: 0, reads_start: r_start, reads_len: initializer.reads.len() as u32, is_deferred: false,
        });
    }

    /// `stmt_idx`: the statement that is nothing but `value_idx`.
    fn findProperties(exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, value_idx: u32, stmt_idx: u32?, found: *Found, rec_depth: u32) {
        if (rec_depth > 128 || (value_idx as usize) >= exprs.len) return;
        const val = exprs[value_idx as usize];
        if (val.kind == .EBinary && val.op == .BinAssign) {
            if (rhs := val.secondary_idx) {
                if (lhs := val.child_idx) {
                    if (si := stmt_idx) {
                        if ((lhs as usize) < exprs.len && exprs[lhs as usize].kind == .EDot) {
                            if (lt := exprs[lhs as usize].child_idx) {
                                if (_.isExports(exprs, lt)) {
                                    _.recordPropertyCandidate(
                                        exprs, props, symbols, import_records,
                                        Place{ kind: .Export, primary_idx: value_idx, secondary_idx: si },
                                        rhs, found, rec_depth,
                                    );
                                    return;
                                }
                            }
                        }
                    }
                }
                _.findProperties(exprs, props, symbols, import_records, rhs, null, found, rec_depth + 1);
            }
            return;
        }
        if (val.kind == .EObject) {
            let keys = OwnedVec<[]const u8>.init();
            keys.reserve((val.list_len as usize) + 1);
            let i: u32 = 0;
            while (i < val.list_len) : (i += 1) {
                const pi = (val.list_start + i) as usize;
                if (pi >= props.len) return;
                const prop = props[pi];
                if (prop.is_computed) return;
                if (ki := prop.key_idx) {
                    if ((ki as usize) >= exprs.len) return;
                    const key_e = exprs[ki as usize];
                    if (key_e.kind != .EString || !key_e.is_utf8) return;
                    keys.push(key_e.text);
                } else return;
            }
            keys.push("__proto__");
            sortStrings(keys.sliceMut());
            const ks = keys.slice();
            let k: usize = 1;
            while (k < ks.len) : (k += 1) {
                if (std.mem.eql(u8, ks[k - 1], ks[k])) return;
            }
            let p: u32 = 0;
            while (p < val.list_len) : (p += 1) {
                const pi = (val.list_start + p) as usize;
                const prop = props[pi];
                if (prop.kind == .Normal) {
                    if (vi := prop.value_idx) {
                        _.recordPropertyCandidate(
                            exprs, props, symbols, import_records,
                            Place{ kind: .Property, primary_idx: value_idx, secondary_idx: p },
                            vi, found, rec_depth,
                        );
                    }
                }
            }
        }
    }

    /// `is_body`: each of the statements runs in turn.
    fn findCandidates(stmts: []const Stmt, decls: []const Decl, bindings: []const Binding, binding_props: []const BindingProp, exprs: []const Expr, props: []const ObjProp, symbols: []const Symbol, import_records: []const ImportRecord, start: u32, len: u32, is_body: bool, depth: u32, found: *Found) {
        if (depth > 128) return;
        let offset: u32 = 0;
        while (offset < len) : (offset += 1) {
            const si = start + offset;
            if ((si as usize) >= stmts.len) break;
            const stmt = stmts[si as usize];
            if (stmt.kind == .SLocal && is_body && !stmt.is_export && !stmt.is_using) {
                let d: u32 = 0;
                while (d < stmt.list_len) : (d += 1) {
                    if (cand := _.candidate(stmts, decls, bindings, binding_props, exprs, props, symbols, import_records, si, d, found)) {
                        found.candidates.push(cand);
                    } else {
                        const di = (stmt.list_start + d) as usize;
                        if (di < decls.len) {
                            if (vi := decls[di].value_idx) {
                                _.findProperties(exprs, props, symbols, import_records, vi, null, found, 0);
                            }
                        }
                    }
                }
            } else if (stmt.kind == .SBlock) {
                _.findCandidates(stmts, decls, bindings, binding_props, exprs, props, symbols, import_records, stmt.list_start, stmt.list_len, false, depth + 1, found);
            } else if (stmt.kind == .SIf) {
                if (yes_idx := stmt.yes_stmt_idx) {
                    _.findCandidates(stmts, decls, bindings, binding_props, exprs, props, symbols, import_records, yes_idx, 1, false, depth + 1, found);
                }
                if (no_idx := stmt.no_stmt_idx) {
                    _.findCandidates(stmts, decls, bindings, binding_props, exprs, props, symbols, import_records, no_idx, 1, false, depth + 1, found);
                }
            } else if (stmt.kind == .SExpr) {
                if (ei := stmt.expr_idx) {
                    let made = Initializer.init();
                    if (found.has_react_compiler && _.isMereValue(exprs, props, symbols, import_records, ei, found.*, &made, 0) && made.makes_value) {
                        const rs = found.appendReads(made.reads.slice());
                        found.unused_values.push(UnusedValue{ stmt_idx: si, reads_start: rs, reads_len: made.reads.len() as u32 });
                        continue;
                    }
                    if (is_body) _.findProperties(exprs, props, symbols, import_records, ei, si, found, 0);
                    if (mod_ref := _.moduleExportedFrom(exprs, stmts, props, ei)) {
                        const idx = mod_ref.innerIndex();
                        let ho = found.is_handed_on.sliceMut();
                        if (idx < ho.len) ho[idx] = true;
                    }
                    let val_idx = ei;
                    if ((val_idx as usize) < exprs.len && exprs[val_idx as usize].kind == .EUnary) {
                        if (inner := exprs[val_idx as usize].child_idx) val_idx = inner;
                    }
                    if ((val_idx as usize) < exprs.len && exprs[val_idx as usize].kind == .ECall) {
                        if (in_place := functionCalledInPlace(exprs, exprs[val_idx as usize])) {
                            if ((in_place.body_len as usize) > found.longest_body) {
                                found.longest_body = in_place.body_len as usize;
                                found.depth = depth + 1;
                            }
                            _.findCandidates(stmts, decls, bindings, binding_props, exprs, props, symbols, import_records, in_place.body_start, in_place.body_len, true, depth + 1, found);
                        }
                    }
                }
            }
        }
    }

    /// Returns how many functions called in place most of the module is in.
    fn deferRequires(*_, parts: []const Part, stmts: []Stmt, decls: []Decl, bindings: []const Binding, binding_props: []const BindingProp, exprs: []Expr, props: []ObjProp, symbols: []Symbol, import_records: []const ImportRecord, names: Names): u32 {
        let total_stmts: usize = 0;
        for (p of parts) { total_stmts += p.stmts_len as usize; }

        let found = Found.init(symbols.len, hasReactCompiler(_.source_path), total_stmts);
        _.populateBundledLoaders(symbols, &found.loads_bundled_module);

        if (found.has_react_compiler) {
            let origins = found.origins.sliceMut();
            let i: usize = 0;
            while (i < symbols.len && i < origins.len) : (i += 1) {
                if (std.mem.eql(u8, symbols[i].original_name, "parseEnvironmentConfig")
                    || std.mem.eql(u8, symbols[i].original_name, "withLoc"))
                {
                    origins[i] = .MakerOfValues;
                }
            }
        }
        let decl_again = found.is_declared_again.sliceMut();
        for (sym of symbols) {
            if (link_ref := sym.link) {
                const target = link_ref.innerIndex();
                if (target < decl_again.len) decl_again[target] = true;
            }
        }
        for (part of parts) {
            _.findCandidates(stmts, decls, bindings, binding_props, exprs, props, symbols, import_records, part.stmts_start, part.stmts_len, true, 0, &found);
        }
        if (_.contains_direct_eval) return found.depth;

        let reads = OwnedVec<u32>.init();
        reads.resize(symbols.len, 0);
        const wl_reads = _.while_loading.reads.slice();
        let reads_mut = reads.sliceMut();
        let ri: usize = 0;
        while (ri < wl_reads.len && ri < reads_mut.len) : (ri += 1) { reads_mut[ri] = wl_reads[ri]; }
        _.while_loading.reads.clear();

        // Replace unused pure-value statements with `undefined` and decrement their read counts.
        const pool = found.read_pool.slice();
        for (unused of found.unused_values.slice()) {
            const si = unused.stmt_idx as usize;
            if (si < stmts.len) {
                if (ei := stmts[si].expr_idx) {
                    if ((ei as usize) < exprs.len) {
                        exprs[ei as usize] = Expr{ kind: .EUndefined, loc: exprs[ei as usize].loc };
                    }
                }
            }
            let k: u32 = 0;
            while (k < unused.reads_len) : (k += 1) {
                const pi = (unused.reads_start + k) as usize;
                if (pi < pool.len) {
                    const idx = pool[pi].innerIndex();
                    if (idx < reads_mut.len && reads_mut[idx] > 0) reads_mut[idx] -= 1;
                }
            }
        }
        for (cand of found.candidates.slice()) {
            for (r of found.candidateReads(cand)) {
                const idx = r.innerIndex();
                if (idx < reads_mut.len && reads_mut[idx] > 0) reads_mut[idx] -= 1;
            }
        }

        let loaded_now = OwnedVec<[]const u8>.init();
        const cands_mut = found.candidates.sliceMut();
        for (*c of cands_mut) { c.is_deferred = true; }

        // Fixed-point loop: propagate non-deferred candidates and synchronously loaded specifiers.
        while (true) {
            let idx = cands_mut.len;
            while (idx > 0) {
                idx -= 1;
                if (!cands_mut[idx].is_deferred) continue;
                const b_slice = found.candidateBindings(cands_mut[idx]);
                let is_read_now = false;
                let is_used = false;
                for (b_ref of b_slice) {
                    const si = b_ref.innerIndex();
                    if (si < reads_mut.len && reads_mut[si] > 0) is_read_now = true;
                    if (si < symbols.len && symbols[si].use_count_estimate > 0) is_used = true;
                }
                const is_for_effect = !is_used && cands_mut[idx].loads && b_slice.len > 0;
                let is_loaded_now = false;
                if (rec := cands_mut[idx].record) {
                    if ((rec as usize) < import_records.len) {
                        is_loaded_now = binarySearchStrings(loaded_now.slice(), import_records[rec as usize].path);
                    }
                }
                cands_mut[idx].is_deferred = !is_read_now && !is_for_effect && !is_loaded_now;
                if (!cands_mut[idx].is_deferred) {
                    for (r of found.candidateReads(cands_mut[idx])) {
                        const si = r.innerIndex();
                        if (si < reads_mut.len) reads_mut[si] += 1;
                    }
                }
            }

            let deferred_recs = OwnedVec<u32>.init();
            for (c of cands_mut) {
                if (c.is_deferred) {
                    if (rec := c.record) deferred_recs.push(rec);
                }
            }
            sortU32(deferred_recs.sliceMut());
            const def_slice = deferred_recs.slice();
            const before_len = loaded_now.len();
            loaded_now.clear();
            for (req_rec of _.while_loading.requires.slice()) {
                if (!binarySearchU32(def_slice, req_rec) && (req_rec as usize) < import_records.len) {
                    loaded_now.push(import_records[req_rec as usize].path);
                }
            }
            if (loaded_now.len() == before_len) break;
            sortStrings(loaded_now.sliceMut());
        }

        // A property has nothing to wait for if the module is already loaded by then.
        let is_deferred_sym = OwnedVec<bool>.init();
        is_deferred_sym.resize(symbols.len, false);
        let def_sym_mut = is_deferred_sym.sliceMut();
        for (c of cands_mut) {
            if (!c.is_deferred) continue;
            for (b_ref of found.candidateBindings(c)) {
                const si = b_ref.innerIndex();
                if (si < def_sym_mut.len) def_sym_mut[si] = true;
            }
        }

        let kept: usize = 0;
        for (*c of cands_mut) {
            if (!c.is_deferred) continue;
            let waits = c.loads || c.bindings_len > 0;
            if (!waits) {
                for (r of found.candidateReads(c.*)) {
                    const si = r.innerIndex();
                    if (si < def_sym_mut.len && def_sym_mut[si]) { waits = true; break; }
                }
            }
            if (!waits) { c.is_deferred = false; continue; }
            kept += 1;
        }
        if (kept == 0) return found.depth;

        _.has_deferred_requires = true;
        // Rewrite backwards so declaration indices within a statement remain valid.
        let rev = cands_mut.len;
        let handed_on = found.is_handed_on.sliceMut();
        while (rev > 0) {
            rev -= 1;
            const cand = cands_mut[rev];
            if (!cand.is_deferred) continue;
            _.rewriteCandidate(cand, &found, stmts, decls, exprs, props, symbols, names);
            let is_for_property = cand.place.kind != .Declaration;
            if (!is_for_property) {
                for (b_ref of found.candidateBindings(cand)) {
                    const si = b_ref.innerIndex();
                    if (si < handed_on.len && handed_on[si]) { is_for_property = true; break; }
                }
            }
            if (is_for_property) {
                for (r of found.candidateReads(cand)) {
                    const si = r.innerIndex();
                    if (si < handed_on.len) handed_on[si] = true;
                }
            }
            if (rec := cand.record) {
                const kind: u8 = if (is_for_property) 'p' else 'f';
                _.while_loading.deferred.push(DeferredEntry{ record: rec, kind: kind });
            }
        }
        sortDeferredEntries(_.while_loading.deferred.sliceMut());
        return found.depth;
    }

    fn rewriteCandidate(cand: Candidate, found: *Found, stmts: []Stmt, decls: []Decl, exprs: []Expr, props: []ObjProp, symbols: []Symbol, names: Names) {
        if (cand.place.kind == .Declaration) {
            const si = cand.place.primary_idx as usize;
            if (si >= stmts.len) return;
            const di = (stmts[si].list_start + cand.place.secondary_idx) as usize;
            if (di >= decls.len) return;
            if (vi := decls[di].value_idx) {
                if (cand.record != null && (vi as usize) < exprs.len) {
                    replaceRequire(exprs, vi, Expr{ kind: .EIdentifier, loc: exprs[vi as usize].loc, ref_val: names.it_ref });
                }
            }
            for (b_ref of found.candidateBindings(cand)) {
                const idx = b_ref.innerIndex();
                if (idx < symbols.len) symbols[idx].setIsDeferredRequire(true);
            }
        } else if (cand.place.kind == .Property) {
            const obj_idx = cand.place.primary_idx as usize;
            if (obj_idx >= exprs.len) return;
            const pi = (exprs[obj_idx].list_start + cand.place.secondary_idx) as usize;
            if (pi >= props.len) return;
            if (vi := props[pi].value_idx) {
                if (cand.record != null && (vi as usize) < exprs.len) {
                    replaceRequire(exprs, vi, Expr{ kind: .EIdentifier, loc: exprs[vi as usize].loc, ref_val: names.it_ref });
                }
            }
            props[pi].is_deferred_require = true;
        } else if (cand.place.kind == .Export) {
            const assign_idx = cand.place.primary_idx as usize;
            if (assign_idx >= exprs.len) return;
            if (rhs := exprs[assign_idx].secondary_idx) {
                if (cand.record != null && (rhs as usize) < exprs.len) {
                    replaceRequire(exprs, rhs, Expr{ kind: .EIdentifier, loc: exprs[rhs as usize].loc, ref_val: names.it_ref });
                }
            }
            // Mark statement as rewritten to `$Bun_lazy.set(exports, key, $Bun_defer(...), is_strict)`.
            const stmt_i = cand.place.secondary_idx as usize;
            if (stmt_i < stmts.len) {
                const is_strict = _.strict_mode != .SloppyMode;
                if (ei := stmts[stmt_i].expr_idx) {
                    if ((ei as usize) < exprs.len) {
                        exprs[ei as usize].kind = .ECall;
                        exprs[ei as usize].ref_val = names.lazy_ref;
                        exprs[ei as usize].bool_val = is_strict;
                    }
                }
            }
        }
    }

    /// Emits `//#bun-loads <depth>\ti<spec>\tr<spec>\tp<spec>\tf<spec>`.
    fn commentOnLoads(depth: u32, import_records: []const ImportRecord): OwnedVec<u8> {
        let out = OwnedVec<u8>.init();
        for (b of LOADS) { out.push(b); }
        const clamped: u8 = if (depth > 9) 9 else (depth as u8);
        out.push('0' + clamped);

        for (rec of import_records) {
            if (rec.kind == .Stmt && !rec.is_unused && isCleanAsciiSpecifier(rec.path)) {
                out.push('\t');
                out.push('i');
                for (b of rec.path) { out.push(b); }
            }
        }
        const def_slice = _.while_loading.deferred.slice();
        for (req_idx of _.while_loading.requires.slice()) {
            if ((req_idx as usize) >= import_records.len) continue;
            const kind = lookupDeferredKind(def_slice, req_idx) ?? 'r';
            const spec = import_records[req_idx as usize].path;
            if (isCleanAsciiSpecifier(spec)) {
                out.push('\t');
                out.push(kind);
                for (b of spec) { out.push(b); }
            }
        }
        return move out;
    }
}
