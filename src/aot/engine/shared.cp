// Source: bun-v1.5.0 src/aot/engine/shared.rs | Eco: bun-only

pub @c {
    struct FfiSlice {
        ptr: [*]const u8!,
        len: usize,
    }
    fn Bun__AOT__imageAlignment(): usize;
    fn Bun__AOT__relocateImage(image: [*]u8!, size: usize, address: u64);
    fn Bun__AOT__hasCompiler(): bool;
    fn Bun__AOT__readStoredStrings(
        file: [*]const u8!,
        size: usize,
        form: u8,
        stored: *StoredStrings!,
        take: *const fn (*StoredStrings!, FfiSlice, FfiSlice) callconv(.c) void,
    ): u32;
    fn Bun__AOT__describeDifferenceOfRuntime(
        description: [*]const u8!,
        size: usize,
        message: [*]u8!,
        capacity: usize,
    ): usize;
    fn Bun__AOT__describeRegExpSyntaxError(pattern: FfiSlice, flags: FfiSlice): FfiSlice;
    fn Bun__AOT__classifyRegExpLiteral(pattern: FfiSlice, flags: FfiSlice): u32;
    fn Bun__AOT__describeRegExpConstructionError(pattern: FfiSlice, flags: FfiSlice): FfiSlice;
}

fn ffiSliceFrom(bytes: []const u8): FfiSlice {
    return FfiSlice{ ptr: bytes.ptr, len: bytes.len };
}

fn ffiSliceAsBytes(slice: FfiSlice): []const u8 {
    if (slice.len == 0) return "";
    return unsafe { slice.ptr[0..slice.len] };
}

pub struct ExecutableIdentity {
    bytes: [16]u8,

    fn eql(other: ExecutableIdentity): bool {
        const lhs = _.bytes;
        const rhs = other.bytes;
        return std.mem.eql(u8, &lhs, &rhs);
    }
}

pub enum TargetImageForm: u8 {
    Absolute,
    PositionIndependent,
}

pub struct EngineModuleId {
    raw: u32,
}

pub struct RejectedOptionWord {
    word: std.array_list.Managed(u8),
    sentence: std.array_list.Managed(u8),

    ~init() {
        _.word.deinit();
        _.sentence.deinit();
    }
}

pub enum RegExpLiteralCreation: u8 {
    FromRecord = 0,
    NeverBuilt = 1,
    DependsOnStack = 2,
}

pub enum StoredStringsForm: u8 {
    /// Each string as UTF-8, followed by a zero byte.
    ZeroTerminated = 0,
    /// An object for each string, with its place in the file, and for each run of bytes outside the strings.
    JsonLines = 1,
}

pub struct StoredStrings {
    /// 0: nothing but zeros lies beside the strings. 1: a byte that no string covers is not zero. 2: the file can't be read.
    verdict: u32,
    strings: std.array_list.Managed(u8),
    report: std.array_list.Managed(u8),

    ~init() {
        _.strings.deinit();
        _.report.deinit();
    }
}

pub fn hasCompiler(): bool {
    return Bun__AOT__hasCompiler();
}

export fn aotReadStoredStringsTake(
    stored: *StoredStrings!,
    strings: FfiSlice,
    report: FfiSlice,
) {
    const str_bytes = ffiSliceAsBytes(strings);
    const rep_bytes = ffiSliceAsBytes(report);
    unsafe {
        stored.strings.clearRetainingCapacity();
        stored.strings.appendSlice(str_bytes) catch {};
        stored.report.clearRetainingCapacity();
        stored.report.appendSlice(rep_bytes) catch {};
    }
}

/// The strings that the compiled images in `file`, a finished executable, store.
pub fn readStoredStrings(
    allocator: std.mem.Allocator,
    file: []const u8,
    form: StoredStringsForm,
): StoredStrings {
    let stored = StoredStrings{
        verdict: 2,
        strings: std.array_list.Managed(u8).init(allocator),
        report: std.array_list.Managed(u8).init(allocator),
    };
    const stored_ptr: *StoredStrings! = &stored;
    stored.verdict = unsafe {
        Bun__AOT__readStoredStrings(
            file.ptr,
            file.len,
            @intFromEnum(form),
            stored_ptr,
            &aotReadStoredStringsTake,
        )
    };
    return move stored;
}

pub fn imageAlignment(): usize {
    return Bun__AOT__imageAlignment();
}

pub fn describeDifferenceOfRuntime(
    allocator: std.mem.Allocator,
    description: []const u8,
): (std.array_list.Managed(u8))? {
    let sentence = std.array_list.Managed(u8).init(allocator);
    sentence.resize(256) catch {
        sentence.deinit();
        return null;
    };
    const length = unsafe {
        Bun__AOT__describeDifferenceOfRuntime(
            description.ptr,
            description.len,
            sentence.items.ptr,
            sentence.items.len,
        )
    };
    if (length == 0) {
        sentence.deinit();
        return null;
    }
    const clamped = @min(length, sentence.items.len);
    sentence.shrinkRetainingCapacity(clamped);
    return move sentence;
}

pub fn describeRegExpSyntaxError(pattern: []const u8, flags: []const u8): ([]const u8)? {
    if (!hasCompiler()) return null;
    const sentence = ffiSliceAsBytes(
        Bun__AOT__describeRegExpSyntaxError(ffiSliceFrom(pattern), ffiSliceFrom(flags)),
    );
    if (sentence.len == 0) return null;
    return sentence;
}

pub fn classifyRegExpLiteral(pattern: []const u8, flags: []const u8): RegExpLiteralCreation {
    if (!hasCompiler()) return .FromRecord;
    const answer = Bun__AOT__classifyRegExpLiteral(ffiSliceFrom(pattern), ffiSliceFrom(flags));
    return switch (answer) {
        0 => .FromRecord,
        1 => .NeverBuilt,
        2 => .DependsOnStack,
        else => unreachable,
    };
}

pub fn describeRegExpConstructionError(pattern: []const u8, flags: []const u8): ([]const u8)? {
    if (!hasCompiler()) return null;
    const sentence = ffiSliceAsBytes(
        Bun__AOT__describeRegExpConstructionError(ffiSliceFrom(pattern), ffiSliceFrom(flags)),
    );
    if (sentence.len == 0) return null;
    return sentence;
}

pub fn relocateImage(image: []u8, address: u64) {
    unsafe {
        Bun__AOT__relocateImage(image.ptr, image.len, address);
    }
}
