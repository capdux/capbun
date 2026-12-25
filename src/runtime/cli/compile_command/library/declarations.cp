// Source: bun-v1.5.0 src/runtime/cli/compile_command/library/declarations.rs | Eco: standalone

//! Placement, format naming, import rewriting, and emission of `.d.ts` declaration files.

pub type LogHandle = *!?;
pub type OutputFilesHandle = *!?;
pub type OutputFileHandle = *!?;
pub type DeclarationFileHandle = *!?;
pub type ImportHandle = *!?;
pub type DeclarationsBuilderHandle = *!?;
pub type LocationHandle = *!?;

pub const ESMODULE_MARKER: string = "export declare const __esModule: true;\n";
pub const NODE_MODULES_NEEDLE: string = "/node_modules/";

pub struct ExtPair {
    from: string,
    to: string,
}

pub const DECLARATION_EXTENSIONS: [8]ExtPair = [
    ExtPair{ from: ".tsx", to: ".d.ts" },
    ExtPair{ from: ".ts", to: ".d.ts" },
    ExtPair{ from: ".mts", to: ".d.mts" },
    ExtPair{ from: ".cts", to: ".d.cts" },
    ExtPair{ from: ".jsx", to: ".d.ts" },
    ExtPair{ from: ".js", to: ".d.ts" },
    ExtPair{ from: ".mjs", to: ".d.mts" },
    ExtPair{ from: ".cjs", to: ".d.cts" },
];

pub const JAVASCRIPT_EXTENSIONS: [4]ExtPair = [
    ExtPair{ from: ".d.ts", to: ".js" },
    ExtPair{ from: ".d.ts", to: ".jsx" },
    ExtPair{ from: ".d.mts", to: ".mjs" },
    ExtPair{ from: ".d.cts", to: ".cjs" },
];

/// Why a declaration file is written. Of two that have the same path, the one with the earlier reason keeps it.
pub enum Reason: u8 {
    /// `package.json` names it by its path.
    EntryPoint = 0,
    Bundled = 1,
    Imported = 2,
    None = 3,

    fn rank(): u8 {
        return @intFromEnum(_);
    }

    fn minWith(other: Reason): Reason {
        if (_.rank() <= other.rank()) return _;
        return other;
    }
}

pub enum Format: u8 {
    Esm = 0,
    Cjs = 1,
    Iife = 2,
}

pub enum ModuleFormat: u8 {
    Esm = 0,
    CommonJs = 1,
}

pub enum OriginKind: u8 {
    InOutdir = 0,
    Imported = 1,
    HandWritten = 2,
    DescribedAmbient = 3,
    DescribedGlobals = 4,
    DescribedJson = 5,
    Other = 6,
}

pub enum ExportKind: u8 {
    OwnValue = 0,
    Type = 1,
    ValueAsType = 2,
    ConstEnum = 3,
    ValueOfPackage = 4,
    Property = 5,
    Other = 6,
}

pub enum ImportKind: u8 {
    Normal = 0,
    Reference = 1,
}

pub enum ImportedDefault: u8 {
    None = 0,
    WholeModule = 1,
    Export = 2,
}

pub enum TargetKind: u8 {
    Source = 0,
    PackageNone = 1,
    PackageNamed = 2,
    Untyped = 3,
}

pub enum LostKind: u8 {
    Types = 0,
    Inherited = 1,
    Exports = 2,
}

pub enum UntypedKind: u8 {
    None = 0,
    Source = 1,
    Package = 2,
    Shorthand = 3,
    InstalledShorthand = 4,
    Loaded = 5,
    Unknown = 6,
}

pub enum WrittenKind: u8 {
    Keep = 0,
    Package = 1,
    Drop = 2,
    File = 3,
    JsonFile = 4,
}

pub enum OutputKind: u8 {
    EntryPoint = 0,
    Declaration = 1,
    Other = 2,
}

pub enum Loader: u8 {
    Js = 0,
    Jsx = 1,
    Ts = 2,
    Tsx = 3,
    Html = 4,
    Other = 5,

    fn isJavaScriptLike(): bool {
        return switch (_) {
            .Js, .Jsx, .Ts, .Tsx => true,
            .Html, .Other => false,
        };
    }
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct OptRawSlice {
    found: bool = false,
    slice: RawSlice = RawSlice{},
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
}

@c pub struct ExportEntryRaw {
    name: RawSlice,
    kind: u8,
}

@c pub struct ImportInfoRaw {
    start: u32,
    end: u32,
    kind: u8,
    default_kind: u8,
    target_kind: u8,
    target_pkg: RawSlice,
    source: RawSlice,
    untyped_kind: u8,
    untyped_path: RawSlice,
    untyped_name: RawSlice,
    location: LocationHandle,
    lost_kind: u8,
    lost_heir: RawSlice,
}

@c pub struct BundleInfoRaw {
    handle: OutputFileHandle,
    output_kind: u8,
    loader: u8,
    input_loader: u8,
    src_path: RawSlice,
    dest_path: RawSlice,
    exports_is_commonjs: bool,
    exports_has_more_names: bool,
}

@c pub struct WrittenImportRaw {
    kind: u8,
    value: RawSlice,
}

pub const ImportWriteCallback = *const fn (ctx: *!?, imp: ImportHandle, out: *WrittenImportRaw!) callconv(.c) void;

pub @c {
    fn Bun__Decls__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__Decls__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Decls__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__Decls__allocPlaced(cap: usize): ([*]PlacedRaw!)?;
    fn Bun__Decls__reallocPlaced(ptr: ([*]PlacedRaw!)?, old_cap: usize, new_cap: usize): ([*]PlacedRaw!)?;
    fn Bun__Decls__freePlaced(ptr: ([*]PlacedRaw!)?, cap: usize);

    fn Bun__Decls__allocSlices(cap: usize): ([*]RawBytes!)?;
    fn Bun__Decls__reallocSlices(ptr: ([*]RawBytes!)?, old_cap: usize, new_cap: usize): ([*]RawBytes!)?;
    fn Bun__Decls__freeSlices(ptr: ([*]RawBytes!)?, cap: usize);

    fn Bun__Decls__allocUsize(cap: usize): ([*]usize!)?;
    fn Bun__Decls__reallocUsize(ptr: ([*]usize!)?, old_cap: usize, new_cap: usize): ([*]usize!)?;
    fn Bun__Decls__freeUsize(ptr: ([*]usize!)?, cap: usize);

    fn Bun__Decls__topLevelDir(): RawSlice;
    fn Bun__Decls__findOwnNames(
        dir_ptr: ([*]const u8!)?, dir_len: usize,
        writes_pkg: bool,
        outdir_ptr: ([*]const u8!)?, outdir_len: usize,
        root_ptr: ([*]const u8!)?, root_len: usize,
        output_files: OutputFilesHandle,
        out_count: *usize!,
    ): ([*]RawBytes!)?;
    fn Bun__Decls__freeOwnNames(ptr: ([*]RawBytes!)?, count: usize);

    fn Bun__Decls__pathDirname(p_ptr: ([*]const u8!)?, p_len: usize): OptRawSlice;
    fn Bun__Decls__pathBasename(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__Decls__pathExtension(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__Decls__pathStripPrefix(p_ptr: ([*]const u8!)?, p_len: usize, pref_ptr: ([*]const u8!)?, pref_len: usize, out: *RawSlice!): bool;
    fn Bun__Decls__pathResolve2(a_ptr: ([*]const u8!)?, a_len: usize, b_ptr: ([*]const u8!)?, b_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__pathResolve3(a_ptr: ([*]const u8!)?, a_len: usize, b_ptr: ([*]const u8!)?, b_len: usize, c_ptr: ([*]const u8!)?, c_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__pathRelativePortable(from_ptr: ([*]const u8!)?, from_len: usize, to_ptr: ([*]const u8!)?, to_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__pathJoinPortable3(a_ptr: ([*]const u8!)?, a_len: usize, b_ptr: ([*]const u8!)?, b_len: usize, c_ptr: ([*]const u8!)?, c_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__pathToNative(p_ptr: ([*]const u8!)?, p_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__writeSanitizedParentDirs(rel_ptr: ([*]const u8!)?, rel_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__toPortableInPlace(ptr: ([*]u8!)?, len: usize);

    fn Bun__Decls__isDeclarationFileName(p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__Decls__getDeclarationFileExtension(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__Decls__isJavaScript(p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__Decls__isRelative(p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__Decls__hasTypes(p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__Decls__isIdentifier(s_ptr: ([*]const u8!)?, s_len: usize): bool;
    fn Bun__Decls__formatJsonStringUtf8(s_ptr: ([*]const u8!)?, s_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__quoteString(s_ptr: ([*]const u8!)?, s_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__mangleScopedPackage(spec_ptr: ([*]const u8!)?, spec_len: usize, out: *RawBytes!): bool;
    fn Bun__Decls__matchPattern(pat_ptr: ([*]const u8!)?, pat_len: usize, spec_ptr: ([*]const u8!)?, spec_len: usize): bool;
    fn Bun__Decls__packageAround(src_ptr: ([*]const u8!)?, src_len: usize, out_dir: *RawBytes!, out_pkg: *RawBytes!): bool;
    fn Bun__Decls__writtenByBuild(pkg_ptr: ([*]const u8!)?, pkg_len: usize, src_ptr: ([*]const u8!)?, src_len: usize, is_beside: bool, out: *RawBytes!): bool;

    fn Bun__Decls__fileOriginKind(f: DeclarationFileHandle): u8;
    fn Bun__Decls__fileInOutdirPath(f: DeclarationFileHandle): RawSlice;
    fn Bun__Decls__fileSource(f: DeclarationFileHandle): RawSlice;
    fn Bun__Decls__fileBesideSource(f: DeclarationFileHandle): RawSlice;
    fn Bun__Decls__fileEntryPointCount(f: DeclarationFileHandle): usize;
    fn Bun__Decls__fileEntryPointAt(f: DeclarationFileHandle, idx: usize): RawSlice;
    fn Bun__Decls__fileIsModule(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileIsInBundle(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileHasExportAssignment(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileDeclaresGlobals(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileAssignsUntypedImport(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileHasDefaultForModule(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileHasDefaultExport(f: DeclarationFileHandle): bool;
    fn Bun__Decls__fileText(f: DeclarationFileHandle): RawSlice;
    fn Bun__Decls__fileImportCount(f: DeclarationFileHandle): usize;
    fn Bun__Decls__fileImportHandleAt(f: DeclarationFileHandle, idx: usize): ImportHandle;
    fn Bun__Decls__fileImportInfoAt(f: DeclarationFileHandle, idx: usize, out: *ImportInfoRaw!): bool;
    fn Bun__Decls__fileSetImportTargetPackageNone(f: DeclarationFileHandle, idx: usize);
    fn Bun__Decls__fileExportCount(f: DeclarationFileHandle): usize;
    fn Bun__Decls__fileExportAt(f: DeclarationFileHandle, idx: usize, out: *ExportEntryRaw!): bool;
    fn Bun__Decls__fileHasAssignedName(f: DeclarationFileHandle, name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__Decls__fileAddDeclarationText(f: DeclarationFileHandle, text_ptr: ([*]const u8!)?, text_len: usize);
    fn Bun__Decls__fileCreateForwarding(src_ptr: ([*]const u8!)?, src_len: usize, builder: DeclarationsBuilderHandle): DeclarationFileHandle;
    fn Bun__Decls__fileDrop(f: DeclarationFileHandle);

    fn Bun__Decls__builderNew(): DeclarationsBuilderHandle;
    fn Bun__Decls__builderAdd(b: DeclarationsBuilderHandle, text_ptr: ([*]const u8!)?, text_len: usize);
    fn Bun__Decls__builderAddImport(b: DeclarationsBuilderHandle, before_ptr: ([*]const u8!)?, before_len: usize, src_ptr: ([*]const u8!)?, src_len: usize, after_ptr: ([*]const u8!)?, after_len: usize);
    fn Bun__Decls__builderDrop(b: DeclarationsBuilderHandle);

    fn Bun__Decls__writeImports(f: DeclarationFileHandle, module_format: u8, cb: ImportWriteCallback, ctx: *!?, out: *RawBytes!): bool;
    fn Bun__Decls__exportOnlyTheValue(ptr: ([*]u8!)?, len: usize, cap: usize, out: *RawBytes!): bool;
    fn Bun__Decls__outputFilesCount(list: OutputFilesHandle): usize;
    fn Bun__Decls__outputFileInfoAt(list: OutputFilesHandle, idx: usize, out: *BundleInfoRaw!): bool;
    fn Bun__Decls__bundleExportNameCount(b: OutputFileHandle): usize;
    fn Bun__Decls__bundleExportNameAt(b: OutputFileHandle, idx: usize): RawSlice;
    fn Bun__Decls__outputFilesPushDeclaration(list: OutputFilesHandle, path_ptr: ([*]const u8!)?, path_len: usize, text_ptr: ([*]const u8!)?, text_len: usize);

    fn Bun__Decls__logShouldWarn(log: LogHandle): bool;
    fn Bun__Decls__logAddMissingTypesWarn(
        log: LogHandle,
        text_ptr: ([*]const u8!)?, text_len: usize,
        loc: LocationHandle,
        note1_ptr: ([*]const u8!)?, note1_len: usize,
        note2_ptr: ([*]const u8!)?, note2_len: usize,
    );
    fn Bun__Decls__logAddMissingExportWarn(
        log: LogHandle,
        text_ptr: ([*]const u8!)?, text_len: usize,
        with_cjs_note: bool,
    );
}

fn rawToSlice(s: RawSlice): []const u8 {
    if (s.len == 0) return "";
    if (p := s.ptr) return unsafe { p[0..s.len] };
    return "";
}

fn rawBytesToSlice(raw: RawBytes): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) return unsafe { p[0..raw.len] };
    return "";
}

fn slicePtr(s: []const u8): ([*]const u8!)? {
    if (s.len == 0) return null;
    return s.ptr;
}

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn endsWithBytes(hay: []const u8, suffix: []const u8): bool {
    if (suffix.len > hay.len) return false;
    return bytesEq(hay[hay.len - suffix.len..], suffix);
}

fn startsWithBytes(hay: []const u8, prefix: []const u8): bool {
    if (prefix.len > hay.len) return false;
    return bytesEq(hay[0..prefix.len], prefix);
}

fn stripSuffixBytes(hay: []const u8, suffix: []const u8): ([]const u8)? {
    if (!endsWithBytes(hay, suffix)) return null;
    return hay[0..hay.len - suffix.len];
}

fn lastIndexOfByte(hay: []const u8, needle: u8): usize? {
    let i = hay.len;
    while (i > 0) {
        i -= 1;
        if (hay[i] == needle) return i;
    }
    return null;
}

fn lastIndexOfSubslice(hay: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || needle.len > hay.len) return null;
    let i = hay.len - needle.len + 1;
    while (i > 0) {
        i -= 1;
        if (bytesEq(hay[i..i + needle.len], needle)) return i;
    }
    return null;
}

fn asciiLowerByte(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn fromRaw(raw: RawBytes): ByteBuf {
        return ByteBuf{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    static fn copyFrom(bytes: []const u8): ByteBuf {
        let buf = ByteBuf{};
        buf.append(bytes);
        return buf;
    }

    static fn copyLowerAscii(bytes: []const u8): ByteBuf {
        let buf = ByteBuf{};
        buf.reserve(bytes.len);
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            buf.appendByte(asciiLowerByte(bytes[i]));
        }
        return buf;
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn reserve(*_, additional: usize): bool {
        const needed = _.len + additional;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 32 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (_.ptr == null)
            unsafe { Bun__Decls__allocBytes(new_cap) }
        else
            unsafe { Bun__Decls__reallocBytes(_.ptr, _.cap, new_cap) };
        if (next == null) return false;
        _.ptr = next;
        _.cap = new_cap;
        return true;
    }

    fn append(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.reserve(bytes.len)) return;
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len.._.len + bytes.len], bytes); }
            _.len += bytes.len;
        }
    }

    fn appendByte(*_, b: u8) {
        if (!_.reserve(1)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = b; }
            _.len += 1;
        }
    }

    fn appendUsize(*_, val: usize) {
        let tmp: [32]u8 = undefined;
        let n = val;
        let pos: usize = 32;
        if (n == 0) {
            _.appendByte('0');
            return;
        }
        while (n > 0) {
            pos -= 1;
            tmp[pos] = @intCast((n % 10) + '0');
            n /= 10;
        }
        _.append(tmp[pos..32]);
    }

    fn takeRaw(*_): RawBytes {
        const raw = RawBytes{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return raw;
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe { Bun__Decls__freeBytes(_.ptr, _.cap); }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// Owned set of byte slices with deterministic RAII cleanup.
pub struct ByteSet {
    ptr: ([*]RawBytes!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn contains(item: []const u8): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const entry = unsafe { p[i] };
                const s = rawBytesToSlice(entry);
                if (bytesEq(s, item)) return true;
            }
        }
        return false;
    }

    fn insert(*_, item: []const u8): bool {
        if (_.contains(item)) return false;
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            const next = if (_.ptr == null)
                unsafe { Bun__Decls__allocSlices(new_cap) }
            else
                unsafe { Bun__Decls__reallocSlices(_.ptr, _.cap, new_cap) };
            if (next == null) return false;
            _.ptr = next;
            _.cap = new_cap;
        }
        let copy = ByteBuf.copyFrom(item);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = copy.takeRaw(); }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn sliceAt(idx: usize): []const u8 {
        const p = _.ptr.?;
        const entry = unsafe { p[idx] };
        if (entry.len == 0) return "";
        if (ep := entry.ptr) return unsafe { ep[0..entry.len] };
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const e = unsafe { p[i] };
                if (e.ptr != null && e.cap > 0) {
                    unsafe { Bun__Decls__freeBytes(e.ptr, e.cap); }
                }
            }
            if (_.cap > 0) {
                unsafe { Bun__Decls__freeSlices(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// Owned list of `usize` with deterministic RAII cleanup.
pub struct UsizeList {
    ptr: ([*]usize!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn contains(val: usize): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                if (unsafe { p[i] } == val) return true;
            }
        }
        return false;
    }

    fn push(*_, val: usize): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            const next = if (_.ptr == null)
                unsafe { Bun__Decls__allocUsize(new_cap) }
            else
                unsafe { Bun__Decls__reallocUsize(_.ptr, _.cap, new_cap) };
            if (next == null) return false;
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = val; }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn pop(*_): usize? {
        if (_.len == 0) return null;
        _.len -= 1;
        const p = _.ptr.?;
        return unsafe { p[_.len] };
    }

    fn insertUnique(*_, val: usize): bool {
        if (_.contains(val)) return false;
        return _.push(val);
    }

    fn at(idx: usize): usize {
        const p = _.ptr.?;
        return unsafe { p[idx] };
    }

    fn set(*_, idx: usize, val: usize) {
        let p = _.ptr.?;
        unsafe { p[idx] = val; }
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe { Bun__Decls__freeUsize(_.ptr, _.cap); }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

@c pub struct PlacedRaw {
    path: RawBytes,
    file: DeclarationFileHandle,
    reason: u8,
    owns_file: bool,
}

/// Owned growable list of placed declaration files with RAII cleanup.
pub struct PlacedList {
    ptr: ([*]PlacedRaw!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, move path: ByteBuf, file: DeclarationFileHandle, reason: Reason, owns_file: bool): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            const next = if (_.ptr == null)
                unsafe { Bun__Decls__allocPlaced(new_cap) }
            else
                unsafe { Bun__Decls__reallocPlaced(_.ptr, _.cap, new_cap) };
            if (next == null) return false;
            _.ptr = next;
            _.cap = new_cap;
        }
        let mut_path = move path;
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe {
                p[_.len] = PlacedRaw{
                    path: mut_path.takeRaw(),
                    file: file,
                    reason: reason.rank(),
                    owns_file: owns_file,
                };
            }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn pathAt(idx: usize): []const u8 {
        const p = _.ptr.?;
        const raw = unsafe { p[idx].path };
        if (raw.len == 0) return "";
        if (rp := raw.ptr) return unsafe { rp[0..raw.len] };
        return "";
    }

    fn setPathAt(*_, idx: usize, move new_path: ByteBuf) {
        const p = _.ptr.?;
        const old = unsafe { p[idx].path };
        if (old.ptr != null && old.cap > 0) {
            unsafe { Bun__Decls__freeBytes(old.ptr, old.cap); }
        }
        let np = move new_path;
        unsafe { p[idx].path = np.takeRaw(); }
    }

    fn fileAt(idx: usize): DeclarationFileHandle {
        const p = _.ptr.?;
        return unsafe { p[idx].file };
    }

    fn reasonAt(idx: usize): Reason {
        const p = _.ptr.?;
        return @enumFromInt(unsafe { p[idx].reason });
    }

    fn setReasonAt(*_, idx: usize, reason: Reason) {
        const p = _.ptr.?;
        unsafe { p[idx].reason = reason.rank(); }
    }

    fn retainNonNone(*_) {
        if (_.ptr != null) {
            let p = _.ptr.?;
            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < _.len) : (read_idx += 1) {
                const entry = unsafe { p[read_idx] };
                const r: Reason = @enumFromInt(entry.reason);
                if (r != Reason.None) {
                    if (write_idx != read_idx) {
                        unsafe { p[write_idx] = entry; }
                    }
                    write_idx += 1;
                } else {
                    if (entry.path.ptr != null && entry.path.cap > 0) {
                        unsafe { Bun__Decls__freeBytes(entry.path.ptr, entry.path.cap); }
                    }
                    if (entry.owns_file && entry.file != null) {
                        unsafe { Bun__Decls__fileDrop(entry.file); }
                    }
                }
            }
            _.len = write_idx;
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const e = unsafe { p[i] };
                if (e.path.ptr != null && e.path.cap > 0) {
                    unsafe { Bun__Decls__freeBytes(e.path.ptr, e.path.cap); }
                }
                if (e.owns_file && e.file != null) {
                    unsafe { Bun__Decls__fileDrop(e.file); }
                }
            }
            if (_.cap > 0) {
                unsafe { Bun__Decls__freePlaced(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// RAII wrapper for `findOwnNames` result.
pub struct OwnNamesGuard {
    ptr: ([*]RawBytes!)? = null,
    count: usize = 0,

    fn sliceAt(idx: usize): []const u8 {
        const p = _.ptr.?;
        const e = unsafe { p[idx] };
        if (e.len == 0) return "";
        if (ep := e.ptr) return unsafe { ep[0..e.len] };
        return "";
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { Bun__Decls__freeOwnNames(_.ptr, _.count); }
        }
        _.ptr = null;
        _.count = 0;
    }
}

/// RAII guard for a `DeclarationsBuilderHandle`.
pub struct BuilderGuard {
    handle: DeclarationsBuilderHandle = null,

    fn add(text: []const u8) {
        if (_.handle != null && text.len > 0) {
            unsafe { Bun__Decls__builderAdd(_.handle, slicePtr(text), text.len); }
        }
    }

    fn addImport(before: []const u8, source: []const u8, after: []const u8) {
        if (_.handle != null) {
            unsafe {
                Bun__Decls__builderAddImport(
                    _.handle,
                    slicePtr(before), before.len,
                    slicePtr(source), source.len,
                    slicePtr(after), after.len,
                );
            }
        }
    }

    fn releaseHandle(*_): DeclarationsBuilderHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Decls__builderDrop(_.handle); }
        }
        _.handle = null;
    }
}

fn quoteBytes(s: []const u8): ByteBuf {
    let raw = RawBytes{};
    if (unsafe { Bun__Decls__quoteString(slicePtr(s), s.len, &raw) }) {
        return ByteBuf.fromRaw(raw);
    }
    return ByteBuf.copyFrom(s);
}

fn formatJsonString(s: []const u8): ByteBuf {
    let raw = RawBytes{};
    if (unsafe { Bun__Decls__formatJsonStringUtf8(slicePtr(s), s.len, &raw) }) {
        return ByteBuf.fromRaw(raw);
    }
    return ByteBuf.copyFrom(s);
}

fn quoteIfNotIdentifier(name: []const u8): ByteBuf {
    if (unsafe { Bun__Decls__isIdentifier(slicePtr(name), name.len) }) {
        return ByteBuf.copyFrom(name);
    }
    return formatJsonString(name);
}

fn pathDirname(p: []const u8): OptRawSlice {
    return unsafe { Bun__Decls__pathDirname(slicePtr(p), p.len) };
}

fn pathBasename(p: []const u8): []const u8 {
    return rawToSlice(unsafe { Bun__Decls__pathBasename(slicePtr(p), p.len) });
}

fn pathExtension(p: []const u8): []const u8 {
    return rawToSlice(unsafe { Bun__Decls__pathExtension(slicePtr(p), p.len) });
}

fn pathStripPrefix(p: []const u8, prefix: []const u8): bool {
    let out = RawSlice{};
    return unsafe { Bun__Decls__pathStripPrefix(slicePtr(p), p.len, slicePtr(prefix), prefix.len, &out) };
}

fn getDeclExt(p: []const u8): []const u8 {
    return rawToSlice(unsafe { Bun__Decls__getDeclarationFileExtension(slicePtr(p), p.len) });
}

/// Returns the declaration path for a source file, or null if unsupported.
pub fn declarationPath(source: []const u8): ByteBuf? {
    if (unsafe { Bun__Decls__isDeclarationFileName(slicePtr(source), source.len) }) {
        return ByteBuf.copyFrom(source);
    }
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        const pair = DECLARATION_EXTENSIONS[i];
        if (stem := stripSuffixBytes(source, pair.from)) {
            let out = ByteBuf.copyFrom(stem);
            out.append(pair.to);
            return out;
        }
    }
    return null;
}

/// Returns the `.d.ts`/`.d.mts`/`.d.cts` path beside a JS bundle file.
pub fn declarationPathBeside(javascript: []const u8): ByteBuf {
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const pair = JAVASCRIPT_EXTENSIONS[i];
        if (stem := stripSuffixBytes(javascript, pair.to)) {
            let out = ByteBuf.copyFrom(stem);
            out.append(pair.from);
            return out;
        }
    }
    let out = ByteBuf.copyFrom(javascript);
    out.append(".d.ts");
    return out;
}

/// The file that the declaration file at `path` declares, which is what an import names.
fn declaredPath(path: []const u8): ByteBuf {
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const pair = JAVASCRIPT_EXTENSIONS[i];
        if (stem := stripSuffixBytes(path, pair.from)) {
            let out = ByteBuf.copyFrom(stem);
            out.append(pair.to);
            return out;
        }
    }
    // `a.d.css.ts` declares `a.css`.
    if (name := stripSuffixBytes(path, ".ts")) {
        if (dot := lastIndexOfByte(name, '.')) {
            const stem = name[0..dot];
            const ext = name[dot..];
            if (base := stripSuffixBytes(stem, ".d")) {
                let out = ByteBuf.copyFrom(base);
                out.append(ext);
                return out;
            }
        }
    }
    return ByteBuf.copyFrom(path);
}

/// `../types/a` is `_.._/types/a`, as for the other files that the build writes. npm leaves `node_modules` out.
fn pathInside(root_directory: []const u8, path: []const u8): ByteBuf {
    let rel_raw = RawBytes{};
    * = unsafe { Bun__Decls__pathRelativePortable(slicePtr(root_directory), root_directory.len, slicePtr(path), path.len, &rel_raw) };
    const rel_buf = ByteBuf.fromRaw(rel_raw);
    let prefixed = ByteBuf.copyFrom("/");
    prefixed.append(rel_buf.slice());
    let inside = ByteBuf{};
    if (at := lastIndexOfSubslice(prefixed.slice(), NODE_MODULES_NEEDLE)) {
        inside.append("_node_modules/");
        inside.append(prefixed.slice()[at + NODE_MODULES_NEEDLE.len..]);
    } else {
        const tail = prefixed.slice()[1..];
        let san_raw = RawBytes{};
        if (unsafe { Bun__Decls__writeSanitizedParentDirs(slicePtr(tail), tail.len, &san_raw) }) {
            const san_buf = ByteBuf.fromRaw(san_raw);
            inside.append(san_buf.slice());
        }
    }
    if (inside.ptr != null && inside.len > 0) {
        unsafe { Bun__Decls__toPortableInPlace(inside.ptr, inside.len); }
    }
    return inside;
}

/// `tsconfig.json` can include `outdir`, and then the next build finds each global twice.
pub fn nameSource(text: *ByteBuf, written_at: []const u8, source: []const u8, is_beside_bundle: bool) {
    const cwd = rawToSlice(unsafe { Bun__Decls__topLevelDir() });
    let pkg_dir_raw = RawBytes{};
    let pkg_raw = RawBytes{};
    * = unsafe { Bun__Decls__packageAround(slicePtr(source), source.len, &pkg_dir_raw, &pkg_raw) };
    const pkg_dir = ByteBuf.fromRaw(pkg_dir_raw);
    const pkg = ByteBuf.fromRaw(pkg_raw);

    let resolved_pkg_raw = RawBytes{};
    * = unsafe { Bun__Decls__pathResolve2(slicePtr(cwd), cwd.len, slicePtr(pkg_dir.slice()), pkg_dir.len, &resolved_pkg_raw) };
    const resolved_pkg = ByteBuf.fromRaw(resolved_pkg_raw);

    const is_in_project = pathStripPrefix(written_at, cwd) || pathStripPrefix(written_at, resolved_pkg.slice());
    if (!is_in_project) return;

    const dir_opt = pathDirname(written_at);
    const dir = if (dir_opt.found) rawToSlice(dir_opt.slice) else "";
    let rel_raw = RawBytes{};
    * = unsafe { Bun__Decls__pathRelativePortable(slicePtr(dir), dir.len, slicePtr(source), source.len, &rel_raw) };
    const rel_src = ByteBuf.fromRaw(rel_raw);

    if (!text.isEmpty() && !endsWithBytes(text.slice(), "\n")) {
        text.appendByte('\n');
    }
    let marker_raw = RawBytes{};
    if (unsafe { Bun__Decls__writtenByBuild(slicePtr(pkg.slice()), pkg.len, slicePtr(rel_src.slice()), rel_src.len, is_beside_bundle, &marker_raw) }) {
        const marker = ByteBuf.fromRaw(marker_raw);
        text.append(marker.slice());
    }
    text.appendByte('\n');
}

fn sourceOfBundle(bundle: BundleInfoRaw): ByteBuf {
    const cwd = rawToSlice(unsafe { Bun__Decls__topLevelDir() });
    const src = rawToSlice(bundle.src_path);
    let raw = RawBytes{};
    * = unsafe { Bun__Decls__pathResolve2(slicePtr(cwd), cwd.len, slicePtr(src), src.len, &raw) };
    return ByteBuf.fromRaw(raw);
}

fn findPlacedBySource(placed: PlacedList, source: []const u8): usize? {
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        const f_src = rawToSlice(unsafe { Bun__Decls__fileSource(placed.fileAt(i)) });
        if (bytesEq(f_src, source)) return i;
    }
    return null;
}

fn findReachable(placed: PlacedList, root_only_entry: bool): UsizeList {
    let pending = UsizeList{};
    let reachable = UsizeList{};
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        const r = placed.reasonAt(i);
        const is_root = if (root_only_entry) r == Reason.EntryPoint else r != Reason.None;
        if (is_root) {
            * = pending.push(i);
            * = reachable.insertUnique(i);
        }
    }
    while (importer := pending.pop()) {
        const f = placed.fileAt(importer);
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) {
                const src = rawToSlice(info.source);
                if (src.len > 0) {
                    if (idx := findPlacedBySource(placed, src)) {
                        if (reachable.insertUnique(idx)) {
                            * = pending.push(idx);
                        }
                    }
                }
            }
        }
    }
    return reachable;
}

fn keepOwnNames(placed: *PlacedList, names: OwnNamesGuard, root_directory: []const u8) {
    let earlier = ByteSet{};
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        const f = placed.fileAt(i);
        const origin: OriginKind = @enumFromInt(unsafe { Bun__Decls__fileOriginKind(f) });
        if (origin == OriginKind.HandWritten && placed.reasonAt(i) == Reason.None) {
            * = earlier.insert(rawToSlice(unsafe { Bun__Decls__fileSource(f) }));
        }
    }
    i = 0;
    while (i < placed.len) : (i += 1) {
        const f = placed.fileAt(i);
        const text = rawToSlice(unsafe { Bun__Decls__fileText(f) });
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (!unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) continue;
            const kind: ImportKind = @enumFromInt(info.kind);
            if (kind == ImportKind.Reference) continue;
            const src = rawToSlice(info.source);
            if (src.len == 0 || !earlier.contains(src)) continue;
            const start = @as(usize, info.start) + 1;
            const end = @as(usize, info.end) - 1;
            if (start > end || end > text.len) continue;
            const specifier = text[start..end];
            if (unsafe { Bun__Decls__isRelative(slicePtr(specifier), specifier.len) }) continue;
            const is_source = pathStripPrefix(src, root_directory);
            let k: usize = 0;
            while (k < names.count) : (k += 1) {
                const name = names.sliceAt(k);
                const matches = bytesEq(name, specifier) || (!is_source && unsafe { Bun__Decls__matchPattern(slicePtr(name), name.len, slicePtr(specifier), specifier.len) });
                if (matches) {
                    unsafe { Bun__Decls__fileSetImportTargetPackageNone(f, j); }
                    break;
                }
            }
        }
    }
}

fn keepWhatIsImported(placed: *PlacedList) {
    const reachable = findReachable(placed.*, false);
    let i: usize = 0;
    while (i < reachable.len) : (i += 1) {
        const idx = reachable.at(i);
        placed.setReasonAt(idx, placed.reasonAt(idx).minWith(Reason.Imported));
    }
    placed.retainNonNone();
}

fn hidesValues(file: DeclarationFileHandle, bundle: BundleInfoRaw, format: Format): bool {
    if (format != Format.Cjs || bundle.exports_is_commonjs) return false;
    const count = unsafe { Bun__Decls__fileExportCount(file) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let exp = ExportEntryRaw{ name: RawSlice{}, kind: 0 };
        if (unsafe { Bun__Decls__fileExportAt(file, i, &exp) }) {
            const k: ExportKind = @enumFromInt(exp.kind);
            if (k == ExportKind.ValueAsType) return true;
        }
    }
    return false;
}

fn findMissing(file: DeclarationFileHandle, bundle: BundleInfoRaw, format: Format): ByteSet {
    let names = ByteSet{};
    const b_count = unsafe { Bun__Decls__bundleExportNameCount(bundle.handle) };
    let i: usize = 0;
    while (i < b_count) : (i += 1) {
        * = names.insert(rawToSlice(unsafe { Bun__Decls__bundleExportNameAt(bundle.handle, i) }));
    }
    let missing = ByteSet{};
    const e_count = unsafe { Bun__Decls__fileExportCount(file) };
    i = 0;
    while (i < e_count) : (i += 1) {
        let exp = ExportEntryRaw{ name: RawSlice{}, kind: 0 };
        if (!unsafe { Bun__Decls__fileExportAt(file, i, &exp) }) continue;
        const name = rawToSlice(exp.name);
        const kind: ExportKind = @enumFromInt(exp.kind);
        let is_miss = false;
        if (kind == ExportKind.Type || kind == ExportKind.ValueAsType || kind == ExportKind.ConstEnum) {
            is_miss = false;
        } else if (format == Format.Iife || (format == Format.Cjs && bundle.exports_is_commonjs)) {
            is_miss = false;
        } else if (format == Format.Cjs && bytesEq(name, "module.exports")) {
            is_miss = true;
        } else if (kind == ExportKind.ValueOfPackage && bundle.exports_has_more_names) {
            is_miss = false;
        } else if (format == Format.Cjs && bundle.exports_has_more_names) {
            is_miss = false;
        } else {
            is_miss = !names.contains(name);
        }
        if (is_miss) {
            * = missing.insert(name);
        }
    }
    return missing;
}

fn bundleHasExportName(bundle: BundleInfoRaw, target: []const u8): bool {
    const count = unsafe { Bun__Decls__bundleExportNameCount(bundle.handle) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (bytesEq(rawToSlice(unsafe { Bun__Decls__bundleExportNameAt(bundle.handle, i) }), target)) {
            return true;
        }
    }
    return false;
}

fn forwardDeclarations(
    has_types_idx: bool,
    types_file: DeclarationFileHandle,
    types_path: []const u8,
    missing: ByteSet,
    bundle: BundleInfoRaw,
    format: Format,
): BuilderGuard {
    let builder = BuilderGuard{ handle: unsafe { Bun__Decls__builderNew() } };
    const is_assigned = format == Format.Cjs && bundle.exports_is_commonjs;
    const is_mod = has_types_idx && unsafe { Bun__Decls__fileIsModule(types_file) };
    if (!is_mod) {
        if (has_types_idx) {
            const src = rawToSlice(unsafe { Bun__Decls__fileSource(types_file) });
            builder.addImport("import ", src, ";\n");
        }
        const b_count = unsafe { Bun__Decls__bundleExportNameCount(bundle.handle) };
        let joined = ByteBuf{};
        let i: usize = 0;
        while (i < b_count) : (i += 1) {
            if (i > 0) joined.append(", ");
            joined.append("value as ");
            const q = quoteIfNotIdentifier(rawToSlice(unsafe { Bun__Decls__bundleExportNameAt(bundle.handle, i) }));
            joined.append(q.slice());
        }
        if (b_count > 0) {
            builder.add("declare const value: any;\n");
        }
        if (is_assigned) {
            builder.add("export = value;\n");
        } else if (b_count == 0) {
            builder.add("export {};\n");
        } else {
            let line = ByteBuf.copyFrom("export { ");
            line.append(joined.slice());
            line.append(" };\n");
            builder.add(line.slice());
        }
        return builder;
    }

    const file_src = rawToSlice(unsafe { Bun__Decls__fileSource(types_file) });
    const has_export_assignment = unsafe { Bun__Decls__fileHasExportAssignment(types_file) };
    let default_expr: string = "";
    if (bundle.exports_is_commonjs && unsafe { Bun__Decls__fileHasDefaultForModule(types_file) }) {
        default_expr = "value.default";
    } else if (bundle.exports_is_commonjs || (has_export_assignment && bundleHasExportName(bundle, "default"))) {
        default_expr = "value";
    } else if (format != Format.Cjs && endsWithBytes(types_path, ".d.cts") && unsafe { Bun__Decls__fileHasDefaultExport(types_file) }) {
        default_expr = "value.default";
    }
    if (default_expr.len > 0) {
        const kw: string = if (is_assigned) "=" else "default";
        builder.addImport("import value = require(", file_src, ");\n");
        let line = ByteBuf.copyFrom("export ");
        line.append(kw);
        line.append(" ");
        line.append(default_expr);
        line.append(";\n");
        builder.add(line.slice());
    }
    if (is_assigned) return builder;

    const has_star = !bundle.exports_is_commonjs
        && !has_export_assignment
        && !hidesValues(types_file, bundle, format)
        && !missing.contains("module.exports");
    if (has_star) {
        builder.addImport("export * from ", file_src, ";\n");
    }

    let values_joined = ByteBuf{};
    let types_joined = ByteBuf{};
    const exp_count = unsafe { Bun__Decls__fileExportCount(types_file) };
    let i: usize = 0;
    while (i < exp_count) : (i += 1) {
        let exp = ExportEntryRaw{ name: RawSlice{}, kind: 0 };
        if (!unsafe { Bun__Decls__fileExportAt(types_file, i, &exp) }) continue;
        const name = rawToSlice(exp.name);
        const kind: ExportKind = @enumFromInt(exp.kind);
        const is_miss = missing.contains(name);
        if (bytesEq(name, "default") && default_expr.len > 0) continue;
        if (is_miss && kind == ExportKind.Property) continue;
        if (is_miss && bytesEq(name, "module.exports")) continue;
        if (!is_miss && has_star && !bytesEq(name, "default")) continue;
        const q = quoteIfNotIdentifier(name);
        if (is_miss || kind == ExportKind.Type || kind == ExportKind.ValueAsType) {
            if (!types_joined.isEmpty()) types_joined.append(", ");
            types_joined.append(q.slice());
        } else {
            if (!values_joined.isEmpty()) values_joined.append(", ");
            values_joined.append(q.slice());
        }
    }
    if (!values_joined.isEmpty()) {
        let before = ByteBuf.copyFrom("export { ");
        before.append(values_joined.slice());
        before.append(" } from ");
        builder.addImport(before.slice(), file_src, ";\n");
    }
    if (!types_joined.isEmpty()) {
        let before = ByteBuf.copyFrom("export type { ");
        before.append(types_joined.slice());
        before.append(" } from ");
        builder.addImport(before.slice(), file_src, ";\n");
    }
    return builder;
}

fn fileHasEntryPoint(file: DeclarationFileHandle, target: []const u8): bool {
    const count = unsafe { Bun__Decls__fileEntryPointCount(file) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (bytesEq(rawToSlice(unsafe { Bun__Decls__fileEntryPointAt(file, i) }), target)) {
            return true;
        }
    }
    return false;
}

fn fileHasOtherOwnValue(file: DeclarationFileHandle): bool {
    const count = unsafe { Bun__Decls__fileExportCount(file) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let exp = ExportEntryRaw{ name: RawSlice{}, kind: 0 };
        if (unsafe { Bun__Decls__fileExportAt(file, i, &exp) }) {
            const k: ExportKind = @enumFromInt(exp.kind);
            if (k == ExportKind.OwnValue && !bytesEq(rawToSlice(exp.name), "default")) {
                return true;
            }
        }
    }
    return false;
}

fn placeBesideBundles(
    placed: *PlacedList,
    bundles: []const BundleInfoRaw,
    format: Format,
    log: LogHandle,
) {
    let imported = ByteSet{};
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        const f = placed.fileAt(i);
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) {
                const src = rawToSlice(info.source);
                if (src.len > 0) * = imported.insert(src);
            }
        }
        if (placed.reasonAt(i) == Reason.EntryPoint) {
            placed.setReasonAt(i, Reason.Bundled);
        }
    }

    let b_idx: usize = 0;
    while (b_idx < bundles.len) : (b_idx += 1) {
        const bundle = bundles[b_idx];
        const source = sourceOfBundle(bundle);
        const dest_raw = rawToSlice(bundle.dest_path);
        let output_raw = RawBytes{};
        * = unsafe { Bun__Decls__pathJoinPortable3(slicePtr(dest_raw), dest_raw.len, null, 0, null, 0, &output_raw) };
        const output = ByteBuf.fromRaw(output_raw);
        let path = declarationPathBeside(output.slice());

        let found_idx: usize? = null;
        let pi: usize = 0;
        while (pi < placed.len) : (pi += 1) {
            if (fileHasEntryPoint(placed.fileAt(pi), source.slice())) {
                found_idx = pi;
                break;
            }
        }

        let missing = ByteSet{};
        if (idx := found_idx) {
            missing = findMissing(placed.fileAt(idx), bundle, format);
        }

        let is_declared = true;
        if (idx := found_idx) {
            const origin: OriginKind = @enumFromInt(unsafe { Bun__Decls__fileOriginKind(placed.fileAt(idx)) });
            if (origin == OriginKind.DescribedJson) is_declared = false;
        }
        if (missing.len > 0 && is_declared) {
            const q_out = quoteBytes(output.slice());
            const q_first = quoteBytes(missing.sliceAt(0));
            let msg = ByteBuf.copyFrom(q_out.slice());
            msg.append(" does not export ");
            msg.append(q_first.slice());
            if (missing.len > 1) {
                msg.append(" and ");
                msg.appendUsize(missing.len - 1);
                msg.append(" more");
            }
            msg.append(", which its types declare");
            const in_loader: Loader = @enumFromInt(bundle.input_loader);
            unsafe {
                Bun__Decls__logAddMissingExportWarn(
                    log,
                    slicePtr(msg.slice()), msg.len,
                    bundle.exports_is_commonjs && in_loader.isJavaScriptLike(),
                );
            }
        }

        let is_marked = false;
        if (format == Format.Cjs) {
            if (bundle.exports_is_commonjs) {
                if (idx := found_idx) {
                    const tf = placed.fileAt(idx);
                    is_marked = unsafe { Bun__Decls__fileHasAssignedName(tf, "__esModule".ptr, 10) }
                        && unsafe { Bun__Decls__fileHasAssignedName(tf, "default".ptr, 7) };
                }
            } else {
                is_marked = bundleHasExportName(bundle, "default");
            }
        }

        let reuse = false;
        let reuse_has_other = false;
        if (idx := found_idx) {
            const tf = placed.fileAt(idx);
            const tf_src = rawToSlice(unsafe { Bun__Decls__fileSource(tf) });
            reuse_has_other = fileHasOtherOwnValue(tf);
            if (format == Format.Iife) {
                reuse = true;
            } else if (placed.reasonAt(idx) != Reason.EntryPoint
                && unsafe { Bun__Decls__fileIsModule(tf) }
                && missing.len == 0
                && !hidesValues(tf, bundle, format)
                && !unsafe { Bun__Decls__fileHasDefaultForModule(tf) }
                && (format == Format.Cjs || !endsWithBytes(placed.pathAt(idx), ".d.cts"))
                && (bundle.exports_is_commonjs || !unsafe { Bun__Decls__fileHasExportAssignment(tf) })
                && (!is_marked || reuse_has_other || !imported.contains(tf_src)))
            {
                reuse = true;
            }
        }

        if (reuse) {
            const idx = found_idx.?;
            const tf = placed.fileAt(idx);
            if (is_marked && !reuse_has_other) {
                unsafe { Bun__Decls__fileAddDeclarationText(tf, ESMODULE_MARKER.ptr, ESMODULE_MARKER.len); }
            }
            placed.setPathAt(idx, move path);
            placed.setReasonAt(idx, Reason.EntryPoint);
        } else {
            const has_t = found_idx != null;
            const tf = if (idx := found_idx) placed.fileAt(idx) else null;
            const tp = if (idx := found_idx) placed.pathAt(idx) else "";
            let forwarding = forwardDeclarations(has_t, tf, tp, missing, bundle, format);
            if (is_marked && !bundle.exports_is_commonjs) {
                forwarding.add(ESMODULE_MARKER);
            }
            let star_src = ByteBuf.copyFrom(source.slice());
            star_src.appendByte('*');
            const new_file = unsafe {
                Bun__Decls__fileCreateForwarding(
                    slicePtr(star_src.slice()), star_src.len,
                    forwarding.releaseHandle(),
                )
            };
            * = placed.push(move path, new_file, Reason.EntryPoint, true);
        }
    }
}

fn nameByFormat(placed: *PlacedList, bundles: []const BundleInfoRaw, has_format: bool, format: Format) {
    let whole_mod = ByteSet{};
    let export_mod = ByteSet{};
    let whole = ByteSet{};
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        const f = placed.fileAt(i);
        if (unsafe { Bun__Decls__fileHasExportAssignment(f) }) {
            * = whole.insert(rawToSlice(unsafe { Bun__Decls__fileSource(f) }));
        }
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (!unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) continue;
            const src = rawToSlice(info.source);
            if (src.len == 0) continue;
            const def_k: ImportedDefault = @enumFromInt(info.default_kind);
            if (def_k == ImportedDefault.WholeModule) * = whole_mod.insert(src);
            if (def_k == ImportedDefault.Export) * = export_mod.insert(src);
        }
    }

    let assigning = ByteSet{};
    let b_idx: usize = 0;
    while (b_idx < bundles.len) : (b_idx += 1) {
        if (bundles[b_idx].exports_is_commonjs) {
            const bundle_src = sourceOfBundle(bundles[b_idx]);
            * = assigning.insert(bundle_src.slice());
        }
    }

    let commonjs = ByteSet{};
    i = 0;
    while (i < whole_mod.len) : (i += 1) {
        const mod_src = whole_mod.sliceAt(i);
        if (!export_mod.contains(mod_src)) * = commonjs.insert(mod_src);
    }

    let prev_count: usize = 0xFFFF_FFFF_FFFF_FFFF;
    while (prev_count != commonjs.len) {
        prev_count = commonjs.len;
        i = 0;
        while (i < placed.len) : (i += 1) {
            const f = placed.fileAt(i);
            const keeps = !has_format && placed.reasonAt(i) == Reason.EntryPoint;
            let is_cjs = false;
            if (keeps) {
                is_cjs = endsWithBytes(placed.pathAt(i), ".d.cts");
            } else {
                const src = rawToSlice(unsafe { Bun__Decls__fileSource(f) });
                if (commonjs.contains(src) || unsafe { Bun__Decls__fileHasExportAssignment(f) }) {
                    is_cjs = true;
                } else {
                    const ep_count = unsafe { Bun__Decls__fileEntryPointCount(f) };
                    let k: usize = 0;
                    while (k < ep_count) : (k += 1) {
                        if (assigning.contains(rawToSlice(unsafe { Bun__Decls__fileEntryPointAt(f, k) }))) {
                            is_cjs = true;
                            break;
                        }
                    }
                }
                if (!is_cjs) {
                    const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
                    let j: usize = 0;
                    while (j < imp_count) : (j += 1) {
                        let info = ImportInfoRaw{
                            start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                            target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                            untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                            lost_kind: 0, lost_heir: RawSlice{},
                        };
                        if (unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) {
                            const def_k: ImportedDefault = @enumFromInt(info.default_kind);
                            const isrc = rawToSlice(info.source);
                            if (def_k == ImportedDefault.Export && isrc.len > 0 && commonjs.contains(isrc) && !whole.contains(isrc)) {
                                is_cjs = true;
                                break;
                            }
                        }
                    }
                }
            }
            if (is_cjs) {
                * = commonjs.insert(rawToSlice(unsafe { Bun__Decls__fileSource(f) }));
                const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
                let j: usize = 0;
                while (j < imp_count) : (j += 1) {
                    let info = ImportInfoRaw{
                        start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                        target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                        untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                        lost_kind: 0, lost_heir: RawSlice{},
                    };
                    if (unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) {
                        const isrc = rawToSlice(info.source);
                        if (isrc.len > 0) * = commonjs.insert(isrc);
                    }
                }
            }
        }
    }

    let of_bundles_buf = ByteBuf{};
    let has_of_bundles = false;
    if (bundles.len > 0) {
        const beside = declarationPathBeside(rawToSlice(bundles[0].dest_path));
        of_bundles_buf = ByteBuf.copyFrom(getDeclExt(beside.slice()));
        has_of_bundles = true;
    }

    i = 0;
    while (i < placed.len) : (i += 1) {
        const f = placed.fileAt(i);
        const keeps = !has_format && placed.reasonAt(i) == Reason.EntryPoint;
        if (keeps) continue;
        const src = rawToSlice(unsafe { Bun__Decls__fileSource(f) });
        if (!unsafe { Bun__Decls__fileIsModule(f) } && !whole.contains(src)) continue;
        let new_ext: ([]const u8)? = null;
        if (commonjs.contains(src) && (!has_format || format != Format.Cjs)) {
            new_ext = ".d.cts";
        } else if (has_of_bundles) {
            new_ext = of_bundles_buf.slice();
        }
        if (ext := new_ext) {
            const cur_path = placed.pathAt(i);
            const old_ext = getDeclExt(cur_path);
            let is_known = false;
            let k: usize = 0;
            while (k < 4) : (k += 1) {
                if (bytesEq(JAVASCRIPT_EXTENSIONS[k].from, old_ext)) {
                    is_known = true;
                    break;
                }
            }
            if (is_known) {
                let np = ByteBuf.copyFrom(cur_path[0..cur_path.len - old_ext.len]);
                np.append(ext);
                placed.setPathAt(i, move np);
            } else if (!bytesEq(ext, ".d.ts")) {
                let np = declaredPath(cur_path);
                np.append(ext);
                placed.setPathAt(i, move np);
            }
        }
    }
}

fn makePathsUnique(placed: *PlacedList, kept: ByteSet) {
    let order = UsizeList{};
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        * = order.push(i);
    }
    // Stable insertion sort by `reason` rank.
    let a: usize = 1;
    while (a < order.len) : (a += 1) {
        const key_idx = order.at(a);
        const key_rank = placed.reasonAt(key_idx).rank();
        let b = a;
        while (b > 0 && placed.reasonAt(order.at(b - 1)).rank() > key_rank) {
            order.set(b, order.at(b - 1));
            b -= 1;
        }
        order.set(b, key_idx);
    }

    let taken = ByteSet{};
    i = 0;
    while (i < kept.len) : (i += 1) {
        const low = ByteBuf.copyLowerAscii(kept.sliceAt(i));
        * = taken.insert(low.slice());
    }

    i = 0;
    while (i < order.len) : (i += 1) {
        const idx = order.at(i);
        const reason = placed.reasonAt(idx);
        const cur = placed.pathAt(idx);
        const ext = ByteBuf.copyFrom(getDeclExt(cur));
        const stem = ByteBuf.copyFrom(cur[0..cur.len - ext.len]);
        let candidate = ByteBuf.copyFrom(cur);
        let count: usize = 1;
        while (true) {
            const low = ByteBuf.copyLowerAscii(candidate.slice());
            if (taken.insert(low.slice()) || reason == Reason.EntryPoint) {
                break;
            }
            count += 1;
            candidate = ByteBuf.copyFrom(stem.slice());
            candidate.appendByte('-');
            candidate.appendUsize(count);
            candidate.append(ext.slice());
        }
        if (count > 1) {
            placed.setPathAt(idx, move candidate);
        }
    }
}

fn howToAddTypes(
    kind: UntypedKind,
    untyped_path: []const u8,
    untyped_name: []const u8,
    specifier: []const u8,
    is_asset: bool,
): ByteBuf? {
    const cwd = rawToSlice(unsafe { Bun__Decls__topLevelDir() });
    if (kind == UntypedKind.Source) {
        const beside = declarationPathBeside(untyped_path);
        let nat_raw = RawBytes{};
        * = unsafe { Bun__Decls__pathToNative(slicePtr(beside.slice()), beside.len, &nat_raw) };
        const nat = ByteBuf.fromRaw(nat_raw);
        let rel_raw = RawBytes{};
        * = unsafe { Bun__Decls__pathRelativePortable(slicePtr(cwd), cwd.len, slicePtr(nat.slice()), nat.len, &rel_raw) };
        const rel = ByteBuf.fromRaw(rel_raw);
        const q = quoteBytes(rel.slice());
        let out = ByteBuf.copyFrom("Write the types in ");
        out.append(q.slice());
        out.append(", or turn on \"allowJs\" in tsconfig.json");
        return out;
    }
    if (kind == UntypedKind.Package) {
        let mangled_raw = RawBytes{};
        * = unsafe { Bun__Decls__mangleScopedPackage(slicePtr(specifier), specifier.len, &mangled_raw) };
        const mangled = ByteBuf.fromRaw(mangled_raw);
        const q = quoteBytes(specifier);
        let out = ByteBuf.copyFrom("Run \"bun add -d @types/");
        out.append(mangled.slice());
        out.append("\" if that exists, or write the types in a .d.ts file: declare module ");
        out.append(q.slice());
        out.append(" { ... }");
        return out;
    }
    if (kind == UntypedKind.Shorthand) {
        let nat_raw = RawBytes{};
        * = unsafe { Bun__Decls__pathToNative(slicePtr(untyped_path), untyped_path.len, &nat_raw) };
        const nat = ByteBuf.fromRaw(nat_raw);
        let rel_raw = RawBytes{};
        * = unsafe { Bun__Decls__pathRelativePortable(slicePtr(cwd), cwd.len, slicePtr(nat.slice()), nat.len, &rel_raw) };
        const rel = ByteBuf.fromRaw(rel_raw);
        const q_path = quoteBytes(rel.slice());
        const q_name = quoteBytes(untyped_name);
        let out = ByteBuf.copyFrom(q_path.slice());
        out.append(" declares it without types. Write them there: declare module ");
        out.append(q_name.slice());
        out.append(" { ... }");
        return out;
    }
    if (kind == UntypedKind.InstalledShorthand || kind == UntypedKind.Loaded) {
        return ByteBuf.copyFrom("Import it, and export a constant that has a type");
    }
    if (kind == UntypedKind.Unknown) {
        if (is_asset) {
            let pat = ByteBuf.copyFrom("*");
            pat.append(pathExtension(specifier));
            const q = quoteBytes(pat.slice());
            let out = ByteBuf.copyFrom("Write the types in a .d.ts file: declare module ");
            out.append(q.slice());
            out.append(" { ... }");
            return out;
        }
        if (unsafe { Bun__Decls__isRelative(slicePtr(specifier), specifier.len) }) {
            return null;
        }
        const q = quoteBytes(specifier);
        let out = ByteBuf.copyFrom("Write the types in a .d.ts file: declare module ");
        out.append(q.slice());
        out.append(" { ... }");
        return out;
    }
    return null;
}

fn warnAboutMissingTypes(placed: PlacedList, log: LogHandle) {
    if (!unsafe { Bun__Decls__logShouldWarn(log) }) return;
    let paths = ByteSet{};
    let i: usize = 0;
    while (i < placed.len) : (i += 1) {
        * = paths.insert(placed.pathAt(i));
    }
    let warned = ByteSet{};
    const reachable = findReachable(placed, true);
    i = 0;
    while (i < reachable.len) : (i += 1) {
        const idx = reachable.at(i);
        const path = placed.pathAt(idx);
        const f = placed.fileAt(idx);
        const text = rawToSlice(unsafe { Bun__Decls__fileText(f) });
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (!unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) continue;
            const why: UntypedKind = @enumFromInt(info.untyped_kind);
            if (why == UntypedKind.None) continue;
            const start = @as(usize, info.start) + 1;
            const end = @as(usize, info.end) - 1;
            if (start > end || end > text.len) continue;
            const specifier = text[start..end];
            const is_rel = unsafe { Bun__Decls__isRelative(slicePtr(specifier), specifier.len) };
            const dir_opt = if (is_rel) pathDirname(path) else OptRawSlice{};

            let dedup = ByteBuf{};
            if (dir_opt.found) {
                dedup.appendByte('1');
                dedup.append(rawToSlice(dir_opt.slice));
            } else {
                dedup.appendByte('0');
            }
            dedup.appendByte(0);
            dedup.append(specifier);
            dedup.appendByte(0);
            dedup.appendByte(info.lost_kind);
            if (!warned.insert(dedup.slice())) continue;

            const is_asset = is_rel
                && pathExtension(specifier).len > 1
                && !unsafe { Bun__Decls__hasTypes(slicePtr(specifier), specifier.len) }
                && why != UntypedKind.Source;

            const dir_str = if (dir_opt.found) rawToSlice(dir_opt.slice) else "";
            let named_base_raw = RawBytes{};
            * = unsafe { Bun__Decls__pathJoinPortable3(slicePtr(dir_str), dir_str.len, slicePtr(specifier), specifier.len, null, 0, &named_base_raw) };
            const named_base = ByteBuf.fromRaw(named_base_raw);
            let named_idx_raw = RawBytes{};
            * = unsafe { Bun__Decls__pathJoinPortable3(slicePtr(dir_str), dir_str.len, slicePtr(specifier), specifier.len, "index.d.ts".ptr, 10, &named_idx_raw) };
            const named_idx = ByteBuf.fromRaw(named_idx_raw);

            let cand1 = ByteBuf{};
            if (dp := declarationPath(named_base.slice())) {
                cand1 = move dp;
            } else {
                cand1 = ByteBuf.copyFrom(named_base.slice());
                cand1.append(".d.ts");
            }
            const names_other_types = is_rel && (paths.contains(cand1.slice()) || paths.contains(named_idx.slice()));

            const q_path = quoteBytes(path);
            let err_note = ByteBuf.copyFrom("Without \"skipLibCheck\", they also get an error in ");
            err_note.append(q_path.slice());

            let lost_buf = ByteBuf{};
            const lost_k: LostKind = @enumFromInt(info.lost_kind);
            if (lost_k == LostKind.Types) {
                lost_buf.append("get \"any\" for it");
            } else if (lost_k == LostKind.Inherited) {
                const q_heir = quoteBytes(rawToSlice(info.lost_heir));
                lost_buf.append("can't use what ");
                lost_buf.append(q_heir.slice());
                lost_buf.append(" inherits from it");
            } else {
                lost_buf.append("can't import what \"export *\" takes from it");
            }

            let for_what: string = "";
            let effect = ByteBuf{};
            let emit_err_note = false;
            if (why == UntypedKind.Loaded) {
                for_what = " for this import attribute";
                effect.append("get \"any\" or the wrong types for it");
            } else if (names_other_types) {
                effect.append("get \"any\" or the wrong types for it");
            } else {
                effect.append(lost_buf.slice());
                emit_err_note = true;
            }

            const q_spec = quoteBytes(specifier);
            let msg = ByteBuf.copyFrom(q_spec.slice());
            msg.append(" has no types");
            msg.append(for_what);
            msg.append(", so your users ");
            msg.append(effect.slice());

            let how_opt = howToAddTypes(why, rawToSlice(info.untyped_path), rawToSlice(info.untyped_name), specifier, is_asset);
            const note1 = if (emit_err_note) err_note.slice() else "";
            const note2 = if (h := how_opt) h.slice() else "";
            unsafe {
                Bun__Decls__logAddMissingTypesWarn(
                    log,
                    slicePtr(msg.slice()), msg.len,
                    info.location,
                    slicePtr(note1), note1.len,
                    slicePtr(note2), note2.len,
                );
            }
        }
    }
}

pub struct PathLookupCtx {
    placed: *const PlacedList!,
    in_outdir_sources: *const ByteSet!,
    in_outdir_paths: *const ByteSet!,
    from_path: RawSlice,
    scratch: ByteBuf = ByteBuf{},

    fn lookupPath(source: []const u8): ([]const u8)? {
        const pl = unsafe { _.placed.* };
        let i: usize = 0;
        while (i < pl.len) : (i += 1) {
            if (bytesEq(rawToSlice(unsafe { Bun__Decls__fileSource(pl.fileAt(i)) }), source)) {
                return pl.pathAt(i);
            }
        }
        const srcs = unsafe { _.in_outdir_sources.* };
        const pths = unsafe { _.in_outdir_paths.* };
        i = 0;
        while (i < srcs.len) : (i += 1) {
            if (bytesEq(srcs.sliceAt(i), source)) {
                return pths.sliceAt(i);
            }
        }
        return null;
    }
}

@callconv(.c) fn writtenImportTrampoline(ctx_ptr: *!?, imp: ImportHandle, out: *WrittenImportRaw!) {
    * = imp;
    if (ctx_ptr == null) {
        unsafe { out.* = WrittenImportRaw{ kind: @intFromEnum(WrittenKind.Drop), value: RawSlice{} }; }
        return;
    }
    unsafe { out.* = WrittenImportRaw{ kind: @intFromEnum(WrittenKind.Keep), value: RawSlice{} }; }
}

/// Computes how one import of the declaration file at `from_path` is written.
pub fn computeWrittenImport(
    info: ImportInfoRaw,
    from_path: []const u8,
    ctx: *PathLookupCtx,
    out_val: *ByteBuf,
): WrittenKind {
    const tk: TargetKind = @enumFromInt(info.target_kind);
    if (tk == TargetKind.PackageNone) return WrittenKind.Keep;
    if (tk == TargetKind.PackageNamed) {
        out_val.* = ByteBuf.copyFrom(rawToSlice(info.target_pkg));
        return WrittenKind.Package;
    }
    const src = rawToSlice(info.source);
    if (src.len == 0) return WrittenKind.Drop;
    const target_path = ctx.lookupPath(src) ?? return WrittenKind.Drop;

    const from_dir_opt = pathDirname(from_path);
    const from_dir = if (from_dir_opt.found) rawToSlice(from_dir_opt.slice) else "";
    let rel_raw = RawBytes{};
    * = unsafe { Bun__Decls__pathRelativePortable(slicePtr(from_dir), from_dir.len, slicePtr(target_path), target_path.len, &rel_raw) };
    const rel = ByteBuf.fromRaw(rel_raw);

    let prefixed = ByteBuf{};
    if (startsWithBytes(rel.slice(), "../")) {
        prefixed = ByteBuf.copyFrom(rel.slice());
    } else {
        prefixed = ByteBuf.copyFrom("./");
        prefixed.append(rel.slice());
    }

    const ik: ImportKind = @enumFromInt(info.kind);
    if (ik == ImportKind.Reference) {
        out_val.* = move prefixed;
        return WrittenKind.File;
    } else {
        const ext = getDeclExt(target_path);
        out_val.* = declaredPath(prefixed.slice());
        if (bytesEq(ext, ".d.json.ts")) {
            return WrittenKind.JsonFile;
        }
        return WrittenKind.File;
    }
}

/// Main entry: places, formats, deduplicates, warns, and emits all `.d.ts` files.
/// Returns the paths of imported declaration files that already live in `outdir` and should be kept.
pub fn addDeclarationFiles(
    declarations: []const DeclarationFileHandle,
    root_directory: []const u8,
    has_outdir: bool,
    outdir: []const u8,
    has_format: bool,
    format: Format,
    writes_package_json: bool,
    log: LogHandle,
    output_files: OutputFilesHandle,
): ByteSet {
    const cwd = rawToSlice(unsafe { Bun__Decls__topLevelDir() });

    let ep_dir_opt = OptRawSlice{};
    let i: usize = 0;
    while (i < declarations.len) : (i += 1) {
        if (unsafe { Bun__Decls__fileEntryPointCount(declarations[i]) } > 0) {
            const ep = rawToSlice(unsafe { Bun__Decls__fileEntryPointAt(declarations[i], 0) });
            ep_dir_opt = pathDirname(ep);
            break;
        }
    }
    const own_base = if (!writes_package_json && ep_dir_opt.found) rawToSlice(ep_dir_opt.slice) else cwd;
    let resolved_out_raw = RawBytes{};
    const outdir_arg = if (has_outdir) outdir else "";
    * = unsafe { Bun__Decls__pathResolve2(slicePtr(cwd), cwd.len, slicePtr(outdir_arg), outdir_arg.len, &resolved_out_raw) };
    const resolved_out = ByteBuf.fromRaw(resolved_out_raw);

    let own_count: usize = 0;
    const own_ptr = unsafe {
        Bun__Decls__findOwnNames(
            slicePtr(own_base), own_base.len,
            writes_package_json,
            slicePtr(resolved_out.slice()), resolved_out.len,
            slicePtr(root_directory), root_directory.len,
            output_files,
            &own_count,
        )
    };
    const own_names = OwnNamesGuard{ ptr: own_ptr, count: own_count };

    let bundles_a_script = false;
    i = 0;
    while (i < declarations.len) : (i += 1) {
        const f = declarations[i];
        if (!unsafe { Bun__Decls__fileIsModule(f) }
            && (unsafe { Bun__Decls__fileIsInBundle(f) } || unsafe { Bun__Decls__fileEntryPointCount(f) } > 0))
        {
            bundles_a_script = true;
            break;
        }
    }

    let placed = PlacedList{};
    let in_outdir_sources = ByteSet{};
    let in_outdir_paths = ByteSet{};
    let in_outdir_files = UsizeList{};

    i = 0;
    while (i < declarations.len) : (i += 1) {
        const f = declarations[i];
        const origin: OriginKind = @enumFromInt(unsafe { Bun__Decls__fileOriginKind(f) });
        const src = rawToSlice(unsafe { Bun__Decls__fileSource(f) });
        if (origin == OriginKind.InOutdir) {
            if (in_outdir_sources.insert(src)) {
                * = in_outdir_paths.insert(rawToSlice(unsafe { Bun__Decls__fileInOutdirPath(f) }));
                * = in_outdir_files.push(i);
            }
            continue;
        }
        const is_in_root = pathStripPrefix(src, root_directory);
        let reason = Reason.None;
        if (unsafe { Bun__Decls__fileEntryPointCount(f) } > 0) {
            reason = Reason.EntryPoint;
        } else if (origin == OriginKind.Imported && has_format && is_in_root && !unsafe { Bun__Decls__isJavaScript(slicePtr(src), src.len) }) {
            reason = Reason.Bundled;
        }

        let rel_path = ByteBuf{};
        const beside = rawToSlice(unsafe { Bun__Decls__fileBesideSource(f) });
        if (origin == OriginKind.DescribedAmbient) {
            rel_path = ByteBuf.copyFrom(pathBasename(src));
        } else if (origin == OriginKind.DescribedGlobals) {
            const star = lastIndexOfByte(src, '*') ?? 0;
            let trimmed = ByteBuf.copyFrom(src[0..star]);
            trimmed.append(".ts");
            rel_path = pathInside(root_directory, trimmed.slice());
        } else if (beside.len > 0) {
            rel_path = pathInside(root_directory, beside);
        } else {
            rel_path = pathInside(root_directory, src);
        }
        if (decl_p := declarationPath(rel_path.slice())) {
            * = placed.push(move decl_p, f, reason, false);
        }
    }

    // Collect JS entry-point bundles (excluding HTML inputs).
    const out_count = unsafe { Bun__Decls__outputFilesCount(output_files) };
    let bundle_buf: [64]BundleInfoRaw = undefined;
    let bundle_len: usize = 0;
    i = 0;
    while (i < out_count && bundle_len < 64) : (i += 1) {
        let info = BundleInfoRaw{
            handle: null, output_kind: 0, loader: 0, input_loader: 0,
            src_path: RawSlice{}, dest_path: RawSlice{},
            exports_is_commonjs: false, exports_has_more_names: false,
        };
        if (unsafe { Bun__Decls__outputFileInfoAt(output_files, i, &info) }) {
            const ok: OutputKind = @enumFromInt(info.output_kind);
            const ld: Loader = @enumFromInt(info.loader);
            const ild: Loader = @enumFromInt(info.input_loader);
            if (ok == OutputKind.EntryPoint && ld.isJavaScriptLike() && ild != Loader.Html) {
                bundle_buf[bundle_len] = info;
                bundle_len += 1;
            }
        }
    }
    const bundles = bundle_buf[0..bundle_len];

    keepOwnNames(*placed, own_names, root_directory);
    keepWhatIsImported(*placed);
    nameByFormat(*placed, bundles, has_format, format);
    if (has_format) {
        placeBesideBundles(*placed, bundles, format, log);
    }

    // Find what stays in `outdir`.
    let replaced = ByteSet{};
    i = 0;
    while (i < placed.len) : (i += 1) {
        if (placed.reasonAt(i) != Reason.Imported) {
            * = replaced.insert(placed.pathAt(i));
        }
    }
    let kept = ByteSet{};
    let pending_files = UsizeList{};
    i = 0;
    while (i < placed.len) : (i += 1) {
        const f = placed.fileAt(i);
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (!unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) continue;
            const isrc = rawToSlice(info.source);
            if (isrc.len == 0) continue;
            let k: usize = 0;
            while (k < in_outdir_sources.len) : (k += 1) {
                if (bytesEq(in_outdir_sources.sliceAt(k), isrc)) {
                    const opath = in_outdir_paths.sliceAt(k);
                    if (!replaced.contains(opath) && kept.insert(opath)) {
                        * = pending_files.push(in_outdir_files.at(k));
                    }
                    break;
                }
            }
        }
    }
    while (decl_idx := pending_files.pop()) {
        const f = declarations[decl_idx];
        const imp_count = unsafe { Bun__Decls__fileImportCount(f) };
        let j: usize = 0;
        while (j < imp_count) : (j += 1) {
            let info = ImportInfoRaw{
                start: 0, end: 0, kind: 0, default_kind: 0, target_kind: 0,
                target_pkg: RawSlice{}, source: RawSlice{}, untyped_kind: 0,
                untyped_path: RawSlice{}, untyped_name: RawSlice{}, location: null,
                lost_kind: 0, lost_heir: RawSlice{},
            };
            if (!unsafe { Bun__Decls__fileImportInfoAt(f, j, &info) }) continue;
            const isrc = rawToSlice(info.source);
            if (isrc.len == 0) continue;
            let k: usize = 0;
            while (k < in_outdir_sources.len) : (k += 1) {
                if (bytesEq(in_outdir_sources.sliceAt(k), isrc)) {
                    const opath = in_outdir_paths.sliceAt(k);
                    if (!replaced.contains(opath) && kept.insert(opath)) {
                        * = pending_files.push(in_outdir_files.at(k));
                    }
                    break;
                }
            }
        }
    }

    makePathsUnique(*placed, kept);
    warnAboutMissingTypes(placed, log);

    let lookup_ctx = PathLookupCtx{
        placed: unsafe { &placed },
        in_outdir_sources: unsafe { &in_outdir_sources },
        in_outdir_paths: unsafe { &in_outdir_paths },
        from_path: RawSlice{},
    };

    i = 0;
    while (i < placed.len) : (i += 1) {
        const path = placed.pathAt(i);
        const f = placed.fileAt(i);
        const reason = placed.reasonAt(i);
        const mod_fmt: ModuleFormat = if (endsWithBytes(path, ".d.cts") || (has_format && format == Format.Cjs && !endsWithBytes(path, ".d.mts")))
            ModuleFormat.CommonJs
        else
            ModuleFormat.Esm;

        lookup_ctx.from_path = RawSlice{ ptr: slicePtr(path), len: path.len };
        let text_raw = RawBytes{};
        * = unsafe {
            Bun__Decls__writeImports(
                f,
                @intFromEnum(mod_fmt),
                writtenImportTrampoline,
                &lookup_ctx as *!?,
                &text_raw,
            )
        };
        let text = ByteBuf.fromRaw(text_raw);

        if (unsafe { Bun__Decls__fileHasExportAssignment(f) } && unsafe { Bun__Decls__fileAssignsUntypedImport(f) }) {
            let rewritten = RawBytes{};
            if (unsafe { Bun__Decls__exportOnlyTheValue(text.ptr, text.len, text.cap, &rewritten) }) {
                * = text.takeRaw();
                text = ByteBuf.fromRaw(rewritten);
            }
        }

        const is_beside_bundle = bundles_a_script && reason == Reason.EntryPoint;
        const is_marked = unsafe { Bun__Decls__fileDeclaresGlobals(f) } || is_beside_bundle;
        if (has_outdir && is_marked) {
            let written_at_raw = RawBytes{};
            * = unsafe { Bun__Decls__pathResolve3(slicePtr(cwd), cwd.len, slicePtr(outdir), outdir.len, slicePtr(path), path.len, &written_at_raw) };
            const written_at = ByteBuf.fromRaw(written_at_raw);
            const raw_src = rawToSlice(unsafe { Bun__Decls__fileSource(f) });
            const src_trimmed = stripSuffixBytes(raw_src, "*") ?? raw_src;
            nameSource(*text, written_at.slice(), src_trimmed, is_beside_bundle);
        }

        unsafe {
            Bun__Decls__outputFilesPushDeclaration(
                output_files,
                slicePtr(path), path.len,
                slicePtr(text.slice()), text.len,
            );
        }
    }

    return kept;
}
