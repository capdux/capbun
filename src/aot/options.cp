// Source: bun-v1.5.0 src/aot/options.rs | Eco: decouple

import engine_shared from "./engine/shared.cp";
import module_keys from "./module_keys.cp";
import aot_opts from "../options_types/aot_options.cp";

pub const AotOptions = aot_opts.AotOptions;
pub const ExecutableIdentity = engine_shared.ExecutableIdentity;
pub const TargetImageForm = engine_shared.TargetImageForm;
pub const Loader = module_keys.Loader;
pub const DEFAULT_LOADERS = module_keys.DEFAULT_LOADERS;

pub enum ReactCompilerMode: u8 {
    Disabled,
    Enabled,
    All,
}

pub struct RemovableOptions {
    ignores_pure_annotations: bool = false,
    jsx_has_side_effects: bool = false,
    has_no_bundle: bool = false,
    is_told_to_minify_syntax: bool = false,
    keeps_names: bool = false,

    fn minifiesSyntax(): bool {
        return _.has_no_bundle || _.is_told_to_minify_syntax;
    }

    /// Whether a bundle of the program leaves out the name of a function or class expression that nothing reads.
    fn leavesOutUnreadNames(): bool {
        return _.is_told_to_minify_syntax && !_.has_no_bundle && !_.keeps_names;
    }
}

pub struct PathFilter {
    func: *const fn ([]const u8): bool,

    fn matches(path: []const u8): bool {
        return _.func(path);
    }
}

pub struct TestRunOptions {
    has_globals_of_vitest: bool = false,
    entry_point_imports_vitest: bool = false,
}

pub struct EntryText {
    name: std.array_list.Managed(u8),
    contents: std.array_list.Managed(u8),
    loader: Loader,

    ~init() {
        _.name.deinit();
        _.contents.deinit();
    }
}

pub struct LoaderEntry {
    extension: std.array_list.Managed(u8),
    loader: Loader,

    ~init() { _.extension.deinit(); }
}

pub struct BytePair {
    first: std.array_list.Managed(u8),
    second: std.array_list.Managed(u8),

    ~init() {
        _.first.deinit();
        _.second.deinit();
    }
}

pub struct Externals {
    are_all_packages: bool,
    packages: std.array_list.Managed(std.array_list.Managed(u8)),
    paths: std.array_list.Managed(std.array_list.Managed(u8)),
    patterns: std.array_list.Managed(BytePair),

    static fn init(allocator: std.mem.Allocator): Externals {
        return Externals{
            are_all_packages: false,
            packages: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            patterns: std.array_list.Managed(BytePair).init(allocator),
        };
    }

    ~init() {
        for (*p of _.packages.items) p.deinit();
        _.packages.deinit();
        for (*p of _.paths.items) p.deinit();
        _.paths.deinit();
        for (*pat of _.patterns.items) pat.~init();
        _.patterns.deinit();
    }

    fn isEmpty(): bool {
        return !_.are_all_packages
            && _.packages.items.len == 0
            && _.paths.items.len == 0
            && _.patterns.items.len == 0;
    }
}

pub struct LoadOptions {
    project_root: std.array_list.Managed(u8),
    loaders: std.array_list.Managed(LoaderEntry),
    externals: Externals,
    react_compiler: ReactCompilerMode,
    react_compiler_filter: PathFilter?,
    in_memory_files: std.array_list.Managed(BytePair),
    in_memory_file_keys: std.array_list.Managed(BytePair),
    entry_texts: std.array_list.Managed(EntryText),
    omits_builtin_modules: bool,
    test_run: TestRunOptions?,
    replaced_builtins: std.array_list.Managed(u32),
    test_files: std.array_list.Managed(std.array_list.Managed(u8)),
    paths_of_preloads: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator, project_root: []const u8): LoadOptions! {
        let root_buf = std.array_list.Managed(u8).init(allocator);
        root_buf.appendSlice(project_root)?;
        let loaders = defaultLoaders(allocator)?;
        return LoadOptions{
            project_root: move root_buf,
            loaders: move loaders,
            externals: Externals.init(allocator),
            react_compiler: .Disabled,
            react_compiler_filter: null,
            in_memory_files: std.array_list.Managed(BytePair).init(allocator),
            in_memory_file_keys: std.array_list.Managed(BytePair).init(allocator),
            entry_texts: std.array_list.Managed(EntryText).init(allocator),
            omits_builtin_modules: false,
            test_run: null,
            replaced_builtins: std.array_list.Managed(u32).init(allocator),
            test_files: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            paths_of_preloads: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        _.project_root.deinit();
        for (*l of _.loaders.items) l.~init();
        _.loaders.deinit();
        _.externals.~init();
        for (*f of _.in_memory_files.items) f.~init();
        _.in_memory_files.deinit();
        for (*k of _.in_memory_file_keys.items) k.~init();
        _.in_memory_file_keys.deinit();
        for (*e of _.entry_texts.items) e.~init();
        _.entry_texts.deinit();
        _.replaced_builtins.deinit();
        for (*tf of _.test_files.items) tf.deinit();
        _.test_files.deinit();
        for (*pp of _.paths_of_preloads.items) pp.deinit();
        _.paths_of_preloads.deinit();
    }

    fn runsTests(): bool {
        return _.test_run != null;
    }
}

pub struct PathOptions {
    module_prefix: std.array_list.Managed(u8),
    root_directory: std.array_list.Managed(u8),
    entry_point_names: std.array_list.Managed(std.array_list.Managed(u8)),
    entry_point_file_names: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator, prefix: []const u8, root_dir: []const u8): PathOptions! {
        let p = std.array_list.Managed(u8).init(allocator);
        p.appendSlice(prefix)?;
        let r = std.array_list.Managed(u8).init(allocator);
        r.appendSlice(root_dir)?;
        return PathOptions{
            module_prefix: move p,
            root_directory: move r,
            entry_point_names: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            entry_point_file_names: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        _.module_prefix.deinit();
        _.root_directory.deinit();
        for (*n of _.entry_point_names.items) n.deinit();
        _.entry_point_names.deinit();
        for (*fn_item of _.entry_point_file_names.items) fn_item.deinit();
        _.entry_point_file_names.deinit();
    }
}

pub struct Options {
    aot: *const AotOptions!,
    executable_identity: ExecutableIdentity,
    image_form: TargetImageForm?,
    entry_points: std.array_list.Managed(std.array_list.Managed(u8)),
    load: LoadOptions,
    paths: PathOptions,
    removable: RemovableOptions,
    lists_modules: bool,
    minifies_identifiers: bool,
    minifies_whitespace: bool,

    ~init() {
        for (*ep of _.entry_points.items) ep.deinit();
        _.entry_points.deinit();
        _.load.~init();
        _.paths.~init();
    }

    fn canLoadCodeAtRunTime(): bool {
        return unsafe { _.aot.admits_inspector } || !_.load.externals.isEmpty();
    }

    fn readsBackWhatItWrites(): bool {
        const count = unsafe { _.aot.option_words.len_val };
        if (count == 0) return false;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const word = unsafe { _.aot.option_words.ptr.?[i].asSlice() };
            if (std.mem.eql(u8, word, "check=Validate")) return true;
        }
        return false;
    }

    fn codeFromDiskNamesFiles(): bool {
        return unsafe { _.aot.loads_code_from_disk && !_.aot.isolates_code_from_disk };
    }

    fn threadCount(): usize {
        return threadCountOf(_.aot);
    }

    fn debugAssertValid() {
        std.debug.assert(_.entry_points.items.len > 0);
        std.debug.assert(_.paths.entry_point_names.items.len == _.entry_points.items.len);
        const isolates = unsafe { _.aot.isolates_code_from_disk };
        const loads = unsafe { _.aot.loads_code_from_disk };
        const in_place = unsafe { _.aot.runs_in_place };
        std.debug.assert(!isolates || (loads && !in_place && !_.load.runsTests()));
        std.debug.assert(isStrictlyAscendingLoaders(_.load.loaders.items));
        for (entry of _.load.loaders.items) {
            std.debug.assert(std.mem.startsWith(u8, entry.extension.items, "."));
        }
        std.debug.assert(isStrictlyAscendingPairFirst(_.load.in_memory_files.items));
        std.debug.assert(isStrictlyAscendingByteLists(_.load.externals.packages.items));
        std.debug.assert(isStrictlyAscendingByteLists(_.load.externals.paths.items));
        std.debug.assert(isStrictlyAscendingPairs(_.load.externals.patterns.items));
        std.debug.assert(isStrictlyAscendingU32(_.load.replaced_builtins.items));
    }
}

pub fn defaultLoaders(allocator: std.mem.Allocator): std.array_list.Managed(LoaderEntry)! {
    let out = std.array_list.Managed(LoaderEntry).init(allocator);
    for (entry of DEFAULT_LOADERS) {
        let ext = std.array_list.Managed(u8).init(allocator);
        ext.appendSlice(entry.extension)?;
        out.append(LoaderEntry{ extension: move ext, loader: entry.loader })?;
    }
    return move out;
}

pub fn defaultLoader(extension: []const u8): Loader? {
    for (entry of DEFAULT_LOADERS) {
        if (std.mem.eql(u8, entry.extension, extension)) return entry.loader;
    }
    return null;
}

pub fn defaultThreadCount(processors: usize, memory: usize): usize {
    const THREADS_WHATEVER_THE_MEMORY: usize = 16;
    const MEMORY_PER_THREAD: usize = 256 << 20;
    const fit_into_memory = @max(memory / MEMORY_PER_THREAD, THREADS_WHATEVER_THE_MEMORY);
    return @min(processors, fit_into_memory);
}

pub fn threadCountOf(options: *const AotOptions!): usize {
    const tc = unsafe { options.thread_count };
    if (t := tc) {
        if (t > 0) return usize(t);
    }
    const cpus = std.Thread.getCpuCount() catch 1;
    const default_mem: usize = 16 * (1 << 30);
    const count = defaultThreadCount(cpus, default_mem);
    return if (count == 0) 1 else count;
}

pub fn isStrictlyAscendingLoaders(items: []const LoaderEntry): bool {
    if (items.len < 2) return true;
    for (i of 1..items.len) {
        if (std.mem.order(u8, items[i - 1].extension.items, items[i].extension.items) != .lt) {
            return false;
        }
    }
    return true;
}

pub fn isStrictlyAscendingByteLists(items: []const std.array_list.Managed(u8)): bool {
    if (items.len < 2) return true;
    for (i of 1..items.len) {
        if (std.mem.order(u8, items[i - 1].items, items[i].items) != .lt) {
            return false;
        }
    }
    return true;
}

pub fn isStrictlyAscendingPairFirst(items: []const BytePair): bool {
    if (items.len < 2) return true;
    for (i of 1..items.len) {
        if (std.mem.order(u8, items[i - 1].first.items, items[i].first.items) != .lt) {
            return false;
        }
    }
    return true;
}

pub fn isStrictlyAscendingPairs(items: []const BytePair): bool {
    if (items.len < 2) return true;
    for (i of 1..items.len) {
        const first_ord = std.mem.order(u8, items[i - 1].first.items, items[i].first.items);
        if (first_ord == .gt) return false;
        if (first_ord == .eq) {
            if (std.mem.order(u8, items[i - 1].second.items, items[i].second.items) != .lt) {
                return false;
            }
        }
    }
    return true;
}

pub fn isStrictlyAscendingU32(items: []const u32): bool {
    if (items.len < 2) return true;
    for (i of 1..items.len) {
        if (items[i - 1] >= items[i]) return false;
    }
    return true;
}

pub fn verifyOptionsInvariants(): bool {
    const gb: usize = 1 << 30;
    if (defaultThreadCount(4, 64 * gb) != 4) return false;
    if (defaultThreadCount(16, gb) != 16) return false;
    if (defaultThreadCount(64, 2 * gb) != 16) return false;
    if (defaultThreadCount(64, 8 * gb) != 32) return false;
    if (defaultThreadCount(64, 16 * gb) != 64) return false;
    if (defaultThreadCount(32, 64 * gb) != 32) return false;
    if (defaultLoader(".js") != .Jsx) return false;
    if (defaultLoader(".xml") != null) return false;
    const asc: [3]u32 = [1, 2, 3];
    const dup: [3]u32 = [1, 2, 2];
    const desc: [2]u32 = [2, 1];
    if (!isStrictlyAscendingU32(&asc)) return false;
    if (isStrictlyAscendingU32(&dup)) return false;
    if (isStrictlyAscendingU32(&desc)) return false;
    return verifyRemovableOptions() && verifyDefaultLoadersAscending();
}

pub fn verifyRemovableOptions(): bool {
    const plain = RemovableOptions{};
    if (plain.minifiesSyntax()) return false;
    if (plain.leavesOutUnreadNames()) return false;

    const minified = RemovableOptions{ is_told_to_minify_syntax: true };
    if (!minified.minifiesSyntax()) return false;
    if (!minified.leavesOutUnreadNames()) return false;

    const kept = RemovableOptions{ is_told_to_minify_syntax: true, keeps_names: true };
    if (kept.leavesOutUnreadNames()) return false;

    const no_bundle = RemovableOptions{ has_no_bundle: true, is_told_to_minify_syntax: true };
    if (!no_bundle.minifiesSyntax()) return false;
    if (no_bundle.leavesOutUnreadNames()) return false;
    return true;
}

pub fn verifyDefaultLoadersAscending(): bool {
    if (DEFAULT_LOADERS.len < 2) return true;
    for (i of 1..DEFAULT_LOADERS.len) {
        if (std.mem.order(u8, DEFAULT_LOADERS[i - 1].extension, DEFAULT_LOADERS[i].extension) != .lt) {
            return false;
        }
    }
    return true;
}
