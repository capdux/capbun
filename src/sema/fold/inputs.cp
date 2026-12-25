// Source: bun-v1.5.0 src/sema/fold/inputs.rs | Eco: standalone
//! Constant-folding define inputs, parser define tables, trie nodes, and path states.

pub type Atom = u32;
pub type SymbolId = u32;
pub type Constant = u64;

pub struct DataValue { tag: u8 = 0 }

pub const IsReadLeftOutFn = *const fn ([]const []const u8) bool;
pub type IsReadLeftOutOpt = IsReadLeftOutFn?;

pub union(enum) DefineRoot {
    global: Atom,
    import_meta,
}

pub enum RuntimeValueKind: u8 {
    function,
    object,
    symbol,
}

pub union(enum) DefineValue {
    constant: Constant,
    global_path: []const Atom,
    /// `this` or `import.meta`, which nothing can be assigned to.
    syntax: []const Atom,
    data: *const DataValue!,
    runtime_value: RuntimeValueKind,
    runtime_constant: Constant,
}

pub struct DefinePath {
    root: DefineRoot,
    members: []const Atom = [],
}

pub struct Define {
    path: DefinePath,
    value: DefineValue,
}

/// The first name of a `GlobalPath` that starts at `import.meta`.
pub const NAME_OF_IMPORT_META: []const u8 = "import.meta";

/// A path of `FoldOptions::defines` that is in the table of Bun's parser too.
pub struct DefineOfParser {
    path: DefinePath,
    /// `a["b"]` and `a?.b` are replaced, not only `a.b`.
    matches_every_form: bool = false,
}

pub struct PathInPlace {
    path: DefinePath,
    first_name: Atom,
    is_one_name: bool = false,
    is_in_bundle: bool = false,
}

pub struct FoldOptions {
    defines: []const Define = [],
    of_parser: []const DefineOfParser = [],
    user_defined: []const DefinePath = [],
    dropped_calls: []const DefinePath = [],
    dropped_labels: []const Atom = [],
    features: []const Atom = [],
    features_are_unknown: bool = false,
    preserves_unused_imports: bool = false,
    minifies_syntax: bool = false,
    is_read_left_out_where_unused: IsReadLeftOutOpt = null,
    max_string_bytes: usize = 0,
    max_pattern_bytes: usize = 0,
}

pub union(enum) StoredByMocks {
    nothing,
    variables: []const SymbolId,
    every_export,
}

pub struct TrieEdge {
    atom: Atom,
    target: u32,
}

pub struct TrieRoot {
    root: DefineRoot,
    target: u32,
}

pub struct TrieNode {
    edges: []const TrieEdge = [],
    value: DefineValue? = null,
    of_parser: DefineOfParser? = null,
    is_user_defined: bool = false,
    ends_dropped_path: bool = false,
}

pub struct FoldInputs {
    nodes: []const TrieNode = [],
    roots: []const TrieRoot = [],
    root_filter: u64 = 0,
    names_in_place: []const PathInPlace = [],
    names_in_place_for_bun_run: []const PathInPlace = [],
    dropped_labels: []const Atom = [],
    features: []const Atom = [],
    features_are_unknown: bool = false,
    preserves_unused_imports: bool = false,
    minifies_syntax: bool = false,
    runs_in_place: bool = false,
    is_read_left_out_where_unused: IsReadLeftOutOpt = null,
    max_string_bytes: usize = 0,
    max_pattern_bytes: usize = 0,
    stored_by_mocks: StoredByMocks = .nothing,
    finds_only_import_sites: bool = false,
}

pub struct LinkForm {
    is_in_optional_chain: bool = false,
    is_index: bool = false,
}

pub const LINK_FORM_DOT: LinkForm = LinkForm{
    is_in_optional_chain: false,
    is_index: false,
};

pub struct PathState {
    node: u32? = null,
    has_optional_link: bool = false,
    ends_with_index: bool = false,
    is_dropped: bool = false,
    has_dynamic_root: bool = false,
    /// The parser would not replace it: its root is an import, or the parser wrote it.
    is_left_by_parser: bool = false,
}
