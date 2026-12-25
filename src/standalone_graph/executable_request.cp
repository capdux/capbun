// Source: bun-v1.5.0 src/standalone_graph/executable_request.rs | Eco: decouple
//! Request, details, additions, and graph serialization orchestration for standalone executables.

import builtin from "builtin";
import build_id from "../exe_format/build_id.cp";
import image_mod from "../exe_format/image.cp";
import macho_symbols from "../exe_format/macho_symbols.cp";
import trim_mod from "../trim/mod.cp";
import executable_file from "./executable_file.cp";

pub const ImageRange = executable_file.ImageRange;
pub const ImageSymbols = executable_file.ImageSymbols;
pub const PayloadParts = executable_file.PayloadParts;
pub const OwnedByteBuf = executable_file.OwnedByteBuf;
pub const LogPartFn = executable_file.LogPartFn;
pub const ApplyPlan = trim_mod.apply.ApplyPlan;
pub const ApplySummary = trim_mod.apply.ApplySummary;
pub const FeatureSet = trim_mod.FeatureSet;
pub const ImageBytesHandle = image_mod.ImageBytesHandle;
pub const MachoSymbolWriter = macho_symbols.MachoSymbolWriter;

pub err RequestErr { CorruptedCompiledProgram, OutOfMemory, IoError, CompileFailed, MissingCallback }
pub enum ImagePlace: u8 { InGraph = 0, OutsideGraph = 1 }
pub enum CompileResult: u8 { Success = 0, Failed = 1 }

pub struct StringPointer { offset: u32 = 0, length: u32 = 0 }
pub struct EntryPointPathPointers { module_index: u32 = 0, path_offset: u32 = 0, path_len: u32 = 0 }
pub struct OutputFileRef { entry_point_index: u32? = null, data: []const u8 = "" }

pub struct CompiledProgramInput {
    image: []const u8,
    symbols: []const u8,
    entry_point_count: usize,
}

/// RAII container for graph bytes produced by `toBytes`.
pub struct GraphBytes {
    bytes: OwnedByteBuf,
    image: ImageRange? = null,

    static fn initEmpty(): GraphBytes {
        return GraphBytes{ bytes: OwnedByteBuf.init(), image: null };
    }
}

pub type ToBytesFn = *const fn (*!?, *const GraphRequest, ImagePlace) GraphBytes!RequestErr;
pub type ToExecutableFn = *const fn (*!?, *ExecutableRequest, *ExecutableAdditions) CompileResult!RequestErr;
pub type TakeSlicesFn = *const fn (*!?, []const []const u8) bool;
pub type AppendRecordFn = *const fn (*!?, CompiledProgramInput, StringPointer, []const EntryPointPathPointers, []const u32?) void!RequestErr;

pub struct GraphRequest {
    target_id: u32 = 0,
    output_files: []const OutputFileRef,
    module_prefix: []const u8,
    output_format: u8 = 0,
    exec_argv: []const u8,
    flags: u32 = 0,
    runtime_options: u32 = 0,
    compiled_program: CompiledProgramInput? = null,
    to_bytes_fn: ToBytesFn? = null,
    to_bytes_ctx: *!? = null,
}

pub struct ExecutableRequest {
    graph: GraphRequest,
    root_dir: std.posix.fd_t,
    outfile: []const u8,
    executable_path: ([]const u8)? = null,
    trim: (*const ApplyPlan!)? = null,
    to_executable_fn: ToExecutableFn? = null,
    to_executable_ctx: *!? = null,
}

pub struct ExecutableDetails {
    trim_summary: ApplySummary? = null,
    /// Bytes of the file, before Windows metadata is edited.
    size: u64 = 0,
    /// `build_id`, for an executable that holds a compiled program.
    build_id_val: ([build_id.SIZE]u8)? = null,

    static fn initDefault(): ExecutableDetails {
        return ExecutableDetails{ trim_summary: null, size: 0, build_id_val: null };
    }
}

pub struct ExecutableOutcome {
    result: CompileResult,
    /// Non-null if and only if `result` is `Success`.
    details: ExecutableDetails? = null,
}

/// What `to_executable` takes and gives beyond a bundled program. The default adds nothing.
pub struct ExecutableAdditions {
    compiled_program: (*CompiledProgramInput!)? = null,
    trim: (*const ApplyPlan!)? = null,
    /// Filled once the copy of the executable is written. Meaningful if the result is `Success`.
    details: ExecutableDetails = ExecutableDetails.initDefault(),

    static fn initDefault(): ExecutableAdditions {
        return ExecutableAdditions{ compiled_program: null, trim: null, details: ExecutableDetails.initDefault() };
    }

    fn forInjection(image: ImageRange?): InjectionAdditions {
        let symbols_opt: ImageSymbols? = null;
        if (prog := _.compiled_program) {
            const sym_slice = unsafe { prog.symbols };
            if (sym_slice.len > 0) {
                if (img := image) {
                    symbols_opt = ImageSymbols{ table: sym_slice, image_offset: @as(u64, img.offset) };
                }
            }
        }
        return InjectionAdditions{
            has_code: _.compiled_program != null,
            symbols: symbols_opt,
            has_symbols: false,
            build_id_val: null,
            trim: _.trim,
            trim_summary: null,
            log_part_fn: null,
        };
    }
}

pub struct InjectionAdditions {
    has_code: bool = false,
    symbols: ImageSymbols? = null,
    has_symbols: bool = false,
    build_id_val: ([build_id.SIZE]u8)? = null,
    trim: (*const ApplyPlan!)? = null,
    trim_summary: ApplySummary? = null,
    log_part_fn: LogPartFn? = null,

    /// `payload` is what the executable gets, with the image as the compiler made it.
    fn nameExecutable(*_, payload: PayloadParts) {
        if (!_.has_code) { _.build_id_val = null; return; }
        let removed_bytes = OwnedByteBuf.init();
        if (plan_ptr := _.trim) {
            const removed = unsafe { plan_ptr.removed };
            let bit: u16 = 0;
            while (bit < 256) : (bit += 1) {
                if (removed.containsIndex(bit)) {
                    let le: [2]u8 = [ 0, 0 ];
                    std.mem.writeInt(u16, le[0..2], bit, .little);
                    removed_bytes.appendSlice(le[0..2]);
                }
            }
        }
        const slices = payload.slices();
        const src = slices.slice();
        let parts: [4][]const u8 = [ "", "", "", "" ];
        let i: usize = 0;
        while (i < src.len) : (i += 1) { parts[i] = src[i]; }
        parts[src.len] = removed_bytes.slice();
        _.build_id_val = build_id.computeOfParts(parts[0 .. src.len + 1]);
    }

    /// A line of the stage log, which a build without compiled code does not have.
    fn logPart(name: []const u8) {
        if (_.has_code) {
            if (log := _.log_part_fn) { log(name); }
        }
    }

    fn writeBuildId(*_, template: []u8) {
        if (id := _.build_id_val) {
            if (!build_id.writeIntoGnuBuildId(template, id)) { _.build_id_val = null; }
        }
    }

    /// False: the trim error occurred and was rejected.
    fn editTemplate(*_, template: ImageBytesHandle): bool {
        if (template.len() > 0) {
            let mut_handle = template;
            _.writeBuildId(mut_handle.sliceMut());
        }
        const plan_ptr = _.trim ?? return true;
        const summary = trim_mod.apply.applyToTemplate(template, unsafe { plan_ptr.* }, _.has_code) catch return false;
        _.trim_summary = summary;
        return true;
    }

    fn addMachoSymbols(*_, writer: *MachoSymbolWriter) {
        if (syms := _.symbols) {
            _.has_symbols = writer.addSymbols(syms.table, syms.image_offset);
        } else {
            _.has_symbols = false;
        }
    }

    fn trims(): bool { return _.trim != null; }
    fn needsExecutableFormat(): bool { return _.has_code || _.trim != null; }

    fn intoDetails(move _, file: std.posix.fd_t): ExecutableDetails {
        let file_size: u64 = 0;
        if (builtin.os.tag != .windows && file >= 0) {
            if (st := std.posix.fstat(file) catch null) {
                if (st.size > 0) { file_size = @as(u64, @intCast(st.size)); }
            }
        }
        return ExecutableDetails{ trim_summary: _.trim_summary, size: file_size, build_id_val: _.build_id_val };
    }
}

/// RAII owned buffer of `u32?` for entry point index deduplication.
struct OptU32Buf {
    ptr: ([*]u32?!)? = null,
    len_val: usize = 0,

    static fn allocNulls(len: usize): OptU32Buf {
        if (len == 0) return OptU32Buf{ ptr: null, len_val: 0 };
        unsafe {
            const mem = std.heap.c_allocator.alloc(u32?, len) catch @panic("OOM");
            @memset(mem, null);
            return OptU32Buf{ ptr: mem.ptr, len_val: len };
        }
    }

    fn sliceMut(*_): []u32? {
        if (_.len_val > 0) {
            if (p := _.ptr) { return unsafe { p[0.._.len_val] }; }
        }
        let empty: [0]u32? = undefined;
        return empty[0..0];
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.len_val]); } }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

pub fn appendCompiledProgramRecord(
    builder_ctx: *!?,
    append_fn: AppendRecordFn,
    program: CompiledProgramInput,
    image: StringPointer,
    paths: []const EntryPointPathPointers,
    module_files: []const OutputFileRef,
): void!RequestErr {
    let file_indices = OptU32Buf.allocNulls(program.entry_point_count);
    let slots = file_indices.sliceMut();
    let index: usize = 0;
    while (index < module_files.len) : (index += 1) {
        const entry_idx = module_files[index].entry_point_index ?? continue;
        const slot_pos = @as(usize, entry_idx);
        if (slot_pos >= slots.len || slots[slot_pos] != null) return error.CorruptedCompiledProgram;
        slots[slot_pos] = @as(u32, @intCast(index));
    }
    return append_fn(builder_ctx, program, image, paths, slots);
}

pub fn graphBytes(request: GraphRequest): GraphBytes!RequestErr {
    return graphBytesWithImage(request, .InGraph);
}

fn graphBytesWithImage(request: GraphRequest, place: ImagePlace): GraphBytes!RequestErr {
    const cb = request.to_bytes_fn ?? return error.MissingCallback;
    let req_copy = request;
    return cb(request.to_bytes_ctx, &req_copy, place);
}

/// The length of the graph and the graph, in slices that follow one another.
/// The image is not copied: its slice is where the engine left it.
pub fn withGraphSlices(request: GraphRequest, ctx: *!?, take_fn: TakeSlicesFn): bool!RequestErr {
    let graph = graphBytesWithImage(request, .OutsideGraph)?;
    const raw = graph.bytes.slice();
    if (raw.len == 0) return error.CorruptedCompiledProgram;

    let len_bytes: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
    std.mem.writeInt(u64, len_bytes[0..8], @as(u64, raw.len), .little);

    if (range := graph.image) {
        if (program := request.compiled_program) {
            const off: usize = @as(usize, range.offset);
            const end: usize = off + @as(usize, range.length);
            if (end > raw.len) return error.CorruptedCompiledProgram;
            const slices: [4][]const u8 = [ len_bytes[0..8], raw[0..off], program.image, raw[end..] ];
            return take_fn(ctx, slices[0..4]);
        }
    }
    const slices: [2][]const u8 = [ len_bytes[0..8], raw ];
    return take_fn(ctx, slices[0..2]);
}

fn collectSlicesCallback(raw_ctx: *!?, slices: []const []const u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const out: *OwnedByteBuf! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    let total: usize = 0;
    for (s of slices) { total += s.len; }
    unsafe {
        out.reserve(total);
        for (s of slices) { out.appendSlice(s); }
    }
    return true;
}

pub fn toGraphBytes(request: GraphRequest): OwnedByteBuf!RequestErr {
    let out = OwnedByteBuf.init();
    const ok = withGraphSlices(request, unsafe { @ptrCast(&out) }, collectSlicesCallback)?;
    if (!ok) return error.CorruptedCompiledProgram;
    return move out;
}

pub fn writeExecutable(request: *ExecutableRequest): ExecutableOutcome!RequestErr {
    const exec_fn = request.to_executable_fn ?? return error.MissingCallback;
    let additions = ExecutableAdditions{
        compiled_program: if (request.graph.compiled_program != null) unsafe { &request.graph.compiled_program.? } else null,
        trim: request.trim,
        details: ExecutableDetails.initDefault(),
    };
    const res = exec_fn(request.to_executable_ctx, request, &additions)?;
    const details: ExecutableDetails? = if (res == .Success) additions.details else null;
    return ExecutableOutcome{ result: res, details: details };
}
