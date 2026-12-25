// Source: bun-v1.5.0 src/aot/load/disk_delegation.rs | Eco: decouple

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub struct ParseOptions { loader: u8 = 0, is_typescript: bool = false }
pub struct CachedConfig { raw: u64 = 0 }
pub struct SharedPaths { raw: u64 = 0 }
pub struct JsonValue { raw: u64 = 0 }
pub struct ThreadPoolHandle { raw: u64 = 0 }

pub type ParallelWorkFn = *const fn (*void, usize);
pub type InlineWorkFn = *const fn (*void);
pub type CachedConfigFn = *const fn (*void): CachedConfig;

fn is_host_path_prefix(path: []const u8): bool {
    return path.len >= 6 && path[1] == '$' && std.mem.startsWith(u8, path, "/$bun/");
}

pub fn HostServicesDelegation(comptime Disk: type): type {
    return struct {
        disk: *const Disk,

        fn realpath(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
            if (is_host_path_prefix(path)) {
                let copy = std.array_list.Managed(u8).init(allocator);
                errdefer copy.deinit();
                copy.appendSlice(path)?;
                return copy;
            }
            return _.disk.realpath(allocator, path);
        }

        fn list_dir(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(std.array_list.Managed(u8))! {
            let pair = _.disk.entries(allocator, path)?;
            let names = pair.files;
            errdefer {
                for (*item of names.items) item.deinit();
                names.deinit();
            }
            let dirs = pair.directories;
            defer dirs.deinit();
            for (*dir of dirs.items) {
                names.append(move dir.*)?;
            }
            return names;
        }

        fn origin(path: []const u8): usize { return _.disk.origin(path); }
        fn case_sensitivity(): CaseSensitivity { return _.disk.case_sensitivity(); }
        fn scripts_of_page(allocator: std.mem.Allocator, page: []const u8): std.array_list.Managed(std.array_list.Managed(u8))! {
            return _.disk.scripts_of_page(allocator, page);
        }
        fn parse(arena: *void, path: []const u8, text: []const u8, atoms: *void, options: ParseOptions): *void {
            return _.disk.parse(arena, path, text, atoms, options);
        }
        fn parse_top_level(arena: *void, path: []const u8, text: []const u8, atoms: *void, options: ParseOptions): *!? {
            return _.disk.parse_top_level(arena, path, text, atoms, options);
        }
        fn parse_package_json(arena: *void, text: []const u8): JsonValue? {
            return _.disk.parse_package_json(arena, text);
        }
        fn extended_config(path: []const u8): CachedConfig? {
            return _.disk.extended_config(path);
        }
        fn cache_extended_config(path: []const u8, ctx: *void, parsed: CachedConfigFn) {
            _.disk.cache_extended_config(path, ctx, parsed);
        }
        fn shared_paths(paths: SharedPaths): SharedPaths {
            return _.disk.shared_paths(paths);
        }
        fn parallel(count: usize, ctx: *void, work: ParallelWorkFn) {
            _.disk.parallel(count, ctx, work);
        }
        fn parallel_while(count: usize, work_ctx: *void, work: ParallelWorkFn, mw_ctx: *void, meanwhile: InlineWorkFn) {
            _.disk.parallel_while(count, work_ctx, work, mw_ctx, meanwhile);
        }
        fn run_regions_inline(ctx: *void, work: InlineWorkFn) {
            _.disk.run_regions_inline(ctx, work);
        }
        fn is_single_threaded(): bool { return _.disk.is_single_threaded(); }
        fn helpers_now(): usize? { return _.disk.helpers_now(); }
        fn with_helpers(helpers: usize, count: usize, ctx: *void, work: ParallelWorkFn) {
            _.disk.with_helpers(helpers, count, ctx, work);
        }
        fn loaded() { _.disk.loaded(); }
        fn threads(): usize { return _.disk.threads(); }
        fn io_pool(): (*const ThreadPoolHandle)? { return _.disk.io_pool(); }
    };
}

pub fn RuntimeConfigParsersDelegation(comptime Disk: type): type {
    return struct {
        disk: *const Disk,

        fn parse_runtime_package_json(arena: *void, text: []const u8): JsonValue? {
            return _.disk.parse_runtime_package_json(arena, text);
        }
        fn parse_runtime_tsconfig(arena: *void, text: []const u8): JsonValue? {
            return _.disk.parse_runtime_tsconfig(arena, text);
        }
    };
}
