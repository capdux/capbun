// Source: bun-v1.5.0 src/aot/engine/testing.rs | Eco: decouple

pub const ResultSection = enum(u8) {
    image,
    text,
    statistics,
    user_diagnostics,
    internal_errors,
    unseen_code,
    builtins_used,
    features_used,
    locales_used,
    worker_entries,
    worker_starts_without_name,
    worker_starts_from_urls,
    missing_library_functions,
    missing_library_modules,
    obfuscated_sites,
    bytes_by_module,
    accesses,
    type_origins,
    access_counts,
    type_tests,
    allocation_remarks,
    bytes_by_form,
    function_names,
    layout_names,
    inlined_strings,
};

pub const SECTION_COUNT: usize = 25;

pub struct BunAOTBytes {
    ptr: ([*]const u8)?,
    len: usize,

    static fn fromSlice(slice: []const u8): BunAOTBytes {
        if (slice.len == 0) return BunAOTBytes{ ptr: null, len: 0 };
        return BunAOTBytes{ ptr: slice.ptr, len: slice.len };
    }
}

pub struct EngineResult {
    sections: [SECTION_COUNT]BunAOTBytes,

    fn sectionSlice(section: ResultSection): []const u8 {
        const b = _.sections[@intFromEnum(section)];
        if (b.len == 0) return "";
        if (p := b.ptr) {
            return unsafe { p[0..b.len] };
        }
        return "";
    }
}

pub fn toWords(allocator: std.mem.Allocator, bytes: []const u8): std.array_list.Managed(u64)! {
    let words = std.array_list.Managed(u64).init(allocator);
    errdefer words.deinit();
    let offset: usize = 0;
    while (offset < bytes.len) : (offset += 8) {
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        const end = if (offset + 8 < bytes.len) offset + 8 else bytes.len;
        const n = end - offset;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            buf[i] = bytes[offset + i];
        }
        words.append(std.mem.readInt(u64, &buf, .little))?;
    }
    return words;
}

pub struct Sections {
    allocator: std.mem.Allocator,
    lengths: [SECTION_COUNT]usize,
    storage: [SECTION_COUNT]std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): Sections {
        let storage: [SECTION_COUNT]std.array_list.Managed(u8) = undefined;
        let lengths: [SECTION_COUNT]usize = undefined;
        let i: usize = 0;
        while (i < SECTION_COUNT) : (i += 1) {
            storage[i] = std.array_list.Managed(u8).init(allocator);
            lengths[i] = 0;
        }
        return Sections{ allocator: allocator, lengths: lengths, storage: storage };
    }

    ~init() {
        let i: usize = 0;
        while (i < SECTION_COUNT) : (i += 1) {
            _.storage[i].deinit();
        }
    }

    fn setSection(*_, section: ResultSection, bytes: []const u8)! {
        const idx = @intFromEnum(section);
        _.storage[idx].clearRetainingCapacity();
        _.storage[idx].appendSlice(bytes)?;
        _.lengths[idx] = bytes.len;
    }

    fn asBytes(): [SECTION_COUNT]BunAOTBytes {
        let out: [SECTION_COUNT]BunAOTBytes = undefined;
        let i: usize = 0;
        while (i < SECTION_COUNT) : (i += 1) {
            out[i] = BunAOTBytes.fromSlice(_.storage[i].items[0.._.lengths[i]]);
        }
        return out;
    }
}

pub struct ResultRecords {
    image: []const u8,
    text: []const u8,
    user_diagnostics: []const u8,
    internal_errors: []const u8,
    unseen_code: []const u8,
    builtins_used: []const u8,
    features_used: []const u8,
    locales_used: []const u8,
    worker_entries: []const u8,
    worker_starts_without_name: []const u8,
    worker_starts_from_urls: []const u8,
    missing_library_functions: []const u8,
    missing_library_modules: []const u8,
    obfuscated_sites: []const u8,
    bytes_by_module: []const u8,
    accesses: []const u8,
    type_origins: []const u8,
    access_counts: []const u8,
    type_tests: []const u8,
    allocation_remarks: []const u8,
    bytes_by_form: []const u8,
    function_names: []const u8,
    layout_names: []const u8,
    inlined_strings: []const u8,

    static fn empty(): ResultRecords {
        return ResultRecords{
            image: "", text: "", user_diagnostics: "", internal_errors: "",
            unseen_code: "", builtins_used: "", features_used: "", locales_used: "",
            worker_entries: "", worker_starts_without_name: "", worker_starts_from_urls: "",
            missing_library_functions: "", missing_library_modules: "", obfuscated_sites: "",
            bytes_by_module: "", accesses: "", type_origins: "", access_counts: "",
            type_tests: "", allocation_remarks: "", bytes_by_form: "", function_names: "",
            layout_names: "", inlined_strings: "",
        };
    }

    fn buildSections(allocator: std.mem.Allocator): Sections! {
        let s = Sections.init(allocator);
        s.setSection(.image, _.image)?;
        s.setSection(.text, _.text)?;
        s.setSection(.user_diagnostics, _.user_diagnostics)?;
        s.setSection(.internal_errors, _.internal_errors)?;
        return s;
    }
}
