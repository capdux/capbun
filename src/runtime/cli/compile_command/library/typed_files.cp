// Source: bun-v1.5.0 src/runtime/cli/compile_command/library/typed_files.rs | Eco: standalone

//! Generation and integration of `.d.ts` declaration files alongside compiled library outputs.

import builtin from "builtin";

pub type LogHandle = *!?;
pub type LoaderHashTableHandle = *!?;
pub type OutputFilesHandle = *!?;
pub type ModuleTypesHandle = *!?;
pub type TypedFilesResultHandle = *!?;
pub type CompilerOptionsHandle = *!?;

pub const INVALID_INDEX: u32 = 0xFFFF_FFFF;
pub const DEBUG_ID_COMMENT: string = "\n//# debugId=";

pub enum OutputKind: u8 {
    EntryPoint = 0,
    Chunk = 1,
    Asset = 2,
    Sourcemap = 3,
    Bytecode = 4,
    ModuleInfo = 5,
    AotSource = 6,
}

pub enum OutputFileValueKind: u8 {
    Buffer = 0,
    Saved = 1,
    Copy = 2,
    Noop = 3,
}

pub enum Loader: u8 {
    Js = 0,
    Jsx = 1,
    Ts = 2,
    Tsx = 3,
    Other = 4,

    fn isJavaScriptLike(): bool {
        return switch (_) {
            .Js, .Jsx, .Ts, .Tsx => true,
            .Other => false,
        };
    }
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct TypedOutputs {
    working_directory: RawSlice,
    outdir: RawSlice,
    writes_to_outdir: bool,
    has_tsconfig: bool,
    tsconfig: RawSlice,
    conditions_ptr: ([*]const RawSlice!)?,
    conditions_len: usize,
    loaders: LoaderHashTableHandle,
    drops_source_maps: bool,
    writes_package_json: bool,
}

@c pub struct WrittenJavaScriptRaw {
    path: RawSlice,
    text: RawSlice,
    source_map: RawSlice,
    has_entry_point: bool,
    entry_point: RawSlice,
}

@c pub struct TypedFilesRequestRaw {
    cwd: RawSlice,
    has_tsconfig: bool,
    tsconfig: RawSlice,
    conditions_ptr: ([*]const RawSlice!)?,
    conditions_len: usize,
    loaders: LoaderHashTableHandle,
    outdir: RawSlice,
    written_ptr: ([*]const WrittenJavaScriptRaw!)?,
    written_len: usize,
    modules: ModuleTypesHandle,
}

pub @c {
    fn Bun__TypedFiles__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__TypedFiles__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__TypedFiles__allocU32(len: usize): ([*]u32!)?;
    fn Bun__TypedFiles__freeU32(ptr: ([*]u32!)?, len: usize);
    fn Bun__TypedFiles__allocWritten(cap: usize): ([*]WrittenEntry!)?;
    fn Bun__TypedFiles__reallocWritten(ptr: ([*]WrittenEntry!)?, old_cap: usize, new_cap: usize): ([*]WrittenEntry!)?;
    fn Bun__TypedFiles__freeWritten(ptr: ([*]WrittenEntry!)?, cap: usize);
    fn Bun__TypedFiles__allocJsViews(len: usize): ([*]WrittenJavaScriptRaw!)?;
    fn Bun__TypedFiles__freeJsViews(ptr: ([*]WrittenJavaScriptRaw!)?, len: usize);

    fn Bun__TypedFiles__pathResolve2(a_ptr: ([*]const u8!)?, a_len: usize, b_ptr: ([*]const u8!)?, b_len: usize, out: *RawBytes!): bool;
    fn Bun__TypedFiles__pathPushTrailingSep(buf: *RawBytes!): bool;
    fn Bun__TypedFiles__pathRelativePortable(from_ptr: ([*]const u8!)?, from_len: usize, to_ptr: ([*]const u8!)?, to_len: usize, out: *RawBytes!): bool;

    fn Bun__TypedFiles__outputFilesLen(files: OutputFilesHandle): usize;
    fn Bun__TypedFiles__outputFileKind(files: OutputFilesHandle, idx: usize): u8;
    fn Bun__TypedFiles__outputFileLoader(files: OutputFilesHandle, idx: usize): u8;
    fn Bun__TypedFiles__outputFileValueKind(files: OutputFilesHandle, idx: usize): u8;
    fn Bun__TypedFiles__outputFileDestPath(files: OutputFilesHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__outputFileSrcPath(files: OutputFilesHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__outputFileBuffer(files: OutputFilesHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__outputFileSourceMapIndex(files: OutputFilesHandle, idx: usize): u32;
    fn Bun__TypedFiles__outputFileBytecodeIndex(files: OutputFilesHandle, idx: usize): u32;
    fn Bun__TypedFiles__outputFileModuleInfoIndex(files: OutputFilesHandle, idx: usize): u32;
    fn Bun__TypedFiles__outputFileSetIndices(files: OutputFilesHandle, idx: usize, sm: u32, bc: u32, mi: u32);
    fn Bun__TypedFiles__outputFileTruncateBuffer(files: OutputFilesHandle, idx: usize, new_len: usize);
    fn Bun__TypedFiles__outputFileSetSizes(files: OutputFilesHandle, idx: usize, size: usize, size_no_sm: usize);
    fn Bun__TypedFiles__outputFilesRetainNonSourcemap(files: OutputFilesHandle);
    fn Bun__TypedFiles__outputFilesPushAotSource(
        files: OutputFilesHandle,
        dest_ptr: ([*]const u8!)?,
        dest_len: usize,
        text_ptr: ([*]const u8!)?,
        text_len: usize,
    );

    fn Bun__TypedFiles__readFileCwd(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__TypedFiles__writeFileCwd(path_ptr: ([*]const u8!)?, path_len: usize, data_ptr: ([*]const u8!)?, data_len: usize): bool;
    fn Bun__TypedFiles__unlinkPath(path_ptr: ([*]const u8!)?, path_len: usize);

    fn Bun__TypedFiles__takeModuleTypes(): ModuleTypesHandle;
    fn Bun__TypedFiles__dropModuleTypes(modules: ModuleTypesHandle);
    fn Bun__TypedFiles__typedFilesForBuild(req: *const TypedFilesRequestRaw!, log: LogHandle): TypedFilesResultHandle;
    fn Bun__TypedFiles__resultFileCount(res: TypedFilesResultHandle): usize;
    fn Bun__TypedFiles__resultFilePath(res: TypedFilesResultHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__resultFileText(res: TypedFilesResultHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__resultTakeCompilerOptions(res: TypedFilesResultHandle): CompilerOptionsHandle;
    fn Bun__TypedFiles__dropResult(res: TypedFilesResultHandle);

    fn Bun__TypedFiles__javascriptPathBeside(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__TypedFiles__declaresGlobals(path_ptr: ([*]const u8!)?, path_len: usize, text_ptr: ([*]const u8!)?, text_len: usize): bool;
    fn Bun__TypedFiles__nameSource(res: TypedFilesResultHandle, idx: usize, src_ptr: ([*]const u8!)?, src_len: usize, is_ambient: bool);
    fn Bun__TypedFiles__warnUnlessPackageStates(outdir_ptr: ([*]const u8!)?, outdir_len: usize, res: TypedFilesResultHandle, log: LogHandle);
}

fn rawSliceToBytes(s: RawSlice): []const u8 {
    if (s.len == 0) return "";
    if (p := s.ptr) {
        return unsafe { p[0..s.len] };
    }
    return "";
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    static fn copyFrom(bytes: []const u8): OwnedBytes? {
        if (bytes.len == 0) return OwnedBytes{};
        const ptr = unsafe { Bun__TypedFiles__allocBytes(bytes.len) };
        if (p := ptr) {
            unsafe { @memcpy(p[0..bytes.len], bytes); }
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: bytes.len } };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.raw.len) {
            _.raw.len = new_len;
        }
    }

    ~init() {
        if (_.raw.ptr != null && _.raw.len > 0) {
            unsafe { Bun__TypedFiles__freeBytes(_.raw.ptr, _.raw.len); }
        }
        _.raw.ptr = null;
        _.raw.len = 0;
    }
}

@c pub struct WrittenEntry {
    path: RawBytes,
    text: RawBytes,
    text_alloc_len: usize,
    source_map: RawBytes,
    has_entry_point: bool,
    entry_point: RawSlice,
}

/// Owned growable list of written JS files with deterministic RAII cleanup.
pub struct WrittenList {
    ptr: ([*]WrittenEntry!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, entry: WrittenEntry): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const next = if (_.ptr == null)
                unsafe { Bun__TypedFiles__allocWritten(new_cap) }
            else
                unsafe { Bun__TypedFiles__reallocWritten(_.ptr, _.cap, new_cap) };
            if (next == null) return false;
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = entry; }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn get(idx: usize): WrittenEntry {
        const p = _.ptr.?;
        return unsafe { p[idx] };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const e = unsafe { p[i] };
                if (e.path.ptr != null && e.path.len > 0) {
                    unsafe { Bun__TypedFiles__freeBytes(e.path.ptr, e.path.len); }
                }
                if (e.text.ptr != null && e.text_alloc_len > 0) {
                    unsafe { Bun__TypedFiles__freeBytes(e.text.ptr, e.text_alloc_len); }
                }
                if (e.source_map.ptr != null && e.source_map.len > 0) {
                    unsafe { Bun__TypedFiles__freeBytes(e.source_map.ptr, e.source_map.len); }
                }
            }
            if (_.cap > 0) {
                unsafe { Bun__TypedFiles__freeWritten(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// Owned array of `WrittenJavaScriptRaw` views for FFI transfer.
pub struct JsViewsBuffer {
    ptr: ([*]WrittenJavaScriptRaw!)? = null,
    len: usize = 0,

    static fn alloc(len: usize): JsViewsBuffer {
        if (len == 0) return JsViewsBuffer{};
        const p = unsafe { Bun__TypedFiles__allocJsViews(len) };
        if (p == null) return JsViewsBuffer{};
        return JsViewsBuffer{ ptr: p, len: len };
    }

    ~init() {
        if (_.ptr != null && _.len > 0) {
            unsafe { Bun__TypedFiles__freeJsViews(_.ptr, _.len); }
        }
        _.ptr = null;
        _.len = 0;
    }
}

/// Owned `u32` remapping table with deterministic RAII cleanup.
pub struct U32Table {
    ptr: ([*]u32!)? = null,
    len: usize = 0,

    static fn alloc(len: usize): U32Table {
        if (len == 0) return U32Table{};
        const p = unsafe { Bun__TypedFiles__allocU32(len) };
        if (p == null) return U32Table{};
        return U32Table{ ptr: p, len: len };
    }

    fn get(idx: usize): u32 {
        if (idx >= _.len) return INVALID_INDEX;
        if (p := _.ptr) {
            return unsafe { p[idx] };
        }
        return INVALID_INDEX;
    }

    fn set(*_, idx: usize, val: u32) {
        if (idx < _.len && _.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[idx] = val; }
        }
    }

    ~init() {
        if (_.ptr != null && _.len > 0) {
            unsafe { Bun__TypedFiles__freeU32(_.ptr, _.len); }
        }
        _.ptr = null;
        _.len = 0;
    }
}

/// RAII guard for module types handle.
pub struct ModuleTypesGuard {
    handle: ModuleTypesHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__TypedFiles__dropModuleTypes(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII guard for `typedFilesForBuild` result.
pub struct TypedFilesResultGuard {
    handle: TypedFilesResultHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__TypedFiles__dropResult(_.handle); }
            _.handle = null;
        }
    }
}

fn containsByte(haystack: []const u8, needle: u8): bool {
    for (b of haystack) {
        if (b == needle) return true;
    }
    return false;
}

fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Strip a trailing `\n//# debugId=...` line from `text`, if present as the final line.
pub fn withoutDebugId(text: []const u8): ([]const u8)? {
    if (text.len < DEBUG_ID_COMMENT.len || text[text.len - 1] != '\n') return null;

    let found_at: usize? = null;
    let pos: usize = text.len - DEBUG_ID_COMMENT.len;
    while (true) {
        if (bytesEqual(text[pos..pos + DEBUG_ID_COMMENT.len], DEBUG_ID_COMMENT)) {
            found_at = pos;
            break;
        }
        if (pos == 0) break;
        pos -= 1;
    }

    let at: usize = 0;
    if (v := found_at) {
        at = v;
    } else {
        return null;
    }

    let newline_count: usize = 0;
    let i: usize = at + 1;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n') newline_count += 1;
    }
    if (newline_count == 1) {
        return text[0..at];
    }
    return null;
}

fn readOutputFileText(
    files: OutputFilesHandle,
    idx: usize,
    outdir: []const u8,
): OwnedBytes? {
    const val_kind = unsafe { Bun__TypedFiles__outputFileValueKind(files, idx) };
    if (val_kind == @intFromEnum(OutputFileValueKind.Buffer)) {
        const buf = unsafe { Bun__TypedFiles__outputFileBuffer(files, idx) };
        return OwnedBytes.copyFrom(rawSliceToBytes(buf));
    }
    if (val_kind == @intFromEnum(OutputFileValueKind.Saved)) {
        const dest = unsafe { Bun__TypedFiles__outputFileDestPath(files, idx) };
        let resolved = OwnedBytes{};
        const ok_path = unsafe {
            Bun__TypedFiles__pathResolve2(outdir.ptr, outdir.len, dest.ptr, dest.len, &resolved.raw)
        };
        if (!ok_path) return null;
        let text = OwnedBytes{};
        const path_s = resolved.slice();
        const ok_read = unsafe {
            Bun__TypedFiles__readFileCwd(path_s.ptr, path_s.len, &text.raw)
        };
        if (!ok_read) return null;
        return text;
    }
    return null;
}

/// Remove temporary source maps generated only for declaration checking and remap indices.
pub fn dropSourceMaps(outdir: []const u8, output_files: OutputFilesHandle) {
    const count = unsafe { Bun__TypedFiles__outputFilesLen(output_files) };

    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        const sm_idx = unsafe { Bun__TypedFiles__outputFileSourceMapIndex(output_files, idx) };
        if (sm_idx == INVALID_INDEX) continue;

        const val_kind = unsafe { Bun__TypedFiles__outputFileValueKind(output_files, idx) };
        let new_len_opt: usize? = null;

        if (val_kind == @intFromEnum(OutputFileValueKind.Buffer)) {
            const buf = unsafe { Bun__TypedFiles__outputFileBuffer(output_files, idx) };
            const slice = rawSliceToBytes(buf);
            if (trimmed := withoutDebugId(slice)) {
                unsafe { Bun__TypedFiles__outputFileTruncateBuffer(output_files, idx, trimmed.len); }
                new_len_opt = trimmed.len;
            }
        } else if (val_kind == @intFromEnum(OutputFileValueKind.Saved)) {
            const dest = unsafe { Bun__TypedFiles__outputFileDestPath(output_files, idx) };
            let resolved = OwnedBytes{};
            const ok_path = unsafe {
                Bun__TypedFiles__pathResolve2(outdir.ptr, outdir.len, dest.ptr, dest.len, &resolved.raw)
            };
            if (ok_path) {
                const path_s = resolved.slice();
                let disk_text = OwnedBytes{};
                const ok_read = unsafe {
                    Bun__TypedFiles__readFileCwd(path_s.ptr, path_s.len, &disk_text.raw)
                };
                if (ok_read) {
                    if (trimmed := withoutDebugId(disk_text.slice())) {
                        const ok_write = unsafe {
                            Bun__TypedFiles__writeFileCwd(path_s.ptr, path_s.len, trimmed.ptr, trimmed.len)
                        };
                        if (ok_write) {
                            new_len_opt = trimmed.len;
                        }
                    }
                }
            }
        }

        if (new_len := new_len_opt) {
            unsafe { Bun__TypedFiles__outputFileSetSizes(output_files, idx, new_len, new_len); }
        }
    }

    let moved = U32Table.alloc(count);
    let kept: u32 = 0;
    idx = 0;
    while (idx < count) : (idx += 1) {
        const kind = unsafe { Bun__TypedFiles__outputFileKind(output_files, idx) };
        if (kind == @intFromEnum(OutputKind.Sourcemap)) {
            moved.set(idx, INVALID_INDEX);
        } else {
            moved.set(idx, kept);
            kept += 1;
        }
    }

    idx = 0;
    while (idx < count) : (idx += 1) {
        const sm = unsafe { Bun__TypedFiles__outputFileSourceMapIndex(output_files, idx) };
        const bc = unsafe { Bun__TypedFiles__outputFileBytecodeIndex(output_files, idx) };
        const mi = unsafe { Bun__TypedFiles__outputFileModuleInfoIndex(output_files, idx) };
        const new_sm = if (sm == INVALID_INDEX) INVALID_INDEX else moved.get(usize(sm));
        const new_bc = if (bc == INVALID_INDEX) INVALID_INDEX else moved.get(usize(bc));
        const new_mi = if (mi == INVALID_INDEX) INVALID_INDEX else moved.get(usize(mi));
        unsafe { Bun__TypedFiles__outputFileSetIndices(output_files, idx, new_sm, new_bc, new_mi); }
    }

    idx = 0;
    while (idx < count) : (idx += 1) {
        const kind = unsafe { Bun__TypedFiles__outputFileKind(output_files, idx) };
        const val_kind = unsafe { Bun__TypedFiles__outputFileValueKind(output_files, idx) };
        if (kind == @intFromEnum(OutputKind.Sourcemap) && val_kind == @intFromEnum(OutputFileValueKind.Saved)) {
            const dest = unsafe { Bun__TypedFiles__outputFileDestPath(output_files, idx) };
            let resolved = OwnedBytes{};
            const ok_path = unsafe {
                Bun__TypedFiles__pathResolve2(outdir.ptr, outdir.len, dest.ptr, dest.len, &resolved.raw)
            };
            if (ok_path) {
                const p = resolved.slice();
                unsafe { Bun__TypedFiles__unlinkPath(p.ptr, p.len); }
            }
        }
    }

    unsafe { Bun__TypedFiles__outputFilesRetainNonSourcemap(output_files); }
}

/// Generate `.d.ts` files for compiled JS outputs and append them to `output_files`.
pub fn addTypedFiles(
    request: *const TypedOutputs,
    log: LogHandle,
    output_files: OutputFilesHandle,
): CompilerOptionsHandle {
    let outdir = OwnedBytes{};
    * = unsafe {
        Bun__TypedFiles__pathResolve2(
            request.working_directory.ptr,
            request.working_directory.len,
            request.outdir.ptr,
            request.outdir.len,
            &outdir.raw,
        )
    };
    * = unsafe { Bun__TypedFiles__pathPushTrailingSep(&outdir.raw) };
    const outdir_slice = outdir.slice();

    let written = WrittenList{};
    const count = unsafe { Bun__TypedFiles__outputFilesLen(output_files) };
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        const kind = unsafe { Bun__TypedFiles__outputFileKind(output_files, idx) };
        const is_code = kind == @intFromEnum(OutputKind.EntryPoint) || kind == @intFromEnum(OutputKind.Chunk);
        const loader_raw = unsafe { Bun__TypedFiles__outputFileLoader(output_files, idx) };
        const is_js_like = loader_raw <= @intFromEnum(Loader.Tsx);
        if (!is_code || !is_js_like) continue;

        const dest = unsafe { Bun__TypedFiles__outputFileDestPath(output_files, idx) };
        if (builtin.os.tag != .windows && containsByte(rawSliceToBytes(dest), '\\')) continue;

        const sm_idx = unsafe { Bun__TypedFiles__outputFileSourceMapIndex(output_files, idx) };
        if (sm_idx == INVALID_INDEX || usize(sm_idx) >= count) continue;

        const text_opt = readOutputFileText(output_files, idx, outdir_slice);
        if (text_opt == null) continue;
        let text_owned = text_opt.?;

        const sm_opt = readOutputFileText(output_files, usize(sm_idx), outdir_slice);
        if (sm_opt == null) continue;
        let sm_owned = sm_opt.?;

        const text_alloc_len = text_owned.raw.len;
        if (request.drops_source_maps) {
            if (trimmed := withoutDebugId(text_owned.slice())) {
                text_owned.truncate(trimmed.len);
            }
        }

        let resolved_path = OwnedBytes{};
        const ok_path = unsafe {
            Bun__TypedFiles__pathResolve2(outdir_slice.ptr, outdir_slice.len, dest.ptr, dest.len, &resolved_path.raw)
        };
        if (!ok_path) continue;

        const is_entry = kind == @intFromEnum(OutputKind.EntryPoint);
        const src_path = unsafe { Bun__TypedFiles__outputFileSrcPath(output_files, idx) };
        const entry = WrittenEntry{
            path: resolved_path.raw,
            text: text_owned.raw,
            text_alloc_len: text_alloc_len,
            source_map: sm_owned.raw,
            has_entry_point: is_entry,
            entry_point: src_path,
        };
        if (written.push(entry)) {
            resolved_path.raw = RawBytes{ ptr: null, len: 0 };
            text_owned.raw = RawBytes{ ptr: null, len: 0 };
            sm_owned.raw = RawBytes{ ptr: null, len: 0 };
        }
    }

    let js_views = JsViewsBuffer.alloc(written.len);
    if (js_views.ptr != null) {
        let vp = js_views.ptr.?;
        let i: usize = 0;
        while (i < written.len) : (i += 1) {
            const w = written.get(i);
            unsafe {
                vp[i] = WrittenJavaScriptRaw{
                    path: RawSlice{ ptr: w.path.ptr, len: w.path.len },
                    text: RawSlice{ ptr: w.text.ptr, len: w.text.len },
                    source_map: RawSlice{ ptr: w.source_map.ptr, len: w.source_map.len },
                    has_entry_point: w.has_entry_point,
                    entry_point: w.entry_point,
                };
            }
        }
    }

    const modules = ModuleTypesGuard{
        handle: unsafe { Bun__TypedFiles__takeModuleTypes() },
    };
    const req_raw = TypedFilesRequestRaw{
        cwd: request.working_directory,
        has_tsconfig: request.has_tsconfig,
        tsconfig: request.tsconfig,
        conditions_ptr: request.conditions_ptr,
        conditions_len: request.conditions_len,
        loaders: request.loaders,
        outdir: RawSlice{ ptr: outdir_slice.ptr, len: outdir_slice.len },
        written_ptr: js_views.ptr,
        written_len: js_views.len,
        modules: modules.handle,
    };

    const typed_files = TypedFilesResultGuard{
        handle: unsafe { Bun__TypedFiles__typedFilesForBuild(&req_raw, log) },
    };

    const typed_count = unsafe { Bun__TypedFiles__resultFileCount(typed_files.handle) };
    let ti: usize = 0;
    while (ti < typed_count) : (ti += 1) {
        const tpath = unsafe { Bun__TypedFiles__resultFilePath(typed_files.handle, ti) };
        const ttext = unsafe { Bun__TypedFiles__resultFileText(typed_files.handle, ti) };

        let js_beside = OwnedBytes{};
        const has_beside = unsafe {
            Bun__TypedFiles__javascriptPathBeside(tpath.ptr, tpath.len, &js_beside.raw)
        };

        let found_src: RawSlice? = null;
        if (has_beside) {
            const beside_slice = js_beside.slice();
            let wi: usize = 0;
            while (wi < written.len) : (wi += 1) {
                const w = written.get(wi);
                const wpath = rawSliceToBytes(RawSlice{ ptr: w.path.ptr, len: w.path.len });
                if (w.has_entry_point && bytesEqual(beside_slice, wpath)) {
                    found_src = w.entry_point;
                    break;
                }
            }
        }
        if (found_src == null) {
            let wi: usize = 0;
            while (wi < written.len) : (wi += 1) {
                const w = written.get(wi);
                if (w.has_entry_point) {
                    found_src = w.entry_point;
                    break;
                }
            }
        }

        if (src := found_src) {
            if (request.writes_to_outdir) {
                const is_global = unsafe {
                    Bun__TypedFiles__declaresGlobals(tpath.ptr, tpath.len, ttext.ptr, ttext.len)
                };
                if (is_global) {
                    unsafe { Bun__TypedFiles__nameSource(typed_files.handle, ti, src.ptr, src.len, false); }
                }
            }
        }
    }

    drop(js_views);
    drop(written);

    if (request.drops_source_maps) {
        dropSourceMaps(outdir_slice, output_files);
    }
    if (!request.writes_package_json && typed_count > 0) {
        unsafe {
            Bun__TypedFiles__warnUnlessPackageStates(outdir_slice.ptr, outdir_slice.len, typed_files.handle, log);
        }
    }

    ti = 0;
    while (ti < typed_count) : (ti += 1) {
        const tpath = unsafe { Bun__TypedFiles__resultFilePath(typed_files.handle, ti) };
        const ttext = unsafe { Bun__TypedFiles__resultFileText(typed_files.handle, ti) };
        let rel_dest = OwnedBytes{};
        const ok_rel = unsafe {
            Bun__TypedFiles__pathRelativePortable(
                outdir_slice.ptr,
                outdir_slice.len,
                tpath.ptr,
                tpath.len,
                &rel_dest.raw,
            )
        };
        if (ok_rel) {
            const rel_s = rel_dest.slice();
            unsafe {
                Bun__TypedFiles__outputFilesPushAotSource(
                    output_files,
                    rel_s.ptr,
                    rel_s.len,
                    ttext.ptr,
                    ttext.len,
                );
            }
        }
    }

    return unsafe { Bun__TypedFiles__resultTakeCompilerOptions(typed_files.handle) };
}
