// @link "../deps/libarchive.a"

import std from "std";
import bun from "bun";
import lib from "../libarchive_sys/bindings.zig";
import beneath from "../sys/beneath.cp";

const Archive = lib.Archive;
const Environment = bun.Environment;
const FileDescriptorType = bun.FD;
const MutableString = bun.MutableString;
const Output = bun.Output;
const c = bun.c;
const default_allocator = bun.default_allocator;
const strings = bun.strings;

pub enum Seek: c_int {
    set = std.posix.SEEK_SET,
    current = std.posix.SEEK_CUR,
    end = std.posix.SEEK_END,
}

struct DeinitGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

struct CloseGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            p.close();
        }
    }
}

struct PathBufferPoolGuard {
    ptr: (*(*bun.PathBuffer)?)? = null,
    ~init() {
        if (p := _.ptr) {
            if (join_buf := unsafe { p.* }) {
                bun.path_buffer_pool.put(join_buf);
            }
        }
    }
}

export struct BufferReadStream {
    pub const Stream = BufferReadStream;

    buf: []const u8,
    pos: usize = 0,
    block_size: usize = 16384,
    archive: *Archive!,
    reading: bool = false,
    closed: bool = false,

    pub fn init(*_, buf: []const u8) {
        unsafe {
            _.* = BufferReadStream{
                buf: buf,
                pos: 0,
                archive: Archive.readNew(),
                reading: false,
                closed: false,
            };
        }
    }

    pub fn deinit(*_) {
        if (!_.closed) {
            * = _.archive.readClose();
            _.closed = true;
        }
        * = _.archive.readFree();
    }

    pub fn openRead(*_): lib.ArchiveResult {
        * = _.archive.readSupportFormatTar();
        * = _.archive.readSupportFormatGnutar();
        * = _.archive.readSupportFormatZip();
        * = _.archive.readSupportFilterGzip();

        // Ignore zeroed blocks in the archive, which occurs when multiple tar archives
        // have been concatenated together.
        * = _.archive.readSetOptions("read_concatenated_archives,hdrcharset=UTF-8");

        const rc = _.archive.readOpenMemory(_.buf);
        _.reading = @intFromEnum(rc) > -1;
        return rc;
    }

    pub inline fn bufLeft(): []const u8 {
        return _.buf[_.pos..];
    }

    pub static inline fn fromCtx(ctx: *!): *BufferReadStream! {
        unsafe {
            return ctx as *BufferReadStream!;
        }
    }

    @c pub static fn archive_close_callback(_: *Archive!, _: *!): c_int {
        return 0;
    }

    @c pub static fn archive_read_callback(
        _: *Archive!,
        ctx_: *!,
        buffer: [*c]*const !,
    ): lib.la_ssize_t {
        let stream = BufferReadStream.fromCtx(ctx_);
        const remaining = stream.bufLeft();
        if (remaining.len == 0) return 0;

        const diff = @min(remaining.len, stream.block_size);
        unsafe {
            buffer.* = remaining[0..diff].ptr;
        }
        stream.pos += diff;
        return @as(lib.la_ssize_t, isize(diff));
    }

    @c pub static fn archive_skip_callback(
        _: *Archive!,
        ctx_: *!,
        offset: lib.la_int64_t,
    ): lib.la_int64_t {
        let stream = BufferReadStream.fromCtx(ctx_);

        const buflen = isize(stream.buf.len);
        const pos = isize(stream.pos);

        const proposed = pos + isize(offset);
        const new_pos = @min(@max(proposed, 0), buflen - 1);
        stream.pos = usize(new_pos);
        return @as(lib.la_int64_t, new_pos - pos);
    }

    @c pub static fn archive_seek_callback(
        _: *Archive!,
        ctx_: *!,
        offset: lib.la_int64_t,
        whence: c_int,
    ): lib.la_int64_t {
        let stream = BufferReadStream.fromCtx(ctx_);

        const buflen = isize(stream.buf.len);
        const pos = isize(stream.pos);
        const off = isize(offset);

        switch (@as(Seek, @enumFromInt(whence))) {
            Seek.current => {
                const new_pos = @max(@min(pos + off, buflen - 1), 0);
                stream.pos = usize(new_pos);
                return @as(lib.la_int64_t, new_pos);
            },
            Seek.end => {
                const new_pos = @max(@min(buflen - off, buflen), 0);
                stream.pos = usize(new_pos);
                return @as(lib.la_int64_t, new_pos);
            },
            Seek.set => {
                const new_pos = @max(@min(off, buflen - 1), 0);
                stream.pos = usize(new_pos);
                return @as(lib.la_int64_t, new_pos);
            },
        }
    }
}

fn isPosixSeparator(comptime T: type, ch: T): bool {
    return ch == '/';
}

/// Validates that a symlink target doesn't escape the extraction directory.
/// Returns true if the symlink is safe (target stays within extraction dir),
/// false if it would escape (e.g., via ../ traversal or absolute path).
fn isSymlinkTargetSafe(symlink_path: []const u8, link_target: [:0]const u8, symlink_join_buf: *((*bun.PathBuffer)?)): bool {
    if (link_target.len == 0 || link_target[0] == '/') {
        return false;
    }

    const link_target_slice = std.mem.sliceTo(link_target, 0);
    // Reject any `..` component that follows a named component: lexically `a/..`
    // collapses to `.`, but if `a` is itself a symlink from the same archive the
    // kernel resolves `a` before applying `..` and climbs out of the package.
    let seen_named_component = false;
    let target_it = std.mem.splitScalar(u8, link_target_slice, '/');
    while (comp := target_it.next()) {
        if (comp.len == 0 || strings.eqlComptime(comp, ".")) continue;
        if (strings.eqlComptime(comp, "..")) {
            if (seen_named_component) return false;
        } else {
            seen_named_component = true;
        }
    }

    const symlink_dir = std.fs.path.dirname(symlink_path) ?? "";

    let join_buf: *bun.PathBuffer = undefined;
    unsafe {
        if (existing := symlink_join_buf.*) {
            join_buf = existing;
        } else {
            const b = bun.path_buffer_pool.get();
            symlink_join_buf.* = b;
            join_buf = b;
        }
    }

    // Normalize symlink_dir/link_target as a relative path. An absolute fake
    // root cannot be used here: POSIX normalization clamps excess `..` at `/`,
    // so a target like `../../../packages/x` would normalize back under any
    // fake root that happens to match a real ancestor directory name.
    if (symlink_dir.len + 1 + link_target_slice.len >= join_buf.len) {
        return false;
    }
    let written: usize = 0;
    if (symlink_dir.len > 0) {
        @memcpy(join_buf[0..symlink_dir.len], symlink_dir);
        written = symlink_dir.len;
        join_buf[written] = '/';
        written += 1;
    }
    @memcpy(join_buf[written .. written + link_target_slice.len], link_target_slice);
    written += link_target_slice.len;

    let norm_buf_opt: (*bun.PathBuffer)? = bun.path_buffer_pool.get();
    const _norm_guard = PathBufferPoolGuard{ ptr: &norm_buf_opt };
    const norm_buf = norm_buf_opt.?;
    const resolved = bun.path.normalizeStringGenericT(
        u8,
        join_buf[0..written],
        norm_buf,
        true,
        '/',
        isPosixSeparator,
        false,
    );

    return !(strings.eqlComptime(resolved, "..") || strings.hasPrefixComptime(resolved, "../"));
}

export struct ArchiverU64Context {
    pub fn hash(*_, k: u64): u32 {
        const self_ref = _;
        * = self_ref;
        return u32(@truncate(k));
    }
    pub fn eql(*_, a: u64, b: u64, b_index: usize): bool {
        const self_ref = _;
        * = self_ref;
        * = b_index;
        return a == b;
    }
}

export struct ArchiverPlucker {
    contents: MutableString,
    filename_hash: u64 = 0,
    found: bool = false,
    fd: FileDescriptorType,

    pub static fn init(filepath: bun.OSPathSlice, estimated_size: usize, allocator: std.mem.Allocator): ArchiverPlucker! {
        return ArchiverPlucker{
            contents: MutableString.init(allocator, estimated_size)?,
            filename_hash: bun.hash(std.mem.sliceAsBytes(filepath)),
            fd: .invalid,
            found: false,
        };
    }
}

let EMPTY_PLUCKERS: [0]ArchiverPlucker = undefined;
const EMPTY_PLUCKERS_SLICE: []ArchiverPlucker = EMPTY_PLUCKERS[0..0];

export struct ArchiverContext {
    pluckers: []ArchiverPlucker = EMPTY_PLUCKERS_SLICE,
    overwrite_list: bun.StringArrayHashMap(void),
    all_files: std.ArrayHashMap(u64, [*c]u8, ArchiverU64Context, false),
    has_dot_gitignore: bool = false,
    has_gitignore: bool = false,
    has_npmignore: bool = false,

    pub const EntryMap = std.ArrayHashMap(u64, [*c]u8, ArchiverU64Context, false);
    pub const U64Context = ArchiverU64Context;
}

const NPM_MAX_DEPTH: usize = 1024;

fn isAnySepOS(ch: bun.OSPathChar): bool {
    return ch == '/' || ch == '\\';
}

fn isPlatformSepOS(ch: bun.OSPathChar): bool {
    if (comptime Environment.isWindows) {
        return ch == '/' || ch == '\\';
    }
    return ch == '/';
}

fn isAsciiAlphaOS(ch: bun.OSPathChar): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

fn npmShareLenOS(p: []const bun.OSPathChar): usize {
    const server = p[2..];
    let server_len: usize = 0;
    while (server_len < server.len && !isAnySepOS(server[server_len])) : (server_len += 1) {}
    if (server_len == 0 || server_len >= server.len) return 1;
    let share_start: usize = 2 + server_len;
    while (share_start < p.len && isAnySepOS(p[share_start])) : (share_start += 1) {}
    if (share_start >= p.len) return 1;
    let share_end: usize = share_start;
    while (share_end < p.len && !isAnySepOS(p[share_end])) : (share_end += 1) {}
    if (share_end < p.len) share_end += 1;
    return share_end;
}

fn npmRootLenOS(p: []const bun.OSPathChar): usize {
    if (p.len >= 4 && isPlatformSepOS(p[0]) && isPlatformSepOS(p[1]) && p[2] == '?' && isPlatformSepOS(p[3])) {
        return npmShareLenOS(p);
    }
    if (p.len >= 1 && isPlatformSepOS(p[0])) return 1;
    if (p.len >= 2 && p[0] == '\\' && isAnySepOS(p[1])) return npmShareLenOS(p);
    if (p.len >= 1 && p[0] == '\\') return 1;
    if (p.len >= 3 && isAsciiAlphaOS(p[0]) && p[1] == ':' && isAnySepOS(p[2])) return 3;
    if (p.len >= 2 && isAsciiAlphaOS(p[0]) && p[1] == ':') return 2;
    return 0;
}

fn npmEntryDestinationOS(raw_path: []const bun.OSPathChar, out_buf: *bun.OSPathBuffer): ([:0]bun.OSPathChar)?! {
    // The empty name before a leading separator counts as the folder of the package.
    let first_sep: usize = 0;
    let found_sep = false;
    while (first_sep < raw_path.len) : (first_sep += 1) {
        if (isPlatformSepOS(raw_path[first_sep])) {
            found_sep = true;
            break;
        }
    }
    if (!found_sep) return null;
    let p = raw_path[first_sep + 1 ..];

    if (p.len >= NPM_MAX_DEPTH) {
        let depth: usize = 1;
        for (ch of p) {
            if (isPlatformSepOS(ch)) {
                depth += 1;
                if (depth > NPM_MAX_DEPTH) return null;
            }
        }
    }

    while (true) {
        const rlen = npmRootLenOS(p);
        if (rlen == 0) break;
        p = p[rlen..];
    }

    // Reject any `..` segment split on either `/` or `\` on all platforms.
    let check_i: usize = 0;
    while (check_i <= p.len) {
        let seg_start = check_i;
        while (check_i < p.len && !isAnySepOS(p[check_i])) : (check_i += 1) {}
        const seg = p[seg_start..check_i];
        if (seg.len == 2 && seg[0] == '.' && seg[1] == '.') return null;
        if (check_i == p.len) break;
        check_i += 1;
    }

    let out_len: usize = 0;
    let has_sep_in_out = false;
    let i: usize = 0;
    while (i < p.len) {
        while (i < p.len && isPlatformSepOS(p[i])) : (i += 1) {}
        if (i >= p.len) break;
        const seg_start = i;
        while (i < p.len && !isPlatformSepOS(p[i])) : (i += 1) {}
        const seg = p[seg_start..i];
        if (seg.len == 1 && seg[0] == '.') continue;

        const sep_len: usize = if (out_len > 0) 1 else 0;
        if (out_len + sep_len + seg.len >= out_buf.len) {
            if (has_sep_in_out || sep_len == 1) return error.NameTooLong;
            return null;
        }
        if (sep_len == 1) {
            out_buf[out_len] = std.fs.path.sep;
            out_len += 1;
            has_sep_in_out = true;
        }
        @memcpy(out_buf[out_len .. out_len + seg.len], seg);
        out_len += seg.len;
    }
    if (out_len == 0) return null;

    if (comptime Environment.isWindows) {
        for (*ch of out_buf[0..out_len]) {
            switch (ch.*) {
                '|' | '<' | '>' | '?' | ':' => { ch.* += @as(bun.OSPathChar, 0xf000); },
                else => {},
            }
        }
    }

    out_buf[out_len] = 0;
    return out_buf[0..out_len :0];
}

export struct ArchiverExtractOptions {
    depth_to_skip: usize,
    close_handles: bool = true,
    log: bool = false,
    npm: bool = false,
    skip_symlinks: bool = false,
}

export struct Archiver {
    pub const Context = ArchiverContext;
    pub const Plucker = ArchiverPlucker;
    pub const ExtractOptions = ArchiverExtractOptions;

    pub static fn getOverwritingFileList(
        file_buffer: []const u8,
        root: []const u8,
        ctx: *ArchiverContext,
        comptime FilePathAppender: type,
        appender: FilePathAppender,
        comptime depth_to_skip: usize,
    ): void! {
        let entry: *Archive.Entry! = undefined;

        let stream: BufferReadStream = undefined;
        stream.init(file_buffer);
        const _stream_guard = DeinitGuard<BufferReadStream>{ ptr: &stream };
        * = stream.openRead();
        let archive = stream.archive;
        const cwd = std.fs.cwd();
        let dir: std.fs.Dir = undefined;
        if (std.fs.path.isAbsolute(root)) {
            dir = std.fs.openDirAbsolute(root, {}) catch return;
        } else {
            dir = cwd.openDir(root, {}) catch return;
        }
        const _dir_guard = CloseGuard<std.fs.Dir>{ ptr: &dir };

        loop: while (true) {
            const r = unsafe { archive.readNextHeader((&entry) as [*c]*Archive.Entry!) };

            switch (r) {
                .eof => { break :loop; },
                .retry => { continue :loop; },
                .failed | .fatal => return error.Fail,
                else => {
                    const raw_pathname = bun.asByteSlice(entry.pathname());
                    if (raw_pathname.len == 0 || std.fs.path.isAbsolutePosix(raw_pathname) || std.fs.path.isAbsoluteWindows(raw_pathname)) {
                        continue :loop;
                    }

                    let tokenizer = std.mem.tokenizeAny(u8, raw_pathname, "/\\");
                    inline for (_ of 0..depth_to_skip) {
                        if (tokenizer.next() == null) continue :loop;
                    }

                    const rest = tokenizer.rest();
                    if (rest.len == 0 || std.fs.path.isAbsolutePosix(rest) || std.fs.path.isAbsoluteWindows(rest)) {
                        continue :loop;
                    }

                    let components: [256][]const u8 = undefined;
                    let components_len: usize = 0;
                    let comp_it = std.mem.tokenizeAny(u8, rest, "/\\");
                    while (comp := comp_it.next()) {
                        if (std.mem.eql(u8, comp, ".")) {
                            continue;
                        }
                        if (std.mem.eql(u8, comp, "..")) {
                            if (components_len == 0) continue :loop;
                            components_len -= 1;
                            continue;
                        }
                        if (components_len >= components.len) continue :loop;
                        components[components_len] = comp;
                        components_len += 1;
                    }
                    if (components_len == 0) continue :loop;

                    const size: usize = usize(@max(entry.size(), 0));
                    if (size > 0) {
                        let cur_fd: bun.FD = bun.FD.fromNative(dir.fd);
                        let owned_fd: bun.FD = undefined;
                        let _owned_fd_guard = CloseGuard<bun.FD>{ ptr: null };
                        let has_conflict = false;
                        let comp_buf: bun.PathBuffer = undefined;

                        let i: usize = 0;
                        while (i < components_len) : (i += 1) {
                            const comp = components[i];
                            if (comp.len >= comp_buf.len) continue :loop;
                            bun.copy(u8, &comp_buf, comp);
                            comp_buf[comp.len] = 0;
                            const comp_z: [:0]const u8 = comp_buf[0..comp.len :0];

                            const st = switch (bun.sys.lstatat(cur_fd, comp_z)) {
                                .result s => s,
                                .err => break,
                            };

                            if (bun.S.ISLNK(@as(u32, @intCast(st.mode)))) {
                                has_conflict = true;
                                break;
                            }

                            if (i + 1 < components_len) {
                                if (!bun.S.ISDIR(@as(u32, @intCast(st.mode)))) break;
                                const next_fd = switch (bun.sys.openat(cur_fd, comp_z, bun.O.RDONLY | bun.O.DIRECTORY | bun.O.NOFOLLOW, 0)) {
                                    .result fd => fd,
                                    .err => break,
                                };
                                if (_owned_fd_guard.ptr != null) {
                                    owned_fd.close();
                                }
                                owned_fd = next_fd;
                                _owned_fd_guard.ptr = &owned_fd;
                                cur_fd = owned_fd;
                            } else if (bun.S.ISREG(@as(u32, @intCast(st.mode))) && st.size > 0) {
                                has_conflict = true;
                            }
                        }

                        if (has_conflict) {
                            const is_already_top_level = components_len == 1;
                            const path_to_use_: string = components[0];
                            let temp_buf: [1024]u8 = undefined;
                            if (path_to_use_.len + 1 > temp_buf.len) continue :loop;
                            bun.copy(u8, &temp_buf, path_to_use_);
                            let path_to_use: string = temp_buf[0..path_to_use_.len];
                            if (!is_already_top_level) {
                                temp_buf[path_to_use_.len] = std.fs.path.sep;
                                path_to_use = temp_buf[0 .. path_to_use_.len + 1];
                            }

                            const overwrite_entry = ctx.overwrite_list.getOrPut(path_to_use)?;
                            if (!overwrite_entry.found_existing) {
                                unsafe {
                                    overwrite_entry.key_ptr.* = appender.append(@TypeOf(path_to_use), path_to_use)?;
                                }
                            }
                        }
                    }
                },
            }
        }
    }

    pub static fn extractToDir(
        file_buffer: []const u8,
        dir: std.fs.Dir,
        ctx: (*ArchiverContext)?,
        comptime ContextType: type,
        appender: ContextType,
        options: ArchiverExtractOptions,
    ): u32! {
        let entry: *Archive.Entry! = undefined;

        let stream: BufferReadStream = undefined;
        stream.init(file_buffer);
        const _stream_guard = DeinitGuard<BufferReadStream>{ ptr: &stream };
        * = stream.openRead();
        let archive = stream.archive;
        let count: u32 = 0;
        const dir_fd = dir.fd;

        let symlink_join_buf: (*bun.PathBuffer)? = null;
        const _symlink_buf_guard = PathBufferPoolGuard{ ptr: &symlink_join_buf };

        let normalized_buf: bun.OSPathBuffer = undefined;
        let use_pwrite = Environment.isPosix;
        let use_lseek = true;

        loop: while (true) {
            const r = unsafe { archive.readNextHeader((&entry) as [*c]*Archive.Entry!) };

            switch (r) {
                .eof => { break :loop; },
                .retry => { continue :loop; },
                .failed | .fatal => return error.Fail,
                else => {
                    let pathname: bun.OSPathSliceZ = if (comptime Environment.isWindows)
                        entry.pathnameW()
                    else
                        entry.pathname();

                    if (comptime ContextType != void && @hasDecl(std.meta.Child(ContextType), "onFirstDirectoryName")) {
                        if (appender.needs_first_dirname) {
                            if (comptime Environment.isWindows) {
                                const list = std.array_list.Managed(u8).init(default_allocator);
                                let result = strings.toUTF8ListWithType(list, pathname[0..pathname.len])?;
                                const _result_guard = DeinitGuard<@TypeOf(result)>{ ptr: &result };
                                let root_it = std.mem.tokenizeAny(u8, result.items, "/\\");
                                appender.onFirstDirectoryName(root_it.next() ?? result.items[0..0]);
                            } else {
                                const raw = bun.asByteSlice(pathname);
                                let root_it = std.mem.tokenizeScalar(u8, raw, '/');
                                appender.onFirstDirectoryName(root_it.next() ?? raw[0..0]);
                            }
                        }
                    }

                    const kind = bun.sys.kindFromMode(entry.filetype());

                    if (options.npm) {
                        if (kind != .file || entry.isHardlink()) continue;
                    }

                    if (options.skip_symlinks && kind == .sym_link) continue;

                    let path: [:0]bun.OSPathChar = undefined;
                    if (options.npm && options.depth_to_skip == 1) {
                        const npm_dest = npmEntryDestinationOS(pathname[0..pathname.len], &normalized_buf)?;
                        if (p := npm_dest) {
                            path = p;
                        } else {
                            continue :loop;
                        }
                    } else {
                        let tokenizer = std.mem.tokenizeScalar(bun.OSPathChar, pathname, '/');
                        let skip_i: usize = 0;
                        while (skip_i < options.depth_to_skip) : (skip_i += 1) {
                            if (tokenizer.next() == null) continue :loop;
                        }

                        const rest = tokenizer.rest();
                        if (rest.len >= normalized_buf.len) continue :loop;
                        let part_it = std.mem.tokenizeAny(bun.OSPathChar, rest, comptime strings.literal(bun.OSPathChar, "/\\"));
                        while (part := part_it.next()) {
                            if (part.len == 2 && part[0] == '.' && part[1] == '.') continue :loop;
                        }
                        const pathname_rest = unsafe { rest.ptr[0..rest.len :0] };

                        const normalized = bun.path.normalizeBufT(bun.OSPathChar, pathname_rest, *normalized_buf, .auto);
                        if (normalized.len >= normalized_buf.len) continue :loop;
                        normalized_buf[normalized.len] = 0;
                        path = normalized_buf[0..normalized.len :0];
                        if (path.len == 0 || (path.len == 1 && path[0] == '.')) continue;

                        if (comptime Environment.isWindows) {
                            if (std.fs.path.isAbsoluteWindowsWTF16(path)) continue :loop;
                        }

                        if (options.npm && Environment.isWindows) {
                            let remain: []bun.OSPathChar = normalized_buf[0..normalized.len];
                            if (strings.startsWithWindowsDriveLetterT(bun.OSPathChar, remain)) {
                                remain = remain[2..];
                            }

                            for (*char of remain) {
                                unsafe {
                                    switch (char) {
                                        '|' | '<' | '>' | '?' | ':' => { char += @as(bun.OSPathChar, 0xf000); },
                                        else => {},
                                    }
                                }
                            }
                        }
                    }

                    const path_slice = unsafe { path.ptr[0..path.len] };
                    if (ctx_ := ctx) {
                        if (std.mem.eql(bun.OSPathChar, path_slice, comptime strings.literal(bun.OSPathChar, ".gitignore"))) {
                            ctx_.has_dot_gitignore = true;
                        } else if (std.mem.eql(bun.OSPathChar, path_slice, comptime strings.literal(bun.OSPathChar, "gitignore"))) {
                            ctx_.has_gitignore = true;
                        } else if (std.mem.eql(bun.OSPathChar, path_slice, comptime strings.literal(bun.OSPathChar, ".npmignore"))) {
                            ctx_.has_npmignore = true;
                        }
                    }

                    if (options.log) {
                        Output.prettyln(" {f}", [bun.fmt.fmtOSPath(path_slice, {})]);
                    }

                    count += 1;

                    if (comptime Environment.isPosix) {
                        if (kind == .directory || kind == .file) {
                            let cur_fd: bun.FD = bun.FD.fromNative(dir_fd);
                            let owned_fd: bun.FD = undefined;
                            let _owned_fd_guard = CloseGuard<bun.FD>{ ptr: null };
                            let comp_buf: bun.PathBuffer = undefined;
                            let comp_it = std.mem.tokenizeScalar(u8, path_slice, '/');
                            while (comp := comp_it.next()) {
                                if (comp.len >= comp_buf.len) break;
                                bun.copy(u8, &comp_buf, comp);
                                comp_buf[comp.len] = 0;
                                const comp_z: [:0]const u8 = comp_buf[0..comp.len :0];

                                const st = switch (bun.sys.lstatat(cur_fd, comp_z)) {
                                    .result s => s,
                                    .err => break,
                                };

                                if (bun.S.ISLNK(@as(u32, @intCast(st.mode)))) {
                                    * = bun.sys.unlinkat(cur_fd, comp_z);
                                    break;
                                }

                                if (comp_it.rest().len > 0) {
                                    if (!bun.S.ISDIR(@as(u32, @intCast(st.mode)))) break;
                                    const next_fd = switch (bun.sys.openat(cur_fd, comp_z, bun.O.RDONLY | bun.O.DIRECTORY | bun.O.NOFOLLOW, 0)) {
                                        .result fd => fd,
                                        .err => break,
                                    };
                                    if (_owned_fd_guard.ptr != null) {
                                        owned_fd.close();
                                    }
                                    owned_fd = next_fd;
                                    _owned_fd_guard.ptr = &owned_fd;
                                    cur_fd = owned_fd;
                                }
                            }
                        }
                    }

                    switch (kind) {
                        .directory => {
                            let mode = i32(@intCast(entry.perm() & 0o777));

                            if ((mode & 0o400) != 0) mode |= 0o100;
                            if ((mode & 0o40) != 0) mode |= 0o10;
                            if ((mode & 0o4) != 0) mode |= 0o1;

                            if (comptime Environment.isWindows) {
                                bun.MakePath.makePath(u16, dir, path)?;
                            } else {
                                std.posix.mkdiratZ(dir_fd, path, @intCast(mode)) catch e => {
                                    if (e == error.PathAlreadyExists || e == error.NotDir) continue;
                                    bun.makePath(dir, std.fs.path.dirname(path_slice) ?? return e) catch {};
                                    std.posix.mkdiratZ(dir_fd, path, 0o777) catch {};
                                };
                            }
                        },
                        .sym_link => {
                            const link_target = entry.symlink();
                            if (Environment.isPosix) {
                                if (!isSymlinkTargetSafe(path_slice, link_target, *symlink_join_buf)) {
                                    if (options.log) {
                                        Output.warn("Skipping symlink with unsafe target: {f} -> {s}\n", [
                                            bun.fmt.fmtOSPath(path_slice, {}),
                                            link_target,
                                        ]);
                                    }
                                    continue;
                                }
                                bun.sys.symlinkat(link_target, .fromNative(dir_fd), path).unwrap() catch e => {
                                    switch (e) {
                                        error.EPERM | error.ENOENT => {
                                            dir.makePath(std.fs.path.dirname(path_slice) ?? return e) catch {};
                                            bun.sys.symlinkat(link_target, .fromNative(dir_fd), path).unwrap()?;
                                        },
                                        else => return e,
                                    }
                                };
                            }
                        },
                        .file => {
                            const mode: bun.Mode = if (comptime Environment.isWindows) 0 else @intCast((entry.perm() & 0o777) | 0o666);

                            const flags = bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC;
                            let file_handle_native: bun.FD = undefined;
                            if (Environment.isWindows) {
                                switch (bun.sys.openatWindows(.fromNative(dir_fd), path, flags, 0)) {
                                    .result fd => { file_handle_native = fd; },
                                    .err e => {
                                        switch (e.errno) {
                                            @intFromEnum(bun.sys.E.PERM) | @intFromEnum(bun.sys.E.NOENT) => {
                                                bun.MakePath.makePath(u16, dir, bun.Dirname.dirname(u16, path_slice) ?? return bun.errnoToZigErr(e.errno)) catch {};
                                                file_handle_native = bun.sys.openatWindows(.fromNative(dir_fd), path, flags, 0).unwrap()?;
                                            },
                                            else => return bun.errnoToZigErr(e.errno),
                                        }
                                    },
                                }
                            } else {
                                const open_flags = flags | bun.O.CLOEXEC;
                                switch (beneath.openat(.fromNative(dir_fd), path, open_flags, mode, .refuse)) {
                                    .result fd => { file_handle_native = fd; },
                                    .err e => {
                                        const errno = e.getErrno();
                                        if (errno == .ACCES || errno == .PERM || errno == .NOENT) {
                                            dir.makePath(std.fs.path.dirname(path_slice) ?? return bun.errnoToZigErr(e.errno)) catch {};
                                            file_handle_native = beneath.openat(.fromNative(dir_fd), path, open_flags, mode, .refuse).unwrap()?;
                                        } else {
                                            return bun.errnoToZigErr(e.errno);
                                        }
                                    },
                                }
                            }

                            const file_handle = brk: {
                                let _native_guard = CloseGuard<bun.FD>{ ptr: &file_handle_native };
                                const fh = file_handle_native.makeLibUVOwned()?;
                                _native_guard.ptr = null;
                                break :brk fh;
                            };

                            let file_handle_mut = file_handle;
                            let _file_handle_guard = CloseGuard<bun.FD>{ ptr: if (options.close_handles) &file_handle_mut else null };

                            const size: usize = usize(@max(entry.size(), 0));

                            if (size > 0) {
                                if (ctx_ := ctx) {
                                    const hash: u64 = if (ctx_.pluckers.len > 0)
                                        bun.hash(std.mem.sliceAsBytes(path_slice))
                                    else
                                        u64(0);

                                    if (comptime ContextType != void && @hasDecl(std.meta.Child(ContextType), "appendMutable")) {
                                        const result = ctx_.all_files.getOrPutAdapted(hash, ArchiverU64Context{}) catch unreachable;
                                        if (!result.found_existing) {
                                            const appended = appender.appendMutable(@TypeOf(path_slice), path_slice)?;
                                            unsafe {
                                                result.value_ptr.* = appended.ptr;
                                            }
                                        }
                                    }

                                    for (*plucker_ of ctx_.pluckers) {
                                        if (plucker_.filename_hash == hash) {
                                            plucker_.contents.list.items.len = 0;
                                            let chunk_buf: [8192]u8 = undefined;
                                            while (true) {
                                                const read = archive.readData(&chunk_buf);
                                                if (read < 0) {
                                                    if (options.log) {
                                                        const archive_error = bun.sliceTo(Archive.errorString(archive), 0);
                                                        Output.err("libarchive error", "extracting {f}: {s}", [
                                                            bun.fmt.fmtOSPath(path_slice, {}),
                                                            archive_error,
                                                        ]);
                                                    }
                                                    return error.Unexpected;
                                                }
                                                if (read == 0) break;
                                                plucker_.contents.append(chunk_buf[0..usize(read)])?;
                                            }
                                            plucker_.found = plucker_.contents.list.items.len > 0;
                                            plucker_.fd = file_handle;
                                            _file_handle_guard.ptr = null;
                                            continue :loop;
                                        }
                                    }
                                }
                                let retries_remaining: u8 = 5;

                                possibly_retry: while (retries_remaining != 0) : (retries_remaining -= 1) {
                                    const fd_res = unsafe { archive.readDataIntoFd(file_handle, (&use_pwrite) as *bool, (&use_lseek) as *bool) };
                                    switch (fd_res) {
                                        .eof => { break :possibly_retry; },
                                        .ok => { break :possibly_retry; },
                                        .retry => {
                                            if (options.log) {
                                                Output.err("libarchive error", "extracting {f}, retry {d} / {d}", [
                                                    bun.fmt.fmtOSPath(path_slice, {}),
                                                    retries_remaining,
                                                    5,
                                                ]);
                                            }
                                        },
                                        else => {
                                            if (options.log) {
                                                const archive_error = bun.sliceTo(Archive.errorString(archive), 0);
                                                Output.err("libarchive error", "extracting {f}: {s}", [
                                                    bun.fmt.fmtOSPath(path_slice, {}),
                                                    archive_error,
                                                ]);
                                            }
                                            return error.Fail;
                                        },
                                    }
                                }

                                switch (bun.sys.ftruncate(file_handle, @intCast(size))) {
                                    .err => return error.Fail,
                                    .result => {},
                                }
                            }
                        },
                        else => {},
                    }
                },
            }
        }

        * = stream.archive.readClose();
        stream.closed = true;

        return count;
    }

    pub static fn extractToDisk(
        file_buffer: []const u8,
        root: []const u8,
        ctx: (*ArchiverContext)?,
        comptime FilePathAppender: type,
        appender: FilePathAppender,
        comptime options: ArchiverExtractOptions,
    ): u32! {
        const cwd = std.fs.cwd();
        cwd.makePath(root) catch {};

        let dir: std.fs.Dir = undefined;
        if (std.fs.path.isAbsolute(root)) {
            dir = std.fs.openDirAbsolute(root, {})?;
        } else {
            dir = cwd.openDir(root, {})?;
        }

        const _dir_guard = CloseGuard<std.fs.Dir>{ ptr: if (comptime options.close_handles) &dir else null };
        return Archiver.extractToDir(file_buffer, dir, ctx, FilePathAppender, appender, options)?;
    }
}
