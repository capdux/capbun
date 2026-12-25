// Source: bun-v1.5.0 src/sema/import_sites/alternatives.rs | Eco: standalone
//! Alternative-value resolution for dynamic import sites: follows bindings,
//! object/class properties, arrays, maps, sets, call arguments, control flow,
//! URL/path helpers, and data/export queries under bounded work budgets.

pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type CallId = u32;
pub type ClassId = u32;
pub type MemberId = u32;
pub type PropId = u32;
pub type PatId = u32;
pub type PatPropId = u32;
pub type PatElemId = u32;
pub type ParamId = u32;
pub type VarDeclId = u32;
pub type CaseId = u32;
pub type BranchesId = u32;
pub type SymbolId = u32;
pub type ScopeId = u32;
pub type PrivateNameId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const UNREACHABLE_RANK: u32 = 0xFFFF_FFFF;

// Well-known atoms (standalone IDs)
pub const KNOWN_UNDEFINED: Atom = 1;
pub const KNOWN_ENV: Atom = 2;
pub const KNOWN_GLOBAL_THIS: Atom = 3;
pub const KNOWN_GLOBAL: Atom = 4;
pub const KNOWN_SELF: Atom = 5;
pub const KNOWN_EVAL: Atom = 6;
pub const KNOWN_OBJECT: Atom = 7;
pub const KNOWN_PROCESS: Atom = 8;
pub const KNOWN_CWD: Atom = 9;
pub const KNOWN_PLATFORM: Atom = 10;
pub const KNOWN_ARCH: Atom = 11;
pub const KNOWN_EXEC_PATH: Atom = 12;
pub const KNOWN_ARGV: Atom = 13;
pub const KNOWN_PATH: Atom = 14;
pub const KNOWN_NODE_PATH: Atom = 15;
pub const KNOWN_URL: Atom = 16;
pub const KNOWN_NODE_URL: Atom = 17;
pub const KNOWN_OS: Atom = 18;
pub const KNOWN_NODE_OS: Atom = 19;
pub const KNOWN_FS: Atom = 20;
pub const KNOWN_NODE_FS: Atom = 21;
pub const KNOWN_MODULE: Atom = 22;
pub const KNOWN_NODE_MODULE: Atom = 23;
pub const KNOWN_EXPORTS: Atom = 24;
pub const KNOWN_REQUIRE: Atom = 25;
pub const KNOWN_RESOLVE: Atom = 26;
pub const KNOWN_JOIN: Atom = 27;
pub const KNOWN_DIRNAME: Atom = 28;
pub const KNOWN_BASENAME: Atom = 29;
pub const KNOWN_EXTNAME: Atom = 30;
pub const KNOWN_NORMALIZE: Atom = 31;
pub const KNOWN_FORMAT: Atom = 32;
pub const KNOWN_PARSE: Atom = 33;
pub const KNOWN_RELATIVE: Atom = 34;
pub const KNOWN_SEP: Atom = 35;
pub const KNOWN_POSIX: Atom = 36;
pub const KNOWN_WIN32: Atom = 37;
pub const KNOWN_FILE_URL_TO_PATH: Atom = 38;
pub const KNOWN_PATH_TO_FILE_URL: Atom = 39;
pub const KNOWN_HREF: Atom = 40;
pub const KNOWN_PATHNAME: Atom = 41;
pub const KNOWN_ORIGIN: Atom = 42;
pub const KNOWN_TO_STRING: Atom = 43;
pub const KNOWN_DEFAULT: Atom = 44;
pub const KNOWN_PROTOTYPE: Atom = 45;
pub const KNOWN_PROTO: Atom = 46;
pub const KNOWN_CONSTRUCTOR: Atom = 47;
pub const KNOWN_LENGTH: Atom = 48;
pub const KNOWN_PUSH: Atom = 49;
pub const KNOWN_CONCAT: Atom = 50;
pub const KNOWN_SLICE: Atom = 51;
pub const KNOWN_SPLICE: Atom = 52;
pub const KNOWN_MAP: Atom = 53;
pub const KNOWN_FLAT_MAP: Atom = 54;
pub const KNOWN_FILTER: Atom = 55;
pub const KNOWN_FOR_EACH: Atom = 56;
pub const KNOWN_FIND: Atom = 57;
pub const KNOWN_SOME: Atom = 58;
pub const KNOWN_EVERY: Atom = 59;
pub const KNOWN_INCLUDES: Atom = 60;
pub const KNOWN_INDEX_OF: Atom = 61;
pub const KNOWN_LAST_INDEX_OF: Atom = 62;
pub const KNOWN_KEYS: Atom = 63;
pub const KNOWN_VALUES: Atom = 64;
pub const KNOWN_ENTRIES: Atom = 65;
pub const KNOWN_ASSIGN: Atom = 66;
pub const KNOWN_CREATE: Atom = 67;
pub const KNOWN_DEFINE_PROPERTY: Atom = 68;
pub const KNOWN_DEFINE_PROPERTIES: Atom = 69;
pub const KNOWN_FREEZE: Atom = 70;
pub const KNOWN_SEAL: Atom = 71;
pub const KNOWN_FROM_ENTRIES: Atom = 72;
pub const KNOWN_GET_OWN_PROPERTY_NAMES: Atom = 73;
pub const KNOWN_HAS_OWN_PROPERTY: Atom = 74;
pub const KNOWN_HAS_OWN: Atom = 75;
pub const KNOWN_GET: Atom = 76;
pub const KNOWN_SET: Atom = 77;
pub const KNOWN_ADD: Atom = 78;
pub const KNOWN_HAS: Atom = 79;
pub const KNOWN_DELETE: Atom = 80;
pub const KNOWN_CLEAR: Atom = 81;
pub const KNOWN_CALL: Atom = 82;
pub const KNOWN_APPLY: Atom = 83;
pub const KNOWN_BIND: Atom = 84;
pub const KNOWN_THEN: Atom = 85;
pub const KNOWN_CATCH: Atom = 86;
pub const KNOWN_FINALLY: Atom = 87;
pub const KNOWN_ALL: Atom = 88;
pub const KNOWN_RACE: Atom = 89;
pub const KNOWN_DIRNAME_VAR: Atom = 90;
pub const KNOWN_FILENAME_VAR: Atom = 91;
pub const KNOWN_IMPORT_META_DIR: Atom = 92;
pub const KNOWN_IMPORT_META_FILE: Atom = 93;
pub const KNOWN_IMPORT_META_PATH: Atom = 94;
pub const KNOWN_IMPORT_META_URL: Atom = 95;
pub const KNOWN_IMPORT_META_RESOLVE: Atom = 96;
pub const KNOWN_ARRAY: Atom = 97;
pub const KNOWN_FROM: Atom = 98;
pub const KNOWN_OF: Atom = 99;
pub const KNOWN_IS_ARRAY: Atom = 100;
pub const KNOWN_STRING: Atom = 101;
pub const KNOWN_REGEXP: Atom = 102;
pub const KNOWN_SET_CTOR: Atom = 103;
pub const KNOWN_MAP_CTOR: Atom = 104;
pub const KNOWN_PROMISE: Atom = 105;
pub const KNOWN_JSON: Atom = 106;
pub const KNOWN_STRINGIFY: Atom = 107;
pub const KNOWN_VALUE: Atom = 108;
pub const KNOWN_WRITABLE: Atom = 109;
pub const KNOWN_CONFIGURABLE: Atom = 110;
pub const KNOWN_ENUMERABLE: Atom = 111;
pub const KNOWN_PATHS: Atom = 112;
pub const KNOWN_CREATE_REQUIRE: Atom = 113;
pub const KNOWN_GET_BUILTIN_MODULE: Atom = 114;
pub const KNOWN_REPLACE: Atom = 115;
pub const KNOWN_REPLACE_ALL: Atom = 116;
pub const KNOWN_SPLIT: Atom = 117;
pub const KNOWN_TRIM: Atom = 118;
pub const KNOWN_TRIM_START: Atom = 119;
pub const KNOWN_TRIM_END: Atom = 120;
pub const KNOWN_TO_LOWER_CASE: Atom = 121;
pub const KNOWN_TO_UPPER_CASE: Atom = 122;
pub const KNOWN_SUBSTRING: Atom = 123;
pub const KNOWN_SUBSTR: Atom = 124;
pub const KNOWN_CHAR_AT: Atom = 125;
pub const KNOWN_AT: Atom = 126;
pub const KNOWN_STARTS_WITH: Atom = 127;
pub const KNOWN_ENDS_WITH: Atom = 128;
pub const KNOWN_MATCH: Atom = 129;
pub const KNOWN_TEST: Atom = 130;
pub const KNOWN_EXEC: Atom = 131;
pub const KNOWN_DECODE_URI: Atom = 132;
pub const KNOWN_DECODE_URI_COMPONENT: Atom = 133;
pub const KNOWN_ENCODE_URI: Atom = 134;
pub const KNOWN_ENCODE_URI_COMPONENT: Atom = 135;
pub const KNOWN_ARGUMENTS: Atom = 136;
pub const KNOWN_HOMEDIR: Atom = 137;
pub const KNOWN_TMPDIR: Atom = 138;
pub const KNOWN_HOSTNAME: Atom = 139;
pub const KNOWN_EOL: Atom = 140;
pub const KNOWN_TYPE: Atom = 141;
pub const KNOWN_RELEASE: Atom = 142;

pub const FLAG_AMBIENT: u16 = 1 << 0;
pub const FLAG_PARAMETER_PROPERTY: u16 = 1 << 1;
pub const FLAG_STATIC: u16 = 1 << 2;
pub const FLAG_ASYNC: u16 = 1 << 3;
pub const FLAG_GENERATOR: u16 = 1 << 4;
pub const FLAG_REST: u16 = 1 << 5;
pub const FLAG_READONLY: u16 = 1 << 6;
pub const FLAG_OPTIONAL_CHAIN: u16 = 1 << 7;
pub const FLAG_RESOLVED_AT_RUNTIME: u16 = 1 << 8;
pub const FLAG_COMPUTED: u16 = 1 << 9;

// Budgets from alternatives.rs
pub const EXPRESSIONS_FOLLOWED_IN_ANY_FILE: u32 = 4096;
pub const MOST_TEXTS_MADE: u32 = 4096;
pub const MOST_VALUES_JOINED: usize = 256;
pub const MOST_VALUES_ASSIGNED: usize = 16;
pub const MOST_VALUES_KEPT_FOR_READ: usize = 64;
pub const MOST_SEPARATE_OBJECTS: usize = 16;
pub const MOST_STORES_FOLLOWED: u32 = 1 << 16;
pub const MOST_PASSED_IN_FILE: u32 = 1 << 16;
pub const DEEPEST_EXPRESSION: u32 = 64;
pub const FEW_ENOUGH_TO_COMPARE: usize = 16;

pub const PATH_MODULES: [4][]const u8 = [
    "path",
    "node:path",
    "path/posix",
    "node:path/posix",
];

pub const STAND_IN: []const u8 = "\x00";

// ───────────────────────────── RAII Containers ─────────────────────────────

pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
    }

    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need)
            else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, b: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe { _.ptr.?[_.len_val] = b; }
        _.len_val += 1;
    }

    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe {
            let p = _.ptr.?;
            @memcpy(p[_.len_val..(_.len_val + s.len)], s);
        }
        _.len_val += s.len;
    }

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
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn cloneBuf(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }

    fn copyFrom(*_, other: ByteBuf) {
        _.clear();
        _.appendSlice(other.slice());
    }

    ~init() {
        unsafe {
            if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]);
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct List<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn withCapacity(cap: usize): List<T> {
        let out = List<T>{};
        if (cap > 0) out.ensureCap(cap);
        return out;
    }

    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need)
            else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { _.ptr.?[_.len_val] = val; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.ensureCap(_.len_val + items.len);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            unsafe { _.ptr.?[_.len_val + i] = items[i]; }
        }
        _.len_val += items.len;
    }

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

    fn get(idx: usize): T? {
        if (idx >= _.len_val) return null;
        return unsafe { _.ptr.?[idx] };
    }

    fn last(): T? {
        if (_.len_val == 0) return null;
        return unsafe { _.ptr.?[_.len_val - 1] };
    }

    fn set(*_, idx: usize, val: T) {
        if (idx < _.len_val) unsafe { _.ptr.?[idx] = val; }
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }

    fn cloneList(): List<T> {
        let out = List<T>.withCapacity(_.len_val);
        out.extendSlice(_.slice());
        return out;
    }

    ~init() {
        unsafe {
            if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]);
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

// ───────────────────────────── Byte & Hash Helpers ─────────────────────────

fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return bytesEql(s[0..prefix.len], prefix);
}

fn bytesHasSuffix(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return bytesEql(s[(s.len - suffix.len)..s.len], suffix);
}

fn bytesIndexOf(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (bytesEql(haystack[i..(i + needle.len)], needle)) return i;
    }
    return null;
}

fn bytesLastIndexOf(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return haystack.len;
    if (needle.len > haystack.len) return null;
    let i: usize = haystack.len - needle.len + 1;
    while (i > 0) {
        i -= 1;
        if (bytesEql(haystack[i..(i + needle.len)], needle)) return i;
    }
    return null;
}

fn bytesContainsByte(s: []const u8, ch: u8): bool {
    for (b of s) {
        if (b == ch) return true;
    }
    return false;
}

fn hashMix(h: u64, v: u64): u64 {
    const k: u64 = ((0x517c_c1b7 as u64) << 32) | (0x2722_0a95 as u64);
    return (h ^ v) *% k;
}

fn hashBytes(s: []const u8): u64 {
    let h: u64 = ((0xcbf2_9ce4 as u64) << 32) | (0x8422_2325 as u64);
    for (b of s) {
        h = hashMix(h, @as(u64, b));
    }
    return h;
}

fn pushWtf8(dst: *ByteBuf, src: []const u8) {
    // Combine adjacent UTF-16 surrogate pairs when encoded in WTF-8, otherwise append.
    if (dst.len() >= 3 && src.len >= 3) {
        const ds = dst.slice();
        const a0 = ds[ds.len - 3];
        const a1 = ds[ds.len - 2];
        const a2 = ds[ds.len - 1];
        const b0 = src[0];
        const b1 = src[1];
        const b2 = src[2];
        if (a0 == 0xED && (a1 >= 0xA0 && a1 <= 0xAF) && (a2 & 0xC0) == 0x80 &&
            b0 == 0xED && (b1 >= 0xB0 && b1 <= 0xBF) && (b2 & 0xC0) == 0x80)
        {
            const high: u32 = 0xD800 | ((@as(u32, a1 & 0x0F)) << 6) | @as(u32, a2 & 0x3F);
            const low: u32 = 0xDC00 | ((@as(u32, b1 & 0x0F)) << 6) | @as(u32, b2 & 0x3F);
            const code: u32 = 0x10000 + ((high - 0xD800) << 10) + (low - 0xDC00);
            dst.truncate(dst.len() - 3);
            dst.push(@as(u8, @intCast(0xF0 | ((code >> 18) & 0x07))));
            dst.push(@as(u8, @intCast(0x80 | ((code >> 12) & 0x3F))));
            dst.push(@as(u8, @intCast(0x80 | ((code >> 6) & 0x3F))));
            dst.push(@as(u8, @intCast(0x80 | (code & 0x3F))));
            dst.appendSlice(src[3..src.len]);
            return;
        }
    }
    dst.appendSlice(src);
}

fn trimLeadSurrogateAtEnd(s: []const u8): []const u8 {
    if (s.len >= 3 && s[s.len - 3] == 0xED && s[s.len - 2] >= 0xA0 && s[s.len - 2] <= 0xAF) {
        return s[0..(s.len - 3)];
    }
    return s;
}

fn trimTrailSurrogateAtStart(s: []const u8): []const u8 {
    if (s.len >= 3 && s[0] == 0xED && s[1] >= 0xB0 && s[1] <= 0xBF) {
        return s[3..s.len];
    }
    return s;
}

fn isInObjectPrototype(key: []const u8): bool {
    return bytesEql(key, "constructor") ||
        bytesEql(key, "hasOwnProperty") ||
        bytesEql(key, "isPrototypeOf") ||
        bytesEql(key, "propertyIsEnumerable") ||
        bytesEql(key, "toLocaleString") ||
        bytesEql(key, "toString") ||
        bytesEql(key, "valueOf") ||
        bytesEql(key, "__proto__") ||
        bytesEql(key, "__defineGetter__") ||
        bytesEql(key, "__defineSetter__") ||
        bytesEql(key, "__lookupGetter__") ||
        bytesEql(key, "__lookupSetter__");
}

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}

fn isIdentByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
        (b >= '0' && b <= '9') || b == '_' || b == '$' || b >= 128;
}

fn asciiToLower(s: []const u8): ByteBuf {
    let out = ByteBuf{};
    out.ensureCap(s.len);
    for (b of s) {
        if (b >= 'A' && b <= 'Z') out.push(b + 32) else out.push(b);
    }
    return out;
}

fn asciiToUpper(s: []const u8): ByteBuf {
    let out = ByteBuf{};
    out.ensureCap(s.len);
    for (b of s) {
        if (b >= 'a' && b <= 'z') out.push(b - 32) else out.push(b);
    }
    return out;
}

fn containsU32(s: []const u32, v: u32): bool {
    for (x of s) {
        if (x == v) return true;
    }
    return false;
}

fn insertUniqueU32(list: *List<u32>, v: u32): bool {
    if (containsU32(list.slice(), v)) return false;
    list.push(v);
    return true;
}

// ───────────────────────────── Standalone HIR & Binding ────────────────────

pub struct IdList {
    start: u32 = 0,
    len_val: u32 = 0,
}

pub struct SpanRange {
    start: u32 = 0,
    end: u32 = 0,

    fn contains(pos: u32): bool {
        return pos >= _.start && pos < _.end;
    }
}

pub enum Chain: u8 { No, Yes }

pub enum BinOp: u8 {
    Add, Sub, Mul, Div, Mod, Pow,
    Or, And, Nullish, Comma,
    EqEq, NotEq, EqEqEq, NotEqEq,
    Lt, LtEq, Gt, GtEq,
    In, Instanceof,
    BitOr, BitXor, BitAnd, Shl, Shr, UShr,
    Other,
}

pub enum UnOp: u8 { Not, Typeof, Void, Plus, Minus, BitNot, Update, Delete, Other }
pub enum FnKind: u8 { Arrow, Expr, Decl, Method, Other }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Constructor, StaticBlock }
pub enum ClassSide: u8 { Instance, Static }
pub enum PathFunction: u8 { Join, Resolve }

pub enum PropKeyTag: u8 { Name, Computed, PrivateName }
pub struct PropKey {
    tag: PropKeyTag = .Name,
    atom: Atom = NONE_ID,
    expr: ExprId = NONE_ID,
    priv_id: PrivateNameId = NONE_ID,
}

pub enum MemberKeyTag: u8 { Name, Computed, PrivateName }
pub struct MemberKey {
    tag: MemberKeyTag = .Name,
    atom: Atom = NONE_ID,
    expr: ExprId = NONE_ID,
    priv_id: PrivateNameId = NONE_ID,
}

pub enum ConstantTag: u8 { Undefined, Null, Boolean, Number, String, BigInt }
pub struct Constant {
    tag: ConstantTag = .Undefined,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    atom_val: Atom = NONE_ID,

    fn eql(other: Constant): bool {
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            .Undefined, .Null => return true,
            .Boolean => return _.bool_val == other.bool_val,
            .Number => return _.num_val == other.num_val,
            .String, .BigInt => return _.atom_val == other.atom_val,
        }
    }

    fn hash(): u64 {
        let h = hashMix(0x9e37_79b9, @as(u64, @intFromEnum(_.tag)));
        switch (_.tag) {
            .Undefined, .Null => return h,
            .Boolean => return hashMix(h, if (_.bool_val) 1 else 0),
            .Number => {
                const norm: f64 = _.num_val + 0.0;
                const bits = @as(u64, @bitCast(norm));
                return hashMix(h, bits);
            },
            .String, .BigInt => return hashMix(h, @as(u64, _.atom_val)),
        }
    }
}

pub enum ExprKind: u8 {
    Ident, Literal, Undefined, Null, Bool, Number, String, BigInt, RegExp,
    This, Super, ImportMeta, NewTarget,
    Array, Object, Function, Class,
    Dot, Index, Call, New, TaggedTemplate, Template,
    Binary, Unary, Assign, Update, Conditional, Sequence,
    Await, Yield, Spread, TypeAssertion, Parenthesized,
    DynamicImport, ChainExpr, Other,
}

pub struct HirExpr {
    kind: ExprKind = .Other,
    pos: u32 = 0,
    end: u32 = 0,
    flags: u16 = 0,
    atom: Atom = NONE_ID,
    fn_id: FnId = NONE_ID,
    class_id: ClassId = NONE_ID,
    call_id: CallId = NONE_ID,
    lhs: ExprId = NONE_ID,
    rhs: ExprId = NONE_ID,
    third: ExprId = NONE_ID,
    list: IdList = IdList{},
    bin_op: BinOp = .Other,
    un_op: UnOp = .Other,
    constant: Constant = Constant{},
    bool_flag: bool = false,
}

pub struct HirCall {
    callee: ExprId = NONE_ID,
    args: IdList = IdList{},
    chain: Chain = .No,
    is_new: bool = false,
}

pub struct HirProp {
    kind: PropKind = .Init,
    key: PropKey = PropKey{},
    value: ExprId = NONE_ID,
    flags: u16 = 0,
}

pub struct HirMember {
    kind: MemberKind = .Property,
    key: PropKey = PropKey{},
    func: FnId = NONE_ID,
    value: ExprId = NONE_ID,
    flags: u16 = 0,
    pos: u32 = 0,
    end: u32 = 0,
}

pub struct HirParam {
    pat: PatId = NONE_ID,
    default_expr: ExprId = NONE_ID,
    flags: u16 = 0,
}

pub struct HirFn {
    kind: FnKind = .Other,
    params: IdList = IdList{},
    body_stmts: IdList = IdList{},
    body_expr: ExprId = NONE_ID,
    flags: u16 = 0,
    pos: u32 = 0,
    end: u32 = 0,
}

pub struct HirClass {
    extends_expr: ExprId = NONE_ID,
    members: IdList = IdList{},
    pos: u32 = 0,
    end: u32 = 0,
}

pub enum PatKind: u8 { Ident, Array, Object, Rest, Assign, Expr, Other }
pub struct HirPat {
    kind: PatKind = .Other,
    atom: Atom = NONE_ID,
    expr: ExprId = NONE_ID,
    inner: PatId = NONE_ID,
    list: IdList = IdList{},
}

pub struct HirPatElem {
    pat: PatId = NONE_ID,
    default_expr: ExprId = NONE_ID,
    is_rest: bool = false,
}

pub struct HirPatProp {
    key: PropKey = PropKey{},
    pat: PatId = NONE_ID,
    default_expr: ExprId = NONE_ID,
    is_rest: bool = false,
}

pub enum StmtKind: u8 {
    Block, Expr, Return, Throw, If, Switch,
    While, DoWhile, For, ForIn, ForOf,
    Try, VarDecl, FnDecl, ClassDecl,
    Import, Export, Labeled, Break, Continue, Empty, Other,
}

pub struct HirStmt {
    kind: StmtKind = .Other,
    pos: u32 = 0,
    end: u32 = 0,
    expr: ExprId = NONE_ID,
    alt_expr: ExprId = NONE_ID,
    stmt: StmtId = NONE_ID,
    alt_stmt: StmtId = NONE_ID,
    pat: PatId = NONE_ID,
    fn_id: FnId = NONE_ID,
    class_id: ClassId = NONE_ID,
    list: IdList = IdList{},
    atom: Atom = NONE_ID,
}

pub enum BindingKind: u8 { Var, Let, Const, Param, Import, Function, Class, Catch, Other }
pub enum BindingStability: u8 { Constant, AssignedOnce, Reassigned }

pub enum BindingInitTag: u8 { None, Expression, Function, Class, Parameter, Import }
pub struct BindingInitializer {
    tag: BindingInitTag = .None,
    expr: ExprId = NONE_ID,
    fn_id: FnId = NONE_ID,
    class_id: ClassId = NONE_ID,
    param_idx: usize = 0,
    specifier: Atom = NONE_ID,
    imported: Atom = NONE_ID,
}

pub struct Binding {
    symbol: SymbolId = NONE_ID,
    name: Atom = NONE_ID,
    kind: BindingKind = .Other,
    stability: BindingStability = .Reassigned,
    init_val: BindingInitializer = BindingInitializer{},
    scope: ScopeId = NONE_ID,
    is_exported: bool = false,
    mentions: IdList = IdList{},
    stores: IdList = IdList{},
    redecl_empty: bool = false,
}

pub enum ParentTag: u8 { None, Expr, Stmt, Prop, Member, Pat, Call, Fn, Class }
pub struct Parent {
    tag: ParentTag = .None,
    id: u32 = NONE_ID,

    fn eql(other: Parent): bool {
        return _.tag == other.tag && _.id == other.id;
    }
}

pub enum FnOwnerTag: u8 { None, Expr, Stmt, Member, Prop }
pub struct FnOwner {
    tag: FnOwnerTag = .None,
    id: u32 = NONE_ID,
}

pub enum MemberOwnerTag: u8 { None, Class, Object }
pub struct MemberOwner {
    tag: MemberOwnerTag = .None,
    id: u32 = NONE_ID,
}

pub struct BoundFnInfo {
    owner: FnOwner = FnOwner{},
    returns: IdList = IdList{},
    uses_arguments: bool = false,
    uses_this: bool = false,
}

pub struct AtomEntry {
    text: ByteBuf = ByteBuf{},
}

pub struct HirFile {
    exprs: List<HirExpr> = List<HirExpr>{},
    calls: List<HirCall> = List<HirCall>{},
    props: List<HirProp> = List<HirProp>{},
    members: List<HirMember> = List<HirMember>{},
    params: List<HirParam> = List<HirParam>{},
    fns: List<HirFn> = List<HirFn>{},
    classes: List<HirClass> = List<HirClass>{},
    pats: List<HirPat> = List<HirPat>{},
    pat_elems: List<HirPatElem> = List<HirPatElem>{},
    pat_props: List<HirPatProp> = List<HirPatProp>{},
    stmts: List<HirStmt> = List<HirStmt>{},
    id_pool: List<u32> = List<u32>{},
    atoms: List<AtomEntry> = List<AtomEntry>{},
    source: ByteBuf = ByteBuf{},

    fn exprAt(id: ExprId): HirExpr {
        if (id == NONE_ID) return HirExpr{};
        const idx = @as(usize, id);
        if (idx >= _.exprs.len()) return HirExpr{};
        return _.exprs.get(idx) ?? HirExpr{};
    }

    fn callAt(id: CallId): HirCall {
        if (id == NONE_ID) return HirCall{};
        const idx = @as(usize, id);
        if (idx >= _.calls.len()) return HirCall{};
        return _.calls.get(idx) ?? HirCall{};
    }

    fn propAt(id: PropId): HirProp {
        if (id == NONE_ID) return HirProp{};
        const idx = @as(usize, id);
        if (idx >= _.props.len()) return HirProp{};
        return _.props.get(idx) ?? HirProp{};
    }

    fn memberAt(id: MemberId): HirMember {
        if (id == NONE_ID) return HirMember{};
        const idx = @as(usize, id);
        if (idx >= _.members.len()) return HirMember{};
        return _.members.get(idx) ?? HirMember{};
    }

    fn paramAt(id: ParamId): HirParam {
        if (id == NONE_ID) return HirParam{};
        const idx = @as(usize, id);
        if (idx >= _.params.len()) return HirParam{};
        return _.params.get(idx) ?? HirParam{};
    }

    fn fnAt(id: FnId): HirFn {
        if (id == NONE_ID) return HirFn{};
        const idx = @as(usize, id);
        if (idx >= _.fns.len()) return HirFn{};
        return _.fns.get(idx) ?? HirFn{};
    }

    fn classAt(id: ClassId): HirClass {
        if (id == NONE_ID) return HirClass{};
        const idx = @as(usize, id);
        if (idx >= _.classes.len()) return HirClass{};
        return _.classes.get(idx) ?? HirClass{};
    }

    fn patAt(id: PatId): HirPat {
        if (id == NONE_ID) return HirPat{};
        const idx = @as(usize, id);
        if (idx >= _.pats.len()) return HirPat{};
        return _.pats.get(idx) ?? HirPat{};
    }

    fn stmtAt(id: StmtId): HirStmt {
        if (id == NONE_ID) return HirStmt{};
        const idx = @as(usize, id);
        if (idx >= _.stmts.len()) return HirStmt{};
        return _.stmts.get(idx) ?? HirStmt{};
    }

    fn idsOf(list: IdList): []const u32 {
        const start = @as(usize, list.start);
        const end = start + @as(usize, list.len_val);
        const all = _.id_pool.slice();
        if (start >= all.len || end > all.len) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return all[start..end];
    }

    fn atomBytes(atom: Atom): []const u8 {
        if (atom == NONE_ID) return "";
        const idx = @as(usize, atom);
        const s = _.atoms.slice();
        if (idx >= s.len) return "";
        return s[idx].text.slice();
    }

    fn skipTypeAssertions(e: ExprId): ExprId {
        let cur = e;
        let guard: u32 = 0;
        while (cur != NONE_ID && guard < 64) : (guard += 1) {
            const node = _.exprAt(cur);
            if (node.kind == .TypeAssertion || node.kind == .Parenthesized) {
                cur = node.lhs;
            } else {
                break;
            }
        }
        return cur;
    }

    fn memberKey(e: ExprId): MemberKey? {
        const node = _.exprAt(e);
        if (node.kind == .Dot) {
            return MemberKey{ tag: .Name, atom: node.atom };
        }
        if (node.kind == .Index) {
            const idx_node = _.exprAt(node.rhs);
            if (idx_node.kind == .String || (idx_node.kind == .Literal && idx_node.constant.tag == .String)) {
                return MemberKey{ tag: .Name, atom: idx_node.constant.atom_val };
            }
            return MemberKey{ tag: .Computed, expr: node.rhs };
        }
        return null;
    }

    fn memberObject(e: ExprId): ExprId {
        const node = _.exprAt(e);
        if (node.kind == .Dot || node.kind == .Index) return node.lhs;
        return NONE_ID;
    }

    fn runtimePropKey(id: PropId): PropKey {
        return _.propAt(id).key;
    }

    fn sourceSlice(start: u32, end: u32): []const u8 {
        const src = _.source.slice();
        const s = @as(usize, start);
        const e = @as(usize, end);
        if (s >= src.len || e > src.len || s > e) return "";
        return src[s..e];
    }

    ~init() {
        let i: usize = 0;
        let s = _.atoms.sliceMut();
        while (i < s.len) : (i += 1) {
            s[i].text.~init();
        }
    }
}

pub struct Bound {
    bindings: List<Binding> = List<Binding>{},
    expr_symbol: List<SymbolId> = List<SymbolId>{},
    expr_parent: List<Parent> = List<Parent>{},
    stmt_parent: List<Parent> = List<Parent>{},
    expr_fn: List<FnId> = List<FnId>{},
    expr_private_name: List<PrivateNameId> = List<PrivateNameId>{},
    member_private_name: List<PrivateNameId> = List<PrivateNameId>{},
    member_owner: List<MemberOwner> = List<MemberOwner>{},
    fns: List<BoundFnInfo> = List<BoundFnInfo>{},
    id_pool: List<u32> = List<u32>{},
    expr_assign_target: List<ExprId> = List<ExprId>{},
    expr_is_free: List<u8> = List<u8>{},
    expr_is_cjs: List<u8> = List<u8>{},

    fn bindingAt(sym: SymbolId): Binding {
        if (sym == NONE_ID) return Binding{};
        const idx = @as(usize, sym);
        if (idx >= _.bindings.len()) return Binding{};
        return _.bindings.get(idx) ?? Binding{};
    }

    fn symbolOfExpr(e: ExprId): SymbolId {
        if (e == NONE_ID) return NONE_ID;
        const idx = @as(usize, e);
        if (idx >= _.expr_symbol.len()) return NONE_ID;
        return _.expr_symbol.get(idx) ?? NONE_ID;
    }

    fn parentOfExpr(e: ExprId): Parent {
        if (e == NONE_ID) return Parent{};
        const idx = @as(usize, e);
        if (idx >= _.expr_parent.len()) return Parent{};
        return _.expr_parent.get(idx) ?? Parent{};
    }

    fn parentOfStmt(s: StmtId): Parent {
        if (s == NONE_ID) return Parent{};
        const idx = @as(usize, s);
        if (idx >= _.stmt_parent.len()) return Parent{};
        return _.stmt_parent.get(idx) ?? Parent{};
    }

    fn fnOfExpr(e: ExprId): FnId {
        if (e == NONE_ID) return NONE_ID;
        const idx = @as(usize, e);
        if (idx >= _.expr_fn.len()) return NONE_ID;
        return _.expr_fn.get(idx) ?? NONE_ID;
    }

    fn fnInfoAt(f: FnId): BoundFnInfo {
        if (f == NONE_ID) return BoundFnInfo{};
        const idx = @as(usize, f);
        if (idx >= _.fns.len()) return BoundFnInfo{};
        return _.fns.get(idx) ?? BoundFnInfo{};
    }

    fn memberOwnerAt(m: MemberId): MemberOwner {
        if (m == NONE_ID) return MemberOwner{};
        const idx = @as(usize, m);
        if (idx >= _.member_owner.len()) return MemberOwner{};
        return _.member_owner.get(idx) ?? MemberOwner{};
    }

    fn privateNameOfMember(m: MemberId): PrivateNameId? {
        if (m == NONE_ID) return null;
        const idx = @as(usize, m);
        if (idx >= _.member_private_name.len()) return null;
        const v = _.member_private_name.get(idx) ?? NONE_ID;
        if (v == NONE_ID) return null;
        return v;
    }

    fn privateNameOfRef(e: ExprId): PrivateNameId? {
        if (e == NONE_ID) return null;
        const idx = @as(usize, e);
        if (idx >= _.expr_private_name.len()) return null;
        const v = _.expr_private_name.get(idx) ?? NONE_ID;
        if (v == NONE_ID) return null;
        return v;
    }

    fn assignTargetOf(e: ExprId): ExprId? {
        if (e == NONE_ID) return null;
        const idx = @as(usize, e);
        if (idx >= _.expr_assign_target.len()) return null;
        const v = _.expr_assign_target.get(idx) ?? NONE_ID;
        if (v == NONE_ID) return null;
        return v;
    }

    fn idsOf(list: IdList): []const u32 {
        const start = @as(usize, list.start);
        const end = start + @as(usize, list.len_val);
        const all = _.id_pool.slice();
        if (start >= all.len || end > all.len) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return all[start..end];
    }

    fn isFreeExpr(e: ExprId): bool {
        if (e == NONE_ID) return false;
        const idx = @as(usize, e);
        if (idx >= _.expr_is_free.len()) return false;
        return (_.expr_is_free.get(idx) ?? 0) != 0;
    }

    fn isFreeCjsExpr(e: ExprId): bool {
        if (e == NONE_ID) return false;
        const idx = @as(usize, e);
        if (idx >= _.expr_is_cjs.len()) return false;
        return (_.expr_is_cjs.get(idx) ?? 0) != 0;
    }
}

// ───────────────────────────── Scan Inputs & Resolved Form ─────────────────

pub enum ResolvedForm: u8 {
    Path,
    Url,
    Bare,
}

pub enum ImportSpecifierKind: u8 {
    Exact,
    Prefix,
    Pattern,
    Unknown,
}

pub struct ImportSpecifier {
    kind: ImportSpecifierKind = .Exact,
    start: ByteBuf = ByteBuf{},
    has_end: bool = false,
    end: ByteBuf = ByteBuf{},

    fn cloneSpec(): ImportSpecifier {
        return ImportSpecifier{
            kind: _.kind,
            start: _.start.cloneBuf(),
            has_end: _.has_end,
            end: _.end.cloneBuf(),
        };
    }

    fn eql(other: ImportSpecifier): bool {
        if (_.kind != other.kind || _.has_end != other.has_end) return false;
        if (!bytesEql(_.start.slice(), other.start.slice())) return false;
        if (_.has_end && !bytesEql(_.end.slice(), other.end.slice())) return false;
        return true;
    }
}

pub struct OpenParameter {
    fn_id: FnId = NONE_ID,
    param_idx: usize = 0,
    key_atom: Atom = NONE_ID,
}

pub struct DataFileEntry {
    specifier: Atom = NONE_ID,
    path_key: ByteBuf = ByteBuf{},
    value_text: ByteBuf = ByteBuf{},
    is_object: bool = false,
    is_array: bool = false,
}

pub struct ScanInputs {
    hir: HirFile = HirFile{},
    bound: Bound = Bound{},
    data_files: List<DataFileEntry> = List<DataFileEntry>{},
    env_vars: List<Atom> = List<Atom>{},
    is_commonjs: bool = false,
    file_dir: ByteBuf = ByteBuf{},
    file_name: ByteBuf = ByteBuf{},

    fn lookupDataFile(specifier: Atom, path_key: []const u8): DataFileEntry? {
        const items = _.data_files.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].specifier == specifier && bytesEql(items[i].path_key.slice(), path_key)) {
                return items[i];
            }
        }
        return null;
    }

    ~init() {
        let s = _.data_files.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].path_key.~init();
            s[i].value_text.~init();
        }
    }
}

// ───────────────────────────── Budgets & Core Types ────────────────────────

pub fn mostExpressionsFollowed(hir: *const HirFile): u32 {
    const n = hir.exprs.len();
    const twice: u32 = if (n > 0x7FFF_FFFF) 0xFFFF_FFFF else @as(u32, @intCast(n * 2));
    return if (twice > EXPRESSIONS_FOLLOWED_IN_ANY_FILE) twice else EXPRESSIONS_FOLLOWED_IN_ANY_FILE;
}

pub fn maxRevisitedExpressions(hir: *const HirFile, run_outs: u32): u32 {
    const base = mostExpressionsFollowed(hir);
    const shift = if (run_outs >= 16) @as(u32, 32) else run_outs * 2;
    const quartered: u32 = if (shift >= 32) 0 else (base >> @as(u5, @intCast(shift)));
    return if (quartered > EXPRESSIONS_FOLLOWED_IN_ANY_FILE) quartered else EXPRESSIONS_FOLLOWED_IN_ANY_FILE;
}

pub enum TextOrigin: u8 {
    Written,
    OwnDirectory,
    OwnDirectoryUrl,
}

pub struct Text {
    start: ByteBuf = ByteBuf{},
    has_end: bool = false,
    end: ByteBuf = ByteBuf{},
    origin: TextOrigin = .Written,

    static fn whole(bytes: []const u8): Text {
        return Text{
            start: ByteBuf.fromSlice(bytes),
            has_end: false,
            end: ByteBuf{},
            origin: .Written,
        };
    }

    static fn unknown(): Text {
        return Text{
            start: ByteBuf{},
            has_end: true,
            end: ByteBuf{},
            origin: .Written,
        };
    }

    fn startsAtOwnDirectory(): bool {
        return _.origin != .Written;
    }

    fn cloneText(): Text {
        return Text{
            start: _.start.cloneBuf(),
            has_end: _.has_end,
            end: _.end.cloneBuf(),
            origin: _.origin,
        };
    }

    fn copyFrom(*_, other: Text) {
        _.start.copyFrom(other.start);
        _.has_end = other.has_end;
        _.end.copyFrom(other.end);
        _.origin = other.origin;
    }

    fn push(*_, next: Text) {
        if (!_.has_end && _.start.isEmpty()) {
            _.copyFrom(next);
            return;
        }
        if (!_.has_end && bytesEql(_.start.slice(), "file://") && next.origin == .OwnDirectory) {
            _.copyFrom(next);
            _.origin = .OwnDirectoryUrl;
            return;
        }
        if (next.startsAtOwnDirectory()) {
            if (!_.has_end) {
                _.has_end = true;
                _.end.clear();
            } else {
                _.end.clear();
            }
            return;
        }
        if (!_.has_end) {
            pushWtf8(*_.start, next.start.slice());
            _.has_end = next.has_end;
            if (next.has_end) {
                _.end.copyFrom(next.end);
            } else {
                _.end.clear();
            }
        } else if (!next.has_end) {
            pushWtf8(*_.end, next.start.slice());
        } else {
            _.end.copyFrom(next.end);
        }
    }

    fn len(): usize {
        return _.start.len() + if (_.has_end) _.end.len() else 0;
    }

    fn eql(other: Text): bool {
        if (_.origin != other.origin || _.has_end != other.has_end) return false;
        if (!bytesEql(_.start.slice(), other.start.slice())) return false;
        if (_.has_end && !bytesEql(_.end.slice(), other.end.slice())) return false;
        return true;
    }

    fn hash(): u64 {
        let h = hashMix(0x517c_c1b7, @as(u64, @intFromEnum(_.origin)));
        h = hashMix(h, hashBytes(_.start.slice()));
        h = hashMix(h, if (_.has_end) 1 else 0);
        if (_.has_end) h = hashMix(h, hashBytes(_.end.slice()));
        return h;
    }
}

pub enum DataPlaceTag: u8 { Namespace, Path }
pub struct DataPlace {
    tag: DataPlaceTag = .Namespace,
    path: ByteBuf = ByteBuf{},

    fn clonePlace(): DataPlace {
        return DataPlace{ tag: _.tag, path: _.path.cloneBuf() };
    }

    fn eql(other: DataPlace): bool {
        if (_.tag != other.tag) return false;
        if (_.tag == .Path) return bytesEql(_.path.slice(), other.path.slice());
        return true;
    }

    fn hash(): u64 {
        let h = hashMix(0x1234_5678, @as(u64, @intFromEnum(_.tag)));
        if (_.tag == .Path) h = hashMix(h, hashBytes(_.path.slice()));
        return h;
    }
}

pub enum MemberNameTag: u8 { Public, Private }
pub struct MemberName {
    tag: MemberNameTag = .Public,
    atom: Atom = NONE_ID,
    priv_id: PrivateNameId = NONE_ID,

    static fn publicName(a: Atom): MemberName {
        return MemberName{ tag: .Public, atom: a };
    }

    static fn privateName(p: PrivateNameId): MemberName {
        return MemberName{ tag: .Private, priv_id: p };
    }

    fn eql(other: MemberName): bool {
        if (_.tag != other.tag) return false;
        return if (_.tag == .Public) _.atom == other.atom else _.priv_id == other.priv_id;
    }

    fn hash(): u64 {
        const k: u64 = if (_.tag == .Public) @as(u64, _.atom) else @as(u64, _.priv_id);
        return hashMix(@as(u64, @intFromEnum(_.tag)), k);
    }
}

pub enum PlaceTag: u8 { Variable, Property, Field }
pub struct Place {
    tag: PlaceTag = .Variable,
    symbol: SymbolId = NONE_ID,
    expr: ExprId = NONE_ID,
    atom: Atom = NONE_ID,
    member_name: MemberName = MemberName{},
    family: ClassId = NONE_ID,
    has_family: bool = false,
    around: ExprId = NONE_ID,
    has_around: bool = false,

    static fn variable(sym: SymbolId): Place {
        return Place{ tag: .Variable, symbol: sym };
    }

    static fn property(literal: ExprId, key: Atom): Place {
        return Place{ tag: .Property, expr: literal, atom: key };
    }

    static fn field(name: MemberName, family: ClassId?, around: ExprId?): Place {
        return Place{
            tag: .Field,
            member_name: name,
            family: family ?? NONE_ID,
            has_family: family != null,
            around: around ?? NONE_ID,
            has_around: around != null,
        };
    }

    fn eql(other: Place): bool {
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            .Variable => return _.symbol == other.symbol,
            .Property => return _.expr == other.expr && _.atom == other.atom,
            .Field => return _.member_name.eql(other.member_name) &&
                _.has_family == other.has_family &&
                (!_.has_family || _.family == other.family) &&
                _.has_around == other.has_around &&
                (!_.has_around || _.around == other.around),
        }
    }

    fn hash(): u64 {
        let h = hashMix(0x4242_4242, @as(u64, @intFromEnum(_.tag)));
        switch (_.tag) {
            .Variable => return hashMix(h, @as(u64, _.symbol)),
            .Property => return hashMix(hashMix(h, @as(u64, _.expr)), @as(u64, _.atom)),
            .Field => {
                h = hashMix(h, _.member_name.hash());
                h = hashMix(h, if (_.has_family) @as(u64, _.family) else 0xFFFF_FFFF);
                h = hashMix(h, if (_.has_around) @as(u64, _.around) else 0xFFFF_FFFF);
                return h;
            },
        }
    }
}

pub enum HeldTag: u8 {
    Text,
    Resolved,
    Url,
    Primitive,
    List,
    ListOf,
    SetOf,
    MapOf,
    Object,
    Function,
    Process,
    ImportMeta,
    Os,
    FunctionOfOs,
    PlainPattern,
    Data,
    Other,
    Itself,
    BelowItself,
}

// Compact handle-based representation of Held values to avoid recursive value-type cycles
// while preserving full structural equality, hashing, and RAII cleanup.
pub struct Held {
    tag: HeldTag = .Other,
    text: Text = Text{},
    resolved_form: ResolvedForm = .Path,
    primitive: Constant = Constant{},
    expr_id: ExprId = NONE_ID,
    fn_id: FnId = NONE_ID,
    atom: Atom = NONE_ID,
    is_at_end: bool = false,
    data_place: DataPlace = DataPlace{},
    place: Place = Place{},
    // For List (indexed slots), ListOf, SetOf, MapOf: flat pool indices into ValueArena or owned lists
    list_id: u32 = NONE_ID,

    static fn fromText(t: Text): Held {
        return Held{ tag: .Text, text: t };
    }

    static fn fromResolved(t: Text, form: ResolvedForm): Held {
        return Held{ tag: .Resolved, text: t, resolved_form: form };
    }

    static fn fromUrl(t: Text): Held {
        return Held{ tag: .Url, text: t };
    }

    static fn fromPrimitive(c: Constant): Held {
        return Held{ tag: .Primitive, primitive: c };
    }

    static fn fromObject(e: ExprId): Held {
        return Held{ tag: .Object, expr_id: e };
    }

    static fn fromFunction(f: FnId): Held {
        return Held{ tag: .Function, fn_id: f };
    }

    static fn fromList(id: u32): Held {
        return Held{ tag: .List, list_id: id };
    }

    static fn fromListOf(id: u32): Held {
        return Held{ tag: .ListOf, list_id: id };
    }

    static fn fromSetOf(id: u32): Held {
        return Held{ tag: .SetOf, list_id: id };
    }

    static fn fromMapOf(id: u32): Held {
        return Held{ tag: .MapOf, list_id: id };
    }

    static fn fromPlainPattern(letters: []const u8, is_at_end: bool): Held {
        return Held{
            tag: .PlainPattern,
            text: Text.whole(letters),
            is_at_end: is_at_end,
        };
    }

    static fn fromData(specifier: Atom, place: DataPlace): Held {
        return Held{
            tag: .Data,
            atom: specifier,
            data_place: place,
        };
    }

    static fn fromItself(p: Place): Held {
        return Held{ tag: .Itself, place: p };
    }

    static fn fromBelowItself(p: Place): Held {
        return Held{ tag: .BelowItself, place: p };
    }

    fn canBeChanged(): bool {
        return _.tag == .List || _.tag == .ListOf || _.tag == .SetOf || _.tag == .MapOf || _.tag == .Object;
    }

    fn cloneHeld(): Held {
        return Held{
            tag: _.tag,
            text: _.text.cloneText(),
            resolved_form: _.resolved_form,
            primitive: _.primitive,
            expr_id: _.expr_id,
            fn_id: _.fn_id,
            atom: _.atom,
            is_at_end: _.is_at_end,
            data_place: _.data_place.clonePlace(),
            place: _.place,
            list_id: _.list_id,
        };
    }

    fn eql(other: Held): bool {
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            .Text, .Url => return _.text.eql(other.text),
            .Resolved => return _.resolved_form == other.resolved_form && _.text.eql(other.text),
            .Primitive => return _.primitive.eql(other.primitive),
            .List, .ListOf, .SetOf, .MapOf => return _.list_id == other.list_id,
            .Object => return _.expr_id == other.expr_id,
            .Function => return _.fn_id == other.fn_id,
            .FunctionOfOs => return _.atom == other.atom,
            .PlainPattern => return _.is_at_end == other.is_at_end && _.text.eql(other.text),
            .Data => return _.atom == other.atom && _.data_place.eql(other.data_place),
            .Itself, .BelowItself => return _.place.eql(other.place),
            .Process, .ImportMeta, .Os, .Other => return true,
        }
    }

    fn hash(): u64 {
        let h = hashMix(0x7f4a_7c15, @as(u64, @intFromEnum(_.tag)));
        switch (_.tag) {
            .Text, .Url => return hashMix(h, _.text.hash()),
            .Resolved => return hashMix(hashMix(h, _.text.hash()), @as(u64, @intFromEnum(_.resolved_form))),
            .Primitive => return hashMix(h, _.primitive.hash()),
            .List, .ListOf, .SetOf, .MapOf => return hashMix(h, @as(u64, _.list_id)),
            .Object => return hashMix(h, @as(u64, _.expr_id)),
            .Function => return hashMix(h, @as(u64, _.fn_id)),
            .FunctionOfOs => return hashMix(h, @as(u64, _.atom)),
            .PlainPattern => return hashMix(hashMix(h, _.text.hash()), if (_.is_at_end) 1 else 0),
            .Data => return hashMix(hashMix(h, @as(u64, _.atom)), _.data_place.hash()),
            .Itself, .BelowItself => return hashMix(h, _.place.hash()),
            .Process, .ImportMeta, .Os, .Other => return h,
        }
    }
}

pub struct Values {
    items: List<Held> = List<Held>{},

    static fn empty(): Values { return Values{}; }

    static fn single(val: Held): Values {
        let v = Values{};
        v.items.push(val);
        return v;
    }

    fn len(): usize { return _.items.len(); }
    fn isEmpty(): bool { return _.items.isEmpty(); }
    fn slice(): []const Held { return _.items.slice(); }
    fn sliceMut(*_): []Held { return _.items.sliceMut(); }

    fn push(*_, val: Held) {
        _.items.push(val);
    }

    fn pushUnique(*_, val: Held) {
        const s = _.items.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].eql(val)) return;
        }
        _.items.push(val);
    }

    fn cloneValues(): Values {
        let out = Values{};
        const s = _.items.slice();
        out.items.ensureCap(s.len);
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            out.items.push(s[i].cloneHeld());
        }
        return out;
    }

    fn truncate(*_, n: usize) {
        if (n >= _.items.len()) return;
        let s = _.items.sliceMut();
        let i = n;
        while (i < s.len) : (i += 1) {
            s[i].~init();
        }
        _.items.truncate(n);
    }

    ~init() {
        let s = _.items.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].~init();
        }
    }
}

// Arena holding nested List / ListOf / SetOf / MapOf payloads by u32 handle
pub struct ListSlots {
    slots: List<Values> = List<Values>{},

    fn cloneSlots(): ListSlots {
        let out = ListSlots{};
        const s = _.slots.slice();
        out.slots.ensureCap(s.len);
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            out.slots.push(s[i].cloneValues());
        }
        return out;
    }

    ~init() {
        let s = _.slots.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].~init();
        }
    }
}

pub struct ValueArena {
    tuples: List<ListSlots> = List<ListSlots>{},
    collections: List<Values> = List<Values>{},

    fn allocTuple(*_, slots: ListSlots): u32 {
        const id = @as(u32, @intCast(_.tuples.len()));
        _.tuples.push(slots);
        return id;
    }

    fn allocCollection(*_, vals: Values): u32 {
        const id = @as(u32, @intCast(_.collections.len()));
        _.collections.push(vals);
        return id;
    }

    fn tupleAt(id: u32): []const Values {
        if (id == NONE_ID) {
            let empty: [0]Values = undefined;
            return empty[0..0];
        }
        const idx = @as(usize, id);
        const all = _.tuples.slice();
        if (idx >= all.len) {
            let empty: [0]Values = undefined;
            return empty[0..0];
        }
        return all[idx].slots.slice();
    }

    fn collectionAt(id: u32): []const Held {
        if (id == NONE_ID) {
            let empty: [0]Held = undefined;
            return empty[0..0];
        }
        const idx = @as(usize, id);
        const all = _.collections.slice();
        if (idx >= all.len) {
            let empty: [0]Held = undefined;
            return empty[0..0];
        }
        return all[idx].slice();
    }

    ~init() {
        let ts = _.tuples.sliceMut();
        let i: usize = 0;
        while (i < ts.len) : (i += 1) {
            ts[i].~init();
        }
        let cs = _.collections.sliceMut();
        i = 0;
        while (i < cs.len) : (i += 1) {
            cs[i].~init();
        }
    }
}

pub enum FieldOwnerTag: u8 { This, Class, Instance, AnyObject }
pub struct FieldOwner {
    tag: FieldOwnerTag = .AnyObject,
    symbol: SymbolId = NONE_ID,
    class_id: ClassId = NONE_ID,
}

pub enum MemberFunctionTag: u8 { Method, Setter }
pub struct MemberFunction {
    tag: MemberFunctionTag = .Method,
    name: Atom = NONE_ID,
}

pub enum UrlBase: u8 { Written, Resolved }

pub enum ConditionTag: u8 { Test, Constant, Environment }
pub struct Condition {
    tag: ConditionTag = .Test,
    stmt: StmtId = NONE_ID,
    symbol: SymbolId = NONE_ID,
    atom: Atom = NONE_ID,

    fn eql(other: Condition): bool {
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            .Test => return _.stmt == other.stmt,
            .Constant => return _.symbol == other.symbol,
            .Environment => return _.atom == other.atom,
        }
    }
}

pub struct AssumptionItem {
    cond: Condition = Condition{},
    truth: bool = false,
}

pub struct Assumptions {
    items: List<AssumptionItem> = List<AssumptionItem>{},

    fn push(*_, cond: Condition, truth: bool) {
        const s = _.items.slice();
        for (it of s) {
            if (it.cond.eql(cond) && it.truth == truth) return;
        }
        _.items.push(AssumptionItem{ cond: cond, truth: truth });
    }

    fn cloneAssumptions(): Assumptions {
        return Assumptions{ items: _.items.cloneList() };
    }
}

pub fn mayHoldTogether(left: *const Assumptions, right: *const Assumptions): bool {
    const ls = left.items.slice();
    const rs = right.items.slice();
    for (it of ls) {
        for (other of rs) {
            if (other.cond.eql(it.cond) && other.truth != it.truth) return false;
        }
    }
    return true;
}

pub fn addAssumptions(to: *Assumptions, from_a: *const Assumptions) {
    const s = from_a.items.slice();
    for (it of s) {
        to.push(it.cond, it.truth);
    }
}

pub enum PartOfPathTag: u8 { Written, Held }
pub struct PartOfPath {
    tag: PartOfPathTag = .Written,
    expr: ExprId = NONE_ID,
    values: Values = Values{},

    fn clonePart(): PartOfPath {
        return PartOfPath{
            tag: _.tag,
            expr: _.expr,
            values: _.values.cloneValues(),
        };
    }
}

pub struct HashPlace {
    hash_val: u64 = 0,
    index: usize = 0,
}

pub struct DistinctHeld {
    all: Values = Values{},
    places: List<HashPlace> = List<HashPlace>{},

    static fn fromValues(vals: Values): DistinctHeld {
        return DistinctHeld{ all: vals, places: List<HashPlace>{} };
    }

    fn add(*_, val: Held) {
        if (_.all.len() < FEW_ENOUGH_TO_COMPARE) {
            const s = _.all.slice();
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                if (s[i].eql(val)) return;
            }
            _.all.push(val);
            return;
        }
        if (_.places.isEmpty()) {
            const s = _.all.slice();
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                _.places.push(HashPlace{ hash_val: s[i].hash(), index: i });
            }
        }
        const h = val.hash();
        const ps = _.places.slice();
        const s = _.all.slice();
        let i: usize = 0;
        while (i < ps.len) : (i += 1) {
            if (ps[i].hash_val == h) {
                const idx = ps[i].index;
                if (idx < s.len && s[idx].eql(val)) return;
            }
        }
        const end = _.all.len();
        _.places.push(HashPlace{ hash_val: h, index: end });
        _.all.push(val);
    }

    fn truncate(*_, length: usize) {
        if (_.all.len() > length) {
            _.all.truncate(length);
            let out = List<HashPlace>{};
            const ps = _.places.slice();
            for (p of ps) {
                if (p.index < length) out.push(p);
            }
            _.places.~init();
            _.places = out;
        }
    }
}

pub enum Listing: u8 { Keys, Values, Entries }

pub fn countLayersThatCanBeChanged(arena: *const ValueArena, values: []const Held): u32 {
    let best: u32 = 0;
    for (h of values) {
        let cur: u32 = 0;
        if (h.tag == .List) {
            const slots = arena.tupleAt(h.list_id);
            let sub: u32 = 0;
            for (slot of slots) {
                const d = countLayersThatCanBeChanged(arena, slot.slice());
                if (d > sub) sub = d;
            }
            cur = 1 + sub;
        } else if (h.tag == .ListOf || h.tag == .SetOf) {
            cur = 1 + countLayersThatCanBeChanged(arena, arena.collectionAt(h.list_id));
        } else if (h.tag == .Object) {
            cur = 1;
        }
        if (cur > best) best = cur;
    }
    return best;
}

pub fn withValue(vals: Values, val: Held): Values {
    let d = DistinctHeld.fromValues(vals);
    d.add(val);
    return d.all.cloneValues();
}

pub fn withUndefined(vals: Values): Values {
    return withValue(vals, Held.fromPrimitive(Constant{ tag: .Undefined }));
}

pub fn readAbsent(key: []const u8): Held {
    if (isInObjectPrototype(key)) return Held{ tag: .Other };
    return Held.fromPrimitive(Constant{ tag: .Undefined });
}

pub struct KeyExprEntry {
    key: ByteBuf = ByteBuf{},
    expr: ExprId = NONE_ID,
}

pub fn keepLastOfEachKey(written: *List<KeyExprEntry>) {
    let seen = List<ByteBuf>{};
    let flags = List<u8>{};
    const s = written.slice();
    flags.ensureCap(s.len);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        flags.push(0);
    }
    i = s.len;
    while (i > 0) {
        i -= 1;
        let found = false;
        const k = s[i].key.slice();
        const ss = seen.slice();
        for (prev of ss) {
            if (bytesEql(prev.slice(), k)) {
                found = true;
                break;
            }
        }
        if (!found) {
            seen.push(ByteBuf.fromSlice(k));
            flags.set(i, 1);
        }
    }
    let out = List<KeyExprEntry>{};
    i = 0;
    while (i < s.len) : (i += 1) {
        if ((flags.get(i) ?? 0) != 0) {
            out.push(KeyExprEntry{ key: s[i].key.cloneBuf(), expr: s[i].expr });
        }
    }
    let ms = written.sliceMut();
    i = 0;
    while (i < ms.len) : (i += 1) {
        ms[i].key.~init();
    }
    written.clear();
    let os = out.slice();
    i = 0;
    while (i < os.len) : (i += 1) {
        written.push(KeyExprEntry{ key: os[i].key.cloneBuf(), expr: os[i].expr });
    }
    let oms = out.sliceMut();
    i = 0;
    while (i < oms.len) : (i += 1) {
        oms[i].key.~init();
    }
    let sms = seen.sliceMut();
    i = 0;
    while (i < sms.len) : (i += 1) {
        sms[i].~init();
    }
}

// ───────────────────────────── NestedRanges & MembersByName ────────────────

pub struct NestedRangeItem {
    range: SpanRange = SpanRange{},
    val: u32 = NONE_ID,
    around: u32 = NONE_ID,
}

pub struct RawRangeItem {
    range: SpanRange = SpanRange{},
    val: u32 = NONE_ID,
}

pub struct NestedRanges {
    items: List<NestedRangeItem> = List<NestedRangeItem>{},

    static fn build(raw: *List<RawRangeItem>): NestedRanges {
        // Insertion/shell sort by (start asc, end desc)
        let s = raw.sliceMut();
        let i: usize = 1;
        while (i < s.len) : (i += 1) {
            const cur = s[i];
            let j = i;
            while (j > 0) {
                const prev = s[j - 1];
                const before = prev.range.start > cur.range.start ||
                    (prev.range.start == cur.range.start && prev.range.end < cur.range.end);
                if (!before) break;
                s[j] = prev;
                j -= 1;
            }
            s[j] = cur;
        }
        let nested = List<NestedRangeItem>.withCapacity(s.len);
        let open = List<u32>{};
        i = 0;
        while (i < s.len) : (i += 1) {
            const it = s[i];
            while (!open.isEmpty()) {
                const top = open.last() ?? 0;
                const top_item = nested.get(@as(usize, top)) ?? NestedRangeItem{};
                if (top_item.range.end <= it.range.start) {
                    * = open.pop();
                } else {
                    break;
                }
            }
            const around = open.last() ?? NONE_ID;
            open.push(@as(u32, @intCast(nested.len())));
            nested.push(NestedRangeItem{ range: it.range, val: it.val, around: around });
        }
        return NestedRanges{ items: nested };
    }

    fn aroundFirst(place: u32): u32? {
        const s = _.items.slice();
        if (s.len == 0) return null;
        // Binary search for partition_point(|it| it.range.start <= place)
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid].range.start <= place) lo = mid + 1 else hi = mid;
        }
        if (lo == 0) return null;
        let cur: usize = lo - 1;
        let guard: usize = 0;
        while (cur < s.len && guard < 1024) : (guard += 1) {
            if (s[cur].range.contains(place)) return s[cur].val;
            if (s[cur].around == NONE_ID) break;
            cur = @as(usize, s[cur].around);
        }
        return null;
    }

    fn aroundAll(place: u32, out: *List<u32>) {
        const s = _.items.slice();
        if (s.len == 0) return;
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid].range.start <= place) lo = mid + 1 else hi = mid;
        }
        if (lo == 0) return;
        let cur: usize = lo - 1;
        let guard: usize = 0;
        while (cur < s.len && guard < 1024) : (guard += 1) {
            if (s[cur].range.contains(place)) out.push(s[cur].val);
            if (s[cur].around == NONE_ID) break;
            cur = @as(usize, s[cur].around);
        }
    }
}

pub struct ParamPropRef {
    fn_id: FnId = NONE_ID,
    place: usize = 0,
}

pub struct MembersUnderName {
    name: MemberName = MemberName{},
    has_family: bool = false,
    family: ClassId = NONE_ID,
    of_classes: List<MemberId> = List<MemberId>{},
    parameter_properties: List<ParamPropRef> = List<ParamPropRef>{},
    stores: List<ExprId> = List<ExprId>{},
    in_literals: NestedRanges = NestedRanges{},
}

pub struct ExprClassPair {
    expr: ExprId = NONE_ID,
    class_id: ClassId = NONE_ID,
}

pub struct AtomExprList {
    atom: Atom = NONE_ID,
    exprs: List<ExprId> = List<ExprId>{},
}

pub struct MembersByName {
    entries: List<MembersUnderName> = List<MembersUnderName>{},
    members_of_classes: NestedRanges = NestedRanges{},
    families_of_classes: List<ClassId> = List<ClassId>{},
    families_with_returning_constructors: List<ClassId> = List<ClassId>{},
    super_calls: List<ExprId> = List<ExprId>{},
    heirs: List<ExprClassPair> = List<ExprClassPair>{},
    calls: List<AtomExprList> = List<AtomExprList>{},

    fn findEntryIdx(name: MemberName, family: ClassId?): usize? {
        const fam = if (name.tag == .Public) family else null;
        const has_fam = fam != null;
        const fam_id = fam ?? NONE_ID;
        const s = _.entries.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].name.eql(name) && s[i].has_family == has_fam && (!has_fam || s[i].family == fam_id)) {
                return i;
            }
        }
        return null;
    }

    fn ensureEntryIdx(*_, name: MemberName, family: ClassId?): usize {
        if (idx := _.findEntryIdx(name, family)) return idx;
        const fam = if (name.tag == .Public) family else null;
        const idx = _.entries.len();
        _.entries.push(MembersUnderName{
            name: name,
            has_family: fam != null,
            family: fam ?? NONE_ID,
        });
        return idx;
    }

    fn findFamilyAt(place: u32): ClassId? {
        const cls = _.members_of_classes.aroundFirst(place) ?? return null;
        const idx = @as(usize, cls);
        if (idx >= _.families_of_classes.len()) return null;
        return _.families_of_classes.get(idx);
    }

    fn hasReturningConstructor(family: ClassId): bool {
        return containsU32(_.families_with_returning_constructors.slice(), family);
    }

    fn heirOf(heritage: ExprId): ClassId? {
        for (pair of _.heirs.slice()) {
            if (pair.expr == heritage) return pair.class_id;
        }
        return null;
    }

    fn callsOfAtom(atom: Atom): []const ExprId {
        for (entry of _.calls.slice()) {
            if (entry.atom == atom) return entry.exprs.slice();
        }
        let empty: [0]ExprId = undefined;
        return empty[0..0];
    }

    fn addCall(*_, atom: Atom, call_expr: ExprId) {
        let s = _.calls.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].atom == atom) {
                s[i].exprs.push(call_expr);
                return;
            }
        }
        let list = List<ExprId>{};
        list.push(call_expr);
        _.calls.push(AtomExprList{ atom: atom, exprs: list });
    }

    static fn build(hir: *const HirFile, bound: *const Bound): MembersByName {
        let m = MembersByName{};
        // 1. Build class families
        const num_classes = hir.classes.len();
        m.families_of_classes.ensureCap(num_classes);
        let i: usize = 0;
        while (i < num_classes) : (i += 1) {
            m.families_of_classes.push(NONE_ID);
        }
        let below = List<ClassId>{};
        i = 0;
        while (i < num_classes) : (i += 1) {
            let top = @as(ClassId, @intCast(i));
            let family: ClassId = top;
            while (true) {
                const known = m.families_of_classes.get(@as(usize, top)) ?? NONE_ID;
                if (known != NONE_ID) {
                    family = known;
                    break;
                }
                m.families_of_classes.set(@as(usize, top), top);
                below.push(top);
                const ext = hir.classAt(top).extends_expr;
                if (ext == NONE_ID) {
                    family = top;
                    break;
                }
                const heritage = hir.skipTypeAssertions(ext);
                if (next_cls := findClassNamedBy(hir, bound, heritage)) {
                    top = next_cls;
                } else {
                    family = top;
                    break;
                }
            }
            for (b_cls of below.slice()) {
                m.families_of_classes.set(@as(usize, b_cls), family);
            }
            below.clear();
        }
        // 2. Scan class members
        let places = List<RawRangeItem>{};
        const num_members = hir.members.len();
        i = 0;
        while (i < num_members) : (i += 1) {
            const id = @as(MemberId, @intCast(i));
            const owner = bound.memberOwnerAt(id);
            if (owner.tag != .Class) continue;
            const cls = owner.id;
            const fam = m.families_of_classes.get(@as(usize, cls)) ?? cls;
            const mem = hir.memberAt(id);
            if ((mem.flags & FLAG_AMBIENT) != 0) continue;
            if (mem.kind == .Constructor && returnsValue(hir, bound, mem.func)) {
                * = insertUniqueU32(*m.families_with_returning_constructors, fam);
            }
            places.push(RawRangeItem{ range: SpanRange{ start: mem.pos, end: mem.end }, val: cls });
            if (mem.key.tag == .Name && mem.key.atom != NONE_ID) {
                const eidx = m.ensureEntryIdx(MemberName.publicName(mem.key.atom), fam);
                let es = m.entries.sliceMut();
                es[eidx].of_classes.push(id);
            } else if (priv_id := bound.privateNameOfMember(id)) {
                const eidx = m.ensureEntryIdx(MemberName.privateName(priv_id), fam);
                let es = m.entries.sliceMut();
                es[eidx].of_classes.push(id);
            }
        }
        m.members_of_classes = NestedRanges.build(*places);
        // 3. Scan parameter properties
        const num_fns = hir.fns.len();
        i = 0;
        while (i < num_fns) : (i += 1) {
            const fn_id = @as(FnId, @intCast(i));
            const fnode = hir.fnAt(fn_id);
            const param_ids = hir.idsOf(fnode.params);
            let pi: usize = 0;
            while (pi < param_ids.len) : (pi += 1) {
                const param = hir.paramAt(param_ids[pi]);
                if ((param.flags & FLAG_PARAMETER_PROPERTY) != 0) {
                    const pat = hir.patAt(param.pat);
                    if (pat.kind == .Ident && pat.atom != NONE_ID) {
                        const finfo = bound.fnInfoAt(fn_id);
                        let fam_opt: ClassId? = null;
                        if (finfo.owner.tag == .Member) {
                            const mowner = bound.memberOwnerAt(finfo.owner.id);
                            if (mowner.tag == .Class) {
                                fam_opt = m.families_of_classes.get(@as(usize, mowner.id));
                            }
                        }
                        const eidx = m.ensureEntryIdx(MemberName.publicName(pat.atom), fam_opt);
                        let es = m.entries.sliceMut();
                        es[eidx].parameter_properties.push(ParamPropRef{ fn_id: fn_id, place: pi });
                    }
                }
            }
        }
        // 4. Scan expressions for stores, object literal properties, super calls, method calls
        const num_exprs = hir.exprs.len();
        i = 0;
        while (i < num_exprs) : (i += 1) {
            const e = @as(ExprId, @intCast(i));
            const node = hir.exprAt(e);
            if (node.kind == .Dot || node.kind == .Index) {
                let mname_opt: MemberName? = null;
                if (mk := hir.memberKey(e)) {
                    if (mk.tag == .Name && mk.atom != NONE_ID) {
                        mname_opt = MemberName.publicName(mk.atom);
                    } else if (mk.tag == .PrivateName) {
                        if (p := bound.privateNameOfRef(e)) {
                            mname_opt = MemberName.privateName(p);
                        }
                    }
                }
                if (mname := mname_opt) {
                    const outer = outermostCast(hir, bound, e);
                    if (bound.assignTargetOf(outer) != null) {
                        const obj = hir.skipTypeAssertions(node.lhs);
                        const is_this = hir.exprAt(obj).kind == .This;
                        const fam_opt = if (is_this) m.findFamilyAt(node.pos) else null;
                        const eidx = m.ensureEntryIdx(mname, fam_opt);
                        let es = m.entries.sliceMut();
                        es[eidx].stores.push(e);
                    }
                }
            } else if (node.kind == .Call) {
                const call = hir.callAt(node.call_id);
                const callee = hir.skipTypeAssertions(call.callee);
                if (hir.exprAt(callee).kind == .Super) {
                    m.super_calls.push(e);
                } else if (mk := hir.memberKey(callee)) {
                    if (mk.tag == .Name && mk.atom != NONE_ID) {
                        m.addCall(mk.atom, e);
                    }
                }
            }
        }
        // 5. Record class heritage heirs
        i = 0;
        while (i < num_classes) : (i += 1) {
            const cls = @as(ClassId, @intCast(i));
            const ext = hir.classAt(cls).extends_expr;
            if (ext != NONE_ID) {
                m.heirs.push(ExprClassPair{ expr: hir.skipTypeAssertions(ext), class_id: cls });
            }
        }
        return m;
    }

    ~init() {
        let es = _.entries.sliceMut();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            es[i].~init();
        }
        let cs = _.calls.sliceMut();
        i = 0;
        while (i < cs.len) : (i += 1) {
            cs[i].exprs.~init();
        }
    }
}

pub fn outermostCast(hir: *const HirFile, bound: *const Bound, e: ExprId): ExprId {
    let cur = e;
    let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        const p = bound.parentOfExpr(cur);
        if (p.tag == .Expr) {
            const pk = hir.exprAt(p.id).kind;
            if (pk == .TypeAssertion || pk == .Parenthesized) {
                cur = p.id;
                continue;
            }
        }
        break;
    }
    return cur;
}

pub fn settledSymbol(hir: *const HirFile, bound: *const Bound, e: ExprId): SymbolId? {
    const inner = hir.skipTypeAssertions(e);
    if (hir.exprAt(inner).kind != .Ident) return null;
    const sym = bound.symbolOfExpr(inner);
    if (sym == NONE_ID) return null;
    const b = bound.bindingAt(sym);
    if (b.stability == .Reassigned) return null;
    return sym;
}

pub fn findClassNamedBy(hir: *const HirFile, bound: *const Bound, name: ExprId): ClassId? {
    const sym = settledSymbol(hir, bound, name) ?? return null;
    const b = bound.bindingAt(sym);
    if (b.init_val.tag == .Class && b.init_val.class_id != NONE_ID) return b.init_val.class_id;
    if (b.init_val.tag == .Expression && b.init_val.expr != NONE_ID) {
        const w = hir.exprAt(hir.skipTypeAssertions(b.init_val.expr));
        if (w.kind == .Class && w.class_id != NONE_ID) return w.class_id;
    }
    return null;
}

pub fn returnsValue(hir: *const HirFile, bound: *const Bound, function: FnId): bool {
    const info = bound.fnInfoAt(function);
    const rets = bound.idsOf(info.returns);
    for (r of rets) {
        const st = hir.stmtAt(r);
        if (st.kind == .Return && st.expr != NONE_ID) return true;
    }
    return false;
}

pub struct AtomExprPair {
    atom: Atom = NONE_ID,
    expr: ExprId = NONE_ID,
}

pub struct YieldEntry {
    fn_id: FnId = NONE_ID,
    value: ExprId = NONE_ID,
    star: bool = false,
}

pub struct OverwritingStoreCache {
    symbol: SymbolId = NONE_ID,
    has_val: bool = false,
    parent: Parent = Parent{},
    pos: u32 = 0,
}

pub struct WrittenNames {
    ident_exprs: List<AtomExprPair> = List<AtomExprPair>{},
    ident_built: bool = false,
    run_outs: u32 = 0,
    overwriting_stores: List<OverwritingStoreCache> = List<OverwritingStoreCache>{},
    members_built: bool = false,
    members_cache: MembersByName = MembersByName{},
    yields_built: bool = false,
    yields: List<YieldEntry> = List<YieldEntry>{},

    fn ensureIdents(*_, hir: *const HirFile) {
        if (_.ident_built) return;
        _.ident_built = true;
        const n = hir.exprs.len();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const node = hir.exprAt(@as(ExprId, @intCast(i)));
            if (node.kind == .Ident && node.atom != NONE_ID) {
                _.ident_exprs.push(AtomExprPair{ atom: node.atom, expr: @as(ExprId, @intCast(i)) });
            }
        }
        // Sort by atom ascending
        let s = _.ident_exprs.sliceMut();
        i = 1;
        while (i < s.len) : (i += 1) {
            const cur = s[i];
            let j = i;
            while (j > 0 && s[j - 1].atom > cur.atom) {
                s[j] = s[j - 1];
                j -= 1;
            }
            s[j] = cur;
        }
    }

    fn findExpressions(*_, hir: *const HirFile, name: Atom, out: *List<ExprId>) {
        _.ensureIdents(hir);
        const s = _.ident_exprs.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid].atom < name) lo = mid + 1 else hi = mid;
        }
        let i = lo;
        while (i < s.len && s[i].atom == name) : (i += 1) {
            out.push(s[i].expr);
        }
    }

    fn members(*_, hir: *const HirFile, bound: *const Bound): *const MembersByName {
        if (!_.members_built) {
            _.members_built = true;
            _.members_cache.~init();
            _.members_cache = MembersByName.build(hir, bound);
        }
        return &_.members_cache;
    }

    fn yieldsOf(*_, hir: *const HirFile, bound: *const Bound, generator: FnId, out: *List<YieldEntry>) {
        if (!_.yields_built) {
            _.yields_built = true;
            const n = hir.exprs.len();
            let i: usize = 0;
            while (i < n) : (i += 1) {
                const e = @as(ExprId, @intCast(i));
                const node = hir.exprAt(e);
                if (node.kind == .Yield && node.lhs != NONE_ID) {
                    if (f := findFunctionOfExpression(bound, e)) {
                        _.yields.push(YieldEntry{ fn_id: f, value: node.lhs, star: node.bool_flag });
                    }
                }
            }
        }
        for (y of _.yields.slice()) {
            if (y.fn_id == generator) out.push(y);
        }
    }
}

pub struct AtomPair {
    first: Atom = NONE_ID,
    second: Atom = NONE_ID,
}

pub struct AskedOfDataFiles {
    items: List<AtomPair> = List<AtomPair>{},

    fn record(*_, specifier: Atom, key: Atom) {
        for (it of _.items.slice()) {
            if (it.first == specifier && it.second == key) return;
        }
        _.items.push(AtomPair{ first: specifier, second: key });
    }

    fn take(*_): List<AtomPair> {
        let out = _.items.cloneList();
        _.items.clear();
        return out;
    }
}

pub struct AskedOfOwnExports {
    items: List<Atom> = List<Atom>{},

    fn record(*_, name: Atom) {
        * = insertUniqueU32(*_.items, name);
    }

    fn take(*_): List<Atom> {
        let out = _.items.cloneList();
        _.items.clear();
        return out;
    }
}

// ───────────────────────────── Follower State Types ────────────────────────

pub enum FollowedKeyTag: u8 { Expr, Symbol, Property, AnyProperty, Passed }
pub struct FollowedKey {
    tag: FollowedKeyTag = .Expr,
    id: u32 = NONE_ID,
    atom: Atom = NONE_ID,
    arg_pos: u32 = NONE_ID,
    has_arg_pos: bool = false,

    static fn exprKey(e: ExprId): FollowedKey {
        return FollowedKey{ tag: .Expr, id: e };
    }

    static fn symbolKey(s: SymbolId): FollowedKey {
        return FollowedKey{ tag: .Symbol, id: s };
    }

    static fn propKey(literal: ExprId, key: Atom): FollowedKey {
        return FollowedKey{ tag: .Property, id: literal, atom: key };
    }

    static fn anyPropKey(literal: ExprId): FollowedKey {
        return FollowedKey{ tag: .AnyProperty, id: literal };
    }

    static fn passedKey(name: Atom, pos: u32?): FollowedKey {
        return FollowedKey{
            tag: .Passed,
            atom: name,
            arg_pos: pos ?? NONE_ID,
            has_arg_pos: pos != null,
        };
    }

    fn eql(other: FollowedKey): bool {
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            .Expr, .Symbol, .AnyProperty => return _.id == other.id,
            .Property => return _.id == other.id && _.atom == other.atom,
            .Passed => return _.atom == other.atom &&
                _.has_arg_pos == other.has_arg_pos &&
                (!_.has_arg_pos || _.arg_pos == other.arg_pos),
        }
    }
}

pub struct Followed {
    has_values: bool = false,
    values: Values = Values{},
    has_open_parameter: bool = false,
    open_parameter: OpenParameter = OpenParameter{},
    reads_data_file: bool = false,
    meets_stand_in: bool = false,

    fn cloneFollowed(): Followed {
        return Followed{
            has_values: _.has_values,
            values: _.values.cloneValues(),
            has_open_parameter: _.has_open_parameter,
            open_parameter: _.open_parameter,
            reads_data_file: _.reads_data_file,
            meets_stand_in: _.meets_stand_in,
        };
    }
}

pub struct FollowedEntry {
    ctx: u32 = 0,
    key: FollowedKey = FollowedKey{},
    val: Followed = Followed{},
    dep_mask: u128 = 0,
}

pub struct MetInProgress {
    places: u128 = 0,
    function_depth: usize = 0xFFFF_FFFF,

    static fn none(): MetInProgress {
        return MetInProgress{ places: 0, function_depth: 0xFFFF_FFFF };
    }

    fn meetPlace(*_, place: usize) {
        const clamped: usize = if (place > 127) 127 else place;
        _.places |= (@as(u128, 1) << @as(u7, @intCast(clamped)));
    }

    fn meetsPlace(place: usize): bool {
        const clamped: usize = if (place > 127) 127 else place;
        return ((_.places >> @as(u7, @intCast(clamped))) & 1) == 1;
    }

    fn forgetPlace(*_, place: usize) {
        if (place < 127) {
            _.places &= ~(@as(u128, 1) << @as(u7, @intCast(place)));
        }
    }

    fn mergeFrom(*_, other: MetInProgress) {
        _.places |= other.places;
        if (other.function_depth < _.function_depth) {
            _.function_depth = other.function_depth;
        }
    }
}

pub enum Folder: u8 { OfFile, WorkingDirectory, OfCaller }

pub enum FoundForm: u8 { Written, FromOwnDirectory, ResolvedPath, ResolvedUrl, ResolvedBare }

pub struct Found {
    alternatives: List<ImportSpecifier> = List<ImportSpecifier>{},
    form: FoundForm = .Written,
    is_from_data_file: bool = false,

    ~init() {
        let s = _.alternatives.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].~init();
        }
    }
}

pub struct StandIn {
    parameter: SymbolId = NONE_ID,
    has_property: bool = false,
    property: Atom = NONE_ID,
}

pub struct FollowerMode {
    folder: Folder = .OfFile,
    follows_key: bool = false,
    keeps_known_alternatives: bool = false,
    skips_reassigned_bindings: bool = false,
    follows_bindings_assigned_once: bool = false,
    trusts_import_meta: bool = false,
    follows_fields: bool = false,
    reads_other_files: bool = false,
    reads_own_paths_of_others: bool = false,
    reads_own_exports: bool = false,

    fn eql(other: FollowerMode): bool {
        return _.folder == other.folder &&
            _.follows_key == other.follows_key &&
            _.keeps_known_alternatives == other.keeps_known_alternatives &&
            _.skips_reassigned_bindings == other.skips_reassigned_bindings &&
            _.follows_bindings_assigned_once == other.follows_bindings_assigned_once &&
            _.trusts_import_meta == other.trusts_import_meta &&
            _.follows_fields == other.follows_fields &&
            _.reads_other_files == other.reads_other_files &&
            _.reads_own_paths_of_others == other.reads_own_paths_of_others &&
            _.reads_own_exports == other.reads_own_exports;
    }
}

pub struct AskedWhoTakesEntry {
    expr: ExprId = NONE_ID,
    layers: u32 = 0,
    answer: bool = false,
}

pub struct ExprPair {
    first: ExprId = NONE_ID,
    second: ExprId = NONE_ID,
}

pub struct StoredUnderKeys {
    literal: ExprId = NONE_ID,
    in_order: List<KeyExprEntry> = List<KeyExprEntry>{},

    fn add(*_, key: []const u8, value: ExprId) {
        _.in_order.push(KeyExprEntry{ key: ByteBuf.fromSlice(key), expr: value });
    }

    ~init() {
        let s = _.in_order.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].key.~init();
        }
    }
}

pub struct StoresOfVariable {
    symbol: SymbolId = NONE_ID,
    objects: Values = Values{},
    objects_passed_elsewhere: List<ExprId> = List<ExprId>{},
    others: List<usize> = List<usize>{},
    has_empty_redeclarations: bool = false,
}

pub struct WrittenByKeyEntry {
    key: ByteBuf = ByteBuf{},
    place: usize = 0,
    expr: ExprId = NONE_ID,
}

pub struct ComputedPropEntry {
    place: usize = 0,
    key_expr: ExprId = NONE_ID,
    val_expr: ExprId = NONE_ID,
}

pub struct WrittenByKey {
    literal: ExprId = NONE_ID,
    follows_passed: bool = false,
    valid: bool = true,
    by_key: List<WrittenByKeyEntry> = List<WrittenByKeyEntry>{},
    computed: List<ComputedPropEntry> = List<ComputedPropEntry>{},

    ~init() {
        let s = _.by_key.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].key.~init();
        }
    }
}

pub struct CallCtxEntry {
    parent_ctx: u32 = 0,
    fn_id: FnId = NONE_ID,
    args_start: u32 = 0,
    args_len: u32 = 0,
    ctx_id: u32 = 0,
}

pub struct RanOutEntry {
    ctx: u32 = 0,
    key: FollowedKey = FollowedKey{},
    left: u32 = 0,
}

pub struct Findings {
    followed: List<FollowedEntry> = List<FollowedEntry>{},
    call_contexts: List<CallCtxEntry> = List<CallCtxEntry>{},
    kept_as_written: List<SymbolId> = List<SymbolId>{},
    not_kept_as_written: List<SymbolId> = List<SymbolId>{},
    asked_who_takes: List<AskedWhoTakesEntry> = List<AskedWhoTakesEntry>{},
    stored_under_keys: List<StoredUnderKeys> = List<StoredUnderKeys>{},
    stores_known: List<ExprPair> = List<ExprPair>{},
    joined_into: List<ExprPair> = List<ExprPair>{},
    stores_split: List<StoresOfVariable> = List<StoresOfVariable>{},
    written_by_key: List<WrittenByKey> = List<WrittenByKey>{},
    ran_out_from: List<RanOutEntry> = List<RanOutEntry>{},
    passed_spent: u32 = 0,
    met_parameters: List<SymbolId> = List<SymbolId>{},

    ~init() {
        let fs = _.followed.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) {
            fs[i].val.~init();
        }
        let ss = _.stored_under_keys.sliceMut();
        i = 0;
        while (i < ss.len) : (i += 1) {
            ss[i].~init();
        }
        let sv = _.stores_split.sliceMut();
        i = 0;
        while (i < sv.len) : (i += 1) {
            sv[i].~init();
        }
        let wk = _.written_by_key.sliceMut();
        i = 0;
        while (i < wk.len) : (i += 1) {
            wk[i].~init();
        }
    }
}

pub struct PlaceInProgress {
    place: Place = Place{},
    open_questions: usize = 0,
    values: Values = Values{},
    followed_ctxs: List<u32> = List<u32>{},
    followed_keys: List<FollowedKey> = List<FollowedKey>{},
}

pub struct CallInProgress {
    fn_id: FnId = NONE_ID,
    args: IdList = IdList{},
}

pub struct FnLayerPair {
    fn_id: FnId = NONE_ID,
    layers: u32 = 0,
}

pub struct ShallowestEntry {
    expr: ExprId = NONE_ID,
    depth: u32 = 0,
}

pub struct PassedFoundEntry {
    expr: ExprId = NONE_ID,
    has_values: bool = false,
    values: Values = Values{},
    reads_data: bool = false,
}

pub struct Follower {
    inputs: *const ScanInputs!,
    written_names: *WrittenNames!,
    data_file_queries: *AskedOfDataFiles!,
    other_file_queries: (*AskedOfDataFiles!)? = null,
    own_path_queries: (*AskedOfDataFiles!)? = null,
    own_export_queries: (*AskedOfOwnExports!)? = null,
    arena: ValueArena = ValueArena{},
    takes_all_as_written: bool = false,
    keeps_known_alternatives: bool = false,
    skips_reassigned_bindings: bool = false,
    follows_bindings_assigned_once: bool = false,
    trusts_import_meta: bool = false,
    follows_fields: bool = false,
    needs_elements: bool = false,
    has_read_data_file: bool = false,
    has_read_kept_objects: bool = false,
    findings: Findings = Findings{},
    followed: List<FollowedEntry> = List<FollowedEntry>{},
    kept_as_written: List<SymbolId> = List<SymbolId>{},
    unchecked: List<SymbolId> = List<SymbolId>{},
    not_kept_since: List<SymbolId> = List<SymbolId>{},
    stored_since: List<ExprPair> = List<ExprPair>{},
    joined_since: List<ExprId> = List<ExprId>{},
    met_in_progress: MetInProgress = MetInProgress.none(),
    visited: List<FollowedKey> = List<FollowedKey>{},
    revisits_left: u32 = EXPRESSIONS_FOLLOWED_IN_ANY_FILE,
    has_revisited: bool = false,
    plain_expressions: List<ExprId> = List<ExprId>{},
    plain_calls: List<ExprId> = List<ExprId>{},
    has_run_out: bool = false,
    was_ever_exhausted: bool = false,
    places_in_progress: List<PlaceInProgress> = List<PlaceInProgress>{},
    stores_left: u32 = MOST_STORES_FOLLOWED,
    passed_left: u32 = EXPRESSIONS_FOLLOWED_IN_ANY_FILE,
    is_following_passed: bool = false,
    failed_while_passed: List<FollowedEntry> = List<FollowedEntry>{},
    found_while_passed: List<PassedFoundEntry> = List<PassedFoundEntry>{},
    followed_while_in_progress: List<FollowedEntry> = List<FollowedEntry>{},
    functions_in_progress: List<FnId> = List<FnId>{},
    calls_in_progress: List<CallInProgress> = List<CallInProgress>{},
    expressions_left: u32 = EXPRESSIONS_FOLLOWED_IN_ANY_FILE,
    texts_left: u32 = MOST_TEXTS_MADE,
    depth: u32 = 0,
    follows_key: bool = false,
    folder: Folder = .OfFile,
    open_parameters: List<OpenParameter> = List<OpenParameter>{},
    has_stand_in: bool = false,
    stand_in: StandIn = StandIn{},
    has_met_stand_in: bool = false,
    findings_need_stand_in: bool = false,
    asked_who_takes: List<AskedWhoTakesEntry> = List<AskedWhoTakesEntry>{},
    asked_while_open: List<AskedWhoTakesEntry> = List<AskedWhoTakesEntry>{},
    shallowest_being_asked: List<ShallowestEntry> = List<ShallowestEntry>{},
    functions_whose_answers_are_asked: List<FnLayerPair> = List<FnLayerPair>{},

    static fn create(
        inputs: *const ScanInputs!,
        written_names: *WrittenNames!,
        data_file_queries: *AskedOfDataFiles!,
        follows_key: bool,
        folder: Folder,
    ): Follower {
        const hir_ptr: *const HirFile! = unsafe { &inputs.hir };
        const run_outs = unsafe { written_names.run_outs };
        return Follower{
            inputs: inputs,
            written_names: written_names,
            data_file_queries: data_file_queries,
            revisits_left: maxRevisitedExpressions(hir_ptr, run_outs),
            expressions_left: mostExpressionsFollowed(hir_ptr),
            follows_key: follows_key,
            folder: folder,
        };
    }

    fn hir(): *const HirFile! {
        return unsafe { &_.inputs.hir };
    }

    fn bound(): *const Bound! {
        return unsafe { &_.inputs.bound };
    }

    fn mode(): FollowerMode {
        return FollowerMode{
            folder: _.folder,
            follows_key: _.follows_key,
            keeps_known_alternatives: _.keeps_known_alternatives,
            skips_reassigned_bindings: _.skips_reassigned_bindings,
            follows_bindings_assigned_once: _.follows_bindings_assigned_once,
            trusts_import_meta: _.trusts_import_meta,
            follows_fields: _.follows_fields,
            reads_other_files: _.other_file_queries != null,
            reads_own_paths_of_others: _.own_path_queries != null,
            reads_own_exports: _.own_export_queries != null,
        };
    }

    fn valuesOfArgument(*_, argument: ExprId): Values? {
        const first_left = maxRevisitedExpressions(_.hir(), unsafe { _.written_names.run_outs });
        const values = _.valuesOnceSettled(argument);
        const has_visited_again = _.revisits_left != first_left;
        if (_.expressions_left == 0 && has_visited_again) {
            unsafe {
                if (_.written_names.run_outs < 0xFFFF_FFFF) {
                    _.written_names.run_outs += 1;
                }
            }
        }
        return values;
    }

    fn valuesOnceSettled(*_, argument: ExprId): Values? {
        while (true) {
            const joined_before = _.joined_since.len();
            _.passed_left = EXPRESSIONS_FOLLOWED_IN_ANY_FILE;
            _.failed_while_passed.clear();
            let fwp = _.found_while_passed.sliceMut();
            let fi: usize = 0;
            while (fi < fwp.len) : (fi += 1) {
                fwp[fi].values.~init();
            }
            _.found_while_passed.clear();
            const values = if (_.needs_elements) _.valuesOfElements(argument) else _.valuesOf(argument);
            if (_.joined_since.len() != joined_before && !_.was_ever_exhausted) {
                _.forgetAssumptions();
                _.unchecked.clear();
                continue;
            }
            const not_kept_before = _.not_kept_since.len();
            const stored_before = _.stored_since.len();
            while (sym := _.unchecked.pop()) {
                _.has_met_stand_in = false;
                if (!_.isKeptAsWritten(sym)) {
                    if (insertUniqueU32(*_.findings.not_kept_as_written, sym)) {
                        _.not_kept_since.push(sym);
                    }
                }
                _.noteFinding();
            }
            const is_settled = _.not_kept_since.len() == not_kept_before &&
                _.stored_since.len() == stored_before &&
                _.joined_since.len() == joined_before;
            if (_.was_ever_exhausted) {
                _.forgetUnsettled();
                if (is_settled || values == null || _.needsNoContentsProof()) {
                    return values;
                }
                return null;
            }
            if (is_settled) {
                _.settle();
                return values;
            }
            _.forgetAssumptions();
        }
    }

    fn forgetAssumptions(*_) {
        _.visited.clear();
        let fs = _.followed.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) {
            fs[i].val.~init();
        }
        _.followed.clear();
        _.kept_as_written.clear();
        _.asked_who_takes.clear();
    }

    fn settle(*_) {
        const fs = _.followed.slice();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) {
            if (!fs[i].val.meets_stand_in) {
                _.findings.followed.push(FollowedEntry{
                    ctx: fs[i].ctx,
                    key: fs[i].key,
                    val: fs[i].val.cloneFollowed(),
                    dep_mask: fs[i].dep_mask,
                });
            }
        }
        let mfs = _.followed.sliceMut();
        i = 0;
        while (i < mfs.len) : (i += 1) {
            mfs[i].val.~init();
        }
        _.followed.clear();
        for (sym of _.kept_as_written.slice()) {
            * = insertUniqueU32(*_.findings.kept_as_written, sym);
        }
        _.kept_as_written.clear();
        for (a of _.asked_who_takes.slice()) {
            _.findings.asked_who_takes.push(a);
        }
        _.asked_who_takes.clear();
        _.not_kept_since.clear();
        _.stored_since.clear();
        _.joined_since.clear();
    }

    fn forgetUnsettled(*_) {
        _.forgetAssumptions();
        for (sym of _.not_kept_since.slice()) {
            let s = _.findings.not_kept_as_written.sliceMut();
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                if (s[i] == sym) {
                    s[i] = s[s.len - 1];
                    _.findings.not_kept_as_written.truncate(s.len - 1);
                    break;
                }
            }
        }
        _.not_kept_since.clear();
        let si = _.stored_since.len();
        while (si > 0) {
            si -= 1;
            const pair = _.stored_since.get(si) ?? ExprPair{};
            let sk = _.findings.stores_known.sliceMut();
            let ki: usize = 0;
            while (ki < sk.len) : (ki += 1) {
                if (sk[ki].first == pair.first && sk[ki].second == pair.second) {
                    sk[ki] = sk[sk.len - 1];
                    _.findings.stores_known.truncate(sk.len - 1);
                    break;
                }
            }
            let su = _.findings.stored_under_keys.sliceMut();
            ki = 0;
            while (ki < su.len) : (ki += 1) {
                if (su[ki].literal == pair.first && !su[ki].in_order.isEmpty()) {
                    const last_idx = su[ki].in_order.len() - 1;
                    let ms = su[ki].in_order.sliceMut();
                    ms[last_idx].key.~init();
                    su[ki].in_order.truncate(last_idx);
                    break;
                }
            }
        }
        _.stored_since.clear();
        const js = _.joined_since.slice();
        let ji: usize = 0;
        while (ji < js.len) : (ji += 1) {
            const lit = js[ji];
            if (into := _.joinedIntoOf(lit)) {
                if (props := _.findPlainProperties(lit)) {
                    let pi: usize = 0;
                    const ps = props.slice();
                    while (pi < ps.len) : (pi += 1) {
                        _.addStore(into, ps[pi].key.slice(), ps[pi].expr);
                    }
                    let mps = props.sliceMut();
                    pi = 0;
                    while (pi < mps.len) : (pi += 1) {
                        mps[pi].key.~init();
                    }
                }
            }
        }
        _.joined_since.clear();
    }

    fn textOf(constant: Constant): Text? {
        const hir_ptr = _.hir();
        switch (constant.tag) {
            .String => return Text.whole(unsafe { hir_ptr.atomBytes(constant.atom_val) }),
            .Undefined => return Text.whole("undefined"),
            .Null => return Text.whole("null"),
            .Boolean => return Text.whole(if (constant.bool_val) "true" else "false"),
            .Number => {
                let buf: [64]u8 = undefined;
                const formatted = std.fmt.bufPrint(&buf, "{d}", .{ constant.num_val }) catch return null;
                return Text.whole(formatted);
            },
            .BigInt => return Text.whole(unsafe { hir_ptr.atomBytes(constant.atom_val) }),
        }
    }

    fn heldConstant(constant: Constant): Held {
        if (constant.tag == .String) {
            return Held.fromText(Text.whole(unsafe { _.hir().atomBytes(constant.atom_val) }));
        }
        return Held.fromPrimitive(constant);
    }

    fn asText(value: Held): Text? {
        switch (value.tag) {
            .Text => return value.text.cloneText(),
            .Primitive => return _.textOf(value.primitive),
            .Itself, .BelowItself, .Data => return null,
            .Url => return hrefOf(value.text),
            .Resolved => {
                if (!value.text.has_end && bytesHasSuffix(value.text.start.slice(), "/")) {
                    const s = value.text.start.slice();
                    let start = ByteBuf{};
                    if (bytesHasPrefix(s, "./")) {
                        start.appendSlice(s);
                    } else if (bytesHasPrefix(s, "../")) {
                        start.appendSlice("./");
                        start.appendSlice(s);
                    } else {
                        return Text.unknown();
                    }
                    const orig: TextOrigin = if (value.resolved_form == .Path) .OwnDirectory else .OwnDirectoryUrl;
                    return Text{ start: start, has_end: false, origin: orig };
                }
                return Text.unknown();
            },
            else => return Text.unknown(),
        }
    }

    fn valuesApartFromItself(*_, e: ExprId): Values? {
        const vals = _.valuesOf(e) ?? return null;
        for (h of vals.slice()) {
            if (h.tag == .Itself || h.tag == .BelowItself) return null;
        }
        return vals;
    }

    fn noteFinding(*_) {
        if (_.has_met_stand_in) _.findings_need_stand_in = true;
    }

    fn noteRunOut(*_) {
        _.has_run_out = true;
        _.was_ever_exhausted = true;
    }

    fn payFor(*_, made: usize): bool {
        if (made > @as(usize, _.texts_left)) {
            _.noteRunOut();
            return false;
        }
        _.texts_left -= @as(u32, @intCast(made));
        return true;
    }

    fn payForPairs(*_, left: usize, right: usize): bool {
        if (left == 0 || right == 0) return true;
        const max_side = if (left > right) left else right;
        if (left > 0xFFFF / (if (right == 0) 1 else right)) {
            _.noteRunOut();
            return false;
        }
        const prod = left * right;
        const cost = if (prod > max_side) prod - max_side else 0;
        return _.payFor(cost);
    }

    fn needsNoContentsProof(): bool {
        return _.takes_all_as_written;
    }

    fn followsAssignments(): bool {
        return !_.skips_reassigned_bindings || _.follows_bindings_assigned_once;
    }

    fn callContext(*_): u32 {
        if (_.calls_in_progress.isEmpty()) return 0;
        let ctx: u32 = 0;
        const cs = _.calls_in_progress.slice();
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            const c = cs[i];
            let found_ctx: u32 = 0;
            for (entry of _.findings.call_contexts.slice()) {
                if (entry.parent_ctx == ctx && entry.fn_id == c.fn_id &&
                    entry.args_start == c.args.start && entry.args_len == c.args.len_val)
                {
                    found_ctx = entry.ctx_id;
                    break;
                }
            }
            if (found_ctx == 0) {
                found_ctx = @as(u32, @intCast(_.findings.call_contexts.len() + 1));
                _.findings.call_contexts.push(CallCtxEntry{
                    parent_ctx: ctx,
                    fn_id: c.fn_id,
                    args_start: c.args.start,
                    args_len: c.args.len_val,
                    ctx_id: found_ctx,
                });
            }
            ctx = found_ctx;
        }
        return ctx;
    }

    fn canSeeCallsInProgress(e: ExprId): bool {
        if (_.calls_in_progress.isEmpty()) return false;
        const f = findFunctionOfExpression(_.bound(), e) ?? return false;
        for (c of _.calls_in_progress.slice()) {
            if (c.fn_id == f) return true;
        }
        return false;
    }

    fn lookupFollowed(ctx: u32, key: FollowedKey): Followed? {
        for (e of _.followed.slice()) {
            if (e.ctx == ctx && e.key.eql(key)) return e.val.cloneFollowed();
        }
        for (e of _.findings.followed.slice()) {
            if (e.ctx == ctx && e.key.eql(key)) return e.val.cloneFollowed();
        }
        return null;
    }

    fn recordFollowed(*_, ctx: u32, key: FollowedKey, val: Followed) {
        let s = _.followed.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].ctx == ctx && s[i].key.eql(key)) {
                s[i].val.~init();
                s[i].val = val;
                return;
            }
        }
        _.followed.push(FollowedEntry{ ctx: ctx, key: key, val: val, dep_mask: 0 });
    }

    fn isVisited(key: FollowedKey): bool {
        for (k of _.visited.slice()) {
            if (k.eql(key)) return true;
        }
        return false;
    }

    fn removeVisited(*_, key: FollowedKey) {
        let s = _.visited.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].eql(key)) {
                s[i] = s[s.len - 1];
                _.visited.truncate(s.len - 1);
                return;
            }
        }
    }

    fn valuesOf(*_, e: ExprId): Values? {
        if (_.expressions_left == 0) {
            _.noteRunOut();
            return null;
        }
        _.expressions_left -= 1;
        if (_.depth >= DEEPEST_EXPRESSION) {
            _.noteRunOut();
            return null;
        }
        _.depth += 1;
        const hir_ptr = _.hir();
        const written = unsafe { hir_ptr.skipTypeAssertions(e) };
        const kind = unsafe { hir_ptr.exprAt(written).kind };
        let values: Values? = null;
        if (kind == .Call || kind == .New || kind == .Dot || kind == .Index ||
            kind == .Template || kind == .Binary || kind == .Conditional)
        {
            const ctx: u32 = if (_.canSeeCallsInProgress(written)) _.callContext() else 0;
            values = _.followOnce(ctx, FollowedKey.exprKey(written), written);
        } else {
            values = _.valuesOfWritten(written);
        }
        if (values == null && !_.is_following_passed && _.followsAssignments()) {
            values = _.valuesPassedTo(written);
        }
        _.depth -= 1;
        return values;
    }

    fn followOnce(*_, ctx: u32, key: FollowedKey, written: ExprId): Values? {
        if (cached := _.lookupFollowed(ctx, key)) {
            if (cached.reads_data_file) _.has_read_data_file = true;
            if (cached.meets_stand_in) _.has_met_stand_in = true;
            if (cached.has_open_parameter) _.open_parameters.push(cached.open_parameter);
            if (cached.has_values) return cached.values.cloneValues();
            return null;
        }
        if (_.isVisited(key)) return null;
        _.visited.push(key);
        const saved_met = _.met_in_progress;
        const saved_data = _.has_read_data_file;
        const saved_stand_in = _.has_met_stand_in;
        const saved_open_len = _.open_parameters.len();
        _.met_in_progress = MetInProgress.none();
        _.has_read_data_file = false;
        _.has_met_stand_in = false;
        const vals = _.valuesOfWritten(written);
        const child_met = _.met_in_progress;
        const child_data = _.has_read_data_file;
        const child_stand_in = _.has_met_stand_in;
        _.met_in_progress = saved_met;
        _.met_in_progress.mergeFrom(child_met);
        _.has_read_data_file = saved_data || child_data;
        _.has_met_stand_in = saved_stand_in || child_stand_in;
        _.removeVisited(key);
        const has_open = _.open_parameters.len() > saved_open_len;
        const open_p = if (has_open) (_.open_parameters.get(saved_open_len) ?? OpenParameter{}) else OpenParameter{};
        if (child_met.places == 0 && child_met.function_depth == 0xFFFF_FFFF && !_.has_run_out) {
            let entry = Followed{
                has_values: vals != null,
                values: if (v := vals) v.cloneValues() else Values.empty(),
                has_open_parameter: has_open,
                open_parameter: open_p,
                reads_data_file: child_data,
                meets_stand_in: child_stand_in,
            };
            _.recordFollowed(ctx, key, entry);
        }
        return vals;
    }

    fn valuesPassedTo(*_, e: ExprId): Values? {
        for (entry of _.found_while_passed.slice()) {
            if (entry.expr == e) {
                if (entry.reads_data) _.has_met_stand_in = true;
                if (entry.has_values) return entry.values.cloneValues();
                return null;
            }
        }
        const saved_following = _.is_following_passed;
        if (_.passed_left == 0) return null;
        _.is_following_passed = true;
        const vals = _.valuesOfWritten(e);
        _.is_following_passed = saved_following;
        let is_apart = true;
        if (v := vals) {
            for (h of v.slice()) {
                if (h.tag == .Itself || h.tag == .BelowItself) {
                    is_apart = false;
                    break;
                }
            }
        }
        if (is_apart && _.calls_in_progress.isEmpty()) {
            _.found_while_passed.push(PassedFoundEntry{
                expr: e,
                has_values: vals != null,
                values: if (v := vals) v.cloneValues() else Values.empty(),
                reads_data: _.has_met_stand_in,
            });
        }
        return vals;
    }

    fn enterPlace(*_, place: Place, values: Values) {
        const open_q = _.countOpenQuestions();
        _.places_in_progress.push(PlaceInProgress{
            place: place,
            open_questions: open_q,
            values: values,
        });
    }

    fn countOpenQuestions(): usize {
        return _.asked_while_open.len() + _.functions_whose_answers_are_asked.len();
    }

    fn leavePlace(*_) {
        if (_.places_in_progress.isEmpty()) return;
        const last_idx = _.places_in_progress.len() - 1;
        let ps = _.places_in_progress.sliceMut();
        const keys = ps[last_idx].followed_keys.slice();
        const ctxs = ps[last_idx].followed_ctxs.slice();
        let ki: usize = 0;
        while (ki < keys.len && ki < ctxs.len) : (ki += 1) {
            _.removeFollowedInProgress(ctxs[ki], keys[ki]);
        }
        ps[last_idx].~init();
        _.places_in_progress.truncate(last_idx);
    }

    fn removeFollowedInProgress(*_, ctx: u32, key: FollowedKey) {
        let s = _.followed_while_in_progress.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].ctx == ctx && s[i].key.eql(key)) {
                s[i].val.~init();
                s[i] = s[s.len - 1];
                _.followed_while_in_progress.truncate(s.len - 1);
                return;
            }
        }
    }

    fn keepWhileInProgress(*_, ctx: u32, key: FollowedKey, followed: Followed, met: u128) {
        if (met == 0) return;
        let innermost: usize = 0;
        let tmp = met;
        while (tmp > 1) {
            tmp >>= 1;
            innermost += 1;
        }
        if (innermost < 127 && innermost < _.places_in_progress.len()) {
            let ps = _.places_in_progress.sliceMut();
            ps[innermost].followed_ctxs.push(ctx);
            ps[innermost].followed_keys.push(key);
            _.followed_while_in_progress.push(FollowedEntry{
                ctx: ctx,
                key: key,
                val: followed,
                dep_mask: met,
            });
        }
    }

    fn readsMember(key: FollowedKey): bool {
        if (key.tag != .Expr) return false;
        const k = unsafe { _.hir().exprAt(key.id).kind };
        return k == .Dot || k == .Index;
    }

    fn findValueByItself(e: ExprId): Held? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const node = unsafe { hir_ptr.exprAt(e) };
        if (node.kind == .Literal || node.kind == .String || node.kind == .Number ||
            node.kind == .Bool || node.kind == .Null || node.kind == .Undefined || node.kind == .BigInt)
        {
            return _.heldConstant(node.constant);
        }
        if (_.namesOwnDirectory(e)) {
            return Held.fromText(Text{
                start: ByteBuf.fromSlice("."),
                has_end: false,
                origin: .OwnDirectory,
            });
        }
        if (own_file := _.findOwnFile(e)) {
            return Held.fromText(own_file);
        }
        if (_.isProcessExpr(e)) {
            return Held{ tag: .Process };
        }
        if ((node.kind == .Ident || node.kind == .Dot) && _.namesPathSeparator(e)) {
            return Held.fromText(Text.whole("/"));
        }
        if ((_.follows_key || _.trusts_import_meta) &&
            node.kind == .Ident && node.atom == KNOWN_UNDEFINED && unsafe { bound_ptr.isFreeExpr(e) })
        {
            return Held.fromPrimitive(Constant{ tag: .Undefined });
        }
        return null;
    }

    fn valuesOfWritten(*_, e: ExprId): Values? {
        const hir_ptr = _.hir();
        const inner = unsafe { hir_ptr.skipTypeAssertions(e) };
        if (!containsU32(_.plain_expressions.slice(), inner)) {
            if (val := _.findValueByItself(inner)) {
                return Values.single(val);
            }
            if (_.has_revisited) {
                * = insertUniqueU32(*_.plain_expressions, inner);
            }
        }
        const kind = unsafe { hir_ptr.exprAt(inner).kind };
        const is_born_here = kind == .Call || kind == .New || kind == .Array || kind == .Object;
        let vals_opt: Values? = null;
        if (_.canSeeCallsInProgress(inner)) {
            vals_opt = _.valuesOfKind(inner);
        } else {
            let saved = _.calls_in_progress.cloneList();
            _.calls_in_progress.clear();
            vals_opt = _.valuesOfKind(inner);
            _.calls_in_progress.~init();
            _.calls_in_progress = saved;
        }
        const vals = vals_opt ?? return null;
        const layers: u32 = if (is_born_here) countLayersThatCanBeChanged(&_.arena, vals.slice()) else 0;
        if (_.takes_all_as_written || _.is_following_passed || _.needsNoContentsProof()) {
            return vals;
        }
        let below: u32 = 0;
        while (below < layers) : (below += 1) {
            if (!_.asksWhoTakes(inner, below)) return null;
        }
        return vals;
    }

    fn findArgumentsInProgress(name: ExprId): IdList? {
        if (_.calls_in_progress.isEmpty()) return null;
        const top = _.calls_in_progress.last() ?? return null;
        const bound_ptr = _.bound();
        const sym = unsafe { bound_ptr.symbolOfExpr(name) };
        if (sym == NONE_ID) return null;
        const b = unsafe { bound_ptr.bindingAt(sym) };
        if (b.init_val.tag != .Parameter) return null;
        const fn_id = findFunctionOfExpression(bound_ptr, name) ?? return null;
        const is_followed = b.stability != .Reassigned || _.is_following_passed;
        if (fn_id == top.fn_id && is_followed) return top.args;
        return null;
    }

    fn valuesOfKind(*_, e: ExprId): Values? {
        const hir_ptr = _.hir();
        const node = unsafe { hir_ptr.exprAt(e) };
        switch (node.kind) {
            .Template => return _.valuesOfTemplate(node.list),
            .Binary => return _.valuesOfBinary(node.bin_op, node.lhs, node.rhs),
            .Conditional => {
                let branches: [2]ExprId = [ node.rhs, node.third ];
                return _.valuesOfAny(branches[0..2]);
            },
            .Assign => return _.valuesOf(node.rhs),
            .Ident => return _.valuesOfName(e),
            .Dot, .Index => {
                const ch: Chain = if ((node.flags & FLAG_OPTIONAL_CHAIN) != 0) .Yes else .No;
                return _.valuesOfMember(e, ch);
            },
            .Call => return _.valuesOfCall(e, unsafe { hir_ptr.callAt(node.call_id) }),
            .New => {
                const call = unsafe { hir_ptr.callAt(node.call_id) };
                if (_.isConstructionOfSet(call)) return _.valuesOfNewSet(call);
                if (_.isMapConstruction(call)) return _.valuesOfNewMap(call);
                return _.valuesOfNewUrl(call);
            },
            .TaggedTemplate => return _.valuesOfRawTemplate(node.call_id),
            .Array => return _.valuesOfList(node.list),
            .Object => {
                const target = _.joinedIntoOf(e) ?? e;
                return Values.single(Held.fromObject(target));
            },
            .Function => return Values.single(Held.fromFunction(node.fn_id)),
            .ImportMeta => {
                if (_.trusts_import_meta && _.folder == .OfFile) {
                    return Values.single(Held{ tag: .ImportMeta });
                }
                return null;
            },
            .RegExp => {
                const pat_bytes = unsafe { hir_ptr.atomBytes(node.atom) };
                if (pat := findPlainPattern(pat_bytes)) {
                    return Values.single(pat);
                }
                return null;
            },
            .Unary => {
                if (node.un_op == .Minus) {
                    const inner_vals = _.valuesOf(node.lhs) ?? return null;
                    let out = Values.empty();
                    for (h of inner_vals.slice()) {
                        if (h.tag == .Primitive && h.primitive.tag == .Number) {
                            out.push(Held.fromPrimitive(Constant{
                                tag: .Number,
                                num_val: -h.primitive.num_val,
                            }));
                        } else {
                            return null;
                        }
                    }
                    return out;
                }
                return null;
            },
            else => return null,
        }
    }

    fn valuesOfAlternative(*_, e: ExprId): Values? {
        const vals = _.valuesOf(e);
        if (_.keeps_known_alternatives) {
            return vals ?? Values.empty();
        }
        return vals;
    }

    fn valuesOfAny(*_, exprs: []const ExprId): Values? {
        let vals = DistinctHeld{};
        for (e of exprs) {
            if (e == NONE_ID) continue;
            const alt = _.valuesOfAlternative(e) ?? return null;
            for (h of alt.slice()) {
                vals.add(h.cloneHeld());
            }
            if (_.is_following_passed && vals.all.len() > MOST_VALUES_JOINED) {
                return null;
            }
        }
        return vals.all.cloneValues();
    }

    fn isProcessExpr(e: ExprId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const inner = unsafe { hir_ptr.skipTypeAssertions(e) };
        const node = unsafe { hir_ptr.exprAt(inner) };
        if (node.kind == .Ident && node.atom == KNOWN_PROCESS && unsafe { bound_ptr.isFreeExpr(inner) }) {
            return true;
        }
        if (node.kind == .Dot && node.atom == KNOWN_PROCESS) {
            const obj = unsafe { hir_ptr.skipTypeAssertions(node.lhs) };
            const onode = unsafe { hir_ptr.exprAt(obj) };
            if (onode.kind == .Ident && (onode.atom == KNOWN_GLOBAL_THIS || onode.atom == KNOWN_GLOBAL) &&
                unsafe { bound_ptr.isFreeExpr(obj) })
            {
                return true;
            }
        }
        return false;
    }

    fn namesWorkingDirectory(e: ExprId): bool {
        const hir_ptr = _.hir();
        const node = unsafe { hir_ptr.exprAt(e) };
        if (node.kind != .Call) return false;
        const call = unsafe { hir_ptr.callAt(node.call_id) };
        if (call.chain != .No || call.args.len_val != 0) return false;
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        if (mk := unsafe { hir_ptr.memberKey(callee) }) {
            if (mk.tag == .Name && mk.atom == KNOWN_CWD) {
                const obj = unsafe { hir_ptr.memberObject(callee) };
                if (_.isProcessExpr(obj)) return true;
            }
        }
        return false;
    }

    fn namesOwnDirectory(e: ExprId): bool {
        if (_.folder == .WorkingDirectory) return _.namesWorkingDirectory(e);
        if (_.folder == .OfCaller) return false;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const node = unsafe { hir_ptr.exprAt(e) };
        if (node.kind == .Ident && node.atom == KNOWN_DIRNAME_VAR && unsafe { bound_ptr.isFreeCjsExpr(e) }) {
            return true;
        }
        if (node.kind == .Dot && (node.atom == KNOWN_IMPORT_META_DIR || node.atom == KNOWN_DIRNAME) &&
            (node.flags & FLAG_OPTIONAL_CHAIN) == 0)
        {
            const obj = unsafe { hir_ptr.skipTypeAssertions(node.lhs) };
            if (unsafe { hir_ptr.exprAt(obj).kind } == .ImportMeta) return true;
        }
        if (node.kind == .Call) {
            const call = unsafe { hir_ptr.callAt(node.call_id) };
            if (call.args.len_val == 1) {
                const args = unsafe { hir_ptr.idsOf(call.args) };
                if (args.len == 1) {
                    const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
                    if (mk := unsafe { hir_ptr.memberKey(callee) }) {
                        if (mk.tag == .Name && mk.atom == KNOWN_DIRNAME) {
                            const fnode = unsafe { hir_ptr.exprAt(args[0]) };
                            if (fnode.kind == .Ident && fnode.atom == KNOWN_FILENAME_VAR &&
                                unsafe { bound_ptr.isFreeCjsExpr(args[0]) })
                            {
                                return true;
                            }
                        }
                    }
                }
            }
        }
        return false;
    }

    fn namesPathSeparator(e: ExprId): bool {
        const hir_ptr = _.hir();
        const node = unsafe { hir_ptr.exprAt(e) };
        if (node.kind == .Dot && node.atom == KNOWN_SEP) {
            const obj = unsafe { hir_ptr.skipTypeAssertions(node.lhs) };
            const onode = unsafe { hir_ptr.exprAt(obj) };
            if (onode.kind == .Ident && (onode.atom == KNOWN_PATH || onode.atom == KNOWN_POSIX)) {
                return true;
            }
        }
        return false;
    }

    fn spellOwnFile(): ByteBuf? {
        if (_.folder != .OfFile) return null;
        const own_name = unsafe { _.inputs.file_name.slice() };
        if (own_name.len == 0) return null;
        for (b of own_name) {
            const ok = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
                (b >= '0' && b <= '9') || b == '.' || b == '-' || b == '_';
            if (!ok) return null;
        }
        let out = ByteBuf.fromSlice("./");
        out.appendSlice(own_name);
        return out;
    }

    fn findOwnFile(e: ExprId): Text? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const node = unsafe { hir_ptr.exprAt(e) };
        let origin: TextOrigin = .OwnDirectory;
        let matched = false;
        if (node.kind == .Ident && node.atom == KNOWN_FILENAME_VAR && unsafe { bound_ptr.isFreeCjsExpr(e) }) {
            matched = true;
        } else if (node.kind == .Dot && (node.flags & FLAG_OPTIONAL_CHAIN) == 0) {
            const obj = unsafe { hir_ptr.skipTypeAssertions(node.lhs) };
            if (unsafe { hir_ptr.exprAt(obj).kind } == .ImportMeta) {
                if (node.atom == KNOWN_IMPORT_META_URL || node.atom == KNOWN_URL) {
                    origin = .OwnDirectoryUrl;
                    matched = true;
                } else if (node.atom == KNOWN_IMPORT_META_FILE || node.atom == KNOWN_IMPORT_META_PATH ||
                    node.atom == KNOWN_FILENAME_VAR || node.atom == KNOWN_PATH)
                {
                    origin = .OwnDirectory;
                    matched = true;
                }
            }
        }
        if (!matched) return null;
        const spelled = _.spellOwnFile() ?? return null;
        return Text{ start: spelled, has_end: false, origin: origin };
    }

    fn joinParts(*_, parts: []const Values): Values? {
        const max_bytes: usize = 65536;
        let joined = List<Text>{};
        joined.push(Text.whole(""));
        let idx: usize = 0;
        while (idx < parts.len) : (idx += 1) {
            const part = parts[idx].slice();
            if (!_.payForPairs(joined.len(), part.len)) {
                let mj = joined.sliceMut();
                let mi: usize = 0;
                while (mi < mj.len) : (mi += 1) { mj[mi].~init(); }
                return null;
            }
            let longer = List<Text>{};
            const js = joined.slice();
            let ji: usize = 0;
            while (ji < js.len) : (ji += 1) {
                let pi: usize = 0;
                while (pi < part.len) : (pi += 1) {
                    const next_t_opt = _.asText(part[pi]);
                    if (next_t_opt == null) {
                        let mj = joined.sliceMut();
                        let mi: usize = 0;
                        while (mi < mj.len) : (mi += 1) { mj[mi].~init(); }
                        let ml = longer.sliceMut();
                        mi = 0;
                        while (mi < ml.len) : (mi += 1) { ml[mi].~init(); }
                        return null;
                    }
                    const next_t = next_t_opt.?;
                    let t = if (idx == 0) next_t else js[ji].cloneText();
                    if (idx != 0) {
                        t.push(next_t);
                    }
                    if (t.len() > max_bytes) {
                        t.~init();
                        let mj = joined.sliceMut();
                        let mi: usize = 0;
                        while (mi < mj.len) : (mi += 1) { mj[mi].~init(); }
                        let ml = longer.sliceMut();
                        mi = 0;
                        while (mi < ml.len) : (mi += 1) { ml[mi].~init(); }
                        return null;
                    }
                    let dup = false;
                    for (prev of longer.slice()) {
                        if (prev.eql(t)) { dup = true; break; }
                    }
                    if (!dup) longer.push(t) else t.~init();
                }
            }
            let mj = joined.sliceMut();
            let mi: usize = 0;
            while (mi < mj.len) : (mi += 1) { mj[mi].~init(); }
            joined.~init();
            joined = longer;
        }
        let out = Values.empty();
        for (t of joined.slice()) {
            out.push(Held.fromText(t.cloneText()));
        }
        let mj = joined.sliceMut();
        let mi: usize = 0;
        while (mi < mj.len) : (mi += 1) { mj[mi].~init(); }
        return out;
    }

    fn valuesOfTemplate(*_, exprs: IdList): Values? {
        const hir_ptr = _.hir();
        const ids = unsafe { hir_ptr.idsOf(exprs) };
        let parts = List<Values>{};
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            const sub = ids[i];
            const node = unsafe { hir_ptr.exprAt(sub) };
            if (node.kind == .String || (node.kind == .Literal && node.constant.tag == .String)) {
                parts.push(Values.single(Held.fromText(Text.whole(unsafe { hir_ptr.atomBytes(node.constant.atom_val) }))));
            } else {
                const v = _.valuesApartFromItself(sub) ?? someText();
                parts.push(v);
            }
        }
        const res = _.joinParts(parts.slice());
        let mp = parts.sliceMut();
        i = 0;
        while (i < mp.len) : (i += 1) { mp[i].~init(); }
        return res;
    }

    fn valuesOfRawTemplate(*_, call_id: CallId): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const call = unsafe { hir_ptr.callAt(call_id) };
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        if (!bytesEql(mbytes, "raw") || !_.needsNoContentsProof()) return null;
        const obj = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const onode = unsafe { hir_ptr.exprAt(obj) };
        if (onode.kind != .Ident || onode.atom != KNOWN_STRING || !unsafe { bound_ptr.isFreeExpr(obj) }) return null;
        const args = unsafe { hir_ptr.idsOf(call.args) };
        if (args.len == 0) return null;
        const tmpl = args[0];
        const tnode = unsafe { hir_ptr.exprAt(tmpl) };
        if (tnode.kind != .Template) return null;
        const src = unsafe { hir_ptr.sourceSlice(tnode.pos, tnode.end) };
        if (bytesContainsByte(src, '\\')) return null;
        return _.valuesOfTemplate(tnode.list);
    }

    fn valuesOfBinary(*_, op: BinOp, left: ExprId, right: ExprId): Values? {
        if (op == .Add) {
            const lv = _.valuesApartFromItself(left);
            const rv = _.valuesApartFromItself(right);
            if (l := lv) {
                if (r := rv) return _.addValues(l.slice(), r.slice());
                if (allTextLike(l.slice())) {
                    const st = someText();
                    return _.addValues(l.slice(), st.slice());
                }
                return null;
            }
            if (r := rv) {
                if (allTextLike(r.slice())) {
                    const st = someText();
                    return _.addValues(st.slice(), r.slice());
                }
            }
            return null;
        }
        if (op == .Comma) return _.valuesOf(right);
        if (op == .Or || op == .And || op == .Nullish) {
            const lv = _.valuesOfAlternative(left) ?? return null;
            let kept = DistinctHeld{};
            for (h of lv.slice()) {
                if (_.mayBeResultOfLeft(op, h)) kept.add(h.cloneHeld());
            }
            const rv = _.valuesOfAlternative(right) ?? return null;
            for (h of rv.slice()) {
                kept.add(h.cloneHeld());
            }
            return kept.all.cloneValues();
        }
        return null;
    }

    fn mayBeResultOfLeft(op: BinOp, value: Held): bool {
        let may_truthy = true;
        let may_falsy = false;
        let may_nullish = false;
        if (value.tag == .Text) {
            if (!value.text.has_end) {
                may_truthy = !value.text.start.isEmpty();
                may_falsy = value.text.start.isEmpty();
            } else {
                may_truthy = true;
                may_falsy = value.text.len() == 0;
            }
        } else if (value.tag == .Primitive) {
            if (value.primitive.tag == .Undefined || value.primitive.tag == .Null) {
                may_truthy = false;
                may_falsy = true;
                may_nullish = true;
            } else {
                may_truthy = true;
                may_falsy = true;
            }
        } else if (value.tag == .Other) {
            may_truthy = true;
            may_falsy = true;
        } else if (value.tag == .Itself || value.tag == .BelowItself) {
            may_truthy = true;
            may_falsy = true;
            may_nullish = true;
        }
        if (op == .Or) return may_truthy;
        if (op == .And) return may_falsy;
        return !may_nullish;
    }

    fn addValues(*_, left: []const Held, right: []const Held): Values? {
        if (!_.payForPairs(left.len, right.len)) return null;
        let sums = DistinctHeld{};
        let li: usize = 0;
        while (li < left.len) : (li += 1) {
            let ri: usize = 0;
            while (ri < right.len) : (ri += 1) {
                const l = left[li];
                const r = right[ri];
                if (l.tag == .Primitive && r.tag == .Primitive) {
                    if (l.primitive.tag == .Number && r.primitive.tag == .Number) {
                        sums.add(Held.fromPrimitive(Constant{
                            tag: .Number,
                            num_val: l.primitive.num_val + r.primitive.num_val,
                        }));
                        continue;
                    }
                    const lt = _.textOf(l.primitive) ?? return null;
                    const rt = _.textOf(r.primitive) ?? return null;
                    let joined = lt.cloneText();
                    joined.push(rt);
                    sums.add(Held.fromText(joined));
                } else if (l.tag == .Text || r.tag == .Text || l.tag == .Url || r.tag == .Url) {
                    const lt = _.asText(l) ?? return null;
                    const rt = _.asText(r) ?? return null;
                    let joined = lt.cloneText();
                    joined.push(rt);
                    sums.add(Held.fromText(joined));
                } else {
                    return null;
                }
            }
        }
        return sums.all.cloneValues();
    }

    fn valuesOfList(*_, items: IdList): Values? {
        const hir_ptr = _.hir();
        const ids = unsafe { hir_ptr.idsOf(items) };
        let slots = ListSlots{};
        let holds_spread = false;
        for (item of ids) {
            const node = unsafe { hir_ptr.exprAt(item) };
            if (node.kind == .Other) {
                slots.slots.push(Values.single(Held.fromPrimitive(Constant{ tag: .Undefined })));
            } else if (node.kind == .Spread) {
                holds_spread = true;
                const elems = _.valuesOfElements(node.lhs) ?? return null;
                slots.slots.push(elems);
            } else {
                const v = _.valuesApartFromItself(item) ?? someText();
                slots.slots.push(v);
            }
        }
        if (!holds_spread) {
            const tid = _.arena.allocTuple(slots);
            return Values.single(Held.fromList(tid));
        }
        let held = DistinctHeld{};
        for (slot of slots.slots.slice()) {
            for (h of slot.slice()) {
                held.add(h.cloneHeld());
            }
        }
        const cid = _.arena.allocCollection(held.all.cloneValues());
        return Values.single(Held.fromListOf(cid));
    }

    fn isConstructionOfSet(call: HirCall): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const node = unsafe { hir_ptr.exprAt(callee) };
        return node.kind == .Ident && node.atom == KNOWN_SET_CTOR && unsafe { bound_ptr.isFreeExpr(callee) };
    }

    fn valuesOfNewSet(*_, call: HirCall): Values? {
        const args = unsafe { _.hir().idsOf(call.args) };
        if (args.len > 1) return null;
        const held = if (args.len == 0) Values.empty() else (_.valuesOfElements(args[0]) ?? return null);
        const cid = _.arena.allocCollection(held);
        return Values.single(Held.fromSetOf(cid));
    }

    fn isMapConstruction(call: HirCall): bool {
        if (!_.is_following_passed) return false;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const node = unsafe { hir_ptr.exprAt(callee) };
        return node.kind == .Ident && node.atom == KNOWN_MAP_CTOR && unsafe { bound_ptr.isFreeExpr(callee) };
    }

    fn valuesOfNewMap(*_, call: HirCall): Values? {
        const args = unsafe { _.hir().idsOf(call.args) };
        if (args.len > 1) return null;
        const raw = if (args.len == 0) Values.empty() else (_.valuesOfElements(args[0]) ?? Values.empty());
        let entries = Values.empty();
        for (h of raw.slice()) {
            if (h.tag == .List && _.arena.tupleAt(h.list_id).len == 2) {
                entries.push(h.cloneHeld());
            }
        }
        const cid = _.arena.allocCollection(entries);
        return Values.single(Held.fromMapOf(cid));
    }

    fn addEntriesSet(*_, symbol: SymbolId, values: Values): Values {
        let has_map = false;
        for (h of values.slice()) {
            if (h.tag == .MapOf) { has_map = true; break; }
        }
        if (!has_map) return values;
        const saved = _.is_following_passed;
        _.is_following_passed = true;
        const res = _.entriesAfterSets(symbol, values.slice());
        _.is_following_passed = saved;
        return res;
    }

    fn entriesAfterSets(*_, symbol: SymbolId, values: []const Held): Values {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        let entries = DistinctHeld{};
        for (h of values) {
            if (h.tag == .MapOf) {
                for (e of _.arena.collectionAt(h.list_id)) {
                    entries.add(e.cloneHeld());
                }
            }
        }
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        const mentions = unsafe { bound_ptr.idsOf(b.mentions) };
        for (mention of mentions) {
            const p = unsafe { bound_ptr.parentOfExpr(mention) };
            if (p.tag != .Expr) continue;
            const member = p.id;
            const mk = unsafe { hir_ptr.memberKey(member) } ?? continue;
            if (mk.tag != .Name || mk.atom != KNOWN_SET) continue;
            if (unsafe { hir_ptr.memberObject(member) } != mention) continue;
            const cp = unsafe { bound_ptr.parentOfExpr(member) };
            if (cp.tag != .Expr) continue;
            const cnode = unsafe { hir_ptr.exprAt(cp.id) };
            if (cnode.kind != .Call) continue;
            const call = unsafe { hir_ptr.callAt(cnode.call_id) };
            const args = unsafe { hir_ptr.idsOf(call.args) };
            if (args.len != 2) continue;
            const kv = _.valuesApartFromItself(args[0]) ?? Values.empty();
            const vv = _.valuesApartFromItself(args[1]) ?? Values.empty();
            let slots = ListSlots{};
            slots.slots.push(kv);
            slots.slots.push(vv);
            const tid = _.arena.allocTuple(slots);
            entries.add(Held.fromList(tid));
        }
        const cid = _.arena.allocCollection(entries.all.cloneValues());
        return Values.single(Held.fromMapOf(cid));
    }

    fn valuesOfMapMethod(*_, callee: ExprId, args: IdList): Values? {
        const hir_ptr = _.hir();
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const listing = unsafe { hir_ptr.atomBytes(mk.atom) };
        const arg_ids = unsafe { hir_ptr.idsOf(args) };
        const is_get = mk.atom == KNOWN_GET;
        const is_known = if (is_get) arg_ids.len == 1
            else (bytesEql(listing, "values") || bytesEql(listing, "keys") || bytesEql(listing, "entries")) && arg_ids.len == 0;
        if (!_.is_following_passed || !is_known) return null;
        const map_expr = unsafe { hir_ptr.memberObject(callee) };
        const maps = _.valuesOf(map_expr) ?? return null;
        let out = DistinctHeld{};
        if (is_get) {
            const asked = _.valuesApartFromItself(arg_ids[0]) ?? someText();
            let are_whole = true;
            for (a of asked.slice()) {
                if (a.tag == .Text) {
                    if (wholeAscii(a.text) == null) { are_whole = false; break; }
                } else if (a.tag != .Primitive) {
                    are_whole = false;
                    break;
                }
            }
            for (m of maps.slice()) {
                if (m.tag != .MapOf) return null;
                for (entry of _.arena.collectionAt(m.list_id)) {
                    if (entry.tag != .List) continue;
                    const pair = _.arena.tupleAt(entry.list_id);
                    if (pair.len != 2) continue;
                    let matched = !are_whole;
                    if (!matched) {
                        for (k of pair[0].slice()) {
                            const k_whole = (k.tag == .Primitive) || (k.tag == .Text && wholeAscii(k.text) != null);
                            if (!k_whole) { matched = true; break; }
                            for (a of asked.slice()) {
                                if (a.eql(k)) { matched = true; break; }
                            }
                            if (matched) break;
                        }
                    }
                    if (matched) {
                        for (v of pair[1].slice()) {
                            out.add(v.cloneHeld());
                        }
                    }
                }
            }
            return out.all.cloneValues();
        }
        for (m of maps.slice()) {
            if (m.tag != .MapOf) return null;
            for (entry of _.arena.collectionAt(m.list_id)) {
                if (entry.tag != .List) continue;
                const pair = _.arena.tupleAt(entry.list_id);
                if (pair.len != 2) continue;
                if (bytesEql(listing, "entries")) {
                    out.add(entry.cloneHeld());
                } else if (bytesEql(listing, "keys")) {
                    for (k of pair[0].slice()) out.add(k.cloneHeld());
                } else {
                    for (v of pair[1].slice()) out.add(v.cloneHeld());
                }
            }
        }
        const cid = _.arena.allocCollection(out.all.cloneValues());
        return Values.single(Held.fromListOf(cid));
    }

    fn mentionsOf(symbol: SymbolId): []const ExprId {
        const b = unsafe { _.bound().bindingAt(symbol) };
        return unsafe { _.bound().idsOf(b.mentions) };
    }

    fn outermostCastExpr(e: ExprId): ExprId {
        return outermostCast(_.hir(), _.bound(), e);
    }

    fn valuesOfName(*_, name: ExprId): Values? {
        const bound_ptr = _.bound();
        const sym = unsafe { bound_ptr.symbolOfExpr(name) };
        if (sym == NONE_ID) return null;
        if (_.has_stand_in && _.stand_in.parameter == sym) {
            _.has_met_stand_in = true;
            if (_.folder == .OfCaller) {
                if (_.stand_in.has_property) return null;
                return Values.single(Held.fromText(callerUrlPlaceholder()));
            }
            return Values.single(Held.fromText(Text.whole(STAND_IN)));
        }
        const b = unsafe { bound_ptr.bindingAt(sym) };
        if (_.has_stand_in && b.kind == .Param) {
            * = insertUniqueU32(*_.findings.met_parameters, sym);
        }
        const target_place = Place.variable(sym);
        const ps = _.places_in_progress.slice();
        let pi: usize = 0;
        while (pi < ps.len) : (pi += 1) {
            if (ps[pi].place.eql(target_place)) {
                _.met_in_progress.meetPlace(pi);
                if (ps[pi].values.isEmpty()) {
                    return Values.single(Held.fromItself(target_place));
                }
                return ps[pi].values.cloneValues();
            }
        }
        const ctx: u32 = if (_.findArgumentsInProgress(name) != null) _.callContext() else 0;
        return _.followSymbolOnce(ctx, sym, name);
    }

    fn followSymbolOnce(*_, ctx: u32, symbol: SymbolId, mention: ExprId): Values? {
        const key = FollowedKey.symbolKey(symbol);
        if (cached := _.lookupFollowed(ctx, key)) {
            if (cached.reads_data_file) _.has_read_data_file = true;
            if (cached.meets_stand_in) _.has_met_stand_in = true;
            if (cached.has_open_parameter) _.open_parameters.push(cached.open_parameter);
            if (cached.has_values) return cached.values.cloneValues();
            return null;
        }
        if (_.isVisited(key)) return null;
        _.visited.push(key);
        const vals = _.valuesOfSymbol(mention, symbol);
        _.removeVisited(key);
        if (!_.has_run_out) {
            _.recordFollowed(ctx, key, Followed{
                has_values: vals != null,
                values: if (v := vals) v.cloneValues() else Values.empty(),
                reads_data_file: _.has_read_data_file,
                meets_stand_in: _.has_met_stand_in,
            });
        }
        return vals;
    }

    fn valuesOfSymbol(*_, name: ExprId, symbol: SymbolId): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        _.enterPlace(Place.variable(symbol), Values.empty());
        let vals_opt: Values? = null;
        if (b.kind == .Const || b.kind == .Let || b.kind == .Var) {
            vals_opt = _.valuesOfVariable(symbol);
        } else if (b.kind == .Param) {
            vals_opt = _.valuesOfParameter(name, symbol);
        } else if (b.kind == .Function && b.stability != .Reassigned) {
            if (b.init_val.tag == .Function && b.init_val.fn_id != NONE_ID) {
                vals_opt = Values.single(Held.fromFunction(b.init_val.fn_id));
            }
        } else if (b.kind == .Import && b.init_val.tag == .Import) {
            const spec = b.init_val.specifier;
            const imp = b.init_val.imported;
            if (isProcessModule(hir_ptr, spec) && imp != NONE_ID) {
                let proc_v = Values.single(Held{ tag: .Process });
                let keys = List<ByteBuf>{};
                keys.push(ByteBuf.fromSlice(unsafe { hir_ptr.atomBytes(imp) }));
                vals_opt = _.readMember(proc_v.slice(), keys.slice(), .No);
                let mk = keys.sliceMut();
                if (mk.len > 0) mk[0].~init();
            } else if (_.isOsModule(spec)) {
                if (imp == NONE_ID) {
                    vals_opt = Values.single(Held{ tag: .Os });
                } else {
                    vals_opt = Values.single(Held{ tag: .FunctionOfOs, atom: imp });
                }
            } else if (spec != NONE_ID) {
                const place = DataPlace{ tag: .Namespace };
                if (imp != NONE_ID) {
                    const key_bytes = unsafe { hir_ptr.atomBytes(imp) };
                    vals_opt = Values.single(_.readDataFile(spec, place, key_bytes));
                } else {
                    vals_opt = Values.single(Held.fromData(spec, place));
                }
            }
        }
        if (defaults := _.valuesOfDefault(symbol)) {
            let all = DistinctHeld.fromValues(vals_opt ?? Values.empty());
            for (h of defaults.slice()) all.add(h.cloneHeld());
            vals_opt = all.all.cloneValues();
        }
        _.leavePlace();
        const raw_vals = vals_opt ?? return null;
        const closed = closeOverItself(Place.variable(symbol), raw_vals) ?? return null;
        let has_mutable = false;
        for (h of closed.slice()) {
            if (h.canBeChanged()) { has_mutable = true; break; }
        }
        if (_.takes_all_as_written || _.is_following_passed || !has_mutable ||
            _.takeAsKeptAsWritten(symbol) || _.needsNoContentsProof())
        {
            return closed;
        }
        return null;
    }

    fn valuesOfParameter(*_, name: ExprId, symbol: SymbolId): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        const param_idx = b.init_val.param_idx;
        if (args_list := _.findArgumentsInProgress(name)) {
            const args = unsafe { hir_ptr.idsOf(args_list) };
            let saved = _.calls_in_progress.cloneList();
            if (_.calls_in_progress.len() > 0) {
                _.calls_in_progress.truncate(_.calls_in_progress.len() - 1);
            }
            let res: Values? = null;
            if (param_idx < args.len) {
                res = _.valuesOf(args[param_idx]);
            } else {
                res = Values.single(Held.fromPrimitive(Constant{ tag: .Undefined }));
            }
            _.calls_in_progress.~init();
            _.calls_in_progress = saved;
            return res;
        }
        if (walk_vals := _.valuesHandedByWalk(symbol)) return walk_vals;
        if (ctor_vals := _.valuesPassedToConstructor(name)) return ctor_vals;
        if (mem_vals := _.valuesPassedToMember(name)) return mem_vals;
        _.open_parameters.push(OpenParameter{
            fn_id: findFunctionOfExpression(bound_ptr, name) ?? NONE_ID,
            param_idx: param_idx,
            key_atom: NONE_ID,
        });
        return null;
    }

    fn valuesOfDefault(*_, symbol: SymbolId): Values? {
        if (!_.keeps_known_alternatives || !_.follows_fields) return null;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        if (b.init_val.tag == .Parameter && b.init_val.expr != NONE_ID) {
            return _.valuesOf(b.init_val.expr);
        }
        return null;
    }

    fn isAssignedOnce(symbol: SymbolId): bool {
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        const stores = unsafe { bound_ptr.idsOf(b.stores) };
        const has_init: usize = if (b.init_val.tag != .None) 1 else 0;
        return stores.len + has_init == 1;
    }

    fn valuesOfVariable(*_, symbol: SymbolId): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        let is_followed = false;
        if (b.stability == .Constant) {
            is_followed = true;
        } else if (b.stability == .AssignedOnce || b.stability == .Reassigned) {
            is_followed = !_.skips_reassigned_bindings ||
                (_.follows_bindings_assigned_once && _.isAssignedOnce(symbol));
        }
        if (!is_followed) return null;
        let vals = DistinctHeld{};
        if (b.init_val.tag == .Expression && b.init_val.expr != NONE_ID) {
            const init_vals = _.valuesOfAlternative(b.init_val.expr);
            if (iv := init_vals) {
                for (h of iv.slice()) vals.add(h.cloneHeld());
            } else if (!(_.keeps_known_alternatives && _.trusts_import_meta)) {
                return null;
            }
        } else if (b.init_val.tag == .Function && b.init_val.fn_id != NONE_ID) {
            vals.add(Held.fromFunction(b.init_val.fn_id));
        } else if (b.kind == .Var || b.kind == .Let) {
            vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
        }
        if (b.redecl_empty) {
            vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
        }
        if (_.follows_bindings_assigned_once && _.isAssignedOnce(symbol)) {
            let filtered = DistinctHeld{};
            for (h of vals.all.slice()) {
                if (!(h.tag == .Primitive && h.primitive.tag == .Undefined)) {
                    filtered.add(h.cloneHeld());
                }
            }
            vals.~init();
            vals = filtered;
        }
        const stores = unsafe { bound_ptr.idsOf(b.stores) };
        let appended = List<ExprPair>{};
        for (store_target of stores) {
            const outer = _.outermostCastExpr(store_target);
            const p = unsafe { bound_ptr.parentOfExpr(outer) };
            if (p.tag != .Expr) return null;
            const assign = unsafe { hir_ptr.exprAt(p.id) };
            if (assign.kind != .Assign || assign.rhs == NONE_ID) return null;
            if (assign.bin_op == .Add) {
                appended.push(ExprPair{ first: p.id, second: assign.rhs });
            } else {
                const sv = _.valuesOfAlternative(assign.rhs) ?? return null;
                for (h of sv.slice()) vals.add(h.cloneHeld());
            }
        }
        if (!appended.isEmpty()) {
            let cur = vals.all.cloneValues();
            for (app of appended.slice()) {
                const rv = _.valuesApartFromItself(app.second) ?? return null;
                const combined = _.addValues(cur.slice(), rv.slice()) ?? return null;
                for (h of combined.slice()) vals.add(h.cloneHeld());
                cur.~init();
                cur = vals.all.cloneValues();
            }
            cur.~init();
        }
        const out_vals = vals.all.cloneValues();
        return _.addEntriesSet(symbol, out_vals);
    }

    fn valuesHandedByWalk(*_, symbol: SymbolId): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        if (b.init_val.tag != .Parameter || b.init_val.param_idx != 0) return null;
        const mentions = unsafe { bound_ptr.idsOf(b.mentions) };
        if (mentions.len == 0) return null;
        const fn_id = findFunctionOfExpression(bound_ptr, mentions[0]) ?? return null;
        const finfo = unsafe { bound_ptr.fnInfoAt(fn_id) };
        if (finfo.owner.tag != .Expr) return null;
        const fn_expr = finfo.owner.id;
        const p = unsafe { bound_ptr.parentOfExpr(_.outermostCastExpr(fn_expr)) };
        if (p.tag != .Expr) return null;
        const cnode = unsafe { hir_ptr.exprAt(p.id) };
        if (cnode.kind != .Call) return null;
        const call = unsafe { hir_ptr.callAt(cnode.call_id) };
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        if (!isListWalk(mbytes)) return null;
        const list_expr = unsafe { hir_ptr.memberObject(callee) };
        return _.valuesOfElements(list_expr);
    }

    fn valuesPassedToMember(*_, name: ExprId): Values? {
        if (!_.is_following_passed) return null;
        const bound_ptr = _.bound();
        const sym = unsafe { bound_ptr.symbolOfExpr(name) };
        if (sym == NONE_ID) return null;
        const b = unsafe { bound_ptr.bindingAt(sym) };
        if (b.init_val.tag != .Parameter) return null;
        const fn_id = findFunctionOfExpression(bound_ptr, name) ?? return null;
        const mf = _.findMemberNameOf(fn_id) ?? return null;
        const place_opt: u32? = if (mf.tag == .Setter) null else @as(u32, @intCast(b.init_val.param_idx));
        return _.valuesPassedUnderMember(mf.name, place_opt);
    }

    fn findMemberNameOf(function: FnId): MemberFunction? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const info = unsafe { bound_ptr.fnInfoAt(function) };
        if (info.owner.tag == .Member) {
            const mem = unsafe { hir_ptr.memberAt(info.owner.id) };
            if (mem.key.tag == .Name && mem.key.atom != NONE_ID) {
                if (mem.kind == .Method) return MemberFunction{ tag: .Method, name: mem.key.atom };
                if (mem.kind == .Setter) return MemberFunction{ tag: .Setter, name: mem.key.atom };
            }
        } else if (info.owner.tag == .Prop) {
            const prop = unsafe { hir_ptr.propAt(info.owner.id) };
            if (prop.key.tag == .Name && prop.key.atom != NONE_ID) {
                if (prop.kind == .Init || prop.kind == .Method) {
                    return MemberFunction{ tag: .Method, name: prop.key.atom };
                }
                if (prop.kind == .Setter) return MemberFunction{ tag: .Setter, name: prop.key.atom };
            }
        }
        return null;
    }

    fn valuesPassedUnderMember(*_, member: Atom, place: u32?): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const members = unsafe { _.written_names.members(hir_ptr, bound_ptr) };
        let passed = List<ExprId>{};
        if (p := place) {
            const pos = @as(usize, p);
            const calls = unsafe { members.callsOfAtom(member) };
            for (c of calls) {
                if (passed.len() > MOST_VALUES_JOINED) return null;
                const cnode = unsafe { hir_ptr.exprAt(c) };
                if (cnode.kind != .Call) continue;
                const call = unsafe { hir_ptr.callAt(cnode.call_id) };
                const args = unsafe { hir_ptr.idsOf(call.args) };
                let has_spread = false;
                let ai: usize = 0;
                while (ai <= pos && ai < args.len) : (ai += 1) {
                    if (unsafe { hir_ptr.exprAt(args[ai]).kind } == .Spread) {
                        has_spread = true;
                        break;
                    }
                }
                if (!has_spread && pos < args.len) passed.push(args[pos]);
            }
        } else {
            const entries = unsafe { members.entries.slice() };
            const target = MemberName.publicName(member);
            for (entry of entries) {
                if (!entry.name.eql(target)) continue;
                for (st of entry.stores.slice()) {
                    const p = unsafe { bound_ptr.parentOfExpr(_.outermostCastExpr(st)) };
                    if (p.tag == .Expr) {
                        const anode = unsafe { hir_ptr.exprAt(p.id) };
                        if (anode.kind == .Assign && anode.rhs != NONE_ID) passed.push(anode.rhs);
                    }
                }
            }
        }
        let vals = DistinctHeld{};
        for (arg of passed.slice()) {
            const held = _.valuesOfAlternative(arg) ?? Values.empty();
            for (h of held.slice()) vals.add(h.cloneHeld());
        }
        if (vals.all.isEmpty()) return null;
        return vals.all.cloneValues();
    }

    fn isOnlyReachableThrough(literal: ExprId, symbol: SymbolId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const p = unsafe { bound_ptr.parentOfExpr(_.outermostCastExpr(literal)) };
        if (p.tag != .Expr) return false;
        const assign = unsafe { hir_ptr.exprAt(p.id) };
        if (assign.kind != .Assign) return false;
        const tgt = unsafe { hir_ptr.skipTypeAssertions(assign.lhs) };
        if (unsafe { bound_ptr.symbolOfExpr(tgt) } != symbol) return false;
        if (assign.bin_op == .Or || assign.bin_op == .And || assign.bin_op == .Nullish) return true;
        const assigned = _.outermostCastExpr(p.id);
        const ap = unsafe { bound_ptr.parentOfExpr(assigned) };
        if (ap.tag == .Stmt) {
            return unsafe { hir_ptr.stmtAt(ap.id).kind } == .Expr;
        }
        if (ap.tag == .Expr) {
            const test = unsafe { hir_ptr.exprAt(ap.id) };
            if (test.kind == .Binary && (test.bin_op == .Or || test.bin_op == .Nullish) && test.rhs == assigned) {
                const l = unsafe { hir_ptr.skipTypeAssertions(test.lhs) };
                return unsafe { bound_ptr.symbolOfExpr(l) } == symbol;
            }
        }
        return false;
    }

    fn valuesOfElements(*_, list_expr: ExprId): Values? {
        const vals = _.valuesOf(list_expr) ?? return null;
        let elements = DistinctHeld{};
        for (h of vals.slice()) {
            if (h.tag == .List) {
                for (slot of _.arena.tupleAt(h.list_id)) {
                    for (item of slot.slice()) elements.add(item.cloneHeld());
                }
            } else if (h.tag == .ListOf || h.tag == .SetOf || h.tag == .MapOf) {
                for (item of _.arena.collectionAt(h.list_id)) {
                    elements.add(item.cloneHeld());
                }
            } else if (h.tag == .Primitive && (h.primitive.tag == .Undefined || h.primitive.tag == .Null)) {
                continue;
            } else {
                return null;
            }
        }
        return elements.all.cloneValues();
    }

    fn findWalkOfList(call: HirCall): ExprId? {
        const hir_ptr = _.hir();
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        if (!isListWalk(mbytes) || call.chain != .No) return null;
        return unsafe { hir_ptr.memberObject(callee) };
    }

    fn valuesOfWalk(*_, call: HirCall): Values? {
        const hir_ptr = _.hir();
        const list_expr = _.findWalkOfList(call) ?? return null;
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        if (bytesEql(mbytes, "filter")) {
            const elems = _.valuesOfElements(list_expr) ?? return null;
            const cid = _.arena.allocCollection(elems);
            return Values.single(Held.fromListOf(cid));
        }
        if (bytesEql(mbytes, "find") || bytesEql(mbytes, "findLast")) {
            const elems = _.valuesOfElements(list_expr) ?? return null;
            return withUndefined(elems);
        }
        if (bytesEql(mbytes, "map")) {
            const args = unsafe { hir_ptr.idsOf(call.args) };
            if (args.len == 0) return null;
            const makers = _.valuesOf(args[0]) ?? return null;
            let made = DistinctHeld{};
            for (m of makers.slice()) {
                if (m.tag != .Function) return null;
                const ret = _.valuesReturnedBy(m.fn_id, null) ?? return null;
                for (r of ret.slice()) made.add(r.cloneHeld());
            }
            const cid = _.arena.allocCollection(made.all.cloneValues());
            return Values.single(Held.fromListOf(cid));
        }
        return null;
    }

    fn findListingOfObject(call: HirCall): ListingQuery? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        let listing: Listing = .Keys;
        if (bytesEql(mbytes, "keys") || bytesEql(mbytes, "getOwnPropertyNames") || bytesEql(mbytes, "ownKeys")) {
            listing = .Keys;
        } else if (bytesEql(mbytes, "values")) {
            listing = .Values;
        } else if (bytesEql(mbytes, "entries")) {
            listing = .Entries;
        } else {
            return null;
        }
        const holder = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const hnode = unsafe { hir_ptr.exprAt(holder) };
        if (hnode.kind != .Ident || hnode.atom != KNOWN_OBJECT || !unsafe { bound_ptr.isFreeExpr(holder) }) {
            return null;
        }
        const args = unsafe { hir_ptr.idsOf(call.args) };
        if (args.len != 1) return null;
        return ListingQuery{ table: args[0], listing: listing };
    }

    fn valuesOfListing(*_, table: ExprId, listing: Listing): Values? {
        const tables = _.valuesOf(table) ?? return null;
        let listed = DistinctHeld{};
        for (t of tables.slice()) {
            if (t.tag == .Primitive && (t.primitive.tag == .Undefined || t.primitive.tag == .Null)) continue;
            if (t.tag != .Object) return null;
            const props = _.propertiesOf(t.expr_id) ?? return null;
            for (p of props.slice()) {
                if (listing == .Keys) {
                    listed.add(Held.fromText(Text.whole(p.key.slice())));
                } else if (listing == .Values) {
                    const pv = _.valuesOf(p.expr) ?? return null;
                    for (h of pv.slice()) listed.add(h.cloneHeld());
                } else {
                    const pv = _.valuesOf(p.expr) ?? return null;
                    let slots = ListSlots{};
                    slots.slots.push(Values.single(Held.fromText(Text.whole(p.key.slice()))));
                    slots.slots.push(pv);
                    const tid = _.arena.allocTuple(slots);
                    listed.add(Held.fromList(tid));
                }
            }
        }
        const cid = _.arena.allocCollection(listed.all.cloneValues());
        return Values.single(Held.fromListOf(cid));
    }

    fn findCallOfMember(member: ExprId): ExprId? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const p = unsafe { bound_ptr.parentOfExpr(member) };
        if (p.tag != .Expr) return null;
        const cnode = unsafe { hir_ptr.exprAt(p.id) };
        if (cnode.kind != .Call) return null;
        const call = unsafe { hir_ptr.callAt(cnode.call_id) };
        if (call.callee == member) return p.id;
        return null;
    }

    fn findPush(mention: ExprId): ExprId? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const p = unsafe { bound_ptr.parentOfExpr(mention) };
        if (p.tag != .Expr) return null;
        const mk = unsafe { hir_ptr.memberKey(p.id) } ?? return null;
        if (mk.tag != .Name || mk.atom != KNOWN_PUSH) return null;
        if (unsafe { hir_ptr.memberObject(p.id) } != mention) return null;
        const call_expr = _.findCallOfMember(p.id) ?? return null;
        const sp = unsafe { bound_ptr.parentOfExpr(call_expr) };
        if (sp.tag != .Stmt || unsafe { hir_ptr.stmtAt(sp.id).kind } != .Expr) return null;
        return call_expr;
    }

    fn findAdd(mention: ExprId): ExprId? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const p = unsafe { bound_ptr.parentOfExpr(mention) };
        if (p.tag != .Expr) return null;
        const mk = unsafe { hir_ptr.memberKey(p.id) } ?? return null;
        if (mk.tag != .Name || mk.atom != KNOWN_ADD) return null;
        if (unsafe { hir_ptr.memberObject(p.id) } != mention) return null;
        const call_expr = _.findCallOfMember(p.id) ?? return null;
        const sp = unsafe { bound_ptr.parentOfExpr(call_expr) };
        if (sp.tag != .Stmt || unsafe { hir_ptr.stmtAt(sp.id).kind } != .Expr) return null;
        return call_expr;
    }

    fn isInitializedWithSet(symbol: SymbolId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        if (b.stability == .Reassigned || b.init_val.tag != .Expression) return false;
        const init_e = unsafe { hir_ptr.skipTypeAssertions(b.init_val.expr) };
        const node = unsafe { hir_ptr.exprAt(init_e) };
        if (node.kind != .New) return false;
        return _.isConstructionOfSet(unsafe { hir_ptr.callAt(node.call_id) });
    }

    fn isInitializedWithList(symbol: SymbolId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const b = unsafe { bound_ptr.bindingAt(symbol) };
        if (b.stability == .Reassigned || b.init_val.tag != .Expression) return false;
        const init_e = unsafe { hir_ptr.skipTypeAssertions(b.init_val.expr) };
        return unsafe { hir_ptr.exprAt(init_e).kind } == .Array;
    }

    fn isExportedSymbol(symbol: SymbolId): bool {
        return unsafe { _.bound().bindingAt(symbol).is_exported };
    }

    fn takeAsKeptAsWritten(*_, symbol: SymbolId): bool {
        if (containsU32(_.findings.not_kept_as_written.slice(), symbol)) return false;
        if (!containsU32(_.findings.kept_as_written.slice(), symbol) &&
            insertUniqueU32(*_.kept_as_written, symbol))
        {
            _.unchecked.push(symbol);
        }
        return true;
    }

    fn isKeptAsWritten(*_, symbol: SymbolId): bool {
        const finds_every_store = _.needsNoContentsProof();
        let is_kept = !_.isExportedSymbol(symbol);
        const mentions = _.mentionsOf(symbol);
        for (mention of mentions) {
            if (!is_kept && !finds_every_store) return false;
            const keeps = _.storesWithoutHandingOn(mention) ||
                (_.findPush(mention) != null && _.isInitializedWithList(symbol)) ||
                (_.findAdd(mention) != null && _.isInitializedWithSet(symbol)) ||
                _.keepsAsWritten(mention);
            is_kept = is_kept && keeps;
        }
        return is_kept;
    }

    fn storesWithoutHandingOn(*_, mention: ExprId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const outer = _.outermostCastExpr(mention);
        if (unsafe { bound_ptr.assignTargetOf(outer) } == null) return false;
        const p = unsafe { bound_ptr.parentOfExpr(outer) };
        if (p.tag == .Expr) {
            const anode = unsafe { hir_ptr.exprAt(p.id) };
            if (anode.kind == .Assign &&
                (anode.bin_op == .And || anode.bin_op == .Or || anode.bin_op == .Nullish))
            {
                return _.keepsAsWritten(p.id);
            }
        }
        return true;
    }

    fn holdsWhatCannotBeChanged(*_, e: ExprId): bool {
        const vals = _.valuesOf(e) ?? return false;
        for (h of vals.slice()) {
            if (h.canBeChanged()) return false;
        }
        return true;
    }

    fn makesText(e: ExprId): bool {
        const hir_ptr = _.hir();
        const node = unsafe { hir_ptr.exprAt(e) };
        if (node.kind == .Template) return true;
        if (node.kind == .Binary && node.bin_op == .Add) return true;
        return false;
    }

    fn keepsAsWritten(*_, e: ExprId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const cur = _.outermostCastExpr(e);
        const p = unsafe { bound_ptr.parentOfExpr(cur) };
        if (p.tag == .Fn) return _.isAnswerOnlyTested(p.id);
        if (p.tag == .Stmt) {
            const st = unsafe { hir_ptr.stmtAt(p.id) };
            if (st.kind == .Return) {
                if (f := _.findFunctionAround(p.id)) return _.isAnswerOnlyTested(f);
                return false;
            }
            if (st.kind == .Expr || st.kind == .If || st.kind == .While || st.kind == .DoWhile ||
                st.kind == .For || st.kind == .ForIn || st.kind == .Switch)
            {
                return true;
            }
            if (st.kind == .ForOf && st.expr == cur) {
                const elems = _.valuesOfElements(cur) ?? return false;
                for (h of elems.slice()) {
                    if (h.canBeChanged()) return false;
                }
                return true;
            }
            return false;
        }
        if (p.tag != .Expr) return false;
        const above = p.id;
        const anode = unsafe { hir_ptr.exprAt(above) };
        if ((anode.kind == .Dot || anode.kind == .Index) && anode.lhs == cur) {
            const member = _.outermostCastExpr(above);
            if (unsafe { bound_ptr.assignTargetOf(member) } != null) {
                return _.joinsWhatIsStored(above, member);
            }
            const mp = unsafe { bound_ptr.parentOfExpr(member) };
            if (mp.tag == .Expr) {
                const unode = unsafe { hir_ptr.exprAt(mp.id) };
                if (unode.kind == .Unary && unode.un_op == .Delete) return false;
                if (unode.kind == .TaggedTemplate) {
                    if (unsafe { hir_ptr.callAt(unode.call_id).callee } == member) return false;
                }
            }
            if (_.findCallOfMember(member) != null) {
                return _.asksListWithoutChangingIt(above) ||
                    _.callsFunctionThatCannotSeeItsHolder(above);
            }
            return _.holdsWhatCannotBeChanged(above) || _.keepsAsWritten(above);
        }
        if (anode.kind == .Index || anode.kind == .Template) return true;
        if (anode.kind == .Unary) {
            return anode.un_op == .Not || anode.un_op == .Typeof || anode.un_op == .Void;
        }
        if (anode.kind == .Binary) {
            if (anode.bin_op == .And || anode.bin_op == .Or || anode.bin_op == .Nullish) {
                return _.keepsAsWritten(above);
            }
            if (anode.bin_op == .Comma) return anode.lhs == cur || _.keepsAsWritten(above);
            if (anode.bin_op == .Instanceof) return anode.lhs != cur;
            return true;
        }
        if (anode.kind == .Conditional) return anode.lhs == cur || _.keepsAsWritten(above);
        if (anode.kind == .Spread) {
            const sp = unsafe { bound_ptr.parentOfExpr(above) };
            if (sp.tag != .Expr || unsafe { hir_ptr.exprAt(sp.id).kind } != .Array) return false;
            const elems = _.valuesOfElements(cur) ?? return false;
            for (h of elems.slice()) {
                if (h.canBeChanged()) return false;
            }
            return true;
        }
        if (anode.kind == .New) {
            const call = unsafe { hir_ptr.callAt(anode.call_id) };
            if (_.isConstructionOfSet(call) && call.callee != cur) {
                const elems = _.valuesOfElements(cur) ?? return false;
                for (h of elems.slice()) {
                    if (h.canBeChanged()) return false;
                }
                return true;
            }
            return false;
        }
        if (anode.kind == .Call) {
            const call = unsafe { hir_ptr.callAt(anode.call_id) };
            if (_.findListingOfObject(call) != null) {
                const listed = _.valuesOfElements(above) ?? return false;
                for (h of listed.slice()) {
                    if (h.canBeChanged()) return false;
                }
                return true;
            }
            if (call.callee == cur) return true;
            if (_.joinsAssignedValues(cur, call)) return _.keepsAsWritten(above);
            return _.asksParameterThatTakes(cur, call, 0xFFFF_FFFF);
        }
        return false;
    }

    fn lookupAskedWhoTakes(e: ExprId, layers: u32): bool? {
        for (a of _.asked_who_takes.slice()) {
            if (a.expr == e && a.layers == layers) return a.answer;
        }
        for (a of _.findings.asked_who_takes.slice()) {
            if (a.expr == e && a.layers == layers) return a.answer;
        }
        return null;
    }

    fn setAskedWhoTakes(*_, e: ExprId, layers: u32, answer: bool) {
        let s = _.asked_who_takes.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].expr == e && s[i].layers == layers) {
                s[i].answer = answer;
                return;
            }
        }
        _.asked_who_takes.push(AskedWhoTakesEntry{ expr: e, layers: layers, answer: answer });
    }

    fn shallowestOf(e: ExprId): u32? {
        for (s of _.shallowest_being_asked.slice()) {
            if (s.expr == e) return s.depth;
        }
        return null;
    }

    fn setShallowest(*_, e: ExprId, depth: u32?) {
        let s = _.shallowest_being_asked.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].expr == e) {
                if (d := depth) {
                    s[i].depth = d;
                } else {
                    s[i] = s[s.len - 1];
                    _.shallowest_being_asked.truncate(s.len - 1);
                }
                return;
            }
        }
        if (d := depth) {
            _.shallowest_being_asked.push(ShallowestEntry{ expr: e, depth: d });
        }
    }

    fn asksWhoTakes(*_, e: ExprId, layers: u32): bool {
        const cur = _.outermostCastExpr(e);
        if (known := _.lookupAskedWhoTakes(cur, layers)) return known;
        const shallowest = _.shallowestOf(cur);
        if (sh := shallowest) {
            if (sh < layers) return false;
        }
        _.setAskedWhoTakes(cur, layers, true);
        const begun = _.asked_while_open.len();
        _.asked_while_open.push(AskedWhoTakesEntry{ expr: cur, layers: layers, answer: true });
        _.setShallowest(cur, layers);
        const is_asked = _.asksWhoStandsAround(cur, layers);
        _.setShallowest(cur, shallowest);
        if (!is_asked) {
            let i = begun;
            while (i < _.asked_while_open.len()) : (i += 1) {
                const leaned = _.asked_while_open.get(i) ?? AskedWhoTakesEntry{};
                if (_.lookupAskedWhoTakes(leaned.expr, leaned.layers) == true) {
                    _.setAskedWhoTakes(leaned.expr, leaned.layers, false);
                }
            }
            _.asked_while_open.truncate(begun);
        } else if (begun == 0) {
            _.asked_while_open.clear();
        }
        _.setAskedWhoTakes(cur, layers, is_asked);
        _.noteFinding();
        return is_asked;
    }

    fn asksParameter(*_, function: FnId, position: usize, layers: u32): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const finfo = unsafe { bound_ptr.fnInfoAt(function) };
        if (finfo.uses_arguments) return false;
        const fnode = unsafe { hir_ptr.fnAt(function) };
        const params = unsafe { hir_ptr.idsOf(fnode.params) };
        for (pid of params) {
            if ((unsafe { hir_ptr.paramAt(pid).flags } & FLAG_REST) != 0) return false;
        }
        if (position >= params.len) return true;
        const pat = unsafe { hir_ptr.paramAt(params[position]).pat };
        return _.asksNamesOf(pat, layers);
    }

    fn asksNamesOf(*_, pattern: PatId, layers: u32): bool {
        const hir_ptr = _.hir();
        const pnode = unsafe { hir_ptr.patAt(pattern) };
        if (pnode.kind == .Other) return true;
        if (pnode.kind == .Ident) {
            return true;
        }
        if (layers == 0 && (pnode.kind == .Object || pnode.kind == .Array)) return true;
        if (pnode.kind == .Object) {
            const props = unsafe { hir_ptr.idsOf(pnode.list) };
            for (ppid of props) {
                const pp = unsafe { hir_ptr.pat_props.get(@as(usize, ppid)) } ?? HirPatProp{};
                if (!_.asksNamesOf(pp.pat, layers - 1)) return false;
            }
            return true;
        }
        if (pnode.kind == .Array) {
            const elems = unsafe { hir_ptr.idsOf(pnode.list) };
            for (peid of elems) {
                const pe = unsafe { hir_ptr.pat_elems.get(@as(usize, peid)) } ?? HirPatElem{};
                const below: u32 = if (pe.is_rest) layers else layers - 1;
                if (!_.asksNamesOf(pe.pat, below)) return false;
            }
            return true;
        }
        return false;
    }

    fn asksParameterThatTakes(*_, argument: ExprId, call: HirCall, layers: u32): bool {
        const hir_ptr = _.hir();
        if (call.chain != .No) return false;
        const args = unsafe { hir_ptr.idsOf(call.args) };
        let pos: usize = args.len;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (args[i] == argument) { pos = i; break; }
            if (unsafe { hir_ptr.exprAt(args[i]).kind } == .Spread) return false;
        }
        if (pos >= args.len) return false;
        const called = _.valuesOf(call.callee) ?? return false;
        for (h of called.slice()) {
            if (h.tag != .Function) return false;
            if (!_.asksParameter(h.fn_id, pos, layers)) return false;
        }
        return true;
    }

    fn findFunctionAround(statement: StmtId): FnId? {
        const bound_ptr = _.bound();
        let cur = statement;
        let guard: u32 = 0;
        while (guard < 128) : (guard += 1) {
            const p = unsafe { bound_ptr.parentOfStmt(cur) };
            if (p.tag == .Fn) return p.id;
            if (p.tag == .Stmt) { cur = p.id; continue; }
            return null;
        }
        return null;
    }

    fn answersItsCaller(function: FnId): bool {
        const flags = unsafe { _.hir().fnAt(function).flags };
        return (flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
    }

    fn isAnswerOnlyTested(*_, function: FnId): bool {
        if (!_.answersItsCaller(function)) return false;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const finfo = unsafe { bound_ptr.fnInfoAt(function) };
        if (finfo.owner.tag != .Expr) return false;
        const p = unsafe { bound_ptr.parentOfExpr(_.outermostCastExpr(finfo.owner.id)) };
        if (p.tag != .Expr) return false;
        const cnode = unsafe { hir_ptr.exprAt(p.id) };
        if (cnode.kind != .Call) return false;
        const call = unsafe { hir_ptr.callAt(cnode.call_id) };
        if (_.findWalkOfList(call) == null) return false;
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return false;
        if (mk.tag != .Name) return false;
        return !bytesEql(unsafe { hir_ptr.atomBytes(mk.atom) }, "map");
    }

    fn asksWhoTakesAnswerOf(*_, function: FnId, layers: u32): bool {
        if (!_.answersItsCaller(function)) return false;
        const s = _.functions_whose_answers_are_asked.slice();
        let shallowest: u32 = 0xFFFF_FFFF;
        for (it of s) {
            if (it.fn_id == function && it.layers < shallowest) shallowest = it.layers;
        }
        if (shallowest <= layers) return shallowest == layers;
        _.functions_whose_answers_are_asked.push(FnLayerPair{ fn_id: function, layers: layers });
        const ok = _.isAnswerOnlyTested(function);
        * = _.functions_whose_answers_are_asked.pop();
        return ok;
    }

    fn asksWhoTakesMember(*_, read: ExprId, layers: u32): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const member = _.outermostCastExpr(read);
        if (unsafe { bound_ptr.assignTargetOf(member) } != null) return false;
        const mp = unsafe { bound_ptr.parentOfExpr(member) };
        if (mp.tag == .Expr) {
            const unode = unsafe { hir_ptr.exprAt(mp.id) };
            if (unode.kind == .Unary && unode.un_op == .Delete) return false;
            if (unode.kind == .TaggedTemplate || unode.kind == .New) {
                if (unsafe { hir_ptr.callAt(unode.call_id).callee } == member) return false;
            }
        }
        if (call_expr := _.findCallOfMember(member)) {
            const call = unsafe { hir_ptr.callAt(hir_ptr.exprAt(call_expr).call_id) };
            if (_.findWalkOfList(call) != null) {
                if (layers == 0) return true;
                const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
                if (mk := unsafe { hir_ptr.memberKey(callee) }) {
                    const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
                    if (bytesEql(mbytes, "filter")) return _.asksWhoTakes(call_expr, layers);
                    if (bytesEql(mbytes, "find") || bytesEql(mbytes, "findLast")) {
                        return _.asksWhoTakes(call_expr, layers - 1);
                    }
                }
                return true;
            }
            if (mk := unsafe { hir_ptr.memberKey(read) }) {
                if (mk.tag == .Name) return _.onlyAsks(mk.atom);
            }
            return false;
        }
        return layers == 0 || _.asksWhoTakes(member, layers - 1);
    }

    fn asksWhoStandsAround(*_, e: ExprId, layers: u32): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const p = unsafe { bound_ptr.parentOfExpr(e) };
        if (p.tag == .Fn) return _.asksWhoTakesAnswerOf(p.id, layers);
        if (p.tag == .Stmt) {
            const st = unsafe { hir_ptr.stmtAt(p.id) };
            if (st.kind == .Expr || st.kind == .If || st.kind == .While || st.kind == .DoWhile ||
                st.kind == .For || st.kind == .ForIn || st.kind == .Switch)
            {
                return true;
            }
            if (st.kind == .ForOf && st.expr == e) return layers == 0;
            if (st.kind == .Return) {
                if (f := _.findFunctionAround(p.id)) return _.asksWhoTakesAnswerOf(f, layers);
                return false;
            }
            return false;
        }
        if (p.tag != .Expr) return false;
        const above = p.id;
        const anode = unsafe { hir_ptr.exprAt(above) };
        if ((anode.kind == .Dot || anode.kind == .Index) && anode.lhs == e) {
            return _.asksWhoTakesMember(above, layers);
        }
        if (anode.kind == .Conditional) return anode.lhs == e || _.asksWhoTakes(above, layers);
        if (anode.kind == .Binary) {
            if (anode.bin_op == .And || anode.bin_op == .Or || anode.bin_op == .Nullish) {
                return _.asksWhoTakes(above, layers);
            }
            if (anode.bin_op == .Comma) return anode.lhs == e || _.asksWhoTakes(above, layers);
            if (anode.bin_op == .Instanceof) return anode.lhs != e;
            return true;
        }
        if (anode.kind == .Unary) {
            return anode.un_op == .Not || anode.un_op == .Typeof || anode.un_op == .Void;
        }
        if (anode.kind == .Assign && anode.rhs == e) {
            const tnode = unsafe { hir_ptr.exprAt(anode.lhs) };
            if (tnode.kind == .Ident) {
                const sym = unsafe { bound_ptr.symbolOfExpr(anode.lhs) };
                if (sym != NONE_ID && _.takeAsKeptAsWritten(sym)) {
                    return _.asksWhoTakes(above, layers);
                }
            }
            return false;
        }
        if (anode.kind == .Array) return _.asksWhoTakes(above, layers + 1);
        if (anode.kind == .Spread) {
            const sp = unsafe { bound_ptr.parentOfExpr(above) };
            if (sp.tag == .Expr && unsafe { hir_ptr.exprAt(sp.id).kind } == .Array) {
                return layers == 0 || _.asksWhoTakes(sp.id, layers);
            }
            return false;
        }
        if (anode.kind == .New) {
            const call = unsafe { hir_ptr.callAt(anode.call_id) };
            if (_.isConstructionOfSet(call) && call.callee != e) {
                return layers == 0 || _.asksWhoTakes(above, layers);
            }
            return false;
        }
        if (anode.kind == .Call) {
            const call = unsafe { hir_ptr.callAt(anode.call_id) };
            if (call.callee == e) return true;
            if (lq := _.findListingOfObject(call)) {
                if (lq.listing == .Keys) return true;
                if (lq.listing == .Values) return layers == 0 || _.asksWhoTakes(above, layers);
                return layers == 0 || _.asksWhoTakes(above, layers + 1);
            }
            return _.asksParameterThatTakes(e, call, layers);
        }
        return false;
    }

    fn joinedIntoOf(literal: ExprId): ExprId? {
        for (pair of _.findings.joined_into.slice()) {
            if (pair.first == literal) return pair.second;
        }
        return null;
    }

    fn isJoinedInto(literal: ExprId): bool {
        for (pair of _.findings.joined_into.slice()) {
            if (pair.second == literal) return true;
        }
        return false;
    }

    fn setJoinedInto(*_, from_lit: ExprId, into: ExprId) {
        let s = _.findings.joined_into.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].first == from_lit) {
                s[i].second = into;
                return;
            }
        }
        _.findings.joined_into.push(ExprPair{ first: from_lit, second: into });
    }

    fn joinsWhatIsStored(*_, read: ExprId, member: ExprId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const p = unsafe { bound_ptr.parentOfExpr(member) };
        if (p.tag != .Expr) return false;
        const assign = unsafe { hir_ptr.exprAt(p.id) };
        if (assign.kind != .Assign || assign.bin_op != .Other) return false;
        if (assign.lhs != member || assign.rhs == NONE_ID) return false;
        const sp = unsafe { bound_ptr.parentOfExpr(p.id) };
        if (sp.tag != .Stmt || unsafe { hir_ptr.stmtAt(sp.id).kind } != .Expr) return false;
        const mk = unsafe { hir_ptr.memberKey(read) } ?? return false;
        const keys_res = _.keysOf(mk);
        if (!keys_res.ok || !keys_res.has_keys || keys_res.keys.len() != 1) return false;
        const key_slice = keys_res.keys.slice()[0].slice();
        if (bytesEql(key_slice, "toString") || bytesEql(key_slice, "valueOf") || bytesEql(key_slice, "__proto__")) {
            return false;
        }
        if (!_.storesNothingToChange(member, assign.rhs)) return false;
        const obj = unsafe { hir_ptr.memberObject(read) };
        const holders = _.valuesOf(obj) ?? return false;
        for (h of holders.slice()) {
            if (h.tag == .Object) {
                _.addStore(h.expr_id, key_slice, assign.rhs);
            } else if (!(h.tag == .Primitive && (h.primitive.tag == .Undefined || h.primitive.tag == .Null))) {
                return false;
            }
        }
        return true;
    }

    fn joinsAssignedValues(*_, target: ExprId, call: HirCall): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        if (!_.keeps_known_alternatives) return false;
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return false;
        if (mk.tag != .Name || mk.atom != KNOWN_ASSIGN) return false;
        const holder = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const hnode = unsafe { hir_ptr.exprAt(holder) };
        if (hnode.kind != .Ident || hnode.atom != KNOWN_OBJECT || !unsafe { bound_ptr.isFreeExpr(holder) }) {
            return false;
        }
        const args = unsafe { hir_ptr.idsOf(call.args) };
        if (args.len < 2) return false;
        if (unsafe { hir_ptr.skipTypeAssertions(args[0]) } != unsafe { hir_ptr.skipTypeAssertions(target) }) {
            return false;
        }
        let stored = List<KeyExprEntry>{};
        let ai: usize = 1;
        while (ai < args.len) : (ai += 1) {
            const arg = unsafe { hir_ptr.skipTypeAssertions(args[ai]) };
            const anode = unsafe { hir_ptr.exprAt(arg) };
            if (anode.kind != .Object) {
                let ms = stored.sliceMut();
                let mi: usize = 0;
                while (mi < ms.len) : (mi += 1) { ms[mi].key.~init(); }
                return false;
            }
            const props = unsafe { hir_ptr.idsOf(anode.list) };
            for (pid of props) {
                const prop = unsafe { hir_ptr.propAt(pid) };
                if ((prop.kind != .Init && prop.kind != .Shorthand) || prop.key.tag != .Name) {
                    let ms = stored.sliceMut();
                    let mi: usize = 0;
                    while (mi < ms.len) : (mi += 1) { ms[mi].key.~init(); }
                    return false;
                }
                const kbytes = unsafe { hir_ptr.atomBytes(prop.key.atom) };
                if (bytesEql(kbytes, "toString") || bytesEql(kbytes, "valueOf") || bytesEql(kbytes, "__proto__") ||
                    !( _.makesText(prop.value) || _.holdsWhatCannotBeChanged(prop.value) ))
                {
                    let ms = stored.sliceMut();
                    let mi: usize = 0;
                    while (mi < ms.len) : (mi += 1) { ms[mi].key.~init(); }
                    return false;
                }
                stored.push(KeyExprEntry{ key: ByteBuf.fromSlice(kbytes), expr: prop.value });
            }
        }
        const holders = _.valuesOf(target);
        if (hs := holders) {
            for (h of hs.slice()) {
                if (h.tag == .Object) {
                    for (st of stored.slice()) {
                        _.addStore(h.expr_id, st.key.slice(), st.expr);
                    }
                } else if (!(h.tag == .Primitive && (h.primitive.tag == .Undefined || h.primitive.tag == .Null))) {
                    let ms = stored.sliceMut();
                    let mi: usize = 0;
                    while (mi < ms.len) : (mi += 1) { ms[mi].key.~init(); }
                    return false;
                }
            }
            let ms = stored.sliceMut();
            let mi: usize = 0;
            while (mi < ms.len) : (mi += 1) { ms[mi].key.~init(); }
            return true;
        }
        let ms = stored.sliceMut();
        let mi: usize = 0;
        while (mi < ms.len) : (mi += 1) { ms[mi].key.~init(); }
        return false;
    }

    fn joinObjects(*_, values: Values): Values {
        if (values.len() <= MOST_SEPARATE_OBJECTS) return values;
        let objects = List<ExprId>{};
        for (h of values.slice()) {
            if (h.tag == .Object) {
                const target = _.joinedIntoOf(h.expr_id) ?? h.expr_id;
                * = insertUniqueU32(*objects, target);
            }
        }
        if (objects.len() > MOST_SEPARATE_OBJECTS) {
            let into_opt: ExprId? = null;
            for (lit of objects.slice()) {
                if (_.isJoinedInto(lit)) { into_opt = lit; break; }
            }
            for (lit of objects.slice()) {
                if (into_opt != null && into_opt.? == lit) continue;
                if (written := _.findPlainProperties(lit)) {
                    if (into := into_opt) {
                        _.joinObject(lit, into, written.slice());
                    } else {
                        into_opt = lit;
                    }
                    let mw = written.sliceMut();
                    let mi: usize = 0;
                    while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                }
            }
        }
        let all = DistinctHeld{};
        for (h of values.slice()) {
            if (h.tag == .Object) {
                const target = _.joinedIntoOf(h.expr_id) ?? h.expr_id;
                all.add(Held.fromObject(target));
            } else {
                all.add(h.cloneHeld());
            }
        }
        return all.all.cloneValues();
    }

    fn joinObject(*_, literal: ExprId, into: ExprId, written: []const KeyExprEntry) {
        for (w of written) {
            _.addStore(into, w.key.slice(), w.expr);
        }
        _.setJoinedInto(literal, into);
        if (_.has_met_stand_in) _.findings_need_stand_in = true;
        _.joined_since.push(literal);
        let fs = _.findings.followed.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) { fs[i].val.~init(); }
        _.findings.followed.clear();
    }

    fn findPlainProperties(literal: ExprId): List<KeyExprEntry>? {
        const hir_ptr = _.hir();
        const node = unsafe { hir_ptr.exprAt(literal) };
        if (node.kind != .Object) return null;
        const prop_ids = unsafe { hir_ptr.idsOf(node.list) };
        let out = List<KeyExprEntry>{};
        for (pid of prop_ids) {
            const prop = unsafe { hir_ptr.propAt(pid) };
            const is_plain = prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method;
            if (!is_plain || prop.key.tag != .Name) {
                let mo = out.sliceMut();
                let mi: usize = 0;
                while (mi < mo.len) : (mi += 1) { mo[mi].key.~init(); }
                return null;
            }
            const kbytes = unsafe { hir_ptr.atomBytes(prop.key.atom) };
            if (bytesEql(kbytes, "__proto__") || bytesEql(kbytes, "toString") || bytesEql(kbytes, "valueOf")) {
                let mo = out.sliceMut();
                let mi: usize = 0;
                while (mi < mo.len) : (mi += 1) { mo[mi].key.~init(); }
                return null;
            }
            out.push(KeyExprEntry{ key: ByteBuf.fromSlice(kbytes), expr: prop.value });
        }
        return out;
    }

    fn addStore(*_, literal: ExprId, key: []const u8, value: ExprId) {
        for (sk of _.findings.stores_known.slice()) {
            if (sk.first == literal && sk.second == value) return;
        }
        _.findings.stores_known.push(ExprPair{ first: literal, second: value });
        _.stored_since.push(ExprPair{ first: literal, second: value });
        _.noteFinding();
        let su = _.findings.stored_under_keys.sliceMut();
        let i: usize = 0;
        while (i < su.len) : (i += 1) {
            if (su[i].literal == literal) {
                su[i].add(key, value);
                return;
            }
        }
        let entry = StoredUnderKeys{ literal: literal };
        entry.add(key, value);
        _.findings.stored_under_keys.push(entry);
    }

    fn storesNothingToChange(*_, member: ExprId, value: ExprId): bool {
        const hir_ptr = _.hir();
        const inner = unsafe { hir_ptr.skipTypeAssertions(value) };
        if (_.makesText(inner) || _.readsSameProperty(member, inner)) return true;
        const node = unsafe { hir_ptr.exprAt(inner) };
        if (node.kind == .Conditional) {
            return _.storesNothingToChange(member, node.rhs) &&
                _.storesNothingToChange(member, node.third);
        }
        return _.holdsWhatCannotBeChanged(inner);
    }

    fn readsSameProperty(member: ExprId, read: ExprId): bool {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const mk1 = unsafe { hir_ptr.memberKey(hir_ptr.skipTypeAssertions(member)) } ?? return false;
        const mk2 = unsafe { hir_ptr.memberKey(read) } ?? return false;
        if (mk1.tag != .Name || mk2.tag != .Name || mk1.atom != mk2.atom) return false;
        const o1 = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(hir_ptr.skipTypeAssertions(member))) };
        const o2 = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(read)) };
        const s1 = settledSymbol(hir_ptr, bound_ptr, o1) ?? return false;
        const s2 = settledSymbol(hir_ptr, bound_ptr, o2) ?? return false;
        return s1 == s2;
    }

    fn onlyAsks(name: Atom): bool {
        if (name == KNOWN_JOIN || name == KNOWN_INCLUDES || name == KNOWN_INDEX_OF ||
            name == KNOWN_LAST_INDEX_OF || name == KNOWN_HAS)
        {
            return true;
        }
        return false;
    }

    fn asksListWithoutChangingIt(*_, member: ExprId): bool {
        const hir_ptr = _.hir();
        const mk = unsafe { hir_ptr.memberKey(member) } ?? return false;
        if (mk.tag != .Name) return false;
        const asks = _.onlyAsks(mk.atom);
        let hands_on = false;
        if (call_expr := _.findCallOfMember(member)) {
            const call = unsafe { hir_ptr.callAt(hir_ptr.exprAt(call_expr).call_id) };
            hands_on = _.findWalkOfList(call) != null;
        }
        if (!asks && !hands_on) return false;
        const obj = unsafe { hir_ptr.memberObject(member) };
        const elems = _.valuesOfElements(obj) ?? return false;
        if (asks) return true;
        for (h of elems.slice()) {
            if (h.canBeChanged()) return false;
        }
        return true;
    }

    fn callsFunctionThatCannotSeeItsHolder(*_, member: ExprId): bool {
        const hir_ptr = _.hir();
        const mk = unsafe { hir_ptr.memberKey(member) } ?? return false;
        const obj = unsafe { hir_ptr.memberObject(member) };
        const holders = _.valuesOf(obj) ?? return false;
        const keys_res = _.keysOf(mk);
        for (h of holders.slice()) {
            if (h.tag == .Primitive && (h.primitive.tag == .Undefined || h.primitive.tag == .Null)) continue;
            if (!keys_res.ok || !keys_res.has_keys) return false;
            if (h.tag == .Object) {
                for (k of keys_res.keys.slice()) {
                    const vals = _.valuesUnderKey(h.expr_id, k.slice()) ?? return false;
                    if (vals.isEmpty()) {
                        if (mayChangeOrHandOnItsObject(k.slice())) return false;
                    } else {
                        for (ve of vals.slice()) {
                            const named = _.valuesOf(ve) ?? return false;
                            for (nf of named.slice()) {
                                if (!_.cannotChangeWhatItIsCalledOn(nf)) return false;
                            }
                        }
                    }
                }
            } else {
                return false;
            }
        }
        return true;
    }

    fn cannotChangeWhatItIsCalledOn(held: Held): bool {
        if (held.tag == .Text || held.tag == .Primitive) return true;
        if (held.tag != .Function) return false;
        const finfo = unsafe { _.bound().fnInfoAt(held.fn_id) };
        return !finfo.uses_this;
    }

    fn keysOf(*_, key: MemberKey): KeysResult {
        const hir_ptr = _.hir();
        if (key.tag == .Name && key.atom != NONE_ID) {
            let out = List<ByteBuf>{};
            out.push(ByteBuf.fromSlice(unsafe { hir_ptr.atomBytes(key.atom) }));
            return KeysResult{ ok: true, has_keys: true, keys: out };
        }
        if (key.tag == .PrivateName) return KeysResult{ ok: false, has_keys: false };
        const vals_opt = _.valuesApartFromItself(key.expr);
        const vals = vals_opt ?? return KeysResult{ ok: true, has_keys: false };
        let out = List<ByteBuf>{};
        for (h of vals.slice()) {
            const t_opt = _.asText(h);
            if (t_opt == null) {
                let mo = out.sliceMut();
                let mi: usize = 0;
                while (mi < mo.len) : (mi += 1) { mo[mi].~init(); }
                return KeysResult{ ok: false, has_keys: false };
            }
            const t = t_opt.?;
            if (t.has_end) {
                t.~init();
                let mo = out.sliceMut();
                let mi: usize = 0;
                while (mi < mo.len) : (mi += 1) { mo[mi].~init(); }
                return KeysResult{ ok: true, has_keys: false };
            }
            out.push(t.start.cloneBuf());
            t.~init();
        }
        return KeysResult{ ok: true, has_keys: true, keys: out };
    }

    fn valuesOfFieldOfClassWrittenHere(*_, object: ExprId, key: MemberKey): Values? {
        const hir_ptr = _.hir();
        const inner = unsafe { hir_ptr.skipTypeAssertions(object) };
        const node = unsafe { hir_ptr.exprAt(inner) };
        let cls_id: ClassId = NONE_ID;
        let side: ClassSide = .Static;
        if (node.kind == .Class) {
            cls_id = node.class_id;
            side = .Static;
        } else if (node.kind == .New) {
            const call = unsafe { hir_ptr.callAt(node.call_id) };
            if (call.args.len_val != 0) return null;
            const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
            const cnode = unsafe { hir_ptr.exprAt(callee) };
            if (cnode.kind != .Class) return null;
            cls_id = cnode.class_id;
            side = .Instance;
        } else {
            return null;
        }
        const cls = unsafe { hir_ptr.classAt(cls_id) };
        if (cls.extends_expr != NONE_ID) return null;
        const kr = _.keysOf(key);
        if (!kr.ok || !kr.has_keys || kr.keys.len() != 1) return null;
        const kbytes = kr.keys.slice()[0].slice();
        const mem_ids = unsafe { hir_ptr.idsOf(cls.members) };
        let found_val: Held? = null;
        for (mid of mem_ids) {
            const mem = unsafe { hir_ptr.memberAt(mid) };
            if (mem.key.tag != .Name) return null;
            const mbytes = unsafe { hir_ptr.atomBytes(mem.key.atom) };
            const mside: ClassSide = if ((mem.flags & FLAG_STATIC) != 0) .Static else .Instance;
            const is_asked = bytesEql(mbytes, kbytes) && mside == side;
            if (mem.kind == .Method && !is_asked) continue;
            if (mem.kind != .Property) return null;
            if (is_asked) {
                if (mem.value == NONE_ID) {
                    found_val = Held.fromPrimitive(Constant{ tag: .Undefined });
                } else {
                    const v = _.findValueByItself(mem.value) ?? return null;
                    found_val = v;
                }
            }
        }
        if (v := found_val) return Values.single(v);
        return null;
    }

    fn valuesOfEntryOfMapWrittenHere(*_, callee: ExprId, call: HirCall): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name || mk.atom != KNOWN_GET) return null;
        const map_expr = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const mnode = unsafe { hir_ptr.exprAt(map_expr) };
        if (mnode.kind != .New) return null;
        const made = unsafe { hir_ptr.callAt(mnode.call_id) };
        const mcallee = unsafe { hir_ptr.skipTypeAssertions(made.callee) };
        const mcnode = unsafe { hir_ptr.exprAt(mcallee) };
        if (mcnode.kind != .Ident || mcnode.atom != KNOWN_MAP_CTOR || !unsafe { bound_ptr.isFreeExpr(mcallee) }) {
            return null;
        }
        const made_args = unsafe { hir_ptr.idsOf(made.args) };
        const call_args = unsafe { hir_ptr.idsOf(call.args) };
        if (made_args.len != 1 || call_args.len != 1) return null;
        const entries_expr = unsafe { hir_ptr.skipTypeAssertions(made_args[0]) };
        const enode = unsafe { hir_ptr.exprAt(entries_expr) };
        if (enode.kind != .Array) return null;
        let written = List<KeyExprEntry>{};
        for (entry_e of unsafe { hir_ptr.idsOf(enode.list) }) {
            const pair_node = unsafe { hir_ptr.exprAt(hir_ptr.skipTypeAssertions(entry_e)) };
            if (pair_node.kind != .Array) {
                let mw = written.sliceMut();
                let mi: usize = 0;
                while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                return null;
            }
            const pair_ids = unsafe { hir_ptr.idsOf(pair_node.list) };
            if (pair_ids.len != 2) {
                let mw = written.sliceMut();
                let mi: usize = 0;
                while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                return null;
            }
            const kv = _.valuesOf(pair_ids[0]) ?? return null;
            if (kv.len() != 1 || kv.slice()[0].tag != .Text) return null;
            const kb = wholeAscii(kv.slice()[0].text) ?? return null;
            written.push(KeyExprEntry{ key: ByteBuf.fromSlice(kb), expr: pair_ids[1] });
        }
        keepLastOfEachKey(*written);
        const asked_opt = _.valuesApartFromItself(call_args[0]);
        if (asked := asked_opt) {
            let all_ascii = true;
            for (a of asked.slice()) {
                if (a.tag != .Text || wholeAscii(a.text) == null) { all_ascii = false; break; }
            }
            if (all_ascii) {
                let out = DistinctHeld{};
                for (a of asked.slice()) {
                    const kb = wholeAscii(a.text) ?? continue;
                    let matched = false;
                    for (w of written.slice()) {
                        if (bytesEql(w.key.slice(), kb)) {
                            const vv = _.valuesOf(w.expr) ?? return null;
                            for (h of vv.slice()) out.add(h.cloneHeld());
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) out.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
                }
                let mw = written.sliceMut();
                let mi: usize = 0;
                while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                return out.all.cloneValues();
            }
        }
        let exprs = List<ExprId>{};
        for (w of written.slice()) exprs.push(w.expr);
        let mw = written.sliceMut();
        let mi: usize = 0;
        while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
        const vals = _.valuesOfAny(exprs.slice()) ?? return null;
        return withUndefined(vals);
    }

    fn valuesOfMember(*_, member: ExprId, chain: Chain): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const mk = unsafe { hir_ptr.memberKey(member) } ?? return null;
        const obj = unsafe { hir_ptr.memberObject(member) };
        if (_.has_stand_in && _.stand_in.has_property && mk.tag == .Name &&
            mk.atom == _.stand_in.property && unsafe { bound_ptr.symbolOfExpr(obj) } == _.stand_in.parameter)
        {
            _.has_met_stand_in = true;
            return Values.single(Held.fromText(callerUrlPlaceholder()));
        }
        if (v := _.valuesOfFieldOfClassWrittenHere(obj, mk)) return v;
        if (v := _.valuesOfArgumentAt(obj, mk)) return v;
        if (v := _.valuesOfFollowedMember(obj, mk, chain)) return v;
        return _.valuesOfField(member, obj, mk);
    }

    fn valuesOfArgumentAt(*_, object: ExprId, key: MemberKey): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        if (!_.followsAssignments()) return null;
        const obj = unsafe { hir_ptr.skipTypeAssertions(object) };
        const onode = unsafe { hir_ptr.exprAt(obj) };
        if (onode.kind != .Ident || onode.atom != KNOWN_ARGUMENTS) return null;
        if (unsafe { bound_ptr.symbolOfExpr(obj) } != NONE_ID) return null;
        let place: usize = 0;
        if (key.tag == .Name) {
            const b = unsafe { hir_ptr.atomBytes(key.atom) };
            place = parseDecimalUsize(b) ?? return null;
        } else if (key.tag == .Computed) {
            const cnode = unsafe { hir_ptr.exprAt(key.expr) };
            if (cnode.constant.tag != .Number || cnode.constant.num_val < 0.0) return null;
            place = @as(usize, @intFromFloat(cnode.constant.num_val));
        } else {
            return null;
        }
        const fn_id = findFunctionOfExpression(bound_ptr, obj) ?? return null;
        if (top := _.calls_in_progress.last()) {
            if (top.fn_id == fn_id) {
                const args = unsafe { hir_ptr.idsOf(top.args) };
                if (place >= args.len) return null;
                let saved = _.calls_in_progress.cloneList();
                _.calls_in_progress.truncate(_.calls_in_progress.len() - 1);
                const res = _.valuesOf(args[place]);
                _.calls_in_progress.~init();
                _.calls_in_progress = saved;
                return res;
            }
        }
        return null;
    }

    fn valuesOfFollowedMember(*_, object: ExprId, key: MemberKey, chain: Chain): Values? {
        const objects = _.valuesOf(object) ?? return null;
        const kr = _.keysOf(key);
        if (!kr.ok) return null;
        const res = if (kr.has_keys) _.readMember(objects.slice(), kr.keys.slice(), chain)
            else _.readMember(objects.slice(), null, chain);
        return res;
    }

    fn valuesOfField(*_, member: ExprId, object: ExprId, key: MemberKey): Values? {
        if (!_.follows_fields) return null;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        let mname = MemberName{};
        if (key.tag == .Name && key.atom != NONE_ID) {
            mname = MemberName.publicName(key.atom);
        } else if (key.tag == .PrivateName) {
            const p = unsafe { bound_ptr.privateNameOfRef(member) } ?? return null;
            mname = MemberName.privateName(p);
        } else {
            return null;
        }
        const members = unsafe { _.written_names.members(hir_ptr, bound_ptr) };
        const obj = unsafe { hir_ptr.skipTypeAssertions(object) };
        const onode = unsafe { hir_ptr.exprAt(obj) };
        let owner = FieldOwner{ tag: .AnyObject };
        if (onode.kind == .This) {
            owner = FieldOwner{ tag: .This };
        } else if (inst := _.findInstanceFamily(obj)) {
            owner = FieldOwner{ tag: .Instance, symbol: inst.first, class_id: inst.second };
        }
        const fam_opt: ClassId? = if (owner.tag == .This) unsafe { members.findFamilyAt(hir_ptr.exprAt(member).pos) }
            else if (owner.tag == .Instance) owner.class_id
            else null;
        const place = Place.field(mname, fam_opt, null);
        const ps = _.places_in_progress.slice();
        let pi: usize = 0;
        while (pi < ps.len) : (pi += 1) {
            if (ps[pi].place.eql(place)) {
                _.met_in_progress.meetPlace(pi);
                return Values.single(Held.fromItself(place));
            }
        }
        _.enterPlace(place, Values.empty());
        const vals_opt = _.valuesOfMembers(member, owner, mname, fam_opt);
        _.leavePlace();
        const vals = vals_opt ?? return null;
        if (closed := closeOverItself(place, vals.cloneValues())) {
            if (!closed.isEmpty()) return closed;
        }
        if (_.keeps_known_alternatives) {
            let kept = Values.empty();
            for (h of vals.slice()) {
                if (!((h.tag == .Itself || h.tag == .BelowItself) && h.place.eql(place))) {
                    kept.push(h.cloneHeld());
                }
            }
            if (!kept.isEmpty()) return kept;
        }
        return null;
    }

    fn findInstanceFamily(object: ExprId): ExprPair? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const sym = settledSymbol(hir_ptr, bound_ptr, object) ?? return null;
        const b = unsafe { bound_ptr.bindingAt(sym) };
        if (b.init_val.tag != .Expression) return null;
        const made = unsafe { hir_ptr.exprAt(hir_ptr.skipTypeAssertions(b.init_val.expr)) };
        if (made.kind != .New) return null;
        const call = unsafe { hir_ptr.callAt(made.call_id) };
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const cls = findClassNamedBy(hir_ptr, bound_ptr, callee) ?? return null;
        const members = unsafe { _.written_names.members(hir_ptr, bound_ptr) };
        const fam = unsafe { members.families_of_classes.get(@as(usize, cls)) } ?? cls;
        if (unsafe { members.hasReturningConstructor(fam) }) return null;
        return ExprPair{ first: sym, second: fam };
    }

    fn valuesOfMembers(
        *_,
        member: ExprId,
        owner: FieldOwner,
        name: MemberName,
        family: ClassId?,
    ): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const members = unsafe { _.written_names.members(hir_ptr, bound_ptr) };
        const priv_ref = unsafe { bound_ptr.privateNameOfRef(member) };
        const is_of_class_here = owner.tag == .This || owner.tag == .Class || priv_ref != null;
        let vals = DistinctHeld{};
        let is_only_written_here = is_of_class_here;
        const entries = unsafe { members.entries.slice() };
        for (entry of entries) {
            if (!entry.name.eql(name)) continue;
            if (fam := family) {
                if (entry.has_family && entry.family != fam) continue;
            }
            for (mid of entry.of_classes.slice()) {
                const declared = unsafe { hir_ptr.memberAt(mid) };
                const is_kept_flag = priv_ref != null || (declared.flags & FLAG_READONLY) != 0;
                if (declared.kind == .Property) {
                    is_only_written_here = is_only_written_here && is_kept_flag;
                    if (declared.value != NONE_ID) {
                        const init_v = _.valuesOfAlternative(declared.value) ?? return null;
                        for (h of init_v.slice()) vals.add(h.cloneHeld());
                    } else {
                        vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
                    }
                } else if (declared.kind == .Getter) {
                    const ret = _.valuesReturnedBy(declared.func, null) ?? return null;
                    for (h of ret.slice()) vals.add(h.cloneHeld());
                } else if (declared.kind == .Method && _.is_following_passed) {
                    if (is_of_class_here || entry.of_classes.len() == 1) {
                        vals.add(Held.fromFunction(declared.func));
                    }
                } else if (declared.kind == .Setter && _.is_following_passed) {
                    continue;
                } else {
                    return null;
                }
            }
            for (pp of entry.parameter_properties.slice()) {
                const passed = _.valuesPassedAtConstructions(pp.fn_id, pp.place) ?? return null;
                for (h of passed.slice()) vals.add(h.cloneHeld());
            }
            for (store of entry.stores.slice()) {
                const obj = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(store)) };
                const of_this = unsafe { hir_ptr.exprAt(obj).kind } == .This;
                is_only_written_here = is_only_written_here && (of_this || priv_ref != null);
                const p = unsafe { bound_ptr.parentOfExpr(_.outermostCastExpr(store)) };
                if (p.tag != .Expr) return null;
                const anode = unsafe { hir_ptr.exprAt(p.id) };
                if (anode.kind != .Assign || anode.rhs == NONE_ID) return null;
                const sv = _.valuesOfAlternative(anode.rhs) ?? return null;
                for (h of sv.slice()) vals.add(h.cloneHeld());
            }
        }
        const is_known = is_only_written_here || _.keeps_known_alternatives;
        const out = _.withElementsPushed(member, vals.all.cloneValues());
        if (is_known && !out.isEmpty()) return out;
        return null;
    }

    fn withElementsPushed(*_, member: ExprId, values: Values): Values {
        if (!_.followsAssignments()) return values;
        let has_list = false;
        for (h of values.slice()) {
            if (h.tag == .List || h.tag == .ListOf) { has_list = true; break; }
        }
        if (!has_list) return values;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const mk = unsafe { hir_ptr.memberKey(member) } ?? return values;
        const members = unsafe { _.written_names.members(hir_ptr, bound_ptr) };
        let pushed = DistinctHeld{};
        const calls = unsafe { members.callsOfAtom(KNOWN_PUSH) };
        for (c of calls) {
            const cnode = unsafe { hir_ptr.exprAt(c) };
            if (cnode.kind != .Call) continue;
            const call = unsafe { hir_ptr.callAt(cnode.call_id) };
            const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
            const list_expr = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
            const lmk = unsafe { hir_ptr.memberKey(list_expr) } ?? continue;
            if (lmk.tag != mk.tag || lmk.atom != mk.atom) continue;
            for (arg of unsafe { hir_ptr.idsOf(call.args) }) {
                const anode = unsafe { hir_ptr.exprAt(arg) };
                const held = if (anode.kind == .Spread) _.valuesOfElements(anode.lhs)
                    else _.valuesOfAlternative(arg);
                if (hv := held) {
                    for (h of hv.slice()) pushed.add(h.cloneHeld());
                }
            }
        }
        if (pushed.all.isEmpty()) return values;
        let all = DistinctHeld{};
        for (h of values.slice()) {
            if (h.tag == .List || h.tag == .ListOf) {
                let elems = Values.empty();
                if (h.tag == .List) {
                    for (slot of _.arena.tupleAt(h.list_id)) {
                        for (it of slot.slice()) elems.pushUnique(it.cloneHeld());
                    }
                } else {
                    for (it of _.arena.collectionAt(h.list_id)) elems.pushUnique(it.cloneHeld());
                }
                for (it of pushed.all.slice()) elems.pushUnique(it.cloneHeld());
                const cid = _.arena.allocCollection(elems);
                all.add(Held.fromListOf(cid));
            } else {
                all.add(h.cloneHeld());
            }
        }
        return all.all.cloneValues();
    }

    fn valuesPassedToConstructor(*_, name: ExprId): Values? {
        if (!_.follows_fields) return null;
        const bound_ptr = _.bound();
        const sym = unsafe { bound_ptr.symbolOfExpr(name) };
        if (sym == NONE_ID) return null;
        const b = unsafe { bound_ptr.bindingAt(sym) };
        if (b.init_val.tag != .Parameter) return null;
        const fn_id = findFunctionOfExpression(bound_ptr, name) ?? return null;
        return _.valuesPassedAtConstructions(fn_id, b.init_val.param_idx);
    }

    fn valuesPassedAtConstructions(*_, function: FnId, place: usize): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const finfo = unsafe { bound_ptr.fnInfoAt(function) };
        if (finfo.owner.tag != .Member) return null;
        const mem = unsafe { hir_ptr.memberAt(finfo.owner.id) };
        if (mem.kind != .Constructor) return null;
        const mowner = unsafe { bound_ptr.memberOwnerAt(finfo.owner.id) };
        if (mowner.tag != .Class) return null;
        const fnode = unsafe { hir_ptr.fnAt(function) };
        const params = unsafe { hir_ptr.idsOf(fnode.params) };
        if (place >= params.len) return null;
        const def_expr = unsafe { hir_ptr.paramAt(params[place]).default_expr };
        let passed = List<ExprId>{};
        if (def_expr != NONE_ID) passed.push(def_expr);
        // Scan all `new` expressions in file targeting this class
        const num_exprs = unsafe { hir_ptr.exprs.len() };
        let i: usize = 0;
        while (i < num_exprs) : (i += 1) {
            const node = unsafe { hir_ptr.exprAt(@as(ExprId, @intCast(i))) };
            if (node.kind != .New) continue;
            const call = unsafe { hir_ptr.callAt(node.call_id) };
            const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
            const cls = findClassNamedBy(hir_ptr, bound_ptr, callee) ?? continue;
            if (cls != mowner.id) continue;
            const args = unsafe { hir_ptr.idsOf(call.args) };
            let has_spread = false;
            let ai: usize = 0;
            while (ai <= place && ai < args.len) : (ai += 1) {
                if (unsafe { hir_ptr.exprAt(args[ai]).kind } == .Spread) {
                    has_spread = true;
                    break;
                }
            }
            if (has_spread) return null;
            if (place < args.len) passed.push(args[place]);
        }
        let vals = DistinctHeld{};
        for (arg of passed.slice()) {
            const hv = _.valuesOfAlternative(arg) ?? return null;
            for (h of hv.slice()) vals.add(h.cloneHeld());
        }
        if (vals.all.isEmpty()) return null;
        return vals.all.cloneValues();
    }

    fn readMember(*_, objects: []const Held, keys: ([]const ByteBuf)?, chain: Chain): Values? {
        let has_obj = false;
        for (o of objects) {
            if (o.tag == .Object) { has_obj = true; break; }
        }
        if (objects.len > MOST_VALUES_KEPT_FOR_READ || (keys == null && has_obj)) {
            _.has_read_kept_objects = true;
        }
        let vals = DistinctHeld{};
        for (obj of objects) {
            switch (obj.tag) {
                .Object => {
                    const read = _.readProperty(obj.expr_id, keys) ?? return null;
                    for (h of read.slice()) vals.add(h.cloneHeld());
                },
                .List => {
                    const slots = _.arena.tupleAt(obj.list_id);
                    const read = readPlace(slots, keys) ?? return null;
                    for (h of read.slice()) vals.add(h.cloneHeld());
                },
                .ListOf => {
                    const items = _.arena.collectionAt(obj.list_id);
                    for (h of items) vals.add(h.cloneHeld());
                    vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
                    if (ks := keys) {
                        let all_idx = true;
                        for (k of ks) {
                            if (parseDecimalUsize(k.slice()) == null) { all_idx = false; break; }
                        }
                        if (!all_idx) vals.add(Held{ tag: .Other });
                    }
                },
                .SetOf => {
                    const ks = keys ?? return null;
                    if (ks.len == 1 && bytesEql(ks[0].slice(), "size")) {
                        vals.add(Held{ tag: .Other });
                    } else {
                        return null;
                    }
                },
                .Os => {
                    const ks = keys ?? return null;
                    for (k of ks) {
                        vals.add(Held{ tag: .FunctionOfOs, atom: _.findAtom(k.slice()) });
                    }
                },
                .Process => {
                    const ks = keys ?? return null;
                    const read = _.readMemberOfProcess(ks) ?? return null;
                    for (h of read.slice()) vals.add(h.cloneHeld());
                },
                .ImportMeta => {
                    const ks = keys ?? return null;
                    if (ks.len != 1) return null;
                    const read = _.readImportMetaPath(ks[0].slice()) ?? return null;
                    for (h of read.slice()) vals.add(h.cloneHeld());
                },
                .Data => {
                    const ks = keys ?? return null;
                    if (ks.len != 1) return null;
                    vals.add(_.readDataFile(obj.atom, obj.data_place, ks[0].slice()));
                },
                .Url => {
                    const ks = keys ?? return null;
                    if (ks.len != 1) return null;
                    if (bytesEql(ks[0].slice(), "href")) {
                        vals.add(Held.fromText(hrefOf(obj.text)));
                    } else if (bytesEql(ks[0].slice(), "pathname") && !hasEscapesInUrl(obj.text)) {
                        vals.add(Held.fromText(obj.text.cloneText()));
                    } else {
                        return null;
                    }
                },
                .Resolved => {
                    const ks = keys ?? return null;
                    if (ks.len != 1) return null;
                    if (bytesEql(ks[0].slice(), "href")) {
                        vals.add(Held.fromResolved(obj.text.cloneText(), .Url));
                    } else if (bytesEql(ks[0].slice(), "pathname")) {
                        vals.add(Held.fromResolved(obj.text.cloneText(), .Path));
                    } else {
                        return null;
                    }
                },
                .Text => {
                    const ks = keys ?? return null;
                    const whole = wholeAscii(obj.text) ?? return null;
                    if (ks.len == 1 && bytesEql(ks[0].slice(), "length")) {
                        vals.add(Held.fromPrimitive(Constant{
                            tag: .Number,
                            num_val: @as(f64, @floatFromInt(whole.len)),
                        }));
                    } else {
                        return null;
                    }
                },
                .Primitive => {
                    if (obj.primitive.tag == .Undefined || obj.primitive.tag == .Null) {
                        if (chain != .No) {
                            vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
                        }
                    } else {
                        return null;
                    }
                },
                else => return null,
            }
        }
        return vals.all.cloneValues();
    }

    fn findAtom(bytes: []const u8): Atom {
        const hir_ptr = _.hir();
        const atoms = unsafe { hir_ptr.atoms.slice() };
        let i: usize = 0;
        while (i < atoms.len) : (i += 1) {
            if (bytesEql(atoms[i].text.slice(), bytes)) return @as(Atom, @intCast(i));
        }
        return NONE_ID;
    }

    fn readDataFile(*_, specifier: Atom, place: DataPlace, key: []const u8): Held {
        if (place.tag == .Namespace && bytesEql(key, "default")) {
            return Held.fromData(specifier, DataPlace{ tag: .Path, path: ByteBuf{} });
        }
        let path = ByteBuf{};
        if (place.tag == .Path && !place.path.isEmpty()) {
            path.appendSlice(place.path.slice());
            path.push(0);
        }
        path.appendSlice(key);
        const key_atom = _.findAtom(path.slice());
        unsafe { _.data_file_queries.record(specifier, key_atom); }
        if (entry := unsafe { _.inputs.lookupDataFile(specifier, path.slice()) }) {
            _.has_read_data_file = true;
            path.~init();
            return Held.fromText(Text.whole(entry.value_text.slice()));
        }
        return Held.fromData(specifier, DataPlace{ tag: .Path, path: path });
    }

    fn readImportMetaPath(key: []const u8): Values? {
        if (bytesEql(key, "dir") || bytesEql(key, "dirname")) {
            return Values.single(Held.fromText(Text{
                start: ByteBuf.fromSlice("."),
                has_end: false,
                origin: .OwnDirectory,
            }));
        }
        if (bytesEql(key, "url") || bytesEql(key, "filename") || bytesEql(key, "path")) {
            const own_file = _.spellOwnFile() ?? return null;
            const orig: TextOrigin = if (bytesEql(key, "url")) .OwnDirectoryUrl else .OwnDirectory;
            return Values.single(Held.fromText(Text{ start: own_file, has_end: false, origin: orig }));
        }
        return null;
    }

    fn readMemberOfProcess(keys: []const ByteBuf): Values? {
        let vals = DistinctHeld{};
        for (k of keys) {
            const ks = k.slice();
            if (bytesEql(ks, "platform")) {
                vals.add(Held.fromText(Text.whole("linux")));
            } else if (bytesEql(ks, "arch")) {
                vals.add(Held.fromText(Text.whole("x64")));
            } else {
                return null;
            }
        }
        return vals.all.cloneValues();
    }

    fn propertiesOf(*_, literal: ExprId): List<KeyExprEntry>? {
        const hir_ptr = _.hir();
        const node = unsafe { hir_ptr.exprAt(literal) };
        if (node.kind != .Object) return null;
        const prop_ids = unsafe { hir_ptr.idsOf(node.list) };
        let written = List<KeyExprEntry>{};
        for (pid of prop_ids) {
            const prop = unsafe { hir_ptr.propAt(pid) };
            if (prop.kind == .Setter && _.is_following_passed) continue;
            const ok = prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method ||
                (prop.kind == .Getter && _.is_following_passed);
            if (!ok) {
                let mw = written.sliceMut();
                let mi: usize = 0;
                while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                return null;
            }
            let key_buf = ByteBuf{};
            if (prop.key.tag == .Name && prop.key.atom != NONE_ID) {
                key_buf.appendSlice(unsafe { hir_ptr.atomBytes(prop.key.atom) });
            } else if (prop.key.tag == .Computed) {
                const kr = _.keysOf(MemberKey{ tag: .Computed, expr: prop.key.expr });
                if (!kr.ok || !kr.has_keys || kr.keys.len() != 1) {
                    key_buf.~init();
                    let mw = written.sliceMut();
                    let mi: usize = 0;
                    while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                    return null;
                }
                key_buf.appendSlice(kr.keys.slice()[0].slice());
            } else {
                key_buf.~init();
                let mw = written.sliceMut();
                let mi: usize = 0;
                while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                return null;
            }
            const ks = key_buf.slice();
            if (bytesEql(ks, "toString") || bytesEql(ks, "valueOf") || bytesEql(ks, "__proto__")) {
                key_buf.~init();
                let mw = written.sliceMut();
                let mi: usize = 0;
                while (mi < mw.len) : (mi += 1) { mw[mi].key.~init(); }
                return null;
            }
            written.push(KeyExprEntry{ key: key_buf, expr: prop.value });
        }
        keepLastOfEachKey(*written);
        for (su of _.findings.stored_under_keys.slice()) {
            if (su.literal == literal) {
                for (st of su.in_order.slice()) {
                    written.push(KeyExprEntry{ key: st.key.cloneBuf(), expr: st.expr });
                }
                break;
            }
        }
        return written;
    }

    fn valuesUnderKey(*_, literal: ExprId, key: []const u8): List<ExprId>? {
        const props = _.propertiesOf(literal) ?? return null;
        let out = List<ExprId>{};
        for (p of props.slice()) {
            if (bytesEql(p.key.slice(), key)) out.push(p.expr);
        }
        let mp = props.sliceMut();
        let mi: usize = 0;
        while (mi < mp.len) : (mi += 1) { mp[mi].key.~init(); }
        return out;
    }

    fn readProperty(*_, literal: ExprId, keys: ([]const ByteBuf)?): Values? {
        const ks = keys ?? return _.valuesOfAnyProperty(literal);
        let vals = DistinctHeld{};
        for (k of ks) {
            const under = _.valuesUnderKey(literal, k.slice()) ?? return null;
            if (under.isEmpty()) {
                vals.add(readAbsent(k.slice()));
            } else {
                for (expr_id of under.slice()) {
                    const pv = _.valuesOfAlternative(expr_id) ?? return null;
                    for (h of pv.slice()) vals.add(h.cloneHeld());
                }
            }
        }
        return vals.all.cloneValues();
    }

    fn valuesOfAnyProperty(*_, literal: ExprId): Values? {
        const props = _.propertiesOf(literal) ?? return null;
        let exprs = List<ExprId>{};
        for (p of props.slice()) exprs.push(p.expr);
        let mp = props.sliceMut();
        let mi: usize = 0;
        while (mi < mp.len) : (mi += 1) { mp[mi].key.~init(); }
        const vals = _.valuesOfAny(exprs.slice()) ?? return null;
        return withUndefined(vals);
    }

    fn payForStores(*_, followed_count: usize): bool {
        if (followed_count > @as(usize, _.stores_left)) return false;
        _.stores_left -= @as(u32, @intCast(followed_count));
        return true;
    }

    fn hasSpentHalf(): bool {
        const hir_ptr = _.hir();
        const rev = maxRevisitedExpressions(hir_ptr, unsafe { _.written_names.run_outs });
        return _.expressions_left < mostExpressionsFollowed(hir_ptr) / 2 ||
            _.texts_left < MOST_TEXTS_MADE / 2 ||
            _.revisits_left < rev / 2;
    }

    fn valuesOfAssignedObjects(*_, call: HirCall): Values? {
        if (!_.follows_fields || !_.keeps_known_alternatives) return null;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const holder = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const hnode = unsafe { hir_ptr.exprAt(holder) };
        if (hnode.kind != .Ident || hnode.atom != KNOWN_OBJECT || !unsafe { bound_ptr.isFreeExpr(holder) }) {
            return null;
        }
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        const args = unsafe { hir_ptr.idsOf(call.args) };
        if (_.is_following_passed && (mk.atom == KNOWN_FREEZE || bytesEql(mbytes, "seal") || bytesEql(mbytes, "preventExtensions"))) {
            if (args.len == 0) return null;
            return _.valuesOfAlternative(args[0]);
        }
        if (!bytesEql(mbytes, "assign")) return null;
        let vals = DistinctHeld{};
        for (arg of args) {
            const hv = _.valuesOfAlternative(arg) ?? return null;
            for (h of hv.slice()) {
                if (h.tag == .Object) vals.add(h.cloneHeld());
            }
        }
        if (vals.all.isEmpty()) return null;
        return vals.all.cloneValues();
    }

    fn valuesOfCall(*_, e: ExprId, call: HirCall): Values? {
        const hir_ptr = _.hir();
        if (containsU32(_.plain_calls.slice(), e)) {
            return _.valuesReturnedByCallee(call);
        }
        const left = _.expressions_left;
        if (lq := _.findListingOfObject(call)) {
            return _.valuesOfListing(lq.table, lq.listing);
        }
        if (call.chain != .No) return null;
        if (vals := _.valuesOfWalk(call)) return vals;
        if (vals := _.valuesOfAssignedObjects(call)) return vals;
        const callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        if (vals := _.valuesOfConversion(callee, call.args)) return vals;
        if (vals := _.valuesOfMethodOfText(callee, call.args)) return vals;
        if (vals := _.valuesOfEntryOfMapWrittenHere(callee, call)) return vals;
        if (vals := _.valuesOfMapMethod(callee, call.args)) return vals;
        if (mk := unsafe { hir_ptr.memberKey(callee) }) {
            if (mk.tag == .Name && mk.atom == KNOWN_PARSE) {
                if (vals := _.valuesOfNewUrl(call)) return vals;
            }
        }
        if (pf := _.findPathJoiningFunction(callee)) {
            const below = _.valuesOfPathBelowFolder(call.args, pf);
            if (below != null) return below;
            if (_.follows_key) return _.valuesOfPathBelowSomeFolder(call.args);
            return null;
        }
        if (vals := _.valuesOfPathMadeOfParts(callee, call.args)) return vals;
        if (vals := _.valuesOfPathConverted(callee, call.args)) return vals;
        if (shortened := _.findShortenedPath(callee, call.args)) {
            let up: [1]ByteBuf = [ ByteBuf.fromSlice("..") ];
            const res = _.valuesOfPathBelow(shortened, up[0..1]);
            up[0].~init();
            return res;
        }
        if (mk := unsafe { hir_ptr.memberKey(callee) }) {
            if (mk.tag == .Name && mk.atom == KNOWN_JOIN) {
                const list_expr = unsafe { hir_ptr.memberObject(callee) };
                if (lists := _.valuesOf(list_expr)) {
                    let all_lists = true;
                    for (h of lists.slice()) {
                        if (h.tag != .List) { all_lists = false; break; }
                    }
                    if (all_lists) return _.valuesOfJoinedLists(lists.slice(), call.args);
                }
            }
        }
        const is_name = unsafe { hir_ptr.exprAt(callee).kind } == .Ident;
        if (_.has_revisited && is_name && left != 0 && _.expressions_left == left) {
            * = insertUniqueU32(*_.plain_calls, e);
        }
        return _.valuesReturnedByCallee(call);
    }

    fn valuesReturnedByCallee(*_, call: HirCall): Values? {
        const callee = unsafe { _.hir().skipTypeAssertions(call.callee) };
        const callees = _.valuesOf(callee) ?? return null;
        let vals = DistinctHeld{};
        for (c of callees.slice()) {
            if (c.tag == .Function) {
                const ret = _.valuesReturnedBy(c.fn_id, call.args) ?? return null;
                for (h of ret.slice()) vals.add(h.cloneHeld());
            } else if (c.tag == .FunctionOfOs) {
                const ret = _.valuesReturnedByFunctionOfOs(c.atom) ?? return null;
                for (h of ret.slice()) vals.add(h.cloneHeld());
            } else {
                return null;
            }
        }
        return vals.all.cloneValues();
    }

    fn valuesOfPathMadeOfParts(*_, callee: ExprId, args: IdList): Values? {
        const hir_ptr = _.hir();
        const func = _.findExportOfPath(callee) ?? return null;
        const fname = unsafe { hir_ptr.atomBytes(func) };
        const arg_ids = unsafe { hir_ptr.idsOf(args) };
        if (arg_ids.len == 2 && bytesEql(fname, "relative")) {
            if (_.needsNoContentsProof() && _.namesWorkingDirectory(arg_ids[0])) {
                return _.valuesOf(arg_ids[1]);
            }
            return null;
        }
        if (arg_ids.len != 1) return null;
        const only = unsafe { hir_ptr.skipTypeAssertions(arg_ids[0]) };
        if (bytesEql(fname, "dirname")) {
            let up: [1]ByteBuf = [ ByteBuf.fromSlice("..") ];
            const res = _.valuesOfPathBelow(only, up[0..1]);
            up[0].~init();
            return res;
        }
        if (bytesEql(fname, "format")) {
            const onode = unsafe { hir_ptr.exprAt(only) };
            if (onode.kind != .Object) return null;
            let folder_e: ExprId = NONE_ID;
            let base_e: ExprId = NONE_ID;
            for (pid of unsafe { hir_ptr.idsOf(onode.list) }) {
                const prop = unsafe { hir_ptr.propAt(pid) };
                if ((prop.kind != .Init && prop.kind != .Shorthand) || prop.key.tag != .Name) return null;
                const kb = unsafe { hir_ptr.atomBytes(prop.key.atom) };
                if (bytesEql(kb, "dir")) folder_e = prop.value
                else if (bytesEql(kb, "base")) base_e = prop.value
                else return null;
            }
            if (folder_e == NONE_ID || base_e == NONE_ID) return null;
            const bvals = _.valuesOf(base_e) ?? return null;
            let names = List<ByteBuf>{};
            for (h of bvals.slice()) {
                if (h.tag == .Text && !h.text.has_end && !h.text.startsAtOwnDirectory()) {
                    names.push(h.text.start.cloneBuf());
                } else {
                    let mn = names.sliceMut();
                    let mi: usize = 0;
                    while (mi < mn.len) : (mi += 1) { mn[mi].~init(); }
                    return null;
                }
            }
            const res = _.valuesOfPathBelow(folder_e, names.slice());
            let mn = names.sliceMut();
            let mi: usize = 0;
            while (mi < mn.len) : (mi += 1) { mn[mi].~init(); }
            return res;
        }
        return null;
    }

    fn valuesOfPathConverted(*_, callee: ExprId, args: IdList): Values? {
        if (!_.followsAssignments() || _.folder != .OfFile) return null;
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const arg_ids = unsafe { hir_ptr.idsOf(args) };
        if (arg_ids.len != 1) return null;
        const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
        if (!bytesEql(mbytes, "from")) return null;
        const buf_expr = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const bnode = unsafe { hir_ptr.exprAt(buf_expr) };
        if (bnode.kind != .Ident || !unsafe { bound_ptr.isFreeExpr(buf_expr) }) return null;
        if (!bytesEql(unsafe { hir_ptr.atomBytes(bnode.atom) }, "Buffer")) return null;
        const texts = _.valuesOf(arg_ids[0]) ?? return null;
        let out = Values.empty();
        for (h of texts.slice()) {
            if (h.tag == .Text && h.text.startsAtOwnDirectory()) out.push(h.cloneHeld());
        }
        if (out.isEmpty()) return null;
        return out;
    }

    fn findShortenedPath(callee: ExprId, args: IdList): ExprId? {
        if (!_.needsNoContentsProof()) return null;
        const hir_ptr = _.hir();
        const arg_ids = unsafe { hir_ptr.idsOf(args) };
        if (arg_ids.len != 1) return null;
        const sep = unsafe { hir_ptr.exprAt(arg_ids[0]) };
        const is_slash = _.namesPathSeparator(arg_ids[0]) ||
            (sep.constant.tag == .String && bytesEql(unsafe { hir_ptr.atomBytes(sep.constant.atom_val) }, "/"));
        if (!is_slash) return null;
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name || mk.atom != KNOWN_JOIN) return null;
        const cut_expr = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
        const cut_node = unsafe { hir_ptr.exprAt(cut_expr) };
        if (cut_node.kind != .Call) return null;
        const cut_call = unsafe { hir_ptr.callAt(cut_node.call_id) };
        const cut_args = unsafe { hir_ptr.idsOf(cut_call.args) };
        if (cut_args.len != 2) return null;
        const a0 = unsafe { hir_ptr.exprAt(cut_args[0]) };
        const a1 = unsafe { hir_ptr.exprAt(cut_args[1]) };
        if (a0.constant.tag != .Number || a0.constant.num_val != 0.0) return null;
        if (a1.constant.tag != .Number || a1.constant.num_val != -1.0) return null;
        const cmk = unsafe { hir_ptr.memberKey(hir_ptr.skipTypeAssertions(cut_call.callee)) } ?? return null;
        if (cmk.tag != .Name || cmk.atom != KNOWN_SLICE) return null;
        const parts_expr = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(hir_ptr.skipTypeAssertions(cut_call.callee))) };
        const pnode = unsafe { hir_ptr.exprAt(parts_expr) };
        if (pnode.kind != .Call) return null;
        const pcall = unsafe { hir_ptr.callAt(pnode.call_id) };
        const pmk = unsafe { hir_ptr.memberKey(hir_ptr.skipTypeAssertions(pcall.callee)) } ?? return null;
        if (pmk.tag != .Name || pmk.atom != KNOWN_SPLIT) return null;
        return unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(hir_ptr.skipTypeAssertions(pcall.callee))) };
    }

    fn valuesOfPathBelow(*_, folder: ExprId, names: []const ByteBuf): Values? {
        const skips_unknown = _.needsNoContentsProof();
        let folders = Values.empty();
        if (own_file := _.findOwnFile(folder)) {
            folders.push(Held.fromText(own_file));
        } else {
            const fv = _.valuesOf(folder) ?? return null;
            folders.~init();
            folders = fv;
        }
        let vals = DistinctHeld{};
        for (h of folders.slice()) {
            let text_ok = false;
            if (h.tag == .Text && h.text.origin == .OwnDirectory && !h.text.has_end) {
                text_ok = true;
            } else if (h.tag == .Resolved && !h.text.has_end && bytesHasPrefix(h.text.start.slice(), "./")) {
                text_ok = true;
            }
            if (!text_ok) {
                if (skips_unknown) continue;
                return null;
            }
            const raw = h.text.start.slice();
            const stripped = if (bytesHasPrefix(raw, "./")) raw[2..raw.len]
                else if (bytesHasPrefix(raw, ".")) raw[1..raw.len]
                else raw;
            for (name of names) {
                const joined_opt = joinRelativePosixPath(stripped, name.slice());
                if (joined_opt == null) {
                    if (skips_unknown) continue;
                    return null;
                }
                let joined = joined_opt.?;
                let start = ByteBuf.fromSlice(".");
                if (!joined.isEmpty()) {
                    if (joined.slice()[0] != '/') start.push('/');
                    start.appendSlice(joined.slice());
                }
                joined.~init();
                vals.add(Held.fromText(Text{
                    start: start,
                    has_end: false,
                    origin: .OwnDirectory,
                }));
            }
        }
        if (vals.all.isEmpty()) return null;
        return vals.all.cloneValues();
    }

    fn isOsModule(specifier: Atom): bool {
        const b = unsafe { _.hir().atomBytes(specifier) };
        return bytesEql(b, "os") || bytesEql(b, "node:os");
    }

    fn valuesReturnedByFunctionOfOs(name: Atom): Values? {
        const b = unsafe { _.hir().atomBytes(name) };
        if (bytesEql(b, "platform") || bytesEql(b, "arch")) {
            let ks: [1]ByteBuf = [ ByteBuf.fromSlice(b) ];
            const res = _.readMemberOfProcess(ks[0..1]);
            ks[0].~init();
            return res;
        }
        return null;
    }

    fn findExportOfPath(e: ExprId): Atom? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const mk = unsafe { hir_ptr.memberKey(e) } ?? return null;
        if (mk.tag != .Name || mk.atom == NONE_ID) return null;
        const obj = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(e)) };
        const onode = unsafe { hir_ptr.exprAt(obj) };
        if (onode.kind == .Ident) {
            if (onode.atom == KNOWN_PATH || onode.atom == KNOWN_NODE_PATH || onode.atom == KNOWN_POSIX) {
                return mk.atom;
            }
            const sym = unsafe { bound_ptr.symbolOfExpr(obj) };
            if (sym != NONE_ID) {
                const b = unsafe { bound_ptr.bindingAt(sym) };
                if (b.kind == .Import && b.init_val.tag == .Import) {
                    const spec = unsafe { hir_ptr.atomBytes(b.init_val.specifier) };
                    for (pm of PATH_MODULES) {
                        if (bytesEql(spec, pm)) return mk.atom;
                    }
                }
            }
        }
        return null;
    }

    fn findPathJoiningFunction(callee: ExprId): PathFunction? {
        const func = _.findExportOfPath(callee) ?? return null;
        const b = unsafe { _.hir().atomBytes(func) };
        if (bytesEql(b, "join") || bytesEql(b, "normalize")) return .Join;
        if (bytesEql(b, "resolve")) return .Resolve;
        return null;
    }

    fn namesOwnUrl(e: ExprId): bool {
        return _.folder == .OfFile && readsImportMetaUrl(_.hir(), e);
    }

    fn valuesOfNewUrl(*_, call: HirCall): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        let callee = unsafe { hir_ptr.skipTypeAssertions(call.callee) };
        if (mk := unsafe { hir_ptr.memberKey(callee) }) {
            if (mk.tag == .Name && mk.atom == KNOWN_PARSE) {
                callee = unsafe { hir_ptr.skipTypeAssertions(hir_ptr.memberObject(callee)) };
            }
        }
        const cnode = unsafe { hir_ptr.exprAt(callee) };
        if (cnode.kind != .Ident || !unsafe { bound_ptr.isFreeExpr(callee) }) return null;
        if (!bytesEql(unsafe { hir_ptr.atomBytes(cnode.atom) }, "URL")) return null;
        const args = unsafe { hir_ptr.idsOf(call.args) };
        if (args.len == 0 || args.len > 2) return null;
        if (unsafe { hir_ptr.exprAt(args[0]).kind } == .Spread) return null;
        if (args.len == 2 && unsafe { hir_ptr.exprAt(args[1]).kind } == .Spread) return null;
        const written_raw = _.valuesApartFromItself(args[0]) ?? someText();
        let written = Values.empty();
        for (h of written_raw.slice()) {
            if (_.trusts_import_meta && h.tag == .Primitive && h.primitive.tag == .Undefined) continue;
            written.push(h.cloneHeld());
        }
        if (args.len == 1) {
            let out = Values.empty();
            for (h of written.slice()) {
                if (h.tag == .Resolved && (h.resolved_form == .Url || h.resolved_form == .Bare)) {
                    out.push(Held.fromResolved(h.text.cloneText(), .Url));
                } else if (h.tag == .Url) {
                    out.push(h.cloneHeld());
                } else if (h.tag == .Text) {
                    const p = pathInOwnUrl(h.text) ?? return null;
                    out.push(Held.fromUrl(p));
                } else {
                    return null;
                }
            }
            return out;
        }
        const base = args[1];
        let folders = List<ByteBuf>{};
        if (_.namesOwnUrl(base)) {
            folders.push(ByteBuf.fromSlice("./"));
        } else {
            const fb = _.foldersOfUrls(base) ?? return null;
            folders.~init();
            folders = fb;
        }
        if (!_.payForPairs(folders.len(), written.len())) {
            let mf = folders.sliceMut();
            let mi: usize = 0;
            while (mi < mf.len) : (mi += 1) { mf[mi].~init(); }
            return null;
        }
        let out = Values.empty();
        for (f of folders.slice()) {
            for (h of written.slice()) {
                if (h.tag == .Text) {
                    const name_opt = nameFromUrlOfFolder(f.slice(), h.text);
                    if (name_opt == null) {
                        let mf = folders.sliceMut();
                        let mi: usize = 0;
                        while (mi < mf.len) : (mi += 1) { mf[mi].~init(); }
                        return null;
                    }
                    const name = name_opt.?;
                    out.push(Held.fromUrl(fromOwnDirectory(name)));
                } else if (h.tag == .Url) {
                    out.push(h.cloneHeld());
                } else if (h.tag == .Resolved && h.resolved_form == .Url) {
                    out.push(Held.fromResolved(h.text.cloneText(), .Url));
                } else {
                    let mf = folders.sliceMut();
                    let mi: usize = 0;
                    while (mi < mf.len) : (mi += 1) { mf[mi].~init(); }
                    return null;
                }
            }
        }
        let mf = folders.sliceMut();
        let mi: usize = 0;
        while (mi < mf.len) : (mi += 1) { mf[mi].~init(); }
        return out;
    }

    fn foldersOfUrls(*_, base: ExprId): List<ByteBuf>? {
        const bases = _.valuesOf(base) ?? return null;
        let out = List<ByteBuf>{};
        for (h of bases.slice()) {
            if (h.tag == .Primitive && (h.primitive.tag == .Undefined || h.primitive.tag == .Null)) continue;
            let text_opt: Text? = null;
            if (h.tag == .Url) {
                text_opt = h.text.cloneText();
            } else if (h.tag == .Resolved && h.resolved_form == .Url) {
                text_opt = h.text.cloneText();
            } else if (h.tag == .Text) {
                text_opt = pathInOwnUrl(h.text);
            }
            if (t := text_opt) {
                if (!t.has_end) {
                    if (end := bytesLastIndexOf(t.start.slice(), "/")) {
                        out.push(ByteBuf.fromSlice(t.start.slice()[0..(end + 1)]));
                        t.~init();
                        continue;
                    }
                }
                t.~init();
            }
            if (!_.keeps_known_alternatives) {
                let mo = out.sliceMut();
                let mi: usize = 0;
                while (mi < mo.len) : (mi += 1) { mo[mi].~init(); }
                return null;
            }
        }
        return out;
    }

    fn valuesOfMethodOfText(*_, callee: ExprId, args: IdList): Values? {
        const hir_ptr = _.hir();
        const mk = unsafe { hir_ptr.memberKey(callee) } ?? return null;
        if (mk.tag != .Name) return null;
        const method = unsafe { hir_ptr.atomBytes(mk.atom) };
        const is_known = bytesEql(method, "trim") || bytesEql(method, "trimStart") ||
            bytesEql(method, "trimEnd") || bytesEql(method, "toLowerCase") ||
            bytesEql(method, "toUpperCase") || bytesEql(method, "concat") ||
            bytesEql(method, "replace") || bytesEql(method, "replaceAll") ||
            bytesEql(method, "slice") || bytesEql(method, "substring");
        if (!is_known) return null;
        const obj = unsafe { hir_ptr.memberObject(callee) };
        const texts = _.valuesOf(obj) ?? return null;
        if (texts.isEmpty()) return null;
        for (h of texts.slice()) {
            if (h.tag != .Text) return null;
        }
        const arg_ids = unsafe { hir_ptr.idsOf(args) };
        let given = List<Values>{};
        let ai: usize = 0;
        while (ai < arg_ids.len) : (ai += 1) {
            if (unsafe { hir_ptr.exprAt(arg_ids[ai]).kind } == .Spread) {
                let mg = given.sliceMut();
                let mi: usize = 0;
                while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                return null;
            }
            const is_part = bytesEql(method, "concat") ||
                (_.keeps_known_alternatives && ai == 1 && (bytesEql(method, "replace") || bytesEql(method, "replaceAll")));
            if (is_part) {
                given.push(_.valuesApartFromItself(arg_ids[ai]) ?? someText());
            } else {
                const v_opt = _.valuesOf(arg_ids[ai]);
                if (v_opt == null) {
                    let mg = given.sliceMut();
                    let mi: usize = 0;
                    while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                    return null;
                }
                given.push(v_opt.?);
            }
        }
        if (bytesEql(method, "concat")) {
            let parts = List<Values>{};
            parts.push(texts.cloneValues());
            for (g of given.slice()) {
                for (h of g.slice()) {
                    if (h.tag != .Text && h.tag != .Primitive) {
                        let mg = given.sliceMut();
                        let mi: usize = 0;
                        while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                        let mp = parts.sliceMut();
                        mi = 0;
                        while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
                        return null;
                    }
                }
                parts.push(g.cloneValues());
            }
            const res = _.joinParts(parts.slice());
            let mg = given.sliceMut();
            let mi: usize = 0;
            while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
            let mp = parts.sliceMut();
            mi = 0;
            while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
            return res;
        }
        let single_args = List<Held>{};
        for (g of given.slice()) {
            if (g.len() != 1) {
                let mg = given.sliceMut();
                let mi: usize = 0;
                while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                let ms = single_args.sliceMut();
                mi = 0;
                while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
                return null;
            }
            single_args.push(g.slice()[0].cloneHeld());
        }
        let out = DistinctHeld{};
        for (h of texts.slice()) {
            if (_.folder == .OfCaller && bytesContainsByte(h.text.start.slice(), 0)) {
                let mg = given.sliceMut();
                let mi: usize = 0;
                while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                let ms = single_args.sliceMut();
                mi = 0;
                while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
                return null;
            }
            if (rep := replaceByUnknown(h.text, method, single_args.slice())) {
                out.add(Held.fromText(rep));
                continue;
            }
            if (h.text.startsAtOwnDirectory()) {
                const sub_opt = callMethodOfPathBelowOwnDirectory(h.text, method, single_args.slice());
                if (sub_opt == null) {
                    let mg = given.sliceMut();
                    let mi: usize = 0;
                    while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                    let ms = single_args.sliceMut();
                    mi = 0;
                    while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
                    return null;
                }
                out.add(Held.fromText(sub_opt.?));
                continue;
            }
            const whole_opt = wholeAscii(h.text);
            if (whole_opt == null) {
                let mg = given.sliceMut();
                let mi: usize = 0;
                while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                let ms = single_args.sliceMut();
                mi = 0;
                while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
                return null;
            }
            const made_opt = callMethodOfText(whole_opt.?, method, single_args.slice());
            if (made_opt == null) {
                let mg = given.sliceMut();
                let mi: usize = 0;
                while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
                let ms = single_args.sliceMut();
                mi = 0;
                while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
                return null;
            }
            out.add(Held.fromText(Text{ start: made_opt.?, has_end: false, origin: .Written }));
        }
        let mg = given.sliceMut();
        let mi: usize = 0;
        while (mi < mg.len) : (mi += 1) { mg[mi].~init(); }
        let ms = single_args.sliceMut();
        mi = 0;
        while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
        return out.all.cloneValues();
    }

    fn valuesOfConversion(*_, callee: ExprId, args: IdList): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const arg_ids = unsafe { hir_ptr.idsOf(args) };
        if (mk := unsafe { hir_ptr.memberKey(callee) }) {
            if (mk.tag == .Name && arg_ids.len == 0) {
                const mbytes = unsafe { hir_ptr.atomBytes(mk.atom) };
                if (bytesEql(mbytes, "toString") || bytesEql(mbytes, "toJSON") || bytesEql(mbytes, "trim")) {
                    const is_trim = bytesEql(mbytes, "trim");
                    const is_of_text = !bytesEql(mbytes, "toJSON");
                    const obj = unsafe { hir_ptr.memberObject(callee) };
                    const vals = _.valuesOf(obj) ?? return null;
                    let out = Values.empty();
                    for (h of vals.slice()) {
                        if (h.tag == .Url && !is_trim) {
                            out.push(Held.fromText(hrefOf(h.text)));
                        } else if (h.tag == .Resolved && is_of_text) {
                            out.push(h.cloneHeld());
                        } else if (h.tag == .Text && is_of_text && !isChangedByTrim(h.text)) {
                            out.push(h.cloneHeld());
                        } else {
                            return null;
                        }
                    }
                    return out;
                }
            }
        }
        if (arg_ids.len != 1) return null;
        const cnode = unsafe { hir_ptr.exprAt(callee) };
        if (cnode.kind == .Ident && cnode.atom == KNOWN_STRING && unsafe { bound_ptr.isFreeExpr(callee) }) {
            const vals = _.valuesOf(arg_ids[0]) ?? return null;
            let all_text = true;
            for (h of vals.slice()) {
                if (h.tag != .Text) { all_text = false; break; }
            }
            if (all_text) return vals;
            return textsOfAnswers(vals.slice());
        }
        if (mk := unsafe { hir_ptr.memberKey(callee) }) {
            if (mk.tag == .Name) {
                const fname = unsafe { hir_ptr.atomBytes(mk.atom) };
                if (bytesEql(fname, "fileURLToPath")) {
                    const vals = _.valuesOf(arg_ids[0]) ?? return null;
                    let out = Values.empty();
                    for (h of vals.slice()) {
                        if (h.tag == .Resolved && h.resolved_form == .Url) {
                            out.push(Held.fromResolved(h.text.cloneText(), .Path));
                        } else if (h.tag == .Url) {
                            out.push(Held.fromText(h.text.cloneText()));
                        } else if (h.tag == .Text) {
                            const p = pathInOwnUrl(h.text) ?? return null;
                            out.push(Held.fromText(p));
                        } else {
                            return null;
                        }
                    }
                    return out;
                }
                if (bytesEql(fname, "pathToFileURL")) {
                    const vals = _.valuesOf(arg_ids[0]) ?? return null;
                    let out = Values.empty();
                    for (h of vals.slice()) {
                        if (h.tag == .Resolved && h.resolved_form == .Path) {
                            out.push(Held.fromResolved(h.text.cloneText(), .Url));
                        } else if (h.tag == .Text && h.text.origin == .OwnDirectory) {
                            out.push(Held.fromUrl(h.text.cloneText()));
                        } else {
                            return null;
                        }
                    }
                    return out;
                }
                if (bytesEql(fname, "dirname")) {
                    const vals = _.valuesOf(arg_ids[0]) ?? return null;
                    let out = Values.empty();
                    for (h of vals.slice()) {
                        if (h.tag == .Text) {
                            const f = folderOfPath(h.text) ?? return null;
                            out.push(Held.fromText(f));
                        } else {
                            return null;
                        }
                    }
                    return out;
                }
            }
        }
        return null;
    }

    fn valuesOfPathBelowFolder(*_, args: IdList, function: PathFunction): Values? {
        const arg_ids = unsafe { _.hir().idsOf(args) };
        if (arg_ids.len == 0) return null;
        const first_vals = _.valuesOf(arg_ids[0]) ?? return null;
        let paths = List<Text>{};
        const skips_unknown = _.needsNoContentsProof();
        for (h of first_vals.slice()) {
            if (h.tag != .Text || h.text.origin != .OwnDirectory) {
                if (skips_unknown) continue;
                let mp = paths.sliceMut();
                let mi: usize = 0;
                while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
                return null;
            }
            const raw = h.text.start.slice();
            const sub = if (bytesEql(raw, ".")) ""
                else if (bytesHasPrefix(raw, "./")) raw[2..raw.len]
                else {
                    if (skips_unknown) continue;
                    let mp = paths.sliceMut();
                    let mi: usize = 0;
                    while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
                    return null;
                };
            paths.push(Text{
                start: ByteBuf.fromSlice(sub),
                has_end: h.text.has_end,
                end: h.text.end.cloneBuf(),
                origin: .OwnDirectory,
            });
        }
        if (paths.isEmpty()) return null;
        let ai: usize = 1;
        while (ai < arg_ids.len) : (ai += 1) {
            const segs = _.valuesApartFromItself(arg_ids[ai]) ?? someText();
            if (!_.payForPairs(paths.len(), segs.len())) {
                let mp = paths.sliceMut();
                let mi: usize = 0;
                while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
                return null;
            }
            let next_paths = List<Text>{};
            for (p of paths.slice()) {
                for (s of segs.slice()) {
                    if (s.tag != .Text) continue;
                    if (s.text.startsAtOwnDirectory()) continue;
                    if (!p.has_end && !s.text.has_end) {
                        if (joined := joinRelativePosixPath(p.start.slice(), s.text.start.slice())) {
                            next_paths.push(Text{
                                start: joined,
                                has_end: false,
                                origin: .OwnDirectory,
                            });
                        }
                    } else {
                        let copy_p = p.cloneText();
                        if (!copy_p.has_end && !copy_p.start.isEmpty()) copy_p.start.push('/');
                        copy_p.push(s.text);
                        next_paths.push(copy_p);
                    }
                }
            }
            let mp = paths.sliceMut();
            let mi: usize = 0;
            while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
            paths.~init();
            paths = next_paths;
            if (paths.isEmpty()) return null;
        }
        * = function;
        let out = DistinctHeld{};
        for (p of paths.slice()) {
            let final_start = ByteBuf.fromSlice(".");
            if (!p.start.isEmpty()) {
                if (p.start.slice()[0] != '/') final_start.push('/');
                final_start.appendSlice(p.start.slice());
            }
            out.add(Held.fromText(Text{
                start: final_start,
                has_end: p.has_end,
                end: p.end.cloneBuf(),
                origin: .OwnDirectory,
            }));
        }
        let mp = paths.sliceMut();
        let mi: usize = 0;
        while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
        return out.all.cloneValues();
    }

    fn valuesOfPathBelowSomeFolder(*_, args: IdList): Values? {
        const arg_ids = unsafe { _.hir().idsOf(args) };
        if (arg_ids.len == 0) return null;
        const last_vals = _.valuesApartFromItself(arg_ids[arg_ids.len - 1]) ?? return null;
        let out = DistinctHeld{};
        for (h of last_vals.slice()) {
            if (h.tag != .Text) return null;
            const raw = if (h.text.has_end) h.text.end.slice() else h.text.start.slice();
            let seg = raw;
            if (slash := bytesLastIndexOf(raw, "/")) {
                seg = raw[(slash + 1)..raw.len];
            }
            let all_dots = seg.len > 0;
            for (b of seg) {
                if (b != '.') { all_dots = false; break; }
            }
            const end_buf = if (all_dots) ByteBuf{} else ByteBuf.fromSlice(seg);
            out.add(Held.fromText(Text{
                start: ByteBuf{},
                has_end: true,
                end: end_buf,
                origin: .Written,
            }));
        }
        return out.all.cloneValues();
    }

    fn valuesOfJoinedLists(*_, lists: []const Held, args: IdList): Values? {
        const arg_ids = unsafe { _.hir().idsOf(args) };
        let seps = if (arg_ids.len > 0) (_.valuesOf(arg_ids[0]) ?? return null)
            else Values.single(Held.fromText(Text.whole(",")));
        for (s of seps.slice()) {
            if (s.tag != .Text) return null;
        }
        let out = DistinctHeld{};
        for (list_h of lists) {
            if (list_h.tag != .List) return null;
            const slots = _.arena.tupleAt(list_h.list_id);
            let parts = List<Values>{};
            let si: usize = 0;
            while (si < slots.len) : (si += 1) {
                if (si > 0) parts.push(seps.cloneValues());
                let part = DistinctHeld{};
                for (item of slots[si].slice()) {
                    if (item.tag == .Primitive && (item.primitive.tag == .Undefined || item.primitive.tag == .Null)) {
                        part.add(Held.fromText(Text.whole("")));
                    } else if (item.tag == .Text || item.tag == .Primitive) {
                        part.add(item.cloneHeld());
                    } else {
                        let mp = parts.sliceMut();
                        let mi: usize = 0;
                        while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
                        return null;
                    }
                }
                parts.push(part.all.cloneValues());
            }
            const joined = _.joinParts(parts.slice());
            let mp = parts.sliceMut();
            let mi: usize = 0;
            while (mi < mp.len) : (mi += 1) { mp[mi].~init(); }
            const jv = joined ?? return null;
            for (h of jv.slice()) out.add(h.cloneHeld());
        }
        return out.all.cloneValues();
    }

    fn valuesYieldedBy(*_, generator: FnId): Values? {
        let ys = List<YieldEntry>{};
        unsafe { _.written_names.yieldsOf(_.hir(), _.bound(), generator, *ys); }
        let elems = DistinctHeld{};
        for (y of ys.slice()) {
            const held = if (y.star) _.valuesOfElements(y.value) else _.valuesOfAlternative(y.value);
            if (hv := held) {
                for (h of hv.slice()) elems.add(h.cloneHeld());
            }
        }
        if (elems.all.isEmpty()) return null;
        const cid = _.arena.allocCollection(elems.all.cloneValues());
        return Values.single(Held.fromListOf(cid));
    }

    fn valuesReturnedBy(*_, function: FnId, arguments: IdList?): Values? {
        const hir_ptr = _.hir();
        const bound_ptr = _.bound();
        const fnode = unsafe { hir_ptr.fnAt(function) };
        if ((fnode.flags & FLAG_GENERATOR) != 0 && _.followsAssignments()) {
            return _.valuesYieldedBy(function);
        }
        if ((fnode.flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) return null;
        const in_prog = _.functions_in_progress.slice();
        let fi: usize = 0;
        while (fi < in_prog.len) : (fi += 1) {
            if (in_prog[fi] == function) {
                if (fi < _.met_in_progress.function_depth) _.met_in_progress.function_depth = fi;
                return null;
            }
        }
        _.functions_in_progress.push(function);
        let hidden = List<CallInProgress>{};
        if (arguments == null) {
            hidden = _.calls_in_progress.cloneList();
            _.calls_in_progress.clear();
        }
        const depth_before = _.calls_in_progress.len();
        if (args := arguments) {
            _.calls_in_progress.push(CallInProgress{ fn_id: function, args: args });
        }
        let result: Values? = null;
        if (fnode.body_expr != NONE_ID) {
            result = _.valuesOf(fnode.body_expr);
        } else {
            const info = unsafe { bound_ptr.fnInfoAt(function) };
            const rets = unsafe { bound_ptr.idsOf(info.returns) };
            let vals = DistinctHeld{};
            let ok = true;
            for (rstmt of rets) {
                const st = unsafe { hir_ptr.stmtAt(rstmt) };
                if (st.kind != .Return) { ok = false; break; }
                if (st.expr != NONE_ID) {
                    const rv_opt = _.valuesOf(st.expr);
                    if (rv_opt == null) { ok = false; break; }
                    for (h of rv_opt.?.slice()) vals.add(h.cloneHeld());
                } else {
                    vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
                }
            }
            if (ok) result = vals.all.cloneValues();
        }
        * = _.functions_in_progress.pop();
        _.calls_in_progress.truncate(depth_before);
        for (h of hidden.slice()) _.calls_in_progress.push(h);
        return result;
    }

    ~init() {
        let fs = _.followed.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) { fs[i].val.~init(); }
        let fwp = _.found_while_passed.sliceMut();
        i = 0;
        while (i < fwp.len) : (i += 1) { fwp[i].values.~init(); }
        let fip = _.followed_while_in_progress.sliceMut();
        i = 0;
        while (i < fip.len) : (i += 1) { fip[i].val.~init(); }
        let pp = _.places_in_progress.sliceMut();
        i = 0;
        while (i < pp.len) : (i += 1) { pp[i].~init(); }
    }
}

// ───────────────────────────── Helper Types & Functions ────────────────────

pub struct KeysResult {
    ok: bool = false,
    has_keys: bool = false,
    keys: List<ByteBuf> = List<ByteBuf>{},

    ~init() {
        let s = _.keys.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { s[i].~init(); }
    }
}

pub struct ListingQuery {
    table: ExprId = NONE_ID,
    listing: Listing = .Keys,
}

pub enum UnknownValues: u8 { Reject, Skip }

pub struct PathAroundParameter {
    mention: ExprId = NONE_ID,
    start: ByteBuf = ByteBuf{},
    end: ByteBuf = ByteBuf{},
    starts_at_own_directory: bool = false,
}

pub fn parseDecimalUsize(s: []const u8): usize? {
    if (s.len == 0) return null;
    let acc: usize = 0;
    for (b of s) {
        if (b < '0' || b > '9') return null;
        if (acc > 0xFFFF_FFFF / 10) return null;
        acc = acc * 10 + @as(usize, b - '0');
    }
    return acc;
}

pub fn allTextLike(vals: []const Held): bool {
    for (h of vals) {
        if (h.tag != .Text && h.tag != .Url) return false;
    }
    return true;
}

pub fn joinRelativePosixPath(base: []const u8, next: []const u8): ByteBuf? {
    let segs = List<ByteBuf>{};
    // Parse base segments
    let start: usize = 0;
    let i: usize = 0;
    while (i <= base.len) : (i += 1) {
        if (i == base.len || base[i] == '/') {
            const seg = base[start..i];
            if (seg.len > 0 && !bytesEql(seg, ".")) {
                if (bytesEql(seg, "..")) {
                    if (segs.isEmpty()) {
                        segs.push(ByteBuf.fromSlice(".."));
                    } else {
                        const last = segs.slice()[segs.len() - 1].slice();
                        if (bytesEql(last, "..")) {
                            segs.push(ByteBuf.fromSlice(".."));
                        } else {
                            let ms = segs.sliceMut();
                            ms[segs.len() - 1].~init();
                            segs.truncate(segs.len() - 1);
                        }
                    }
                } else {
                    segs.push(ByteBuf.fromSlice(seg));
                }
            }
            start = i + 1;
        }
    }
    // Parse next segments
    if (next.len > 0 && next[0] == '/') {
        let ms = segs.sliceMut();
        let mi: usize = 0;
        while (mi < ms.len) : (mi += 1) { ms[mi].~init(); }
        return null;
    }
    start = 0;
    i = 0;
    while (i <= next.len) : (i += 1) {
        if (i == next.len || next[i] == '/') {
            const seg = next[start..i];
            if (seg.len > 0 && !bytesEql(seg, ".")) {
                if (bytesEql(seg, "..")) {
                    if (segs.isEmpty()) {
                        segs.push(ByteBuf.fromSlice(".."));
                    } else {
                        const last = segs.slice()[segs.len() - 1].slice();
                        if (bytesEql(last, "..")) {
                            segs.push(ByteBuf.fromSlice(".."));
                        } else {
                            let ms = segs.sliceMut();
                            ms[segs.len() - 1].~init();
                            segs.truncate(segs.len() - 1);
                        }
                    }
                } else {
                    segs.push(ByteBuf.fromSlice(seg));
                }
            }
            start = i + 1;
        }
    }
    let out = ByteBuf{};
    const ss = segs.slice();
    i = 0;
    while (i < ss.len) : (i += 1) {
        if (i > 0) out.push('/');
        out.appendSlice(ss[i].slice());
    }
    let ms = segs.sliceMut();
    i = 0;
    while (i < ms.len) : (i += 1) { ms[i].~init(); }
    return out;
}

pub fn findFunctionOfExpression(bound: *const Bound!, e: ExprId): FnId? {
    const direct = unsafe { bound.fnOfExpr(e) };
    if (direct != NONE_ID) return direct;
    let p = unsafe { bound.parentOfExpr(e) };
    let guard: u32 = 0;
    while (guard < 256) : (guard += 1) {
        if (p.tag == .Fn) return p.id;
        if (p.tag == .Expr) {
            p = unsafe { bound.parentOfExpr(p.id) };
        } else if (p.tag == .Stmt) {
            p = unsafe { bound.parentOfStmt(p.id) };
        } else {
            return null;
        }
    }
    return null;
}

pub fn textsOfAnswers(values: []const Held): Values? {
    let out = Values.empty();
    for (v of values) {
        if (v.tag == .Resolved) {
            out.push(Held.fromResolved(v.text.cloneText(), v.resolved_form));
        } else if (v.tag == .Url) {
            out.push(Held.fromText(hrefOf(v.text)));
        } else {
            return null;
        }
    }
    return out;
}

pub fn folderOfPath(path: Text): Text? {
    if (path.origin != .OwnDirectory || path.has_end) return null;
    const s = path.start.slice();
    const slash = bytesLastIndexOf(s, "/") ?? return null;
    const tail = s[(slash + 1)..s.len];
    if (tail.len == 0 || bytesEql(tail, ".") || bytesEql(tail, "..")) return null;
    return Text{
        start: ByteBuf.fromSlice(s[0..slash]),
        has_end: false,
        origin: .OwnDirectory,
    };
}

pub fn readsImportMetaUrl(hir: *const HirFile!, e: ExprId): bool {
    const inner = unsafe { hir.skipTypeAssertions(e) };
    const node = unsafe { hir.exprAt(inner) };
    if (node.kind != .Dot || (node.flags & FLAG_OPTIONAL_CHAIN) != 0) return false;
    if (node.atom != KNOWN_URL && node.atom != KNOWN_IMPORT_META_URL) return false;
    const obj = unsafe { hir.skipTypeAssertions(node.lhs) };
    return unsafe { hir.exprAt(obj).kind } == .ImportMeta;
}

pub fn callerUrlPlaceholder(): Text {
    let b = ByteBuf.fromSlice("./");
    b.appendSlice(STAND_IN);
    return hrefOf(fromOwnDirectory(Text{ start: b, has_end: false, origin: .Written }));
}

pub fn hrefOf(path: Text): Text {
    let copy_t = path.cloneText();
    copy_t.origin = .OwnDirectoryUrl;
    return copy_t;
}

pub fn pathInOwnUrl(url: Text): Text? {
    if (url.origin != .OwnDirectoryUrl) return null;
    let copy_t = url.cloneText();
    copy_t.origin = .OwnDirectory;
    return copy_t;
}

pub fn fromOwnDirectory(name: Text): Text {
    let out = name.cloneText();
    if (bytesHasPrefix(out.start.slice(), "../")) {
        let prefixed = ByteBuf.fromSlice("./");
        prefixed.appendSlice(out.start.slice());
        out.start.~init();
        out.start = prefixed;
    }
    out.origin = .OwnDirectory;
    return out;
}

pub fn closeOverItself(place: Place, values: Values): Values? {
    let holds_longer = false;
    let filtered = Values.empty();
    for (v of values.slice()) {
        if (v.tag == .BelowItself && v.place.eql(place)) {
            holds_longer = true;
            continue;
        }
        if (v.tag == .Itself && v.place.eql(place)) {
            continue;
        }
        filtered.push(v.cloneHeld());
    }
    if (!holds_longer) return filtered;
    let out = DistinctHeld.fromValues(filtered);
    const n = out.all.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const cur = out.all.slice()[i];
        if (cur.tag != .Text) return null;
        let below = cur.text.cloneText();
        below.push(Text.whole("/"));
        below.push(Text.unknown());
        out.add(Held.fromText(below));
    }
    return out.all.cloneValues();
}

pub fn partMayStepBack(part: []const u8): bool {
    if (bytesContainsByte(part, '\\')) return true;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= part.len) : (i += 1) {
        if (i == part.len || part[i] == '/') {
            if (bytesEql(part[start..i], "..")) return true;
            start = i + 1;
        }
    }
    return false;
}

pub fn mayStepBack(text: Text): bool {
    if (partMayStepBack(text.start.slice())) return true;
    if (text.has_end && partMayStepBack(text.end.slice())) return true;
    return false;
}

pub fn wholeAscii(text: Text): ([]const u8)? {
    if (text.has_end || text.startsAtOwnDirectory()) return null;
    const s = text.start.slice();
    for (b of s) {
        if (b >= 128) return null;
    }
    return s;
}

pub fn callMethodOfText(text: []const u8, method: []const u8, arguments: []const Held): ByteBuf? {
    if (arguments.len == 0) {
        if (bytesEql(method, "trim")) {
            let start: usize = 0;
            while (start < text.len && isAsciiWhitespace(text[start])) : (start += 1) {}
            let end: usize = text.len;
            while (end > start && isAsciiWhitespace(text[end - 1])) : (end -= 1) {}
            return ByteBuf.fromSlice(text[start..end]);
        }
        if (bytesEql(method, "trimStart")) {
            let start: usize = 0;
            while (start < text.len && isAsciiWhitespace(text[start])) : (start += 1) {}
            return ByteBuf.fromSlice(text[start..text.len]);
        }
        if (bytesEql(method, "trimEnd")) {
            let end: usize = text.len;
            while (end > 0 && isAsciiWhitespace(text[end - 1])) : (end -= 1) {}
            return ByteBuf.fromSlice(text[0..end]);
        }
        if (bytesEql(method, "toLowerCase")) return asciiToLower(text);
        if (bytesEql(method, "toUpperCase")) return asciiToUpper(text);
    }
    if ((bytesEql(method, "replace") || bytesEql(method, "replaceAll")) && arguments.len == 2) {
        if (arguments[1].tag != .Text) return null;
        const replacement = wholeAscii(arguments[1].text) ?? return null;
        if (bytesContainsByte(replacement, '$')) return null;
        let pattern: []const u8 = "";
        if (arguments[0].tag == .PlainPattern && bytesEql(method, "replace")) {
            const letters = arguments[0].text.start.slice();
            if (arguments[0].is_at_end) {
                if (bytesHasSuffix(text, letters)) {
                    let out = ByteBuf.fromSlice(text[0..(text.len - letters.len)]);
                    out.appendSlice(replacement);
                    return out;
                }
                return ByteBuf.fromSlice(text);
            }
            pattern = letters;
        } else if (arguments[0].tag == .Text) {
            pattern = wholeAscii(arguments[0].text) ?? return null;
        } else {
            return null;
        }
        if (pattern.len == 0) return null;
        let made = ByteBuf{};
        let rest = text;
        while (at := bytesIndexOf(rest, pattern)) {
            made.appendSlice(rest[0..at]);
            made.appendSlice(replacement);
            rest = rest[(at + pattern.len)..rest.len];
            if (bytesEql(method, "replace")) break;
        }
        made.appendSlice(rest);
        return made;
    }
    const len_f = @as(f64, @floatFromInt(text.len));
    if (bytesEql(method, "slice") && arguments.len <= 2) {
        let p0: f64 = 0.0;
        let p1: f64 = len_f;
        if (arguments.len >= 1) {
            if (arguments[0].tag == .Primitive && arguments[0].primitive.tag == .Number) {
                p0 = arguments[0].primitive.num_val;
            } else if (!(arguments[0].tag == .Primitive && arguments[0].primitive.tag == .Undefined)) {
                return null;
            }
        }
        if (arguments.len == 2) {
            if (arguments[1].tag == .Primitive && arguments[1].primitive.tag == .Number) {
                p1 = arguments[1].primitive.num_val;
            } else if (!(arguments[1].tag == .Primitive && arguments[1].primitive.tag == .Undefined)) {
                return null;
            }
        }
        const s_f = if (p0 < 0.0) (if (len_f + p0 > 0.0) len_f + p0 else 0.0) else (if (p0 < len_f) p0 else len_f);
        const e_f = if (p1 < 0.0) (if (len_f + p1 > 0.0) len_f + p1 else 0.0) else (if (p1 < len_f) p1 else len_f);
        const s_idx = @as(usize, @intFromFloat(s_f));
        const e_idx = @as(usize, @intFromFloat(if (e_f > s_f) e_f else s_f));
        return ByteBuf.fromSlice(text[s_idx..e_idx]);
    }
    if (bytesEql(method, "substring") && arguments.len <= 2) {
        let p0: f64 = 0.0;
        let p1: f64 = len_f;
        if (arguments.len >= 1) {
            if (arguments[0].tag == .Primitive && arguments[0].primitive.tag == .Number) {
                p0 = arguments[0].primitive.num_val;
            } else if (!(arguments[0].tag == .Primitive && arguments[0].primitive.tag == .Undefined)) {
                return null;
            }
        }
        if (arguments.len == 2) {
            if (arguments[1].tag == .Primitive && arguments[1].primitive.tag == .Number) {
                p1 = arguments[1].primitive.num_val;
            } else if (!(arguments[1].tag == .Primitive && arguments[1].primitive.tag == .Undefined)) {
                return null;
            }
        }
        const c0 = if (p0 < 0.0) 0.0 else if (p0 > len_f) len_f else p0;
        const c1 = if (p1 < 0.0) 0.0 else if (p1 > len_f) len_f else p1;
        const lo = @as(usize, @intFromFloat(if (c0 < c1) c0 else c1));
        const hi = @as(usize, @intFromFloat(if (c0 > c1) c0 else c1));
        return ByteBuf.fromSlice(text[lo..hi]);
    }
    return null;
}

pub fn replaceByUnknown(text: Text, method: []const u8, arguments: []const Held): Text? {
    if (arguments.len != 2) return null;
    if (arguments[0].tag != .Text || arguments[1].tag != .Text) return null;
    if (text.has_end || arguments[0].text.has_end || arguments[0].text.start.isEmpty()) return null;
    if (!arguments[1].text.has_end) return null;
    const hay = text.start.slice();
    const needle = arguments[0].text.start.slice();
    const first = bytesIndexOf(hay, needle) ?? return null;
    const last = if (bytesEql(method, "replace")) first else (bytesLastIndexOf(hay, needle) ?? return null);
    return Text{
        start: ByteBuf.fromSlice(hay[0..first]),
        has_end: true,
        end: ByteBuf.fromSlice(hay[(last + needle.len)..hay.len]),
        origin: text.origin,
    };
}

pub fn callMethodOfPathBelowOwnDirectory(text: Text, method: []const u8, arguments: []const Held): Text? {
    if (text.has_end) return null;
    const raw = text.start.slice();
    if (!bytesHasPrefix(raw, "./")) return null;
    const below = raw[1..raw.len];
    for (b of below) {
        if (b >= 128) return null;
    }
    const cuts_end = bytesEql(method, "slice") && arguments.len == 2 &&
        arguments[0].tag == .Primitive && arguments[0].primitive.tag == .Number && arguments[0].primitive.num_val == 0.0 &&
        arguments[1].tag == .Primitive && arguments[1].primitive.tag == .Number && arguments[1].primitive.num_val < 0.0;
    if (!cuts_end && !bytesEql(method, "replace") && !bytesEql(method, "replaceAll")) return null;
    const made = callMethodOfText(below, method, arguments) ?? return null;
    if (!bytesHasPrefix(made.slice(), "/") || bytesEql(made.slice(), below)) {
        return null;
    }
    let start = ByteBuf.fromSlice(".");
    start.appendSlice(made.slice());
    return Text{ start: start, has_end: false, origin: text.origin };
}

pub fn findPlainPattern(pattern: []const u8): Held? {
    let written = pattern;
    let is_at_end = false;
    if (pattern.len > 0 && pattern[pattern.len - 1] == '$') {
        const prefix = pattern[0..(pattern.len - 1)];
        if (prefix.len == 0 || prefix[prefix.len - 1] != '\\') {
            written = prefix;
            is_at_end = true;
        }
    }
    let letters = ByteBuf{};
    let i: usize = 0;
    while (i < written.len) : (i += 1) {
        const b = written[i];
        if (b == '\\') {
            i += 1;
            if (i >= written.len) return null;
            const esc = written[i];
            if (esc == '.' || esc == '/' || esc == '-') letters.push(esc) else return null;
        } else if (b == '-' || b == '_' || (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9')) {
            letters.push(b);
        } else {
            return null;
        }
    }
    if (letters.isEmpty()) return null;
    return Held.fromPlainPattern(letters.slice(), is_at_end);
}

pub fn isAsciiGraphic(b: u8): bool {
    return b >= 0x21 && b <= 0x7E;
}

pub fn isChangedByTrim(text: Text): bool {
    const s = text.start.slice();
    if (s.len == 0 || !isAsciiGraphic(s[0])) return true;
    if (text.has_end) {
        const e = text.end.slice();
        if (e.len == 0) return false;
        return !isAsciiGraphic(e[e.len - 1]);
    }
    return !isAsciiGraphic(s[s.len - 1]);
}

pub fn isEscapedInUrl(byte: u8): bool {
    return !isAsciiGraphic(byte) || bytesContainsByte("\"<>^`{}", byte);
}

pub fn hasEscapesInUrl(path: Text): bool {
    for (b of path.start.slice()) {
        if (isEscapedInUrl(b)) return true;
    }
    if (path.has_end) {
        for (b of path.end.slice()) {
            if (isEscapedInUrl(b)) return true;
        }
    }
    return false;
}

fn hexDigitUpper(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

pub fn decodePieceOfUrl(rest: []const u8): ByteBuf? {
    let path = ByteBuf{};
    let i: usize = 0;
    while (i < rest.len) {
        let byte = rest[i];
        if (byte == '%' && i + 2 < rest.len) {
            const hi = hexDigitUpper(rest[i + 1]) ?? return null;
            const lo = hexDigitUpper(rest[i + 2]) ?? return null;
            const decoded: u8 = hi * 16 + lo;
            if (!isEscapedInUrl(decoded)) return null;
            byte = decoded;
            i += 3;
        } else {
            i += 1;
        }
        if (byte == '%' || byte == '?' || byte == '#' || byte == '\\' || byte == ':' || byte == '|' || byte < 0x20 || byte == 0x7F) {
            return null;
        }
        path.push(byte);
    }
    return path;
}

pub fn nameFromUrlOfFolder(folder: []const u8, text: Text): Text? {
    const start_s = text.start.slice();
    const tail_s = if (text.has_end) text.end.slice() else start_s;
    const is_trimmed = bytesHasPrefix(start_s, " ") || bytesHasSuffix(tail_s, " ");
    if (text.startsAtOwnDirectory() || bytesHasPrefix(start_s, "/") || is_trimmed) return null;
    if (start_s.len == 0 && bytesEql(folder, "./")) return null;
    let decoded_start = decodePieceOfUrl(start_s) ?? return null;
    let decoded_end = ByteBuf{};
    if (text.has_end) {
        const de = decodePieceOfUrl(text.end.slice()) ?? return null;
        decoded_end.~init();
        decoded_end = de;
    }
    if (!text.has_end) {
        const ds = decoded_start.slice();
        let last = ds;
        if (sl := bytesLastIndexOf(ds, "/")) last = ds[(sl + 1)..ds.len];
        if (bytesEql(last, ".") || bytesEql(last, "..")) decoded_start.push('/');
    }
    if (bytesEql(folder, "./") && bytesHasPrefix(decoded_start.slice(), "../")) {
        return Text{ start: decoded_start, has_end: text.has_end, end: decoded_end, origin: text.origin };
    }
    let full = ByteBuf.fromSlice(folder);
    const ds = decoded_start.slice();
    if (bytesHasPrefix(ds, "./")) full.appendSlice(ds[2..ds.len]) else full.appendSlice(ds);
    decoded_start.~init();
    return Text{ start: full, has_end: text.has_end, end: decoded_end, origin: text.origin };
}

pub fn someText(): Values {
    return Values.single(Held.fromText(Text.unknown()));
}

pub fn isProcessModule(hir: *const HirFile!, specifier: Atom): bool {
    if (specifier == KNOWN_PROCESS) return true;
    const b = unsafe { hir.atomBytes(specifier) };
    return bytesEql(b, "process") || bytesEql(b, "node:process");
}

pub fn isLoopStmt(statement: StmtKind): bool {
    return statement == .For || statement == .ForIn || statement == .ForOf ||
        statement == .While || statement == .DoWhile;
}

pub fn readPlace(places: []const Values, keys: ([]const ByteBuf)?): Values? {
    let vals = DistinctHeld{};
    if (ks := keys) {
        for (k of ks) {
            const idx = parseDecimalUsize(k.slice()) ?? return null;
            if (idx < places.len) {
                for (h of places[idx].slice()) vals.add(h.cloneHeld());
            } else {
                vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
            }
        }
        return vals.all.cloneValues();
    }
    for (p of places) {
        for (h of p.slice()) vals.add(h.cloneHeld());
    }
    vals.add(Held.fromPrimitive(Constant{ tag: .Undefined }));
    return vals.all.cloneValues();
}

pub fn mayChangeOrHandOnItsObject(key: []const u8): bool {
    return bytesEql(key, "__defineGetter__") ||
        bytesEql(key, "__defineSetter__") ||
        bytesEql(key, "__lookupGetter__") ||
        bytesEql(key, "__lookupSetter__") ||
        bytesEql(key, "__proto__") ||
        bytesEql(key, "constructor") ||
        bytesEql(key, "toLocaleString") ||
        bytesEql(key, "toString") ||
        bytesEql(key, "valueOf");
}

pub fn isListWalk(name: []const u8): bool {
    return bytesEql(name, "forEach") ||
        bytesEql(name, "map") ||
        bytesEql(name, "filter") ||
        bytesEql(name, "find") ||
        bytesEql(name, "findLast") ||
        bytesEql(name, "findIndex") ||
        bytesEql(name, "findLastIndex") ||
        bytesEql(name, "some") ||
        bytesEql(name, "every");
}

// ───────────────────────────── Top-Level Entrypoints ───────────────────────

pub fn findAlternativesAmong(follower: *const Follower!, argument: ExprId, values: Values): Found? {
    * = argument;
    let texts = List<Text>{};
    let has_form = false;
    let resolved_form: ResolvedForm = .Path;
    let has_resolved = false;
    for (v of values.slice()) {
        if (v.tag == .Text) {
            if (v.text.origin == .OwnDirectoryUrl) {
                const s = v.text.start.slice();
                if (bytesContainsByte(s, '%') || bytesContainsByte(s, '?') || bytesContainsByte(s, '#')) {
                    let mt = texts.sliceMut();
                    let mi: usize = 0;
                    while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
                    return null;
                }
                if (has_form && (!has_resolved || resolved_form != .Url)) {
                    let mt = texts.sliceMut();
                    let mi: usize = 0;
                    while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
                    return null;
                }
                has_form = true;
                has_resolved = true;
                resolved_form = .Url;
            } else {
                if (has_form && has_resolved) {
                    let mt = texts.sliceMut();
                    let mi: usize = 0;
                    while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
                    return null;
                }
                has_form = true;
                has_resolved = false;
            }
            texts.push(v.text.cloneText());
        } else if (v.tag == .Resolved) {
            if (has_form && (!has_resolved || resolved_form != v.resolved_form)) {
                let mt = texts.sliceMut();
                let mi: usize = 0;
                while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
                return null;
            }
            has_form = true;
            has_resolved = true;
            resolved_form = v.resolved_form;
            texts.push(v.text.cloneText());
        } else if (v.tag == .Url) {
            if (has_form && (!has_resolved || resolved_form != .Url)) {
                let mt = texts.sliceMut();
                let mi: usize = 0;
                while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
                return null;
            }
            has_form = true;
            has_resolved = true;
            resolved_form = .Url;
            texts.push(v.text.cloneText());
        } else if (v.tag == .Primitive || v.tag == .Function || v.tag == .Other) {
            continue;
        } else {
            let mt = texts.sliceMut();
            let mi: usize = 0;
            while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
            return null;
        }
    }
    if (!has_form || texts.isEmpty()) {
        let mt = texts.sliceMut();
        let mi: usize = 0;
        while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
        return null;
    }
    let form: FoundForm = .Written;
    if (has_resolved) {
        form = if (resolved_form == .Path) .ResolvedPath
            else if (resolved_form == .Url) .ResolvedUrl
            else .ResolvedBare;
    } else if (texts.slice()[0].startsAtOwnDirectory()) {
        form = .FromOwnDirectory;
    }
    let alts = List<ImportSpecifier>{};
    for (t of texts.slice()) {
        const s = t.start.slice();
        const is_below = bytesHasPrefix(s, "./") || (!t.has_end && bytesEql(s, "."));
        const starts_unlike = (form == .Written && t.startsAtOwnDirectory()) ||
            (form == .FromOwnDirectory && !t.startsAtOwnDirectory());
        if (starts_unlike || (t.startsAtOwnDirectory() && !is_below)) {
            let mt = texts.sliceMut();
            let mi: usize = 0;
            while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
            let ma = alts.sliceMut();
            mi = 0;
            while (mi < ma.len) : (mi += 1) { ma[mi].~init(); }
            return null;
        }
        const trimmed_start = if (t.has_end) trimLeadSurrogateAtEnd(s) else s;
        const trimmed_end = if (t.has_end) trimTrailSurrogateAtStart(t.end.slice()) else "";
        if (t.has_end && trimmed_start.len == 0) {
            let mt = texts.sliceMut();
            let mi: usize = 0;
            while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
            let ma = alts.sliceMut();
            mi = 0;
            while (mi < ma.len) : (mi += 1) { ma[mi].~init(); }
            return null;
        }
        const f_folder = unsafe { follower.folder };
        if (f_folder == .OfCaller && bytesContainsByte(trimmed_start, 0)) continue;
        const spec = ImportSpecifier{
            kind: if (t.has_end) .Pattern else .Exact,
            start: ByteBuf.fromSlice(trimmed_start),
            has_end: t.has_end,
            end: ByteBuf.fromSlice(trimmed_end),
        };
        let dup = false;
        for (prev of alts.slice()) {
            if (prev.eql(spec)) { dup = true; break; }
        }
        if (!dup) alts.push(spec) else spec.~init();
    }
    let mt = texts.sliceMut();
    let mi: usize = 0;
    while (mi < mt.len) : (mi += 1) { mt[mi].~init(); }
    return Found{
        alternatives: alts,
        form: form,
        is_from_data_file: unsafe { follower.has_read_data_file },
    };
}

pub fn findAlternativesWith(follower: *Follower, argument: ExprId): Found? {
    const vals = follower.valuesOfArgument(argument) ?? return null;
    return findAlternativesAmong(unsafe { &follower }, argument, vals);
}

pub fn findAlternatives(
    inputs: *const ScanInputs!,
    written_names: *WrittenNames!,
    data_file_queries: *AskedOfDataFiles!,
    argument: ExprId,
    folder: Folder,
): Found? {
    let follower = Follower.create(inputs, written_names, data_file_queries, false, folder);
    return findAlternativesWith(*follower, argument);
}

pub fn findTextsOfKey(
    inputs: *const ScanInputs!,
    written_names: *WrittenNames!,
    data_file_queries: *AskedOfDataFiles!,
    key: ExprId,
): List<ImportSpecifier>? {
    let follower = Follower.create(inputs, written_names, data_file_queries, true, .OfFile);
    const vals = follower.valuesOfArgument(key) ?? return null;
    if (follower.has_read_data_file) return null;
    let out = List<ImportSpecifier>{};
    for (v of vals.slice()) {
        if (v.tag == .Primitive) continue;
        if (v.tag == .Text && v.text.origin == .OwnDirectoryUrl) return null;
        if (v.tag != .Text && v.tag != .Resolved && v.tag != .Url) return null;
        const s = if (v.text.has_end) trimLeadSurrogateAtEnd(v.text.start.slice()) else v.text.start.slice();
        const e = if (v.text.has_end) trimTrailSurrogateAtStart(v.text.end.slice()) else "";
        if (v.text.has_end && s.len == 0 && e.len == 0) return null;
        const spec = ImportSpecifier{
            kind: if (v.text.has_end) .Pattern else .Exact,
            start: ByteBuf.fromSlice(s),
            has_end: v.text.has_end,
            end: ByteBuf.fromSlice(e),
        };
        let dup = false;
        for (prev of out.slice()) {
            if (prev.eql(spec)) { dup = true; break; }
        }
        if (!dup) out.push(spec) else spec.~init();
    }
    return out;
}

pub fn findWorkerNames(
    inputs: *const ScanInputs!,
    written_names: *WrittenNames!,
    data_file_queries: *AskedOfDataFiles!,
    argument: ExprId,
    unknown_values: UnknownValues,
): Found? {
    let follower = Follower.create(inputs, written_names, data_file_queries, false, .OfFile);
    follower.keeps_known_alternatives = unknown_values == .Skip;
    follower.trusts_import_meta = true;
    follower.follows_fields = true;
    return findAlternativesWith(*follower, argument);
}
