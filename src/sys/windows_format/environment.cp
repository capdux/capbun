// Source: bun-v1.5.0 src/sys/windows_format/environment.rs | Eco: standalone
//! The environment block for `CreateProcessW`.

const EQUALS: u16 = 61;

/// Inherited when missing, because Windows programs depend on them.
const REQUIRED_VARIABLES: [11]string = [
    "HOMEDRIVE", "HOMEPATH", "LOGONSERVER", "PATH", "SYSTEMDRIVE",
    "SYSTEMROOT", "TEMP", "USERDOMAIN", "USERNAME", "USERPROFILE", "WINDIR",
];

pub type GetInheritedFn = *const fn ([]const u16) WideBuf?;
pub type ToUpperFn = *const fn (u16) u16;

/// RAII owned UTF-16 buffer with automatic `~init()` cleanup.
pub struct WideBuf {
    ptr: [*]u16! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): WideBuf { return WideBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn withCapacity(cap: usize): WideBuf {
        let b = WideBuf.init();
        b.reserve(cap);
        return move b;
    }
    static fn fromSlice(src: []const u16): WideBuf {
        let b = WideBuf.withCapacity(src.len);
        b.appendSlice(src);
        return move b;
    }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u16 {
        if (_.len_val == 0) { let empty: [0]u16 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u16, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, unit: u16) { _.reserve(1); unsafe { _.ptr[_.len_val] = unit; } _.len_val += 1; }
    fn appendSlice(*_, src: []const u16) {
        if (src.len == 0) return;
        _.reserve(src.len);
        unsafe { @memcpy(_.ptr[_.len_val .. _.len_val + src.len], src); }
        _.len_val += src.len;
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

struct ParsedEntry {
    name_len: usize,
    data: WideBuf,
    ~init() { _.data.~init(); }
}

/// RAII list of `ParsedEntry` that releases each entry's `WideBuf` on `~init()`.
struct EntryList {
    ptr: [*]ParsedEntry! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): EntryList { return EntryList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const ParsedEntry {
        if (_.len_val == 0) { let empty: [0]ParsedEntry = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(ParsedEntry, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: ParsedEntry) { _.reserve(1); unsafe { _.ptr[_.len_val] = move item; } _.len_val += 1; }
    fn swap(*_, a: usize, b: usize) {
        unsafe {
            const tmp = _.ptr[a];
            _.ptr[a] = _.ptr[b];
            _.ptr[b] = tmp;
        }
    }
    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { _.ptr[i].~init(); } }
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// A leading `=` belongs to the name, as in the per-drive working directory variable `=C:`.
fn nameLen(entry: []const u16): usize? {
    if (entry.len <= 1) return null;
    let i: usize = 1;
    while (i < entry.len) : (i += 1) { if (entry[i] == EQUALS) return i; }
    return null;
}

fn compareNames(a: []const u16, b: []const u16, to_upper: ToUpperFn): i8 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca = to_upper(a[i]);
        const cb = to_upper(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn encodeAsciiWide(ascii: string, buf: *[16]u16): []const u16 {
    let i: usize = 0;
    while (i < ascii.len) : (i += 1) { buf[i] = u16(ascii[i]); }
    return buf[0..ascii.len];
}

fn stableSortEntries(list: *EntryList, to_upper: ToUpperFn) {
    const count = list.len();
    let i: usize = 1;
    while (i < count) : (i += 1) {
        let j: usize = i;
        while (j > 0) : (j -= 1) {
            const s = list.slice();
            const a = s[j - 1].data.slice()[0..s[j - 1].name_len];
            const b = s[j].data.slice()[0..s[j].name_len];
            if (compareNames(a, b, to_upper) > 0) { list.swap(j - 1, j); } else break;
        }
    }
}

struct SearchResult {
    found: bool,
    index: usize,
}

fn binarySearchEntries(items: []const ParsedEntry, name: []const u16, to_upper: ToUpperFn): SearchResult {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = compareNames(items[mid].data.slice()[0..items[mid].name_len], name, to_upper);
        if (cmp == 0) return SearchResult{ found: true, index: mid }
        else if (cmp < 0) lo = mid + 1
        else hi = mid;
    }
    return SearchResult{ found: false, index: lo };
}

pub struct Environment {
    /// Ends with two NULs.
    block: WideBuf,
    path_env: WideBuf,
    ~init() { _.block.~init(); _.path_env.~init(); }
}

/// `raw_entries` are `name=value`. The last entry wins for a duplicate name.
pub fn build(raw_entries: []const []const u16, get_inherited: GetInheritedFn, to_upper: ToUpperFn): Environment {
    let parsed = EntryList.init();
    // Reverse order so the last duplicate entry comes first after stable sort.
    let ri: usize = raw_entries.len;
    while (ri > 0) {
        ri -= 1;
        if (nlen := nameLen(raw_entries[ri])) {
            parsed.push(ParsedEntry{ name_len: nlen, data: WideBuf.fromSlice(raw_entries[ri]) });
        }
    }
    stableSortEntries(*parsed, to_upper);

    // Deduplicate adjacent equal names (first wins).
    let entries = EntryList.init();
    const ps = parsed.slice();
    let idx: usize = 0;
    while (idx < ps.len) : (idx += 1) {
        const cur_s = ps[idx].data.slice();
        const cur_n = ps[idx].name_len;
        let is_dup = false;
        if (entries.len() > 0) {
            const es = entries.slice();
            const last = es[es.len - 1];
            if (compareNames(last.data.slice()[0..last.name_len], cur_s[0..cur_n], to_upper) == 0) is_dup = true;
        }
        if (!is_dup) entries.push(ParsedEntry{ name_len: cur_n, data: WideBuf.fromSlice(cur_s) });
    }

    let path_env = WideBuf.init();
    let name_buf: [16]u16 = undefined;
    for (variable of REQUIRED_VARIABLES) {
        const name = encodeAsciiWide(variable, *name_buf);
        const search = binarySearchEntries(entries.slice(), name, to_upper);
        const entry_index = search.index;
        if (!search.found) {
            const inherited_opt = get_inherited(name);
            if (inherited_opt == null) continue;
            const value = inherited_opt.?;
            let combined = WideBuf.withCapacity(name.len + 1 + value.len());
            combined.appendSlice(name);
            combined.push(EQUALS);
            combined.appendSlice(value.slice());
            entries.push(ParsedEntry{ name_len: name.len, data: move combined });
            let k: usize = entries.len() - 1;
            while (k > entry_index) : (k -= 1) { entries.swap(k - 1, k); }
        }
        if (std.mem.eql(u8, variable, "PATH")) {
            const found_s = entries.slice()[entry_index].data.slice();
            path_env = WideBuf.fromSlice(found_s[name.len + 1 ..]);
        }
    }

    let entries_len: usize = 0;
    for (entry of entries.slice()) { entries_len += entry.data.len() + 1; }
    let block = WideBuf.withCapacity(entries_len + 2);
    for (entry of entries.slice()) {
        block.appendSlice(entry.data.slice());
        block.push(0);
    }
    const target_len = if (block.len() + 1 > 2) block.len() + 1 else 2;
    while (block.len() < target_len) { block.push(0); }

    return Environment{ block: move block, path_env: move path_env };
}
