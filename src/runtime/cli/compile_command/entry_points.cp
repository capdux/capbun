// Source: bun-v1.5.0 src/runtime/cli/compile_command/entry_points.rs | Eco: standalone

//! Entry-point resolution for `bun compile` and `bun build --compile`.

pub type RawFd = i32;
pub type DirHandle = *!?;
pub type DirIterHandle = *!?;
pub type JsonDocHandle = *!?;
pub type JsonValHandle = *!?;

pub const INDEX_FILES: [4]string = [
    "index.ts",
    "index.tsx",
    "index.mts",
    "index.js",
];

pub const LAUNCHER_SUFFIXES: [4]string = [
    "",
    ".exe",
    ".cmd",
    ".ps1",
];

pub const RUNNABLE_EXTENSIONS: [8]string = [
    ".tsx",
    ".jsx",
    ".ts",
    ".mjs",
    ".js",
    ".cjs",
    ".mts",
    ".cts",
];

pub const MODULE_EXTENSION_ORDER: [8]string = [
    ".tsx",
    ".jsx",
    ".ts",
    ".mjs",
    ".js",
    ".cjs",
    ".mts",
    ".cts",
];

pub const EXECUTABLE_MAGIC_SIZE: usize = 64;

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct OwnedSliceRaw {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct PackageJsonHitRaw {
    found: bool,
    directory: OwnedSliceRaw,
    package_json: OwnedSliceRaw,
    contents: OwnedSliceRaw,
}

@c pub struct BinEntryRaw {
    name: OwnedSliceRaw,
    written: OwnedSliceRaw,
}

@c pub struct ManifestRaw {
    written_name: OwnedSliceRaw,
    name: OwnedSliceRaw,
    bins_ptr: ([*]BinEntryRaw!)?,
    bins_len: usize,
    bins_cap: usize,
    has_module: bool,
    module: OwnedSliceRaw,
    has_main: bool,
    main: OwnedSliceRaw,
}

pub enum ExistsAtType: u8 {
    None = 0,
    File = 1,
    Directory = 2,
}

pub enum ParentEqual: u8 {
    Unrelated = 0,
    Parent = 1,
    Equal = 2,
}

pub enum PackageField: u8 {
    Bin = 0,
    Module = 1,
    Main = 2,

    fn label(): string {
        if (_ == .Bin) return "bin";
        if (_ == .Module) return "module";
        return "main";
    }
}

pub @c {
    fn Bun__EntryPoints__bufAlloc(cap: usize): OwnedSliceRaw;
    fn Bun__EntryPoints__bufResize(buf: *OwnedSliceRaw!, new_cap: usize): bool;
    fn Bun__EntryPoints__bufFree(ptr: ([*]u8!)?, cap: usize);
    fn Bun__EntryPoints__bufClone(ptr: ([*]const u8!)?, len: usize): OwnedSliceRaw;
    fn Bun__EntryPoints__vecAlloc(elem_size: usize, cap: usize): *!?;
    fn Bun__EntryPoints__vecFree(ptr: *!?, elem_size: usize, cap: usize);

    fn Bun__Strings__isNpmPackageName(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__Strings__containsByte(ptr: ([*]const u8!)?, len: usize, needle: u8): bool;
    fn Bun__Strings__afterLastByte(ptr: ([*]const u8!)?, len: usize, needle: u8): RawSlice;

    fn Bun__Paths__basename(ptr: ([*]const u8!)?, len: usize): RawSlice;
    fn Bun__Paths__dirname(ptr: ([*]const u8!)?, len: usize): RawSlice;
    fn Bun__Paths__extension(ptr: ([*]const u8!)?, len: usize): RawSlice;
    fn Bun__Paths__resolveJoin(dir_ptr: ([*]const u8!)?, dir_len: usize, p_ptr: ([*]const u8!)?, p_len: usize): OwnedSliceRaw;
    fn Bun__Paths__fromPortable(ptr: ([*]const u8!)?, len: usize): OwnedSliceRaw;
    fn Bun__Paths__convertedSpellingFromPortable(ptr: ([*]const u8!)?, len: usize): OwnedSliceRaw;
    fn Bun__Paths__isParentOrEqual(dir_ptr: ([*]const u8!)?, dir_len: usize, p_ptr: ([*]const u8!)?, p_len: usize): u8;

    fn Bun__Sys__existsAtTypeCwd(path_ptr: ([*]const u8!)?, path_len: usize): u8;
    fn Bun__Sys__readStartCwd(path_ptr: ([*]const u8!)?, path_len: usize, out_ptr: [*]u8!, out_len: usize): isize;
    fn Bun__Sys__readLink(path_ptr: ([*]const u8!)?, path_len: usize): OwnedSliceRaw;
    fn Bun__Sys__openDir(path_ptr: ([*]const u8!)?, path_len: usize): DirHandle;
    fn Bun__Sys__closeDir(dir: DirHandle);
    fn Bun__Sys__nextDirEntry(dir: DirHandle): OwnedSliceRaw;

    fn Bun__ExeFormat__isKnownMagic(ptr: [*]const u8!, len: usize): bool;
    fn Bun__StandaloneGraph__isProgramFile(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__Bundler__hasLoaderFromHashbang(path_ptr: ([*]const u8!)?, path_len: usize): bool;

    fn Bun__ScriptOrCommand__isRunnableFile(written_ptr: ([*]const u8!)?, written_len: usize, cwd_ptr: ([*]const u8!)?, cwd_len: usize): bool;
    fn Bun__ScriptOrCommand__readPackageJson(path_ptr: ([*]const u8!)?, path_len: usize): OwnedSliceRaw;
    fn Bun__ScriptOrCommand__nearestPackageJson(dir_ptr: ([*]const u8!)?, dir_len: usize): PackageJsonHitRaw;

    fn Bun__Manifest__parsePackageJson(
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        pkg_ptr: ([*]const u8!)?,
        pkg_len: usize,
        contents_ptr: ([*]const u8!)?,
        contents_len: usize,
    ): ManifestRaw;
    fn Bun__Manifest__freeBins(ptr: ([*]BinEntryRaw!)?, len: usize, cap: usize);
    fn Bun__Sort__sortOwnedSlices(ptr: ([*]OwnedSliceRaw!)?, len: usize);
}

/// Owned heap byte buffer with deterministic RAII deallocation.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): ByteBuf {
        return ByteBuf{ ptr: null, len: 0, cap: 0 };
    }

    static fn fromRaw(raw: OwnedSliceRaw): ByteBuf {
        return ByteBuf{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    static fn fromSlice(s: string): ByteBuf {
        if (s.len == 0) return ByteBuf.empty();
        const raw = unsafe { Bun__EntryPoints__bufClone(s.ptr, s.len) };
        return ByteBuf.fromRaw(raw);
    }

    fn asSlice(): string {
        if (p := _.ptr) {
            if (_.len > 0) return unsafe { p[0.._.len] };
        }
        return "";
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn cloneBuf(): ByteBuf {
        return ByteBuf.fromSlice(_.asSlice());
    }

    fn take(*_): ByteBuf {
        const out = ByteBuf{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return out;
    }

    fn ensureCapacity(*_, needed: usize): bool {
        if (needed <= _.cap) return true;
        let next_cap = if (_.cap == 0) 64 else _.cap * 2;
        while (next_cap < needed) {
            next_cap = next_cap * 2;
        }
        let raw = OwnedSliceRaw{ ptr: _.ptr, len: _.len, cap: _.cap };
        const ok = unsafe { Bun__EntryPoints__bufResize(&raw, next_cap) };
        if (ok) {
            _.ptr = raw.ptr;
            _.len = raw.len;
            _.cap = raw.cap;
        }
        return ok;
    }

    fn appendSlice(*_, s: string) {
        if (s.len == 0) return;
        if (!_.ensureCapacity(_.len + s.len)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                unsafe { p[_.len + i] = s[i]; }
            }
            _.len += s.len;
        }
    }

    fn appendUsize(*_, value: usize) {
        let tmp: [24]u8 = undefined;
        let n = value;
        let pos: usize = 24;
        if (n == 0) {
            pos -= 1;
            tmp[pos] = '0';
        } else {
            while (n > 0) {
                pos -= 1;
                tmp[pos] = @intCast((n % 10) + '0');
                n = n / 10;
            }
        }
        _.appendSlice(tmp[pos..24]);
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            if (c > 0) {
                unsafe { Bun__EntryPoints__bufFree(p, c); }
            }
        }
    }
}

/// Owned list of heap byte buffers (`Vec<Vec<u8>>`).
pub struct ByteBufList {
    ptr: ([*]OwnedSliceRaw!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): ByteBufList {
        return ByteBufList{ ptr: null, len: 0, cap: 0 };
    }

    fn take(*_): ByteBufList {
        const out = ByteBufList{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return out;
    }

    fn push(*_, move item: ByteBuf) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { Bun__EntryPoints__vecAlloc(@sizeOf(OwnedSliceRaw), new_cap) };
            if (mem == null) return;
            let dst: [*]OwnedSliceRaw! = unsafe { @ptrCast(@alignCast(mem.?)) };
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__EntryPoints__vecFree(@ptrCast(old), @sizeOf(OwnedSliceRaw), _.cap); }
            }
            _.ptr = dst;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            let taken = item.take();
            unsafe {
                p[_.len] = OwnedSliceRaw{ ptr: taken.ptr, len: taken.len, cap: taken.cap };
            }
            taken.ptr = null;
            taken.len = 0;
            taken.cap = 0;
            _.len += 1;
        }
    }

    fn sliceAt(idx: usize): string {
        if (idx >= _.len) return "";
        if (p := _.ptr) {
            const item = unsafe { p[idx] };
            if (bp := item.ptr) {
                if (item.len > 0) return unsafe { bp[0..item.len] };
            }
        }
        return "";
    }

    fn sort(*_) {
        if (_.len > 1) {
            unsafe { Bun__Sort__sortOwnedSlices(_.ptr, _.len); }
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const item = unsafe { p[i] };
                if (bp := item.ptr) {
                    if (item.cap > 0) unsafe { Bun__EntryPoints__bufFree(bp, item.cap); }
                }
            }
            unsafe { Bun__EntryPoints__vecFree(@ptrCast(p), @sizeOf(OwnedSliceRaw), _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Owned `(executable_name, written_path)` pair list.
pub struct BinEntryList {
    ptr: ([*]BinEntryRaw!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): BinEntryList {
        return BinEntryList{ ptr: null, len: 0, cap: 0 };
    }

    static fn fromRaw(ptr: ([*]BinEntryRaw!)?, len: usize, cap: usize): BinEntryList {
        return BinEntryList{ ptr: ptr, len: len, cap: cap };
    }

    fn take(*_): BinEntryList {
        const out = BinEntryList{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return out;
    }

    fn nameAt(idx: usize): string {
        if (idx >= _.len) return "";
        if (p := _.ptr) {
            const raw = unsafe { p[idx].name };
            if (bp := raw.ptr) {
                if (raw.len > 0) return unsafe { bp[0..raw.len] };
            }
        }
        return "";
    }

    fn writtenAt(idx: usize): string {
        if (idx >= _.len) return "";
        if (p := _.ptr) {
            const raw = unsafe { p[idx].written };
            if (bp := raw.ptr) {
                if (raw.len > 0) return unsafe { bp[0..raw.len] };
            }
        }
        return "";
    }

    fn positionByName(target: string): usize? {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (std.mem.eql(u8, _.nameAt(i), target)) return i;
        }
        return null;
    }

    fn swapRemove(*_, idx: usize): BinEntryRaw {
        let p = _.ptr.?;
        const out = unsafe { p[idx] };
        const last = _.len - 1;
        if (idx != last) {
            unsafe { p[idx] = p[last]; }
        }
        _.len = last;
        return out;
    }

    fn pop(*_): BinEntryRaw? {
        if (_.len == 0) return null;
        return _.swapRemove(_.len - 1);
    }

    fn collectNames(*_): ByteBufList {
        let out = ByteBufList.empty();
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            out.push(move ByteBuf.fromSlice(_.nameAt(i)));
        }
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { Bun__Manifest__freeBins(p, _.len, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct DefaultEntryPoint {
    path: ByteBuf = ByteBuf.empty(),
    executable_name: ByteBuf = ByteBuf.empty(),

    static fn empty(): DefaultEntryPoint {
        return DefaultEntryPoint{
            path: ByteBuf.empty(),
            executable_name: ByteBuf.empty(),
        };
    }

    fn take(*_): DefaultEntryPoint {
        return DefaultEntryPoint{
            path: _.path.take(),
            executable_name: _.executable_name.take(),
        };
    }
}

pub enum NamedEntryPointKind: u8 {
    AsWritten = 0,
    SourceFile = 1,
    Executable = 2,
    Library = 3,
}

pub struct NamedEntryPoint {
    kind: NamedEntryPointKind = .AsWritten,
    source_file: ByteBuf = ByteBuf.empty(),
    executable: DefaultEntryPoint = DefaultEntryPoint.empty(),
    executable_names: ByteBufList = ByteBufList.empty(),

    static fn asWritten(): NamedEntryPoint {
        return NamedEntryPoint{ kind: .AsWritten };
    }

    static fn fromSourceFile(move path: ByteBuf): NamedEntryPoint {
        return NamedEntryPoint{ kind: .SourceFile, source_file: move path };
    }

    static fn fromExecutable(move exec: DefaultEntryPoint): NamedEntryPoint {
        return NamedEntryPoint{ kind: .Executable, executable: move exec };
    }

    static fn fromLibrary(move names: ByteBufList): NamedEntryPoint {
        return NamedEntryPoint{ kind: .Library, executable_names: move names };
    }
}

pub enum EntryPointErrorKind: u8 {
    None = 0,
    NoProject = 1,
    NoEntryPointNamed = 2,
    NamedFileMissing = 3,
    ExecutableOutsidePackage = 4,
    SeveralExecutables = 5,
}

pub struct EntryPointError {
    kind: EntryPointErrorKind = .None,
    field: PackageField = .Bin,
    directory: ByteBuf = ByteBuf.empty(),
    package_json: ByteBuf = ByteBuf.empty(),
    package_name: ByteBuf = ByteBuf.empty(),
    written: ByteBuf = ByteBuf.empty(),
    entries: BinEntryList = BinEntryList.empty(),

    static fn none(): EntryPointError {
        return EntryPointError{ kind: .None };
    }

    fn isError(): bool {
        return _.kind != .None;
    }

    fn writeMessage(out: *ByteBuf) {
        const idx_list = indexFileList();
        const idx_slice = idx_list.asSlice();
        if (_.kind == .NoProject) {
            out.appendSlice("No entry point. There is no package.json and no ");
            out.appendSlice(idx_slice);
            out.appendSlice(" in ");
            out.appendSlice(_.directory.asSlice());
            return;
        }
        if (_.kind == .NoEntryPointNamed) {
            out.appendSlice("No entry point. ");
            out.appendSlice(_.package_json.asSlice());
            out.appendSlice(" has no \"bin\", \"module\" or \"main\", and there is no ");
            out.appendSlice(idx_slice);
            out.appendSlice(" next to it");
            return;
        }
        if (_.kind == .NamedFileMissing) {
            out.appendSlice("\"");
            out.appendSlice(_.field.label());
            out.appendSlice("\" in ");
            out.appendSlice(_.package_json.asSlice());
            out.appendSlice(" is \"");
            out.appendSlice(_.written.asSlice());
            out.appendSlice("\", which is not a file");
            return;
        }
        if (_.kind == .ExecutableOutsidePackage) {
            out.appendSlice("\"bin\" in ");
            out.appendSlice(_.package_json.asSlice());
            out.appendSlice(" is \"");
            out.appendSlice(_.written.asSlice());
            out.appendSlice("\", which is outside the package");
            return;
        }
        if (_.kind == .SeveralExecutables) {
            out.appendSlice("\"bin\" in ");
            out.appendSlice(_.package_json.asSlice());
            out.appendSlice(" has ");
            out.appendUsize(_.entries.len);
            out.appendSlice(" entries, and none is named \"");
            out.appendSlice(_.package_name.asSlice());
            out.appendSlice("\". Choose one:");
            let i: usize = 0;
            while (i < _.entries.len) : (i += 1) {
                const name = _.entries.nameAt(i);
                const w = _.entries.writtenAt(i);
                const p = fromPortable(w);
                out.appendSlice("\n  bun compile ");
                out.appendSlice(p.asSlice());
                out.appendSlice(" --outfile ");
                out.appendSlice(name);
            }
        }
    }
}

pub struct DefaultEntryPointResult {
    ok: bool = false,
    value: DefaultEntryPoint = DefaultEntryPoint.empty(),
    failure: EntryPointError = EntryPointError.none(),
}

pub struct NamedEntryPointResult {
    ok: bool = false,
    value: NamedEntryPoint = NamedEntryPoint.asWritten(),
    failure: EntryPointError = EntryPointError.none(),
}

enum PackageExecutableKind: u8 {
    NoPackage = 0,
    NotProvided = 1,
    Found = 2,
    Failure = 3,
}

struct PackageExecutableResult {
    kind: PackageExecutableKind = .NoPackage,
    found_path: ByteBuf = ByteBuf.empty(),
    executable_names: ByteBufList = ByteBufList.empty(),
    failure: EntryPointError = EntryPointError.none(),
}

struct LinkedExecutableResult {
    ok: bool = true,
    found: bool = false,
    path: ByteBuf = ByteBuf.empty(),
    failure: EntryPointError = EntryPointError.none(),
}

struct PackageManifest {
    written_name: ByteBuf = ByteBuf.empty(),
    name: ByteBuf = ByteBuf.empty(),
    executables: BinEntryList = BinEntryList.empty(),
    has_module: bool = false,
    module: ByteBuf = ByteBuf.empty(),
    has_main: bool = false,
    main: ByteBuf = ByteBuf.empty(),
}

fn rawToSlice(r: RawSlice): string {
    if (p := r.ptr) {
        if (r.len > 0) return unsafe { p[0..r.len] };
    }
    return "";
}

fn pathBasename(p: string): string {
    return rawToSlice(unsafe { Bun__Paths__basename(p.ptr, p.len) });
}

fn pathDirname(p: string): string? {
    const r = unsafe { Bun__Paths__dirname(p.ptr, p.len) };
    if (r.ptr == null || r.len == 0) return null;
    return rawToSlice(r);
}

fn pathExtension(p: string): string {
    return rawToSlice(unsafe { Bun__Paths__extension(p.ptr, p.len) });
}

fn fromPortable(p: string): ByteBuf {
    return ByteBuf.fromRaw(unsafe { Bun__Paths__fromPortable(p.ptr, p.len) });
}

fn convertedSpellingFromPortable(p: string): ByteBuf {
    return ByteBuf.fromRaw(unsafe { Bun__Paths__convertedSpellingFromPortable(p.ptr, p.len) });
}

fn joinPath(directory: string, path: string): ByteBuf {
    return ByteBuf.fromRaw(unsafe {
        Bun__Paths__resolveJoin(directory.ptr, directory.len, path.ptr, path.len)
    });
}

fn isOutside(directory: string, path: string): bool {
    const rel = unsafe { Bun__Paths__isParentOrEqual(directory.ptr, directory.len, path.ptr, path.len) };
    return rel == @intFromEnum(ParentEqual.Unrelated);
}

fn stripScope(package_name: string): string {
    return rawToSlice(unsafe { Bun__Strings__afterLastByte(package_name.ptr, package_name.len, '/') });
}

fn readPackageJson(package_json: string): ByteBuf? {
    const raw = unsafe { Bun__ScriptOrCommand__readPackageJson(package_json.ptr, package_json.len) };
    if (raw.ptr == null) return null;
    return ByteBuf.fromRaw(raw);
}

fn indexFileList(): ByteBuf {
    let out = ByteBuf.empty();
    let i: usize = 0;
    while (i + 1 < INDEX_FILES.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ");
        out.appendSlice(INDEX_FILES[i]);
    }
    out.appendSlice(" or ");
    out.appendSlice(INDEX_FILES[INDEX_FILES.len - 1]);
    return out;
}

fn findFile(directory: string, path: string): ByteBuf? {
    let absolute_path = joinPath(directory, path);
    const s = absolute_path.asSlice();
    if (unsafe { Bun__Strings__containsByte(s.ptr, s.len, 0) }) {
        return null;
    }
    const kind = unsafe { Bun__Sys__existsAtTypeCwd(s.ptr, s.len) };
    if (kind == @intFromEnum(ExistsAtType.File)) {
        return absolute_path.take();
    }
    return null;
}

fn findIndexFile(directory: string): ByteBuf? {
    let i: usize = 0;
    while (i < INDEX_FILES.len) : (i += 1) {
        if (found := findFile(directory, INDEX_FILES[i])) {
            return found;
        }
    }
    return null;
}

fn isRunnableExtension(ext: string): bool {
    let i: usize = 0;
    while (i < RUNNABLE_EXTENSIONS.len) : (i += 1) {
        if (std.mem.eql(u8, RUNNABLE_EXTENSIONS[i], ext)) return true;
    }
    return false;
}

fn findSourceFile(working_directory: string, name: string): ByteBuf? {
    let i: usize = 0;
    while (i < MODULE_EXTENSION_ORDER.len) : (i += 1) {
        const ext = MODULE_EXTENSION_ORDER[i];
        if (!isRunnableExtension(ext)) continue;
        let candidate = ByteBuf.fromSlice(name);
        candidate.appendSlice(ext);
        if (found := findFile(working_directory, candidate.asSlice())) {
            return found;
        }
    }
    return null;
}

fn isNativeExecutable(path: string): bool {
    let magic: [EXECUTABLE_MAGIC_SIZE]u8 = undefined;
    const n = unsafe { Bun__Sys__readStartCwd(path.ptr, path.len, &magic[0], EXECUTABLE_MAGIC_SIZE) };
    if (n <= 0) return false;
    return unsafe { Bun__ExeFormat__isKnownMagic(&magic[0], @intCast(n)) };
}

fn readLink(path: string): ByteBuf? {
    const raw = unsafe { Bun__Sys__readLink(path.ptr, path.len) };
    if (raw.ptr == null) return null;
    return ByteBuf.fromRaw(raw);
}

fn directoryEntries(path: string): ByteBufList {
    let names = ByteBufList.empty();
    const dir = unsafe { Bun__Sys__openDir(path.ptr, path.len) };
    if (dir == null) return names;
    defer unsafe { Bun__Sys__closeDir(dir); }
    while (true) {
        const raw = unsafe { Bun__Sys__nextDirEntry(dir) };
        if (raw.ptr == null) break;
        names.push(move ByteBuf.fromRaw(raw));
    }
    return names;
}

fn installedPackages(node_modules: string): ByteBufList {
    let packages = ByteBufList.empty();
    const entries = directoryEntries(node_modules);
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const name = entries.sliceAt(i);
        if (name.len == 0 || name[0] == '.') continue;
        if (name[0] == '@') {
            const scoped_dir = joinPath(node_modules, name);
            const sub = directoryEntries(scoped_dir.asSlice());
            let j: usize = 0;
            while (j < sub.len) : (j += 1) {
                let full = ByteBuf.fromSlice(name);
                full.appendSlice("/");
                full.appendSlice(sub.sliceAt(j));
                packages.push(move full);
            }
        } else {
            packages.push(move ByteBuf.fromSlice(name));
        }
    }
    packages.sort();
    return packages;
}

fn parseManifest(directory: string, package_json: string, contents: string): PackageManifest {
    const raw = unsafe {
        Bun__Manifest__parsePackageJson(
            directory.ptr,
            directory.len,
            package_json.ptr,
            package_json.len,
            contents.ptr,
            contents.len,
        )
    };
    return PackageManifest{
        written_name: ByteBuf.fromRaw(raw.written_name),
        name: ByteBuf.fromRaw(raw.name),
        executables: BinEntryList.fromRaw(raw.bins_ptr, raw.bins_len, raw.bins_cap),
        has_module: raw.has_module,
        module: ByteBuf.fromRaw(raw.module),
        has_main: raw.has_main,
        main: ByteBuf.fromRaw(raw.main),
    };
}

fn findPackageExecutable(package_directory: string, executable_name: string): PackageExecutableResult {
    let package_json = joinPath(package_directory, "package.json");
    const contents_opt = readPackageJson(package_json.asSlice());
    if (contents_opt == null) {
        return PackageExecutableResult{ kind: .NoPackage };
    }
    const contents = contents_opt.?;
    let manifest = parseManifest(package_directory, package_json.asSlice(), contents.asSlice());
    const idx_opt = manifest.executables.positionByName(executable_name);
    if (idx_opt == null) {
        const names = manifest.executables.collectNames();
        return PackageExecutableResult{ kind: .NotProvided, executable_names: move names };
    }
    const removed = manifest.executables.swapRemove(idx_opt.?);
    let unused_name = ByteBuf.fromRaw(removed.name);
    * = unused_name.len;
    let written = ByteBuf.fromRaw(removed.written);
    const converted = convertedSpellingFromPortable(written.asSlice());
    const path = joinPath(package_directory, converted.asSlice());
    if (isOutside(package_directory, path.asSlice())) {
        return PackageExecutableResult{
            kind: .Failure,
            failure: EntryPointError{
                kind: .ExecutableOutsidePackage,
                package_json: package_json.take(),
                written: written.take(),
            },
        };
    }
    if (found := findFile(package_directory, path.asSlice())) {
        return PackageExecutableResult{ kind: .Found, found_path: move found };
    }
    return PackageExecutableResult{
        kind: .Failure,
        failure: EntryPointError{
            kind: .NamedFileMissing,
            field: .Bin,
            package_json: package_json.take(),
            written: written.take(),
        },
    };
}

fn findLinkedExecutable(node_modules: string, executable_name: string): LinkedExecutableResult {
    const bin_directory = joinPath(node_modules, ".bin");
    let launcher_opt: ByteBuf? = null;
    let i: usize = 0;
    while (i < LAUNCHER_SUFFIXES.len) : (i += 1) {
        let cand = ByteBuf.fromSlice(executable_name);
        cand.appendSlice(LAUNCHER_SUFFIXES[i]);
        if (hit := findFile(bin_directory.asSlice(), cand.asSlice())) {
            launcher_opt = hit;
            break;
        }
    }
    if (launcher_opt == null) {
        return LinkedExecutableResult{ ok: true, found: false };
    }
    const launcher = launcher_opt.?;
    if (target := readLink(launcher.asSlice())) {
        return LinkedExecutableResult{
            ok: true,
            found: true,
            path: joinPath(bin_directory.asSlice(), target.asSlice()),
        };
    }
    const pkgs = installedPackages(node_modules);
    let j: usize = 0;
    while (j < pkgs.len) : (j += 1) {
        const pkg_dir = joinPath(node_modules, pkgs.sliceAt(j));
        let res = findPackageExecutable(pkg_dir.asSlice(), executable_name);
        if (res.kind == .Failure) {
            return LinkedExecutableResult{ ok: false, failure: move res.failure };
        }
        if (res.kind == .Found) {
            return LinkedExecutableResult{ ok: true, found: true, path: res.found_path.take() };
        }
    }
    return LinkedExecutableResult{ ok: true, found: false };
}

fn findPackageEntryPoint(directory: string, move package_json: ByteBuf, contents: string): DefaultEntryPointResult {
    let pkg_json = move package_json;
    let manifest = parseManifest(directory, pkg_json.asSlice(), contents);
    let package_name = manifest.name.take();
    let has_exec = false;
    let exec_name = ByteBuf.empty();
    let exec_written = ByteBuf.empty();
    if (manifest.executables.len <= 1) {
        if (entry := manifest.executables.pop()) {
            has_exec = true;
            exec_name = ByteBuf.fromRaw(entry.name);
            exec_written = ByteBuf.fromRaw(entry.written);
        }
    } else {
        const idx_opt = manifest.executables.positionByName(package_name.asSlice());
        if (idx_opt == null) {
            return DefaultEntryPointResult{
                ok: false,
                failure: EntryPointError{
                    kind: .SeveralExecutables,
                    package_json: pkg_json.take(),
                    package_name: package_name.take(),
                    entries: manifest.executables.take(),
                },
            };
        }
        const entry = manifest.executables.swapRemove(idx_opt.?);
        has_exec = true;
        exec_name = ByteBuf.fromRaw(entry.name);
        exec_written = ByteBuf.fromRaw(entry.written);
    }

    let field: PackageField = .Bin;
    let executable_name = ByteBuf.empty();
    let written = ByteBuf.empty();
    if (has_exec) {
        field = .Bin;
        executable_name = exec_name.take();
        written = exec_written.take();
    } else if (manifest.has_module) {
        field = .Module;
        executable_name = package_name.take();
        written = manifest.module.take();
    } else if (manifest.has_main) {
        field = .Main;
        executable_name = package_name.take();
        written = manifest.main.take();
    } else {
        if (path := findIndexFile(directory)) {
            return DefaultEntryPointResult{
                ok: true,
                value: DefaultEntryPoint{
                    path: move path,
                    executable_name: package_name.take(),
                },
            };
        }
        return DefaultEntryPointResult{
            ok: false,
            failure: EntryPointError{
                kind: .NoEntryPointNamed,
                package_json: pkg_json.take(),
            },
        };
    }

    const converted = convertedSpellingFromPortable(written.asSlice());
    if (path := findFile(directory, converted.asSlice())) {
        return DefaultEntryPointResult{
            ok: true,
            value: DefaultEntryPoint{
                path: move path,
                executable_name: executable_name.take(),
            },
        };
    }
    return DefaultEntryPointResult{
        ok: false,
        failure: EntryPointError{
            kind: .NamedFileMissing,
            field: field,
            package_json: pkg_json.take(),
            written: written.take(),
        },
    };
}

pub fn findDefaultEntryPoint(working_directory: string): DefaultEntryPointResult {
    let package_json = joinPath(working_directory, "package.json");
    if (contents := readPackageJson(package_json.asSlice())) {
        return findPackageEntryPoint(working_directory, package_json.take(), contents.asSlice());
    }
    if (path := findIndexFile(working_directory)) {
        return DefaultEntryPointResult{
            ok: true,
            value: DefaultEntryPoint{
                path: move path,
                executable_name: ByteBuf.fromSlice(pathBasename(working_directory)),
            },
        };
    }
    if (parent := pathDirname(working_directory)) {
        const hit = unsafe { Bun__ScriptOrCommand__nearestPackageJson(parent.ptr, parent.len) };
        if (hit.found) {
            const dir = ByteBuf.fromRaw(hit.directory);
            let pkg = ByteBuf.fromRaw(hit.package_json);
            const contents = ByteBuf.fromRaw(hit.contents);
            return findPackageEntryPoint(dir.asSlice(), pkg.take(), contents.asSlice());
        }
    }
    return DefaultEntryPointResult{
        ok: false,
        failure: EntryPointError{
            kind: .NoProject,
            directory: ByteBuf.fromSlice(working_directory),
        },
    };
}

pub fn findNamedEntryPoint(working_directory: string, written: string): NamedEntryPointResult {
    if (!unsafe { Bun__Strings__isNpmPackageName(written.ptr, written.len) }) {
        return NamedEntryPointResult{ ok: true, value: NamedEntryPoint.asWritten() };
    }
    const path = joinPath(working_directory, written);
    const path_s = path.asSlice();
    const is_output = isNativeExecutable(path_s)
        || unsafe { Bun__StandaloneGraph__isProgramFile(path_s.ptr, path_s.len) };
    if (!is_output) {
        if (hit := findFile(working_directory, written)) {
            * = hit.len;
            return NamedEntryPointResult{ ok: true, value: NamedEntryPoint.asWritten() };
        }
    }
    if (src := findSourceFile(working_directory, written)) {
        return NamedEntryPointResult{ ok: true, value: NamedEntryPoint.fromSourceFile(move src) };
    }
    if (!is_output && unsafe {
        Bun__ScriptOrCommand__isRunnableFile(written.ptr, written.len, working_directory.ptr, working_directory.len)
    }) {
        return NamedEntryPointResult{ ok: true, value: NamedEntryPoint.asWritten() };
    }
    const executable_name = stripScope(written);
    const is_scoped = executable_name.len != written.len;
    let ancestor: string? = working_directory;
    while (dir := ancestor) {
        const node_modules = joinPath(dir, "node_modules");
        const pkg_dir = joinPath(node_modules.asSlice(), written);
        let pkg = findPackageExecutable(pkg_dir.asSlice(), executable_name);
        if (pkg.kind == .Failure) {
            return NamedEntryPointResult{ ok: false, failure: move pkg.failure };
        }
        if (pkg.kind == .Found) {
            return NamedEntryPointResult{
                ok: true,
                value: NamedEntryPoint.fromExecutable(DefaultEntryPoint{
                    path: pkg.found_path.take(),
                    executable_name: ByteBuf.fromSlice(executable_name),
                }),
            };
        }
        if (!is_scoped) {
            let linked = findLinkedExecutable(node_modules.asSlice(), executable_name);
            if (!linked.ok) {
                return NamedEntryPointResult{ ok: false, failure: move linked.failure };
            }
            if (linked.found) {
                return NamedEntryPointResult{
                    ok: true,
                    value: NamedEntryPoint.fromExecutable(DefaultEntryPoint{
                        path: linked.path.take(),
                        executable_name: ByteBuf.fromSlice(executable_name),
                    }),
                };
            }
        }
        if (pkg.kind == .NotProvided) {
            return NamedEntryPointResult{
                ok: true,
                value: NamedEntryPoint.fromLibrary(pkg.executable_names.take()),
            };
        }
        ancestor = pathDirname(dir);
    }
    return NamedEntryPointResult{ ok: true, value: NamedEntryPoint.asWritten() };
}

pub fn findPackageName(path: string): ByteBuf? {
    let dir_opt = pathDirname(path);
    while (dir := dir_opt) {
        const hit = unsafe { Bun__ScriptOrCommand__nearestPackageJson(dir.ptr, dir.len) };
        if (!hit.found) return null;
        const found = ByteBuf.fromRaw(hit.directory);
        const pkg_json = ByteBuf.fromRaw(hit.package_json);
        const contents = ByteBuf.fromRaw(hit.contents);
        let manifest = parseManifest(found.asSlice(), pkg_json.asSlice(), contents.asSlice());
        if (!manifest.written_name.isEmpty()) {
            return manifest.written_name.take();
        }
        dir_opt = pathDirname(found.asSlice());
    }
    return null;
}

pub fn isScriptWithoutExtension(working_directory: string, written: string): bool {
    const path = joinPath(working_directory, written);
    const path_s = path.asSlice();
    if (pathExtension(path_s).len != 0) return false;
    if (unsafe { Bun__Bundler__hasLoaderFromHashbang(path_s.ptr, path_s.len) }) return true;
    return isNamedByBin(path_s);
}

fn isNamedByBin(path: string): bool {
    const parent_opt = pathDirname(path);
    if (parent_opt == null) return false;
    const parent = parent_opt.?;
    const hit = unsafe { Bun__ScriptOrCommand__nearestPackageJson(parent.ptr, parent.len) };
    if (!hit.found) return false;
    const dir = ByteBuf.fromRaw(hit.directory);
    const pkg_json = ByteBuf.fromRaw(hit.package_json);
    const contents = ByteBuf.fromRaw(hit.contents);
    const manifest = parseManifest(dir.asSlice(), pkg_json.asSlice(), contents.asSlice());
    let i: usize = 0;
    while (i < manifest.executables.len) : (i += 1) {
        const conv = convertedSpellingFromPortable(manifest.executables.writtenAt(i));
        const candidate = joinPath(dir.asSlice(), conv.asSlice());
        if (std.mem.eql(u8, candidate.asSlice(), path)) return true;
    }
    return false;
}
