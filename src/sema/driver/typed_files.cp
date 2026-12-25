// Source: bun-v1.5.0 src/sema/driver/typed_files.rs | Eco: standalone
//! Re-attaches TypeScript types to bundled JavaScript outputs using source maps and checker metadata.

pub type FileId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type MemberId = u32;
pub type ParamId = u32;
pub type VarDeclId = u32;
pub type CallId = u32;
pub type BranchesId = u32;
pub type PropId = u32;
pub type ImportId = u32;
pub type ImportSpecId = u32;
pub type ExportSpecId = u32;
pub type EnumId = u32;
pub type EnumMemberId = u32;
pub type InterfaceId = u32;
pub type TypeAliasId = u32;
pub type ModuleId = u32;
pub type TypeNodeId = u32;
pub type TypeParamId = u32;
pub type NameId = u32;
pub type CaseId = u32;
pub type NodeId = u32;
pub type SymbolRef = u32;
pub type TypeId = u32;
pub type SignatureId = u32;
pub type AtomId = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const NODE_FILE: NodeId = 0;
pub const TYPE_UNDEFINED: TypeId = 1;

// ============================================================================
// 1. Owned RAII Containers & Safe Allocator Primitives
// ============================================================================

pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn sliceMut(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn last(): u8? {
        if (_.len_val == 0) return null;
        return unsafe { _.ptr.?[_.len_val - 1] };
    }

    fn clear(*_) { _.len_val = 0; }

    fn ensureCap(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            let mem = std.heap.page_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                if (_.len_val > 0) std.mem.copyForwards(u8, mem[0.._.len_val], old[0.._.len_val]);
                std.heap.page_allocator.free(old[0.._.cap_val]);
            }
            _.ptr = mem.ptr;
            _.cap_val = new_cap;
        }
    }

    fn push(*_, byte: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe { _.ptr.?[_.len_val] = byte; }
        _.len_val += 1;
    }

    fn pushRepeated(*_, byte: u8, count: usize) {
        if (count == 0) return;
        _.ensureCap(_.len_val + count);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            unsafe { _.ptr.?[_.len_val + i] = byte; }
        }
        _.len_val += count;
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.ensureCap(_.len_val + data.len);
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }

    fn appendUsize(*_, value: usize) {
        let tmp: [32]u8 = undefined;
        let v = value;
        if (v == 0) {
            _.push('0');
            return;
        }
        let n: usize = 0;
        while (v > 0) {
            tmp[n] = @as(u8, @intCast(v % 10)) + '0';
            v /= 10;
            n += 1;
        }
        let i = n;
        while (i > 0) {
            i -= 1;
            _.push(tmp[i]);
        }
    }

    fn splice(*_, start: usize, end: usize, replacement: []const u8) {
        const s = if (start > _.len_val) _.len_val else start;
        const e = if (end > _.len_val) _.len_val else if (end < s) s else end;
        let next = ByteBuf{};
        next.ensureCap(s + replacement.len + (_.len_val - e));
        const cur = _.slice();
        next.appendSlice(cur[0..s]);
        next.appendSlice(replacement);
        next.appendSlice(cur[e.._.len_val]);
        _.~init();
        _.ptr = next.ptr;
        _.len_val = next.len_val;
        _.cap_val = next.cap_val;
        next.ptr = null;
        next.len_val = 0;
        next.cap_val = 0;
    }

    static fn withCapacity(cap: usize): ByteBuf {
        let out = ByteBuf{};
        if (cap > 0) out.ensureCap(cap);
        return move out;
    }

    static fn fromSlice(data: []const u8): ByteBuf {
        let out = ByteBuf{};
        out.appendSlice(data);
        return move out;
    }

    static fn concat2(a: []const u8, b: []const u8): ByteBuf {
        let out = ByteBuf.withCapacity(a.len + b.len);
        out.appendSlice(a);
        out.appendSlice(b);
        return move out;
    }

    static fn concat3(a: []const u8, b: []const u8, c: []const u8): ByteBuf {
        let out = ByteBuf.withCapacity(a.len + b.len + c.len);
        out.appendSlice(a);
        out.appendSlice(b);
        out.appendSlice(c);
        return move out;
    }

    fn clone(): ByteBuf {
        return ByteBuf.fromSlice(_.slice());
    }

    fn take(*_): ByteBuf {
        let out = ByteBuf{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
        return move out;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }

    fn ensureCap(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            let mem = std.heap.page_allocator.alloc(T, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                if (_.len_val > 0) std.mem.copyForwards(T, mem[0.._.len_val], old[0.._.len_val]);
                std.heap.page_allocator.free(old[0.._.cap_val]);
            }
            _.ptr = mem.ptr;
            _.cap_val = new_cap;
        }
    }

    fn push(*_, item: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    fn last(): T? {
        if (_.len_val == 0) return null;
        return unsafe { _.ptr.?[_.len_val - 1] };
    }

    fn get(index: usize): T? {
        if (index >= _.len_val) return null;
        return unsafe { _.ptr.?[index] };
    }

    fn set(*_, index: usize, value: T) {
        if (index < _.len_val) {
            unsafe { _.ptr.?[index] = value; }
        }
    }

    fn reverse(*_) {
        if (_.len_val < 2) return;
        let i: usize = 0;
        let j: usize = _.len_val - 1;
        while (i < j) {
            unsafe {
                const a = _.ptr.?[i];
                _.ptr.?[i] = _.ptr.?[j];
                _.ptr.?[j] = a;
            }
            i += 1;
            j -= 1;
        }
    }

    fn resizeFill(*_, count: usize, fill: T) {
        _.ensureCap(count);
        let i: usize = _.len_val;
        while (i < count) : (i += 1) {
            unsafe { _.ptr.?[i] = fill; }
        }
        _.len_val = count;
    }

    fn clone(): VecBuf<T> {
        let out = VecBuf<T>{};
        if (_.len_val > 0) {
            out.ensureCap(_.len_val);
            unsafe { std.mem.copyForwards(T, out.ptr.?[0.._.len_val], _.ptr.?[0.._.len_val]); }
            out.len_val = _.len_val;
        }
        return move out;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct BytesList {
    ptr: ([*]ByteBuf!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn at(index: usize): []const u8 {
        return unsafe { _.ptr.?[index].slice() };
    }

    fn push(*_, move item: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(ByteBuf, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(ByteBuf, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    fn pushSlice(*_, data: []const u8) {
        _.push(ByteBuf.fromSlice(data));
    }

    fn contains(needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (bytesEql(_.at(i), needle)) return true;
        }
        return false;
    }

    fn insertUnique(*_, data: []const u8): bool {
        if (_.contains(data)) return false;
        _.pushSlice(data);
        return true;
    }

    fn join(sep: []const u8): ByteBuf {
        let out = ByteBuf{};
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (i > 0) out.appendSlice(sep);
            out.appendSlice(_.at(i));
        }
        return move out;
    }

    fn sortAndDedup(*_) {
        if (_.len_val < 2) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0 && bytesCmp(_.at(j - 1), _.at(j)) > 0) {
                unsafe {
                    const tmp = _.ptr.?[j - 1];
                    _.ptr.?[j - 1] = _.ptr.?[j];
                    _.ptr.?[j] = tmp;
                }
                j -= 1;
            }
        }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.len_val) : (read += 1) {
            if (!bytesEql(_.at(write - 1), _.at(read))) {
                if (write != read) {
                    unsafe {
                        _.ptr.?[write].~init();
                        _.ptr.?[write] = _.ptr.?[read];
                        _.ptr.?[read].ptr = null;
                        _.ptr.?[read].len_val = 0;
                        _.ptr.?[read].cap_val = 0;
                    }
                }
                write += 1;
            } else {
                unsafe { _.ptr.?[read].~init(); }
            }
        }
        _.len_val = write;
    }

    fn clone(): BytesList {
        let out = BytesList{};
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            out.pushSlice(_.at(i));
        }
        return move out;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct BytesPair {
    first: ByteBuf = ByteBuf{},
    second: ByteBuf = ByteBuf{},

    ~init() {
        _.first.~init();
        _.second.~init();
    }
}

pub struct BytesPairList {
    ptr: ([*]BytesPair!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn push(*_, move first: ByteBuf, move second: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(BytesPair, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(BytesPair, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = BytesPair{ first: move first, second: move second }; }
        _.len_val += 1;
    }

    fn firstAt(index: usize): []const u8 { return unsafe { _.ptr.?[index].first.slice() }; }
    fn secondAt(index: usize): []const u8 { return unsafe { _.ptr.?[index].second.slice() }; }

    fn setSecond(*_, index: usize, move value: ByteBuf) {
        unsafe {
            _.ptr.?[index].second.~init();
            _.ptr.?[index].second = move value;
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct U32Pair {
    a: u32 = 0,
    b: u32 = 0,
}

pub struct U32Triple {
    a: u32 = 0,
    b: u32 = 0,
    c: u32 = 0,
}

pub struct UsizePair {
    a: usize = 0,
    b: usize = 0,
}

pub struct ParentLink {
    parent: ExprId = ID_NONE,
    place: usize = 0,
    valid: bool = false,
}

pub struct SlicePair {
    first: []const u8 = "",
    second: []const u8 = "",
}

// ============================================================================
// 2. Byte, Path, Trivia, and Line Utilities
// ============================================================================

pub fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn bytesCmp(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

pub fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return bytesEql(haystack[0..prefix.len], prefix);
}

pub fn bytesEndsWith(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return bytesEql(haystack[haystack.len - suffix.len..haystack.len], suffix);
}

pub fn bytesStripPrefix(haystack: []const u8, prefix: []const u8): ([]const u8)? {
    if (!bytesStartsWith(haystack, prefix)) return null;
    return haystack[prefix.len..haystack.len];
}

pub fn bytesStripSuffix(haystack: []const u8, suffix: []const u8): ([]const u8)? {
    if (!bytesEndsWith(haystack, suffix)) return null;
    return haystack[0..haystack.len - suffix.len];
}

pub fn bytesTrimAscii(bytes: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = bytes.len;
    while (start < end && isAsciiWhitespace(bytes[start])) start += 1;
    while (end > start && isAsciiWhitespace(bytes[end - 1])) end -= 1;
    return bytes[start..end];
}

pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

pub fn isWordByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$' || b >= 0x80;
}

pub fn lastIndexOfChar(bytes: []const u8, needle: u8): usize? {
    let i = bytes.len;
    while (i > 0) {
        i -= 1;
        if (bytes[i] == needle) return i;
    }
    return null;
}

pub fn indexOfChar(bytes: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (bytes[i] == needle) return i;
    }
    return null;
}

pub fn indexOfAny(bytes: []const u8, needles: []const u8): usize? {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        let j: usize = 0;
        while (j < needles.len) : (j += 1) {
            if (bytes[i] == needles[j]) return i;
        }
    }
    return null;
}

pub fn containsChar(bytes: []const u8, needle: u8): bool {
    return indexOfChar(bytes, needle) != null;
}

fn isBlank(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (bytes[i] != ' ' && bytes[i] != '\t') return false;
    }
    return true;
}

fn lineStart(text: []const u8, at: usize): usize {
    const capped = if (at > text.len) text.len else at;
    if (nl := lastIndexOfChar(text[0..capped], '\n')) return nl + 1;
    return 0;
}

fn partitionPointRanges(ranges: []const U32Pair, at: u32): usize {
    let lo: usize = 0;
    let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (ranges[mid].a <= at) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

fn isInside(sorted_ranges: []const U32Pair, at: u32): bool {
    const until = partitionPointRanges(sorted_ranges, at);
    if (until == 0) return false;
    return at < sorted_ranges[until - 1].b;
}

fn isCovered(sorted_ranges: []const U32Pair, start: u32, end: u32): bool {
    const until = partitionPointRanges(sorted_ranges, start);
    if (until == 0) return false;
    return end <= sorted_ranges[until - 1].b;
}

fn sortU32Slice(items: []u32) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn sortAndDedupU32(vec: *VecBuf<u32>) {
    if (vec.len_val < 2) return;
    sortU32Slice(vec.sliceMut());
    let write: usize = 1;
    let read: usize = 1;
    while (read < vec.len_val) : (read += 1) {
        const cur = vec.get(read).?;
        if (cur != vec.get(write - 1).?) {
            vec.set(write, cur);
            write += 1;
        }
    }
    vec.len_val = write;
}

fn sortAndDedupUsize(vec: *VecBuf<usize>) {
    if (vec.len_val < 2) return;
    let s = vec.sliceMut();
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i];
        let j = i;
        while (j > 0 && s[j - 1] > key) {
            s[j] = s[j - 1];
            j -= 1;
        }
        s[j] = key;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < vec.len_val) : (read += 1) {
        const cur = vec.get(read).?;
        if (cur != vec.get(write - 1).?) {
            vec.set(write, cur);
            write += 1;
        }
    }
    vec.len_val = write;
}

fn sortU32Pairs(items: []U32Pair) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].a > key.a || (items[j - 1].a == key.a && items[j - 1].b > key.b))) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn merged(move ranges: VecBuf<U32Pair>): VecBuf<U32Pair> {
    let input = move ranges;
    sortU32Pairs(input.sliceMut());
    let out = VecBuf<U32Pair>{};
    let i: usize = 0;
    while (i < input.len()) : (i += 1) {
        const r = input.get(i).?;
        if (out.len() > 0) {
            const last = out.get(out.len() - 1).?;
            if (r.a < last.b) {
                const max_b = if (r.b > last.b) r.b else last.b;
                out.set(out.len() - 1, U32Pair{ a: last.a, b: max_b });
                continue;
            }
        }
        out.push(r);
    }
    return move out;
}

fn isTypescript(path: []const u8): bool {
    return bytesEndsWith(path, ".ts")
        || bytesEndsWith(path, ".tsx")
        || bytesEndsWith(path, ".mts")
        || bytesEndsWith(path, ".cts");
}

pub fn javascriptPathBeside(path: []const u8): ByteBuf? {
    if (stem := bytesStripSuffix(path, ".ts")) return ByteBuf.concat2(stem, ".js");
    if (stem := bytesStripSuffix(path, ".tsx")) return ByteBuf.concat2(stem, ".js");
    if (stem := bytesStripSuffix(path, ".mts")) return ByteBuf.concat2(stem, ".mjs");
    if (stem := bytesStripSuffix(path, ".cts")) return ByteBuf.concat2(stem, ".cjs");
    return null;
}

pub fn typedPathBeside(path: []const u8): ByteBuf? {
    if (stem := bytesStripSuffix(path, ".js")) return ByteBuf.concat2(stem, ".ts");
    if (stem := bytesStripSuffix(path, ".mjs")) return ByteBuf.concat2(stem, ".mts");
    if (stem := bytesStripSuffix(path, ".cjs")) return ByteBuf.concat2(stem, ".cts");
    return null;
}

pub fn computeEcmaLineStarts(text: []const u8): VecBuf<u32> {
    let starts = VecBuf<u32>{};
    starts.push(0);
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '\n') {
            i += 1;
            starts.push(@as(u32, @intCast(i)));
        } else if (b == '\r') {
            i += 1;
            if (i < text.len && text[i] == '\n') i += 1;
            starts.push(@as(u32, @intCast(i)));
        } else if (b == 0xE2 && i + 2 < text.len && text[i + 1] == 0x80 && (text[i + 2] == 0xA8 || text[i + 2] == 0xA9)) {
            i += 3;
            starts.push(@as(u32, @intCast(i)));
        } else {
            i += 1;
        }
    }
    return move starts;
}

pub fn skipTrivia(text: []const u8, start: usize): usize {
    let i = start;
    while (i < text.len) {
        const b = text[i];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C) {
            i += 1;
            continue;
        }
        if (b == '/' && i + 1 < text.len) {
            if (text[i + 1] == '/') {
                i += 2;
                while (i < text.len && text[i] != '\n' && text[i] != '\r') i += 1;
                continue;
            }
            if (text[i + 1] == '*') {
                i += 2;
                while (i + 1 < text.len && !(text[i] == '*' && text[i + 1] == '/')) i += 1;
                if (i + 1 < text.len) i += 2 else i = text.len;
                continue;
            }
        }
        break;
    }
    return i;
}

pub fn skipTriviaBack(text: []const u8, end: usize): usize {
    let i = if (end > text.len) text.len else end;
    while (i > 0) {
        const b = text[i - 1];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C) {
            i -= 1;
            continue;
        }
        if (i >= 2 && text[i - 2] == '*' && text[i - 1] == '/') {
            let j = i - 2;
            let found = false;
            while (j >= 2) {
                if (text[j - 2] == '/' && text[j - 1] == '*') {
                    i = j - 2;
                    found = true;
                    break;
                }
                j -= 1;
            }
            if (found) continue;
        }
        break;
    }
    return i;
}

pub fn tokenEnd(text: []const u8, start: usize): usize {
    if (start >= text.len) return text.len;
    const b = text[start];
    if (isWordByte(b)) {
        let i = start + 1;
        while (i < text.len && isWordByte(text[i])) i += 1;
        return i;
    }
    if (b == '"' || b == '\'' || b == '`') {
        let i = start + 1;
        while (i < text.len) {
            if (text[i] == '\\' && i + 1 < text.len) {
                i += 2;
                continue;
            }
            if (text[i] == b) return i + 1;
            i += 1;
        }
        return text.len;
    }
    if (start + 2 < text.len) {
        if ((b == '=' && text[start + 1] == '=' && text[start + 2] == '=')
            || (b == '!' && text[start + 1] == '=' && text[start + 2] == '=')
            || (b == '>' && text[start + 1] == '>' && text[start + 2] == '>')
            || (b == '.' && text[start + 1] == '.' && text[start + 2] == '.'))
        {
            return start + 3;
        }
    }
    if (start + 1 < text.len) {
        const n = text[start + 1];
        if ((b == '=' && (n == '=' || n == '>'))
            || (b == '!' && n == '=')
            || (b == '<' && (n == '=' || n == '<'))
            || (b == '>' && (n == '=' || n == '>'))
            || (b == '&' && (n == '&' || n == '='))
            || (b == '|' && (n == '|' || n == '='))
            || (b == '?' && (n == '?' || n == '.'))
            || (b == '+' && (n == '+' || n == '='))
            || (b == '-' && (n == '-' || n == '='))
            || (b == '*' && (n == '*' || n == '=')))
        {
            return start + 2;
        }
    }
    return start + 1;
}

// ============================================================================
// 3. Standalone HIR / AST / Sema / Checker / Services Types
// ============================================================================

pub enum Level: u8 {
    Lowest = 0,
    Comma = 1,
    Yield = 2,
    Assign = 3,
    Conditional = 4,
    NullishCoalescing = 5,
    LogicalOr = 6,
    LogicalAnd = 7,
    BitwiseOr = 8,
    BitwiseXor = 9,
    BitwiseAnd = 10,
    Equals = 11,
    Compare = 12,
    Shift = 13,
    Add = 14,
    Multiply = 15,
    Exponentiation = 16,
    Prefix = 17,
    Postfix = 18,
    New = 19,
    Call = 20,
    Member = 21,

    fn rank(): u8 { return @intFromEnum(_); }
    fn lt(other: Level): bool { return _.rank() < other.rank(); }
    fn gte(other: Level): bool { return _.rank() >= other.rank(); }

    fn addOne(): Level {
        const r = _.rank();
        if (r >= 21) return .Member;
        return @enumFromInt(r + 1);
    }
}

pub enum BinOp: u8 {
    Comma,
    Nullish,
    Or,
    And,
    BitOr,
    BitXor,
    BitAnd,
    EqEq,
    NotEq,
    EqEqEq,
    NotEqEq,
    Lt,
    Le,
    Gt,
    Ge,
    In,
    Instanceof,
    Shl,
    Shr,
    UShr,
    Add,
    Sub,
    Mul,
    Div,
    Rem,
    Pow,
}

pub enum UnOp: u8 {
    Minus,
    Plus,
    Not,
    BitNot,
    Typeof,
    Void,
    Delete,
    PreInc,
    PreDec,
    PostInc,
    PostDec,
}

pub enum Chain: u8 {
    No,
    Start,
    Continue,
}

pub struct Flags {
    bits: u32 = 0,

    static fn empty(): Flags { return Flags{ bits: 0 }; }
    static fn raw(v: u32): Flags { return Flags{ bits: v }; }

    fn contains(other: Flags): bool { return (_.bits & other.bits) == other.bits; }
    fn intersects(other: Flags): bool { return (_.bits & other.bits) != 0; }
    fn isEmpty(): bool { return _.bits == 0; }
    fn unionWith(other: Flags): Flags { return Flags{ bits: _.bits | other.bits }; }
}

pub const FLAG_ASYNC: Flags = Flags{ bits: 1 << 0 };
pub const FLAG_ABSTRACT: Flags = Flags{ bits: 1 << 1 };
pub const FLAG_AMBIENT: Flags = Flags{ bits: 1 << 2 };
pub const FLAG_OPTIONAL: Flags = Flags{ bits: 1 << 3 };
pub const FLAG_DEFINITE: Flags = Flags{ bits: 1 << 4 };
pub const FLAG_PUBLIC: Flags = Flags{ bits: 1 << 5 };
pub const FLAG_PRIVATE: Flags = Flags{ bits: 1 << 6 };
pub const FLAG_PROTECTED: Flags = Flags{ bits: 1 << 7 };
pub const FLAG_STATIC: Flags = Flags{ bits: 1 << 8 };
pub const FLAG_OVERRIDE: Flags = Flags{ bits: 1 << 9 };
pub const FLAG_READONLY: Flags = Flags{ bits: 1 << 10 };
pub const FLAG_EXPORT: Flags = Flags{ bits: 1 << 11 };
pub const FLAG_DEFAULT: Flags = Flags{ bits: 1 << 12 };
pub const FLAG_CONST: Flags = Flags{ bits: 1 << 13 };
pub const FLAG_TYPE_ONLY: Flags = Flags{ bits: 1 << 14 };
pub const FLAG_PARAMETER_PROPERTY: Flags = Flags{ bits: 1 << 15 };
pub const FLAG_REST: Flags = Flags{ bits: 1 << 16 };

pub enum FnKind: u8 { Decl, Expr, Arrow, Method, StaticBlock }
pub enum FnBodyKind: u8 { None, Block, Expr }

pub struct FnBody {
    kind: FnBodyKind = .None,
    list_start: u32 = 0,
    list_len: u32 = 0,
    expr_id: ExprId = ID_NONE,
}

pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum MemberKind: u8 { Property, Method, Constructor, IndexSignature, StaticBlock }
pub enum PropKind: u8 { Init, Shorthand, Method, Get, Set }
pub enum NameKind: u8 { Identifier, String, Numeric, Computed }
pub enum PropKeyKind: u8 { Name, Computed, Private }

pub struct PropKey {
    kind: PropKeyKind = .Name,
    atom: AtomId = 0,
    expr: ExprId = ID_NONE,
}

pub enum ModuleNameKind: u8 { Ident, String }
pub enum ImportPhase: u8 { Evaluation, Defer, Source }
pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx }
pub enum FileKindTag: u8 { Code, Declaration, Js }

pub struct SpanRange {
    start: u32 = 0,
    len_val: u32 = 0,

    fn isEmpty(): bool { return _.len_val == 0; }
    fn len(): usize { return @as(usize, _.len_val); }
    fn end(): u32 { return _.start + _.len_val; }
}

pub struct IdList {
    start: u32 = 0,
    len_val: u32 = 0,

    fn isEmpty(): bool { return _.len_val == 0; }
    fn len(): usize { return @as(usize, _.len_val); }
}

pub struct LocSpan {
    start: u32 = 0,
    end: u32 = 0,
}

pub enum PatKindTag: u8 { Missing, Ident, Object, Array }

pub struct Pat {
    kind: PatKindTag = .Missing,
    pos: u32 = 0,
    end: u32 = 0,
    atom: AtomId = 0,
    items: SpanRange = SpanRange{},
}

pub struct ObjPatProp {
    value: PatId = ID_NONE,
}

pub struct ArrPatElem {
    pat: PatId = ID_NONE,
}

pub struct VarDecl {
    kind: VarKind = .Const,
    pat: PatId = ID_NONE,
    ty: TypeNodeId = ID_NONE,
    init: ExprId = ID_NONE,
    flags: Flags = Flags{},
}

pub struct Param {
    pat: PatId = ID_NONE,
    ty: TypeNodeId = ID_NONE,
    default_expr: ExprId = ID_NONE,
    pos: u32 = 0,
    flags: Flags = Flags{},
}

pub struct Func {
    kind: FnKind = .Decl,
    start: u32 = 0,
    anchor: u32 = 0,
    name: AtomId = 0,
    name_pos: u32 = 0,
    flags: Flags = Flags{},
    type_params: SpanRange = SpanRange{},
    this_param: ParamId = ID_NONE,
    params: SpanRange = SpanRange{},
    ret: TypeNodeId = ID_NONE,
    body: FnBody = FnBody{},
}

pub struct ClassDecl {
    start: u32 = 0,
    name: AtomId = 0,
    name_pos: u32 = 0,
    modifiers: SpanRange = SpanRange{},
    type_params: SpanRange = SpanRange{},
    extends_expr: ExprId = ID_NONE,
    extends_args: u32 = ID_NONE,
    other_extends: IdList = IdList{},
    implements_list: IdList = IdList{},
    other_implements: IdList = IdList{},
    members: SpanRange = SpanRange{},
}

pub struct Member {
    kind: MemberKind = .Property,
    start: u32 = 0,
    loc: LocSpan = LocSpan{},
    name_pos: u32 = 0,
    key: PropKey = PropKey{},
    flags: Flags = Flags{},
    modifiers: SpanRange = SpanRange{},
    ty: TypeNodeId = ID_NONE,
    init: ExprId = ID_NONE,
    func: FnId = ID_NONE,
}

pub struct CallData {
    callee: ExprId = ID_NONE,
    args: IdList = IdList{},
    type_args: u32 = ID_NONE,
    close_pos: u32 = ID_NONE,
    chain: Chain = .No,
}

pub struct Branches {
    yes: ExprId = ID_NONE,
    no: ExprId = ID_NONE,
}

pub struct Prop {
    kind: PropKind = .Init,
    name_kind: NameKind = .Identifier,
    key: PropKey = PropKey{},
    pos: u32 = 0,
    value: ExprId = ID_NONE,
}

pub struct ImportSpec {
    type_only: bool = false,
    start: u32 = 0,
    pos: u32 = 0,
    imported_pos: u32 = 0,
}

pub struct ExportSpec {
    type_only: bool = false,
    start: u32 = 0,
    pos: u32 = 0,
}

pub struct ImportDecl {
    stmt: StmtId = ID_NONE,
    type_only: bool = false,
    phase: ImportPhase = .Evaluation,
    default_atom: AtomId = 0,
    default_pos: u32 = 0,
    namespace_atom: AtomId = 0,
    namespace_pos: u32 = 0,
    named: SpanRange = SpanRange{},
    has_named_imports: bool = false,
    clause_end: u32 = 0,
}

pub struct ExportNamedDecl {
    type_only: bool = false,
}

pub struct ImportEqualsDecl {
    flags: Flags = Flags{},
}

pub struct EnumMember {
    name_kind: NameKind = .Identifier,
    name: AtomId = 0,
    pos: u32 = 0,
}

pub struct EnumDecl {
    stmt: StmtId = ID_NONE,
    name_pos: u32 = 0,
    members: SpanRange = SpanRange{},
}

pub struct InterfaceDecl {
    stmt: StmtId = ID_NONE,
    name_pos: u32 = 0,
}

pub struct TypeAliasDecl {
    stmt: StmtId = ID_NONE,
    name_pos: u32 = 0,
}

pub struct ModuleDecl {
    stmt: StmtId = ID_NONE,
    name_kind: ModuleNameKind = .Ident,
    name_pos: u32 = 0,
    body: IdList = IdList{},
}

pub struct TypeParam {
    start: u32 = 0,
    end: u32 = 0,
    pos: u32 = 0,
}

pub struct CaseClause {
    test_expr: ExprId = ID_NONE,
    body: IdList = IdList{},
}

pub enum ModifierKindTag: u8 { Keyword, Decorator }

pub struct Modifier {
    kind: ModifierKindTag = .Keyword,
    pos: u32 = 0,
    flag_val: Flags = Flags{},
    decorator_expr: ExprId = ID_NONE,
}

pub struct CommentDirective {
    start: u32 = 0,
    end: u32 = 0,
}

pub struct NameRef {
    pos_val: u32 = 0,
    qualified: bool = false,

    fn pos(): u32 { return _.pos_val; }
    fn isQualified(): bool { return _.qualified; }
}

pub struct SpecifierUse {
    spec: AtomId = 0,
    pos: u32 = 0,
}

pub struct ParseDiagnostic {
    start: u32 = 0,
}

pub enum StmtKindTag: u8 {
    Empty,
    Block,
    Expr,
    Return,
    Throw,
    If,
    While,
    DoWhile,
    For,
    ForIn,
    ForOf,
    Switch,
    Try,
    Var,
    Fn,
    Class,
    Interface,
    TypeAlias,
    Enum,
    Module,
    Import,
    ImportEquals,
    ExportNamed,
    ExportStar,
    ExportDefault,
    ExportAssign,
    ExportAsNamespace,
}

pub struct Stmt {
    kind: StmtKindTag = .Empty,
    start: u32 = 0,
    loc: LocSpan = LocSpan{},
    id: u32 = ID_NONE,
    aux_id: u32 = ID_NONE,
    list: IdList = IdList{},
    span: SpanRange = SpanRange{},
    flag: bool = false,
}

pub enum ExprKindTag: u8 {
    Missing,
    Ident,
    Number,
    String,
    True,
    False,
    Null,
    BigInt,
    ImportMeta,
    Dot,
    Index,
    Call,
    New,
    TaggedTemplate,
    Unary,
    Await,
    Spread,
    Yield,
    Binary,
    Assign,
    Cond,
    Template,
    Array,
    ImportCall,
    Object,
    Fn,
    Class,
    As,
    Satisfies,
    AsConst,
    NonNull,
    Instantiation,
}

pub struct Expr {
    kind: ExprKindTag = .Missing,
    pos: u32 = 0,
    end: u32 = 0,
    id: u32 = ID_NONE,
    aux_id: u32 = ID_NONE,
    list: IdList = IdList{},
    span: SpanRange = SpanRange{},
    bin_op: BinOp = .Comma,
    un_op: UnOp = .Minus,
    chain: Chain = .No,
}

pub enum TypeNodeKindTag: u8 {
    Other,
    FnType,
    CondType,
    ImportType,
}

pub struct TypeNode {
    kind: TypeNodeKindTag = .Other,
    pos: u32 = 0,
    end: u32 = 0,
    name_span: SpanRange = SpanRange{},
    is_typeof: bool = false,
}

pub struct ParenEntry {
    expr: ExprId = ID_NONE,
    start: u32 = 0,
    end: u32 = 0,
}

pub struct ModifierBinding {
    id: u32 = 0,
    span: SpanRange = SpanRange{},
}

pub struct HirFile {
    text: ByteBuf = ByteBuf{},
    has_errors: bool = false,
    has_parse_diagnostics: bool = false,
    ran_out_of_stack: bool = false,
    error_pos: u32 = 0,
    check_directive: i8 = 0, // 0 = None, 1 = Some(true), -1 = Some(false)
    body: IdList = IdList{},

    diagnostics: VecBuf<ParseDiagnostic> = VecBuf<ParseDiagnostic>{},
    stmts: VecBuf<Stmt> = VecBuf<Stmt>{},
    exprs: VecBuf<Expr> = VecBuf<Expr>{},
    pats: VecBuf<Pat> = VecBuf<Pat>{},
    obj_pat_props: VecBuf<ObjPatProp> = VecBuf<ObjPatProp>{},
    arr_pat_elems: VecBuf<ArrPatElem> = VecBuf<ArrPatElem>{},
    var_decls: VecBuf<VarDecl> = VecBuf<VarDecl>{},
    params: VecBuf<Param> = VecBuf<Param>{},
    fns: VecBuf<Func> = VecBuf<Func>{},
    classes: VecBuf<ClassDecl> = VecBuf<ClassDecl>{},
    members: VecBuf<Member> = VecBuf<Member>{},
    calls: VecBuf<CallData> = VecBuf<CallData>{},
    branches_list: VecBuf<Branches> = VecBuf<Branches>{},
    props: VecBuf<Prop> = VecBuf<Prop>{},
    imports: VecBuf<ImportDecl> = VecBuf<ImportDecl>{},
    import_specs: VecBuf<ImportSpec> = VecBuf<ImportSpec>{},
    export_named: VecBuf<ExportNamedDecl> = VecBuf<ExportNamedDecl>{},
    export_specs: VecBuf<ExportSpec> = VecBuf<ExportSpec>{},
    import_equals: VecBuf<ImportEqualsDecl> = VecBuf<ImportEqualsDecl>{},
    enums: VecBuf<EnumDecl> = VecBuf<EnumDecl>{},
    enum_members: VecBuf<EnumMember> = VecBuf<EnumMember>{},
    interfaces: VecBuf<InterfaceDecl> = VecBuf<InterfaceDecl>{},
    aliases: VecBuf<TypeAliasDecl> = VecBuf<TypeAliasDecl>{},
    modules: VecBuf<ModuleDecl> = VecBuf<ModuleDecl>{},
    types: VecBuf<TypeNode> = VecBuf<TypeNode>{},
    type_params: VecBuf<TypeParam> = VecBuf<TypeParam>{},
    cases: VecBuf<CaseClause> = VecBuf<CaseClause>{},
    modifiers: VecBuf<Modifier> = VecBuf<Modifier>{},
    modifiers_of_stmts: VecBuf<ModifierBinding> = VecBuf<ModifierBinding>{},
    modifiers_of_params: VecBuf<ModifierBinding> = VecBuf<ModifierBinding>{},
    comment_directives: VecBuf<CommentDirective> = VecBuf<CommentDirective>{},
    names: VecBuf<NameRef> = VecBuf<NameRef>{},
    specifier_uses: VecBuf<SpecifierUse> = VecBuf<SpecifierUse>{},
    id_pool: VecBuf<u32> = VecBuf<u32>{},
    type_arg_lists: VecBuf<IdList> = VecBuf<IdList>{},
    body_starts: VecBuf<U32Pair> = VecBuf<U32Pair>{},
    parens: VecBuf<ParenEntry> = VecBuf<ParenEntry>{},
    expr_name_pos: VecBuf<U32Pair> = VecBuf<U32Pair>{},
    expr_nodes: VecBuf<NodeId> = VecBuf<NodeId>{},
    name_nodes: VecBuf<NodeId> = VecBuf<NodeId>{},
    var_nodes: VecBuf<NodeId> = VecBuf<NodeId>{},
    fn_nodes: VecBuf<NodeId> = VecBuf<NodeId>{},

    fn idsSlice(list: IdList): []const u32 {
        const all = _.id_pool.slice();
        const s = @as(usize, list.start);
        const e = s + @as(usize, list.len_val);
        if (s > all.len || e > all.len) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return all[s..e];
    }

    fn listAt(idx: u32): IdList {
        if (idx == ID_NONE) return IdList{};
        return _.type_arg_lists.get(@as(usize, idx)) ?? IdList{};
    }

    fn modifierList(span: SpanRange): []const Modifier {
        const all = _.modifiers.slice();
        const s = @as(usize, span.start);
        const e = s + @as(usize, span.len_val);
        if (s > all.len || e > all.len) {
            let empty: [0]Modifier = undefined;
            return empty[0..0];
        }
        return all[s..e];
    }

    fn stmtModifiers(id: StmtId): SpanRange {
        const list = _.modifiers_of_stmts.slice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].id == id) return list[i].span;
        }
        return SpanRange{};
    }

    fn paramModifiers(id: ParamId): SpanRange {
        const list = _.modifiers_of_params.slice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].id == id) return list[i].span;
        }
        return SpanRange{};
    }

    fn modifiersToFlags(span: SpanRange): Flags {
        let bits: u32 = 0;
        const list = _.modifierList(span);
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].kind == .Keyword) bits |= list[i].flag_val.bits;
        }
        return Flags{ bits: bits };
    }

    fn findModifier(span: SpanRange, flag: Flags): u32? {
        const list = _.modifierList(span);
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].kind == .Keyword && list[i].flag_val.contains(flag)) {
                return list[i].pos;
            }
        }
        return null;
    }

    fn namePos(expr: ExprId): u32 {
        const list = _.expr_name_pos.slice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].a == expr) return list[i].b;
        }
        if (e := _.exprs.get(@as(usize, expr))) return e.pos;
        return 0;
    }

    fn typeAssertionOperand(expr: ExprId): ExprId? {
        if (e := _.exprs.get(@as(usize, expr))) {
            if (e.kind == .As || e.kind == .Satisfies || e.kind == .AsConst || e.kind == .NonNull || e.kind == .Instantiation) {
                if (e.id != ID_NONE) return e.id;
            }
        }
        return null;
    }

    fn skipTypeAssertions(expr: ExprId): ExprId {
        let cur = expr;
        while (next := _.typeAssertionOperand(cur)) {
            cur = next;
        }
        return cur;
    }

    fn exprNode(id: ExprId): NodeId {
        return _.expr_nodes.get(@as(usize, id)) ?? NODE_FILE;
    }

    fn nameNode(id: NameId): NodeId {
        return _.name_nodes.get(@as(usize, id)) ?? NODE_FILE;
    }

    fn varNode(id: VarDeclId): NodeId {
        return _.var_nodes.get(@as(usize, id)) ?? NODE_FILE;
    }

    fn fnNode(id: FnId): NodeId {
        return _.fn_nodes.get(@as(usize, id)) ?? NODE_FILE;
    }

    ~init() {
        _.text.~init();
        _.diagnostics.~init();
        _.stmts.~init();
        _.exprs.~init();
        _.pats.~init();
        _.obj_pat_props.~init();
        _.arr_pat_elems.~init();
        _.var_decls.~init();
        _.params.~init();
        _.fns.~init();
        _.classes.~init();
        _.members.~init();
        _.calls.~init();
        _.branches_list.~init();
        _.props.~init();
        _.imports.~init();
        _.import_specs.~init();
        _.export_named.~init();
        _.export_specs.~init();
        _.import_equals.~init();
        _.enums.~init();
        _.enum_members.~init();
        _.interfaces.~init();
        _.aliases.~init();
        _.modules.~init();
        _.types.~init();
        _.type_params.~init();
        _.cases.~init();
        _.modifiers.~init();
        _.modifiers_of_stmts.~init();
        _.modifiers_of_params.~init();
        _.comment_directives.~init();
        _.names.~init();
        _.specifier_uses.~init();
        _.id_pool.~init();
        _.type_arg_lists.~init();
        _.body_starts.~init();
        _.parens.~init();
        _.expr_name_pos.~init();
        _.expr_nodes.~init();
        _.name_nodes.~init();
        _.var_nodes.~init();
        _.fn_nodes.~init();
    }
}

pub struct Interner {
    entries: BytesList = BytesList{},

    fn intern(*_, data: []const u8): AtomId {
        let i: usize = 0;
        while (i < _.entries.len()) : (i += 1) {
            if (bytesEql(_.entries.at(i), data)) return @as(AtomId, @intCast(i + 1));
        }
        _.entries.pushSlice(data);
        return @as(AtomId, @intCast(_.entries.len()));
    }

    fn bytes(atom: AtomId): []const u8 {
        if (atom == 0) return "";
        const idx = @as(usize, atom - 1);
        if (idx >= _.entries.len()) return "";
        return _.entries.at(idx);
    }

    ~init() { _.entries.~init(); }
}

pub struct SummaryOptions {
    script_kind: ScriptKind = .Ts,
    every_file_is_a_module: bool = true,
}

pub struct Session {
    id: u32 = 0,

    static fn create(): Session { return Session{ id: 1 }; }
}

fn hasBody(function: Func): bool {
    return function.body.kind != .None;
}

fn parenthesesAround(file: *const HirFile, expr: ExprId): []const ParenEntry {
    const all = file.parens.slice();
    let start: usize = 0;
    while (start < all.len && all[start].expr != expr) start += 1;
    let end = start;
    while (end < all.len && all[end].expr == expr) end += 1;
    return all[start..end];
}

// Standalone minimal TypeScript/JavaScript parser hook for driver self-containment.
fn summarizeAs(options: SummaryOptions, path: []const u8, text: []const u8, atoms: *Interner): HirFile {
    * = options;
    * = path;
    * = atoms;
    let file = HirFile{ text: ByteBuf.fromSlice(text) };
    // Detect @ts-nocheck / @ts-check directives at top of file.
    let pos: usize = 0;
    while (pos < text.len) {
        while (pos < text.len && (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n' || text[pos] == '\r')) pos += 1;
        if (pos + 1 < text.len && text[pos] == '/' && text[pos + 1] == '/') {
            let line_end: usize = text.len; if (nl := indexOfChar(text[pos..text.len], '\n')) { line_end = pos + nl; }
            const comment = text[pos..line_end];
            if (bytesEndsWith(bytesTrimAscii(comment), "@ts-nocheck")) {
                file.check_directive = -1;
            } else if (bytesEndsWith(bytesTrimAscii(comment), "@ts-check")) {
                file.check_directive = 1;
            }
            pos = if (line_end < text.len) line_end + 1 else text.len;
            continue;
        }
        break;
    }
    return move file;
}

// ============================================================================
// 4. Error & Result Types
// ============================================================================

pub enum TypedFilesErrorKind: u8 {
    None,
    NotTypeScript,
    MappingsNotBase64,
    NoFinalLineBreak,
    SourceMapNotJson,
    SourceMapWithoutSources,
    SourceMapWithoutMappings,
    NotNamedJavaScript,
    InOutput,
}

pub struct TypedFilesError {
    kind: TypedFilesErrorKind = .None,
    path: ByteBuf = ByteBuf{},
    offset: u32 = 0,
    inner: (*TypedFilesError!)? = null,

    static fn notTypeScript(path: []const u8, offset: u32): TypedFilesError {
        return TypedFilesError{
            kind: .NotTypeScript,
            path: ByteBuf.fromSlice(path),
            offset: offset,
            inner: null,
        };
    }

    static fn mappingsNotBase64(): TypedFilesError {
        return TypedFilesError{ kind: .MappingsNotBase64 };
    }

    static fn noFinalLineBreak(): TypedFilesError {
        return TypedFilesError{ kind: .NoFinalLineBreak };
    }

    static fn sourceMapNotJson(): TypedFilesError {
        return TypedFilesError{ kind: .SourceMapNotJson };
    }

    static fn sourceMapWithoutSources(): TypedFilesError {
        return TypedFilesError{ kind: .SourceMapWithoutSources };
    }

    static fn sourceMapWithoutMappings(): TypedFilesError {
        return TypedFilesError{ kind: .SourceMapWithoutMappings };
    }

    static fn notNamedJavaScript(path: []const u8): TypedFilesError {
        return TypedFilesError{
            kind: .NotNamedJavaScript,
            path: ByteBuf.fromSlice(path),
        };
    }

    static fn inOutput(path: []const u8, move why: TypedFilesError): TypedFilesError {
        let boxed: (*TypedFilesError!)? = null;
        unsafe {
            const p = std.heap.page_allocator.create(TypedFilesError) catch @panic("OOM");
            p.* = move why;
            boxed = p;
        }
        return TypedFilesError{
            kind: .InOutput,
            path: ByteBuf.fromSlice(path),
            inner: boxed,
        };
    }

    fn writeTo(out: *ByteBuf) {
        switch (_.kind) {
            .None => {},
            .NotTypeScript => {
                out.appendSlice(_.path.slice());
                out.appendSlice(" does not parse as TypeScript (offset ");
                out.appendUsize(@as(usize, _.offset));
                out.push(')');
            },
            .MappingsNotBase64 => out.appendSlice("the source map has a character that is not base64"),
            .NoFinalLineBreak => out.appendSlice("the JavaScript does not end with a line break"),
            .SourceMapNotJson => out.appendSlice("the source map is not JSON"),
            .SourceMapWithoutSources => out.appendSlice("the source map does not hold the text of its sources"),
            .SourceMapWithoutMappings => out.appendSlice("the source map has no mappings"),
            .NotNamedJavaScript => {
                out.appendSlice(_.path.slice());
                out.appendSlice(" is not named .js, .mjs or .cjs");
            },
            .InOutput => {
                out.appendSlice(_.path.slice());
                out.appendSlice(": ");
                if (child := _.inner) {
                    unsafe { child.writeTo(out); }
                }
            },
        }
    }

    ~init() {
        _.path.~init();
        if (child := _.inner) {
            unsafe {
                child.~init();
                std.heap.page_allocator.destroy(child);
            }
            _.inner = null;
        }
    }
}

pub struct ParseResult {
    is_ok: bool = false,
    file: HirFile = HirFile{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.file.~init();
        _.error_val.~init();
    }
}

// ============================================================================
// 5. Core Syntax Analysis, Slots, Cast Chains, Context, & Type Erasure
// ============================================================================

pub struct Source {
    path: []const u8 = "",
    text: []const u8 = "",
}

pub enum Place: u8 {
    Binding = 0,
    TypeParameters = 1,
    ThisParameter = 2,
    ReturnType = 3,
    ClassKeyword = 4,
    ClassTypeParameters = 5,
    ExtendsTypeArguments = 6,
    Implements = 7,
    MemberStart = 8,
    MemberName = 9,
    MemberType = 10,
    TypeArguments = 11,
}

pub struct Slot {
    place: Place = .Binding,
    key: u32 = 0,
    start: u32 = 0,
    end: u32 = 0,

    static fn create(place: Place, key: u32, span: U32Pair): Slot {
        return Slot{
            place: place,
            key: key,
            start: span.a,
            end: span.b,
        };
    }
}

fn levelOfOperator(op: BinOp): Level {
    switch (op) {
        .Comma => return .Comma,
        .Nullish => return .NullishCoalescing,
        .Or => return .LogicalOr,
        .And => return .LogicalAnd,
        .BitOr => return .BitwiseOr,
        .BitXor => return .BitwiseXor,
        .BitAnd => return .BitwiseAnd,
        .EqEq, .NotEq, .EqEqEq, .NotEqEq => return .Equals,
        .Lt, .Le, .Gt, .Ge, .In, .Instanceof => return .Compare,
        .Shl, .Shr, .UShr => return .Shift,
        .Add, .Sub => return .Add,
        .Mul, .Div, .Rem => return .Multiply,
        .Pow => return .Exponentiation,
    }
}

pub enum Shape: u8 {
    Leaf = 0,
    Dot = 1,
    Index = 2,
    Call = 3,
    New = 4,
    Prefix = 5,
    Postfix = 6,
    Binary = 7,
    Conditional = 8,
}

pub struct ShapeKey {
    shape: Shape = .Leaf,
    key: u32 = 0,
}

pub struct CastChain {
    operand: ExprId = ID_NONE,
    outermost: ExprId = ID_NONE,
    casts: VecBuf<ExprId> = VecBuf<ExprId>{},

    ~init() { _.casts.~init(); }
}

pub struct CastChainList {
    ptr: ([*]CastChain!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, move item: CastChain) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(CastChain, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(CastChain, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Context {
    required: VecBuf<Level> = VecBuf<Level>{},
    parent: VecBuf<ExprId> = VecBuf<ExprId>{},
    is_before_operator: VecBuf<bool> = VecBuf<bool>{},

    ~init() {
        _.required.~init();
        _.parent.~init();
        _.is_before_operator.~init();
    }
}

pub enum ImportedAsKind: u8 {
    Default,
    Namespace,
    Named,
}

pub struct ImportedAs {
    kind: ImportedAsKind = .Default,
    spec: ImportSpecId = ID_NONE,
}

pub struct ImportOrigin {
    stmt: StmtId = ID_NONE,
    imported_as: ImportedAs = ImportedAs{},
    present: bool = false,
}

pub enum PieceKind: u8 {
    Text,
    Source,
}

pub struct Piece {
    kind: PieceKind = .Text,
    text: ByteBuf = ByteBuf{},
    start: u32 = 0,
    end: u32 = 0,

    static fn fromText(move t: ByteBuf): Piece {
        return Piece{ kind: .Text, text: move t };
    }

    static fn fromSource(start: u32, end: u32): Piece {
        return Piece{ kind: .Source, start: start, end: end };
    }

    ~init() { _.text.~init(); }
}

pub struct PieceList {
    ptr: ([*]Piece!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn push(*_, move item: Piece) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(Piece, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(Piece, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Declared {
    name: []const u8 = "",
    bindings: VecBuf<u32> = VecBuf<u32>{},
    names: VecBuf<u32> = VecBuf<u32>{},
    statements: VecBuf<StmtId> = VecBuf<StmtId>{},
    enum_statement: StmtId? = null,
    type_parameters: usize = 0,
    import_origin: ImportOrigin = ImportOrigin{},
    is_ambient_value: bool = false,
    is_function: bool = false,
    is_default_expression: bool = false,

    fn firstSortPos(): u32 {
        if (v := _.names.get(0)) return v;
        if (v := _.bindings.get(0)) return v;
        return ID_NONE;
    }

    ~init() {
        _.bindings.~init();
        _.names.~init();
        _.statements.~init();
    }
}

pub struct DeclaredMap {
    ptr: ([*]Declared!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (bytesEql(unsafe { _.ptr.?[i].name }, name)) return i;
        }
        return null;
    }

    fn containsKey(name: []const u8): bool {
        return _.findIndex(name) != null;
    }

    fn getOrInsertIndex(*_, name: []const u8): usize {
        if (idx := _.findIndex(name)) return idx;
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(Declared, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(Declared, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        const idx = _.len_val;
        unsafe { _.ptr.?[idx] = Declared{ name: name }; }
        _.len_val += 1;
        return idx;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct NamespaceObject {
    name: []const u8 = "",
    variable_pat: PatId = ID_NONE,
    members: VecBuf<SlicePair> = VecBuf<SlicePair>{},

    ~init() { _.members.~init(); }
}

pub struct NamespaceObjectList {
    ptr: ([*]NamespaceObject!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, move item: NamespaceObject) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(NamespaceObject, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(NamespaceObject, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn parse(session: *const Session, atoms: *Interner, path: []const u8, text: []const u8): ParseResult {
    const kind: ScriptKind = if (bytesEndsWith(path, ".tsx")) .Tsx else .Ts;
    return parseAs(kind, session, atoms, path, text);
}

fn parseAs(kind: ScriptKind, session: *const Session, atoms: *Interner, path: []const u8, text: []const u8): ParseResult {
    * = session;
    const options = SummaryOptions{
        script_kind: kind,
        every_file_is_a_module: true,
    };
    let file = summarizeAs(options, path, text, atoms);
    if (file.has_errors || file.has_parse_diagnostics || file.ran_out_of_stack) {
        let offset: u32 = file.error_pos; if (first := file.diagnostics.get(0)) { offset = first.start; }
        return ParseResult{
            is_ok: false,
            error_val: TypedFilesError.notTypeScript(path, offset),
        };
    }
    return ParseResult{
        is_ok: true,
        file: move file,
    };
}

pub struct Syntax {
    file: *const HirFile!,
    text: []const u8,

    fn afterTrivia(at: u32): u32 {
        return @as(u32, @intCast(skipTrivia(_.text, @as(usize, at))));
    }

    fn beforeTrivia(at: u32): u32 {
        return @as(u32, @intCast(skipTriviaBack(_.text, @as(usize, at))));
    }

    fn byte(at: u32): u8 {
        const idx = @as(usize, at);
        if (idx >= _.text.len) return 0;
        return _.text[idx];
    }

    fn tokenEndAt(at: u32): u32 {
        return @as(u32, @intCast(tokenEnd(_.text, @as(usize, at))));
    }

    fn word(at: u32): []const u8 {
        const s = @as(usize, at);
        const e = @as(usize, _.tokenEndAt(at));
        if (s > _.text.len || e > _.text.len || e < s) return "";
        return _.text[s..e];
    }

    fn parentheses(expr: ExprId): []const ParenEntry {
        return unsafe { parenthesesAround(_.file, expr) };
    }

    fn outerSpan(expr: ExprId): U32Pair {
        const ps = _.parentheses(expr);
        if (ps.len > 0) {
            const last = ps[ps.len - 1];
            return U32Pair{ a: last.start, b: last.end };
        }
        const e = unsafe { _.file.exprs.get(@as(usize, expr)) } ?? Expr{};
        return U32Pair{ a: e.pos, b: e.end };
    }

    fn typeSpan(node: TypeNodeId): U32Pair {
        const tn = unsafe { _.file.types.get(@as(usize, node)) } ?? TypeNode{};
        let start = tn.pos;
        let end = tn.end;
        while (true) {
            const before = _.beforeTrivia(start);
            const after = _.afterTrivia(end);
            if (before == 0 || _.byte(before - 1) != '(' || _.byte(after) != ')') {
                return U32Pair{ a: start, b: end };
            }
            start = before - 1;
            end = after + 1;
        }
    }

    fn angleBrackets(first_start: u32, last_end: u32): U32Pair {
        const b = _.beforeTrivia(first_start);
        const open: u32 = if (b > 0) b - 1 else 0;
        let close = _.afterTrivia(last_end);
        if (_.byte(close) == ',') {
            close = _.afterTrivia(close + 1);
        }
        return U32Pair{ a: open, b: close + 1 };
    }

    fn typeParametersSpan(list: SpanRange): U32Pair? {
        if (list.isEmpty()) return null;
        const first = unsafe { _.file.type_params.get(@as(usize, list.start)) } ?? return null;
        const last = unsafe { _.file.type_params.get(@as(usize, list.start + list.len_val - 1)) } ?? return null;
        return _.angleBrackets(first.start, last.end);
    }

    fn typeArgumentsSpan(list: IdList): U32Pair? {
        const ids = unsafe { _.file.idsSlice(list) };
        if (ids.len == 0) return null;
        const first = ids[0];
        const last = ids[ids.len - 1];
        return _.angleBrackets(_.typeSpan(first).a, _.typeSpan(last).b);
    }

    fn firstIdentifier(pattern: PatId): u32? {
        const node = unsafe { _.file.pats.get(@as(usize, pattern)) } ?? return null;
        switch (node.kind) {
            .Missing => return null,
            .Ident => return node.pos,
            .Object => {
                let i: u32 = 0;
                while (i < node.items.len_val) : (i += 1) {
                    const prop = unsafe { _.file.obj_pat_props.get(@as(usize, node.items.start + i)) } ?? continue;
                    if (found := _.firstIdentifier(prop.value)) return found;
                }
                return null;
            },
            .Array => {
                let i: u32 = 0;
                while (i < node.items.len_val) : (i += 1) {
                    const elem = unsafe { _.file.arr_pat_elems.get(@as(usize, node.items.start + i)) } ?? continue;
                    if (found := _.firstIdentifier(elem.pat)) return found;
                }
                return null;
            },
        }
    }

    fn bodyStart(function: FnId): u32? {
        const bodies = unsafe { _.file.body_starts.slice() };
        let lo: usize = 0;
        let hi: usize = bodies.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (bodies[mid].a < function) {
                lo = mid + 1;
            } else if (bodies[mid].a > function) {
                hi = mid;
            } else {
                return bodies[mid].b;
            }
        }
        return null;
    }

    static fn hasJavascript(function: Func): bool {
        return function.kind != .StaticBlock && hasBody(function);
    }

    fn openParenthesis(function: Func): u32? {
        if (function.kind != .Arrow) return function.anchor;
        let at = function.start;
        if (function.flags.contains(FLAG_ASYNC)) {
            at = _.afterTrivia(at + 5);
        }
        if (tp := _.typeParametersSpan(function.type_params)) {
            at = _.afterTrivia(tp.b);
        }
        if (_.byte(at) == '(') return at;
        return null;
    }

    static fn functionKey(function: Func): u32 {
        if (function.kind == .Arrow) return function.start;
        return function.anchor;
    }

    fn bindingSlot(pattern: PatId, annotation: TypeNodeId, is_optional: bool): Slot? {
        const key = _.firstIdentifier(pattern) ?? return null;
        const pat = unsafe { _.file.pats.get(@as(usize, pattern)) } ?? return null;
        const start = pat.end;
        let end = start;
        if (annotation != ID_NONE) {
            end = _.typeSpan(annotation).b;
        } else if (is_optional && _.byte(_.afterTrivia(start)) == '?') {
            end = _.afterTrivia(start) + 1;
        }
        return Slot.create(.Binding, key, U32Pair{ a: start, b: end });
    }

    fn functionSlots(id: FnId, out_slots: *VecBuf<Slot>) {
        const function = unsafe { _.file.fns.get(@as(usize, id)) } ?? return;
        if (!Syntax.hasJavascript(function)) return;
        const open = _.openParenthesis(function) ?? return;
        const key = Syntax.functionKey(function);
        const tp_span = _.typeParametersSpan(function.type_params) ?? U32Pair{ a: open, b: open };
        out_slots.push(Slot.create(.TypeParameters, key, tp_span));

        let this_span = U32Pair{ a: open + 1, b: open + 1 };
        if (function.this_param != ID_NONE) {
            if (this_p := unsafe { _.file.params.get(@as(usize, function.this_param)) }) {
                let end: u32 = 0;
                if (!function.params.isEmpty()) {
                    const next_p = unsafe { _.file.params.get(@as(usize, function.params.start)) } ?? Param{};
                    end = next_p.pos;
                } else if (this_p.ty != ID_NONE) {
                    end = _.typeSpan(this_p.ty).b;
                } else {
                    const tp_pat = unsafe { _.file.pats.get(@as(usize, this_p.pat)) } ?? Pat{};
                    end = tp_pat.end;
                }
                this_span = U32Pair{ a: this_p.pos, b: end };
            }
        }
        out_slots.push(Slot.create(.ThisParameter, key, this_span));

        let ret_span = U32Pair{ a: 0, b: 0 };
        if (function.ret != ID_NONE) {
            const ts = _.typeSpan(function.ret);
            const before = _.beforeTrivia(ts.a);
            const colon: u32 = if (before > 0) before - 1 else 0;
            ret_span = U32Pair{ a: _.beforeTrivia(colon), b: ts.b };
        } else {
            let behind: u32 = 0;
            if (function.kind == .Arrow) {
                behind = function.anchor;
            } else {
                behind = _.bodyStart(id) ?? return;
            }
            const close = _.beforeTrivia(behind);
            ret_span = U32Pair{ a: close, b: close };
        }
        if (ret_span.a > 0 && _.byte(ret_span.a - 1) == ')') {
            out_slots.push(Slot.create(.ReturnType, key, ret_span));
        }
    }

    fn modifierEnd(modifier: Modifier): u32 {
        switch (modifier.kind) {
            .Keyword => return _.tokenEndAt(modifier.pos),
            .Decorator => return _.outerSpan(modifier.decorator_expr).b,
        }
    }

    fn classKeyword(cls: ClassDecl): u32 {
        const mods = unsafe { _.file.modifierList(cls.modifiers) };
        if (mods.len == 0) return cls.start;
        return _.afterTrivia(_.modifierEnd(mods[mods.len - 1]));
    }

    fn classBodyPos(cls: ClassDecl): u32 {
        let at: u32 = if (cls.name != 0) _.tokenEndAt(cls.name_pos) else _.tokenEndAt(_.classKeyword(cls));
        if (tp := _.typeParametersSpan(cls.type_params)) at = tp.b;
        if (cls.extends_expr != ID_NONE) {
            at = _.outerSpan(cls.extends_expr).b;
            const args_list = unsafe { _.file.listAt(cls.extends_args) };
            if (ta := _.typeArgumentsSpan(args_list)) at = ta.b;
        }
        const other_ext = unsafe { _.file.idsSlice(cls.other_extends) };
        if (other_ext.len > 0) {
            const last_end = _.outerSpan(other_ext[other_ext.len - 1]).b;
            if (last_end > at) at = last_end;
        }
        const impl_ids = unsafe { _.file.idsSlice(cls.implements_list) };
        if (impl_ids.len > 0) {
            const last_end = _.typeSpan(impl_ids[impl_ids.len - 1]).b;
            if (last_end > at) at = last_end;
        }
        const other_impl = unsafe { _.file.idsSlice(cls.other_implements) };
        if (other_impl.len > 0) {
            const last_end = _.typeSpan(other_impl[other_impl.len - 1]).b;
            if (last_end > at) at = last_end;
        }
        at = _.afterTrivia(at);
        while (@as(usize, at) < _.text.len && _.byte(at) != '{') {
            const te = _.tokenEndAt(at);
            const next = if (te > at + 1) te else at + 1;
            at = _.afterTrivia(next);
        }
        return at;
    }

    fn classSlots(cls: ClassDecl, out_slots: *VecBuf<Slot>) {
        const key = _.classBodyPos(cls);
        const keyword = _.classKeyword(cls);
        let kw_span = U32Pair{ a: keyword, b: keyword };
        if (abs_pos := unsafe { _.file.findModifier(cls.modifiers, FLAG_ABSTRACT) }) {
            kw_span = U32Pair{ a: abs_pos, b: _.afterTrivia(_.tokenEndAt(abs_pos)) };
        }
        out_slots.push(Slot.create(.ClassKeyword, key, kw_span));

        let at: u32 = if (cls.name != 0) _.tokenEndAt(cls.name_pos) else _.tokenEndAt(keyword);
        const tp_span = _.typeParametersSpan(cls.type_params) ?? U32Pair{ a: at, b: at };
        out_slots.push(Slot.create(.ClassTypeParameters, key, tp_span));
        at = tp_span.b;

        if (cls.extends_expr != ID_NONE) {
            at = _.outerSpan(cls.extends_expr).b;
            const args_list = unsafe { _.file.listAt(cls.extends_args) };
            const ext_span = _.typeArgumentsSpan(args_list) ?? U32Pair{ a: at, b: at };
            out_slots.push(Slot.create(.ExtendsTypeArguments, key, ext_span));
            at = ext_span.b;
        }
        const impl_ids = unsafe { _.file.idsSlice(cls.implements_list) };
        const impl_end = if (impl_ids.len > 0) _.typeSpan(impl_ids[impl_ids.len - 1]).b else at;
        out_slots.push(Slot.create(.Implements, key, U32Pair{ a: at, b: impl_end }));
    }

    fn isTypeOnlyMember(member: Member): bool {
        if (member.kind == .IndexSignature) return true;
        if (member.flags.intersects(FLAG_AMBIENT.unionWith(FLAG_ABSTRACT))) return true;
        if (member.func != ID_NONE && member.kind != .StaticBlock) {
            if (f := unsafe { _.file.fns.get(@as(usize, member.func)) }) {
                if (f.body.kind == .None) return true;
            }
        }
        return false;
    }

    fn memberNameEnd(member: Member): u32 {
        if (member.key.kind == .Computed) {
            return _.afterTrivia(_.outerSpan(member.key.expr).b) + 1;
        }
        if (_.byte(member.name_pos) == '[') {
            const inside_pos = _.afterTrivia(member.name_pos + 1);
            return _.afterTrivia(_.tokenEndAt(inside_pos)) + 1;
        }
        return _.tokenEndAt(member.name_pos);
    }

    fn isInComputedKey(start_name: u32): bool {
        let name = start_name;
        while (name > 0) {
            const bt = _.beforeTrivia(name);
            if (bt == 0) return false;
            const before = bt - 1;
            const b = _.byte(before);
            if (b == '[') return true;
            if (b == '.') {
                name = _.beforeTrivia(before);
                while (name > 0 && isWordByte(_.byte(name - 1))) {
                    name -= 1;
                }
            } else {
                return false;
            }
        }
        return false;
    }

    fn memberKey(member: Member): u32 {
        if (_.byte(member.name_pos) != '[') return member.name_pos;
        let key = _.afterTrivia(member.name_pos + 1);
        while (true) {
            const dot = _.afterTrivia(_.tokenEndAt(key));
            if (_.byte(dot) == '.' && _.byte(dot + 1) != '.') {
                key = _.afterTrivia(dot + 1);
            } else {
                break;
            }
        }
        return key;
    }

    fn modifierSpanOf(mods: []const Modifier, flags: Flags): U32Pair? {
        let first_pos: u32? = null;
        let last_pos: u32 = 0;
        let i: usize = 0;
        while (i < mods.len) : (i += 1) {
            const m = mods[i];
            if (m.kind == .Keyword && !m.flag_val.isEmpty() && flags.contains(m.flag_val)) {
                if (first_pos == null) first_pos = m.pos;
                last_pos = m.pos;
            }
        }
        if (fp := first_pos) {
            return U32Pair{ a: fp, b: _.afterTrivia(_.tokenEndAt(last_pos)) };
        }
        return null;
    }

    fn memberSlots(member: Member, out_slots: *VecBuf<Slot>) {
        if (member.kind == .StaticBlock) return;
        const key = _.memberKey(member);
        const mods = unsafe { _.file.modifierList(member.modifiers) };
        let first = member.start;
        let dec_idx: usize = 0;
        while (dec_idx < mods.len && mods[dec_idx].kind == .Decorator) : (dec_idx += 1) {
            first = _.afterTrivia(_.modifierEnd(mods[dec_idx]));
        }
        const vis_flags = FLAG_PUBLIC.unionWith(FLAG_PRIVATE).unionWith(FLAG_PROTECTED);
        const start_span = _.modifierSpanOf(mods, vis_flags) ?? U32Pair{ a: first, b: first };
        out_slots.push(Slot.create(.MemberStart, key, start_span));

        let behind_static = start_span.b;
        if (st_pos := unsafe { _.file.findModifier(member.modifiers, FLAG_STATIC) }) {
            behind_static = _.afterTrivia(_.tokenEndAt(st_pos));
        }
        const name_flags = FLAG_OVERRIDE.unionWith(FLAG_READONLY);
        const name_span = _.modifierSpanOf(mods, name_flags) ?? U32Pair{ a: behind_static, b: behind_static };
        out_slots.push(Slot.create(.MemberName, key, name_span));

        if (member.kind == .Property) {
            const start = _.memberNameEnd(member);
            const mark = _.afterTrivia(start);
            let end = start;
            if (member.ty != ID_NONE) {
                end = _.typeSpan(member.ty).b;
            } else if (member.flags.intersects(FLAG_OPTIONAL.unionWith(FLAG_DEFINITE)) && (_.byte(mark) == '?' || _.byte(mark) == '!')) {
                end = mark + 1;
            }
            out_slots.push(Slot.create(.MemberType, key, U32Pair{ a: start, b: end }));
        }
    }

    fn callSlot(expr: Expr): Slot? {
        let call_id: CallId = ID_NONE;
        let key: u32 = 0;
        if (expr.kind == .Call) {
            call_id = expr.id;
            const call = unsafe { _.file.calls.get(@as(usize, call_id)) } ?? return null;
            key = call.close_pos;
        } else if (expr.kind == .New || expr.kind == .TaggedTemplate) {
            call_id = expr.id;
            key = expr.pos;
        } else {
            return null;
        }
        const call = unsafe { _.file.calls.get(@as(usize, call_id)) } ?? return null;
        let at = _.outerSpan(call.callee).b;
        if (call.chain == .Start) {
            const after = _.afterTrivia(at);
            const idx = @as(usize, after);
            if (idx + 2 <= _.text.len && bytesStartsWith(_.text[idx.._.text.len], "?.")) {
                at = after + 2;
            }
        }
        const args_list = unsafe { _.file.listAt(call.type_args) };
        const span = _.typeArgumentsSpan(args_list) ?? U32Pair{ a: at, b: at };
        return Slot.create(.TypeArguments, key, span);
    }

    fn slots(): VecBuf<Slot> {
        let out = VecBuf<Slot>{};
        const var_decls = unsafe { _.file.var_decls.slice() };
        let i: usize = 0;
        while (i < var_decls.len) : (i += 1) {
            if (s := _.bindingSlot(var_decls[i].pat, var_decls[i].ty, false)) out.push(s);
        }
        let this_params = VecBuf<u32>{};
        const fns = unsafe { _.file.fns.slice() };
        i = 0;
        while (i < fns.len) : (i += 1) {
            if (fns[i].this_param != ID_NONE) this_params.push(fns[i].this_param);
        }
        const params = unsafe { _.file.params.slice() };
        i = 0;
        while (i < params.len) : (i += 1) {
            const pid = @as(u32, @intCast(i));
            let is_this = false;
            let k: usize = 0;
            while (k < this_params.len()) : (k += 1) {
                if (this_params.get(k).? == pid) {
                    is_this = true;
                    break;
                }
            }
            if (!is_this) {
                if (s := _.bindingSlot(params[i].pat, params[i].ty, params[i].flags.contains(FLAG_OPTIONAL))) {
                    out.push(s);
                }
            }
        }
        i = 0;
        while (i < fns.len) : (i += 1) {
            _.functionSlots(@as(FnId, @intCast(i)), *out);
        }
        const classes = unsafe { _.file.classes.slice() };
        i = 0;
        while (i < classes.len) : (i += 1) {
            const cls = classes[i];
            _.classSlots(cls, *out);
            let m: u32 = 0;
            while (m < cls.members.len_val) : (m += 1) {
                const mem = unsafe { _.file.members.get(@as(usize, cls.members.start + m)) } ?? continue;
                if (!_.isTypeOnlyMember(mem)) {
                    _.memberSlots(mem, *out);
                }
            }
        }
        const exprs = unsafe { _.file.exprs.slice() };
        i = 0;
        while (i < exprs.len) : (i += 1) {
            if (s := _.callSlot(exprs[i])) out.push(s);
        }
        return move out;
    }

    fn isTypeOnlyStatement(id: StmtId): bool {
        const statement = unsafe { _.file.stmts.get(@as(usize, id)) } ?? return false;
        const is_ambient = unsafe { _.file.modifiersToFlags(_.file.stmtModifiers(id)) }.contains(FLAG_AMBIENT);
        switch (statement.kind) {
            .Interface, .TypeAlias, .ExportAsNamespace => return true,
            .Import => {
                const imp = unsafe { _.file.imports.get(@as(usize, statement.id)) } ?? return false;
                return imp.type_only;
            },
            .ExportNamed => {
                const exp = unsafe { _.file.export_named.get(@as(usize, statement.id)) } ?? return false;
                return exp.type_only;
            },
            .ExportStar => return statement.flag,
            .Fn => {
                if (is_ambient) return true;
                const f = unsafe { _.file.fns.get(@as(usize, statement.id)) } ?? return false;
                return f.body.kind == .None;
            },
            .Var, .Class, .Enum => return is_ambient,
            .Module => {
                if (is_ambient) return true;
                const md = unsafe { _.file.modules.get(@as(usize, statement.id)) } ?? return true;
                if (md.name_kind != .Ident) return true;
                const body_ids = unsafe { _.file.idsSlice(md.body) };
                let i: usize = 0;
                while (i < body_ids.len) : (i += 1) {
                    if (!_.isTypeOnlyStatement(body_ids[i])) return false;
                }
                return true;
            },
            .ImportEquals => {
                const ie = unsafe { _.file.import_equals.get(@as(usize, statement.id)) } ?? return false;
                return ie.flags.contains(FLAG_TYPE_ONLY);
            },
            else => return false,
        }
    }

    fn typeOnlyDeclarations(): VecBuf<U32Pair> {
        let out = VecBuf<U32Pair>{};
        const stmts = unsafe { _.file.stmts.slice() };
        let i: usize = 0;
        while (i < stmts.len) : (i += 1) {
            if (_.isTypeOnlyStatement(@as(StmtId, @intCast(i)))) {
                out.push(U32Pair{ a: stmts[i].start, b: stmts[i].loc.end });
            }
        }
        const classes = unsafe { _.file.classes.slice() };
        i = 0;
        while (i < classes.len) : (i += 1) {
            const cls = classes[i];
            let m: u32 = 0;
            while (m < cls.members.len_val) : (m += 1) {
                const mem = unsafe { _.file.members.get(@as(usize, cls.members.start + m)) } ?? continue;
                if (_.isTypeOnlyMember(mem)) {
                    out.push(U32Pair{ a: mem.start, b: mem.loc.end });
                }
            }
        }
        return move out;
    }

    fn castTypeSpans(): VecBuf<U32Pair> {
        let out = VecBuf<U32Pair>{};
        const exprs = unsafe { _.file.exprs.slice() };
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            const e = exprs[i];
            if (e.kind == .As || e.kind == .Satisfies) {
                out.push(_.typeSpan(e.aux_id));
            } else if (e.kind == .Instantiation) {
                const list = unsafe { _.file.listAt(e.aux_id) };
                if (sp := _.typeArgumentsSpan(list)) out.push(sp);
            }
        }
        return move out;
    }

    fn typeRanges(): VecBuf<U32Pair> {
        let ranges = _.typeOnlyDeclarations();
        const sl = _.slots();
        let i: usize = 0;
        while (i < sl.len()) : (i += 1) {
            const s = sl.get(i).?;
            if (s.end > s.start) ranges.push(U32Pair{ a: s.start, b: s.end });
        }
        const casts = _.castTypeSpans();
        i = 0;
        while (i < casts.len()) : (i += 1) {
            ranges.push(casts.get(i).?);
        }
        return merged(move ranges);
    }

    fn statementLists(): VecBuf<IdList> {
        let lists = VecBuf<IdList>{};
        lists.push(unsafe { _.file.body });
        const stmts = unsafe { _.file.stmts.slice() };
        let i: usize = 0;
        while (i < stmts.len) : (i += 1) {
            if (stmts[i].kind == .Block) lists.push(stmts[i].list);
        }
        const fns = unsafe { _.file.fns.slice() };
        i = 0;
        while (i < fns.len) : (i += 1) {
            if (fns[i].body.kind == .Block) {
                lists.push(IdList{ start: fns[i].body.list_start, len_val: fns[i].body.list_len });
            }
        }
        const cases = unsafe { _.file.cases.slice() };
        i = 0;
        while (i < cases.len) : (i += 1) {
            lists.push(cases[i].body);
        }
        i = 0;
        while (i < stmts.len) : (i += 1) {
            const sid = @as(StmtId, @intCast(i));
            if (stmts[i].kind == .Module && !_.isTypeOnlyStatement(sid)) {
                if (md := unsafe { _.file.modules.get(@as(usize, stmts[i].id)) }) {
                    lists.push(md.body);
                }
            }
        }
        return move lists;
    }

    fn typeArgumentsInExpressions(): VecBuf<u32> {
        let starts = VecBuf<u32>{};
        const exprs = unsafe { _.file.exprs.slice() };
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            const e = exprs[i];
            let ta_idx: u32 = ID_NONE;
            if (e.kind == .Call || e.kind == .New || e.kind == .TaggedTemplate) {
                if (c := unsafe { _.file.calls.get(@as(usize, e.id)) }) ta_idx = c.type_args;
            } else if (e.kind == .Instantiation) {
                ta_idx = e.aux_id;
            }
            if (ta_idx != ID_NONE) {
                const list = unsafe { _.file.listAt(ta_idx) };
                if (sp := _.typeArgumentsSpan(list)) starts.push(sp.a);
            }
        }
        sortU32Slice(starts.sliceMut());
        return move starts;
    }

    fn comparisons(sorted_operators: ([]const u32)?): VecBuf<U32Pair> {
        let out = VecBuf<U32Pair>{};
        const exprs = unsafe { _.file.exprs.slice() };
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            const e = exprs[i];
            if (e.kind != .Binary) continue;
            const left_span = _.outerSpan(e.id);
            let is_wanted = false;
            if (ops := sorted_operators) {
                const op_pos = _.afterTrivia(left_span.b);
                let lo: usize = 0;
                let hi: usize = ops.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (ops[mid] < op_pos) {
                        lo = mid + 1;
                    } else if (ops[mid] > op_pos) {
                        hi = mid;
                    } else {
                        is_wanted = true;
                        break;
                    }
                }
            } else {
                is_wanted = e.bin_op == .Lt && _.parentheses(@as(ExprId, @intCast(i))).len == 0;
            }
            if (is_wanted) {
                out.push(U32Pair{ a: left_span.a, b: _.outerSpan(e.aux_id).b });
            }
        }
        return move out;
    }

    fn missingLineBreaks(): VecBuf<u32> {
        let starts = VecBuf<u32>{};
        const lists = _.statementLists();
        let i: usize = 0;
        while (i < lists.len()) : (i += 1) {
            const ids = unsafe { _.file.idsSlice(lists.get(i).?) };
            let j: usize = 0;
            while (j + 1 < ids.len) : (j += 1) {
                const before = unsafe { _.file.stmts.get(@as(usize, ids[j])) } ?? continue;
                const after = unsafe { _.file.stmts.get(@as(usize, ids[j + 1])) } ?? continue;
                const b_end = @as(usize, before.loc.end);
                const a_start = @as(usize, after.start);
                if (b_end <= a_start && a_start <= _.text.len) {
                    if (!containsChar(_.text[b_end..a_start], '\n')) {
                        starts.push(after.start);
                    }
                }
            }
        }
        const classes = unsafe { _.file.classes.slice() };
        i = 0;
        while (i < classes.len) : (i += 1) {
            const cls = classes[i];
            let m: u32 = 0;
            while (m + 1 < cls.members.len_val) : (m += 1) {
                const before = unsafe { _.file.members.get(@as(usize, cls.members.start + m)) } ?? continue;
                const after = unsafe { _.file.members.get(@as(usize, cls.members.start + m + 1)) } ?? continue;
                const b_end = @as(usize, before.loc.end);
                const a_start = @as(usize, after.start);
                if (b_end <= a_start && a_start <= _.text.len) {
                    if (!containsChar(_.text[b_end..a_start], '\n')) {
                        starts.push(after.start);
                    }
                }
            }
        }
        sortAndDedupU32(*starts);
        return move starts;
    }

    fn afterModifiers(id: StmtId): u32 {
        const statement = unsafe { _.file.stmts.get(@as(usize, id)) } ?? return 0;
        const mods = unsafe { _.file.modifierList(_.file.stmtModifiers(id)) };
        if (mods.len == 0) return statement.start;
        return _.afterTrivia(_.modifierEnd(mods[mods.len - 1]));
    }

    fn withTrailingWhitespace(start: u32, end: u32): U32Pair {
        let e = @as(usize, end);
        while (e < _.text.len && (_.text[e] == ' ' || _.text[e] == '\t' || _.text[e] == '\n' || _.text[e] == '\r')) {
            e += 1;
        }
        return U32Pair{ a: start, b: @as(u32, @intCast(e)) };
    }

    fn children(expr: ExprId): VecBuf<ExprId> {
        let out = VecBuf<ExprId>{};
        const e = unsafe { _.file.exprs.get(@as(usize, expr)) } ?? return VecBuf<ExprId>{};
        switch (e.kind) {
            .Dot => out.push(e.id),
            .Index => {
                out.push(e.id);
                out.push(e.aux_id);
            },
            .Call, .New, .TaggedTemplate => {
                if (c := unsafe { _.file.calls.get(@as(usize, e.id)) }) {
                    out.push(c.callee);
                    const args = unsafe { _.file.idsSlice(c.args) };
                    let i: usize = 0;
                    while (i < args.len) : (i += 1) out.push(args[i]);
                }
            },
            .Unary, .Await, .Spread, .Yield => out.push(e.id),
            .Binary, .Assign => {
                out.push(e.id);
                out.push(e.aux_id);
            },
            .Cond => {
                out.push(e.id);
                if (br := unsafe { _.file.branches_list.get(@as(usize, e.aux_id)) }) {
                    out.push(br.yes);
                    out.push(br.no);
                }
            },
            .Template, .Array, .ImportCall => {
                const args = unsafe { _.file.idsSlice(e.list) };
                let i: usize = 0;
                while (i < args.len) : (i += 1) out.push(args[i]);
            },
            .Object => {
                let p: u32 = 0;
                while (p < e.span.len_val) : (p += 1) {
                    if (pr := unsafe { _.file.props.get(@as(usize, e.span.start + p)) }) {
                        out.push(pr.value);
                    }
                }
            },
            .Fn => {
                if (f := unsafe { _.file.fns.get(@as(usize, e.id)) }) {
                    if (f.body.kind == .Expr) out.push(f.body.expr_id);
                }
            },
            else => {
                if (op := unsafe { _.file.typeAssertionOperand(expr) }) out.push(op);
            },
        }
        return move out;
    }

    fn parentLinks(): VecBuf<ParentLink> {
        const count = unsafe { _.file.exprs.len() };
        let places = VecBuf<ParentLink>{};
        places.resizeFill(count, ParentLink{});
        let index: usize = 0;
        while (index < count) : (index += 1) {
            const parent = @as(ExprId, @intCast(index));
            const kids = _.children(parent);
            let place: usize = 0;
            while (place < kids.len()) : (place += 1) {
                const child_id = kids.get(place).?;
                if (@as(usize, child_id) < count) {
                    places.set(@as(usize, child_id), ParentLink{ parent: parent, place: place, valid: true });
                }
            }
        }
        return move places;
    }

    fn castChains(): CastChainList {
        const count = unsafe { _.file.exprs.len() };
        let is_operand = VecBuf<bool>{};
        is_operand.resizeFill(count, false);
        let index: usize = 0;
        while (index < count) : (index += 1) {
            if (op := unsafe { _.file.typeAssertionOperand(@as(ExprId, @intCast(index))) }) {
                if (@as(usize, op) < count) is_operand.set(@as(usize, op), true);
            }
        }
        let chains = CastChainList{};
        index = 0;
        while (index < count) : (index += 1) {
            if (is_operand.get(index).?) continue;
            const outermost = @as(ExprId, @intCast(index));
            let casts = VecBuf<ExprId>{};
            let operand = outermost;
            while (inner := unsafe { _.file.typeAssertionOperand(operand) }) {
                casts.push(operand);
                operand = inner;
            }
            if (!casts.isEmpty()) {
                casts.reverse();
                chains.push(CastChain{
                    operand: operand,
                    outermost: outermost,
                    casts: move casts,
                });
            }
        }
        return move chains;
    }

    fn level(expr: ExprId): Level {
        const e = unsafe { _.file.exprs.get(@as(usize, expr)) } ?? return .Member;
        switch (e.kind) {
            .Binary => return levelOfOperator(e.bin_op),
            .Assign => return .Assign,
            .Cond => return .Conditional,
            .Yield => return .Yield,
            .Spread => return .Comma,
            .Fn => {
                if (f := unsafe { _.file.fns.get(@as(usize, e.id)) }) {
                    if (f.kind == .Arrow) return .Assign;
                }
                return .Member;
            },
            .Unary => {
                if (e.un_op == .PostInc || e.un_op == .PostDec) return .Postfix;
                return .Prefix;
            },
            .Await => return .Prefix,
            .New => {
                if (c := unsafe { _.file.calls.get(@as(usize, e.id)) }) {
                    if (c.close_pos == ID_NONE) return .New;
                }
                return .Member;
            },
            .Call, .ImportCall => return .Call,
            .As, .Satisfies, .AsConst => return .Compare,
            .Instantiation => return .Postfix,
            else => return .Member,
        }
    }

    fn levelRequiredByCast(cast: ExprId): Level {
        const e = unsafe { _.file.exprs.get(@as(usize, cast)) } ?? return .Compare;
        if (e.kind == .NonNull || e.kind == .Instantiation) return .Call;
        return .Compare;
    }

    fn context(): Context {
        const exprs = unsafe { _.file.exprs.slice() };
        const count = exprs.len;
        let ctx = Context{};
        ctx.required.resizeFill(count, .Yield);
        ctx.parent.resizeFill(count, ID_NONE);
        ctx.is_before_operator.resizeFill(count, false);

        let index: usize = 0;
        while (index < count) : (index += 1) {
            const parent = @as(ExprId, @intCast(index));
            const e = exprs[index];
            switch (e.kind) {
                .Dot => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .Call);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                },
                .Index => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .Call);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                    if (@as(usize, e.aux_id) < count) {
                        ctx.required.set(@as(usize, e.aux_id), .Lowest);
                        ctx.parent.set(@as(usize, e.aux_id), parent);
                    }
                },
                .Call, .TaggedTemplate => {
                    if (c := unsafe { _.file.calls.get(@as(usize, e.id)) }) {
                        if (@as(usize, c.callee) < count) {
                            ctx.required.set(@as(usize, c.callee), .Call);
                            ctx.parent.set(@as(usize, c.callee), parent);
                        }
                    }
                },
                .New => {
                    if (c := unsafe { _.file.calls.get(@as(usize, e.id)) }) {
                        if (@as(usize, c.callee) < count) {
                            ctx.required.set(@as(usize, c.callee), .Member);
                            ctx.parent.set(@as(usize, c.callee), parent);
                        }
                    }
                },
                .Unary => {
                    const req: Level = if (e.un_op == .PostInc || e.un_op == .PostDec) .Postfix else .Prefix;
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), req);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                },
                .Await => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .Prefix);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                },
                .Binary => {
                    if (e.bin_op == .Pow) {
                        if (@as(usize, e.id) < count) {
                            ctx.required.set(@as(usize, e.id), .Postfix);
                            ctx.parent.set(@as(usize, e.id), parent);
                        }
                        if (@as(usize, e.aux_id) < count) {
                            ctx.required.set(@as(usize, e.aux_id), .Exponentiation);
                            ctx.parent.set(@as(usize, e.aux_id), parent);
                        }
                    } else {
                        const lvl = levelOfOperator(e.bin_op);
                        if (@as(usize, e.id) < count) {
                            ctx.required.set(@as(usize, e.id), lvl);
                            ctx.parent.set(@as(usize, e.id), parent);
                        }
                        if (@as(usize, e.aux_id) < count) {
                            ctx.required.set(@as(usize, e.aux_id), lvl.addOne());
                            ctx.parent.set(@as(usize, e.aux_id), parent);
                        }
                    }
                    if (@as(usize, e.id) < count) ctx.is_before_operator.set(@as(usize, e.id), true);
                },
                .Assign => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .Postfix);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                    if (@as(usize, e.aux_id) < count) {
                        ctx.required.set(@as(usize, e.aux_id), .Yield);
                        ctx.parent.set(@as(usize, e.aux_id), parent);
                    }
                },
                .Cond => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .NullishCoalescing);
                        ctx.parent.set(@as(usize, e.id), parent);
                        ctx.is_before_operator.set(@as(usize, e.id), true);
                    }
                    if (br := unsafe { _.file.branches_list.get(@as(usize, e.aux_id)) }) {
                        if (@as(usize, br.yes) < count) {
                            ctx.required.set(@as(usize, br.yes), .Yield);
                            ctx.parent.set(@as(usize, br.yes), parent);
                        }
                        if (@as(usize, br.no) < count) {
                            ctx.required.set(@as(usize, br.no), .Yield);
                            ctx.parent.set(@as(usize, br.no), parent);
                        }
                    }
                },
                .As, .Satisfies, .AsConst => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .Compare);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                },
                .NonNull, .Instantiation => {
                    if (@as(usize, e.id) < count) {
                        ctx.required.set(@as(usize, e.id), .Call);
                        ctx.parent.set(@as(usize, e.id), parent);
                    }
                },
                .Template => {
                    const inner_ids = unsafe { _.file.idsSlice(e.list) };
                    let k: usize = 0;
                    while (k < inner_ids.len) : (k += 1) {
                        const cid = inner_ids[k];
                        if (@as(usize, cid) < count) {
                            ctx.required.set(@as(usize, cid), .Lowest);
                            ctx.parent.set(@as(usize, cid), parent);
                        }
                    }
                },
                else => {},
            }
        }

        const stmts = unsafe { _.file.stmts.slice() };
        index = 0;
        while (index < stmts.len) : (index += 1) {
            const st = stmts[index];
            switch (st.kind) {
                .Expr, .Return, .Throw, .If, .While, .DoWhile, .ForIn, .Switch => {
                    if (@as(usize, st.id) < count) ctx.required.set(@as(usize, st.id), .Lowest);
                },
                .For => {
                    if (@as(usize, st.id) < count) ctx.required.set(@as(usize, st.id), .Lowest);
                    if (@as(usize, st.aux_id) < count) ctx.required.set(@as(usize, st.aux_id), .Lowest);
                },
                else => {},
            }
        }
        const cases = unsafe { _.file.cases.slice() };
        index = 0;
        while (index < cases.len) : (index += 1) {
            if (@as(usize, cases[index].test_expr) < count) {
                ctx.required.set(@as(usize, cases[index].test_expr), .Lowest);
            }
        }
        const classes = unsafe { _.file.classes.slice() };
        index = 0;
        while (index < classes.len) : (index += 1) {
            if (@as(usize, classes[index].extends_expr) < count) {
                ctx.required.set(@as(usize, classes[index].extends_expr), .Call);
            }
        }
        return move ctx;
    }

    fn startsAStatement(start_at: u32, is_object: bool): bool {
        let at = start_at;
        while (true) {
            const before = _.beforeTrivia(at);
            if (before == 0) return true;
            const b = _.byte(before - 1);
            if (b == '(') {
                at = before - 1;
            } else if (b == ';' || b == '{' || b == '}') {
                return true;
            } else if (b == '>') {
                return is_object && before >= 2 && _.byte(before - 2) == '=';
            } else {
                return bytesEndsWith(_.text[0..@as(usize, before)], "export default");
            }
        }
    }

    fn nextTokenExtendsType(end: u32): bool {
        const next = _.afterTrivia(end);
        const b0 = _.byte(next);
        const b1 = _.byte(next + 1);
        if ((b0 == '|' && (b1 == '|' || b1 == '='))
            || (b0 == '&' && (b1 == '&' || b1 == '='))
            || (b0 == '?' && (b1 == '?' || b1 == '.'))
            || (b0 == '<' && (b1 == '<' || b1 == '=')))
        {
            return false;
        }
        return b0 == '|' || b0 == '&' || b0 == '?' || b0 == '<' || b0 == '[' || b0 == '.';
    }

    fn chainOfExpr(e: Expr): Chain {
        if (e.kind == .Dot || e.kind == .Index) return e.chain;
        if (e.kind == .Call) {
            if (c := unsafe { _.file.calls.get(@as(usize, e.id)) }) return c.chain;
        }
        return .No;
    }

    fn needsParentheses(ctx: Context, operand: ExprId, slot: ExprId): bool {
        const slot_req = ctx.required.get(@as(usize, slot)) ?? .Lowest;
        if (_.level(operand).lt(slot_req)) return true;
        const op_expr = unsafe { _.file.exprs.get(@as(usize, operand)) } ?? return false;
        if ((op_expr.kind == .Call || op_expr.kind == .New) && slot_req.gte(.Postfix)) {
            const pos_u = @as(usize, op_expr.pos);
            if (pos_u <= _.text.len) {
                const before = _.text[0..pos_u];
                if ((bytesEndsWith(before, "/* @__PURE__ */ ") || bytesEndsWith(before, "/*@__PURE__*/"))
                    && _.parentheses(operand).len > 0)
                {
                    return true;
                }
            }
        }
        const is_op_logical = op_expr.kind == .Binary && (op_expr.bin_op == .And || op_expr.bin_op == .Or);
        const is_op_nullish = op_expr.kind == .Binary && op_expr.bin_op == .Nullish;
        const parent_id = ctx.parent.get(@as(usize, slot)) ?? ID_NONE;
        if (parent_id != ID_NONE) {
            if (parent_expr := unsafe { _.file.exprs.get(@as(usize, parent_id)) }) {
                const is_p_logical = parent_expr.kind == .Binary && (parent_expr.bin_op == .And || parent_expr.bin_op == .Or);
                const is_p_nullish = parent_expr.kind == .Binary && parent_expr.bin_op == .Nullish;
                if ((is_op_logical && is_p_nullish) || (is_op_nullish && is_p_logical)) return true;
                if (_.chainOfExpr(op_expr) != .No && slot_req.gte(.Call) && _.chainOfExpr(parent_expr) == .No) {
                    return true;
                }
            }
        }
        let is_ambiguous = false;
        if (op_expr.kind == .Object || op_expr.kind == .Class) {
            is_ambiguous = true;
        } else if (op_expr.kind == .Fn) {
            if (f := unsafe { _.file.fns.get(@as(usize, op_expr.id)) }) {
                is_ambiguous = f.kind != .Arrow;
            }
        }
        return is_ambiguous && _.startsAStatement(op_expr.pos, op_expr.kind == .Object);
    }

    fn shape(expr: ExprId): ShapeKey {
        const node = unsafe { _.file.exprs.get(@as(usize, expr)) } ?? return ShapeKey{};
        switch (node.kind) {
            .Dot => return ShapeKey{ shape: .Dot, key: unsafe { _.file.namePos(expr) } },
            .Index => {
                let idx_pos = node.pos; if (ie := unsafe { _.file.exprs.get(@as(usize, node.aux_id)) }) { idx_pos = ie.pos; }
                return ShapeKey{ shape: .Index, key: idx_pos };
            },
            .Call => {
                const c = unsafe { _.file.calls.get(@as(usize, node.id)) } ?? return ShapeKey{ shape: .Call, key: node.pos };
                return ShapeKey{ shape: .Call, key: c.close_pos };
            },
            .New => return ShapeKey{ shape: .New, key: node.pos },
            .Unary => {
                if (node.un_op == .PostInc || node.un_op == .PostDec) return ShapeKey{ shape: .Postfix, key: node.pos };
                return ShapeKey{ shape: .Prefix, key: node.pos };
            },
            .Await, .Yield => return ShapeKey{ shape: .Prefix, key: node.pos },
            .Binary, .Assign => {
                let rpos = node.pos; if (re := unsafe { _.file.exprs.get(@as(usize, node.aux_id)) }) { rpos = re.pos; }
                return ShapeKey{ shape: .Binary, key: rpos };
            },
            .Cond => {
                let no_pos = node.pos;
                if (br := unsafe { _.file.branches_list.get(@as(usize, node.aux_id)) }) {
                    if (ne := unsafe { _.file.exprs.get(@as(usize, br.no)) }) no_pos = ne.pos;
                }
                return ShapeKey{ shape: .Conditional, key: no_pos };
            },
            else => return ShapeKey{ shape: .Leaf, key: node.pos },
        }
    }

    fn nameOfDottedIndex(expr: ExprId): u32? {
        const e = unsafe { _.file.exprs.get(@as(usize, expr)) } ?? return null;
        if (e.kind != .Index) return null;
        const idx_expr = unsafe { _.file.exprs.get(@as(usize, e.aux_id)) } ?? return null;
        if (idx_expr.kind == .Dot) return unsafe { _.file.namePos(e.aux_id) };
        return null;
    }

    fn isJavascriptWithout(erased: []const U32Pair): bool {
        const stmts = unsafe { _.file.stmts.slice() };
        let i: usize = 0;
        while (i < stmts.len) : (i += 1) {
            const k = stmts[i].kind;
            if (k == .Enum || k == .Module || k == .ImportEquals || k == .ExportAssign) {
                if (!isInside(erased, stmts[i].start)) return false;
            }
        }
        const params = unsafe { _.file.params.slice() };
        i = 0;
        while (i < params.len) : (i += 1) {
            if (params[i].flags.contains(FLAG_PARAMETER_PROPERTY)) {
                if (!isInside(erased, params[i].pos)) return false;
            }
        }
        const imps = unsafe { _.file.import_specs.slice() };
        i = 0;
        while (i < imps.len) : (i += 1) {
            if (imps[i].type_only && !isInside(erased, imps[i].start)) return false;
        }
        const exps = unsafe { _.file.export_specs.slice() };
        i = 0;
        while (i < exps.len) : (i += 1) {
            if (exps[i].type_only && !isInside(erased, exps[i].start)) return false;
        }
        return true;
    }

    fn erasableRanges(): VecBuf<U32Pair>? {
        let ranges = VecBuf<U32Pair>{};
        const sl = _.slots();
        let i: usize = 0;
        while (i < sl.len()) : (i += 1) {
            const s = sl.get(i).?;
            if (s.end > s.start) ranges.push(U32Pair{ a: s.start, b: s.end });
        }
        const decls = _.typeOnlyDeclarations();
        i = 0;
        while (i < decls.len()) : (i += 1) {
            const d = decls.get(i).?;
            ranges.push(_.withTrailingWhitespace(d.a, d.b));
        }
        const dirs = unsafe { _.file.comment_directives.slice() };
        i = 0;
        while (i < dirs.len) : (i += 1) {
            ranges.push(_.withTrailingWhitespace(dirs[i].start, dirs[i].end));
        }
        const ctx = _.context();
        const chains = _.castChains();
        i = 0;
        while (i < chains.len()) : (i += 1) {
            const chain = unsafe { chains.ptr.?[i] };
            let inner = chain.operand;
            let k: usize = 0;
            while (k < chain.casts.len()) : (k += 1) {
                const cast = chain.casts.get(k).?;
                const inner_span = _.outerSpan(inner);
                const cast_expr = unsafe { _.file.exprs.get(@as(usize, cast)) } ?? return null;
                if (_.byte(cast_expr.pos) == '<' && cast_expr.pos < inner_span.a) return null;
                ranges.push(U32Pair{ a: inner_span.b, b: cast_expr.end });
                const ps = _.parentheses(cast);
                let p: usize = 0;
                while (p < ps.len) : (p += 1) {
                    ranges.push(U32Pair{ a: ps[p].start, b: ps[p].start + 1 });
                    ranges.push(U32Pair{ a: ps[p].end - 1, b: ps[p].end });
                }
                inner = cast;
            }
            const op_ps = _.parentheses(chain.operand);
            if (op_ps.len == 1) {
                if (!_.needsParentheses(ctx, chain.operand, chain.outermost)) {
                    ranges.push(U32Pair{ a: op_ps[0].start, b: op_ps[0].start + 1 });
                    ranges.push(U32Pair{ a: op_ps[0].end - 1, b: op_ps[0].end });
                }
            } else if (op_ps.len > 1) {
                return null;
            }
        }
        const props = unsafe { _.file.props.slice() };
        i = 0;
        while (i < props.len) : (i += 1) {
            const prop = props[i];
            if (prop.kind != .Init || prop.name_kind != .Identifier || prop.key.kind != .Name) continue;
            let operand = prop.value;
            while (_.parentheses(operand).len == 0) {
                if (inner := unsafe { _.file.typeAssertionOperand(operand) }) {
                    operand = inner;
                } else {
                    break;
                }
            }
            if (operand == prop.value || _.parentheses(operand).len > 0) continue;
            if (node := unsafe { _.file.exprs.get(@as(usize, operand)) }) {
                if (node.kind == .Ident && bytesEql(_.word(node.pos), _.word(prop.pos))) {
                    ranges.push(U32Pair{ a: prop.pos, b: node.pos });
                }
            }
        }
        // Sort by (start asc, end desc)
        let rs = ranges.sliceMut();
        let idx: usize = 1;
        while (idx < rs.len) : (idx += 1) {
            const key = rs[idx];
            let j = idx;
            while (j > 0 && (rs[j - 1].a > key.a || (rs[j - 1].a == key.a && rs[j - 1].b < key.b))) {
                rs[j] = rs[j - 1];
                j -= 1;
            }
            rs[j] = key;
        }
        let outermost = VecBuf<U32Pair>{};
        i = 0;
        while (i < ranges.len()) : (i += 1) {
            const r = ranges.get(i).?;
            if (outermost.len() > 0) {
                const last = outermost.get(outermost.len() - 1).?;
                if (r.b <= last.b) continue;
                if (r.a < last.b) return null;
            }
            outermost.push(r);
        }
        return move outermost;
    }

    fn hasDefaultExport(): bool {
        const exps = unsafe { _.file.export_specs.slice() };
        let i: usize = 0;
        while (i < exps.len) : (i += 1) {
            if (bytesEql(_.word(exps[i].pos), "default")) return true;
        }
        const stmts = unsafe { _.file.stmts.slice() };
        i = 0;
        while (i < stmts.len) : (i += 1) {
            if (stmts[i].kind == .ExportDefault) return true;
        }
        const mods = unsafe { _.file.modifiers_of_stmts.slice() };
        i = 0;
        while (i < mods.len) : (i += 1) {
            if (unsafe { _.file.modifiersToFlags(mods[i].span) }.contains(FLAG_DEFAULT)) return true;
        }
        return false;
    }

    fn identifiers(pattern: PatId, found: *VecBuf<u32>) {
        const node = unsafe { _.file.pats.get(@as(usize, pattern)) } ?? return;
        switch (node.kind) {
            .Missing => {},
            .Ident => found.push(node.pos),
            .Object => {
                let i: u32 = 0;
                while (i < node.items.len_val) : (i += 1) {
                    if (prop := unsafe { _.file.obj_pat_props.get(@as(usize, node.items.start + i)) }) {
                        _.identifiers(prop.value, found);
                    }
                }
            },
            .Array => {
                let i: u32 = 0;
                while (i < node.items.len_val) : (i += 1) {
                    if (elem := unsafe { _.file.arr_pat_elems.get(@as(usize, node.items.start + i)) }) {
                        _.identifiers(elem.pat, found);
                    }
                }
            },
        }
    }

    fn namespaceObjects(): NamespaceObjectList {
        let var_names = VecBuf<SlicePair>{};
        let var_pats = VecBuf<PatId>{};
        const var_decls = unsafe { _.file.var_decls.slice() };
        let i: usize = 0;
        while (i < var_decls.len) : (i += 1) {
            const vd = var_decls[i];
            const pat = unsafe { _.file.pats.get(@as(usize, vd.pat)) } ?? continue;
            if (pat.kind != .Ident) continue;
            const init_e = unsafe { _.file.exprs.get(@as(usize, vd.init)) } ?? continue;
            if (init_e.kind == .Object && init_e.span.isEmpty()) {
                var_names.push(SlicePair{ first: _.word(pat.pos), second: "" });
                var_pats.push(vd.pat);
            }
        }
        let found = NamespaceObjectList{};
        const exprs = unsafe { _.file.exprs.slice() };
        i = 0;
        while (i < exprs.len) : (i += 1) {
            const e = exprs[i];
            if (e.kind != .Call) continue;
            const call = unsafe { _.file.calls.get(@as(usize, e.id)) } ?? continue;
            const arg_ids = unsafe { _.file.idsSlice(call.args) };
            if (arg_ids.len != 2) continue;
            const callee = unsafe { _.file.exprs.get(@as(usize, call.callee)) } ?? continue;
            const obj = unsafe { _.file.exprs.get(@as(usize, arg_ids[0])) } ?? continue;
            const getters = unsafe { _.file.exprs.get(@as(usize, arg_ids[1])) } ?? continue;
            if (callee.kind != .Ident || obj.kind != .Ident || getters.kind != .Object) continue;
            const callee_w = _.word(callee.pos);
            if (!bytesEql(callee_w, "__export") && !bytesEql(callee_w, "__exportSetters")) continue;
            const obj_w = _.word(obj.pos);
            let matched_pat: PatId = ID_NONE;
            let v: usize = 0;
            while (v < var_names.len()) : (v += 1) {
                if (bytesEql(var_names.get(v).?.first, obj_w)) {
                    matched_pat = var_pats.get(v).?;
                    break;
                }
            }
            if (matched_pat == ID_NONE) continue;
            let members = VecBuf<SlicePair>{};
            let all_ok = true;
            let g: u32 = 0;
            while (g < getters.span.len_val) : (g += 1) {
                const getter_opt = unsafe { _.file.props.get(@as(usize, getters.span.start + g)) };
                if (getter_opt == null) { all_ok = false; break; }
                const getter = getter_opt.?;
                const gv_opt = unsafe { _.file.exprs.get(@as(usize, getter.value)) };
                if (gv_opt == null) { all_ok = false; break; }
                const gv = gv_opt.?;
                if (gv.kind != .Fn) {
                    all_ok = false;
                    break;
                }
                const f_opt = unsafe { _.file.fns.get(@as(usize, gv.id)) };
                if (f_opt == null) { all_ok = false; break; }
                const f = f_opt.?;
                if (f.body.kind != .Expr) {
                    all_ok = false;
                    break;
                }
                const body_opt = unsafe { _.file.exprs.get(@as(usize, f.body.expr_id)) };
                if (body_opt == null) { all_ok = false; break; }
                const body = body_opt.?;
                if (body.kind != .Ident) {
                    all_ok = false;
                    break;
                }
                members.push(SlicePair{ first: _.word(getter.pos), second: _.word(body.pos) });
            }
            if (all_ok) {
                found.push(NamespaceObject{
                    name: obj_w,
                    variable_pat: matched_pat,
                    members: move members,
                });
            }
        }
        return move found;
    }

    fn ambientVariable(binding: u32, local: []const u8, types: (*const ModuleTypes!)?): PieceList? {
        const var_decls = unsafe { _.file.var_decls.slice() };
        let found_vd: VarDecl? = null;
        let i: usize = 0;
        while (i < var_decls.len) : (i += 1) {
            const vd = var_decls[i];
            if (pat := unsafe { _.file.pats.get(@as(usize, vd.pat)) }) {
                if (pat.pos == binding && pat.kind == .Ident) {
                    found_vd = vd;
                    break;
                }
            }
        }
        const decl = found_vd ?? return null;
        let kw: []const u8 = "";
        switch (decl.kind) {
            .Var => kw = "var ",
            .Let => kw = "let ",
            .Const => kw = "const ",
            .Using, .AwaitUsing => return null,
        }
        let head = ByteBuf{};
        head.appendSlice("declare ");
        head.appendSlice(kw);
        head.appendSlice(local);
        head.appendSlice(": ");
        let pieces = PieceList{};
        pieces.push(Piece.fromText(move head));
        if (decl.ty != ID_NONE) {
            const sp = _.typeSpan(decl.ty);
            pieces.push(Piece.fromSource(sp.a, sp.b));
        } else {
            const mt = types ?? return null;
            const ct = unsafe { mt.constantType(binding) } ?? return null;
            pieces.push(Piece.fromText(ByteBuf.fromSlice(ct)));
        }
        pieces.push(Piece.fromText(ByteBuf.fromSlice(";\n")));
        return move pieces;
    }

    fn ambientFunction(binding: u32, local: []const u8): PieceList? {
        const fns = unsafe { _.file.fns.slice() };
        let found_fn: Func? = null;
        let i: usize = 0;
        while (i < fns.len) : (i += 1) {
            const f = fns[i];
            if (f.kind == .Decl && f.name_pos == binding && f.body.kind != .None) {
                found_fn = f;
                break;
            }
        }
        const func = found_fn ?? return null;
        if (func.ret == ID_NONE) return null;
        const end = _.typeSpan(func.ret).b;
        let p: u32 = 0;
        while (p < func.params.len_val) : (p += 1) {
            const param = unsafe { _.file.params.get(@as(usize, func.params.start + p)) } ?? return null;
            if (param.ty == ID_NONE || param.default_expr != ID_NONE) return null;
            const pat = unsafe { _.file.pats.get(@as(usize, param.pat)) } ?? return null;
            if (pat.kind != .Ident) return null;
        }
        let pieces = PieceList{};
        pieces.push(Piece.fromText(ByteBuf.concat2("declare function ", local)));
        pieces.push(Piece.fromSource(_.tokenEndAt(binding), end));
        pieces.push(Piece.fromText(ByteBuf.fromSlice(";\n")));
        return move pieces;
    }

    fn overloadSignatures(found: Declared): VecBuf<StmtId> {
        let out = VecBuf<StmtId>{};
        let i: usize = 0;
        while (i < found.statements.len()) : (i += 1) {
            const sid = found.statements.get(i).?;
            const st = unsafe { _.file.stmts.get(@as(usize, sid)) } ?? continue;
            if (st.kind != .Fn) continue;
            const f = unsafe { _.file.fns.get(@as(usize, st.id)) } ?? continue;
            if (f.body.kind != .None) continue;
            if (!unsafe { _.file.modifiersToFlags(_.file.stmtModifiers(sid)) }.contains(FLAG_AMBIENT)) {
                out.push(sid);
            }
        }
        return move out;
    }

    fn anchoredExpressions(): VecBuf<U32Pair> {
        let out = VecBuf<U32Pair>{};
        const var_decls = unsafe { _.file.var_decls.slice() };
        let i: usize = 0;
        while (i < var_decls.len) : (i += 1) {
            if (var_decls[i].init != ID_NONE) {
                if (first := _.firstIdentifier(var_decls[i].pat)) {
                    out.push(U32Pair{ a: first, b: var_decls[i].init });
                }
            }
        }
        const stmts = unsafe { _.file.stmts.slice() };
        i = 0;
        while (i < stmts.len) : (i += 1) {
            const st = stmts[i];
            if ((st.kind == .Return || st.kind == .Throw || st.kind == .Expr) && st.id != ID_NONE) {
                out.push(U32Pair{ a: st.start, b: st.id });
            }
        }
        return move out;
    }

    fn valueNames(): VecBuf<u32> {
        let out = VecBuf<u32>{};
        const pats = unsafe { _.file.pats.slice() };
        let i: usize = 0;
        while (i < pats.len) : (i += 1) {
            if (pats[i].kind == .Ident) out.push(pats[i].pos);
        }
        const fns = unsafe { _.file.fns.slice() };
        i = 0;
        while (i < fns.len) : (i += 1) {
            if (fns[i].name != 0 && (fns[i].kind == .Decl || fns[i].kind == .Expr)) {
                out.push(fns[i].name_pos);
            }
        }
        const classes = unsafe { _.file.classes.slice() };
        i = 0;
        while (i < classes.len) : (i += 1) {
            if (classes[i].name != 0) out.push(classes[i].name_pos);
        }
        return move out;
    }

    fn usedNames(): VecBuf<u32> {
        let out = VecBuf<u32>{};
        const exprs = unsafe { _.file.exprs.slice() };
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            if (exprs[i].kind == .Ident) out.push(exprs[i].pos);
        }
        return move out;
    }

    fn importedNames(): VecBuf<u32> {
        let out = VecBuf<u32>{};
        const specs = unsafe { _.file.import_specs.slice() };
        let i: usize = 0;
        while (i < specs.len) : (i += 1) out.push(specs[i].pos);
        const imps = unsafe { _.file.imports.slice() };
        i = 0;
        while (i < imps.len) : (i += 1) {
            if (imps[i].default_atom != 0) out.push(imps[i].default_pos);
            if (imps[i].namespace_atom != 0) out.push(imps[i].namespace_pos);
        }
        return move out;
    }

    fn exportedNames(): BytesList {
        let out = BytesList{};
        const specs = unsafe { _.file.export_specs.slice() };
        let i: usize = 0;
        while (i < specs.len) : (i += 1) {
            * = out.insertUnique(_.word(specs[i].pos));
        }
        return move out;
    }

    fn topLevelValueNames(): VecBuf<u32> {
        let out = VecBuf<u32>{};
        const body_ids = unsafe { _.file.idsSlice(_.file.body) };
        let i: usize = 0;
        while (i < body_ids.len) : (i += 1) {
            const st = unsafe { _.file.stmts.get(@as(usize, body_ids[i])) } ?? continue;
            switch (st.kind) {
                .Var => {
                    let v: u32 = 0;
                    while (v < st.span.len_val) : (v += 1) {
                        if (vd := unsafe { _.file.var_decls.get(@as(usize, st.span.start + v)) }) {
                            _.identifiers(vd.pat, *out);
                        }
                    }
                },
                .Fn => {
                    if (f := unsafe { _.file.fns.get(@as(usize, st.id)) }) out.push(f.name_pos);
                },
                .Class => {
                    if (cls := unsafe { _.file.classes.get(@as(usize, st.id)) }) out.push(cls.name_pos);
                },
                else => {},
            }
        }
        return move out;
    }

    fn nestedNames(): BytesList {
        let out = BytesList{};
        const body_ids = unsafe { _.file.idsSlice(_.file.body) };
        const top_vals = _.topLevelValueNames();
        const vals = _.valueNames();
        let i: usize = 0;
        while (i < vals.len()) : (i += 1) {
            const pos = vals.get(i).?;
            let is_top = false;
            let k: usize = 0;
            while (k < top_vals.len()) : (k += 1) {
                if (top_vals.get(k).? == pos) {
                    is_top = true;
                    break;
                }
            }
            if (!is_top) * = out.insertUnique(_.word(pos));
        }
        const tps = unsafe { _.file.type_params.slice() };
        i = 0;
        while (i < tps.len) : (i += 1) * = out.insertUnique(_.word(tps[i].pos));

        const ifaces = unsafe { _.file.interfaces.slice() };
        i = 0;
        while (i < ifaces.len) : (i += 1) {
            if (!u32SliceContains(body_ids, ifaces[i].stmt)) * = out.insertUnique(_.word(ifaces[i].name_pos));
        }
        const aliases = unsafe { _.file.aliases.slice() };
        i = 0;
        while (i < aliases.len) : (i += 1) {
            if (!u32SliceContains(body_ids, aliases[i].stmt)) * = out.insertUnique(_.word(aliases[i].name_pos));
        }
        const enums = unsafe { _.file.enums.slice() };
        i = 0;
        while (i < enums.len) : (i += 1) {
            if (!u32SliceContains(body_ids, enums[i].stmt)) * = out.insertUnique(_.word(enums[i].name_pos));
        }
        const mods = unsafe { _.file.modules.slice() };
        i = 0;
        while (i < mods.len) : (i += 1) {
            if (mods[i].name_kind == .Ident && !u32SliceContains(body_ids, mods[i].stmt)) {
                * = out.insertUnique(_.word(mods[i].name_pos));
            }
        }
        return move out;
    }

    fn topLevelDeclarations(): DeclaredMap {
        let declared = DeclaredMap{};
        const body_ids = unsafe { _.file.idsSlice(_.file.body) };
        let i: usize = 0;
        while (i < body_ids.len) : (i += 1) {
            const id = body_ids[i];
            const statement = unsafe { _.file.stmts.get(@as(usize, id)) } ?? continue;
            const is_type_only = _.isTypeOnlyStatement(id);
            let names = VecBuf<u32>{};
            switch (statement.kind) {
                .Fn => {
                    if (f := unsafe { _.file.fns.get(@as(usize, statement.id)) }) names.push(f.name_pos);
                },
                .Class => {
                    if (cls := unsafe { _.file.classes.get(@as(usize, statement.id)) }) names.push(cls.name_pos);
                },
                .Interface => {
                    if (iface := unsafe { _.file.interfaces.get(@as(usize, statement.id)) }) names.push(iface.name_pos);
                },
                .TypeAlias => {
                    if (al := unsafe { _.file.aliases.get(@as(usize, statement.id)) }) names.push(al.name_pos);
                },
                .Enum => {
                    if (en := unsafe { _.file.enums.get(@as(usize, statement.id)) }) names.push(en.name_pos);
                },
                .Module => {
                    if (md := unsafe { _.file.modules.get(@as(usize, statement.id)) }) {
                        if (md.name_kind == .Ident) names.push(md.name_pos);
                    }
                },
                .Var => {
                    let v: u32 = 0;
                    while (v < statement.span.len_val) : (v += 1) {
                        if (vd := unsafe { _.file.var_decls.get(@as(usize, statement.span.start + v)) }) {
                            _.identifiers(vd.pat, *names);
                        }
                    }
                },
                .Import => {
                    if (imp := unsafe { _.file.imports.get(@as(usize, statement.id)) }) {
                        if (imp.default_atom != 0) {
                            const idx = declared.getOrInsertIndex(_.word(imp.default_pos));
                            unsafe {
                                declared.ptr.?[idx].bindings.push(imp.default_pos);
                                declared.ptr.?[idx].import_origin = ImportOrigin{
                                    stmt: id,
                                    imported_as: ImportedAs{ kind: .Default },
                                    present: true,
                                };
                            }
                        }
                        if (imp.namespace_atom != 0) {
                            const idx = declared.getOrInsertIndex(_.word(imp.namespace_pos));
                            unsafe {
                                declared.ptr.?[idx].bindings.push(imp.namespace_pos);
                                declared.ptr.?[idx].import_origin = ImportOrigin{
                                    stmt: id,
                                    imported_as: ImportedAs{ kind: .Namespace },
                                    present: true,
                                };
                            }
                        }
                        let s: u32 = 0;
                        while (s < imp.named.len_val) : (s += 1) {
                            const spec_id = imp.named.start + s;
                            if (sp := unsafe { _.file.import_specs.get(@as(usize, spec_id)) }) {
                                const idx = declared.getOrInsertIndex(_.word(sp.pos));
                                unsafe {
                                    declared.ptr.?[idx].bindings.push(sp.pos);
                                    declared.ptr.?[idx].import_origin = ImportOrigin{
                                        stmt: id,
                                        imported_as: ImportedAs{ kind: .Named, spec: spec_id },
                                        present: true,
                                    };
                                }
                            }
                        }
                    }
                },
                .ExportDefault => {
                    const val_id = unsafe { _.file.skipTypeAssertions(statement.id) };
                    const idx = declared.getOrInsertIndex("default");
                    if (ve := unsafe { _.file.exprs.get(@as(usize, val_id)) }) {
                        unsafe { declared.ptr.?[idx].bindings.push(ve.pos); }
                    }
                    unsafe { declared.ptr.?[idx].is_default_expression = true; }
                },
                else => {},
            }
            let n: usize = 0;
            while (n < names.len()) : (n += 1) {
                const at = names.get(n).?;
                if (!(at > 0 || statement.start == 0)) continue;
                const idx = declared.getOrInsertIndex(_.word(at));
                unsafe {
                    declared.ptr.?[idx].names.push(at);
                    if (is_type_only) {
                        declared.ptr.?[idx].statements.push(id);
                    } else {
                        declared.ptr.?[idx].bindings.push(at);
                    }
                    if (is_type_only && (statement.kind == .Var || statement.kind == .Class || statement.kind == .Enum || statement.kind == .Fn)) {
                        declared.ptr.?[idx].is_ambient_value = true;
                    }
                    if (statement.kind == .Enum && !is_type_only) {
                        declared.ptr.?[idx].enum_statement = id;
                    } else if (statement.kind == .Class) {
                        if (cls := _.file.classes.get(@as(usize, statement.id))) {
                            declared.ptr.?[idx].type_parameters = cls.type_params.len();
                        }
                    } else if (statement.kind == .Fn) {
                        declared.ptr.?[idx].is_function = true;
                        if (f := _.file.fns.get(@as(usize, statement.id))) {
                            declared.ptr.?[idx].type_parameters = f.type_params.len();
                        }
                    }
                }
            }
        }
        return move declared;
    }
}

fn u32SliceContains(items: []const u32, needle: u32): bool {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (items[i] == needle) return true;
    }
    return false;
}

fn eraseTypes(path: []const u8, typescript: []const u8): ByteBuf? {
    const session = Session.create();
    let atoms = Interner{};
    const parsed = parse(&session, *atoms, path, typescript);
    if (!parsed.is_ok) return null;
    const syntax = Syntax{
        file: unsafe { &parsed.file },
        text: typescript,
    };
    const ranges = syntax.erasableRanges() ?? return null;
    if (!syntax.isJavascriptWithout(ranges.slice())) return null;
    let javascript = ByteBuf.withCapacity(typescript.len);
    let at: usize = 0;
    let i: usize = 0;
    while (i < ranges.len()) : (i += 1) {
        const r = ranges.get(i).?;
        const s = @as(usize, r.a);
        const e = @as(usize, r.b);
        if (at <= s && s <= typescript.len) javascript.appendSlice(typescript[at..s]);
        at = if (e <= typescript.len) e else typescript.len;
    }
    if (at <= typescript.len) javascript.appendSlice(typescript[at..typescript.len]);
    return move javascript;
}

// ============================================================================
// 6. Source Map VLQ Mappings, Insertions, Written Modules, & ModuleTypes
// ============================================================================

pub enum TargetKind: u8 {
    Declaration,
    Module,
}

pub struct Target {
    kind: TargetKind = .Declaration,
    path: ByteBuf = ByteBuf{},
    name: ByteBuf = ByteBuf{},

    static fn declaration(path: []const u8, name: []const u8): Target {
        return Target{
            kind: .Declaration,
            path: ByteBuf.fromSlice(path),
            name: ByteBuf.fromSlice(name),
        };
    }

    static fn module(path: []const u8): Target {
        return Target{
            kind: .Module,
            path: ByteBuf.fromSlice(path),
            name: ByteBuf{},
        };
    }

    fn clone(): Target {
        return Target{
            kind: _.kind,
            path: _.path.clone(),
            name: _.name.clone(),
        };
    }

    fn eql(other: Target): bool {
        return _.kind == other.kind
            && bytesEql(_.path.slice(), other.path.slice())
            && bytesEql(_.name.slice(), other.name.slice());
    }

    ~init() {
        _.path.~init();
        _.name.~init();
    }
}

pub struct RefTargetEntry {
    offset: u32 = 0,
    target: Target = Target{},

    ~init() { _.target.~init(); }
}

pub struct RefTargetList {
    ptr: ([*]RefTargetEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, offset: u32, move target: Target) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(RefTargetEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(RefTargetEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = RefTargetEntry{ offset: offset, target: move target }; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct ExportTargetEntry {
    name: ByteBuf = ByteBuf{},
    target: Target = Target{},

    ~init() {
        _.name.~init();
        _.target.~init();
    }
}

pub struct ExportTargetList {
    ptr: ([*]ExportTargetEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, move name: ByteBuf, move target: Target) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(ExportTargetEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(ExportTargetEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = ExportTargetEntry{ name: move name, target: move target }; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct OffsetBytesEntry {
    offset: u32 = 0,
    bytes: ByteBuf = ByteBuf{},

    ~init() { _.bytes.~init(); }
}

pub struct OffsetBytesList {
    ptr: ([*]OffsetBytesEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, offset: u32, move bytes: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(OffsetBytesEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(OffsetBytesEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = OffsetBytesEntry{ offset: offset, bytes: move bytes }; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct ModuleTypes {
    path: ByteBuf = ByteBuf{},
    text: ByteBuf = ByteBuf{},
    references: RefTargetList = RefTargetList{},
    enum_objects: VecBuf<u32> = VecBuf<u32>{},
    exports: ExportTargetList = ExportTargetList{},
    constants: OffsetBytesList = OffsetBytesList{},
    functions_returning_undefined: VecBuf<u32> = VecBuf<u32>{},
    globals: VecBuf<u32> = VecBuf<u32>{},
    augmented_modules: OffsetBytesList = OffsetBytesList{},
    locals: VecBuf<U32Pair> = VecBuf<U32Pair>{},
    emitted_declarations: ByteBuf = ByteBuf{},

    fn constantType(binding: u32): ([]const u8)? {
        let i: usize = 0;
        while (i < _.constants.len()) : (i += 1) {
            if (unsafe { _.constants.ptr.?[i].offset } == binding) {
                return unsafe { _.constants.ptr.?[i].bytes.slice() };
            }
        }
        return null;
    }

    fn returnsUndefined(key: u32): bool {
        return u32SliceContains(_.functions_returning_undefined.slice(), key);
    }

    ~init() {
        _.path.~init();
        _.text.~init();
        _.references.~init();
        _.enum_objects.~init();
        _.exports.~init();
        _.constants.~init();
        _.functions_returning_undefined.~init();
        _.globals.~init();
        _.augmented_modules.~init();
        _.locals.~init();
        _.emitted_declarations.~init();
    }
}

fn offsetInLine(text: []const u8, from_pos: usize, columns: usize): usize {
    let at = from_pos;
    let left = columns;
    while (left > 0 && at < text.len) {
        const b = text[at];
        let step_bytes: usize = 4;
        let units: usize = 2;
        if (b <= 0x7F) {
            step_bytes = 1;
            units = 1;
        } else if (b <= 0xDF) {
            step_bytes = 2;
            units = 1;
        } else if (b <= 0xEF) {
            step_bytes = 3;
            units = 1;
        }
        at += step_bytes;
        left = if (left > units) left - units else 0;
    }
    return if (at < text.len) at else text.len;
}

pub type U32Vec = VecBuf<u32>;

pub struct Mappings {
    entries: VecBuf<U32Triple> = VecBuf<U32Triple>{},

    static fn decode(mappings: []const u8, javascript: []const u8, sources: []const Source): MappingsResult {
        const generated_lines = computeEcmaLineStarts(javascript);
        let source_lines_ptr: ([*]U32Vec!)? = null;
        if (sources.len > 0) {
            unsafe {
                let mem = std.heap.page_allocator.alloc(U32Vec, sources.len) catch @panic("OOM");
                let s: usize = 0;
                while (s < sources.len) : (s += 1) {
                    mem[s] = computeEcmaLineStarts(sources[s].text);
                }
                source_lines_ptr = mem.ptr;
            }
        }
        defer {
            if (p := source_lines_ptr) {
                let s: usize = 0;
                while (s < sources.len) : (s += 1) {
                    unsafe { p[s].~init(); }
                }
                unsafe { std.heap.page_allocator.free(p[0..sources.len]); }
            }
        }

        let entries = VecBuf<U32Triple>{};
        let source: i64 = 0;
        let line: i64 = 0;
        let column: i64 = 0;

        let generated_line: usize = 0;
        let pos: usize = 0;
        while (pos <= mappings.len) {
            let semi: usize = mappings.len; if (idx := indexOfChar(mappings[pos..mappings.len], ';')) { semi = pos + idx; }
            const segments = mappings[pos..semi];

            const line_offset = generated_lines.get(generated_line) ?? break;
            let generated_column: i64 = 0;
            let generated_offset: usize = @as(usize, line_offset);
            let walked: i64 = 0;

            let seg_pos: usize = 0;
            while (seg_pos <= segments.len) {
                let comma: usize = segments.len; if (idx := indexOfChar(segments[seg_pos..segments.len], ',')) { comma = seg_pos + idx; }
                const segment = segments[seg_pos..comma];
                if (segment.len > 0) {
                    let fields: [5]i64 = [ 0, 0, 0, 0, 0 ];
                    let count: usize = 0;
                    let value: i64 = 0;
                    let shift: u6 = 0;
                    let bi: usize = 0;
                    while (bi < segment.len) : (bi += 1) {
                        const byte = segment[bi];
                        let digit: i64 = 0;
                        if (byte >= 'A' && byte <= 'Z') {
                            digit = @as(i64, byte - 'A');
                        } else if (byte >= 'a' && byte <= 'z') {
                            digit = @as(i64, byte - 'a' + 26);
                        } else if (byte >= '0' && byte <= '9') {
                            digit = @as(i64, byte - '0' + 52);
                        } else if (byte == '+') {
                            digit = 62;
                        } else if (byte == '/') {
                            digit = 63;
                        } else {
                            return MappingsResult{
                                is_ok: false,
                                error_val: TypedFilesError.mappingsNotBase64(),
                            };
                        }
                        value |= (digit & 31) << shift;
                        shift = if (shift <= 58) shift + 5 else 63;
                        if ((digit & 32) == 0) {
                            if (count < 5) {
                                fields[count] = if ((value & 1) == 1) -(value >> 1) else (value >> 1);
                            }
                            count += 1;
                            value = 0;
                            shift = 0;
                        }
                    }
                    generated_column += fields[0];
                    if (count >= 4) {
                        source += fields[1];
                        line += fields[2];
                        column += fields[3];
                        const delta_cols: usize = if (generated_column > walked) @as(usize, @intCast(generated_column - walked)) else 0;
                        generated_offset = offsetInLine(javascript, generated_offset, delta_cols);
                        walked = generated_column;
                        if (source >= 0 && line >= 0 && @as(usize, @intCast(source)) < sources.len) {
                            const src_idx = @as(usize, @intCast(source));
                            const line_idx = @as(usize, @intCast(line));
                            if (sl_ptr := source_lines_ptr) {
                                if (start := unsafe { sl_ptr[src_idx].get(line_idx) }) {
                                    const col_u: usize = if (column > 0) @as(usize, @intCast(column)) else 0;
                                    const orig_off = offsetInLine(sources[src_idx].text, @as(usize, start), col_u);
                                    entries.push(U32Triple{
                                        a: @as(u32, @intCast(generated_offset)),
                                        b: @as(u32, @intCast(src_idx)),
                                        c: @as(u32, @intCast(orig_off)),
                                    });
                                }
                            }
                        }
                    }
                }
                if (comma == segments.len) break;
                seg_pos = comma + 1;
            }

            generated_line += 1;
            if (semi == mappings.len) break;
            pos = semi + 1;
        }

        // Stable insertion sort by generated offset (.a)
        let slice = entries.sliceMut();
        let i: usize = 1;
        while (i < slice.len) : (i += 1) {
            const key = slice[i];
            let j = i;
            while (j > 0 && slice[j - 1].a > key.a) {
                slice[j] = slice[j - 1];
                j -= 1;
            }
            slice[j] = key;
        }
        return MappingsResult{
            is_ok: true,
            mappings: Mappings{ entries: move entries },
        };
    }

    fn moveBehind(*_, sorted_offsets: []const u32) {
        let slice = _.entries.sliceMut();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            let lo: usize = 0;
            let hi: usize = sorted_offsets.len;
            const target = slice[i].a;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (sorted_offsets[mid] <= target) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            slice[i].a += @as(u32, @intCast(lo));
        }
    }

    fn original(generated: u32): U32Pair? {
        const slice = _.entries.slice();
        let lo: usize = 0;
        let hi: usize = slice.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (slice[mid].a <= generated) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) return null;
        const last = slice[lo - 1];
        if (last.a != generated) return null;
        return U32Pair{ a: last.b, b: last.c };
    }

    ~init() { _.entries.~init(); }
}

pub struct MappingsResult {
    is_ok: bool = false,
    mappings: Mappings = Mappings{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.mappings.~init();
        _.error_val.~init();
    }
}

pub enum OrderTag: u8 {
    Line = 0,
    Signature = 1,
    Directive = 2,
    MemberStart = 3,
    MemberName = 4,
    Open = 5,
    Close = 6,
    Slot = 7,
}

pub struct Order {
    tag: OrderTag = .Line,
    priority: u32 = 0,

    static fn line(): Order { return Order{ tag: .Line }; }
    static fn signature(): Order { return Order{ tag: .Signature }; }
    static fn directive(): Order { return Order{ tag: .Directive }; }
    static fn memberStart(): Order { return Order{ tag: .MemberStart }; }
    static fn memberName(): Order { return Order{ tag: .MemberName }; }
    static fn open(p: u32): Order { return Order{ tag: .Open, priority: p }; }
    static fn close(p: u32): Order { return Order{ tag: .Close, priority: p }; }
    static fn slot(): Order { return Order{ tag: .Slot }; }

    fn cmp(other: Order): i32 {
        const a = @intFromEnum(_.tag);
        const b = @intFromEnum(other.tag);
        if (a < b) return -1;
        if (a > b) return 1;
        if (_.priority < other.priority) return -1;
        if (_.priority > other.priority) return 1;
        return 0;
    }
}

pub struct InsertionItem {
    offset: u32 = 0,
    order: Order = Order{},
    seq: usize = 0,
    text: ByteBuf = ByteBuf{},

    ~init() { _.text.~init(); }
}

pub struct Insertions {
    ptr: ([*]InsertionItem!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn add(*_, at: u32, order: Order, move text: ByteBuf) {
        if (text.isEmpty()) return;
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(InsertionItem, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(InsertionItem, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        const seq = _.len_val;
        unsafe {
            _.ptr.?[seq] = InsertionItem{
                offset: at,
                order: order,
                seq: seq,
                text: move text,
            };
        }
        _.len_val += 1;
    }

    fn addLineBefore(*_, javascript: []const u8, at: u32, text: []const u8) {
        _.addLineInOrder(javascript, at, Order.line(), text);
    }

    fn addLineInOrder(*_, javascript: []const u8, at: u32, order: Order, text: []const u8) {
        const at_u = @as(usize, at);
        const ls = lineStart(javascript, at_u);
        const capped = if (at_u <= javascript.len) at_u else javascript.len;
        const indent = javascript[ls..capped];
        let buf = ByteBuf.withCapacity(text.len + 1 + indent.len);
        buf.appendSlice(text);
        buf.push('\n');
        if (isBlank(indent)) buf.appendSlice(indent);
        _.add(at, order, move buf);
    }

    fn ignoreAfterLineBreaks(*_, start: u32, end: u32) {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            const off = unsafe { _.ptr.?[i].offset };
            if (start < off && off <= end) {
                const s = unsafe { _.ptr.?[i].text.slice() };
                if (last_nl := lastIndexOfChar(s, '\n')) {
                    unsafe { _.ptr.?[i].text.splice(last_nl, last_nl, "\n// @ts-ignore"); }
                }
            }
        }
    }

    static fn appendWithSpacing(out: *ByteBuf, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (last_b := out.last()) {
            const first_b = bytes[0];
            if ((isWordByte(last_b) && isWordByte(first_b)) || (last_b == '!' && first_b == '=')) {
                out.push(' ');
            }
        }
        out.appendSlice(bytes);
    }

    fn apply(*_, javascript: []const u8): ByteBuf {
        // Sort by (offset, order, seq)
        if (_.len_val >= 2) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) {
                let j = i;
                while (j > 0) {
                    const prev_off = unsafe { _.ptr.?[j - 1].offset };
                    const cur_off = unsafe { _.ptr.?[j].offset };
                    let gt = false;
                    if (prev_off > cur_off) {
                        gt = true;
                    } else if (prev_off == cur_off) {
                        const oc = unsafe { _.ptr.?[j - 1].order.cmp(_.ptr.?[j].order) };
                        if (oc > 0 || (oc == 0 && unsafe { _.ptr.?[j - 1].seq > _.ptr.?[j].seq })) {
                            gt = true;
                        }
                    }
                    if (!gt) break;
                    unsafe {
                        const tmp = _.ptr.?[j - 1];
                        _.ptr.?[j - 1] = _.ptr.?[j];
                        _.ptr.?[j] = tmp;
                    }
                    j -= 1;
                }
            }
        }
        let text = ByteBuf.withCapacity(javascript.len * 2);
        let at: usize = 0;
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            const offset = @as(usize, unsafe { _.ptr.?[i].offset });
            const capped = if (offset <= javascript.len) offset else javascript.len;
            if (at <= capped) Insertions.appendWithSpacing(*text, javascript[at..capped]);
            Insertions.appendWithSpacing(*text, unsafe { _.ptr.?[i].text.slice() });
            at = capped;
        }
        if (at <= javascript.len) Insertions.appendWithSpacing(*text, javascript[at..javascript.len]);
        return move text;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn outermostOnly(move slots_in: VecBuf<Slot>, regions: []const U32Pair): VecBuf<Slot> {
    let filtered = VecBuf<Slot>{};
    let i: usize = 0;
    while (i < slots_in.len()) : (i += 1) {
        const s = slots_in.get(i).?;
        if (s.end > s.start) filtered.push(s);
    }
    let sl = filtered.sliceMut();
    i = 1;
    while (i < sl.len) : (i += 1) {
        const key = sl[i];
        let j = i;
        while (j > 0 && (sl[j - 1].start > key.start || (sl[j - 1].start == key.start && sl[j - 1].end < key.end))) {
            sl[j] = sl[j - 1];
            j -= 1;
        }
        sl[j] = key;
    }
    let retained = VecBuf<Slot>{};
    let covered: u32 = 0;
    i = 0;
    while (i < filtered.len()) : (i += 1) {
        const s = filtered.get(i).?;
        let in_region = false;
        let r: usize = 0;
        while (r < regions.len) : (r += 1) {
            if (regions[r].a <= s.start && s.end <= regions[r].b) {
                in_region = true;
                break;
            }
        }
        if (s.start >= covered && !in_region) {
            covered = s.end;
            retained.push(s);
        }
    }
    return move retained;
}

pub struct TypedText {
    text: ByteBuf = ByteBuf{},
    dropped_casts: usize = 0,
    has_default_export: bool = false,
    modules_of_untyped_values: BytesList = BytesList{},
    has_source: bool = false,
    source: ByteBuf = ByteBuf{},

    ~init() {
        _.text.~init();
        _.modules_of_untyped_values.~init();
        _.source.~init();
    }
}

pub struct TypedTextResult {
    is_ok: bool = false,
    value: TypedText = TypedText{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.value.~init();
        _.error_val.~init();
    }
}

pub struct Bundle {
    modules: []const ModuleTypes = [],
    emitted_declarations: []const ModuleTypes = [],
    entry_point: ([]const u8)? = null,
}

pub struct EditEntry {
    start: u32 = 0,
    end: u32 = 0,
    replacement: ByteBuf = ByteBuf{},

    ~init() { _.replacement.~init(); }
}

pub struct EditList {
    ptr: ([*]EditEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, start: u32, end: u32, move replacement: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(EditEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(EditEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = EditEntry{ start: start, end: end, replacement: move replacement }; }
        _.len_val += 1;
    }

    fn sortAndDedupByStart(*_) {
        if (_.len_val < 2) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) {
                const a_s = unsafe { _.ptr.?[j - 1].start };
                const b_s = unsafe { _.ptr.?[j].start };
                let gt = a_s > b_s;
                if (a_s == b_s) {
                    const a_e = unsafe { _.ptr.?[j - 1].end };
                    const b_e = unsafe { _.ptr.?[j].end };
                    if (a_e > b_e) {
                        gt = true;
                    } else if (a_e == b_e) {
                        gt = bytesCmp(unsafe { _.ptr.?[j - 1].replacement.slice() }, unsafe { _.ptr.?[j].replacement.slice() }) > 0;
                    }
                }
                if (!gt) break;
                unsafe {
                    const tmp = _.ptr.?[j - 1];
                    _.ptr.?[j - 1] = _.ptr.?[j];
                    _.ptr.?[j] = tmp;
                }
                j -= 1;
            }
        }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.len_val) : (read += 1) {
            if (unsafe { _.ptr.?[read].start != _.ptr.?[write - 1].start }) {
                if (write != read) {
                    unsafe {
                        _.ptr.?[write].~init();
                        _.ptr.?[write] = _.ptr.?[read];
                        _.ptr.?[read].replacement.ptr = null;
                        _.ptr.?[read].replacement.len_val = 0;
                        _.ptr.?[read].replacement.cap_val = 0;
                    }
                }
                write += 1;
            } else {
                unsafe { _.ptr.?[read].~init(); }
            }
        }
        _.len_val = write;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Written {
    present: bool = false,
    syntax: Syntax = Syntax{ file: unsafe { @ptrFromInt(8) }, text: "" },
    types: (*const ModuleTypes!)? = null,
    type_ranges: VecBuf<U32Pair> = VecBuf<U32Pair>{},
    declarations: VecBuf<U32Pair> = VecBuf<U32Pair>{},
    edits: EditList = EditList{},

    fn isUnchecked(): bool {
        if (!_.present) return true;
        return unsafe { _.syntax.file.check_directive == -1 };
    }

    fn text(start: u32, end: u32): ByteBuf {
        let out = ByteBuf{};
        let at = start;
        let lo: usize = 0;
        let hi: usize = _.edits.len();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (unsafe { _.edits.ptr.?[mid].start } < start) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let i = lo;
        while (i < _.edits.len()) : (i += 1) {
            const es = unsafe { _.edits.ptr.?[i].start };
            const ee = unsafe { _.edits.ptr.?[i].end };
            if (ee > end) break;
            if (at <= es && @as(usize, es) <= _.syntax.text.len) {
                out.appendSlice(_.syntax.text[@as(usize, at)..@as(usize, es)]);
            }
            out.appendSlice(unsafe { _.edits.ptr.?[i].replacement.slice() });
            at = ee;
        }
        if (at <= end && @as(usize, end) <= _.syntax.text.len) {
            out.appendSlice(_.syntax.text[@as(usize, at)..@as(usize, end)]);
        }
        return move out;
    }

    fn trimmedText(start: u32, end: u32): ByteBuf {
        const raw = _.text(start, end);
        return ByteBuf.fromSlice(bytesTrimAscii(raw.slice()));
    }

    fn typesOfNamespace(id: StmtId, dropped_modifiers: Flags): ByteBuf? {
        const file = _.syntax.file;
        const st = unsafe { file.stmts.get(@as(usize, id)) } ?? return null;
        if (st.kind != .Module) return null;
        const declared = unsafe { file.modules.get(@as(usize, st.id)) } ?? return null;
        let inside_list = BytesList{};
        const body_ids = unsafe { file.idsSlice(declared.body) };
        let i: usize = 0;
        while (i < body_ids.len) : (i += 1) {
            const inner = body_ids[i];
            if (_.syntax.isTypeOnlyStatement(inner)) {
                inside_list.push(_.statementText(inner, Flags.empty()));
            } else if (sub := _.typesOfNamespace(inner, Flags.empty())) {
                inside_list.push(move sub);
            }
        }
        if (inside_list.isEmpty()) return null;
        const is_exported = unsafe { file.modifiersToFlags(file.stmtModifiers(id)) }.contains(FLAG_EXPORT)
            && !dropped_modifiers.contains(FLAG_EXPORT);
        const name = _.trimmedText(declared.name_pos, _.syntax.tokenEndAt(declared.name_pos));
        const joined = inside_list.join("\n");
        let out = ByteBuf{};
        out.appendSlice(if (is_exported) "export namespace " else "namespace ");
        out.appendSlice(name.slice());
        out.appendSlice(" {\n");
        out.appendSlice(joined.slice());
        out.appendSlice("\n}");
        return move out;
    }

    fn mergedAugmentationText(statement: Stmt): ByteBuf? {
        if (statement.kind != .Module) return null;
        const mt = _.types ?? return null;
        let found_aug = false;
        let i: usize = 0;
        const aug_len = unsafe { mt.augmented_modules.len() };
        while (i < aug_len) : (i += 1) {
            if (unsafe { mt.augmented_modules.ptr.?[i].offset } == statement.start) {
                found_aug = true;
                break;
            }
        }
        if (!found_aug) return null;
        const file = _.syntax.file;
        const declared = unsafe { file.modules.get(@as(usize, statement.id)) } ?? return null;
        const body_ids = unsafe { file.idsSlice(declared.body) };
        let lines = BytesList{};
        const drop_flags = FLAG_EXPORT.unionWith(FLAG_DEFAULT).unionWith(FLAG_AMBIENT);
        i = 0;
        while (i < body_ids.len) : (i += 1) {
            const inner = body_ids[i];
            const inner_st = unsafe { file.stmts.get(@as(usize, inner)) } ?? continue;
            const prefix: []const u8 = if (inner_st.kind == .Interface || inner_st.kind == .TypeAlias) "" else "declare ";
            const body_text = _.statementText(inner, drop_flags);
            lines.push(ByteBuf.concat2(prefix, body_text.slice()));
        }
        return lines.join("\n");
    }

    fn statementText(id: StmtId, dropped_modifiers: Flags): ByteBuf {
        const file = _.syntax.file;
        const statement = unsafe { file.stmts.get(@as(usize, id)) } ?? return ByteBuf{};
        let out = ByteBuf{};
        let at = statement.start;
        const mods = unsafe { file.modifierList(file.stmtModifiers(id)) };
        let i: usize = 0;
        while (i < mods.len) : (i += 1) {
            const m = mods[i];
            if (m.kind == .Keyword && !m.flag_val.isEmpty() && dropped_modifiers.contains(m.flag_val)) {
                const seg = _.text(at, m.pos);
                out.appendSlice(seg.slice());
                at = _.syntax.afterTrivia(_.syntax.tokenEndAt(m.pos));
            }
        }
        const tail = _.text(at, statement.loc.end);
        out.appendSlice(tail.slice());
        return move out;
    }

    ~init() {
        _.type_ranges.~init();
        _.declarations.~init();
        _.edits.~init();
    }
}

fn isReservedWord(word: []const u8): bool {
    const words = [
        "any", "bigint", "boolean", "break", "case", "catch", "class", "const", "continue", "debugger",
        "default", "delete", "do", "else", "enum", "export", "extends", "false", "finally", "for",
        "function", "if", "import", "in", "instanceof", "never", "new", "null", "number", "object",
        "return", "string", "super", "switch", "symbol", "this", "throw", "true", "try", "typeof",
        "undefined", "unknown", "var", "void", "while", "with", "yield", "let", "static", "await",
        "intrinsic", "infer", "keyof", "readonly", "unique", "asserts", "abstract",
    ];
    let i: usize = 0;
    while (i < words.len) : (i += 1) {
        if (bytesEql(word, words[i])) return true;
    }
    return false;
}

fn fillReservedWords(taken: *BytesList) {
    const words = [
        "any", "bigint", "boolean", "break", "case", "catch", "class", "const", "continue", "debugger",
        "default", "delete", "do", "else", "enum", "export", "extends", "false", "finally", "for",
        "function", "if", "import", "in", "instanceof", "never", "new", "null", "number", "object",
        "return", "string", "super", "switch", "symbol", "this", "throw", "true", "try", "typeof",
        "undefined", "unknown", "var", "void", "while", "with", "yield", "let", "static", "await",
        "intrinsic", "infer", "keyof", "readonly", "unique", "asserts", "abstract",
    ];
    let i: usize = 0;
    while (i < words.len) : (i += 1) {
        * = taken.insertUnique(words[i]);
    }
}

// ============================================================================
// 7. Linking & Declaration Hoisting (Linked / link)
// ============================================================================

pub struct UsizeU32Pair {
    index: usize = 0,
    id: u32 = 0,
}

pub struct U32PairBytesEntry {
    a: u32 = 0,
    b: u32 = 0,
    bytes: ByteBuf = ByteBuf{},

    ~init() { _.bytes.~init(); }
}

pub struct U32PairBytesMap {
    ptr: ([*]U32PairBytesEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn get(a: u32, b: u32): ([]const u8)? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (unsafe { _.ptr.?[i].a == a && _.ptr.?[i].b == b }) {
                return unsafe { _.ptr.?[i].bytes.slice() };
            }
        }
        return null;
    }

    fn containsKey(a: u32, b: u32): bool {
        return _.get(a, b) != null;
    }

    fn insert(*_, a: u32, b: u32, move bytes: ByteBuf) {
        let owned = move bytes;
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (unsafe { _.ptr.?[i].a == a && _.ptr.?[i].b == b }) {
                unsafe {
                    _.ptr.?[i].bytes.~init();
                    _.ptr.?[i].bytes = owned.take();
                }
                return;
            }
        }
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(U32PairBytesEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(U32PairBytesEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = U32PairBytesEntry{ a: a, b: b, bytes: move owned }; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct BytesMapEntry {
    key: ByteBuf = ByteBuf{},
    val: ByteBuf = ByteBuf{},

    ~init() {
        _.key.~init();
        _.val.~init();
    }
}

pub struct BytesMap {
    ptr: ([*]BytesMapEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (bytesEql(unsafe { _.ptr.?[i].key.slice() }, key)) {
                return unsafe { _.ptr.?[i].val.slice() };
            }
        }
        return null;
    }

    fn insert(*_, key: []const u8, val: []const u8) {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (bytesEql(unsafe { _.ptr.?[i].key.slice() }, key)) {
                unsafe {
                    _.ptr.?[i].val.~init();
                    _.ptr.?[i].val = ByteBuf.fromSlice(val);
                }
                return;
            }
        }
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(BytesMapEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(BytesMapEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = BytesMapEntry{
                key: ByteBuf.fromSlice(key),
                val: ByteBuf.fromSlice(val),
            };
        }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct PlaceEntry {
    index: usize = 0,
    name: ByteBuf = ByteBuf{},

    ~init() { _.name.~init(); }
}

pub struct PlaceList {
    ptr: ([*]PlaceEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn contains(index: usize, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (unsafe { _.ptr.?[i].index == index } && bytesEql(unsafe { _.ptr.?[i].name.slice() }, name)) {
                return true;
            }
        }
        return false;
    }

    fn push(*_, index: usize, move name: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(PlaceEntry, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(PlaceEntry, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = PlaceEntry{ index: index, name: move name }; }
        _.len_val += 1;
    }

    fn insertUnique(*_, index: usize, name: []const u8): bool {
        if (_.contains(index, name)) return false;
        _.push(index, ByteBuf.fromSlice(name));
        return true;
    }

    fn pop(*_): PlaceEntry? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { move _.ptr.?[_.len_val] };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct AmbientValueItem {
    index: usize = 0,
    pieces: PieceList = PieceList{},

    ~init() { _.pieces.~init(); }
}

pub struct AmbientValueList {
    ptr: ([*]AmbientValueItem!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, index: usize, move pieces: PieceList) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(AmbientValueItem, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(AmbientValueItem, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = AmbientValueItem{ index: index, pieces: move pieces }; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Linked {
    hoisted: ByteBuf = ByteBuf{},
    ambient_enums: VecBuf<UsizeU32Pair> = VecBuf<UsizeU32Pair>{},
    ambient_signatures: VecBuf<UsizeU32Pair> = VecBuf<UsizeU32Pair>{},
    replaced_statements: VecBuf<UsizeU32Pair> = VecBuf<UsizeU32Pair>{},
    modules_of_untyped_values: BytesList = BytesList{},
    emitted_enums: U32PairBytesMap = U32PairBytesMap{},
    enum_names: U32PairBytesMap = U32PairBytesMap{},

    fn hasAmbientEnum(index: usize, stmt_id: u32): bool {
        return usizeU32Contains(_.ambient_enums.slice(), index, stmt_id);
    }

    fn hasAmbientSignature(index: usize, stmt_id: u32): bool {
        return usizeU32Contains(_.ambient_signatures.slice(), index, stmt_id);
    }

    fn hasReplacedStatement(index: usize, stmt_id: u32): bool {
        return usizeU32Contains(_.replaced_statements.slice(), index, stmt_id);
    }

    ~init() {
        _.hoisted.~init();
        _.ambient_enums.~init();
        _.ambient_signatures.~init();
        _.replaced_statements.~init();
        _.modules_of_untyped_values.~init();
        _.emitted_enums.~init();
        _.enum_names.~init();
    }
}

fn usizeU32Contains(items: []const UsizeU32Pair, index: usize, id: u32): bool {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (items[i].index == index && items[i].id == id) return true;
    }
    return false;
}

fn usizeU32InsertUnique(vec: *VecBuf<UsizeU32Pair>, index: usize, id: u32) {
    if (!usizeU32Contains(vec.slice(), index, id)) {
        vec.push(UsizeU32Pair{ index: index, id: id });
    }
}

fn findPathIndex(paths: []const []const u8, needle: []const u8): usize? {
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        if (bytesEql(paths[i], needle)) return i;
    }
    return null;
}

fn generatedLookup(entries: []const U32Triple, source: u32, original: u32): u32? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].b == source && entries[i].c == original) return entries[i].a;
    }
    return null;
}

fn nameInOutput(
    module: usize,
    found: *const Declared!,
    generated: []const U32Triple,
    output: Syntax,
): ([]const u8)? {
    const bindings = unsafe { found.bindings.slice() };
    let i: usize = 0;
    while (i < bindings.len) : (i += 1) {
        if (offset := generatedLookup(generated, @as(u32, @intCast(module)), bindings[i])) {
            return output.word(offset);
        }
    }
    return null;
}

fn uniqueName(name: []const u8, taken: *BytesList): ByteBuf {
    let candidate = ByteBuf.fromSlice(name);
    let number: usize = 1;
    while (!taken.insertUnique(candidate.slice())) {
        number += 1;
        candidate.clear();
        candidate.appendSlice(name);
        candidate.appendUsize(number);
    }
    return move candidate;
}

fn isRemovedWithoutWrittenType(
    index: usize,
    name: []const u8,
    mapped: usize,
    declared_ptr: [*]DeclaredMap!,
    written: []const Written,
    generated: []const U32Triple,
    output: Syntax,
): bool {
    if (!written[index].present) return false;
    const d_idx = unsafe { declared_ptr[index].findIndex(name) } ?? return false;
    const found_ptr: *const Declared! = unsafe { &declared_ptr[index].ptr.?[d_idx] };
    if (unsafe { found_ptr.import_origin.present } || unsafe { found_ptr.enum_statement != null }) return false;
    const binding = unsafe { found_ptr.bindings.get(0) } ?? return false;
    if (index < mapped && nameInOutput(index, found_ptr, generated, output) != null) return false;
    const sigs = written[index].syntax.overloadSignatures(unsafe { found_ptr.* });
    if (!sigs.isEmpty()) return false;
    if (written[index].syntax.ambientVariable(binding, "", written[index].types) != null) return false;
    if (written[index].syntax.ambientFunction(binding, "") != null) return false;
    return true;
}

fn declaringPlace(
    index: usize,
    name: []const u8,
    mapped: usize,
    emitted: []const UsizePair,
    emitted_from: []const UsizePair,
    declared_ptr: [*]DeclaredMap!,
    written: []const Written,
    generated: []const U32Triple,
    output: Syntax,
): usize {
    let i: usize = 0;
    while (i < emitted.len) : (i += 1) {
        if (emitted[i].a == index) {
            const decls_idx = emitted[i].b;
            if (unsafe { declared_ptr[decls_idx].containsKey(name) }
                && isRemovedWithoutWrittenType(index, name, mapped, declared_ptr, written, generated, output))
            {
                return decls_idx;
            }
            break;
        }
    }
    i = 0;
    while (i < emitted_from.len) : (i += 1) {
        if (emitted_from[i].a == index) {
            const src_idx = emitted_from[i].b;
            if (unsafe { declared_ptr[src_idx].containsKey(name) }
                && !isRemovedWithoutWrittenType(src_idx, name, mapped, declared_ptr, written, generated, output))
            {
                return src_idx;
            }
            break;
        }
    }
    return index;
}

fn link(
    written: []Written,
    paths: []const []const u8,
    mapped: usize,
    output: Syntax,
    mappings: *const Mappings!,
    bundle: Bundle,
): Linked {
    const mod_count = written.len;
    let declared_ptr: ([*]DeclaredMap!)? = null;
    let nested_ptr: ([*]BytesList!)? = null;
    let names_ptr: ([*]BytesMap!)? = null;
    let values_ptr: ([*]BytesMap!)? = null;
    let all_edits_ptr: ([*]EditList!)? = null;
    if (mod_count > 0) {
        unsafe {
            let d_mem = std.heap.page_allocator.alloc(DeclaredMap, mod_count) catch @panic("OOM");
            let n_mem = std.heap.page_allocator.alloc(BytesList, mod_count) catch @panic("OOM");
            let nm_mem = std.heap.page_allocator.alloc(BytesMap, mod_count) catch @panic("OOM");
            let vl_mem = std.heap.page_allocator.alloc(BytesMap, mod_count) catch @panic("OOM");
            let ed_mem = std.heap.page_allocator.alloc(EditList, mod_count) catch @panic("OOM");
            let i: usize = 0;
            while (i < mod_count) : (i += 1) {
                d_mem[i] = if (written[i].present) written[i].syntax.topLevelDeclarations() else DeclaredMap{};
                n_mem[i] = if (written[i].present) written[i].syntax.nestedNames() else BytesList{};
                nm_mem[i] = BytesMap{};
                vl_mem[i] = BytesMap{};
                ed_mem[i] = EditList{};
            }
            declared_ptr = d_mem.ptr;
            nested_ptr = n_mem.ptr;
            names_ptr = nm_mem.ptr;
            values_ptr = vl_mem.ptr;
            all_edits_ptr = ed_mem.ptr;
        }
    }
    defer {
        if (p := declared_ptr) {
            let i: usize = 0;
            while (i < mod_count) : (i += 1) { unsafe { p[i].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..mod_count]); }
        }
        if (p := nested_ptr) {
            let i: usize = 0;
            while (i < mod_count) : (i += 1) { unsafe { p[i].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..mod_count]); }
        }
        if (p := names_ptr) {
            let i: usize = 0;
            while (i < mod_count) : (i += 1) { unsafe { p[i].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..mod_count]); }
        }
        if (p := values_ptr) {
            let i: usize = 0;
            while (i < mod_count) : (i += 1) { unsafe { p[i].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..mod_count]); }
        }
        if (p := all_edits_ptr) {
            let i: usize = 0;
            while (i < mod_count) : (i += 1) { unsafe { p[i].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..mod_count]); }
        }
    }

    const gen_entries = unsafe { mappings.entries.slice() };
    let taken = BytesList{};
    fillReservedWords(*taken);
    const out_vals = output.valueNames();
    let i: usize = 0;
    while (i < out_vals.len()) : (i += 1) * = taken.insertUnique(output.word(out_vals.get(i).?));
    const out_used = output.usedNames();
    i = 0;
    while (i < out_used.len()) : (i += 1) * = taken.insertUnique(output.word(out_used.get(i).?));
    const out_imps = output.importedNames();
    i = 0;
    while (i < out_imps.len()) : (i += 1) * = taken.insertUnique(output.word(out_imps.get(i).?));

    i = 0;
    while (i < mod_count) : (i += 1) {
        if (!written[i].present) continue;
        if (mt := written[i].types) {
            const ref_len = unsafe { mt.references.len() };
            const file_names = unsafe { written[i].syntax.file.names.slice() };
            let n: usize = 0;
            while (n < file_names.len) : (n += 1) {
                if (file_names[n].isQualified()) continue;
                const pos = file_names[n].pos();
                let is_resolved = false;
                let r: usize = 0;
                while (r < ref_len) : (r += 1) {
                    if (unsafe { mt.references.ptr.?[r].offset } == pos) {
                        is_resolved = true;
                        break;
                    }
                }
                if (!is_resolved) * = taken.insertUnique(written[i].syntax.word(pos));
            }
        }
        if (np := nested_ptr) {
            let k: usize = 0;
            const nlen = unsafe { np[i].len() };
            while (k < nlen) : (k += 1) {
                * = taken.insertUnique(unsafe { np[i].at(k) });
            }
        }
    }

    let emitted = VecBuf<UsizePair>{};
    let emitted_from = VecBuf<UsizePair>{};
    i = 0;
    while (i < paths.len) : (i += 1) {
        if (ep := emittedDeclarationsPath(paths[i])) {
            if (d_idx := findPathIndex(paths, ep.slice())) {
                emitted.push(UsizePair{ a: i, b: d_idx });
                emitted_from.push(UsizePair{ a: d_idx, b: i });
            }
        }
    }

    let wanted = PlaceList{};
    let queue = PlaceList{};
    i = 0;
    const mapped_limit = if (mapped < mod_count) mapped else mod_count;
    while (i < mapped_limit) : (i += 1) {
        if (!written[i].present) continue;
        if (mt := written[i].types) {
            const ref_len = unsafe { mt.references.len() };
            let r: usize = 0;
            while (r < ref_len) : (r += 1) {
                const tk = unsafe { mt.references.ptr.?[r].target.kind };
                if (tk == .Declaration) {
                    const tp = unsafe { mt.references.ptr.?[r].target.path.slice() };
                    const tn = unsafe { mt.references.ptr.?[r].target.name.slice() };
                    if (p_idx := findPathIndex(paths, tp)) {
                        const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                        queue.push(dp, ByteBuf.fromSlice(tn));
                    }
                }
            }
        }
    }

    let entry_types: (*const ModuleTypes!)? = null;
    if (ep := bundle.entry_point) {
        if (e_idx := findPathIndex(paths, ep)) {
            if (written[e_idx].present) entry_types = written[e_idx].types;
        }
    }
    let exported_twice = BytesList{};
    if (et := entry_types) {
        const exp_len = unsafe { et.exports.len() };
        let e: usize = 0;
        while (e < exp_len) : (e += 1) {
            const tk = unsafe { et.exports.ptr.?[e].target.kind };
            if (tk == .Declaration) {
                const tp = unsafe { et.exports.ptr.?[e].target.path.slice() };
                const tn = unsafe { et.exports.ptr.?[e].target.name.slice() };
                if (p_idx := findPathIndex(paths, tp)) {
                    const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                    queue.push(dp, ByteBuf.fromSlice(tn));
                }
            }
            if (e + 1 < exp_len) {
                const n0 = unsafe { et.exports.ptr.?[e].name.slice() };
                const n1 = unsafe { et.exports.ptr.?[e + 1].name.slice() };
                if (bytesEql(n0, n1)) {
                    * = exported_twice.insertUnique(n0);
                    * = taken.insertUnique(n0);
                }
            }
        }
    }

    let augmentations = VecBuf<UsizeU32Pair>{};
    i = mapped_limit;
    while (i < mod_count) : (i += 1) {
        if (!written[i].present) continue;
        if (mt := written[i].types) {
            const file = written[i].syntax.file;
            const body_ids = unsafe { file.idsSlice(file.body) };
            let b: usize = 0;
            while (b < body_ids.len) : (b += 1) {
                const sid = body_ids[b];
                const st = unsafe { file.stmts.get(@as(usize, sid)) } ?? continue;
                if (st.kind != .Module) continue;
                const md = unsafe { file.modules.get(@as(usize, st.id)) } ?? continue;
                if (md.name_kind == .Ident) continue;
                augmentations.push(UsizeU32Pair{ index: i, id: sid });
                const ref_len = unsafe { mt.references.len() };
                let r: usize = 0;
                while (r < ref_len) : (r += 1) {
                    const roff = unsafe { mt.references.ptr.?[r].offset };
                    if (st.start <= roff && roff < st.loc.end) {
                        if (unsafe { mt.references.ptr.?[r].target.kind } == .Declaration) {
                            const tp = unsafe { mt.references.ptr.?[r].target.path.slice() };
                            const tn = unsafe { mt.references.ptr.?[r].target.name.slice() };
                            if (p_idx := findPathIndex(paths, tp)) {
                                const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                                queue.push(dp, ByteBuf.fromSlice(tn));
                            }
                        }
                    }
                }
            }
        }
    }

    while (place := queue.pop()) {
        if (!wanted.insertUnique(place.index, place.name.slice())) continue;
        const idx = place.index;
        if (idx >= mod_count || !written[idx].present || idx < mapped) continue;
        const mt = written[idx].types ?? continue;
        const d_idx = unsafe { declared_ptr.?[idx].findIndex(place.name.slice()) } ?? continue;
        const found_ptr: *const Declared! = unsafe { &declared_ptr.?[idx].ptr.?[d_idx] };
        let spans = VecBuf<U32Pair>{};
        const stmts = unsafe { found_ptr.statements.slice() };
        let s: usize = 0;
        while (s < stmts.len) : (s += 1) {
            if (st := unsafe { written[idx].syntax.file.stmts.get(@as(usize, stmts[s])) }) {
                spans.push(U32Pair{ a: st.start, b: st.loc.end });
            }
        }
        if (es := unsafe { found_ptr.enum_statement }) {
            if (st := unsafe { written[idx].syntax.file.stmts.get(@as(usize, es)) }) {
                spans.push(U32Pair{ a: st.start, b: st.loc.end });
            }
        }
        if (binding := unsafe { found_ptr.bindings.get(0) }) {
            let amb = written[idx].syntax.ambientVariable(binding, "", written[idx].types);
            if (amb == null) amb = written[idx].syntax.ambientFunction(binding, "");
            if (pieces := amb) {
                let p: usize = 0;
                while (p < pieces.len()) : (p += 1) {
                    if (unsafe { pieces.ptr.?[p].kind } == .Source) {
                        spans.push(U32Pair{ a: unsafe { pieces.ptr.?[p].start }, b: unsafe { pieces.ptr.?[p].end } });
                    }
                }
            }
        }
        const ref_len = unsafe { mt.references.len() };
        s = 0;
        while (s < spans.len()) : (s += 1) {
            const sp = spans.get(s).?;
            let r: usize = 0;
            while (r < ref_len) : (r += 1) {
                const roff = unsafe { mt.references.ptr.?[r].offset };
                if (sp.a <= roff && roff < sp.b) {
                    if (unsafe { mt.references.ptr.?[r].target.kind } == .Declaration) {
                        const tp = unsafe { mt.references.ptr.?[r].target.path.slice() };
                        const tn = unsafe { mt.references.ptr.?[r].target.name.slice() };
                        if (p_idx := findPathIndex(paths, tp)) {
                            const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                            queue.push(dp, ByteBuf.fromSlice(tn));
                        }
                    }
                }
            }
        }
    }

    let declared_in_output = BytesList{};
    const top_out = output.topLevelValueNames();
    i = 0;
    while (i < top_out.len()) : (i += 1) * = declared_in_output.insertUnique(output.word(top_out.get(i).?));

    let imports_map = BytesMap{};
    let linked = Linked{};
    let ambient_values = AmbientValueList{};

    i = 0;
    while (i < mod_count) : (i += 1) {
        if (!written[i].present) continue;
        const d_count = unsafe { declared_ptr.?[i].len() };
        let order_indices = VecBuf<usize>{};
        let d: usize = 0;
        while (d < d_count) : (d += 1) order_indices.push(d);
        // Sort declaration indices by firstSortPos
        if (order_indices.len() >= 2) {
            let ord = order_indices.sliceMut();
            let a: usize = 1;
            while (a < ord.len) : (a += 1) {
                const key_idx = ord[a];
                const key_pos = unsafe { declared_ptr.?[i].ptr.?[key_idx].firstSortPos() };
                let j = a;
                while (j > 0 && unsafe { declared_ptr.?[i].ptr.?[ord[j - 1]].firstSortPos() } > key_pos) {
                    ord[j] = ord[j - 1];
                    j -= 1;
                }
                ord[j] = key_idx;
            }
        }

        d = 0;
        while (d < order_indices.len()) : (d += 1) {
            const d_idx = order_indices.get(d).?;
            const found_ptr: *const Declared! = unsafe { &declared_ptr.?[i].ptr.?[d_idx] };
            const name = unsafe { found_ptr.name };
            if (declaringPlace(i, name, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output) != i) {
                const stmts = unsafe { found_ptr.statements.slice() };
                let s: usize = 0;
                while (s < stmts.len) : (s += 1) {
                    usizeU32InsertUnique(*linked.replaced_statements, i, stmts[s]);
                }
                continue;
            }
            const is_wanted = wanted.contains(i, name);
            if (i < mapped) {
                if (in_output := nameInOutput(i, found_ptr, gen_entries, output)) {
                    unsafe { values_ptr.?[i].insert(name, in_output); }
                    if (enum_stmt := unsafe { found_ptr.enum_statement }) {
                        usizeU32InsertUnique(*linked.ambient_enums, i, enum_stmt);
                        const ambient = uniqueName(name, *taken);
                        const bindings = unsafe { found_ptr.bindings.slice() };
                        let b: usize = 0;
                        while (b < bindings.len) : (b += 1) {
                            linked.emitted_enums.insert(@as(u32, @intCast(i)), bindings[b], ambient.clone());
                        }
                        let members_out = BytesList{};
                        const file = written[i].syntax.file;
                        const fn_names = unsafe { found_ptr.names.slice() };
                        const enums = unsafe { file.enums.slice() };
                        let ni: usize = 0;
                        while (ni < fn_names.len) : (ni += 1) {
                            const at = fn_names[ni];
                            let ei: usize = 0;
                            while (ei < enums.len) : (ei += 1) {
                                if (enums[ei].name_pos != at) continue;
                                let mi: u32 = 0;
                                while (mi < enums[ei].members.len_val) : (mi += 1) {
                                    const mem = unsafe { file.enum_members.get(@as(usize, enums[ei].members.start + mi)) } ?? continue;
                                    if (mem.name_kind != .Identifier || mem.name == 0) continue;
                                    const mw = written[i].syntax.word(mem.pos);
                                    if (isReservedWord(mw)) continue;
                                    let entry = ByteBuf{};
                                    entry.appendSlice("export type ");
                                    entry.appendSlice(mw);
                                    entry.appendSlice(" = ");
                                    entry.appendSlice(ambient.slice());
                                    entry.push('.');
                                    entry.appendSlice(mw);
                                    entry.push(';');
                                    members_out.push(move entry);
                                }
                            }
                        }
                        let is_exported_in_place = false;
                        const out_stmts = unsafe { output.file.stmts.slice() };
                        let os: usize = 0;
                        while (os < out_stmts.len) : (os += 1) {
                            if (out_stmts[os].kind != .Var) continue;
                            if (!unsafe { output.file.modifiersToFlags(output.file.stmtModifiers(@as(StmtId, @intCast(os)))) }.contains(FLAG_EXPORT)) continue;
                            let v: u32 = 0;
                            while (v < out_stmts[os].span.len_val) : (v += 1) {
                                if (vd := unsafe { output.file.var_decls.get(@as(usize, out_stmts[os].span.start + v)) }) {
                                    if (pat := unsafe { output.file.pats.get(@as(usize, vd.pat)) }) {
                                        if (bytesEql(output.word(pat.pos), in_output)) {
                                            is_exported_in_place = true;
                                            break;
                                        }
                                    }
                                }
                            }
                            if (is_exported_in_place) break;
                        }
                        const export_kw: []const u8 = if (is_exported_in_place) "export " else "";
                        const joined_members = members_out.join(" ");
                        linked.hoisted.appendSlice(export_kw);
                        linked.hoisted.appendSlice("type ");
                        linked.hoisted.appendSlice(in_output);
                        linked.hoisted.appendSlice(" = ");
                        linked.hoisted.appendSlice(ambient.slice());
                        linked.hoisted.appendSlice(";\n");
                        linked.hoisted.appendSlice(export_kw);
                        linked.hoisted.appendSlice("declare namespace ");
                        linked.hoisted.appendSlice(in_output);
                        linked.hoisted.appendSlice(" { ");
                        linked.hoisted.appendSlice(joined_members.slice());
                        linked.hoisted.appendSlice(" }\n");
                        unsafe { names_ptr.?[i].insert(name, ambient.slice()); }
                        continue;
                    } else {
                        unsafe { names_ptr.?[i].insert(name, in_output); }
                        continue;
                    }
                }
            }
            if (unsafe { found_ptr.is_default_expression } || (!is_wanted && (i >= mapped || unsafe { found_ptr.statements.isEmpty() }))) {
                continue;
            }
            if (unsafe { found_ptr.import_origin.present }) {
                const imp_stmt_id = unsafe { found_ptr.import_origin.stmt };
                const imp_as = unsafe { found_ptr.import_origin.imported_as };
                const file = written[i].syntax.file;
                const st = unsafe { file.stmts.get(@as(usize, imp_stmt_id)) } ?? continue;
                if (st.kind != .Import) continue;
                const imp = unsafe { file.imports.get(@as(usize, st.id)) } ?? continue;
                const cs = @as(usize, imp.clause_end);
                const ce = @as(usize, st.loc.end);
                if (cs > ce || ce > written[i].syntax.text.len) continue;
                const tail = bytesTrimAscii(written[i].syntax.text[cs..ce]);
                let is_relative = false;
                if (q := indexOfAny(tail, "\"'")) {
                    if (q + 1 < tail.len && (tail[q + 1] == '.' || tail[q + 1] == '/')) is_relative = true;
                }
                if (is_relative && unsafe { found_ptr.statements.isEmpty() }) continue;
                if (is_relative) {
                    const u = uniqueName(name, *taken);
                    unsafe { names_ptr.?[i].insert(name, u.slice()); }
                    continue;
                }
                let imported: []const u8 = "default";
                switch (imp_as.kind) {
                    .Default => imported = "default",
                    .Namespace => imported = "*",
                    .Named => {
                        if (sp := unsafe { file.import_specs.get(@as(usize, imp_as.spec)) }) {
                            imported = written[i].syntax.word(sp.imported_pos);
                        }
                    },
                }
                const key = ByteBuf.concat3(imported, " ", tail);
                if (known := imports_map.get(key.slice())) {
                    unsafe { names_ptr.?[i].insert(name, known); }
                    continue;
                }
                const local = uniqueName(name, *taken);
                linked.hoisted.appendSlice("import type ");
                switch (imp_as.kind) {
                    .Default => linked.hoisted.appendSlice(local.slice()),
                    .Namespace => {
                        linked.hoisted.appendSlice("* as ");
                        linked.hoisted.appendSlice(local.slice());
                    },
                    .Named => {
                        linked.hoisted.appendSlice("{ ");
                        linked.hoisted.appendSlice(imported);
                        if (!bytesEql(imported, local.slice())) {
                            linked.hoisted.appendSlice(" as ");
                            linked.hoisted.appendSlice(local.slice());
                        }
                        linked.hoisted.appendSlice(" }");
                    },
                }
                linked.hoisted.push(' ');
                linked.hoisted.appendSlice(tail);
                if (!bytesEndsWith(tail, ";")) linked.hoisted.push(';');
                linked.hoisted.push('\n');
                imports_map.insert(key.slice(), local.slice());
                unsafe { names_ptr.?[i].insert(name, local.slice()); }
                continue;
            }
            let is_emitted_from_mod = false;
            let ef: usize = 0;
            while (ef < emitted_from.len()) : (ef += 1) {
                if (emitted_from.get(ef).?.a == i) {
                    is_emitted_from_mod = true;
                    break;
                }
            }
            if (unsafe { found_ptr.is_ambient_value }
                && unsafe { found_ptr.bindings.isEmpty() }
                && !is_emitted_from_mod
                && !declared_in_output.contains(name))
            {
                * = taken.insertUnique(name);
                unsafe { names_ptr.?[i].insert(name, name); }
                continue;
            }
            const local = uniqueName(name, *taken);
            if (enum_stmt := unsafe { found_ptr.enum_statement }) {
                usizeU32InsertUnique(*linked.ambient_enums, i, enum_stmt);
            } else {
                const sigs = written[i].syntax.overloadSignatures(unsafe { found_ptr.* });
                if (!sigs.isEmpty()) {
                    let s: usize = 0;
                    while (s < sigs.len()) : (s += 1) {
                        usizeU32InsertUnique(*linked.ambient_signatures, i, sigs.get(s).?);
                    }
                } else {
                    let amb_pieces: PieceList? = null;
                    if (binding := unsafe { found_ptr.bindings.get(0) }) {
                        amb_pieces = written[i].syntax.ambientVariable(binding, local.slice(), written[i].types);
                        if (amb_pieces == null) amb_pieces = written[i].syntax.ambientFunction(binding, local.slice());
                    }
                    if (pieces := amb_pieces) {
                        ambient_values.push(i, move pieces);
                    } else if (!unsafe { found_ptr.bindings.isEmpty() }) {
                        linked.modules_of_untyped_values.pushSlice(paths[i]);
                        let params_buf = ByteBuf{};
                        const tp_count = unsafe { found_ptr.type_parameters };
                        if (tp_count > 0) {
                            params_buf.push('<');
                            let p: usize = 0;
                            while (p < tp_count) : (p += 1) {
                                if (p > 0) params_buf.appendSlice(", ");
                                params_buf.push('T');
                                params_buf.appendUsize(p);
                                params_buf.appendSlice(" = any");
                            }
                            params_buf.push('>');
                        }
                        if (unsafe { found_ptr.is_function }) {
                            linked.hoisted.appendSlice("declare function ");
                            linked.hoisted.appendSlice(local.slice());
                            linked.hoisted.appendSlice(params_buf.slice());
                            linked.hoisted.appendSlice("(...parameters: any[]): any;\n");
                        } else {
                            linked.hoisted.appendSlice("declare const ");
                            linked.hoisted.appendSlice(local.slice());
                            linked.hoisted.appendSlice(": any;\n");
                            if (unsafe { found_ptr.statements.isEmpty() }) {
                                linked.hoisted.appendSlice("type ");
                                linked.hoisted.appendSlice(local.slice());
                                linked.hoisted.appendSlice(params_buf.slice());
                                linked.hoisted.appendSlice(" = any;\n");
                            }
                        }
                    }
                }
            }
            unsafe { names_ptr.?[i].insert(name, local.slice()); }
        }
    }

    // Match namespace objects (3 passes for nested re-exports)
    let namespace_objects = BytesMap{};
    const objects = output.namespaceObjects();
    let matched_objects = BytesList{};
    let pass: usize = 0;
    while (pass < 3) : (pass += 1) {
        let oi: usize = 0;
        while (oi < objects.len()) : (oi += 1) {
            const obj_ptr: *const NamespaceObject! = unsafe { &objects.ptr.?[oi] };
            const obj_name = unsafe { obj_ptr.name };
            if (matched_objects.contains(obj_name)) continue;
            const obj_members = unsafe { obj_ptr.members.slice() };
            if (obj_members.len == 0) continue;

            let best_types: (*const ModuleTypes!)? = null;
            let best_len: usize = 0xFFFF_FFFF;
            let wi: usize = 0;
            while (wi < mod_count) : (wi += 1) {
                if (!written[wi].present) continue;
                const mt = written[wi].types ?? continue;
                const exp_len = unsafe { mt.exports.len() };
                let all_match = true;
                let mi: usize = 0;
                while (mi < obj_members.len) : (mi += 1) {
                    const m_name = obj_members[mi].first;
                    const m_local = obj_members[mi].second;
                    let found_val: ([]const u8)? = null;
                    let ei: usize = 0;
                    while (ei < exp_len) : (ei += 1) {
                        if (bytesEql(unsafe { mt.exports.ptr.?[ei].name.slice() }, m_name)) {
                            const tk = unsafe { mt.exports.ptr.?[ei].target.kind };
                            if (tk == .Declaration) {
                                const tp = unsafe { mt.exports.ptr.?[ei].target.path.slice() };
                                const tn = unsafe { mt.exports.ptr.?[ei].target.name.slice() };
                                if (p_idx := findPathIndex(paths, tp)) {
                                    found_val = unsafe { values_ptr.?[p_idx].get(tn) };
                                }
                            } else {
                                const tp = unsafe { mt.exports.ptr.?[ei].target.path.slice() };
                                found_val = namespace_objects.get(tp);
                            }
                            break;
                        }
                    }
                    if (fv := found_val) {
                        if (!bytesEql(fv, m_local)) {
                            all_match = false;
                            break;
                        }
                    } else {
                        all_match = false;
                        break;
                    }
                }
                if (all_match && exp_len < best_len) {
                    best_len = exp_len;
                    best_types = mt;
                }
            }
            const mt = best_types ?? continue;
            namespace_objects.insert(unsafe { mt.path.slice() }, obj_name);
            * = matched_objects.insertUnique(obj_name);

            let only_types = BytesList{};
            const exp_len = unsafe { mt.exports.len() };
            let ei: usize = 0;
            while (ei < exp_len) : (ei += 1) {
                const ename = unsafe { mt.exports.ptr.?[ei].name.slice() };
                let is_val_member = false;
                let mi: usize = 0;
                while (mi < obj_members.len) : (mi += 1) {
                    if (bytesEql(obj_members[mi].first, ename)) {
                        is_val_member = true;
                        break;
                    }
                }
                if (is_val_member) continue;
                if (unsafe { mt.exports.ptr.?[ei].target.kind } != .Declaration) continue;
                const tp = unsafe { mt.exports.ptr.?[ei].target.path.slice() };
                const tn = unsafe { mt.exports.ptr.?[ei].target.name.slice() };
                const p_idx = findPathIndex(paths, tp) ?? continue;
                const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                const d_idx = unsafe { declared_ptr.?[dp].findIndex(tn) } ?? continue;
                const is_only_type = unsafe { declared_ptr.?[dp].ptr.?[d_idx].bindings.isEmpty() && !declared_ptr.?[dp].ptr.?[d_idx].is_ambient_value };
                if (!is_only_type) continue;
                if (local := unsafe { names_ptr.?[dp].get(tn) }) {
                    if (bytesEql(local, ename)) {
                        only_types.pushSlice(local);
                    } else {
                        only_types.push(ByteBuf.concat3(local, " as ", ename));
                    }
                }
            }
            if (!only_types.isEmpty()) {
                const joined = only_types.join(", ");
                linked.hoisted.appendSlice("declare namespace ");
                linked.hoisted.appendSlice(obj_name);
                linked.hoisted.appendSlice(" { export type { ");
                linked.hoisted.appendSlice(joined.slice());
                linked.hoisted.appendSlice(" }; }\n");
            }
        }
    }

    const outer_scope = uniqueName("outer", *taken);
    let shadowed = BytesList{};
    let namespace_pairs = BytesMap{};
    let oi: usize = 0;
    while (oi < objects.len()) : (oi += 1) {
        const oname = unsafe { objects.ptr.?[oi].name };
        const twin = uniqueName(oname, *taken);
        namespace_pairs.insert(oname, twin.slice());
    }
    let pending_pairs = BytesList{};

    // Build per-module edits
    i = 0;
    while (i < mod_count) : (i += 1) {
        if (!written[i].present) continue;
        const mt = written[i].types ?? continue;
        const syntax = written[i].syntax;
        const file = syntax.file;
        const ref_len = unsafe { mt.references.len() };
        const edits_ptr: *EditList! = unsafe { &all_edits_ptr.?[i] };

        let start_of_import_type = VecBuf<U32Pair>{};
        const file_names = unsafe { file.names.slice() };
        const file_types = unsafe { file.types.slice() };
        let ti: usize = 0;
        while (ti < file_types.len) : (ti += 1) {
            const tn = file_types[ti];
            if (tn.kind == .ImportType && !tn.is_typeof && !tn.name_span.isEmpty()) {
                const idx = @as(usize, tn.name_span.start);
                if (idx < file_names.len) {
                    start_of_import_type.push(U32Pair{ a: file_names[idx].pos(), b: tn.pos });
                }
            }
        }

        let number: usize = 0;
        while (number < file_names.len) : (number += 1) {
            const nm = file_names[number];
            const at = nm.pos();
            const end = syntax.tokenEndAt(at);
            let import_type: u32? = null;
            let si: usize = 0;
            while (si < start_of_import_type.len()) : (si += 1) {
                const pair = start_of_import_type.get(si).?;
                if (pair.a == at) {
                    import_type = pair.b;
                    break;
                }
            }
            if (nm.isQualified() && import_type == null) continue;

            // Find reference target at `at`
            let ref_idx: usize? = null;
            let r: usize = 0;
            while (r < ref_len) : (r += 1) {
                if (unsafe { mt.references.ptr.?[r].offset } == at) {
                    ref_idx = r;
                    break;
                }
            }
            const r_i = ref_idx ?? continue;
            const tk = unsafe { mt.references.ptr.?[r_i].target.kind };
            if (tk == .Declaration) {
                const tp = unsafe { mt.references.ptr.?[r_i].target.path.slice() };
                const tn = unsafe { mt.references.ptr.?[r_i].target.name.slice() };
                if (p_idx := findPathIndex(paths, tp)) {
                    const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                    if (new_name := unsafe { names_ptr.?[dp].get(tn) }) {
                        if (import_type != null || !bytesEql(new_name, syntax.word(at))) {
                            unsafe { edits_ptr.push(import_type ?? at, end, ByteBuf.fromSlice(new_name)); }
                        }
                    }
                }
            } else {
                let last_pos = at;
                let mod_path = unsafe { mt.references.ptr.?[r_i].target.path.slice() };
                let member_pos: u32? = null;
                let k = number + 1;
                while (k < file_names.len && file_names[k].isQualified()) : (k += 1) {
                    const next_pos = file_names[k].pos();
                    let next_mod: ([]const u8)? = null;
                    let r2: usize = 0;
                    while (r2 < ref_len) : (r2 += 1) {
                        if (unsafe { mt.references.ptr.?[r2].offset } == next_pos) {
                            if (unsafe { mt.references.ptr.?[r2].target.kind } == .Module) {
                                next_mod = unsafe { mt.references.ptr.?[r2].target.path.slice() };
                            }
                            break;
                        }
                    }
                    if (nm_path := next_mod) {
                        last_pos = next_pos;
                        mod_path = nm_path;
                    } else {
                        member_pos = next_pos;
                        break;
                    }
                }
                let new_val: ByteBuf? = null;
                if (mpos := member_pos) {
                    let r2: usize = 0;
                    while (r2 < ref_len) : (r2 += 1) {
                        if (unsafe { mt.references.ptr.?[r2].offset } == mpos && unsafe { mt.references.ptr.?[r2].target.kind } == .Declaration) {
                            const tp = unsafe { mt.references.ptr.?[r2].target.path.slice() };
                            const tn = unsafe { mt.references.ptr.?[r2].target.name.slice() };
                            if (p_idx := findPathIndex(paths, tp)) {
                                const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                                if (fnm := unsafe { names_ptr.?[dp].get(tn) }) new_val = ByteBuf.fromSlice(fnm);
                            }
                            break;
                        }
                    }
                } else if (obj_name := namespace_objects.get(mod_path)) {
                    pending_pairs.pushSlice(obj_name);
                    if (twin := namespace_pairs.get(obj_name)) new_val = ByteBuf.fromSlice(twin);
                }
                if (nv := new_val) {
                    const end_pos = syntax.tokenEndAt(member_pos ?? last_pos);
                    unsafe { edits_ptr.push(import_type ?? at, end_pos, move nv); }
                }
            }
        }

        // Expressions inside type_ranges
        const exprs = unsafe { file.exprs.slice() };
        const tr_slice = written[i].type_ranges.slice();
        let eid: usize = 0;
        while (eid < exprs.len) : (eid += 1) {
            const ex = exprs[eid];
            if (!isInside(tr_slice, ex.pos)) continue;
            if (ex.kind == .Ident) {
                let r: usize = 0;
                while (r < ref_len) : (r += 1) {
                    if (unsafe { mt.references.ptr.?[r].offset } == ex.pos && unsafe { mt.references.ptr.?[r].target.kind } == .Declaration) {
                        const tp = unsafe { mt.references.ptr.?[r].target.path.slice() };
                        const tn = unsafe { mt.references.ptr.?[r].target.name.slice() };
                        if (p_idx := findPathIndex(paths, tp)) {
                            const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                            if (new_name := unsafe { names_ptr.?[dp].get(tn) }) {
                                if (!bytesEql(new_name, syntax.word(ex.pos))) {
                                    unsafe { edits_ptr.push(ex.pos, ex.end, ByteBuf.fromSlice(new_name)); }
                                }
                            }
                        }
                        break;
                    }
                }
            } else if (ex.kind == .Dot) {
                const name_pos = unsafe { file.namePos(@as(ExprId, @intCast(eid))) };
                let is_module = false;
                if (obj_e := unsafe { file.exprs.get(@as(usize, ex.id)) }) {
                    let r: usize = 0;
                    while (r < ref_len) : (r += 1) {
                        if (unsafe { mt.references.ptr.?[r].offset } == obj_e.pos && unsafe { mt.references.ptr.?[r].target.kind } == .Module) {
                            is_module = true;
                            break;
                        }
                    }
                }
                if (is_module) {
                    let r: usize = 0;
                    while (r < ref_len) : (r += 1) {
                        if (unsafe { mt.references.ptr.?[r].offset } == name_pos && unsafe { mt.references.ptr.?[r].target.kind } == .Declaration) {
                            const tp = unsafe { mt.references.ptr.?[r].target.path.slice() };
                            const tn = unsafe { mt.references.ptr.?[r].target.name.slice() };
                            if (p_idx := findPathIndex(paths, tp)) {
                                const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                                if (new_name := unsafe { names_ptr.?[dp].get(tn) }) {
                                    unsafe { edits_ptr.push(ex.pos, syntax.tokenEndAt(name_pos), ByteBuf.fromSlice(new_name)); }
                                }
                            }
                            break;
                        }
                    }
                }
            }
        }

        // Augmented modules
        const aug_len = unsafe { mt.augmented_modules.len() };
        let ai: usize = 0;
        while (ai < aug_len) : (ai += 1) {
            const start = unsafe { mt.augmented_modules.ptr.?[ai].offset };
            const apath = unsafe { mt.augmented_modules.ptr.?[ai].bytes.slice() };
            const aug_idx = findPathIndex(paths, apath) ?? continue;
            const stmts = unsafe { file.stmts.slice() };
            let si: usize = 0;
            while (si < stmts.len) : (si += 1) {
                if (stmts[si].start != start || stmts[si].kind != .Module) continue;
                const md = unsafe { file.modules.get(@as(usize, stmts[si].id)) } ?? break;
                const body_ids = unsafe { file.idsSlice(md.body) };
                let bi: usize = 0;
                while (bi < body_ids.len) : (bi += 1) {
                    const inner = unsafe { file.stmts.get(@as(usize, body_ids[bi])) } ?? continue;
                    let at_pos: u32? = null;
                    switch (inner.kind) {
                        .Interface => { if (x := unsafe { file.interfaces.get(@as(usize, inner.id)) }) at_pos = x.name_pos; },
                        .Module => { if (x := unsafe { file.modules.get(@as(usize, inner.id)) }) at_pos = x.name_pos; },
                        .Class => { if (x := unsafe { file.classes.get(@as(usize, inner.id)) }) at_pos = x.name_pos; },
                        .Enum => { if (x := unsafe { file.enums.get(@as(usize, inner.id)) }) at_pos = x.name_pos; },
                        .Fn => { if (x := unsafe { file.fns.get(@as(usize, inner.id)) }) at_pos = x.name_pos; },
                        else => {},
                    }
                    if (at := at_pos) {
                        const w = syntax.word(at);
                        const dp = declaringPlace(aug_idx, w, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                        if (new_name := unsafe { names_ptr.?[dp].get(w) }) {
                            unsafe { edits_ptr.push(at, syntax.tokenEndAt(at), ByteBuf.fromSlice(new_name)); }
                        }
                    }
                }
                break;
            }
        }

        // Locals
        if (i < mapped) {
            const locals = unsafe { mt.locals.slice() };
            let li: usize = 0;
            while (li < locals.len) : (li += 1) {
                const at = locals[li].a;
                const binding = locals[li].b;
                if (off := generatedLookup(gen_entries, @as(u32, @intCast(i)), binding)) {
                    const nw = output.word(off);
                    if (!bytesEql(nw, syntax.word(at))) {
                        unsafe { edits_ptr.push(at, syntax.tokenEndAt(at), ByteBuf.fromSlice(nw)); }
                    }
                }
            }
        }

        // Globals shadowed in output
        const globals = unsafe { mt.globals.slice() };
        let gi: usize = 0;
        while (gi < globals.len) : (gi += 1) {
            const at = globals[gi];
            if (declared_in_output.contains(syntax.word(at))) {
                unsafe { edits_ptr.push(at, at, ByteBuf.fromSlice("globalThis.")); }
            }
        }

        // Enum objects
        const eobjs = unsafe { mt.enum_objects.slice() };
        let ei: usize = 0;
        while (ei < eobjs.len) : (ei += 1) {
            const at = eobjs[ei];
            let r: usize = 0;
            while (r < ref_len) : (r += 1) {
                if (unsafe { mt.references.ptr.?[r].offset } == at && unsafe { mt.references.ptr.?[r].target.kind } == .Declaration) {
                    const tp = unsafe { mt.references.ptr.?[r].target.path.slice() };
                    const tn = unsafe { mt.references.ptr.?[r].target.name.slice() };
                    if (p_idx := findPathIndex(paths, tp)) {
                        const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
                        if (new_name := unsafe { names_ptr.?[dp].get(tn) }) {
                            linked.enum_names.insert(@as(u32, @intCast(i)), at, ByteBuf.fromSlice(new_name));
                        }
                    }
                    break;
                }
            }
        }

        // Rename own type-only / enum declarations
        const d_count = unsafe { declared_ptr.?[i].len() };
        let di: usize = 0;
        while (di < d_count) : (di += 1) {
            const found_ptr: *const Declared! = unsafe { &declared_ptr.?[i].ptr.?[di] };
            const dname = unsafe { found_ptr.name };
            if (new_name := unsafe { names_ptr.?[i].get(dname) }) {
                if (!bytesEql(new_name, dname)) {
                    const fnames = unsafe { found_ptr.names.slice() };
                    const has_enum = unsafe { found_ptr.enum_statement != null };
                    let ni: usize = 0;
                    while (ni < fnames.len) : (ni += 1) {
                        const at = fnames[ni];
                        if (isInside(tr_slice, at) || has_enum) {
                            unsafe { edits_ptr.push(at, syntax.tokenEndAt(at), ByteBuf.fromSlice(new_name)); }
                        }
                    }
                }
            }
        }

        unsafe { edits_ptr.sortAndDedupByStart(); }
        let ed_i: usize = 0;
        const ed_len = unsafe { edits_ptr.len() };
        while (ed_i < ed_len) : (ed_i += 1) {
            const repl = unsafe { edits_ptr.ptr.?[ed_i].replacement.slice() };
            const estart = unsafe { edits_ptr.ptr.?[ed_i].start };
            if (!unsafe { nested_ptr.?[i].contains(repl) }) continue;
            let is_decl_name = false;
            di = 0;
            while (di < d_count) : (di += 1) {
                if (u32SliceContains(unsafe { declared_ptr.?[i].ptr.?[di].names.slice() }, estart)) {
                    is_decl_name = true;
                    break;
                }
            }
            if (!is_decl_name) {
                shadowed.pushSlice(repl);
                const prefixed = ByteBuf.concat3(outer_scope.slice(), ".", repl);
                unsafe {
                    edits_ptr.ptr.?[ed_i].replacement.~init();
                    edits_ptr.ptr.?[ed_i].replacement = move prefixed;
                }
            }
        }
    }

    shadowed.sortAndDedup();
    if (!shadowed.isEmpty()) {
        const joined = shadowed.join(", ");
        linked.hoisted.appendSlice("declare namespace ");
        linked.hoisted.appendSlice(outer_scope.slice());
        linked.hoisted.appendSlice(" { export type { ");
        linked.hoisted.appendSlice(joined.slice());
        linked.hoisted.appendSlice(" }; }\n");
    }

    let declared_pairs = BytesList{};
    let pp_idx: usize = 0;
    while (pp_idx < pending_pairs.len()) : (pp_idx += 1) {
        const pname = pending_pairs.at(pp_idx);
        if (!declared_pairs.insertUnique(pname)) continue;
        let obj_found: usize? = null;
        oi = 0;
        while (oi < objects.len()) : (oi += 1) {
            if (bytesEql(unsafe { objects.ptr.?[oi].name }, pname)) {
                obj_found = oi;
                break;
            }
        }
        const of_i = obj_found ?? continue;
        const members = unsafe { objects.ptr.?[of_i].members.slice() };
        let mem_strs = BytesList{};
        let mi: usize = 0;
        while (mi < members.len) : (mi += 1) {
            const mname = members[mi].first;
            const mlocal = members[mi].second;
            if (twin := namespace_pairs.get(mlocal)) {
                pending_pairs.pushSlice(mlocal);
                mem_strs.push(ByteBuf.concat3(mname, ": typeof ", twin));
            } else {
                mem_strs.push(ByteBuf.concat3(mname, ": typeof ", mlocal));
            }
        }
        if (twin := namespace_pairs.get(pname)) {
            const joined = mem_strs.join("; ");
            linked.hoisted.appendSlice("declare const ");
            linked.hoisted.appendSlice(twin);
            linked.hoisted.appendSlice(": { ");
            linked.hoisted.appendSlice(joined.slice());
            linked.hoisted.appendSlice(" };\n");
        }
    }

    const exported = output.exportedNames();
    if (et := entry_types) {
        const exp_len = unsafe { et.exports.len() };
        let ei: usize = 0;
        while (ei < exp_len) : (ei += 1) {
            const ename = unsafe { et.exports.ptr.?[ei].name.slice() };
            if (unsafe { et.exports.ptr.?[ei].target.kind } != .Declaration) continue;
            const tp = unsafe { et.exports.ptr.?[ei].target.path.slice() };
            const tn = unsafe { et.exports.ptr.?[ei].target.name.slice() };
            const p_idx = findPathIndex(paths, tp) ?? continue;
            const dp = declaringPlace(p_idx, tn, mapped, emitted.slice(), emitted_from.slice(), declared_ptr.?, written, gen_entries, output);
            const local = unsafe { names_ptr.?[dp].get(tn) } ?? continue;
            if (exported.contains(ename) && exported_twice.contains(ename)) {
                let is_generic = true;
                if (d_idx := unsafe { declared_ptr.?[dp].findIndex(tn) }) {
                    is_generic = unsafe { declared_ptr.?[dp].ptr.?[d_idx].type_parameters > 0 };
                }
                if (!is_generic) {
                    linked.hoisted.appendSlice("export type ");
                    linked.hoisted.appendSlice(ename);
                    linked.hoisted.appendSlice(" = ");
                    linked.hoisted.appendSlice(local);
                    linked.hoisted.appendSlice(";\n");
                }
            }
            if (!exported.contains(ename)) {
                linked.hoisted.appendSlice("export type { ");
                linked.hoisted.appendSlice(local);
                if (!bytesEql(local, ename)) {
                    linked.hoisted.appendSlice(" as ");
                    linked.hoisted.appendSlice(ename);
                }
                linked.hoisted.appendSlice(" };\n");
            }
        }
    }

    let hoisted_statements = VecBuf<UsizeU32Pair>{};
    i = 0;
    while (i < augmentations.len()) : (i += 1) hoisted_statements.push(augmentations.get(i).?);
    i = 0;
    while (i < wanted.len()) : (i += 1) {
        const w_idx = unsafe { wanted.ptr.?[i].index };
        const w_name = unsafe { wanted.ptr.?[i].name.slice() };
        if (w_idx >= mapped) {
            if (d_idx := unsafe { declared_ptr.?[w_idx].findIndex(w_name) }) {
                const stmts = unsafe { declared_ptr.?[w_idx].ptr.?[d_idx].statements.slice() };
                let s: usize = 0;
                while (s < stmts.len) : (s += 1) {
                    if (!linked.hasReplacedStatement(w_idx, stmts[s])) {
                        hoisted_statements.push(UsizeU32Pair{ index: w_idx, id: stmts[s] });
                    }
                }
                if (es := unsafe { declared_ptr.?[w_idx].ptr.?[d_idx].enum_statement }) {
                    if (!linked.hasReplacedStatement(w_idx, es)) {
                        hoisted_statements.push(UsizeU32Pair{ index: w_idx, id: es });
                    }
                }
            }
        }
    }
    i = 0;
    while (i < linked.ambient_signatures.len()) : (i += 1) {
        hoisted_statements.push(linked.ambient_signatures.get(i).?);
    }
    // Sort and dedup hoisted_statements
    if (hoisted_statements.len() >= 2) {
        let hs = hoisted_statements.sliceMut();
        let a: usize = 1;
        while (a < hs.len) : (a += 1) {
            const hs_key = hs[a];
            let j = a;
            while (j > 0 && (hs[j - 1].index > hs_key.index || (hs[j - 1].index == hs_key.index && hs[j - 1].id > hs_key.id))) {
                hs[j] = hs[j - 1];
                j -= 1;
            }
            hs[j] = hs_key;
        }
        let write: usize = 1;
        let read: usize = 1;
        while (read < hs.len) : (read += 1) {
            if (hs[read].index != hs[write - 1].index || hs[read].id != hs[write - 1].id) {
                hs[write] = hs[read];
                write += 1;
            }
        }
        hoisted_statements.len_val = write;
    }

    // Move all_edits into written[i].edits
    i = 0;
    while (i < mod_count) : (i += 1) {
        if (written[i].present) {
            unsafe {
                written[i].edits.~init();
                written[i].edits = move all_edits_ptr.?[i];
                all_edits_ptr.?[i] = EditList{};
            }
        }
    }

    let declarations = ByteBuf{};
    const drop_exp_def = FLAG_EXPORT.unionWith(FLAG_DEFAULT);
    i = 0;
    while (i < hoisted_statements.len()) : (i += 1) {
        const pair = hoisted_statements.get(i).?;
        if (!written[pair.index].present) continue;
        const st = unsafe { written[pair.index].syntax.file.stmts.get(@as(usize, pair.id)) } ?? continue;
        const dirs = unsafe { written[pair.index].syntax.file.comment_directives.slice() };
        let has_dir = false;
        let di: usize = 0;
        while (di < dirs.len) : (di += 1) {
            if (written[pair.index].syntax.afterTrivia(dirs[di].end) == st.start) {
                has_dir = true;
                break;
            }
        }
        if (has_dir) declarations.appendSlice("// @ts-ignore\n");
        if (linked.hasAmbientEnum(pair.index, pair.id) || linked.hasAmbientSignature(pair.index, pair.id)) {
            declarations.appendSlice("declare ");
        }
        if (merged_txt := written[pair.index].mergedAugmentationText(st)) {
            declarations.appendSlice(merged_txt.slice());
        } else {
            const st_txt = written[pair.index].statementText(pair.id, drop_exp_def);
            declarations.appendSlice(st_txt.slice());
        }
        declarations.push('\n');
    }

    i = 0;
    while (i < ambient_values.len()) : (i += 1) {
        const idx = unsafe { ambient_values.ptr.?[i].index };
        if (!written[idx].present) continue;
        const plen = unsafe { ambient_values.ptr.?[i].pieces.len() };
        let p: usize = 0;
        while (p < plen) : (p += 1) {
            if (unsafe { ambient_values.ptr.?[i].pieces.ptr.?[p].kind } == .Text) {
                declarations.appendSlice(unsafe { ambient_values.ptr.?[i].pieces.ptr.?[p].text.slice() });
            } else {
                const s = unsafe { ambient_values.ptr.?[i].pieces.ptr.?[p].start };
                const e = unsafe { ambient_values.ptr.?[i].pieces.ptr.?[p].end };
                const seg = written[idx].text(s, e);
                declarations.appendSlice(seg.slice());
            }
        }
    }

    declarations.appendSlice(linked.hoisted.slice());
    linked.hoisted.~init();
    linked.hoisted = move declarations;
    return move linked;
}

// ============================================================================
// 8. Parenthesizing Comparisons, addTypes, & Transfer Engine
// ============================================================================

pub struct ComparisonsResult {
    is_ok: bool = false,
    text: ByteBuf = ByteBuf{},
    file: HirFile = HirFile{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.text.~init();
        _.file.~init();
        _.error_val.~init();
    }
}

fn withComparisonsInParentheses(
    session: *const Session,
    atoms: *Interner,
    path: []const u8,
    javascript: []const u8,
    mappings: *Mappings,
): ComparisonsResult {
    const typescript_path = ByteBuf.concat2(path, ".ts");
    let text = ByteBuf.fromSlice(javascript);
    while (true) {
        let as_ts = parse(session, atoms, typescript_path.slice(), text.slice());
        let has_type_args = false;
        let type_args = VecBuf<u32>{};
        if (as_ts.is_ok) {
            const syn = Syntax{ file: unsafe { &as_ts.file }, text: text.slice() };
            type_args = syn.typeArgumentsInExpressions();
            has_type_args = true;
            if (type_args.isEmpty()) {
                return ComparisonsResult{
                    is_ok: true,
                    text: text.take(),
                    file: move as_ts.file,
                };
            }
        }
        let as_js = parseAs(.Js, session, atoms, path, text.slice());
        if (!as_js.is_ok) {
            return ComparisonsResult{
                is_ok: false,
                error_val: move as_js.error_val,
            };
        }
        const js_syn = Syntax{ file: unsafe { &as_js.file }, text: text.slice() };
        const ops_opt: ([]const u32)? = if (has_type_args) type_args.slice() else null;
        const comparisons = js_syn.comparisons(ops_opt);
        if (comparisons.isEmpty()) {
            let err_off: u32 = 0;
            if (!as_ts.is_ok && as_ts.error_val.kind == .NotTypeScript) {
                err_off = as_ts.error_val.offset;
            } else if (has_type_args && type_args.len() > 0) {
                err_off = type_args.get(0).?;
            }
            return ComparisonsResult{
                is_ok: false,
                error_val: TypedFilesError.notTypeScript(typescript_path.slice(), err_off),
            };
        }
        let insertions = Insertions{};
        let offsets = VecBuf<u32>{};
        let i: usize = 0;
        while (i < comparisons.len()) : (i += 1) {
            const c = comparisons.get(i).?;
            insertions.add(c.a, Order.open(0), ByteBuf.fromSlice("("));
            insertions.add(c.b, Order.close(0), ByteBuf.fromSlice(")"));
            offsets.push(c.a);
            offsets.push(c.b);
        }
        sortU32Slice(offsets.sliceMut());
        mappings.moveBehind(offsets.slice());
        let next_text = insertions.apply(text.slice());
        text.~init();
        text = move next_text;
    }
}

pub struct SourceSlotEntry {
    place: Place = .Binding,
    source: u32 = 0,
    key: u32 = 0,
    slot: Slot = Slot{},
}

pub struct OptionalParamPropEntry {
    source: u32 = 0,
    key: u32 = 0,
    annotation_start: u32 = 0,
    is_parenthesized: bool = false,
}

pub struct ShapeExprEntry {
    shape: Shape = .Leaf,
    source: u32 = 0,
    key: u32 = 0,
    expr: ExprId = ID_NONE,
}

pub struct PlaceOffsetEntry {
    place: Place = .Binding,
    source: u32 = 0,
    key: u32 = 0,
    offset: u32 = 0,
}

pub struct WidenedEntry {
    expr: ExprId = ID_NONE,
    place: Place = .Binding,
    key: u32 = 0,
}

pub struct TextSourceItem {
    path: []const u8 = "",
    text: []const u8 = "",
    types: (*const ModuleTypes!)? = null,
}

fn findSourceSlot(entries: []const SourceSlotEntry, place: Place, source: u32, key: u32): Slot? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].place == place && entries[i].source == source && entries[i].key == key) {
            return entries[i].slot;
        }
    }
    return null;
}

fn upsertSourceSlot(vec: *VecBuf<SourceSlotEntry>, place: Place, source: u32, key: u32, slot: Slot) {
    let s = vec.sliceMut();
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i].place == place && s[i].source == source && s[i].key == key) {
            s[i].slot = slot;
            return;
        }
    }
    vec.push(SourceSlotEntry{ place: place, source: source, key: key, slot: slot });
}

fn findOptionalParamProp(entries: []const OptionalParamPropEntry, source: u32, key: u32): OptionalParamPropEntry? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].source == source && entries[i].key == key) return entries[i];
    }
    return null;
}

fn findU32PairValue(entries: []const U32Triple, a: u32, b: u32): u32? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].a == a && entries[i].b == b) return entries[i].c;
    }
    return null;
}

fn insertU32PairValueIfAbsent(vec: *VecBuf<U32Triple>, a: u32, b: u32, c: u32) {
    if (findU32PairValue(vec.slice(), a, b) == null) {
        vec.push(U32Triple{ a: a, b: b, c: c });
    }
}

fn addTypes(
    path: []const u8,
    javascript_in: []const u8,
    mappings_bytes: []const u8,
    sources: []const Source,
    bundle: Bundle,
): TypedTextResult {
    const session = Session.create();
    let atoms = Interner{};
    let decoded = Mappings.decode(mappings_bytes, javascript_in, sources);
    if (!decoded.is_ok) {
        return TypedTextResult{ is_ok: false, error_val: move decoded.error_val };
    }
    let mappings = move decoded.mappings;

    let cmp_res = withComparisonsInParentheses(&session, *atoms, path, javascript_in, *mappings);
    if (!cmp_res.is_ok) {
        return TypedTextResult{ is_ok: false, error_val: move cmp_res.error_val };
    }
    let js_buf = move cmp_res.text;
    let output_file = move cmp_res.file;

    const line_breaks = Syntax{ file: unsafe { &output_file }, text: js_buf.slice() }.missingLineBreaks();
    if (!line_breaks.isEmpty()) {
        let lb_ins = Insertions{};
        let i: usize = 0;
        while (i < line_breaks.len()) : (i += 1) {
            lb_ins.add(line_breaks.get(i).?, Order.line(), ByteBuf.fromSlice("\n"));
        }
        const next_js = lb_ins.apply(js_buf.slice());
        js_buf.~init();
        js_buf = move next_js;
        mappings.moveBehind(line_breaks.slice());
        const ts_path = ByteBuf.concat2(path, ".ts");
        let reparsed = parse(&session, *atoms, ts_path.slice(), js_buf.slice());
        if (!reparsed.is_ok) {
            return TypedTextResult{ is_ok: false, error_val: move reparsed.error_val };
        }
        output_file.~init();
        output_file = move reparsed.file;
    }

    const output = Syntax{ file: unsafe { &output_file }, text: js_buf.slice() };
    let texts = VecBuf<TextSourceItem>{};
    let i: usize = 0;
    while (i < sources.len) : (i += 1) {
        let found_mt: (*const ModuleTypes!)? = null;
        let m: usize = 0;
        while (m < bundle.modules.len) : (m += 1) {
            if (bytesEql(bundle.modules[m].path.slice(), sources[i].path)) {
                found_mt = unsafe { &bundle.modules[m] };
                break;
            }
        }
        texts.push(TextSourceItem{
            path: sources[i].path,
            text: sources[i].text,
            types: found_mt,
        });
    }
    i = 0;
    while (i < bundle.modules.len) : (i += 1) {
        const mpath = bundle.modules[i].path.slice();
        let in_sources = false;
        let s: usize = 0;
        while (s < sources.len) : (s += 1) {
            if (bytesEql(sources[s].path, mpath)) {
                in_sources = true;
                break;
            }
        }
        if (!in_sources) {
            texts.push(TextSourceItem{
                path: mpath,
                text: bundle.modules[i].text.slice(),
                types: unsafe { &bundle.modules[i] },
            });
        }
    }
    i = 0;
    while (i < bundle.emitted_declarations.len) : (i += 1) {
        const mpath = bundle.emitted_declarations[i].path.slice();
        let in_sources = false;
        let s: usize = 0;
        while (s < sources.len) : (s += 1) {
            if (bytesEql(sources[s].path, mpath)) {
                in_sources = true;
                break;
            }
        }
        if (!in_sources) {
            texts.push(TextSourceItem{
                path: mpath,
                text: bundle.emitted_declarations[i].text.slice(),
                types: unsafe { &bundle.emitted_declarations[i] },
            });
        }
    }

    const total = texts.len();
    let files_ptr: ([*]HirFile!)? = null;
    let files_present: VecBuf<bool> = VecBuf<bool>{};
    let written_ptr: ([*]Written!)? = null;
    if (total > 0) {
        files_present.resizeFill(total, false);
        unsafe {
            let fmem = std.heap.page_allocator.alloc(HirFile, total) catch @panic("OOM");
            let wmem = std.heap.page_allocator.alloc(Written, total) catch @panic("OOM");
            let k: usize = 0;
            while (k < total) : (k += 1) {
                fmem[k] = HirFile{};
                wmem[k] = Written{};
            }
            files_ptr = fmem.ptr;
            written_ptr = wmem.ptr;
        }
    }
    defer {
        if (p := written_ptr) {
            let k: usize = 0;
            while (k < total) : (k += 1) { unsafe { p[k].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..total]); }
        }
        if (p := files_ptr) {
            let k: usize = 0;
            while (k < total) : (k += 1) { unsafe { p[k].~init(); } }
            unsafe { std.heap.page_allocator.free(p[0..total]); }
        }
    }

    i = 0;
    while (i < total) : (i += 1) {
        const item = texts.get(i).?;
        if (isTypescript(item.path)) {
            let p_res = parse(&session, *atoms, item.path, item.text);
            if (!p_res.is_ok) {
                return TypedTextResult{ is_ok: false, error_val: move p_res.error_val };
            }
            unsafe {
                files_ptr.?[i].~init();
                files_ptr.?[i] = move p_res.file;
            }
            files_present.set(i, true);
        }
    }

    let source_slots = VecBuf<SourceSlotEntry>{};
    let optional_param_props = VecBuf<OptionalParamPropEntry>{};
    const vis_flags = FLAG_PUBLIC.unionWith(FLAG_PRIVATE).unionWith(FLAG_PROTECTED);

    i = 0;
    while (i < total) : (i += 1) {
        if (!files_present.get(i).?) continue;
        const item = texts.get(i).?;
        const fptr: *const HirFile! = unsafe { &files_ptr.?[i] };
        const syn = Syntax{ file: fptr, text: item.text };
        let type_ranges = syn.typeOnlyDeclarations();
        let declarations = merged(type_ranges.clone());
        const kept_slots = outermostOnly(syn.slots(), type_ranges.slice());
        let s: usize = 0;
        while (s < kept_slots.len()) : (s += 1) {
            const sl = kept_slots.get(s).?;
            upsertSourceSlot(*source_slots, sl.place, @as(u32, @intCast(i)), sl.key, sl);
            type_ranges.push(U32Pair{ a: sl.start, b: sl.end });
        }
        const cast_spans = syn.castTypeSpans();
        s = 0;
        while (s < cast_spans.len()) : (s += 1) {
            type_ranges.push(cast_spans.get(s).?);
        }

        const params = unsafe { fptr.params.slice() };
        let pid: usize = 0;
        while (pid < params.len) : (pid += 1) {
            const param = params[pid];
            if (!param.flags.contains(FLAG_PARAMETER_PROPERTY)) continue;
            const binding = syn.bindingSlot(param.pat, param.ty, param.flags.contains(FLAG_OPTIONAL)) ?? continue;
            upsertSourceSlot(
                *source_slots,
                .MemberType,
                @as(u32, @intCast(i)),
                binding.key,
                Slot{ place: .MemberType, key: binding.key, start: binding.start, end: binding.end },
            );
            if (param.ty != ID_NONE && param.flags.contains(FLAG_OPTIONAL)) {
                const tn = unsafe { fptr.types.get(@as(usize, param.ty)) } ?? TypeNode{};
                const is_paren = tn.kind == .FnType || tn.kind == .CondType;
                optional_param_props.push(OptionalParamPropEntry{
                    source: @as(u32, @intCast(i)),
                    key: binding.key,
                    annotation_start: syn.typeSpan(param.ty).a,
                    is_parenthesized: is_paren,
                });
            }
            const pmods = unsafe { fptr.modifierList(fptr.paramModifiers(@as(ParamId, @intCast(pid)))) };
            let mi: usize = 0;
            while (mi < pmods.len) : (mi += 1) {
                if (pmods[mi].kind != .Keyword) continue;
                const fl = pmods[mi].flag_val;
                let pl: Place = .Binding;
                if (fl.intersects(vis_flags)) {
                    pl = .MemberStart;
                } else if (fl.contains(FLAG_READONLY)) {
                    pl = .MemberName;
                } else {
                    continue;
                }
                upsertSourceSlot(
                    *source_slots,
                    pl,
                    @as(u32, @intCast(i)),
                    binding.key,
                    Slot{ place: pl, key: binding.key, start: pmods[mi].pos, end: syn.tokenEndAt(pmods[mi].pos) },
                );
            }
        }

        unsafe {
            written_ptr.?[i] = Written{
                present: true,
                syntax: syn,
                types: item.types,
                type_ranges: merged(move type_ranges),
                declarations: move declarations,
                edits: EditList{},
            };
        }
    }

    let paths_vec = VecBuf<[]const u8>{};
    let type_references = VecBuf<SlicePair>{};
    i = 0;
    while (i < total) : (i += 1) {
        const item = texts.get(i).?;
        paths_vec.push(item.path);
        if (mt := item.types) {
            const ref_len = unsafe { mt.references.len() };
            let r: usize = 0;
            while (r < ref_len) : (r += 1) {
                if (unsafe { mt.references.ptr.?[r].target.kind } == .Declaration) {
                    type_references.push(SlicePair{
                        first: unsafe { mt.references.ptr.?[r].target.path.slice() },
                        second: unsafe { mt.references.ptr.?[r].target.name.slice() },
                    });
                }
            }
        }
    }

    const written_slice: []Written = if (total > 0) unsafe { written_ptr.?[0..total] } else {
        let empty_w: [0]Written = undefined;
        empty_w[0..0]
    };
    const linked = link(written_slice, paths_vec.slice(), sources.len, output, unsafe { &mappings }, bundle);
    const mapped_slice: []const Written = if (sources.len > 0 && total >= sources.len) unsafe { written_ptr.?[0..sources.len] } else {
        let empty_cw: [0]Written = undefined;
        empty_cw[0..0]
    };

    let transfer = Transfer{
        javascript: js_buf.slice(),
        output: output,
        mappings: unsafe { &mappings },
        modules: mapped_slice,
        linked: unsafe { &linked },
        type_references: type_references.slice(),
        optional_parameter_properties: optional_param_props.slice(),
    };
    transfer.copySlots(source_slots.slice());
    transfer.annotateGeneratedCode();
    transfer.copyCasts();
    transfer.typeEnumAndNamespaceObjects();
    transfer.copyStatements();
    transfer.copyDirectives();
    transfer.loadWhatJavascriptLoads();
    transfer.copyMembers();
    return transfer.finish();
}

pub struct Transfer {
    javascript: []const u8 = "",
    output: Syntax = Syntax{ file: unsafe { @ptrFromInt(8) }, text: "" },
    mappings: *const Mappings! = unsafe { @ptrFromInt(8) },
    modules: []const Written = [],
    linked: *const Linked! = unsafe { @ptrFromInt(8) },
    type_references: []const SlicePair = [],
    insertions: Insertions = Insertions{},
    dropped_casts: usize = 0,
    hoisted: ByteBuf = ByteBuf{},
    optional_parameter_properties: []const OptionalParamPropEntry = [],

    fn anchoredExpressions(): VecBuf<U32Triple> {
        let anchored = VecBuf<U32Triple>{};
        const list = _.output.anchoredExpressions();
        let i: usize = 0;
        while (i < list.len()) : (i += 1) {
            const pair = list.get(i).?;
            if (orig := unsafe { _.mappings.original(pair.a) }) {
                insertU32PairValueIfAbsent(*anchored, orig.a, orig.b, pair.b);
            }
        }
        return move anchored;
    }

    fn copySlots(*_, source_slots: []const SourceSlotEntry) {
        const output_file = _.output.file;
        let param_counts = VecBuf<U32Pair>{};
        const out_fns = unsafe { output_file.fns.slice() };
        let i: usize = 0;
        while (i < out_fns.len) : (i += 1) {
            param_counts.push(U32Pair{ a: Syntax.functionKey(out_fns[i]), b: out_fns[i].params.len_val });
        }

        const out_slots = _.output.slots();
        i = 0;
        while (i < out_slots.len()) : (i += 1) {
            const slot = out_slots.get(i).?;
            const orig = unsafe { _.mappings.original(slot.key) } ?? continue;
            const source = orig.a;
            const key = orig.b;
            if (slot.place == .Binding) {
                if (ambient := unsafe { _.linked.emitted_enums.get(source, key) }) {
                    let is_var = false;
                    const vds = unsafe { output_file.var_decls.slice() };
                    let v: usize = 0;
                    while (v < vds.len) : (v += 1) {
                        if (pat := unsafe { output_file.pats.get(@as(usize, vds[v].pat)) }) {
                            if (pat.pos == slot.key) {
                                is_var = true;
                                break;
                            }
                        }
                    }
                    if (is_var) {
                        _.insertions.add(slot.start, Order.slot(), ByteBuf.concat2("!: typeof ", ambient));
                    } else {
                        _.insertions.add(slot.start, Order.slot(), ByteBuf.fromSlice(": any"));
                    }
                    continue;
                }
            }
            const src_u = @as(usize, source);
            if (src_u >= _.modules.len || !_.modules[src_u].present || _.modules[src_u].isUnchecked()) continue;
            const module_ptr: *const Written! = unsafe { &_.modules[src_u] };
            const found_opt = findSourceSlot(source_slots, slot.place, source, key);
            if (found_opt == null) {
                if (slot.place == .ReturnType) {
                    if (mt := unsafe { module_ptr.types }) {
                        if (unsafe { mt.returnsUndefined(key) }) {
                            _.insertions.add(slot.start, Order.slot(), ByteBuf.fromSlice(": undefined"));
                        }
                    }
                }
                continue;
            }
            const found = found_opt.?;
            const text = unsafe { module_ptr.trimmedText(found.start, found.end) };
            const is_computed = unsafe { module_ptr.syntax.isInComputedKey(found.key) };
            let order = Order.slot();
            let final_text = ByteBuf{};
            switch (slot.place) {
                .MemberType => {
                    if (is_computed && bytesStartsWith(text.slice(), ":") && _.output.byte(_.output.afterTrivia(slot.start)) != '=') {
                        final_text = ByteBuf.concat2("!", text.slice());
                    } else if (opp := findOptionalParamProp(_.optional_parameter_properties, source, key)) {
                        const open_s: []const u8 = if (opp.is_parenthesized) " (" else " ";
                        const close_s: []const u8 = if (opp.is_parenthesized) ") | undefined" else " | undefined";
                        const head = unsafe { module_ptr.trimmedText(found.start, opp.annotation_start) };
                        const body = unsafe { module_ptr.trimmedText(opp.annotation_start, found.end) };
                        final_text.appendSlice(head.slice());
                        final_text.appendSlice(open_s);
                        final_text.appendSlice(body.slice());
                        final_text.appendSlice(close_s);
                    } else {
                        final_text = text.clone();
                    }
                },
                .Implements => {
                    final_text = ByteBuf.concat2(" ", text.slice());
                },
                .ClassKeyword, .MemberName => {
                    order = Order.memberName();
                    final_text = ByteBuf.concat2(text.slice(), " ");
                },
                .MemberStart => {
                    order = Order.memberStart();
                    final_text = ByteBuf.concat2(text.slice(), " ");
                },
                .ThisParameter => {
                    const stripped = bytesStripSuffix(text.slice(), ",") ?? text.slice();
                    const trimmed = bytesTrimAscii(stripped);
                    let has_more = false;
                    let pc: usize = 0;
                    while (pc < param_counts.len()) : (pc += 1) {
                        const p = param_counts.get(pc).?;
                        if (p.a == slot.key && p.b > 0) {
                            has_more = true;
                            break;
                        }
                    }
                    final_text = ByteBuf.concat2(trimmed, if (has_more) ", " else "");
                },
                .TypeArguments => {
                    if (slot.key < slot.start && bytesEql(_.output.word(slot.key), "new")) {
                        order = Order.close(slot.start - slot.key - 1);
                    }
                    final_text = text.clone();
                },
                else => {
                    final_text = text.clone();
                },
            }
            _.insertions.add(slot.start, order, move final_text);
        }
    }

    fn annotateGeneratedCode(*_) {
        const output_file = _.output.file;
        const out_fns = unsafe { output_file.fns.slice() };
        let i: usize = 0;
        while (i < out_fns.len) : (i += 1) {
            const function = out_fns[i];
            if (!Syntax.hasJavascript(function)) continue;
            const open = _.output.openParenthesis(function) ?? continue;
            if (unsafe { _.mappings.original(Syntax.functionKey(function)) } != null) continue;
            let any_mapped = false;
            let p: u32 = 0;
            while (p < function.params.len_val) : (p += 1) {
                if (param := unsafe { output_file.params.get(@as(usize, function.params.start + p)) }) {
                    if (nm := _.output.firstIdentifier(param.pat)) {
                        if (unsafe { _.mappings.original(nm) } != null) {
                            any_mapped = true;
                            break;
                        }
                    }
                }
            }
            if (any_mapped) continue;
            if (function.kind == .Decl || function.kind == .Expr) {
                _.insertions.add(
                    open + 1,
                    Order.slot(),
                    ByteBuf.fromSlice(if (function.params.isEmpty()) "this: any" else "this: any, "),
                );
            }
            let required: usize = 0;
            let place: usize = function.params.len();
            while (place > 0) {
                place -= 1;
                const param = unsafe { output_file.params.get(@as(usize, function.params.start + @as(u32, @intCast(place)))) } ?? continue;
                const pat = unsafe { output_file.pats.get(@as(usize, param.pat)) } ?? Pat{};
                const may_leave_out = param.flags.contains(FLAG_REST) || param.default_expr != ID_NONE || pat.kind == .Ident;
                if (!may_leave_out) {
                    required = place + 1;
                    break;
                }
            }
            place = 0;
            while (place < function.params.len()) : (place += 1) {
                const param = unsafe { output_file.params.get(@as(usize, function.params.start + @as(u32, @intCast(place)))) } ?? continue;
                const pat = unsafe { output_file.pats.get(@as(usize, param.pat)) } ?? continue;
                const is_opt = place >= required && param.default_expr == ID_NONE;
                const ann: []const u8 = if (param.flags.contains(FLAG_REST)) ": any[]" else if (is_opt) "?: any" else ": any";
                _.insertions.add(pat.end, Order.slot(), ByteBuf.fromSlice(ann));
            }
        }

        let unannotatable = VecBuf<u32>{};
        const stmts = unsafe { output_file.stmts.slice() };
        i = 0;
        while (i < stmts.len) : (i += 1) {
            const st = stmts[i];
            if (st.kind == .ForIn || st.kind == .ForOf) {
                if (left := unsafe { output_file.stmts.get(@as(usize, st.aux_id)) }) {
                    if (left.kind == .Var) {
                        let v: u32 = 0;
                        while (v < left.span.len_val) : (v += 1) {
                            unannotatable.push(left.span.start + v);
                        }
                    }
                }
            } else if (st.kind == .Try && st.aux_id != ID_NONE) {
                unannotatable.push(st.aux_id);
            }
        }
        const vds = unsafe { output_file.var_decls.slice() };
        i = 0;
        while (i < vds.len) : (i += 1) {
            if (vds[i].init != ID_NONE) continue;
            const pat = unsafe { output_file.pats.get(@as(usize, vds[i].pat)) } ?? continue;
            if (pat.kind == .Ident
                && unsafe { _.mappings.original(pat.pos) } == null
                && !u32SliceContains(unannotatable.slice(), @as(u32, @intCast(i))))
            {
                _.insertions.add(pat.end, Order.slot(), ByteBuf.fromSlice(": any"));
            }
        }
    }

    fn isOutputLiteral(expr: ExprId): bool {
        const e = unsafe { _.output.file.exprs.get(@as(usize, expr)) } ?? return false;
        switch (e.kind) {
            .Number, .String, .True, .False, .Null, .BigInt => return true,
            .Unary => {
                if (e.un_op != .Minus) return false;
                const op = unsafe { _.output.file.exprs.get(@as(usize, e.id)) } ?? return false;
                return op.kind == .Number || op.kind == .BigInt;
            },
            else => return false,
        }
    }

    fn copyCasts(*_) {
        const output_anchored = _.anchoredExpressions();
        const output_file = _.output.file;
        const output_context = _.output.context();

        let output_expressions = VecBuf<ShapeExprEntry>{};
        const out_expr_count = unsafe { output_file.exprs.len() };
        let i: usize = 0;
        while (i < out_expr_count) : (i += 1) {
            const expr = @as(ExprId, @intCast(i));
            const sk = _.output.shape(expr);
            if (orig := unsafe { _.mappings.original(sk.key) }) {
                let exists = false;
                let k: usize = 0;
                while (k < output_expressions.len()) : (k += 1) {
                    const e = output_expressions.get(k).?;
                    if (e.shape == sk.shape && e.source == orig.a && e.key == orig.b) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    output_expressions.push(ShapeExprEntry{ shape: sk.shape, source: orig.a, key: orig.b, expr: expr });
                }
            }
            if (dot_key := _.output.nameOfDottedIndex(expr)) {
                if (orig := unsafe { _.mappings.original(dot_key) }) {
                    let exists = false;
                    let k: usize = 0;
                    while (k < output_expressions.len()) : (k += 1) {
                        const e = output_expressions.get(k).?;
                        if (e.shape == sk.shape && e.source == orig.a && e.key == orig.b) {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) {
                        output_expressions.push(ShapeExprEntry{ shape: sk.shape, source: orig.a, key: orig.b, expr: expr });
                    }
                }
            }
        }

        let output_places = VecBuf<PlaceOffsetEntry>{};
        const out_slots = _.output.slots();
        i = 0;
        while (i < out_slots.len()) : (i += 1) {
            const slot = out_slots.get(i).?;
            if (slot.place != .Binding && slot.place != .MemberType) continue;
            if (orig := unsafe { _.mappings.original(slot.key) }) {
                let exists = false;
                let k: usize = 0;
                while (k < output_places.len()) : (k += 1) {
                    const p = output_places.get(k).?;
                    if (p.place == slot.place && p.source == orig.a && p.key == orig.b) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    output_places.push(PlaceOffsetEntry{ place: slot.place, source: orig.a, key: orig.b, offset: slot.start });
                }
            }
        }

        let shorthand_values = VecBuf<ExprId>{};
        const out_props = unsafe { output_file.props.slice() };
        i = 0;
        while (i < out_props.len) : (i += 1) {
            if (out_props[i].kind == .Shorthand) shorthand_values.push(out_props[i].value);
        }

        let index: usize = 0;
        while (index < _.modules.len) : (index += 1) {
            if (!_.modules[index].present || _.modules[index].isUnchecked()) continue;
            const module_ptr: *const Written! = unsafe { &_.modules[index] };
            const syntax = unsafe { module_ptr.syntax };
            const file = syntax.file;
            const places = syntax.parentLinks();

            let anchored = VecBuf<U32Pair>{};
            const syn_anch = syntax.anchoredExpressions();
            let a: usize = 0;
            while (a < syn_anch.len()) : (a += 1) {
                const pair = syn_anch.get(a).?;
                anchored.push(U32Pair{ a: pair.b, b: pair.a });
            }
            const stmts = unsafe { file.stmts.slice() };
            a = 0;
            while (a < stmts.len) : (a += 1) {
                if (stmts[a].kind == .ExportDefault) {
                    const val = stmts[a].id;
                    const stripped = unsafe { file.skipTypeAssertions(val) };
                    if (se := unsafe { file.exprs.get(@as(usize, stripped)) }) {
                        anchored.push(U32Pair{ a: val, b: se.pos });
                    }
                }
            }

            let widened = VecBuf<WidenedEntry>{};
            const vds = unsafe { file.var_decls.slice() };
            a = 0;
            while (a < vds.len) : (a += 1) {
                if (vds[a].kind != .Const && vds[a].ty == ID_NONE && vds[a].init != ID_NONE) {
                    if (k := syntax.firstIdentifier(vds[a].pat)) {
                        widened.push(WidenedEntry{ expr: vds[a].init, place: .Binding, key: k });
                    }
                }
            }
            const params = unsafe { file.params.slice() };
            a = 0;
            while (a < params.len) : (a += 1) {
                if (params[a].ty == ID_NONE && params[a].default_expr != ID_NONE) {
                    if (k := syntax.firstIdentifier(params[a].pat)) {
                        widened.push(WidenedEntry{ expr: params[a].default_expr, place: .Binding, key: k });
                    }
                }
            }
            const members = unsafe { file.members.slice() };
            a = 0;
            while (a < members.len) : (a += 1) {
                if (members[a].kind == .Property && members[a].ty == ID_NONE && !members[a].flags.contains(FLAG_READONLY) && members[a].init != ID_NONE) {
                    widened.push(WidenedEntry{ expr: members[a].init, place: .MemberType, key: syntax.memberKey(members[a]) });
                }
            }

            let chains = syntax.castChains();
            let operands = VecBuf<ExprId>{};
            a = 0;
            while (a < chains.len()) : (a += 1) {
                operands.push(unsafe { chains.ptr.?[a].operand });
            }
            const expr_count = unsafe { file.exprs.len() };
            a = 0;
            while (a < expr_count) : (a += 1) {
                const eid = @as(ExprId, @intCast(a));
                if (u32SliceContains(operands.slice(), eid)) continue;
                const ex = unsafe { file.exprs.get(a) } ?? continue;
                if (ex.kind != .Dot) continue;
                const obj = unsafe { file.exprs.get(@as(usize, ex.id)) } ?? continue;
                if (unsafe { _.linked.enum_names.get(@as(u32, @intCast(index)), obj.pos) } != null) {
                    chains.push(CastChain{ operand: eid, outermost: eid, casts: VecBuf<ExprId>{} });
                }
            }

            const tr_slice = unsafe { module_ptr.type_ranges.slice() };
            let ci: usize = 0;
            while (ci < chains.len()) : (ci += 1) {
                const chain_ptr: *const CastChain! = unsafe { &chains.ptr.?[ci] };
                const ch_operand = unsafe { chain_ptr.operand };
                const ch_outermost = unsafe { chain_ptr.outermost };
                const ch_op_expr = unsafe { file.exprs.get(@as(usize, ch_operand)) } ?? continue;
                if (isCovered(tr_slice, ch_op_expr.pos, ch_op_expr.end)) continue;

                const source_pos = ch_op_expr.pos;
                // 1. Direct find(chain.operand)
                let found_op: ExprId? = findOutputExpr(syntax, ch_operand, @as(u32, @intCast(index)), output_expressions.slice());
                // 2. find_via_ancestor
                if (found_op == null) {
                    let at = ch_outermost;
                    let way = VecBuf<U32Pair>{};
                    let anc_found: ExprId? = null;
                    while (true) {
                        let anc_key: u32? = null;
                        let ai: usize = 0;
                        while (ai < anchored.len()) : (ai += 1) {
                            const pair = anchored.get(ai).?;
                            if (pair.a == at) {
                                anc_key = pair.b;
                                break;
                            }
                        }
                        if (ak := anc_key) {
                            if (oa := findU32PairValue(output_anchored.slice(), @as(u32, @intCast(index)), ak)) {
                                anc_found = oa;
                                break;
                            }
                        }
                        const pl = places.get(@as(usize, at)) ?? break;
                        if (!pl.valid) break;
                        at = pl.parent;
                        if (unsafe { file.typeAssertionOperand(at) } != null) continue;
                        way.push(U32Pair{ a: at, b: @as(u32, @intCast(pl.place)) });
                        if (fp := findOutputExpr(syntax, at, @as(u32, @intCast(index)), output_expressions.slice())) {
                            anc_found = fp;
                            break;
                        }
                    }
                    if (af := anc_found) {
                        let cur = af;
                        let ok = true;
                        let wi = way.len();
                        while (wi > 0) {
                            wi -= 1;
                            const step = way.get(wi).?;
                            const src_p_opt = unsafe { file.exprs.get(@as(usize, step.a)) };
                            if (src_p_opt == null) { ok = false; break; }
                            const src_p = src_p_opt.?;
                            const out_p_opt = unsafe { output_file.exprs.get(@as(usize, cur)) };
                            if (out_p_opt == null) { ok = false; break; }
                            const out_p = out_p_opt.?;
                            const out_kids = _.output.children(cur);
                            const src_kids = syntax.children(step.a);
                            if (src_p.kind != out_p.kind || out_kids.len() != src_kids.len() || @as(usize, step.b) >= out_kids.len()) {
                                ok = false;
                                break;
                            }
                            cur = out_kids.get(@as(usize, step.b)).?;
                        }
                        if (ok) found_op = cur;
                    }
                }
                // 3. Literal fallback
                if (found_op == null) {
                    let k: usize = 0;
                    while (k < output_expressions.len()) : (k += 1) {
                        const e = output_expressions.get(k).?;
                        if ((e.shape == .Leaf || e.shape == .Prefix)
                            && e.source == @as(u32, @intCast(index))
                            && e.key == source_pos
                            && _.isOutputLiteral(e.expr))
                        {
                            found_op = e.expr;
                            break;
                        }
                    }
                }
                const operand = found_op ?? continue;

                // Check enum_member_cast
                let has_member_cast = false;
                let member_cast = ByteBuf{};
                if (_.isOutputLiteral(operand) && ch_op_expr.kind == .Dot) {
                    if (obj := unsafe { file.exprs.get(@as(usize, ch_op_expr.id)) }) {
                        if (ename := unsafe { _.linked.enum_names.get(@as(u32, @intCast(index)), obj.pos) }) {
                            const npos = unsafe { file.namePos(ch_operand) };
                            member_cast.appendSlice(" as ");
                            member_cast.appendSlice(ename);
                            member_cast.push('.');
                            member_cast.appendSlice(syntax.word(npos));
                            has_member_cast = true;
                        }
                    }
                }
                const casts_len = unsafe { chain_ptr.casts.len() };
                if (!has_member_cast && casts_len == 0) continue;

                const own = _.output.parentheses(operand);
                if (own.len > 1 || (own.len == 1) != _.output.needsParentheses(output_context, operand, operand)) {
                    _.dropped_casts += 1;
                    continue;
                }
                const span = _.output.outerSpan(operand);
                const start = span.a;
                const end = span.b;
                let level: Level = if (own.len == 0) _.output.level(operand) else .Member;
                let opens: usize = 0;
                let suffix = ByteBuf{};

                if (has_member_cast) {
                    suffix.appendSlice(member_cast.slice());
                    level = .Compare;
                    let wi: usize = 0;
                    while (wi < widened.len()) : (wi += 1) {
                        const w = widened.get(wi).?;
                        if (w.expr == ch_outermost) {
                            let op_i: usize = 0;
                            while (op_i < output_places.len()) : (op_i += 1) {
                                const op_e = output_places.get(op_i).?;
                                if (op_e.place == w.place && op_e.source == @as(u32, @intCast(index)) && op_e.key == w.key) {
                                    if (ename := unsafe { _.linked.enum_names.get(@as(u32, @intCast(index)), source_pos) }) {
                                        _.insertions.add(op_e.offset, Order.slot(), ByteBuf.concat2(": ", ename));
                                    }
                                    break;
                                }
                            }
                            break;
                        }
                    }
                }

                let k: usize = 0;
                while (k < casts_len) : (k += 1) {
                    const cast = unsafe { chain_ptr.casts.get(k).? };
                    if (level.lt(syntax.levelRequiredByCast(cast))) {
                        opens += 1;
                        suffix.push(')');
                    }
                    const ce = unsafe { file.exprs.get(@as(usize, cast)) } ?? Expr{};
                    switch (ce.kind) {
                        .As => {
                            const ts = syntax.typeSpan(ce.aux_id);
                            const txt = unsafe { module_ptr.text(ts.a, ts.b) };
                            suffix.appendSlice(" as ");
                            suffix.appendSlice(txt.slice());
                        },
                        .Satisfies => {
                            const ts = syntax.typeSpan(ce.aux_id);
                            const txt = unsafe { module_ptr.text(ts.a, ts.b) };
                            suffix.appendSlice(" satisfies ");
                            suffix.appendSlice(txt.slice());
                        },
                        .AsConst => {
                            const out_op_e = unsafe { output_file.exprs.get(@as(usize, operand)) } ?? Expr{};
                            if (out_op_e.kind == .Unary && (ch_op_expr.kind == .True || ch_op_expr.kind == .False)) {
                                suffix.appendSlice(" as ");
                                suffix.appendSlice(syntax.word(ch_op_expr.pos));
                            } else {
                                suffix.appendSlice(" as const");
                            }
                        },
                        .NonNull => suffix.push('!'),
                        .Instantiation => {
                            const list = unsafe { file.listAt(ce.aux_id) };
                            if (ta := syntax.typeArgumentsSpan(list)) {
                                const txt = unsafe { module_ptr.text(ta.a, ta.b) };
                                suffix.appendSlice(txt.slice());
                            }
                        },
                        else => {},
                    }
                    level = syntax.level(cast);
                }

                const is_before = output_context.is_before_operator.get(@as(usize, operand)) ?? false;
                const req_lvl = output_context.required.get(@as(usize, operand)) ?? .Lowest;
                const is_loose = level == .Compare && (is_before || _.output.nextTokenExtendsType(end));
                if (level.lt(req_lvl) || is_loose) {
                    opens += 1;
                    suffix.push(')');
                }
                if (u32SliceContains(shorthand_values.slice(), operand)) {
                    if (opens > 0) {
                        _.dropped_casts += 1;
                        continue;
                    }
                    _.insertions.add(start, Order.memberName(), ByteBuf.concat2(_.output.word(start), ": "));
                }
                let open_buf = ByteBuf{};
                open_buf.pushRepeated('(', opens);
                const span_len = if (end >= start) end - start else 0;
                _.insertions.add(start, Order.open(ID_NONE - span_len), move open_buf);
                _.insertions.add(end, Order.close(span_len), move suffix);
            }
        }
    }

    fn loadWhatJavascriptLoads(*_) {
        const file = _.output.file;
        const nested = _.output.nestedNames();
        let used = BytesList{};
        const used_pos = _.output.usedNames();
        let i: usize = 0;
        while (i < used_pos.len()) : (i += 1) {
            const w = _.output.word(used_pos.get(i).?);
            if (!nested.contains(w)) * = used.insertUnique(w);
        }
        const imps = unsafe { file.imports.slice() };
        i = 0;
        while (i < imps.len) : (i += 1) {
            const imp = imps[i];
            if (imp.type_only || imp.phase != .Evaluation) continue;
            const is_bare = !imp.has_named_imports && imp.default_atom == 0 && imp.namespace_atom == 0;
            if (is_bare) continue;
            let any_used = false;
            let s: u32 = 0;
            while (s < imp.named.len_val) : (s += 1) {
                if (sp := unsafe { file.import_specs.get(@as(usize, imp.named.start + s)) }) {
                    if (used.contains(_.output.word(sp.pos))) {
                        any_used = true;
                        break;
                    }
                }
            }
            if (!any_used && imp.default_atom != 0 && used.contains(_.output.word(imp.default_pos))) any_used = true;
            if (!any_used && imp.namespace_atom != 0 && used.contains(_.output.word(imp.namespace_pos))) any_used = true;
            if (any_used) continue;

            const from_pos = _.output.afterTrivia(imp.clause_end);
            const spec_pos = _.output.afterTrivia(_.output.tokenEndAt(from_pos));
            const st = unsafe { file.stmts.get(@as(usize, imp.stmt)) } ?? continue;
            const sp_u = @as(usize, spec_pos);
            const end_u = @as(usize, st.loc.end);
            if (sp_u > end_u || end_u > _.javascript.len) continue;
            const loaded = _.javascript[sp_u..end_u];
            const end_s: []const u8 = if (bytesEndsWith(loaded, ";")) " " else "; ";
            _.insertions.add(st.start, Order.memberStart(), ByteBuf.concat3("import ", loaded, end_s));
        }
    }

    fn typeEnumAndNamespaceObjects(*_) {
        const output_file = _.output.file;
        const exprs = unsafe { output_file.exprs.slice() };
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            const ex = exprs[i];
            if (ex.kind == .Assign) {
                const target = unsafe { output_file.exprs.get(@as(usize, ex.id)) } ?? continue;
                const val = unsafe { output_file.exprs.get(@as(usize, ex.aux_id)) } ?? continue;
                let is_enum_obj = false;
                if (orig := unsafe { _.mappings.original(target.pos) }) {
                    is_enum_obj = unsafe { _.linked.emitted_enums.containsKey(orig.a, orig.b) };
                }
                if (is_enum_obj && val.kind == .Object && val.span.isEmpty()) {
                    _.insertions.add(val.end, Order.slot(), ByteBuf.fromSlice(" as any"));
                }
            } else if (ex.kind == .Dot) {
                const obj = unsafe { output_file.exprs.get(@as(usize, ex.id)) } ?? continue;
                const name_pos = unsafe { output_file.namePos(@as(ExprId, @intCast(i))) };
                const is_req_bun = obj.kind == .ImportMeta && bytesEql(_.output.word(name_pos), "require");
                const is_req_app = obj.kind == .Ident && bytesEql(_.output.word(obj.pos), "require") && bytesEql(_.output.word(name_pos), "apply");
                if ((is_req_bun || is_req_app) && _.output.parentheses(ex.id).len == 0) {
                    _.insertions.add(obj.pos, Order.open(0), ByteBuf.fromSlice("("));
                    _.insertions.add(obj.end, Order.close(0), ByteBuf.fromSlice(" as any)"));
                }
            }
        }
        const objs = _.output.namespaceObjects();
        i = 0;
        while (i < objs.len()) : (i += 1) {
            const pat_id = unsafe { objs.ptr.?[i].variable_pat };
            if (pat := unsafe { output_file.pats.get(@as(usize, pat_id)) }) {
                _.insertions.add(pat.end, Order.slot(), ByteBuf.fromSlice(": any"));
            }
        }
    }

    fn copyStatements(*_) {
        const output_file = _.output.file;
        let ambient_values = BytesList{};
        let output_identifiers = BytesList{};
        const used_pos = _.output.usedNames();
        let i: usize = 0;
        while (i < used_pos.len()) : (i += 1) {
            * = output_identifiers.insertUnique(_.output.word(used_pos.get(i).?));
        }

        let output_statements = VecBuf<U32Triple>{};
        const out_stmts = unsafe { output_file.stmts.slice() };
        i = 0;
        while (i < out_stmts.len) : (i += 1) {
            const st = out_stmts[i];
            if (orig := unsafe { _.mappings.original(st.start) }) {
                insertU32PairValueIfAbsent(*output_statements, orig.a, orig.b, st.start);
            }
            const am = _.output.afterModifiers(@as(StmtId, @intCast(i)));
            if (orig := unsafe { _.mappings.original(am) }) {
                insertU32PairValueIfAbsent(*output_statements, orig.a, orig.b, st.start);
            }
        }

        let top_level = VecBuf<u32>{};
        const out_body = unsafe { output_file.idsSlice(output_file.body) };
        i = 0;
        while (i < out_body.len) : (i += 1) {
            if (st := unsafe { output_file.stmts.get(@as(usize, out_body[i])) }) {
                top_level.push(st.start);
            }
        }

        const drop_exp_def = FLAG_EXPORT.unionWith(FLAG_DEFAULT);
        const drop_exp_def_const = drop_exp_def.unionWith(FLAG_CONST);
        let index: usize = 0;
        while (index < _.modules.len) : (index += 1) {
            if (!_.modules[index].present) continue;
            const module_ptr: *const Written! = unsafe { &_.modules[index] };
            const syntax = unsafe { module_ptr.syntax };
            const file = syntax.file;
            const stmt_lists = syntax.statementLists();
            let depth: usize = 0;
            while (depth < stmt_lists.len()) : (depth += 1) {
                const st_ids = unsafe { file.idsSlice(stmt_lists.get(depth).?) };
                let place: usize = 0;
                while (place < st_ids.len) : (place += 1) {
                    const id = st_ids[place];
                    const st = unsafe { file.stmts.get(@as(usize, id)) } ?? continue;
                    let text = ByteBuf{};
                    let has_text = false;
                    if (st.kind == .Import || st.kind == .ExportNamed || st.kind == .ExportStar) {
                        continue;
                    } else if (st.kind == .Enum && unsafe { _.linked.hasAmbientEnum(index, id) }) {
                        let is_emitted = false;
                        if (en := unsafe { file.enums.get(@as(usize, st.id)) }) {
                            is_emitted = unsafe { _.linked.emitted_enums.containsKey(@as(u32, @intCast(index)), en.name_pos) };
                        }
                        const body_txt = unsafe { module_ptr.statementText(id, if (is_emitted) drop_exp_def_const else drop_exp_def) };
                        text = ByteBuf.concat2("declare ", body_txt.slice());
                        has_text = true;
                    } else if (st.kind == .Var && depth == 0 && syntax.isTypeOnlyStatement(id)) {
                        let names = VecBuf<u32>{};
                        let v: u32 = 0;
                        while (v < st.span.len_val) : (v += 1) {
                            if (vd := unsafe { file.var_decls.get(@as(usize, st.span.start + v)) }) {
                                syntax.identifiers(vd.pat, *names);
                            }
                        }
                        let is_new = false;
                        let ni: usize = 0;
                        while (ni < names.len()) : (ni += 1) {
                            const w = syntax.word(names.get(ni).?);
                            let is_ref = output_identifiers.contains(w);
                            if (!is_ref) {
                                if (mt := unsafe { module_ptr.types }) {
                                    const mpath = unsafe { mt.path.slice() };
                                    let ri: usize = 0;
                                    while (ri < _.type_references.len) : (ri += 1) {
                                        if (bytesEql(_.type_references[ri].first, mpath) && bytesEql(_.type_references[ri].second, w)) {
                                            is_ref = true;
                                            break;
                                        }
                                    }
                                } else {
                                    is_ref = true;
                                }
                            }
                            if (is_ref && ambient_values.insertUnique(w)) is_new = true;
                        }
                        if (!is_new) continue;
                        text = unsafe { module_ptr.statementText(id, drop_exp_def) };
                        has_text = true;
                    } else if (st.kind == .Fn && unsafe { _.linked.hasAmbientSignature(index, id) }) {
                        continue;
                    } else if (unsafe { _.linked.hasReplacedStatement(index, id) }) {
                        continue;
                    } else if (st.kind == .Module && depth == 0) {
                        if (aug := unsafe { module_ptr.mergedAugmentationText(st) }) {
                            text = move aug;
                            has_text = true;
                        } else if (!syntax.isTypeOnlyStatement(id)) {
                            if (ns := unsafe { module_ptr.typesOfNamespace(id, FLAG_EXPORT) }) {
                                text = move ns;
                                has_text = true;
                            } else {
                                continue;
                            }
                        } else {
                            text = unsafe { module_ptr.statementText(id, drop_exp_def) };
                            has_text = true;
                        }
                    } else if (st.kind == .Module && depth > 0) {
                        continue;
                    } else if (syntax.isTypeOnlyStatement(id)) {
                        text = unsafe { module_ptr.statementText(id, drop_exp_def) };
                        has_text = true;
                    }
                    if (!has_text) continue;

                    const dirs = unsafe { file.comment_directives.slice() };
                    let is_ignored = false;
                    let di: usize = 0;
                    while (di < dirs.len) : (di += 1) {
                        if (syntax.afterTrivia(dirs[di].end) == st.start) {
                            is_ignored = true;
                            break;
                        }
                    }
                    if (is_ignored) {
                        const prefixed = ByteBuf.concat2("// @ts-ignore\n", text.slice());
                        text.~init();
                        text = move prefixed;
                    }

                    // Find next anchor
                    let next_anchor: u32? = null;
                    let p2 = place;
                    while (p2 < st_ids.len) : (p2 += 1) {
                        const nid = st_ids[p2];
                        const nst = unsafe { file.stmts.get(@as(usize, nid)) } ?? continue;
                        if (v := findU32PairValue(output_statements.slice(), @as(u32, @intCast(index)), nst.start)) {
                            next_anchor = v;
                            break;
                        }
                        if (v := findU32PairValue(output_statements.slice(), @as(u32, @intCast(index)), syntax.afterModifiers(nid))) {
                            next_anchor = v;
                            break;
                        }
                        if (nst.kind == .Var && !nst.span.isEmpty()) {
                            if (vd := unsafe { file.var_decls.get(@as(usize, nst.span.start)) }) {
                                if (pat := unsafe { file.pats.get(@as(usize, vd.pat)) }) {
                                    if (v := findU32PairValue(output_statements.slice(), @as(u32, @intCast(index)), pat.pos)) {
                                        next_anchor = v;
                                        break;
                                    }
                                }
                            }
                        }
                    }

                    if (na := next_anchor) {
                        let target_pos = na;
                        if (depth == 0 && top_level.len() > 0) {
                            const tl = top_level.slice();
                            let lo: usize = 0;
                            let hi: usize = tl.len;
                            while (lo < hi) {
                                const mid = lo + (hi - lo) / 2;
                                if (tl[mid] <= na) lo = mid + 1 else hi = mid;
                            }
                            const idx = if (lo > 0) lo - 1 else 0;
                            target_pos = tl[idx];
                        }
                        let is_sig = false;
                        if (st.kind == .Fn) {
                            if (f := unsafe { file.fns.get(@as(usize, st.id)) }) {
                                if (f.body.kind == .None && !unsafe { file.modifiersToFlags(file.stmtModifiers(id)) }.contains(FLAG_AMBIENT)) {
                                    is_sig = true;
                                }
                            }
                        }
                        if (is_sig) {
                            _.insertions.addLineInOrder(_.javascript, target_pos, Order.signature(), text.slice());
                        } else {
                            _.insertions.addLineBefore(_.javascript, target_pos, text.slice());
                        }
                    } else if (depth == 0) {
                        _.hoisted.appendSlice(text.slice());
                        _.hoisted.push('\n');
                    }
                }
            }
        }
    }

    fn copyDirectives(*_) {
        const entries = unsafe { _.mappings.entries.slice() };
        let by_original = VecBuf<U32Triple>{};
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            by_original.push(U32Triple{ a: entries[i].b, b: entries[i].c, c: entries[i].a });
        }
        // Sort by (source, original, generated)
        let bo = by_original.sliceMut();
        i = 1;
        while (i < bo.len) : (i += 1) {
            const key = bo[i];
            let j = i;
            while (j > 0 && (bo[j - 1].a > key.a
                || (bo[j - 1].a == key.a && bo[j - 1].b > key.b)
                || (bo[j - 1].a == key.a && bo[j - 1].b == key.b && bo[j - 1].c > key.c)))
            {
                bo[j] = bo[j - 1];
                j -= 1;
            }
            bo[j] = key;
        }

        let ignored = VecBuf<usize>{};
        let templates = VecBuf<UsizePair>{};
        const out_exprs = unsafe { _.output.file.exprs.slice() };
        i = 0;
        while (i < out_exprs.len) : (i += 1) {
            const pos_u = @as(usize, out_exprs[i].pos);
            if (pos_u < _.javascript.len && _.javascript[pos_u] == '`') {
                templates.push(UsizePair{ a: pos_u, b: @as(usize, out_exprs[i].end) });
            }
        }

        let index: usize = 0;
        while (index < _.modules.len) : (index += 1) {
            if (!_.modules[index].present) continue;
            const module_ptr: *const Written! = unsafe { &_.modules[index] };
            const syn = unsafe { module_ptr.syntax };
            const tr_slice = unsafe { module_ptr.type_ranges.slice() };
            const decl_slice = unsafe { module_ptr.declarations.slice() };
            const dirs = unsafe { syn.file.comment_directives.slice() };
            let di: usize = 0;
            while (di < dirs.len) : (di += 1) {
                if (isInside(tr_slice, dirs[di].start)) continue;
                const next = syn.afterTrivia(dirs[di].end);
                if (isInside(decl_slice, next)) continue;
                const idx_u32 = @as(u32, @intCast(index));
                let lo: usize = 0;
                let hi: usize = bo.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (bo[mid].a < idx_u32 || (bo[mid].a == idx_u32 && bo[mid].b < next)) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                const next_u = @as(usize, next);
                let end_of_line: u32 = @as(u32, @intCast(syn.text.len)); if (next_u < syn.text.len) { if (nl := indexOfChar(syn.text[next_u..syn.text.len], '\n')) { end_of_line = @as(u32, @intCast(next_u + nl)); } }
                let k = lo;
                while (k < bo.len && bo[k].a == idx_u32 && bo[k].b < end_of_line) : (k += 1) {
                    const gu = @as(usize, bo[k].c);
                    if (gu >= _.javascript.len || !isAsciiWhitespace(_.javascript[gu])) {
                        ignored.push(lineStart(_.javascript, gu));
                    }
                }
                if (lo < bo.len && bo[lo].a == idx_u32) {
                    ignored.push(lineStart(_.javascript, @as(usize, bo[lo].c)));
                }
            }

            let returned = VecBuf<u32>{};
            const fstmts = unsafe { syn.file.stmts.slice() };
            let si: usize = 0;
            while (si < fstmts.len) : (si += 1) {
                if (fstmts[si].kind == .Return && fstmts[si].id != ID_NONE) returned.push(fstmts[si].start);
            }
            const ostmts = unsafe { _.output.file.stmts.slice() };
            si = 0;
            while (si < ostmts.len) : (si += 1) {
                if (ostmts[si].kind == .Return && ostmts[si].id == ID_NONE) {
                    if (orig := unsafe { _.mappings.original(ostmts[si].start) }) {
                        if (orig.a == @as(u32, @intCast(index)) && u32SliceContains(returned.slice(), orig.b)) {
                            ignored.push(lineStart(_.javascript, @as(usize, ostmts[si].start)));
                        }
                    }
                }
            }
        }

        i = 0;
        while (i < entries.len) : (i += 1) {
            const src_u = @as(usize, entries[i].b);
            if (src_u < _.modules.len && (!_.modules[src_u].present || _.modules[src_u].isUnchecked())) {
                ignored.push(lineStart(_.javascript, @as(usize, entries[i].a)));
            }
        }

        const out_body = unsafe { _.output.file.idsSlice(_.output.file.body) };
        i = 0;
        while (i < out_body.len) : (i += 1) {
            const st = unsafe { _.output.file.stmts.get(@as(usize, out_body[i])) } ?? continue;
            if (st.kind != .Fn) continue;
            let lo: usize = 0;
            let hi: usize = entries.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (entries[mid].a < st.start) lo = mid + 1 else hi = mid;
            }
            if (lo < entries.len && entries[lo].a < st.loc.end) continue;
            let line = lineStart(_.javascript, @as(usize, st.start));
            const end_u = @as(usize, st.loc.end);
            while (line < end_u) {
                ignored.push(line);
                if (line < _.javascript.len) {
                    if (nl := indexOfChar(_.javascript[line.._.javascript.len], '\n')) {
                        line = line + nl + 1;
                    } else {
                        line = _.javascript.len;
                    }
                } else {
                    break;
                }
            }
        }

        sortAndDedupUsize(*ignored);
        i = 0;
        while (i < ignored.len()) : (i += 1) {
            const line = ignored.get(i).?;
            let indent: usize = 0;
            while (line + indent < _.javascript.len && (_.javascript[line + indent] == ' ' || _.javascript[line + indent] == '\t')) {
                indent += 1;
            }
            let min_tpl: UsizePair? = null;
            let t: usize = 0;
            while (t < templates.len()) : (t += 1) {
                const tp = templates.get(t).?;
                if (tp.a < line && line < tp.b) {
                    if (cur := min_tpl) {
                        if (tp.a < cur.a || (tp.a == cur.a && tp.b < cur.b)) min_tpl = tp;
                    } else {
                        min_tpl = tp;
                    }
                }
            }
            if (tp := min_tpl) {
                if (line > 0 && lineStart(_.javascript, line - 1) <= tp.a) {
                    _.insertions.add(@as(u32, @intCast(tp.a)), Order.directive(), ByteBuf.fromSlice("/* @ts-ignore */"));
                }
            } else {
                const at_u32 = @as(u32, @intCast(line + indent));
                _.insertions.addLineInOrder(_.javascript, at_u32, Order.directive(), "// @ts-ignore");
                let end_u: usize = _.javascript.len; if (line < _.javascript.len) { if (nl := indexOfChar(_.javascript[line.._.javascript.len], '\n')) { end_u = line + nl; } }
                _.insertions.ignoreAfterLineBreaks(at_u32, @as(u32, @intCast(end_u)));
            }
        }
    }

    fn copyMembers(*_) {
        const output_file = _.output.file;
        let output_members = VecBuf<U32Triple>{};
        let output_classes = VecBuf<U32Triple>{};
        let class_ends = VecBuf<U32Pair>{};

        const out_stmts = unsafe { output_file.stmts.slice() };
        let i: usize = 0;
        while (i < out_stmts.len) : (i += 1) {
            if (out_stmts[i].kind == .Class) class_ends.push(U32Pair{ a: out_stmts[i].id, b: out_stmts[i].loc.end });
        }
        const out_exprs = unsafe { output_file.exprs.slice() };
        i = 0;
        while (i < out_exprs.len) : (i += 1) {
            if (out_exprs[i].kind == .Class) class_ends.push(U32Pair{ a: out_exprs[i].id, b: out_exprs[i].end });
        }
        const out_classes = unsafe { output_file.classes.slice() };
        i = 0;
        while (i < out_classes.len) : (i += 1) {
            const cls = out_classes[i];
            if (orig := unsafe { _.mappings.original(_.output.classBodyPos(cls)) }) {
                let end_val: u32? = null;
                let ce: usize = 0;
                while (ce < class_ends.len()) : (ce += 1) {
                    const pair = class_ends.get(ce).?;
                    if (pair.a == @as(u32, @intCast(i))) {
                        end_val = pair.b;
                        break;
                    }
                }
                if (ev := end_val) {
                    if (ev > 0) insertU32PairValueIfAbsent(*output_classes, orig.a, orig.b, ev - 1);
                }
            }
            let m: u32 = 0;
            while (m < cls.members.len_val) : (m += 1) {
                const mem = unsafe { output_file.members.get(@as(usize, cls.members.start + m)) } ?? continue;
                const key = _.output.memberKey(mem);
                let orig = unsafe { _.mappings.original(key) };
                if (orig == null && key > 0) {
                    const bu = @as(usize, key - 1);
                    if (bu < _.javascript.len && _.javascript[bu] == ' ') {
                        orig = unsafe { _.mappings.original(key - 1) };
                    }
                }
                if (o := orig) insertU32PairValueIfAbsent(*output_members, o.a, o.b, mem.start);
            }
        }

        let index: usize = 0;
        while (index < _.modules.len) : (index += 1) {
            if (!_.modules[index].present) continue;
            const module_ptr: *const Written! = unsafe { &_.modules[index] };
            const syn = unsafe { module_ptr.syntax };
            const file = syn.file;
            const classes = unsafe { file.classes.slice() };
            let ci: usize = 0;
            while (ci < classes.len) : (ci += 1) {
                const cls = classes[ci];
                const close = findU32PairValue(output_classes.slice(), @as(u32, @intCast(index)), syn.classBodyPos(cls)) ?? continue;
                let m: u32 = 0;
                while (m < cls.members.len_val) : (m += 1) {
                    const mem = unsafe { file.members.get(@as(usize, cls.members.start + m)) } ?? continue;
                    const mkey = syn.memberKey(mem);
                    if (syn.isTypeOnlyMember(mem)) {
                        const txt = unsafe { module_ptr.text(mem.start, mem.loc.end) };
                        _.insertMemberLine(syn, cls, @as(usize, m), @as(u32, @intCast(index)), close, output_members.slice(), txt.slice());
                    } else if (mem.kind == .Property && findU32PairValue(output_members.slice(), @as(u32, @intCast(index)), mkey) == null && mem.ty != ID_NONE) {
                        const body = unsafe { module_ptr.text(mem.start, syn.typeSpan(mem.ty).b) };
                        const txt = ByteBuf.concat3("declare ", body.slice(), ";");
                        _.insertMemberLine(syn, cls, @as(usize, m), @as(u32, @intCast(index)), close, output_members.slice(), txt.slice());
                    }
                    if (mem.kind == .Constructor && mem.func != ID_NONE) {
                        if (ctor := unsafe { file.fns.get(@as(usize, mem.func)) }) {
                            let p: u32 = 0;
                            while (p < ctor.params.len_val) : (p += 1) {
                                const param = unsafe { file.params.get(@as(usize, ctor.params.start + p)) } ?? continue;
                                if (!param.flags.contains(FLAG_PARAMETER_PROPERTY)) continue;
                                const binding = syn.bindingSlot(param.pat, param.ty, param.flags.contains(FLAG_OPTIONAL)) ?? continue;
                                if (findU32PairValue(output_members.slice(), @as(u32, @intCast(index)), binding.key) == null) {
                                    const body = unsafe { module_ptr.text(param.pos, binding.end) };
                                    const txt = ByteBuf.concat3("declare ", body.slice(), ";");
                                    _.insertMemberLine(syn, cls, 0, @as(u32, @intCast(index)), close, output_members.slice(), txt.slice());
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    fn insertMemberLine(
        *_,
        syn: Syntax,
        cls: ClassDecl,
        place: usize,
        source_index: u32,
        close: u32,
        output_members: []const U32Triple,
        text: []const u8,
    ) {
        let next_pos: u32? = null;
        let p = place;
        while (p < cls.members.len()) : (p += 1) {
            const nm = unsafe { syn.file.members.get(@as(usize, cls.members.start + @as(u32, @intCast(p)))) } ?? continue;
            if (pos := findU32PairValue(output_members, source_index, syn.memberKey(nm))) {
                next_pos = pos;
                break;
            }
        }
        if (np := next_pos) {
            _.insertions.addLineBefore(_.javascript, np, text);
            return;
        }
        const close_u = @as(usize, close);
        const capped = if (close_u <= _.javascript.len) close_u else _.javascript.len;
        const before = _.javascript[lineStart(_.javascript, capped)..capped];
        const is_terminated = isBlank(before) || (before.len > 0 && (before[before.len - 1] == '{' || before[before.len - 1] == ';'));
        if (is_terminated) {
            _.insertions.addLineBefore(_.javascript, close, text);
        } else {
            const with_semi = ByteBuf.concat2(";", text);
            _.insertions.addLineBefore(_.javascript, close, with_semi.slice());
        }
    }

    fn finish(*_): TypedTextResult {
        const output_file = _.output.file;
        _.hoisted.appendSlice(unsafe { _.linked.hoisted.slice() });
        const body_ids = unsafe { output_file.idsSlice(output_file.body) };
        let first_start: u32? = null;
        let i: usize = 0;
        while (i < body_ids.len) : (i += 1) {
            const st = unsafe { output_file.stmts.get(@as(usize, body_ids[i])) } ?? continue;
            let is_dir = false;
            if (st.kind == .Expr) {
                if (e := unsafe { output_file.exprs.get(@as(usize, st.id)) }) {
                    if (e.kind == .String && _.output.parentheses(st.id).len == 0) is_dir = true;
                }
            }
            if (!is_dir) {
                first_start = st.start;
                break;
            }
        }
        if (fs := first_start) {
            _.insertions.add(fs, Order.line(), _.hoisted.take());
        }
        let text = _.insertions.apply(_.javascript);
        if (!_.hoisted.isEmpty() && !text.isEmpty() && !bytesEndsWith(text.slice(), "\n")) {
            return TypedTextResult{
                is_ok: false,
                error_val: TypedFilesError.noFinalLineBreak(),
            };
        }
        text.appendSlice(_.hoisted.slice());
        const has_default_export = _.output.hasDefaultExport();
        return TypedTextResult{
            is_ok: true,
            value: TypedText{
                text: move text,
                dropped_casts: _.dropped_casts,
                has_default_export: has_default_export,
                modules_of_untyped_values: unsafe { _.linked.modules_of_untyped_values.clone() },
                has_source: false,
                source: ByteBuf{},
            },
        };
    }

    ~init() {
        _.insertions.~init();
        _.hoisted.~init();
    }
}

fn findOutputExpr(syntax: Syntax, expr: ExprId, source: u32, output_expressions: []const ShapeExprEntry): ExprId? {
    const sk = syntax.shape(expr);
    let i: usize = 0;
    while (i < output_expressions.len) : (i += 1) {
        const e = output_expressions[i];
        if (e.shape == sk.shape && e.source == source && e.key == sk.key) return e.expr;
    }
    if (dot_key := syntax.nameOfDottedIndex(expr)) {
        i = 0;
        while (i < output_expressions.len) : (i += 1) {
            const e = output_expressions[i];
            if (e.shape == sk.shape && e.source == source && e.key == dot_key) return e.expr;
        }
    }
    return null;
}

// ============================================================================
// 9. Path Helpers, Source Map JSON, Checker ModuleTypes, & Driver Public APIs
// ============================================================================

fn parentPath(path: []const u8): ([]const u8)? {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            if (i > 0) return path[0..i];
            return null;
        }
    }
    return null;
}

fn absolute(directory: []const u8, path: []const u8): ByteBuf {
    let parts = VecBuf<[]const u8>{};
    if (!bytesStartsWith(path, "/")) {
        let pos: usize = 0;
        while (pos < directory.len) {
            let slash: usize = directory.len; if (idx := indexOfChar(directory[pos..directory.len], '/')) { slash = pos + idx; }
            const part = directory[pos..slash];
            if (part.len > 0) parts.push(part);
            if (slash == directory.len) break;
            pos = slash + 1;
        }
    }
    let pos: usize = 0;
    while (pos <= path.len) {
        let slash: usize = path.len; if (idx := indexOfChar(path[pos..path.len], '/')) { slash = pos + idx; }
        const part = path[pos..slash];
        if (part.len == 0 || bytesEql(part, ".")) {
            // skip
        } else if (bytesEql(part, "..")) {
            * = parts.pop();
        } else {
            parts.push(part);
        }
        if (slash == path.len) break;
        pos = slash + 1;
    }
    let out = ByteBuf{};
    out.push('/');
    let i: usize = 0;
    while (i < parts.len()) : (i += 1) {
        if (i > 0) out.push('/');
        out.appendSlice(parts.get(i).?);
    }
    return move out;
}

fn inside(directory: []const u8, path: []const u8): ([]const u8)? {
    const rest = bytesStripPrefix(path, directory) ?? return null;
    return bytesStripPrefix(rest, "/");
}

fn emittedDeclarationsPath(source: []const u8): ByteBuf? {
    if (bytesEndsWith(source, ".d.ts") || bytesEndsWith(source, ".d.mts") || bytesEndsWith(source, ".d.cts")) {
        return null;
    }
    if (stem := bytesStripSuffix(source, ".ts")) return ByteBuf.concat2(stem, ".d.ts");
    if (stem := bytesStripSuffix(source, ".tsx")) return ByteBuf.concat2(stem, ".d.ts");
    if (stem := bytesStripSuffix(source, ".mts")) return ByteBuf.concat2(stem, ".d.mts");
    if (stem := bytesStripSuffix(source, ".cts")) return ByteBuf.concat2(stem, ".d.cts");
    return null;
}

fn getRelativePathFromDirectory(from_dir: []const u8, to_path: []const u8): ByteBuf {
    let from_parts = VecBuf<[]const u8>{};
    let pos: usize = 0;
    while (pos < from_dir.len) {
        let slash: usize = from_dir.len; if (idx := indexOfChar(from_dir[pos..from_dir.len], '/')) { slash = pos + idx; }
        const part = from_dir[pos..slash];
        if (part.len > 0) from_parts.push(part);
        if (slash == from_dir.len) break;
        pos = slash + 1;
    }
    let to_parts = VecBuf<[]const u8>{};
    pos = 0;
    while (pos < to_path.len) {
        let slash: usize = to_path.len; if (idx := indexOfChar(to_path[pos..to_path.len], '/')) { slash = pos + idx; }
        const part = to_path[pos..slash];
        if (part.len > 0) to_parts.push(part);
        if (slash == to_path.len) break;
        pos = slash + 1;
    }
    let common: usize = 0;
    while (common < from_parts.len() && common < to_parts.len() && bytesEql(from_parts.get(common).?, to_parts.get(common).?)) {
        common += 1;
    }
    let out = ByteBuf{};
    let up = common;
    while (up < from_parts.len()) : (up += 1) {
        if (!out.isEmpty()) out.push('/');
        out.appendSlice("..");
    }
    let down = common;
    while (down < to_parts.len()) : (down += 1) {
        if (!out.isEmpty()) out.push('/');
        out.appendSlice(to_parts.get(down).?);
    }
    return move out;
}

// Minimal standalone JSON source map parser extracting sources, sourcesContent, and mappings.
pub struct SourceMapJson {
    sources: BytesList = BytesList{},
    sources_content: BytesList = BytesList{},
    has_mappings: bool = false,
    mappings: ByteBuf = ByteBuf{},

    ~init() {
        _.sources.~init();
        _.sources_content.~init();
        _.mappings.~init();
    }
}

fn skipJsonWs(data: []const u8, pos: usize): usize {
    let i = pos;
    while (i < data.len && (data[i] == ' ' || data[i] == '\t' || data[i] == '\n' || data[i] == '\r')) i += 1;
    return i;
}

fn parseJsonString(data: []const u8, start: usize, out: *ByteBuf): usize? {
    if (start >= data.len || data[start] != '"') return null;
    let i = start + 1;
    while (i < data.len) {
        const b = data[i];
        if (b == '"') return i + 1;
        if (b == '\\') {
            if (i + 1 >= data.len) return null;
            const esc = data[i + 1];
            switch (esc) {
                '"', '\\', '/' => { out.push(esc); i += 2; },
                'b' => { out.push(0x08); i += 2; },
                'f' => { out.push(0x0C); i += 2; },
                'n' => { out.push('\n'); i += 2; },
                'r' => { out.push('\r'); i += 2; },
                't' => { out.push('\t'); i += 2; },
                'u' => {
                    if (i + 6 > data.len) return null;
                    let code: u32 = 0;
                    let h: usize = 0;
                    while (h < 4) : (h += 1) {
                        const c = data[i + 2 + h];
                        let d: u32 = 0;
                        if (c >= '0' && c <= '9') d = @as(u32, c - '0')
                        else if (c >= 'a' && c <= 'f') d = @as(u32, c - 'a' + 10)
                        else if (c >= 'A' && c <= 'F') d = @as(u32, c - 'A' + 10)
                        else return null;
                        code = (code << 4) | d;
                    }
                    if (code < 0x80) {
                        out.push(@as(u8, @intCast(code)));
                    } else if (code < 0x800) {
                        out.push(@as(u8, @intCast(0xC0 | (code >> 6))));
                        out.push(@as(u8, @intCast(0x80 | (code & 0x3F))));
                    } else {
                        out.push(@as(u8, @intCast(0xE0 | (code >> 12))));
                        out.push(@as(u8, @intCast(0x80 | ((code >> 6) & 0x3F))));
                        out.push(@as(u8, @intCast(0x80 | (code & 0x3F))));
                    }
                    i += 6;
                },
                else => return null,
            }
        } else {
            out.push(b);
            i += 1;
        }
    }
    return null;
}

fn skipJsonValue(data: []const u8, start: usize): usize? {
    let i = skipJsonWs(data, start);
    if (i >= data.len) return null;
    const b = data[i];
    if (b == '"') {
        let dummy = ByteBuf{};
        return parseJsonString(data, i, *dummy);
    }
    if (b == '{') {
        i = skipJsonWs(data, i + 1);
        if (i < data.len && data[i] == '}') return i + 1;
        while (i < data.len) {
            let k = ByteBuf{};
            i = parseJsonString(data, i, *k) ?? return null;
            i = skipJsonWs(data, i);
            if (i >= data.len || data[i] != ':') return null;
            i = skipJsonValue(data, i + 1) ?? return null;
            i = skipJsonWs(data, i);
            if (i >= data.len) return null;
            if (data[i] == '}') return i + 1;
            if (data[i] != ',') return null;
            i = skipJsonWs(data, i + 1);
        }
        return null;
    }
    if (b == '[') {
        i = skipJsonWs(data, i + 1);
        if (i < data.len && data[i] == ']') return i + 1;
        while (i < data.len) {
            i = skipJsonValue(data, i) ?? return null;
            i = skipJsonWs(data, i);
            if (i >= data.len) return null;
            if (data[i] == ']') return i + 1;
            if (data[i] != ',') return null;
            i = skipJsonWs(data, i + 1);
        }
        return null;
    }
    while (i < data.len && data[i] != ',' && data[i] != '}' && data[i] != ']' && !isAsciiWhitespace(data[i])) i += 1;
    return i;
}

fn parseJsonStringArray(data: []const u8, start: usize, out: *BytesList): usize? {
    let i = skipJsonWs(data, start);
    if (i >= data.len || data[i] != '[') return skipJsonValue(data, i);
    i = skipJsonWs(data, i + 1);
    if (i < data.len && data[i] == ']') return i + 1;
    while (i < data.len) {
        if (data[i] == '"') {
            let s = ByteBuf{};
            i = parseJsonString(data, i, *s) ?? return null;
            out.push(move s);
        } else {
            i = skipJsonValue(data, i) ?? return null;
            out.pushSlice("");
        }
        i = skipJsonWs(data, i);
        if (i >= data.len) return null;
        if (data[i] == ']') return i + 1;
        if (data[i] != ',') return null;
        i = skipJsonWs(data, i + 1);
    }
    return null;
}

fn parseSourceMapJson(data: []const u8): SourceMapJson? {
    let i = skipJsonWs(data, 0);
    if (i >= data.len || data[i] != '{') return null;
    i = skipJsonWs(data, i + 1);
    if (i < data.len && data[i] == '}') return SourceMapJson{};
    let map = SourceMapJson{};
    while (i < data.len) {
        let key = ByteBuf{};
        i = parseJsonString(data, i, *key) ?? return null;
        i = skipJsonWs(data, i);
        if (i >= data.len || data[i] != ':') return null;
        i = skipJsonWs(data, i + 1);
        if (bytesEql(key.slice(), "sources")) {
            i = parseJsonStringArray(data, i, *map.sources) ?? return null;
        } else if (bytesEql(key.slice(), "sourcesContent")) {
            i = parseJsonStringArray(data, i, *map.sources_content) ?? return null;
        } else if (bytesEql(key.slice(), "mappings") && i < data.len && data[i] == '"') {
            map.mappings.clear();
            i = parseJsonString(data, i, *map.mappings) ?? return null;
            map.has_mappings = true;
        } else {
            i = skipJsonValue(data, i) ?? return null;
        }
        i = skipJsonWs(data, i);
        if (i >= data.len) return null;
        if (data[i] == '}') return move map;
        if (data[i] != ',') return null;
        i = skipJsonWs(data, i + 1);
    }
    return null;
}

fn isKnownModulePath(bundle: Bundle, path: []const u8): bool {
    let i: usize = 0;
    while (i < bundle.modules.len) : (i += 1) {
        if (bytesEql(bundle.modules[i].path.slice(), path)) return true;
    }
    return false;
}

fn addTypesBySourceMap(
    path: []const u8,
    javascript: []const u8,
    source_map_bytes: []const u8,
    bundle: Bundle,
): TypedTextResult {
    const sm_opt = parseSourceMapJson(source_map_bytes);
    if (sm_opt == null) {
        return TypedTextResult{
            is_ok: false,
            error_val: TypedFilesError.sourceMapNotJson(),
        };
    }
    const sm = sm_opt.?;
    if (sm.sources.len() != sm.sources_content.len()) {
        return TypedTextResult{
            is_ok: false,
            error_val: TypedFilesError.sourceMapWithoutSources(),
        };
    }
    if (!sm.has_mappings) {
        return TypedTextResult{
            is_ok: false,
            error_val: TypedFilesError.sourceMapWithoutMappings(),
        };
    }
    const dir_end = lastIndexOfChar(path, '/') ?? 0;
    const directory = path[0..dir_end];

    let resolved_paths = BytesList{};
    let i: usize = 0;
    while (i < sm.sources.len()) : (i += 1) {
        const src = sm.sources.at(i);
        let cur_dir: ([]const u8)? = directory;
        let matched: ByteBuf? = null;
        while (d := cur_dir) {
            const candidate = absolute(d, src);
            if (isKnownModulePath(bundle, candidate.slice())) {
                matched = move candidate;
                break;
            }
            cur_dir = parentPath(d);
        }
        if (m := matched) {
            resolved_paths.push(move m);
        } else {
            resolved_paths.push(absolute(directory, src));
        }
    }

    let sources = VecBuf<Source>{};
    i = 0;
    while (i < resolved_paths.len()) : (i += 1) {
        sources.push(Source{
            path: resolved_paths.at(i),
            text: sm.sources_content.at(i),
        });
    }

    let typed_res = addTypes(path, javascript, sm.mappings.slice(), sources.slice(), bundle);
    if (typed_res.is_ok && resolved_paths.len() > 0 && isKnownModulePath(bundle, resolved_paths.at(0))) {
        typed_res.value.has_source = true;
        typed_res.value.source = ByteBuf.fromSlice(resolved_paths.at(0));
    }
    return move typed_res;
}

// ============================================================================
// 10. Checker / Services Standalone Interface & moduleTypes Extraction
// ============================================================================

pub enum NodeKind: u8 {
    Other,
    VariableDeclarationList,
    VariableStatement,
    VariableDeclaration,
    BindingElement,
    ObjectBindingPattern,
    ArrayBindingPattern,
    NamedImports,
    ImportClause,
    ImportDeclaration,
    ExportAssignment,
}

pub enum ChildSlot: u8 {
    Name,
}

pub enum SymbolOp: u8 {
    Aliased,
}

pub enum SymbolTableKind: u8 {
    ExportsOfModule,
}

pub const SYM_FLAG_ALIAS: u32 = 1 << 0;
pub const SYM_FLAG_TYPE: u32 = 1 << 1;
pub const SYM_FLAG_ENUM: u32 = 1 << 2;

pub const TYPE_FLAG_STRING_LITERAL: u32 = 1 << 0;
pub const TYPE_FLAG_NUMBER_LITERAL: u32 = 1 << 1;
pub const TYPE_FLAG_BIG_INT_LITERAL: u32 = 1 << 2;
pub const TYPE_FLAG_INTRINSIC: u32 = 1 << 3;
pub const TYPE_FLAG_UNIQUE_ES_SYMBOL: u32 = 1 << 4;
pub const TYPE_FLAG_ENUM_LITERAL: u32 = 1 << 5;

pub const TYPE_FMT_DEFAULT: u32 = 0;
pub const TYPE_FMT_NO_TRUNCATION: u32 = 1 << 0;

pub struct NodeRef {
    file: FileId = 0,
    node: NodeId = NODE_FILE,
}

pub struct SymbolInfo {
    flags: u32 = 0,
    name: []const u8 = "",
}

pub struct CheckerModule {
    kind: FileKindTag = .Code,
    is_lib_file: bool = false,
    is_module_file: bool = true,
    is_from_external_library: bool = false,
    language_file_name: ByteBuf = ByteBuf{},
    hir: HirFile = HirFile{},

    ~init() {
        _.language_file_name.~init();
        _.hir.~init();
    }
}

pub struct Services {
    symbol_flags: VecBuf<u32> = VecBuf<u32>{},
    symbol_names: BytesList = BytesList{},
    aliased_targets: VecBuf<SymbolRef> = VecBuf<SymbolRef>{},
    node_parents: VecBuf<NodeId> = VecBuf<NodeId>{},
    node_kinds: VecBuf<NodeKind> = VecBuf<NodeKind>{},
    node_name_children: VecBuf<NodeId> = VecBuf<NodeId>{},
    node_texts: BytesList = BytesList{},
    node_spans: VecBuf<U32Pair> = VecBuf<U32Pair>{},
    node_symbols: VecBuf<SymbolRef> = VecBuf<SymbolRef>{},
    node_types: VecBuf<TypeId> = VecBuf<TypeId>{},
    type_flags_arr: VecBuf<u32> = VecBuf<u32>{},
    type_strings: BytesList = BytesList{},
    fn_signatures: VecBuf<SignatureId> = VecBuf<SignatureId>{},
    sig_returns: VecBuf<TypeId> = VecBuf<TypeId>{},
    module_exports: VecBuf<SymbolRef> = VecBuf<SymbolRef>{},
    symbol_decl_files: VecBuf<FileId> = VecBuf<FileId>{},
    symbol_decl_nodes: VecBuf<NodeId> = VecBuf<NodeId>{},

    fn symbolOp(op: SymbolOp, symbol: SymbolRef): SymbolRef? {
        * = op;
        const v = _.aliased_targets.get(@as(usize, symbol)) ?? return null;
        if (v == ID_NONE) return null;
        return v;
    }

    fn symbolInfo(symbol: SymbolRef): SymbolInfo {
        const idx = @as(usize, symbol);
        return SymbolInfo{
            flags: _.symbol_flags.get(idx) ?? 0,
            name: if (idx < _.symbol_names.len()) _.symbol_names.at(idx) else "",
        };
    }

    fn firstDeclaration(symbol: SymbolRef): NodeRef? {
        const idx = @as(usize, symbol);
        const f = _.symbol_decl_files.get(idx) ?? return null;
        const n = _.symbol_decl_nodes.get(idx) ?? return null;
        if (f == ID_NONE) return null;
        return NodeRef{ file: f, node: n };
    }

    fn nodeParent(nr: NodeRef): NodeId {
        return _.node_parents.get(@as(usize, nr.node)) ?? NODE_FILE;
    }

    fn nodeKind(nr: NodeRef): NodeKind {
        return _.node_kinds.get(@as(usize, nr.node)) ?? .Other;
    }

    fn nodeChild(nr: NodeRef, slot: ChildSlot): NodeId {
        * = slot;
        return _.node_name_children.get(@as(usize, nr.node)) ?? NODE_FILE;
    }

    fn nodeText(nr: NodeRef): []const u8 {
        const idx = @as(usize, nr.node);
        if (idx >= _.node_texts.len()) return "";
        return _.node_texts.at(idx);
    }

    fn nodeSpan(nr: NodeRef): U32Pair {
        return _.node_spans.get(@as(usize, nr.node)) ?? U32Pair{};
    }

    fn symbolAtLocation(nr: NodeRef): SymbolRef? {
        const v = _.node_symbols.get(@as(usize, nr.node)) ?? return null;
        if (v == ID_NONE) return null;
        return v;
    }

    fn typeAtLocation(nr: NodeRef): TypeId {
        return _.node_types.get(@as(usize, nr.node)) ?? 0;
    }

    fn typeFlags(ty: TypeId): u32 {
        return _.type_flags_arr.get(@as(usize, ty)) ?? 0;
    }

    fn typeToString(ty: TypeId, flags: u32): []const u8 {
        * = flags;
        const idx = @as(usize, ty);
        if (idx >= _.type_strings.len()) return "";
        return _.type_strings.at(idx);
    }

    fn signatureFromDeclaration(nr: NodeRef): SignatureId? {
        const v = _.fn_signatures.get(@as(usize, nr.node)) ?? return null;
        if (v == ID_NONE) return null;
        return v;
    }

    fn returnTypeOfSignature(sig: SignatureId): TypeId {
        return _.sig_returns.get(@as(usize, sig)) ?? 0;
    }

    fn exportsOfModule(symbol: SymbolRef): []const SymbolRef {
        * = symbol;
        return _.module_exports.slice();
    }

    fn resolveModuleName(specifier: []const u8): FileId? {
        * = specifier;
        return null;
    }

    ~init() {
        _.symbol_flags.~init();
        _.symbol_names.~init();
        _.aliased_targets.~init();
        _.node_parents.~init();
        _.node_kinds.~init();
        _.node_name_children.~init();
        _.node_texts.~init();
        _.node_spans.~init();
        _.node_symbols.~init();
        _.node_types.~init();
        _.type_flags_arr.~init();
        _.type_strings.~init();
        _.fn_signatures.~init();
        _.sig_returns.~init();
        _.module_exports.~init();
        _.symbol_decl_files.~init();
        _.symbol_decl_nodes.~init();
    }
}

pub struct Checker {
    modules_ptr: ([*]CheckerModule!)? = null,
    modules_len: usize = 0,
    services: Services = Services{},

    fn moduleCount(): usize { return _.modules_len; }

    fn moduleAt(file: FileId): *const CheckerModule! {
        return unsafe { &_.modules_ptr.?[@as(usize, file)] };
    }

    ~init() {
        if (p := _.modules_ptr) {
            let i: usize = 0;
            while (i < _.modules_len) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.modules_len]); }
            _.modules_ptr = null;
            _.modules_len = 0;
        }
        _.services.~init();
    }
}

fn isProjectSource(checker: *const Checker, file: FileId): bool {
    if (@as(usize, file) >= checker.moduleCount()) return false;
    const mod = checker.moduleAt(file);
    const kind = unsafe { mod.kind };
    const ok_kind = kind == .Code || (kind == .Declaration && unsafe { !mod.is_lib_file && mod.is_module_file });
    return ok_kind && kind != .Js && unsafe { !mod.is_from_external_library };
}

fn isSourcePath(source_paths: *const BytesList, source_flags: []const bool, file: FileId): ([]const u8)? {
    const idx = @as(usize, file);
    if (idx >= source_flags.len || !source_flags[idx]) return null;
    return source_paths.at(idx);
}

fn isAliasMergedWithType(services: *const Services, symbol: SymbolRef): bool {
    const fl = services.symbolInfo(symbol).flags;
    return (fl & SYM_FLAG_ALIAS) != 0 && (fl & SYM_FLAG_TYPE) != 0;
}

fn aliasMergedWithType(services: *const Services, symbol: SymbolRef): SymbolRef? {
    if (isAliasMergedWithType(services, symbol)) return symbol;
    if (aliased := services.symbolOp(.Aliased, symbol)) {
        if (isAliasMergedWithType(services, aliased)) return aliased;
    }
    return null;
}

fn targetOfDeclaration(
    services: *const Services,
    source_paths: *const BytesList,
    source_flags: []const bool,
    declaration: NodeRef,
): Target? {
    const path = isSourcePath(source_paths, source_flags, declaration.file) ?? return null;
    if (declaration.node == NODE_FILE) return Target.module(path);
    let node = declaration.node;
    while (true) {
        const parent = services.nodeParent(NodeRef{ file: declaration.file, node: node });
        if (parent == NODE_FILE) break;
        const pk = services.nodeKind(NodeRef{ file: declaration.file, node: parent });
        if (pk == .VariableDeclarationList
            || pk == .VariableStatement
            || pk == .VariableDeclaration
            || pk == .BindingElement
            || pk == .ObjectBindingPattern
            || pk == .ArrayBindingPattern
            || pk == .NamedImports
            || pk == .ImportClause
            || pk == .ImportDeclaration)
        {
            node = parent;
        } else {
            return null;
        }
    }
    if (services.nodeKind(declaration) == .ExportAssignment) {
        return Target.declaration(path, "default");
    }
    const name_node = services.nodeChild(declaration, .Name);
    const name = services.nodeText(NodeRef{ file: declaration.file, node: name_node });
    if (name.len == 0) return null;
    return Target.declaration(path, name);
}

fn targetDeclaredBy(
    services: *const Services,
    source_paths: *const BytesList,
    source_flags: []const bool,
    symbol: SymbolRef,
): Target? {
    const decl = services.firstDeclaration(symbol) ?? return null;
    return targetOfDeclaration(services, source_paths, source_flags, decl);
}

fn targetOf(
    services: *const Services,
    source_paths: *const BytesList,
    source_flags: []const bool,
    symbol: SymbolRef,
): Target? {
    const aliased = services.symbolOp(.Aliased, symbol);
    if (al := aliased) {
        if (isAliasMergedWithType(services, al)) {
            if (behind := services.symbolOp(.Aliased, al)) {
                if (t := targetDeclaredBy(services, source_paths, source_flags, behind)) return move t;
            }
        }
        if (t := targetDeclaredBy(services, source_paths, source_flags, al)) return move t;
    }
    return targetDeclaredBy(services, source_paths, source_flags, symbol);
}

fn noteSymbolRef(
    services: *const Services,
    source_paths: *const BytesList,
    source_flags: []const bool,
    file: FileId,
    at: u32,
    symbol: SymbolRef,
    is_head: bool,
    is_own_type: bool,
    references: *RefTargetList,
    globals: *VecBuf<u32>,
    locals: *VecBuf<U32Pair>,
) {
    const target_opt = if (is_own_type)
        targetDeclaredBy(services, source_paths, source_flags, symbol)
    else
        targetOf(services, source_paths, source_flags, symbol);
    if (target := target_opt) {
        references.push(at, move target);
    } else if (is_head) {
        if (decl := services.firstDeclaration(symbol)) {
            if (isSourcePath(source_paths, source_flags, decl.file) == null) {
                globals.push(at);
            } else if (decl.file == file) {
                const name_node = services.nodeChild(decl, .Name);
                const sp = services.nodeSpan(NodeRef{ file: file, node: name_node });
                locals.push(U32Pair{ a: at, b: sp.a });
            }
        }
    }
}

pub fn moduleTypes(checker: *Checker, file: FileId): ModuleTypes? {
    if (!isProjectSource(checker, file)) return null;
    const count = checker.moduleCount();
    let source_paths = BytesList{};
    let source_flags = VecBuf<bool>{};
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        const fid = @as(FileId, @intCast(idx));
        if (isProjectSource(checker, fid)) {
            source_flags.push(true);
            source_paths.pushSlice(unsafe { checker.moduleAt(fid).language_file_name.slice() });
        } else {
            source_flags.push(false);
            source_paths.pushSlice("");
        }
    }
    const mod_ptr = checker.moduleAt(file);
    const hir_ptr: *const HirFile! = unsafe { &mod_ptr.hir };
    const hir_text = unsafe { hir_ptr.text.slice() };
    const syn = Syntax{ file: hir_ptr, text: hir_text };
    const type_ranges = syn.typeRanges();
    const path = isSourcePath(&source_paths, source_flags.slice(), file) ?? return null;

    let references = RefTargetList{};
    let globals = VecBuf<u32>{};
    let locals = VecBuf<U32Pair>{};
    const services: *const Services = &checker.services;

    const names = unsafe { hir_ptr.names.slice() };
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        const nr = NodeRef{ file: file, node: unsafe { hir_ptr.nameNode(@as(NameId, @intCast(i))) } };
        const sym = services.symbolAtLocation(nr) ?? continue;
        const next_qual = i + 1 < names.len && names[i + 1].isQualified();
        const is_whole = !names[i].isQualified() && !next_qual;
        const merged_sym = if (is_whole) aliasMergedWithType(services, sym) else null;
        noteSymbolRef(
            services,
            &source_paths,
            source_flags.slice(),
            file,
            names[i].pos(),
            merged_sym ?? sym,
            !names[i].isQualified(),
            merged_sym != null,
            *references,
            *globals,
            *locals,
        );
    }

    const exprs = unsafe { hir_ptr.exprs.slice() };
    i = 0;
    while (i < exprs.len) : (i += 1) {
        if (!isInside(type_ranges.slice(), exprs[i].pos)) continue;
        let at: u32 = 0;
        if (exprs[i].kind == .Ident) {
            at = exprs[i].pos;
        } else if (exprs[i].kind == .Dot) {
            at = unsafe { hir_ptr.namePos(@as(ExprId, @intCast(i))) };
        } else {
            continue;
        }
        if (sym := services.symbolAtLocation(NodeRef{ file: file, node: unsafe { hir_ptr.exprNode(@as(ExprId, @intCast(i))) } })) {
            noteSymbolRef(
                services,
                &source_paths,
                source_flags.slice(),
                file,
                at,
                sym,
                exprs[i].kind == .Ident,
                false,
                *references,
                *globals,
                *locals,
            );
        }
    }

    let enum_objects = VecBuf<u32>{};
    i = 0;
    while (i < exprs.len) : (i += 1) {
        if (exprs[i].kind != .Dot) continue;
        const obj = unsafe { hir_ptr.exprs.get(@as(usize, exprs[i].id)) } ?? continue;
        if (obj.kind != .Ident) continue;
        const sym = services.symbolAtLocation(NodeRef{ file: file, node: unsafe { hir_ptr.exprNode(exprs[i].id) } }) ?? continue;
        const aliased = services.symbolOp(.Aliased, sym) ?? sym;
        if ((services.symbolInfo(aliased).flags & SYM_FLAG_ENUM) != 0) {
            if (target := targetOf(services, &source_paths, source_flags.slice(), sym)) {
                references.push(obj.pos, move target);
                enum_objects.push(obj.pos);
            }
        }
    }

    let exports = ExportTargetList{};
    if (mod_sym := services.symbolAtLocation(NodeRef{ file: file, node: NODE_FILE })) {
        const exp_syms = services.exportsOfModule(mod_sym);
        i = 0;
        while (i < exp_syms.len) : (i += 1) {
            const exported = exp_syms[i];
            const ename = services.symbolInfo(exported).name;
            const val_target = targetOf(services, &source_paths, source_flags.slice(), exported);
            let merged_target: Target? = null;
            if (ms := aliasMergedWithType(services, exported)) {
                if (mt := targetDeclaredBy(services, &source_paths, source_flags.slice(), ms)) {
                    let same = false;
                    if (vt := val_target) {
                        if (vt.eql(mt)) same = true;
                    }
                    if (!same) merged_target = move mt;
                }
            }
            if (mt := merged_target) exports.push(ByteBuf.fromSlice(ename), move mt);
            if (vt := val_target) exports.push(ByteBuf.fromSlice(ename), move vt);
        }
    }

    let constants = OffsetBytesList{};
    const body_ids = unsafe { hir_ptr.idsSlice(hir_ptr.body) };
    const names_nothing = TYPE_FLAG_STRING_LITERAL | TYPE_FLAG_NUMBER_LITERAL | TYPE_FLAG_BIG_INT_LITERAL | TYPE_FLAG_INTRINSIC;
    i = 0;
    while (i < body_ids.len) : (i += 1) {
        const st = unsafe { hir_ptr.stmts.get(@as(usize, body_ids[i])) } ?? continue;
        if (st.kind != .Var) continue;
        let v: u32 = 0;
        while (v < st.span.len_val) : (v += 1) {
            const vid = st.span.start + v;
            const vd = unsafe { hir_ptr.var_decls.get(@as(usize, vid)) } ?? continue;
            if (vd.kind != .Const || vd.ty != ID_NONE || vd.flags.contains(FLAG_AMBIENT)) continue;
            const pat = unsafe { hir_ptr.pats.get(@as(usize, vd.pat)) } ?? continue;
            if (pat.kind != .Ident) continue;
            const ty = services.typeAtLocation(NodeRef{ file: file, node: unsafe { hir_ptr.varNode(vid) } });
            const tflags = services.typeFlags(ty);
            if ((tflags & TYPE_FLAG_UNIQUE_ES_SYMBOL) != 0) {
                constants.push(pat.pos, ByteBuf.fromSlice("unique symbol"));
            } else if ((tflags & names_nothing) != 0 && (tflags & TYPE_FLAG_ENUM_LITERAL) == 0) {
                const s = services.typeToString(ty, TYPE_FMT_DEFAULT | TYPE_FMT_NO_TRUNCATION);
                constants.push(pat.pos, ByteBuf.fromSlice(s));
            }
        }
    }

    let functions_returning_undefined = VecBuf<u32>{};
    const fns = unsafe { hir_ptr.fns.slice() };
    i = 0;
    while (i < fns.len) : (i += 1) {
        if (fns[i].ret == ID_NONE && Syntax.hasJavascript(fns[i])) {
            if (sig := services.signatureFromDeclaration(NodeRef{ file: file, node: unsafe { hir_ptr.fnNode(@as(FnId, @intCast(i))) } })) {
                if (services.returnTypeOfSignature(sig) == TYPE_UNDEFINED) {
                    functions_returning_undefined.push(Syntax.functionKey(fns[i]));
                }
            }
        }
    }

    let augmented_modules = OffsetBytesList{};
    i = 0;
    while (i < body_ids.len) : (i += 1) {
        const st = unsafe { hir_ptr.stmts.get(@as(usize, body_ids[i])) } ?? continue;
        if (st.kind != .Module) continue;
        const md = unsafe { hir_ptr.modules.get(@as(usize, st.id)) } ?? continue;
        if (md.name_kind != .String) continue;
        const w = syn.word(md.name_pos);
        if (w.len >= 2) {
            const spec = w[1..w.len - 1];
            if (rf := services.resolveModuleName(spec)) {
                if (rp := isSourcePath(&source_paths, source_flags.slice(), rf)) {
                    augmented_modules.push(st.start, ByteBuf.fromSlice(rp));
                }
            }
        }
    }

    return ModuleTypes{
        path: ByteBuf.fromSlice(path),
        text: ByteBuf.fromSlice(hir_text),
        references: move references,
        enum_objects: move enum_objects,
        exports: move exports,
        constants: move constants,
        functions_returning_undefined: move functions_returning_undefined,
        globals: move globals,
        augmented_modules: move augmented_modules,
        locals: move locals,
        emitted_declarations: ByteBuf{},
    };
}

// ============================================================================
// 11. Driver Public APIs (Output, TypedFiles, buildTypedFiles, annotateImplicitAny)
// ============================================================================

pub struct Output {
    path: []const u8 = "",
    javascript: []const u8 = "",
    source_map: []const u8 = "",
    entry_point: ([]const u8)? = null,
}

pub struct Diagnostic {
    path: []const u8 = "",
    code: u32 = 0,
    end: u32 = 0,
}

pub struct TypedFiles {
    modules_of_untyped_values: BytesList = BytesList{},
    typed: BytesPairList = BytesPairList{},
    declarations_while_checked: BytesPairList = BytesPairList{},
    dropped_casts: usize = 0,

    ~init() {
        _.modules_of_untyped_values.~init();
        _.typed.~init();
        _.declarations_while_checked.~init();
    }
}

pub struct TypedFilesResult {
    is_ok: bool = false,
    value: TypedFiles = TypedFiles{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.value.~init();
        _.error_val.~init();
    }
}

pub struct TypedOutputItem {
    path: ByteBuf = ByteBuf{},
    typed: TypedText = TypedText{},

    ~init() {
        _.path.~init();
        _.typed.~init();
    }
}

pub struct TypedOutputList {
    ptr: ([*]TypedOutputItem!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, move path: ByteBuf, move typed: TypedText) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(TypedOutputItem, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(TypedOutputItem, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = TypedOutputItem{ path: move path, typed: move typed }; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct TypedOutputsResult {
    is_ok: bool = false,
    items: TypedOutputList = TypedOutputList{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.items.~init();
        _.error_val.~init();
    }
}

pub struct RewrittenResult {
    is_ok: bool = false,
    text: ByteBuf = ByteBuf{},
    error_val: TypedFilesError = TypedFilesError{},

    ~init() {
        _.text.~init();
        _.error_val.~init();
    }
}

pub fn tsconfigOfSources(outputs: []const Output, modules: []const ModuleTypes): ByteBuf? {
    let source: ([]const u8)? = null;
    let i: usize = 0;
    while (i < outputs.len) : (i += 1) {
        if (ep := outputs[i].entry_point) {
            source = ep;
            break;
        }
    }
    if (source == null && modules.len > 0) source = modules[0].path.slice();
    const s = source ?? return null;
    return tsconfigOfPackage(s);
}

pub fn tsconfigOfPackage(source: []const u8): ByteBuf? {
    const dir = parentPath(source) ?? return null;
    return ByteBuf.concat2(dir, "/tsconfig.json");
}

pub fn emittedDeclarationsOf(modules: []const ModuleTypes, sources: *const BytesList): BytesPairList {
    let out = BytesPairList{};
    let i: usize = 0;
    while (i < modules.len) : (i += 1) {
        if (modules[i].emitted_declarations.isEmpty()) continue;
        const mpath = modules[i].path.slice();
        if (!sources.contains(mpath)) continue;
        if (ep := emittedDeclarationsPath(mpath)) {
            out.push(move ep, modules[i].emitted_declarations.clone());
        }
    }
    return move out;
}

pub struct ReplacementItem {
    start: usize = 0,
    end: usize = 0,
    specifier: ByteBuf = ByteBuf{},

    ~init() { _.specifier.~init(); }
}

pub struct ReplacementList {
    ptr: ([*]ReplacementItem!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }

    fn push(*_, start: usize, end: usize, move specifier: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let mem = std.heap.page_allocator.alloc(ReplacementItem, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(ReplacementItem, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr;
                _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = ReplacementItem{ start: start, end: end, specifier: move specifier }; }
        _.len_val += 1;
    }

    fn sortAndDedup(*_) {
        if (_.len_val < 2) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) {
                const a_s = unsafe { _.ptr.?[j - 1].start };
                const b_s = unsafe { _.ptr.?[j].start };
                let gt = a_s > b_s;
                if (a_s == b_s) {
                    const a_e = unsafe { _.ptr.?[j - 1].end };
                    const b_e = unsafe { _.ptr.?[j].end };
                    if (a_e > b_e) gt = true
                    else if (a_e == b_e) gt = bytesCmp(unsafe { _.ptr.?[j - 1].specifier.slice() }, unsafe { _.ptr.?[j].specifier.slice() }) > 0;
                }
                if (!gt) break;
                unsafe {
                    const tmp = _.ptr.?[j - 1];
                    _.ptr.?[j - 1] = _.ptr.?[j];
                    _.ptr.?[j] = tmp;
                }
                j -= 1;
            }
        }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.len_val) : (read += 1) {
            const same = unsafe {
                _.ptr.?[read].start == _.ptr.?[write - 1].start
                    && _.ptr.?[read].end == _.ptr.?[write - 1].end
                    && bytesEql(_.ptr.?[read].specifier.slice(), _.ptr.?[write - 1].specifier.slice())
            };
            if (!same) {
                if (write != read) {
                    unsafe {
                        _.ptr.?[write].~init();
                        _.ptr.?[write] = _.ptr.?[read];
                        _.ptr.?[read].specifier.ptr = null;
                        _.ptr.?[read].specifier.len_val = 0;
                        _.ptr.?[read].specifier.cap_val = 0;
                    }
                }
                write += 1;
            } else {
                unsafe { _.ptr.?[read].~init(); }
            }
        }
        _.len_val = write;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn importTypedOutputs(typed_path: []const u8, text: []const u8, outputs: []const Output): RewrittenResult {
    if (outputs.len < 2) {
        return RewrittenResult{ is_ok: true, text: ByteBuf.fromSlice(text) };
    }
    const session = Session.create();
    let atoms = Interner{};
    let parsed = parse(&session, *atoms, typed_path, text);
    if (!parsed.is_ok) {
        return RewrittenResult{ is_ok: false, error_val: move parsed.error_val };
    }
    const directory = parentPath(typed_path) ?? "/";
    let replacements = ReplacementList{};
    const uses = parsed.file.specifier_uses.slice();
    let i: usize = 0;
    while (i < uses.len) : (i += 1) {
        const spec = atoms.bytes(uses[i].spec);
        if (!bytesStartsWith(spec, "./") && !bytesStartsWith(spec, "../")) continue;
        const target = absolute(directory, spec);
        let found_out = false;
        let o: usize = 0;
        while (o < outputs.len) : (o += 1) {
            if (bytesEql(outputs[o].path, target.slice())) {
                found_out = true;
                break;
            }
        }
        if (!found_out) continue;
        const start = @as(usize, uses[i].pos) + 1;
        if (start + spec.len > text.len) continue;
        if (!bytesEql(text[start..start + spec.len], spec)) continue;
        if (tp := typedPathBeside(spec)) {
            replacements.push(start, start + spec.len, move tp);
        }
    }
    replacements.sortAndDedup();
    let rewritten = ByteBuf.fromSlice(text);
    let r = replacements.len();
    while (r > 0) {
        r -= 1;
        const st = unsafe { replacements.ptr.?[r].start };
        const en = unsafe { replacements.ptr.?[r].end };
        const sp = unsafe { replacements.ptr.?[r].specifier.slice() };
        rewritten.splice(st, en, sp);
    }
    return RewrittenResult{ is_ok: true, text: move rewritten };
}

fn typedOutputs(
    outdir_in: []const u8,
    outputs: []const Output,
    modules: []const ModuleTypes,
    emitted_declarations: []const ModuleTypes,
): TypedOutputsResult {
    const outdir = bytesStripSuffix(outdir_in, "/") ?? outdir_in;
    let found = TypedOutputList{};
    let i: usize = 0;
    while (i < outputs.len) : (i += 1) {
        const output = outputs[i];
        const shown = inside(outdir, output.path) ?? output.path;
        const bundle = Bundle{
            modules: modules,
            emitted_declarations: emitted_declarations,
            entry_point: output.entry_point,
        };
        let typed_res = addTypesBySourceMap(output.path, output.javascript, output.source_map, bundle);
        if (!typed_res.is_ok) {
            return TypedOutputsResult{
                is_ok: false,
                error_val: TypedFilesError.inOutput(shown, move typed_res.error_val),
            };
        }
        const typed_path_opt = typedPathBeside(output.path);
        if (typed_path_opt == null) {
            return TypedOutputsResult{
                is_ok: false,
                error_val: TypedFilesError.notNamedJavaScript(shown),
            };
        }
        found.push(move typed_path_opt.?, move typed_res.value);
    }
    i = 0;
    while (i < found.len()) : (i += 1) {
        const tp = unsafe { found.ptr.?[i].path.slice() };
        const txt = unsafe { found.ptr.?[i].typed.text.slice() };
        let rew = importTypedOutputs(tp, txt, outputs);
        if (!rew.is_ok) {
            return TypedOutputsResult{ is_ok: false, error_val: move rew.error_val };
        }
        unsafe {
            found.ptr.?[i].typed.text.~init();
            found.ptr.?[i].typed.text = move rew.text;
        }
    }
    return TypedOutputsResult{ is_ok: true, items: move found };
}

pub struct ImplicitAnyPlace {
    at: usize = 0,
    is_array: bool = false,
}

pub fn annotateImplicitAny(typed: *BytesPairList, diagnostics: []const Diagnostic): bool {
    let is_changed = false;
    let i: usize = 0;
    while (i < typed.len()) : (i += 1) {
        const path = typed.firstAt(i);
        const text = typed.secondAt(i);
        let places = VecBuf<ImplicitAnyPlace>{};
        let d: usize = 0;
        while (d < diagnostics.len) : (d += 1) {
            if (!bytesEql(diagnostics[d].path, path)) continue;
            const code = diagnostics[d].code;
            if (code == 7006 || code == 7034) {
                places.push(ImplicitAnyPlace{ at: @as(usize, diagnostics[d].end), is_array: false });
            } else if (code == 7019) {
                places.push(ImplicitAnyPlace{ at: @as(usize, diagnostics[d].end), is_array: true });
            }
        }
        if (places.isEmpty()) continue;
        // Sort and dedup places
        let ps = places.sliceMut();
        let a: usize = 1;
        while (a < ps.len) : (a += 1) {
            const key = ps[a];
            let j = a;
            while (j > 0 && (ps[j - 1].at > key.at || (ps[j - 1].at == key.at && ps[j - 1].is_array && !key.is_array))) {
                ps[j] = ps[j - 1];
                j -= 1;
            }
            ps[j] = key;
        }
        let write: usize = 1;
        let read: usize = 1;
        while (read < ps.len) : (read += 1) {
            if (ps[read].at != ps[write - 1].at || ps[read].is_array != ps[write - 1].is_array) {
                ps[write] = ps[read];
                write += 1;
            }
        }
        places.len_val = write;

        let written = ByteBuf.fromSlice(text);
        let p = places.len();
        while (p > 0) {
            p -= 1;
            const pl = places.get(p).?;
            if (pl.at > text.len) continue;
            const at = if (pl.at < text.len && text[pl.at] == '?') pl.at + 1 else pl.at;
            const ann: []const u8 = if (pl.is_array) ": any[]" else ": any";
            written.splice(at, at, ann);
        }
        if (erased_new := eraseTypes(path, written.slice())) {
            if (erased_old := eraseTypes(path, text)) {
                if (bytesEql(erased_new.slice(), erased_old.slice())) {
                    typed.setSecond(i, move written);
                    is_changed = true;
                }
            }
        }
    }
    return is_changed;
}

pub fn buildTypedFiles(
    outdir_in: []const u8,
    outputs: []const Output,
    modules: []const ModuleTypes,
    emitted_declarations: []const ModuleTypes,
): TypedFilesResult {
    const outdir = bytesStripSuffix(outdir_in, "/") ?? outdir_in;
    let res = typedOutputs(outdir, outputs, modules, emitted_declarations);
    if (!res.is_ok) {
        return TypedFilesResult{ is_ok: false, error_val: move res.error_val };
    }
    let found = TypedFiles{};
    let i: usize = 0;
    while (i < outputs.len && i < res.items.len()) : (i += 1) {
        const output = outputs[i];
        const typed_path = unsafe { res.items.ptr.?[i].path.slice() };
        found.dropped_casts += unsafe { res.items.ptr.?[i].typed.dropped_casts };
        const untyped_len = unsafe { res.items.ptr.?[i].typed.modules_of_untyped_values.len() };
        let u: usize = 0;
        while (u < untyped_len) : (u += 1) {
            found.modules_of_untyped_values.pushSlice(unsafe { res.items.ptr.?[i].typed.modules_of_untyped_values.at(u) });
        }
        const has_default = unsafe { res.items.ptr.?[i].typed.has_default_export };
        if (outputs.len > 1) {
            if (stem := bytesStripSuffix(output.path, ".js")) {
                let name_start: usize = 0; if (slash := lastIndexOfChar(typed_path, '/')) { name_start = slash + 1; }
                const name = typed_path[name_start..typed_path.len];
                let decl_body = ByteBuf{};
                decl_body.appendSlice("export * from \"./");
                decl_body.appendSlice(name);
                decl_body.appendSlice("\";\n");
                if (has_default) {
                    decl_body.appendSlice("export { default } from \"./");
                    decl_body.appendSlice(name);
                    decl_body.appendSlice("\";\n");
                }
                found.declarations_while_checked.push(ByteBuf.concat2(stem, ".d.ts"), move decl_body);

                if (unsafe { res.items.ptr.?[i].typed.has_source }) {
                    const src_path = unsafe { res.items.ptr.?[i].typed.source.slice() };
                    const folder_end = lastIndexOfChar(src_path, '/') ?? 0;
                    const from_source = getRelativePathFromDirectory(src_path[0..folder_end], typed_path);
                    if (!bytesEql(from_source.slice(), typed_path)) {
                        let typed_file = ByteBuf{};
                        if (bytesStartsWith(from_source.slice(), "../")) {
                            typed_file = from_source.clone();
                        } else {
                            typed_file = ByteBuf.concat2("./", from_source.slice());
                        }
                        let src_decl = ByteBuf{};
                        src_decl.appendSlice("export * from \"");
                        src_decl.appendSlice(typed_file.slice());
                        src_decl.appendSlice("\";\n");
                        if (has_default) {
                            src_decl.appendSlice("export { default } from \"");
                            src_decl.appendSlice(typed_file.slice());
                            src_decl.appendSlice("\";\n");
                        }
                        found.declarations_while_checked.push(ByteBuf.fromSlice(src_path), move src_decl);
                    }
                }
            }
        }
        found.typed.push(
            ByteBuf.fromSlice(typed_path),
            unsafe { res.items.ptr.?[i].typed.text.take() },
        );
    }
    return TypedFilesResult{ is_ok: true, value: move found };
}
