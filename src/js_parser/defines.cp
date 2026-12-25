// Source: bun-v1.5.0 src/js_parser/defines.rs | Eco: decouple

/// Owned byte slice with deterministic RAII `~init()`.
pub struct OwnedSlice {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,

    static fn empty(): OwnedSlice { return OwnedSlice{ ptr: null, len_val: 0 }; }
    static fn fromSlice(bytes: []const u8): OwnedSlice {
        if (bytes.len == 0) return OwnedSlice.empty();
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, bytes.len) catch @panic("OOM");
            @memcpy(mem, bytes);
            return OwnedSlice{ ptr: mem.ptr, len_val: bytes.len };
        }
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn clone(): OwnedSlice { return OwnedSlice.fromSlice(_.slice()); }
    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.len_val]); } }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

/// The names in `"a.b.c"` (RAII cascading list of `OwnedSlice`).
pub struct Parts {
    ptr: ([*]OwnedSlice!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): Parts { return Parts{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const OwnedSlice {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, move part: OwnedSlice) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(OwnedSlice, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move part; } _.len_val += 1; }
    }
    fn clone(): Parts {
        let out = Parts.init();
        for (item of _.slice()) { out.push(item.clone()); }
        return move out;
    }
    fn eqlSlices(other: []const []const u8): bool {
        if (_.len_val != other.len) return false;
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (!std.mem.eql(u8, _.slice()[i].slice(), other[i])) return false;
        }
        return true;
    }
    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub union(enum) DefineConstant {
    Undefined,
    Null,
    Boolean: bool,
    Number: f64,
    String: OwnedSlice,
    BigInt: OwnedSlice,

    fn clone(): DefineConstant {
        return switch (_) {
            .Undefined => DefineConstant.Undefined,
            .Null => DefineConstant.Null,
            .Boolean v => DefineConstant{ Boolean: v },
            .Number v => DefineConstant{ Number: v },
            .String s => DefineConstant{ String: s.clone() },
            .BigInt s => DefineConstant{ BigInt: s.clone() },
        };
    }

    ~init() {
        switch (*_) {
            .String *s => s.~init(),
            .BigInt *s => s.~init(),
            .Undefined, .Null, .Boolean, .Number => {},
        }
    }
}

pub union(enum) DefineExpr {
    Constant: DefineConstant,
    Parts: Parts,
    Injected: OwnedSlice,

    fn clone(): DefineExpr {
        return switch (_) {
            .Constant c => DefineExpr{ Constant: c.clone() },
            .Parts p => DefineExpr{ Parts: p.clone() },
            .Injected j => DefineExpr{ Injected: j.clone() },
        };
    }

    ~init() {
        switch (*_) {
            .Constant *c => c.~init(),
            .Parts *p => p.~init(),
            .Injected *j => j.~init(),
        }
    }
}

pub const FLAG_CAN_BE_REMOVED_IF_UNUSED: u8 = 1 << 0;
pub const FLAG_CALL_CAN_BE_UNWRAPPED_IF_TO_STRING_SAFE: u8 = 1 << 1;
pub const FLAG_METHOD_CALLS_MUST_BE_REPLACED_WITH_UNDEFINED: u8 = 1 << 2;
pub const FLAG_ONLY_MATCHES_PLAIN_DOT: u8 = 1 << 3;

pub struct DefineData {
    expr: DefineExpr? = null,
    flags: u8 = 0,

    static fn init(move expr: DefineExpr): DefineData { return DefineData{ expr: move expr, flags: 0 }; }
    static fn initFlags(flags: u8): DefineData { return DefineData{ expr: null, flags: flags }; }
    static fn initBoolean(v: bool): DefineData { return DefineData.init(DefineExpr{ Constant: DefineConstant{ Boolean: v } }); }
    static fn initString(s: []const u8): DefineData {
        return DefineData.init(DefineExpr{ Constant: DefineConstant{ String: OwnedSlice.fromSlice(s) } });
    }
    fn clone(): DefineData {
        if (e := _.expr) return DefineData{ expr: e.clone(), flags: _.flags };
        return DefineData{ expr: null, flags: _.flags };
    }
    ~init() { if (*e := _.expr) { e.~init(); } _.expr = null; }
}

pub struct DotDefine {
    tail: OwnedSlice,
    parts: Parts,
    data: DefineData,

    ~init() { _.tail.~init(); _.parts.~init(); _.data.~init(); }
}

pub struct IdentDefine {
    name: OwnedSlice,
    data: DefineData,

    ~init() { _.name.~init(); _.data.~init(); }
}

/// 4096-bit Bloom-like filter over the last part of dot defines so property-access misses
/// avoid table scans without hashing.
pub struct DotFilter {
    words: [64]u64 = std.mem.zeroes([64]u64),

    static fn bit(name: []const u8): usize {
        const first: usize = if (name.len > 0) @as(usize, name[0]) else 0;
        const last: usize = if (name.len > 0) @as(usize, name[name.len - 1]) else 0;
        return ((name.len *% 131) ^ (first *% 31) ^ (last *% 7)) & 4095;
    }

    fn insert(*_, name: []const u8) {
        const b = DotFilter.bit(name);
        const shift: u6 = @intCast(b & 63);
        _.words[b >> 6] |= (@as(u64, 1) << shift);
    }

    fn mayContain(name: []const u8): bool {
        const b = DotFilter.bit(name);
        const shift: u6 = @intCast(b & 63);
        return (_.words[b >> 6] & (@as(u64, 1) << shift)) != 0;
    }
}

pub struct Define {
    idents_ptr: ([*]IdentDefine!)? = null,
    idents_len: usize = 0,
    idents_cap: usize = 0,
    dots_ptr: ([*]DotDefine!)? = null,
    dots_len: usize = 0,
    dots_cap: usize = 0,
    dots_filter: DotFilter = DotFilter{},
    has_non_ascii_dot: bool = false,
    drop_debugger: bool = false,
    user_hash: u64? = null,

    static fn init(): Define { return Define{}; }

    fn identSlice(): []const IdentDefine {
        if (p := _.idents_ptr) return unsafe { p[0.._.idents_len] };
        return [];
    }

    fn dotSlice(): []const DotDefine {
        if (p := _.dots_ptr) return unsafe { p[0.._.dots_len] };
        return [];
    }

    fn mayHaveDot(tail: []const u8): bool {
        return _.dots_filter.mayContain(tail);
    }

    fn forIdentifier(name: []const u8): DefineData? {
        for (entry of _.identSlice()) {
            if (std.mem.eql(u8, entry.name.slice(), name)) return entry.data.clone();
        }
        return null;
    }

    fn get(key: []const []const u8): DefineData? {
        if (key.len == 0) return null;
        if (key.len == 1) return _.forIdentifier(key[0]);
        const tail = key[key.len - 1];
        if (!_.dots_filter.mayContain(tail)) return null;
        for (dot of _.dotSlice()) {
            if (std.mem.eql(u8, dot.tail.slice(), tail) && dot.parts.eqlSlices(key)) {
                return dot.data.clone();
            }
        }
        return null;
    }

    fn insertIdent(*_, name: []const u8, move data: DefineData) {
        let existing_idx: usize? = null;
        if (*p := _.idents_ptr) {
            let i: usize = 0;
            while (i < _.idents_len) : (i += 1) {
                if (std.mem.eql(u8, unsafe { p[i].name.slice() }, name)) { existing_idx = i; break; }
            }
        }
        if (idx := existing_idx) {
            if (*p := _.idents_ptr) { unsafe { p[idx].data.~init(); p[idx].data = move data; } }
        } else {
            if (_.idents_len == _.idents_cap) {
                const new_cap: usize = if (_.idents_cap == 0) 8 else _.idents_cap * 2;
                unsafe {
                    let mem = std.heap.c_allocator.alloc(IdentDefine, new_cap) catch @panic("OOM");
                    if (_.idents_len > 0) {
                        if (old := _.idents_ptr) {
                            @memcpy(mem[0.._.idents_len], old[0.._.idents_len]);
                            std.heap.c_allocator.free(old[0.._.idents_cap]);
                        }
                    }
                    _.idents_ptr = mem.ptr;
                    _.idents_cap = new_cap;
                }
            }
            if (*p := _.idents_ptr) {
                unsafe { p[_.idents_len] = IdentDefine{ name: OwnedSlice.fromSlice(name), data: move data }; }
                _.idents_len += 1;
            }
        }
    }

    fn insertDot(*_, key: []const []const u8, move data: DefineData) {
        const tail = key[key.len - 1];
        _.dots_filter.insert(tail);
        for (b of tail) { if (b >= 0x80) _.has_non_ascii_dot = true; }

        let existing_idx: usize? = null;
        if (*p := _.dots_ptr) {
            let i: usize = 0;
            while (i < _.dots_len) : (i += 1) {
                if (std.mem.eql(u8, unsafe { p[i].tail.slice() }, tail)
                    && unsafe { p[i].parts.eqlSlices(key) })
                {
                    existing_idx = i;
                    break;
                }
            }
        }
        if (idx := existing_idx) {
            if (*p := _.dots_ptr) {
                const preserved = unsafe { p[idx].data.flags } & FLAG_CAN_BE_REMOVED_IF_UNUSED;
                unsafe { p[idx].data.~init(); p[idx].data = move data; p[idx].data.flags |= preserved; }
            }
        } else {
            if (_.dots_len == _.dots_cap) {
                const new_cap: usize = if (_.dots_cap == 0) 16 else _.dots_cap * 2;
                unsafe {
                    let mem = std.heap.c_allocator.alloc(DotDefine, new_cap) catch @panic("OOM");
                    if (_.dots_len > 0) {
                        if (old := _.dots_ptr) {
                            @memcpy(mem[0.._.dots_len], old[0.._.dots_len]);
                            std.heap.c_allocator.free(old[0.._.dots_cap]);
                        }
                    }
                    _.dots_ptr = mem.ptr;
                    _.dots_cap = new_cap;
                }
            }
            let parts = Parts.init();
            for (part of key) { parts.push(OwnedSlice.fromSlice(part)); }
            if (*p := _.dots_ptr) {
                unsafe {
                    p[_.dots_len] = DotDefine{
                        tail: OwnedSlice.fromSlice(tail),
                        parts: move parts,
                        data: move data,
                    };
                }
                _.dots_len += 1;
            }
        }
    }

    fn insert(*_, key: []const []const u8, move data: DefineData) {
        if (key.len == 0) return;
        if (key.len == 1) {
            _.insertIdent(key[0], move data);
        } else {
            _.insertDot(key, move data);
        }
    }

    fn onlyMatchPlainDot(*_, key: []const []const u8) {
        if (existing := _.get(key)) {
            let updated = move existing;
            updated.flags |= FLAG_ONLY_MATCHES_PLAIN_DOT;
            _.insert(key, move updated);
        }
    }

    ~init() {
        if (_.idents_cap > 0) {
            if (*p := _.idents_ptr) {
                let i: usize = 0;
                while (i < _.idents_len) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.idents_cap]); }
            }
            _.idents_ptr = null;
            _.idents_len = 0;
            _.idents_cap = 0;
        }
        if (_.dots_cap > 0) {
            if (*p := _.dots_ptr) {
                let i: usize = 0;
                while (i < _.dots_len) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.dots_cap]); }
            }
            _.dots_ptr = null;
            _.dots_len = 0;
            _.dots_cap = 0;
        }
    }
}

pub fn isAsciiIdentifier(bytes: []const u8): bool {
    if (bytes.len == 0) return false;
    const c0 = bytes[0];
    if (!(std.ascii.isAlphabetic(c0) || c0 == '_' || c0 == '$')) return false;
    for (b of bytes[1..]) {
        if (!(std.ascii.isAlphanumeric(b) || b == '_' || b == '$')) return false;
    }
    return true;
}

pub fn splitIdentifiers(text: []const u8): Parts? {
    if (text.len == 0) return null;
    let parts = Parts.init();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '.') {
            const seg = text[start..i];
            if (!isAsciiIdentifier(seg)) return null;
            parts.push(OwnedSlice.fromSlice(seg));
            start = i + 1;
        }
    }
    return move parts;
}

/// Order-independent, length-prefixed hash of `(defines, env_defines, drop)`. `null` if all empty.
pub fn hashUserInputs(
    defines: []const [2][]const u8,
    env_defines: []const [2][]const u8,
    drop: []const []const u8,
): u64? {
    if (defines.len == 0 && env_defines.len == 0 && drop.len == 0) return null;
    let h = std.hash.Wyhash.init(0);
    let len_buf: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &len_buf, @intCast(defines.len), .little);
    h.update(&len_buf);
    for (pair of defines) {
        std.mem.writeInt(u64, &len_buf, @intCast(pair[0].len), .little); h.update(&len_buf); h.update(pair[0]);
        std.mem.writeInt(u64, &len_buf, @intCast(pair[1].len), .little); h.update(&len_buf); h.update(pair[1]);
    }
    std.mem.writeInt(u64, &len_buf, @intCast(env_defines.len), .little);
    h.update(&len_buf);
    for (pair of env_defines) {
        std.mem.writeInt(u64, &len_buf, @intCast(pair[0].len), .little); h.update(&len_buf); h.update(pair[0]);
        std.mem.writeInt(u64, &len_buf, @intCast(pair[1].len), .little); h.update(&len_buf); h.update(pair[1]);
    }
    std.mem.writeInt(u64, &len_buf, @intCast(drop.len), .little);
    h.update(&len_buf);
    for (item of drop) {
        if (item.len == 0) continue;
        std.mem.writeInt(u64, &len_buf, @intCast(item.len), .little); h.update(&len_buf); h.update(item);
    }
    return h.final();
}
