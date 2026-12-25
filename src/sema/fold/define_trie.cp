// Source: bun-v1.5.0 src/sema/fold/define_trie.rs | Eco: standalone

pub type Atom = u32; pub type ExprId = u32; pub type CallId = u32;
pub const KNOWN_THIS: Atom = 1;
pub const KNOWN_BIND: Atom = 2;

pub const IsReadLeftOutFn = *const fn ([]const []const u8) bool;

pub union(enum) DefineRoot { Global: Atom, ImportMeta }
pub union(enum) Constant { Number: f64, Bool: bool, String: Atom, Null, Undefined }
pub enum RuntimeValueKind: u8 { Function, Object, Symbol }

pub union(enum) DefineValue {
    Constant: Constant,
    GlobalPath: []const Atom,
    Syntax: []const Atom,
    Data: u32,
    RuntimeValue: RuntimeValueKind,
    RuntimeConstant: Constant,
}

pub struct DefinePath { root: DefineRoot, members: []const Atom = [] }
pub struct Define { path: DefinePath, value: DefineValue }
pub struct DefineOfParser { path: DefinePath, matches_every_form: bool = false }
pub struct LinkForm { is_in_optional_chain: bool = false, is_index: bool = false }
pub const LINK_FORM_DOT: LinkForm = LinkForm{ is_in_optional_chain: false, is_index: false };

pub struct PathInPlace { path: DefinePath, first_name: Atom, is_one_name: bool, is_in_bundle: bool }
pub struct PathState {
    node: u32? = null, has_optional_link: bool = false, ends_with_index: bool = false,
    is_dropped: bool = false, has_dynamic_root: bool = false, is_left_by_parser: bool = false,
}

pub enum StoredByMocks: u8 { Nothing, Mocked }
pub struct AtomEdge { name: Atom, node: u32 }
pub struct RootEdge { root: DefineRoot, node: u32 }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn slice_mut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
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
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub struct TrieNode {
    edges: VecBuf<AtomEdge> = VecBuf<AtomEdge>{},
    value: DefineValue? = null,
    of_parser: DefineOfParser? = null,
    is_user_defined: bool = false,
    ends_dropped_path: bool = false,
    ~init() { _.edges.~init(); }
}

pub struct FoldOptions {
    defines: []const Define = [], of_parser: []const DefineOfParser = [],
    user_defined: []const DefinePath = [], dropped_calls: []const DefinePath = [],
    dropped_labels: []const Atom = [], features: []const Atom = [],
    features_are_unknown: bool = false, preserves_unused_imports: bool = false,
    minifies_syntax: bool = false, is_read_left_out_where_unused: IsReadLeftOutFn? = null,
    max_string_bytes: usize = 0, max_pattern_bytes: usize = 0,
}

pub union(enum) Parent { Expr: ExprId?, Other }
pub union(enum) MemberKey { Name: Atom, Other }
pub union(enum) ExprKind { Call: CallId, Other }
pub struct CallInfo { callee: ExprId }

pub struct HirView {
    expr_kinds: []const ExprKind = [],
    calls: []const CallInfo = [],
    skip_casts: []const ExprId = [],
    member_keys: []const MemberKey = [],
    replaced_by_parser: []const bool = [],
    this_exprs: []const ExprId = [],

    fn skip_type_assertions(e: ExprId): ExprId {
        return if ((e as usize) < _.skip_casts.len) _.skip_casts[e as usize] else e;
    }
    fn member_key(e: ExprId): MemberKey? {
        return if ((e as usize) < _.member_keys.len) _.member_keys[e as usize] else null;
    }
    fn is_replaced_by_parser(e: ExprId): bool {
        return (e as usize) < _.replaced_by_parser.len && _.replaced_by_parser[e as usize];
    }
}

pub struct BoundView {
    expr_parents: []const Parent = [],
    assignment_targets: []const bool = [],
    fn parent_of_expr(e: ExprId): Parent {
        return if ((e as usize) < _.expr_parents.len) _.expr_parents[e as usize] else .Other;
    }
    fn is_assignment_target(e: ExprId): bool {
        return (e as usize) < _.assignment_targets.len && _.assignment_targets[e as usize];
    }
}

fn root_eql(a: DefineRoot, b: DefineRoot): bool {
    return switch (a) {
        .Global ga => switch (b) { .Global gb => ga == gb, .ImportMeta => false },
        .ImportMeta => switch (b) { .ImportMeta => true, .Global _ => false },
    };
}

fn find_node_root(entries: []const RootEdge, key: DefineRoot): u32? {
    for (entry of entries) { if (root_eql(entry.root, key)) return entry.node; }
    return null;
}

fn find_node_atom(entries: []const AtomEdge, key: Atom): u32? {
    for (entry of entries) { if (entry.name == key) return entry.node; }
    return null;
}

fn root_filter_bit(name: Atom): u64 {
    const shift: u6 = (name & 63) as u6;
    return (@as(u64, 1)) << shift;
}

pub struct FoldInputs {
    nodes: VecBuf<TrieNode> = VecBuf<TrieNode>{}, roots: VecBuf<RootEdge> = VecBuf<RootEdge>{},
    root_filter: u64 = 0, names_in_place_bundle: VecBuf<PathInPlace> = VecBuf<PathInPlace>{},
    names_in_place_bun_run: VecBuf<PathInPlace> = VecBuf<PathInPlace>{},
    dropped_labels: []const Atom = [], features: []const Atom = [],
    features_are_unknown: bool = false, preserves_unused_imports: bool = false,
    minifies_syntax: bool = false, runs_in_place: bool = false,
    is_read_left_out_cb: IsReadLeftOutFn? = null, max_string_bytes: usize = 0,
    max_pattern_bytes: usize = 0, stored_by_mocks: StoredByMocks = .Nothing,
    only_import_sites: bool = false,

    ~init() {
        for (*n of _.nodes.slice_mut()) { n.~init(); }
        _.nodes.~init(); _.roots.~init(); _.names_in_place_bundle.~init(); _.names_in_place_bun_run.~init();
    }

    static fn init_from_options(options: FoldOptions): FoldInputs {
        let out = FoldInputs{
            dropped_labels: options.dropped_labels,
            features: options.features,
            features_are_unknown: options.features_are_unknown,
            preserves_unused_imports: options.preserves_unused_imports,
            minifies_syntax: options.minifies_syntax,
            is_read_left_out_cb: options.is_read_left_out_where_unused,
            max_string_bytes: options.max_string_bytes,
            max_pattern_bytes: options.max_pattern_bytes,
        };
        for (def of options.defines) {
            const idx = out.ensure_path_idx(def.path);
            out.nodes.slice_mut()[idx].value = def.value;
        }
        for (def of options.of_parser) {
            const idx = out.ensure_path_idx(def.path);
            out.nodes.slice_mut()[idx].of_parser = def;
        }
        for (path of options.user_defined) {
            const idx = out.ensure_path_idx(path);
            out.nodes.slice_mut()[idx].is_user_defined = true;
        }
        for (path of options.dropped_calls) {
            const idx = out.ensure_path_idx(path);
            out.nodes.slice_mut()[idx].ends_dropped_path = true;
        }
        for (entry of out.roots.slice()) {
            switch (entry.root) {
                .Global name => { out.root_filter |= root_filter_bit(name); },
                .ImportMeta => {},
            }
        }
        for (def of options.defines) {
            let names: []const Atom = [];
            switch (def.value) {
                .GlobalPath xs => { names = xs; },
                .Syntax xs => { names = xs; },
                else => continue,
            }
            if (names.len == 0) continue;
            out.names_in_place_bun_run.push(PathInPlace{ path: def.path, first_name: names[0], is_one_name: names.len == 1, is_in_bundle: false });
            out.names_in_place_bundle.push(PathInPlace{ path: def.path, first_name: names[0], is_one_name: names.len == 1, is_in_bundle: true });
        }
        return out;
    }

    fn add_node(*_): u32 {
        const node: u32 = _.nodes.len as u32;
        _.nodes.push(TrieNode{});
        return node;
    }

    fn ensure_root(*_, root_key: DefineRoot): u32 {
        if (node := find_node_root(_.roots.slice(), root_key)) return node;
        const node = _.add_node();
        _.roots.push(RootEdge{ root: root_key, node: node });
        return node;
    }

    fn ensure_child(*_, parent: u32, name: Atom): u32 {
        if (node := find_node_atom(_.nodes.slice()[parent as usize].edges.slice(), name)) return node;
        const node = _.add_node();
        _.nodes.slice_mut()[parent as usize].edges.push(AtomEdge{ name: name, node: node });
        return node;
    }

    fn ensure_path_idx(*_, path: DefinePath): usize {
        let node = _.ensure_root(path.root);
        for (member of path.members) { node = _.ensure_child(node, member); }
        return node as usize;
    }

    fn set_finding_only_import_sites(*_) { _.only_import_sites = true; }
    fn finds_only_import_sites(): bool { return _.only_import_sites; }
    fn set_runs_in_place(*_) { _.runs_in_place = true; }
    fn set_stored_by_mocks(*_, stored: StoredByMocks) { _.stored_by_mocks = stored; }

    fn names_in_place(): []const PathInPlace {
        return if (_.runs_in_place) _.names_in_place_bun_run.slice() else _.names_in_place_bundle.slice();
    }

    fn may_write_defined_paths(): bool {
        return _.names_in_place().len > 0 || _.root(DefineRoot{ Global: KNOWN_THIS }) != null;
    }

    fn is_this_defined(hir: HirView, bound: BoundView, root_state: PathState, start: ExprId): bool {
        let e = start;
        let state = root_state;
        while (true) {
            const parent: ExprId? = switch (bound.parent_of_expr(e)) { .Expr p => p, .Other => null };
            if (p := parent) {
                if (hir.skip_type_assertions(p) != p) { e = p; continue; }
            }
            if (val := _.value_of(state)) {
                return switch (val) {
                    .GlobalPath _ => true,
                    .Syntax _ => true,
                    else => !bound.is_assignment_target(e),
                };
            }
            const p = parent ?? return false;
            if ((p as usize) < hir.expr_kinds.len) {
                switch (hir.expr_kinds[p as usize]) {
                    .Call call => return state.is_dropped && hir.calls[call as usize].callee == e,
                    .Other => {},
                }
            }
            const mk = hir.member_key(p) ?? return false;
            let name: Atom = 0;
            switch (mk) { .Name n => { name = n; }, .Other => return false }
            state = _.child(state, name, LINK_FORM_DOT) ?? return false;
            e = p;
        }
    }

    /// Every top-level `this` at the start of a path that is replaced or dropped.
    fn list_defined_this(hir: HirView, bound: BoundView): VecBuf<ExprId> {
        let found = VecBuf<ExprId>{};
        const root_state = _.root(DefineRoot{ Global: KNOWN_THIS }) ?? return found;
        for (this_expr of hir.this_exprs) {
            if (!hir.is_replaced_by_parser(this_expr) && _.is_this_defined(hir, bound, root_state, this_expr)) {
                found.push(this_expr);
            }
        }
        return found;
    }

    fn is_empty(): bool { return _.roots.len == 0; }

    fn root(r: DefineRoot): PathState? {
        const passes = switch (r) {
            .Global name => (_.root_filter & root_filter_bit(name)) != 0,
            .ImportMeta => true,
        };
        if (!passes) return null;
        const node = find_node_root(_.roots.slice(), r) ?? return null;
        return PathState{
            node: node,
            is_dropped: _.nodes.slice()[node as usize].ends_dropped_path,
        };
    }

    fn child(state: PathState, name: Atom, form: LinkForm): PathState? {
        let node: u32? = null;
        if (parent := state.node) {
            node = find_node_atom(_.nodes.slice()[parent as usize].edges.slice(), name);
        }
        const has_optional_link = state.has_optional_link || form.is_in_optional_chain;
        const ends_with_index = form.is_index && !_.is_held_to_minified_syntax();
        let ends_dropped_path = false;
        if (n := node) { ends_dropped_path = _.nodes.slice()[n as usize].ends_dropped_path; }
        const is_dropped = (state.is_dropped && name != KNOWN_BIND) || ends_dropped_path;
        if (node == null && !is_dropped) return null;
        return PathState{
            node: node,
            has_optional_link: has_optional_link,
            ends_with_index: ends_with_index,
            is_dropped: is_dropped,
            has_dynamic_root: state.has_dynamic_root,
            is_left_by_parser: state.is_left_by_parser,
        };
    }

    fn value_of(state: PathState): DefineValue? {
        const node_id = state.node ?? return null;
        const node = _.nodes.slice()[node_id as usize];
        const value = node.value ?? return null;
        const is_there_in_every_run = switch (value) {
            .RuntimeValue _ => true, .RuntimeConstant _ => true, else => false,
        };
        let is_match = !state.has_optional_link && !state.ends_with_index;
        if (def := node.of_parser) {
            if (state.is_left_by_parser) { is_match = false; }
            else if (def.matches_every_form) { is_match = true; }
        }
        if (!is_match && !is_there_in_every_run) return null;
        if (is_there_in_every_run && state.has_dynamic_root) return null;
        switch (value) {
            .Constant c => switch (c) {
                .Number num => { if (state.has_dynamic_root && std.math.isNan(num)) return null; },
                else => {},
            },
            else => {},
        }
        return value;
    }

    fn is_user_defined(state: PathState): bool {
        if (n := state.node) return _.nodes.slice()[n as usize].is_user_defined;
        return false;
    }

    fn has_feature(flag: Atom): bool {
        for (f of _.features) { if (f == flag) return true; }
        return false;
    }

    fn is_features_unknown(): bool { return _.features_are_unknown; }
    fn is_held_to_minified_syntax(): bool { return _.minifies_syntax || _.runs_in_place; }
    fn preserves_unused_imports_flag(): bool { return _.preserves_unused_imports; }
    fn get_max_string_bytes(): usize { return _.max_string_bytes; }

    fn is_read_left_out_where_unused(path: []const []const u8): bool {
        if (cb := _.is_read_left_out_cb) return cb(path);
        return false;
    }

    fn constant_of_member(root_name: Atom, member: Atom): Constant? {
        const r = _.root(DefineRoot{ Global: root_name }) ?? return null;
        const ch = _.child(r, member, LINK_FORM_DOT) ?? return null;
        const val = _.value_of(ch) ?? return null;
        return switch (val) {
            .Constant c => c,
            .RuntimeConstant c => c,
            else => null,
        };
    }
}
