// Source: bun-v1.5.0 src/lint/js_plugin/types.rs | Eco: standalone
//! What a JavaScript rule can learn from `parserServices.getTypeAtLocation(node)` and `checker.getTypeAtLocation(node)`.

/// `ts.TypeFlags` bitmask matching TypeScript 6 and later values.
pub struct TypeFlags {
    bits: u32,
    fn contains(other: TypeFlags): bool { return (_.bits & other.bits) == other.bits; }
}

pub const TF_ANY: TypeFlags = TypeFlags{ bits: 1 << 0 }; pub const TF_UNKNOWN: TypeFlags = TypeFlags{ bits: 1 << 1 };
pub const TF_STRING: TypeFlags = TypeFlags{ bits: 1 << 2 }; pub const TF_NUMBER: TypeFlags = TypeFlags{ bits: 1 << 3 };
pub const TF_BOOLEAN: TypeFlags = TypeFlags{ bits: 1 << 4 }; pub const TF_ENUM: TypeFlags = TypeFlags{ bits: 1 << 5 };
pub const TF_BIG_INT: TypeFlags = TypeFlags{ bits: 1 << 6 }; pub const TF_STRING_LITERAL: TypeFlags = TypeFlags{ bits: 1 << 7 };
pub const TF_NUMBER_LITERAL: TypeFlags = TypeFlags{ bits: 1 << 8 }; pub const TF_BOOLEAN_LITERAL: TypeFlags = TypeFlags{ bits: 1 << 9 };
pub const TF_ENUM_LITERAL: TypeFlags = TypeFlags{ bits: 1 << 10 }; pub const TF_BIG_INT_LITERAL: TypeFlags = TypeFlags{ bits: 1 << 11 };
pub const TF_ES_SYMBOL: TypeFlags = TypeFlags{ bits: 1 << 12 }; pub const TF_UNIQUE_ES_SYMBOL: TypeFlags = TypeFlags{ bits: 1 << 13 };
pub const TF_VOID: TypeFlags = TypeFlags{ bits: 1 << 14 }; pub const TF_UNDEFINED: TypeFlags = TypeFlags{ bits: 1 << 15 };
pub const TF_NULL: TypeFlags = TypeFlags{ bits: 1 << 16 }; pub const TF_NEVER: TypeFlags = TypeFlags{ bits: 1 << 17 };
pub const TF_TYPE_PARAMETER: TypeFlags = TypeFlags{ bits: 1 << 18 }; pub const TF_OBJECT: TypeFlags = TypeFlags{ bits: 1 << 19 };
pub const TF_UNION: TypeFlags = TypeFlags{ bits: 1 << 20 }; pub const TF_INTERSECTION: TypeFlags = TypeFlags{ bits: 1 << 21 };
pub const TF_INDEX: TypeFlags = TypeFlags{ bits: 1 << 22 }; pub const TF_INDEXED_ACCESS: TypeFlags = TypeFlags{ bits: 1 << 23 };
pub const TF_CONDITIONAL: TypeFlags = TypeFlags{ bits: 1 << 24 }; pub const TF_SUBSTITUTION: TypeFlags = TypeFlags{ bits: 1 << 25 };
pub const TF_NON_PRIMITIVE: TypeFlags = TypeFlags{ bits: 1 << 26 }; pub const TF_TEMPLATE_LITERAL: TypeFlags = TypeFlags{ bits: 1 << 27 };
pub const TF_STRING_MAPPING: TypeFlags = TypeFlags{ bits: 1 << 28 };

/// `ts.TypeFlags` before TypeScript 6, by the bit of `TypeFlags`.
pub struct FlagMapping { flag: TypeFlags, before_ts6: u32 }

pub const FLAGS_BEFORE_TYPESCRIPT_6: [29]FlagMapping = [
    FlagMapping{ flag: TF_ANY, before_ts6: 1 << 0 }, FlagMapping{ flag: TF_UNKNOWN, before_ts6: 1 << 1 }, FlagMapping{ flag: TF_STRING, before_ts6: 1 << 2 },
    FlagMapping{ flag: TF_NUMBER, before_ts6: 1 << 3 }, FlagMapping{ flag: TF_BOOLEAN, before_ts6: 1 << 4 }, FlagMapping{ flag: TF_ENUM, before_ts6: 1 << 5 },
    FlagMapping{ flag: TF_BIG_INT, before_ts6: 1 << 6 }, FlagMapping{ flag: TF_STRING_LITERAL, before_ts6: 1 << 7 }, FlagMapping{ flag: TF_NUMBER_LITERAL, before_ts6: 1 << 8 },
    FlagMapping{ flag: TF_BOOLEAN_LITERAL, before_ts6: 1 << 9 }, FlagMapping{ flag: TF_ENUM_LITERAL, before_ts6: 1 << 10 }, FlagMapping{ flag: TF_BIG_INT_LITERAL, before_ts6: 1 << 11 },
    FlagMapping{ flag: TF_ES_SYMBOL, before_ts6: 1 << 12 }, FlagMapping{ flag: TF_UNIQUE_ES_SYMBOL, before_ts6: 1 << 13 }, FlagMapping{ flag: TF_VOID, before_ts6: 1 << 14 },
    FlagMapping{ flag: TF_UNDEFINED, before_ts6: 1 << 15 }, FlagMapping{ flag: TF_NULL, before_ts6: 1 << 16 }, FlagMapping{ flag: TF_NEVER, before_ts6: 1 << 17 },
    FlagMapping{ flag: TF_TYPE_PARAMETER, before_ts6: 1 << 18 }, FlagMapping{ flag: TF_OBJECT, before_ts6: 1 << 19 }, FlagMapping{ flag: TF_UNION, before_ts6: 1 << 20 },
    FlagMapping{ flag: TF_INTERSECTION, before_ts6: 1 << 21 }, FlagMapping{ flag: TF_INDEX, before_ts6: 1 << 22 }, FlagMapping{ flag: TF_INDEXED_ACCESS, before_ts6: 1 << 23 },
    FlagMapping{ flag: TF_CONDITIONAL, before_ts6: 1 << 24 }, FlagMapping{ flag: TF_SUBSTITUTION, before_ts6: 1 << 25 }, FlagMapping{ flag: TF_NON_PRIMITIVE, before_ts6: 1 << 26 },
    FlagMapping{ flag: TF_TEMPLATE_LITERAL, before_ts6: 1 << 27 }, FlagMapping{ flag: TF_STRING_MAPPING, before_ts6: 1 << 28 },
];

/// `flags` as TypeScript 6 and later number them, and as the versions before do.
pub fn inBothNumberings(flags: TypeFlags): [2]u32 {
    let v6: u32 = 0; let pre6: u32 = 0;
    for (e of FLAGS_BEFORE_TYPESCRIPT_6) { if (flags.contains(e.flag)) { v6 |= e.flag.bits; pre6 |= e.before_ts6; } }
    const out: [2]u32 = [v6, pre6];
    return out;
}

pub type NodeKind = [2]u8;
pub struct NodeSpan { start: u32, end: u32 }
pub struct TypeSummary { flags: TypeFlags, call_signatures: u32, construct_signatures: u32, symbol_name: ([]const u8)? }
pub enum TypeAtLocation { known: TypeSummary, err_type, unknown }
pub struct WalkNode { node_type: u8, parent_index: u32, span: NodeSpan, type_at_location: TypeAtLocation }

fn hasKind(kinds: []const NodeKind, target: NodeKind): bool {
    let low: usize = 0; let high: usize = kinds.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = kinds[mid];
        const ord = if (cur[0] != target[0]) std.math.order(cur[0], target[0]) else std.math.order(cur[1], target[1]);
        if (ord == .eq) return true;
        if (ord == .lt) { low = mid + 1; } else { high = mid; }
    }
    return false;
}

fn rowLessThan(ctx: void, a: [8]u32, b: [8]u32): bool {
    * = ctx;
    let i: usize = 0;
    while (i < 8) : (i += 1) { if (a[i] != b[i]) return a[i] < b[i]; }
    return false;
}

fn findNullTermName(haystack: []const u8, needle: []const u8): u32? {
    let start: usize = 0; let id: u32 = 1; let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == 0) {
            if (std.mem.eql(u8, haystack[start..i], needle)) return id;
            start = i + 1; id += 1;
        }
    }
    return null;
}

/// What rules can learn about the types in a file.
pub struct JsPluginTypes {
    words: ([*]u32)?, words_len: usize, names: ([*]u8)?, names_len: usize,

    static fn empty(): JsPluginTypes { return JsPluginTypes{ words: null, words_len: 0, names: null, names_len: 0 }; }
    ~init() {
        if (p := _.words) { if (_.words_len > 0) unsafe { std.heap.c_allocator.free(p[0.._.words_len]); } }
        if (p := _.names) { if (_.names_len > 0) unsafe { std.heap.c_allocator.free(p[0.._.names_len]); } }
        _.words = null; _.words_len = 0; _.names = null; _.names_len = 0;
    }
    fn wordsSlice(): []const u32 { if (p := _.words) return unsafe { p[0.._.words_len] }; return []; }
    fn namesSlice(): []const u8 { if (p := _.names) return unsafe { p[0.._.names_len] }; return []; }

    /// Appends eight sorted words per typed node in `nodes`, filtered by optional sorted `kinds`.
    fn addNodes(*_, nodes: []const WalkNode, kinds: ([]const NodeKind)?) {
        let rows_mem = unsafe { std.heap.c_allocator.alloc([8]u32, nodes.len) catch @panic("OOM") };
        defer unsafe { std.heap.c_allocator.free(rows_mem); }
        let names_cap: usize = 256; let names_pos: usize = 0; let row_count: usize = 0; let sym_count: u32 = 0;
        let names_buf = unsafe { std.heap.c_allocator.alloc(u8, names_cap) catch @panic("OOM") };

        for (node of nodes) {
            if (allowed := kinds) {
                const pt: u8 = if (node.parent_index < nodes.len) nodes[node.parent_index].node_type else 0;
                const pair: NodeKind = [node.node_type, pt];
                if (!hasKind(allowed, pair)) continue;
            }
            let summary: TypeSummary? = null;
            switch (node.type_at_location) { .known => |info| { summary = info; }, .err_type => {}, .unknown => { continue; } }
            let name_id: u32 = 0; let flags = TF_ANY; let calls: u32 = 0; let constructs: u32 = 0;
            if (info := summary) {
                flags = info.flags; calls = info.call_signatures; constructs = info.construct_signatures;
                if (sym := info.symbol_name) {
                    if (id := findNullTermName(names_buf[0..names_pos], sym)) { name_id = id; } else {
                        const need = names_pos + sym.len + 1;
                        if (need > names_cap) {
                            names_cap = @max(names_cap * 2, need);
                            names_buf = unsafe { std.heap.c_allocator.realloc(names_buf, names_cap) catch @panic("OOM") };
                        }
                        @memcpy(names_buf[names_pos..names_pos + sym.len], sym);
                        names_buf[names_pos + sym.len] = 0; names_pos += sym.len + 1; sym_count += 1; name_id = sym_count;
                    }
                }
            }
            const num = inBothNumberings(flags);
            rows_mem[row_count] = [node.span.start, node.span.end, @as(u32, node.node_type), num[0], num[1], calls, constructs, name_id];
            row_count += 1;
        }
        const empty_ctx: void = undefined;
        std.mem.sort([8]u32, rows_mem[0..row_count], empty_ctx, rowLessThan);
        let out_words = unsafe { std.heap.c_allocator.alloc(u32, row_count * 8) catch @panic("OOM") };
        let r: usize = 0;
        while (r < row_count) : (r += 1) { @memcpy(out_words[r * 8..(r + 1) * 8], rows_mem[r][0..8]); }
        _.~init();
        _.words = out_words.ptr; _.words_len = row_count * 8;
        if (names_pos > 0) { _.names = names_buf.ptr; _.names_len = names_pos; } else { unsafe { std.heap.c_allocator.free(names_buf); } }
    }
}
