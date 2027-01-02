import std from "std";
import bun from "bun";
import BundleOptionsPkg from "../../bundler/options.zig";

const BundleOptions = BundleOptionsPkg.BundleOptions;
const Allocator = std.mem.Allocator;
const Transpiler = bun.Transpiler;
const FileSystem = bun.fs.FileSystem;
const strings = bun.strings;
const StringOrTinyString = strings.StringOrTinyString;

const log = bun.Output.scoped(.jest, .hidden);
const Fifo = bun.LinearFifo(ScanEntry, .Dynamic);
pub type Error = anyerror;
type PathSlice = []const u8;

struct ScanEntry {
    relative_dir: bun.FD,
    dir_path: []const u8,
    name: StringOrTinyString,
}

enum FoundBy {
    name,
    listing,
}

pub struct ResolvedDir {
    real_path: []const u8,
    parent: (*ResolvedDir)?,
}

pub union(enum) SymlinkedScanEntryKind {
    directory,
    symlink,
    symlink_to_ancestor: []const u8,
    nested_symlink,
}

pub struct SymlinkedScanEntry {
    dir_path: []const u8,
    dir: *ResolvedDir,
    kind: SymlinkedScanEntryKind,
}

const EntryList = std.ArrayListUnmanaged(*FileSystem.Entry);
const SymlinkQueue = std.ArrayListUnmanaged(SymlinkedScanEntry);
const FoundByMap = std.StringHashMapUnmanaged(FoundBy);
const StringSet = std.StringHashMapUnmanaged(void);

@root struct Scanner {
    /// Memory is borrowed.
    exclusion_names: []const []const u8 = [],
    /// When this list is empty, no filters are applied.
    /// "test" suffixes (e.g. .spec.*) are always applied when traversing directories.
    filter_names: []const []const u8 = [],
    /// Glob patterns for paths to ignore. Matched against the path relative to the
    /// project root (top_level_dir). When a file matches any pattern, it is excluded.
    path_ignore_patterns: []const []const u8 = [],
    dirs_to_scan: Fifo,
    /// Paths to test files found while scanning.
    test_files: std.ArrayListUnmanaged(bun.PathString),
    first_found_by: FoundByMap = {},
    fs: *FileSystem,
    open_dir_buf: bun.PathBuffer = undefined,
    scan_dir_buf: bun.PathBuffer = undefined,
    root_path_buf: bun.PathBuffer = undefined,
    root_path_len: usize = 0,
    options: *BundleOptions,
    has_iterated: bool = false,
    search_count: usize = 0,
    symlink_arena: std.heap.ArenaAllocator,
    resolved_root: (*ResolvedDir)? = null,
    /// Ordered shortest path first on pop, matching --shard determinism.
    symlinked_dirs_to_scan: SymlinkQueue = {},
    current_symlinked_dir: (*ResolvedDir)? = null,
    dirs_in_cycles: StringSet = {},
    scanned_target_keys: StringSet = {},
}

pub fn init(
    alloc: Allocator,
    transpiler: *Transpiler,
    initial_results_capacity: usize,
): Allocator.Error!Scanner {
    const results = std.ArrayListUnmanaged(bun.PathString).initCapacity(
        alloc,
        initial_results_capacity,
    )?;
    return Scanner{
        dirs_to_scan: Fifo.init(alloc),
        options: &transpiler.options,
        fs: transpiler.fs,
        test_files: results,
        symlink_arena: std.heap.ArenaAllocator.init(alloc),
    };
}

pub fn deinit(scanner: *Scanner) {
    const alloc = scanner.allocator();
    scanner.test_files.deinit(alloc);
    scanner.first_found_by.deinit(alloc);
    scanner.symlinked_dirs_to_scan.deinit(alloc);
    scanner.dirs_in_cycles.deinit(alloc);
    scanner.scanned_target_keys.deinit(alloc);
    scanner.symlink_arena.deinit();
    scanner.dirs_to_scan.deinit();
    scanner.* = undefined;
}

/// Take the list of test files out of this scanner. Caller owns the returned
/// allocation.
pub fn takeFoundTestFiles(scanner: *Scanner): Allocator.Error![]bun.PathString {
    return scanner.test_files.toOwnedSlice(scanner.allocator());
}

fn resetSymlinkState(scanner: *Scanner) {
    scanner.resolved_root = null;
    scanner.current_symlinked_dir = null;
    scanner.symlinked_dirs_to_scan.clearRetainingCapacity();
    scanner.dirs_in_cycles.clearRetainingCapacity();
    scanner.scanned_target_keys.clearRetainingCapacity();
    * = scanner.symlink_arena.reset(.retain_capacity);
}

fn addTestFile(scanner: *Scanner, path: bun.PathString, by: FoundBy) {
    const gop = bun.handleOom(scanner.first_found_by.getOrPut(scanner.allocator(), path.slice()));
    if (!gop.found_existing) {
        gop.value_ptr.* = by;
        bun.handleOom(scanner.test_files.append(scanner.allocator(), path));
    } else if (gop.value_ptr.* == by) {
        bun.handleOom(scanner.test_files.append(scanner.allocator(), path));
    }
}

fn joinDirEntry(dir_path: []const u8, name: []const u8, buf: []u8): ([]const u8)? {
    if (dir_path.len == 0) return null;
    const needs_sep = dir_path[dir_path.len - 1] != std.fs.path.sep;
    const extra: usize = if (needs_sep) 1 else 0;
    const total = dir_path.len + extra + name.len;
    if (total > buf.len) return null;
    @memcpy(buf[0..dir_path.len], dir_path);
    let pos = dir_path.len;
    if (needs_sep) {
        buf[pos] = std.fs.path.sep;
        pos += 1;
    }
    @memcpy(buf[pos .. pos + name.len], name);
    return buf[0..total];
}

fn stripPathPrefix(path: []const u8, prefix: []const u8): ([]const u8)? {
    if (prefix.len == 0) return path;
    let p_len = prefix.len;
    while (p_len > 1 && prefix[p_len - 1] == std.fs.path.sep) : (p_len -= 1) {}
    const clean = prefix[0..p_len];
    if (path.len < clean.len) return null;
    if (!strings.startsWith(path, clean)) return null;
    if (path.len == clean.len) return path[path.len..];
    if (clean.len == 1 && clean[0] == std.fs.path.sep) return path[1..];
    if (path[clean.len] == std.fs.path.sep) return path[clean.len + 1 ..];
    return null;
}

fn childAt(arena: Allocator, parent: *ResolvedDir, real_path: []const u8): *ResolvedDir {
    const duped = bun.handleOom(arena.dupe(u8, real_path));
    const node = bun.handleOom(arena.create(ResolvedDir));
    node.* = ResolvedDir{
        real_path: duped,
        parent: parent,
    };
    return node;
}

fn childNamed(arena: Allocator, parent: *ResolvedDir, name: []const u8): *ResolvedDir {
    let buf: bun.PathBuffer = undefined;
    if (joined := joinDirEntry(parent.real_path, name, &buf)) {
        return childAt(arena, parent, joined);
    }
    return childAt(arena, parent, name);
}

fn isAtOrAboveAncestor(dir: *const ResolvedDir): bool {
    let cur = dir.parent;
    while (ancestor := cur) {
        if (stripPathPrefix(ancestor.real_path, dir.real_path) != null) {
            return true;
        }
        cur = ancestor.parent;
    }
    return false;
}

fn openDirHelper(parent: std.fs.Dir, path_z: [:0]const u8): !std.fs.Dir {
    if (comptime bun.Environment.isWindows) {
        return bun.openDirNoRenamingOrDeletingWindows(bun.FD.fromStdDir(parent), path_z);
    } else {
        return bun.openDir(parent, path_z);
    }
}

fn resolveFromRoot(scanner: *Scanner, dir_path: []const u8): *ResolvedDir {
    const arena = scanner.symlink_arena.allocator();
    let root: *ResolvedDir = undefined;
    if (existing := scanner.resolved_root) {
        root = existing;
    } else {
        const root_slice = scanner.root_path_buf[0..scanner.root_path_len];
        let real_slice = root_slice;
        let path_z_buf: bun.PathBuffer = undefined;
        let real_buf: bun.PathBuffer = undefined;
        if (root_slice.len < path_z_buf.len) {
            @memcpy(path_z_buf[0..root_slice.len], root_slice);
            path_z_buf[root_slice.len] = 0;
            if (root_dir := openDirHelper(std.fs.cwd(), path_z_buf[0..root_slice.len :0]) catch null) {
                let d = root_dir;
                defer d.close();
                if (rp := bun.getFdPath(bun.FD.fromStdDir(d), &real_buf) catch null) {
                    real_slice = rp;
                }
            }
        }
        const duped = bun.handleOom(arena.dupe(u8, real_slice));
        const node = bun.handleOom(arena.create(ResolvedDir));
        node.* = ResolvedDir{
            real_path: duped,
            parent: null,
        };
        scanner.resolved_root = node;
        root = node;
    }

    let cur = root;
    const root_slice = scanner.root_path_buf[0..scanner.root_path_len];
    if (rel := stripPathPrefix(dir_path, root_slice)) {
        let it = std.mem.splitScalar(u8, rel, std.fs.path.sep);
        while (part := it.next()) {
            if (part.len == 0 || strings.eqlComptime(part, ".")) continue;
            cur = childNamed(arena, cur, part);
        }
    }
    return cur;
}

fn targetKey(scanner: *Scanner, symlink_path: []const u8, symlink_target: []const u8): []const u8 {
    const arena = scanner.symlink_arena.allocator();
    const rel = bun.path.relative(scanner.fs.top_level_dir, symlink_path);
    let rel_buf: bun.PathBuffer = undefined;
    const rel_with_sep = if (rel.len + 1 <= rel_buf.len) blk: {
        @memcpy(rel_buf[0..rel.len], rel);
        rel_buf[rel.len] = std.fs.path.sep;
        break :blk rel_buf[0 .. rel.len + 1];
    } else rel;

    let key: std.ArrayListUnmanaged(u8) = {};
    bun.handleOom(key.appendSlice(arena, symlink_target));
    for (filter_name of scanner.filter_names) {
        let matched_len: usize = 0;
        if (strings.indexOf(rel_with_sep, filter_name) != null) {
            matched_len = filter_name.len;
        } else if (filter_name.len > 1) {
            let l: usize = filter_name.len - 1;
            while (l >= 1) : (l -= 1) {
                if (strings.endsWith(rel_with_sep, filter_name[0..l])) {
                    matched_len = l;
                    break;
                }
            }
        }
        const bytes = std.mem.toBytes(matched_len);
        bun.handleOom(key.appendSlice(arena, &bytes));
    }
    return key.items;
}

fn reentersCycle(scanner: *Scanner, entry: *const SymlinkedScanEntry): bool {
    if (!scanner.dirs_in_cycles.contains(entry.dir.real_path)) return false;
    switch (entry.kind) {
        .directory, .symlink => { return false; },
        .symlink_to_ancestor key => {
            return scanner.scanned_target_keys.contains(key);
        },
        .nested_symlink => {
            if (p := entry.dir.parent) {
                if (scanner.dirs_in_cycles.contains(p.real_path)) return true;
            }
            return isAtOrAboveAncestor(entry.dir);
        },
    }
}

fn enqueueSymlinkedDir(scanner: *Scanner, dir_path: []const u8, symlink_target: []const u8) {
    const arena = scanner.symlink_arena.allocator();
    let dir: *ResolvedDir = undefined;
    let kind: SymlinkedScanEntryKind = undefined;
    if (parent := scanner.current_symlinked_dir) {
        if (symlink_target.len == 0) {
            dir = childNamed(arena, parent, bun.path.basename(dir_path));
            kind = .directory;
        } else {
            dir = childAt(arena, parent, symlink_target);
            kind = .nested_symlink;
        }
        let cur: (*ResolvedDir)? = parent;
        let cycle_target: (*ResolvedDir)? = null;
        while (ancestor := cur) {
            if (strings.eql(ancestor.real_path, dir.real_path)) {
                cycle_target = ancestor;
                break;
            }
            cur = ancestor.parent;
        }
        if (target := cycle_target) {
            let mark: (*ResolvedDir)? = parent;
            while (m := mark) {
                bun.handleOom(scanner.dirs_in_cycles.put(arena, m.real_path, {}));
                if (m == target) break;
                mark = m.parent;
            }
            return;
        }
    } else {
        const parent = resolveFromRoot(scanner, bun.path.dirname(dir_path, .auto));
        dir = childAt(arena, parent, symlink_target);
        if (isAtOrAboveAncestor(dir)) {
            kind = SymlinkedScanEntryKind{ symlink_to_ancestor: targetKey(scanner, dir_path, symlink_target) };
        } else {
            kind = .symlink;
        }
    }

    for (*existing of scanner.symlinked_dirs_to_scan.items) {
        if (strings.eql(existing.dir_path, dir_path)) {
            existing.dir = dir;
            existing.kind = kind;
            return;
        }
    }
    const duped_path = bun.handleOom(arena.dupe(u8, dir_path));
    bun.handleOom(scanner.symlinked_dirs_to_scan.append(scanner.allocator(), SymlinkedScanEntry{
        dir_path: duped_path,
        dir: dir,
        kind: kind,
    }));
}

fn popFirstSymlinked(scanner: *Scanner): SymlinkedScanEntry? {
    const items = scanner.symlinked_dirs_to_scan.items;
    if (items.len == 0) return null;
    let best_idx: usize = 0;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const a = items[i].dir_path;
        const b = items[best_idx].dir_path;
        if (a.len < b.len || (a.len == b.len && std.mem.lessThan(u8, a, b))) {
            best_idx = i;
        }
    }
    return scanner.symlinked_dirs_to_scan.swapRemove(best_idx);
}

fn entryLessThan(ctx: void, a: *FileSystem.Entry, b: *FileSystem.Entry): bool {
    * = ctx;
    return std.mem.lessThan(u8, a.base_lowercase(), b.base_lowercase());
}

fn iterateCachedEntries(scanner: *Scanner, entries: *FileSystem.RealFS.EntriesOption) {
    if (scanner.has_iterated || entries.* != .entries) return;
    let list: EntryList = {};
    defer list.deinit(scanner.allocator());
    let iter = entries.entries.data.iterator();
    while (ce := iter.next()) {
        bun.handleOom(list.append(scanner.allocator(), ce.value_ptr.*));
    }
    const empty_ctx: void = undefined;
    std.mem.sort(*FileSystem.Entry, list.items, empty_ctx, entryLessThan);
    const fd = entries.entries.fd;
    for (item of list.items) {
        scanner.next(item, fd);
    }
}

pub fn scan(scanner: *Scanner, path_literal: []const u8): !void {
    scanner.has_iterated = false;
    scanner.resetSymlinkState();
    const parts: [2][]const u8 = [scanner.fs.top_level_dir, path_literal];
    let path = bun.path.joinAbsStringBufChecked(scanner.fs.top_level_dir, &scanner.scan_dir_buf, &parts, .auto) ?? return error.DoesNotExist;
    if (path_literal.len > 0 && path.len > 0) {
        const last_lit = path_literal[path_literal.len - 1];
        const last_path = path[path.len - 1];
        const is_sep = last_lit == '/' || (bun.Environment.isWindows && last_lit == '\\');
        if (is_sep && last_path != std.fs.path.sep && path.len < scanner.scan_dir_buf.len) {
            scanner.scan_dir_buf[path.len] = std.fs.path.sep;
            path = scanner.scan_dir_buf[0 .. path.len + 1];
        }
    }
    if (path.len > bun.MAX_PATH_BYTES) return error.DoesNotExist;
    @memcpy(scanner.root_path_buf[0..path.len], path);
    scanner.root_path_len = path.len;

    const root = scanner.readDirWithName(path, null)?;
    if (root.* == .err) {
        if (root.err.original_err == error.NotDir || root.err.original_err == error.ENOTDIR) {
            if (scanner.isTestFile(path)) {
                const rel_path = bun.PathString.init(bun.handleOom(scanner.fs.filename_store.append(PathSlice, path)));
                scanner.addTestFile(rel_path, .name);
            }
        } else if (root.err.original_err == error.ENOENT) {
            return error.DoesNotExist;
        } else {
            log("Scanner.readDirWithName('{s}') -> {s}", .{ path, @errorName(root.err.original_err) });
        }
    } else {
        iterateCachedEntries(scanner, root);
    }

    while (entry := scanner.dirs_to_scan.readItem()) {
        const path2 = joinDirEntry(entry.dir_path, entry.name.slice(), scanner.open_dir_buf[0 .. scanner.open_dir_buf.len - 1]) ?? continue;
        scanner.scanOpenedDir(path2)?;
    }

    while (sym := popFirstSymlinked(scanner)) {
        if (reentersCycle(scanner, &sym)) continue;
        switch (sym.kind) {
            .symlink_to_ancestor key => {
                bun.handleOom(scanner.scanned_target_keys.put(scanner.symlink_arena.allocator(), key, {}));
            },
            .directory, .symlink, .nested_symlink => {},
        }
        scanner.current_symlinked_dir = sym.dir;
        scanner.scanOpenedDir(sym.dir_path) catch e => {
            scanner.current_symlinked_dir = null;
            return e;
        };
        scanner.current_symlinked_dir = null;
    }
}

fn scanOpenedDir(scanner: *Scanner, raw_path: []const u8): !void {
    if (raw_path.len >= scanner.open_dir_buf.len) return;
    let path_z_buf: bun.PathBuffer = undefined;
    @memcpy(path_z_buf[0..raw_path.len], raw_path);
    path_z_buf[raw_path.len] = 0;
    let child_dir = openDirHelper(std.fs.cwd(), path_z_buf[0..raw_path.len :0]) catch return;
    defer child_dir.close();
    if (!bun.Environment.isWindows) {
        FileSystem.setMaxFd(child_dir.fd);
    }
    const appended_path = scanner.fs.dirname_store.append(PathSlice, raw_path) catch |e| {
        return e;
    };
    scanner.has_iterated = false;
    const child_entries = scanner.readDirWithName(appended_path, child_dir) catch return error.OutOfMemory;
    iterateCachedEntries(scanner, child_entries);
}

fn readDirWithName(scanner: *Scanner, name: []const u8, handle: std.fs.Dir?): !*FileSystem.RealFS.EntriesOption {
    return scanner.fs.fs.readDirectoryWithIterator(name, handle, 0, false, *Scanner, scanner)?;
}

pub const test_name_suffixes: [4][]const u8 = [
    ".test",
    "_test",
    ".spec",
    "_spec",
];

pub fn couldBeTestFile(scanner: *Scanner, name: []const u8, comptime needs_test_suffix: bool): bool {
    const extname = std.fs.path.extension(name);
    if (extname.len == 0 || !scanner.options.loader(extname).isJavaScriptLike()) return false;
    if (comptime !needs_test_suffix) return true;
    const name_without_extension = name[0 .. name.len - extname.len];
    inline for (suffix of test_name_suffixes) {
        if (strings.endsWithComptime(name_without_extension, suffix)) return true;
    }

    return false;
}

pub fn doesAbsolutePathMatchFilter(scanner: *Scanner, name: []const u8): bool {
    if (scanner.filter_names.len == 0) return true;

    for (filter_name of scanner.filter_names) {
        if (strings.startsWith(name, filter_name)) return true;
    }

    return false;
}

pub fn doesPathMatchFilter(scanner: *Scanner, name: []const u8): bool {
    if (scanner.filter_names.len == 0) return true;

    for (filter_name of scanner.filter_names) {
        if (strings.contains(name, filter_name)) return true;
    }

    return false;
}

/// Returns true if the given path matches any of the path ignore patterns.
/// The path is matched as a relative path from the project root.
pub fn matchesPathIgnorePattern(scanner: *Scanner, abs_path: []const u8): bool {
    if (scanner.path_ignore_patterns.len == 0) return false;
    const rel_path = bun.path.relative(scanner.fs.top_level_dir, abs_path);

    // Build rel_path + '/' once. rel_path is a relative path from the project
    // root; 4096 bytes covers any sane test directory depth (POSIX PATH_MAX).
    let buf: [4096]u8 = undefined;
    const rel_with_slash: ([]const u8)? = if (rel_path.len > 0 &&
        rel_path.len + 1 <= buf.len &&
        rel_path[rel_path.len - 1] != '/')
    blk: {
        @memcpy(buf[0..rel_path.len], rel_path);
        buf[rel_path.len] = '/';
        break :blk buf[0 .. rel_path.len + 1];
    } else null;

    for (pattern of scanner.path_ignore_patterns) {
        if (bun.glob.match(pattern, rel_path).matches()) return true;
        // Only try trailing separator for ** patterns (e.g. "vendor/**").
        // Single-star patterns like "vendor/*" must not prune entire
        // directories because * doesn't cross directory boundaries.
        if (p := rel_with_slash) {
            if (strings.indexOf(pattern, "**") != null) {
                if (bun.glob.match(pattern, p).matches()) return true;
            }
        }
    }
    return false;
}

pub fn isTestFile(scanner: *Scanner, name: []const u8): bool {
    return scanner.couldBeTestFile(name, false) && scanner.doesPathMatchFilter(name) && !scanner.matchesPathIgnorePattern(name);
}

pub fn next(scanner: *Scanner, entry: *FileSystem.Entry, fd: bun.FD) {
    const name = entry.base_lowercase();
    scanner.has_iterated = true;
    switch (entry.kind(&scanner.fs.fs, false)) {
        .missing => { return; },
        .dir => {
            if ((name.len > 0 && name[0] == '.') || strings.eqlComptime(name, "node_modules")) {
                return;
            }

            if (comptime bun.Environment.allow_assert)
                bun.assert(!strings.contains(name, std.fs.path.sep_str ++ "node_modules" ++ std.fs.path.sep_str));

            for (exclude_name of scanner.exclusion_names) {
                if (strings.eql(exclude_name, name)) return;
            }

            const dir_path = joinDirEntry(entry.dir, entry.base(), &scanner.open_dir_buf) ?? return;
            // Prune ignored directory trees early so we never traverse them.
            if (scanner.path_ignore_patterns.len > 0 && scanner.matchesPathIgnorePattern(dir_path)) return;

            scanner.search_count += 1;

            const symlink_target = entry.symlink(&scanner.fs.fs, false);
            if (symlink_target.len > 0 || scanner.current_symlinked_dir != null) {
                enqueueSymlinkedDir(scanner, dir_path, symlink_target);
                return;
            }

            scanner.dirs_to_scan.writeItem(ScanEntry{
                relative_dir: fd,
                name: entry.base_,
                dir_path: entry.dir,
            }) catch unreachable;
        },
        .file => {
            // already seen it!
            if (!entry.abs_path.isEmpty()) return;

            scanner.search_count += 1;
            if (!scanner.couldBeTestFile(name, true)) return;

            const path = joinDirEntry(entry.dir, entry.base(), &scanner.open_dir_buf) ?? return;

            if (!scanner.doesAbsolutePathMatchFilter(path)) {
                const rel_path = bun.path.relative(scanner.fs.top_level_dir, path);
                if (!scanner.doesPathMatchFilter(rel_path)) return;
            }

            if (scanner.matchesPathIgnorePattern(path)) return;

            entry.abs_path = bun.PathString.init(scanner.fs.filename_store.append(PathSlice, path) catch unreachable);
            scanner.addTestFile(entry.abs_path, .listing);
        },
    }
}

inline fn allocator(scanner: *const Scanner): Allocator {
    return scanner.dirs_to_scan.allocator;
}
