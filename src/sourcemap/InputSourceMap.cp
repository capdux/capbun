// Source: bun-v1.5.0 src/sourcemap/InputSourceMap.rs | Eco: standalone
// The source map that a bundled file links to (untrusted input from `node_modules`).

pub err SourceMapError {
    InvalidJSON,
    InvalidSourceMap,
    SourceMapTooLarge,
    InvalidGeneratedColumnValue,
    InvalidSourceIndexValue,
    InvalidOriginalLineValue,
    InvalidOriginalColumnValue,
    InvalidNameIndexDelta,
    OutOfMemory,
}

const MAX_POSITION: i32 = 1 << 30;
const MAX_NAME_LEN: usize = 65536;

pub struct InputMapping {
    generated_column: i32,
    generated_line: i32,
    source_index: i32,
    original_line: i32,
    original_column: i32,
    original_name: i32,

    fn position(): u64 { return sortKey(_.generated_line, _.generated_column); }
}

fn sortKey(line: i32, column: i32): u64 {
    return (@as(u64, @as(u32, @bitCast(line))) << 32) | @as(u64, @as(u32, @bitCast(column)));
}

pub struct OwnedBytes {
    ptr: [*]u8!? = null, len: usize = 0, cap: usize = 0,

    static fn init(): OwnedBytes { return OwnedBytes{}; }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
    fn ensure(*_, extra: usize)! {
        const needed = _.len + extra;
        if (needed <= _.cap) return;
        let next_cap = if (_.cap == 0) @as(usize, 64) else _.cap * 2;
        while (next_cap < needed) next_cap *= 2;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, next_cap)?;
            if (p := _.ptr) { if (_.len > 0) @memcpy(mem[0.._.len], p[0.._.len]); std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = mem.ptr; _.cap = next_cap;
        }
    }
    fn push(*_, b: u8)! { _.ensure(1)?; if (p := _.ptr) { let q = p; unsafe { q[_.len] = b; } _.len += 1; } }
    fn append(*_, data: []const u8)! {
        if (data.len == 0) return;
        _.ensure(data.len)?;
        if (p := _.ptr) { unsafe { @memcpy(p[_.len .. _.len + data.len], data); } _.len += data.len; }
    }
}

pub union(enum) SourceLocation {
    url: OwnedBytes,
    file: OwnedBytes,
    ~init() { switch (_) { .url => |*u| u.~init(), .file => |*f| f.~init() } }
}

pub struct InputSource {
    location: SourceLocation,
    quoted_contents: OwnedBytes? = null,

    ~init() {
        _.location.~init();
        if (_.quoted_contents != null) { _.quoted_contents.?.~init(); _.quoted_contents = null; }
    }

    fn setContents(*_, contents: []const u8)! {
        let quoted = OwnedBytes.init();
        quoted.ensure(contents.len + contents.len / 8 + 2)?;
        quoted.push('"')?;
        for (b of contents) {
            if (b == '"') { quoted.append("\\\"")?; }
            else if (b == '\\') { quoted.append("\\\\")?; }
            else if (b == '\n') { quoted.append("\\n")?; }
            else if (b == '\r') { quoted.append("\\r")?; }
            else if (b == '\t') { quoted.append("\\t")?; }
            else { quoted.push(b)?; }
        }
        quoted.push('"')?;
        _.quoted_contents = move quoted;
    }
}

pub struct NameRange { start: usize, end: usize }

pub struct Budget {
    remaining: usize,
    fn spend(*_, bytes: usize)!SourceMapError {
        if (bytes > _.remaining) return error.SourceMapTooLarge;
        _.remaining -= bytes;
    }
}

struct VlqResult { delta: i32, next_pos: usize }

fn base64Val(b: u8): u8? {
    if (b >= 'A' && b <= 'Z') return b - 'A';
    if (b >= 'a' && b <= 'z') return b - 'a' + 26;
    if (b >= '0' && b <= '9') return b - '0' + 52;
    if (b == '+') return 62;
    if (b == '/') return 63;
    return null;
}

fn decodeVlqStrict(input: []const u8, start: usize): VlqResult? {
    let shift: u6 = 0;
    let value: u32 = 0;
    let i: usize = start;
    while (i < input.len) {
        const digit = base64Val(input[i]) ?? return null;
        i += 1;
        if (shift >= 32) return null;
        value |= @as(u32, digit & 31) << @as(u5, @intCast(shift));
        shift += 5;
        if ((digit & 32) == 0) {
            const mag: i32 = @intCast(value >> 1);
            return VlqResult{ delta: if ((value & 1) != 0) -mag else mag, next_pos: i };
        }
    }
    return null;
}

fn readField(input: []const u8, pos: *usize, val: *i32, min_v: i32, max_v: i32): bool {
    const res = decodeVlqStrict(input, pos.*) ?? return false;
    pos.* = res.next_pos;
    const sum = @addWithOverflow(val.*, res.delta);
    if (sum[1] != 0 || sum[0] < min_v || sum[0] >= max_v) return false;
    val.* = sum[0];
    return true;
}

fn isEndOfMapping(input: []const u8, pos: usize): bool {
    return pos >= input.len || input[pos] == ',' || input[pos] == ';';
}

pub struct InputSourceMap {
    sources_ptr: [*]InputSource!? = null,
    sources_len: usize = 0,
    sources_cap: usize = 0,
    names_ptr: [*]NameRange!? = null,
    names_len: usize = 0,
    names_cap: usize = 0,
    name_bytes: OwnedBytes = OwnedBytes{},
    mappings_ptr: [*]InputMapping!? = null,
    mappings_len: usize = 0,
    mappings_cap: usize = 0,

    static fn init(): InputSourceMap { return InputSourceMap{}; }

    ~init() {
        if (sp := _.sources_ptr) {
            let i: usize = 0;
            while (i < _.sources_len) : (i += 1) { unsafe { sp[i].~init(); } }
            unsafe { std.heap.c_allocator.free(sp[0.._.sources_cap]); }
            _.sources_ptr = null; _.sources_len = 0; _.sources_cap = 0;
        }
        if (np := _.names_ptr) { unsafe { std.heap.c_allocator.free(np[0.._.names_cap]); } _.names_ptr = null; _.names_len = 0; _.names_cap = 0; }
        if (mp := _.mappings_ptr) { unsafe { std.heap.c_allocator.free(mp[0.._.mappings_cap]); } _.mappings_ptr = null; _.mappings_len = 0; _.mappings_cap = 0; }
        _.name_bytes.~init();
    }

    fn mappingsSlice(): []const InputMapping {
        if (mp := _.mappings_ptr) return unsafe { mp[0.._.mappings_len] };
        let empty: [0]InputMapping = undefined;
        return empty[0..0];
    }

    fn pushSource(*_, move src: InputSource)! {
        if (_.sources_len == _.sources_cap) {
            const next = if (_.sources_cap == 0) @as(usize, 8) else _.sources_cap * 2;
            unsafe {
                const mem = std.heap.c_allocator.alloc(InputSource, next)?;
                if (p := _.sources_ptr) { if (_.sources_len > 0) @memcpy(mem[0.._.sources_len], p[0.._.sources_len]); std.heap.c_allocator.free(p[0.._.sources_cap]); }
                _.sources_ptr = mem.ptr; _.sources_cap = next;
            }
        }
        if (p := _.sources_ptr) { let q = p; unsafe { q[_.sources_len] = move src; } _.sources_len += 1; }
    }

    fn pushNameRange(*_, r: NameRange)! {
        if (_.names_len == _.names_cap) {
            const next = if (_.names_cap == 0) @as(usize, 16) else _.names_cap * 2;
            unsafe {
                const mem = std.heap.c_allocator.alloc(NameRange, next)?;
                if (p := _.names_ptr) { if (_.names_len > 0) @memcpy(mem[0.._.names_len], p[0.._.names_len]); std.heap.c_allocator.free(p[0.._.names_cap]); }
                _.names_ptr = mem.ptr; _.names_cap = next;
            }
        }
        if (p := _.names_ptr) { let q = p; unsafe { q[_.names_len] = r; } _.names_len += 1; }
    }

    fn pushMapping(*_, m: InputMapping)! {
        if (_.mappings_len == _.mappings_cap) {
            const next = if (_.mappings_cap == 0) @as(usize, 64) else _.mappings_cap * 2;
            unsafe {
                const mem = std.heap.c_allocator.alloc(InputMapping, next)?;
                if (p := _.mappings_ptr) { if (_.mappings_len > 0) @memcpy(mem[0.._.mappings_len], p[0.._.mappings_len]); std.heap.c_allocator.free(p[0.._.mappings_cap]); }
                _.mappings_ptr = mem.ptr; _.mappings_cap = next;
            }
        }
        if (p := _.mappings_ptr) { let q = p; unsafe { q[_.mappings_len] = m; } _.mappings_len += 1; }
    }

    fn addSection(
        *_, mappings_str: []const u8, source_root: []const u8,
        sources: []const []const u8, sources_content: []const ([]const u8)?,
        names: []const []const u8, line_offset: i32, column_offset: i32, budget: *Budget,
    )!SourceMapError {
        if (mappings_str.len == 0 || sources.len == 0) return;
        if (line_offset < 0 || column_offset < 0) return error.InvalidSourceMap;
        budget.spend((@sizeOf(InputSource) + source_root.len) *| sources.len)?;

        let state = InputMapping{
            generated_line: line_offset, generated_column: column_offset,
            source_index: @intCast(_.sources_len), original_line: 0, original_column: 0,
            original_name: @intCast(_.names_len),
        };
        const sep = if (source_root.len == 0 || source_root[source_root.len - 1] == '/') "" else "/";
        let si: usize = 0;
        while (si < sources.len) : (si += 1) {
            let url_buf = OwnedBytes.init();
            url_buf.append(source_root) catch return error.OutOfMemory;
            url_buf.append(sep) catch return error.OutOfMemory;
            url_buf.append(sources[si]) catch return error.OutOfMemory;
            let src = InputSource{ location: SourceLocation{ url: move url_buf }, quoted_contents: null };
            if (si < sources_content.len) {
                if (content := sources_content[si]) { src.setContents(content) catch return error.OutOfMemory; }
            }
            _.pushSource(move src) catch return error.OutOfMemory;
        }
        for (nm of names) {
            const start = _.name_bytes.len;
            if (nm.len <= MAX_NAME_LEN) { _.name_bytes.append(nm) catch return error.OutOfMemory; }
            _.pushNameRange(NameRange{ start: start, end: _.name_bytes.len }) catch return error.OutOfMemory;
        }

        const src_min = state.source_index;
        const src_max: i32 = @intCast(_.sources_len);
        const name_min = state.original_name;
        const name_max: i32 = @intCast(_.names_len);
        let pos: usize = 0;
        while (pos < mappings_str.len) {
            if (mappings_str[pos] == ';') { state.generated_line = state.generated_line +| 1; state.generated_column = 0; }
            if (isEndOfMapping(mappings_str, pos)) { pos += 1; continue; }
            if (!readField(mappings_str, *pos, *state.generated_column, 0, std.math.maxInt(i32))) return error.InvalidGeneratedColumnValue;
            if (isEndOfMapping(mappings_str, pos)) continue;
            if (!readField(mappings_str, *pos, *state.source_index, src_min, src_max)) return error.InvalidSourceIndexValue;
            if (!readField(mappings_str, *pos, *state.original_line, 0, MAX_POSITION)) return error.InvalidOriginalLineValue;
            if (!readField(mappings_str, *pos, *state.original_column, 0, MAX_POSITION)) return error.InvalidOriginalColumnValue;
            let orig_name: i32 = -1;
            if (!isEndOfMapping(mappings_str, pos)) {
                if (!readField(mappings_str, *pos, *state.original_name, name_min, name_max) || !isEndOfMapping(mappings_str, pos)) return error.InvalidNameIndexDelta;
                orig_name = state.original_name;
            }
            let entry = state;
            entry.original_name = orig_name;
            _.pushMapping(entry) catch return error.OutOfMemory;
        }
    }

    fn find(line: i32, column: i32, hint: *usize): InputMapping? {
        const list = _.mappingsSlice();
        const pos = sortKey(line, column);
        let lo: usize = 0;
        let hi: usize = list.len;
        if (hint.* < list.len && list[hint.*].position() <= pos) { lo = hint.*; }
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (list[mid].position() <= pos) { lo = mid + 1; } else { hi = mid; }
        }
        hint.* = lo;
        if (lo == 0) return null;
        const m = list[lo - 1];
        return if (m.generated_line == line) m else null;
    }

    fn originalName(mapping: InputMapping): ([]const u8)? {
        if (mapping.original_name < 0) return null;
        const idx: usize = @intCast(mapping.original_name);
        if (idx >= _.names_len) return null;
        if (np := _.names_ptr) {
            const r = unsafe { np[idx] };
            const bytes = _.name_bytes.slice();
            if (r.end <= bytes.len) return bytes[r.start..r.end];
        }
        return null;
    }
}
