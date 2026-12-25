// Source: bun-v1.5.0 src/sys/windows_format/version_info.rs | Eco: standalone

//! `VS_VERSIONINFO`: a tree of 4-byte-aligned nodes derived from rcedit (`windows/rescle.rs`).
//! Pure binary parser and serializer with no OS system calls.

pub const BINARY: u16 = 0;
pub const TEXT: u16 = 1;
pub const VS_FFI_SIGNATURE: u32 = 0xFEEF_04BD;
pub const VFT_APP: u32 = 1;
pub const FIXED_FILE_INFO_OFFSET: usize = 40;
pub const LANG_EN_US: u16 = 1033;
pub const CODE_PAGE_UTF16: u16 = 1200;

/// 6-byte `VS_VERSIONINFO` node header (little-endian on wire).
pub struct Header {
    length: u16 = 0,
    value_length: u16 = 0,
    value_type: u16 = 0,
}

/// 52-byte `VS_FIXEDFILEINFO` payload (13 little-endian `u32` words).
pub struct FixedFileInfo {
    signature: u32 = 0,
    struc_version: u32 = 0,
    file_version: [2]u32 = [0, 0],
    product_version: [2]u32 = [0, 0],
    file_flags_mask: u32 = 0,
    file_flags: u32 = 0,
    file_os: u32 = 0,
    file_type: u32 = 0,
    file_subtype: u32 = 0,
    file_date: [2]u32 = [0, 0],
}

/// Generic RAII owned vector with deterministic `~init()` release.
pub struct OwnedVec<T> {
    ptr: ([*]T)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedVec<T> { return OwnedVec<T>{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn ensureCap(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap_val) return;
        const new_cap = @max(needed, if (_.cap_val == 0) 8 else _.cap_val * 2);
        const buf = unsafe { std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM") };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
    }

    fn push(*_, item: T) {
        _.ensureCap(1);
        if (p := _.ptr) {
            let mp = p;
            unsafe { mp[_.len_val] = item; }
            _.len_val += 1;
        }
    }

    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.ensureCap(items.len);
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + items.len], items); }
            _.len_val += items.len;
        }
    }

    fn resizeFill(*_, new_len: usize, fill: T) {
        if (new_len <= _.len_val) {
            _.len_val = new_len;
            return;
        }
        _.ensureCap(new_len - _.len_val);
        if (p := _.ptr) {
            let mp = p;
            let i = _.len_val;
            while (i < new_len) : (i += 1) {
                unsafe { mp[i] = fill; }
            }
            _.len_val = new_len;
        }
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

pub type U8Vec = OwnedVec<u8>;
pub type U16Vec = OwnedVec<u16>;

/// A `(key, value)` UTF-16 string entry inside a `StringTable`.
pub struct StringEntry {
    key: U16Vec,
    value: U16Vec,

    static fn fromSlices(k: []const u16, v: []const u16): StringEntry {
        let kv = U16Vec.init();
        kv.appendSlice(k);
        let vv = U16Vec.init();
        vv.appendSlice(v);
        return StringEntry{ key: move kv, value: move vv };
    }

    fn deinit(*_) {
        _.key.deinit();
        _.value.deinit();
    }

    ~init() { _.deinit(); }
}

/// A `StringTable` holding a `(lang << 16 | code_page)` encoding and its string entries.
pub struct StringTable {
    encoding: u32 = 0,
    strings: OwnedVec<StringEntry> = OwnedVec<StringEntry>.init(),

    static fn init(encoding: u32): StringTable {
        return StringTable{ encoding: encoding, strings: OwnedVec<StringEntry>.init() };
    }

    fn deinit(*_) {
        for (*entry of _.strings.sliceMut()) {
            entry.deinit();
        }
        _.strings.deinit();
    }

    ~init() { _.deinit(); }
}

/// Parsed `VS_VERSIONINFO` resource with deterministic RAII cleanup.
pub struct VersionInfo {
    fixed: FixedFileInfo = FixedFileInfo{},
    string_tables: OwnedVec<StringTable> = OwnedVec<StringTable>.init(),
    translations: U8Vec = U8Vec.init(),

    static fn initDefault(): VersionInfo {
        return VersionInfo.withDefaults(FixedFileInfo{}, OwnedVec<StringTable>.init(), U8Vec.init());
    }

    static fn withDefaults(
        fixed_in: FixedFileInfo,
        move tables_in: OwnedVec<StringTable>,
        move trans_in: U8Vec,
    ): VersionInfo {
        let fixed = fixed_in;
        let tables = move tables_in;
        let translations = move trans_in;
        if (tables.isEmpty()) {
            const enc: u32 = (@as(u32, LANG_EN_US) << 16) | @as(u32, CODE_PAGE_UTF16);
            tables.push(StringTable.init(enc));
            pushU16Le(&translations, LANG_EN_US);
            pushU16Le(&translations, CODE_PAGE_UTF16);
        }
        if (fixed.signature != VS_FFI_SIGNATURE) {
            fixed = FixedFileInfo{
                signature: VS_FFI_SIGNATURE,
                file_type: VFT_APP,
            };
        }
        return VersionInfo{
            fixed: fixed,
            string_tables: move tables,
            translations: move translations,
        };
    }

    static fn parse(resource: []const u8): VersionInfo? {
        const header = readHeader(resource) ?? return null;
        const fixed = if (header.value_length == 0)
            FixedFileInfo{}
        else
            (if (FIXED_FILE_INFO_OFFSET <= resource.len) readFixedFileInfo(resource[FIXED_FILE_INFO_OFFSET..]) else null) ?? return null;
        const kr = readKey(resource) ?? return null;
        const root = takeBytes(resource, header.length);
        let children = skipAligned(root, kr.end + @as(usize, header.value_length));

        let string_tables = OwnedVec<StringTable>.init();
        let translations = U8Vec.init();
        while (hasNode(children)) {
            let child = nextNode(&children) ?? return null;
            if (eqlAsciiUtf16(child.key.slice(), "StringFileInfo")) {
                while (hasNode(child.body)) {
                    const tn = nextNode(&child.body) ?? return null;
                    const tbl = parseStringTable(tn) ?? return null;
                    string_tables.push(move tbl);
                }
            } else if (eqlAsciiUtf16(child.key.slice(), "VarFileInfo") && hasNode(child.body)) {
                const tr = nextNode(&child.body) ?? return null;
                translations.appendSlice(tr.body);
                translations.resizeFill(align4(translations.len()), 0);
            }
        }
        return VersionInfo.withDefaults(fixed, move string_tables, move translations);
    }

    /// Serializes `VersionInfo` back into a `VS_VERSIONINFO` binary resource, or `null` if > 65535 bytes.
    fn serialize(): U8Vec? {
        let out = Writer.init();
        let fixed_bytes: [52]u8 = undefined;
        encodeFixedFileInfo(_.fixed, &fixed_bytes);
        let root_key: [15]u16 = undefined;
        asciiToUtf16("VS_VERSION_INFO", &root_key);
        const root = out.open(root_key[0..15], BINARY, fixed_bytes[0..52]);

        let sfi_key: [14]u16 = undefined;
        asciiToUtf16("StringFileInfo", &sfi_key);
        const sfi = out.open(sfi_key[0..14], TEXT, "");
        for (table of _.string_tables.slice()) {
            let hex_key: [8]u16 = undefined;
            formatHex8Utf16(table.encoding, &hex_key);
            const table_start = out.open(hex_key[0..8], TEXT, "");
            for (entry of table.strings.slice()) {
                let val_bytes = U8Vec.init();
                for (u of entry.value.slice()) pushU16Le(&val_bytes, u);
                pushU16Le(&val_bytes, 0);
                const s = out.open(entry.key.slice(), TEXT, val_bytes.slice());
                out.close(s);
            }
            out.close(table_start);
        }
        out.close(sfi);

        let vfi_key: [11]u16 = undefined;
        asciiToUtf16("VarFileInfo", &vfi_key);
        const vfi = out.open(vfi_key[0..11], TEXT, "");
        let tr_key: [11]u16 = undefined;
        asciiToUtf16("Translation", &tr_key);
        const tr = out.open(tr_key[0..11], BINARY, _.translations.slice());
        out.close(tr);
        out.close(vfi);

        out.close(root);
        if (out.buf.len() > 65535) return null;
        return move out.buf;
    }

    /// Replaces the first string named `key`, adding one to each preceding table.
    fn setString(*_, key: []const u16, value: []const u16) {
        for (*table of _.string_tables.sliceMut()) {
            for (*entry of table.strings.sliceMut()) {
                if (std.mem.eql(u16, entry.key.slice(), key)) {
                    entry.value.deinit();
                    let nv = U16Vec.init();
                    nv.appendSlice(value);
                    entry.value = move nv;
                    return;
                }
            }
            table.strings.push(StringEntry.fromSlices(key, value));
        }
    }

    fn setVersion(*_, ver: [4]u16) {
        const hi: u32 = (@as(u32, ver[0]) << 16) | @as(u32, ver[1]);
        const lo: u32 = (@as(u32, ver[2]) << 16) | @as(u32, ver[3]);
        _.fixed.file_version = [hi, lo];
        _.fixed.product_version = [hi, lo];

        let text_buf: [24]u16 = undefined;
        let n: usize = 0;
        n += writeDecU16(ver[0], text_buf[n..]);
        text_buf[n] = '.'; n += 1;
        n += writeDecU16(ver[1], text_buf[n..]);
        text_buf[n] = '.'; n += 1;
        n += writeDecU16(ver[2], text_buf[n..]);
        text_buf[n] = '.'; n += 1;
        n += writeDecU16(ver[3], text_buf[n..]);
        const ver_u16 = text_buf[0..n];

        let fv_key: [11]u16 = undefined;
        asciiToUtf16("FileVersion", &fv_key);
        let pv_key: [14]u16 = undefined;
        asciiToUtf16("ProductVersion", &pv_key);
        _.setString(fv_key[0..11], ver_u16);
        _.setString(pv_key[0..14], ver_u16);
    }

    fn deinit(*_) {
        for (*t of _.string_tables.sliceMut()) t.deinit();
        _.string_tables.deinit();
        _.translations.deinit();
    }

    ~init() { _.deinit(); }
}

struct KeyRead {
    key: U16Vec,
    end: usize,
    ~init() { _.key.deinit(); }
}

struct Node {
    value_length: usize,
    key: U16Vec,
    body: []const u8,
    ~init() { _.key.deinit(); }
}

struct Writer {
    buf: U8Vec = U8Vec.init(),

    static fn init(): Writer { return Writer{ buf: U8Vec.init() }; }

    fn align4Buf(*_) {
        _.buf.resizeFill(align4(_.buf.len()), 0);
    }

    fn open(*_, key: []const u16, value_type: u16, value: []const u8): usize {
        const unit_size: usize = if (value_type == TEXT) 2 else 1;
        _.align4Buf();
        const start = _.buf.len();
        pushU16Le(&_.buf, 0);
        pushU16Le(&_.buf, @as(u16, @truncate(value.len / unit_size)));
        pushU16Le(&_.buf, value_type);
        for (u of key) pushU16Le(&_.buf, u);
        pushU16Le(&_.buf, 0);
        if (value.len > 0) {
            _.align4Buf();
            _.buf.appendSlice(value);
        }
        return start;
    }

    fn close(*_, start: usize) {
        const length: u16 = @truncate(_.buf.len() - start);
        let s = _.buf.sliceMut();
        s[start] = @truncate(length);
        s[start + 1] = @truncate(length >> 8);
    }

    ~init() { _.buf.deinit(); }
}

fn align4(n: usize): usize { return (n + 3) & ~@as(usize, 3); }
fn takeBytes(bytes: []const u8, len: usize): []const u8 { return bytes[0..@min(len, bytes.len)]; }
fn skipAligned(bytes: []const u8, len: usize): []const u8 { return bytes[@min(align4(len), bytes.len)..]; }
fn readU16Le(b: []const u8, off: usize): u16 { return @as(u16, b[off]) | (@as(u16, b[off + 1]) << 8); }
fn readU32Le(b: []const u8, off: usize): u32 {
    return @as(u32, b[off]) | (@as(u32, b[off + 1]) << 8) | (@as(u32, b[off + 2]) << 16) | (@as(u32, b[off + 3]) << 24);
}
fn pushU16Le(out: *U8Vec, v: u16) {
    out.push(@truncate(v));
    out.push(@truncate(v >> 8));
}
fn writeU32Le(out: []u8, off: usize, v: u32) {
    out[off] = @truncate(v);
    out[off + 1] = @truncate(v >> 8);
    out[off + 2] = @truncate(v >> 16);
    out[off + 3] = @truncate(v >> 24);
}

fn readHeader(b: []const u8): Header? {
    if (b.len < 6) return null;
    return Header{ length: readU16Le(b, 0), value_length: readU16Le(b, 2), value_type: readU16Le(b, 4) };
}

fn readFixedFileInfo(b: []const u8): FixedFileInfo? {
    if (b.len < 52) return null;
    return FixedFileInfo{
        signature: readU32Le(b, 0),
        struc_version: readU32Le(b, 4),
        file_version: [readU32Le(b, 8), readU32Le(b, 12)],
        product_version: [readU32Le(b, 16), readU32Le(b, 20)],
        file_flags_mask: readU32Le(b, 24),
        file_flags: readU32Le(b, 28),
        file_os: readU32Le(b, 32),
        file_type: readU32Le(b, 36),
        file_subtype: readU32Le(b, 40),
        file_date: [readU32Le(b, 44), readU32Le(b, 48)],
    };
}

fn encodeFixedFileInfo(f: FixedFileInfo, out: *[52]u8) {
    writeU32Le(out[0..52], 0, f.signature);
    writeU32Le(out[0..52], 4, f.struc_version);
    writeU32Le(out[0..52], 8, f.file_version[0]);
    writeU32Le(out[0..52], 12, f.file_version[1]);
    writeU32Le(out[0..52], 16, f.product_version[0]);
    writeU32Le(out[0..52], 20, f.product_version[1]);
    writeU32Le(out[0..52], 24, f.file_flags_mask);
    writeU32Le(out[0..52], 28, f.file_flags);
    writeU32Le(out[0..52], 32, f.file_os);
    writeU32Le(out[0..52], 36, f.file_type);
    writeU32Le(out[0..52], 40, f.file_subtype);
    writeU32Le(out[0..52], 44, f.file_date[0]);
    writeU32Le(out[0..52], 48, f.file_date[1]);
}

fn readKey(node: []const u8): KeyRead? {
    if (node.len < 6) return null;
    let key = U16Vec.init();
    let off: usize = 6;
    while (off + 2 <= node.len) : (off += 2) {
        const u = readU16Le(node, off);
        if (u == 0) break;
        key.push(u);
    }
    const end = 6 + (key.len() + 1) * 2;
    if (end > node.len) return null;
    return KeyRead{ key: move key, end: end };
}

fn hasNode(siblings: []const u8): bool {
    for (b of siblings) {
        if (b != 0) return true;
    }
    return false;
}

fn nextNode(siblings: *[]const u8): Node? {
    const cur = siblings.*;
    const header = readHeader(cur) ?? return null;
    const node = takeBytes(cur, header.length);
    const kr = readKey(node) ?? return null;
    siblings.* = skipAligned(cur, node.len);
    return Node{
        value_length: header.value_length,
        key: move kr.key,
        body: skipAligned(node, kr.end),
    };
}

fn hexDigit(u: u16): u32? {
    if (u >= '0' && u <= '9') return @intCast(u - '0');
    if (u >= 'a' && u <= 'f') return @intCast(u - 'a' + 10);
    if (u >= 'A' && u <= 'F') return @intCast(u - 'A' + 10);
    return null;
}

fn parseStringTable(node_in: Node): StringTable? {
    let enc: u32 = 0;
    for (u of node_in.key.slice()) {
        if (d := hexDigit(u)) {
            enc = (enc *| 16) | d;
        } else {
            break;
        }
    }
    let table = StringTable.init(enc);
    let body = node_in.body;
    while (hasNode(body)) {
        const s = nextNode(&body) ?? return null;
        const val_slice = takeBytes(s.body, s.value_length * 2);
        let val = U16Vec.init();
        let off: usize = 0;
        while (off + 2 <= val_slice.len) : (off += 2) {
            val.push(readU16Le(val_slice, off));
        }
        table.strings.push(StringEntry{ key: move s.key, value: move val });
    }
    return move table;
}

fn asciiToUtf16(src: []const u8, dst: []u16) {
    let i: usize = 0;
    while (i < src.len && i < dst.len) : (i += 1) dst[i] = src[i];
}

fn eqlAsciiUtf16(u: []const u16, ascii: []const u8): bool {
    if (u.len != ascii.len) return false;
    let i: usize = 0;
    while (i < u.len) : (i += 1) {
        if (u[i] != ascii[i]) return false;
    }
    return true;
}

fn formatHex8Utf16(v: u32, out: *[8]u16) {
    const digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        const shift: u5 = @intCast((7 - i) * 4);
        out[i] = digits[(v >> shift) & 0xF];
    }
}

fn writeDecU16(v_in: u16, out: []u16): usize {
    if (v_in == 0) { out[0] = '0'; return 1; }
    let tmp: [5]u16 = undefined;
    let n: usize = 0;
    let v = v_in;
    while (v > 0) : (v /= 10) {
        tmp[n] = '0' + (v % 10);
        n += 1;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) out[i] = tmp[n - 1 - i];
    return n;
}

fn parseSignedU16Part(part: []const u8): u16? {
    if (part.len == 0) return null;
    let i: usize = 0;
    let neg = false;
    if (part[0] == '+') {
        i = 1;
    } else if (part[0] == '-') {
        neg = true;
        i = 1;
    }
    if (i >= part.len) return null;
    let acc: u32 = 0;
    while (i < part.len) : (i += 1) {
        const b = part[i];
        if (b < '0' || b > '9') return null;
        acc = acc * 10 + @as(u32, b - '0');
        if (acc > 65535) return null;
    }
    if (neg && acc != 0) return null;
    return @intCast(acc);
}

/// Parses up to four dot-separated `u16` version components (with optional `_` suffix).
pub fn parseVersion(text: []const u8): ([4]u16)? {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < text.len) {
        while (pos < text.len && text[pos] == '.') : (pos += 1) {}
        if (pos >= text.len) break;
        const start = pos;
        while (pos < text.len && text[pos] != '.') : (pos += 1) {}
        if (count >= 4) return null;
        if (parseSignedU16Part(text[start..pos]) == null) return null;
        count += 1;
    }
    const pre = if (u_idx := std.mem.indexOfScalar(u8, text, '_')) text[0..u_idx] else text;
    let out: [4]u16 = [0, 0, 0, 0];
    let idx: usize = 0;
    let p: usize = 0;
    while (p <= pre.len && idx < 4) {
        const start = p;
        while (p < pre.len && pre[p] != '.') : (p += 1) {}
        if (val := parseSignedU16Part(pre[start..p])) {
            out[idx] = val;
            idx += 1;
        } else {
            break;
        }
        if (p == pre.len) break;
        p += 1;
    }
    if (idx == 0) return null;
    return out;
}
