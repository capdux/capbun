// Source: bun-v1.5.0 src/sema/resolve/code/options.rs | Eco: standalone
//! Module resolution options, export condition matching, and extension search orders for `bun run`.

pub const AOT_CONDITION: []const u8 = "aot";

pub enum CodeImportKind: u8 {
    EntryPoint,
    Import,
    Require,
}

pub enum JsxMode: u8 {
    None,
    Preserve,
    React,
    ReactNative,
    ReactJsx,
    ReactJsxDev,
}

pub struct JsxSettings {
    mode: JsxMode = .None,
    import_source: []const u8 = "",
    factory: []const u8 = "",
    fragment_factory: []const u8 = "",
}

pub struct JsxStated {
    mode: bool = false,
    import_source: bool = false,
    factory: bool = false,
    fragment_factory: bool = false,
}

pub struct TranspileOptions {
    experimental_decorators: bool = false,
    emit_decorator_metadata: bool = false,
    jsx: JsxMode = .None,
    jsx_import_source: []const u8 = "",
    jsx_runtime: []const u8 = "",
    jsx_factory: []const u8 = "",
    jsx_fragment_factory: []const u8 = "",
    react_namespace: []const u8 = "",

    fn transpile_as(*_, other: TranspileOptions) {
        _.experimental_decorators = other.experimental_decorators;
        _.emit_decorator_metadata = other.emit_decorator_metadata;
        _.jsx = other.jsx;
        _.jsx_import_source = other.jsx_import_source;
        _.jsx_runtime = other.jsx_runtime;
        _.jsx_factory = other.jsx_factory;
        _.jsx_fragment_factory = other.jsx_fragment_factory;
        _.react_namespace = other.react_namespace;
    }
}

pub type StrSlice = []const u8;

pub struct StrList {
    ptr: ([*]StrSlice!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn from_static(items: []const []const u8): StrList {
        let list = StrList{};
        for (it of items) list.push(it);
        return list;
    }

    fn slice(): []const []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0][]const u8 = undefined;
        return empty[0..0];
    }

    fn contains(target: []const u8): bool {
        for (it of _.slice()) {
            if (std.mem.eql(u8, it, target)) return true;
        }
        return false;
    }

    fn push(*_, item: []const u8) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(StrSlice, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; }
        }
        _.len_val += 1;
    }

    fn push_unique(*_, item: []const u8) {
        if (!_.contains(item)) _.push(item);
    }

    fn remove(*_, target: []const u8) {
        let write_idx: usize = 0;
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            unsafe {
                if (_.ptr != null) {
                    let p = _.ptr.?;
                    if (!std.mem.eql(u8, p[i], target)) {
                        p[write_idx] = p[i];
                        write_idx += 1;
                    }
                }
            }
        }
        _.len_val = write_idx;
    }

    ~init() {
        unsafe {
            if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]);
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

const DEFAULT_CONDITIONS: [4][]const u8 = [ "bun", "node", "module-sync", "node-addons" ];
const IMPORT_EXTS: [9][]const u8 = [ ".tsx", ".jsx", ".mts", ".ts", ".mjs", ".js", ".cts", ".cjs", ".json" ];
const REQUIRE_EXTS: [10][]const u8 = [ ".tsx", ".ts", ".jsx", ".cts", ".cjs", ".js", ".mjs", ".mts", ".json", ".node" ];
const NM_IMPORT_EXTS: [9][]const u8 = [ ".mjs", ".jsx", ".mts", ".js", ".cjs", ".tsx", ".ts", ".cts", ".json" ];
const NM_REQUIRE_EXTS: [10][]const u8 = [ ".jsx", ".cjs", ".js", ".mjs", ".mts", ".tsx", ".ts", ".cts", ".json", ".node" ];

pub struct ExtensionOrders {
    @"import": StrList = StrList{},
    require: StrList = StrList{},
    node_modules_import: StrList = StrList{},
    node_modules_require: StrList = StrList{},

    static fn bun_run(): ExtensionOrders {
        return ExtensionOrders{
            @"import": StrList.from_static(IMPORT_EXTS[0..]),
            require: StrList.from_static(REQUIRE_EXTS[0..]),
            node_modules_import: StrList.from_static(NM_IMPORT_EXTS[0..]),
            node_modules_require: StrList.from_static(NM_REQUIRE_EXTS[0..]),
        };
    }

    fn for_kind(kind: CodeImportKind, is_in_node_modules: bool): []const []const u8 {
        return match (kind) {
            .EntryPoint, .Import => if (is_in_node_modules) _.node_modules_import.slice() else _.@"import".slice(),
            .Require => if (is_in_node_modules) _.node_modules_require.slice() else _.require.slice(),
        };
    }

    ~init() {
        _.@"import".~init();
        _.require.~init();
        _.node_modules_import.~init();
        _.node_modules_require.~init();
    }
}

pub struct CodeOptions {
    working_directory: []const u8 = "",
    conditions: StrList = StrList{},
    custom_conditions: StrList = StrList{},
    prefers_module_field: bool = false,
    extension_orders: ExtensionOrders = ExtensionOrders{},
    preserves_symlinks: bool = false,
    node_paths: StrList = StrList{},
    tsconfig_override: ([]const u8)? = null,
    transpiles_by_working_directory: bool = false,
    allows_es_module_mark: bool = false,
    jsx: JsxSettings = JsxSettings{},
    jsx_stated: JsxStated = JsxStated{},
    forced_jsx_development: bool? = null,
    mocks_any_file: bool = false,
    follows_paths_to_functions_of_other_files: bool = false,
    builds_executable: bool = false,
    entry_points_that_run_first: StrList = StrList{},
    ignores_declared_side_effects: bool = false,
    looks_for_type_errors: bool = false,
    checks_dependency_sources: bool = false,

    static fn bun_run(working_directory: []const u8): CodeOptions {
        let opts = CodeOptions{
            working_directory: working_directory,
            conditions: StrList.from_static(DEFAULT_CONDITIONS[0..]),
            extension_orders: ExtensionOrders.bun_run(),
        };
        opts.add_custom_condition(AOT_CONDITION);
        return opts;
    }

    fn remove_condition(*_, condition: []const u8) {
        _.conditions.remove(condition);
        _.custom_conditions.remove(condition);
    }

    fn add_custom_condition(*_, condition: []const u8) {
        _.conditions.push_unique(condition);
        _.custom_conditions.push_unique(condition);
    }

    fn matches_condition(condition: []const u8, kind: CodeImportKind): bool {
        const kind_cond: []const u8 = match (kind) {
            .EntryPoint, .Import => "import",
            .Require => "require",
        };
        return std.mem.eql(u8, condition, "default") ||
            std.mem.eql(u8, condition, kind_cond) ||
            _.conditions.contains(condition);
    }

    ~init() {
        _.conditions.~init();
        _.custom_conditions.~init();
        _.extension_orders.~init();
        _.node_paths.~init();
        _.entry_points_that_run_first.~init();
    }
}
