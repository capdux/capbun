// Source: bun-v1.5.0 src/sema/erasure/type_ranges.rs | Eco: standalone
//! TypeScript type-erasure byte range discovery, varint packing, offset mapping,
//! parameter property emission, operator-precedence parenthesization, and comment retention.

pub type Atom = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_THIS: Atom = 1;

pub const FLAG_ABSTRACT: u32 = 1 << 0; pub const FLAG_AMBIENT: u32 = 1 << 1;
pub const FLAG_IN: u32 = 1 << 2; pub const FLAG_OUT: u32 = 1 << 3;
pub const FLAG_OVERRIDE: u32 = 1 << 4; pub const FLAG_PRIVATE: u32 = 1 << 5;
pub const FLAG_PROTECTED: u32 = 1 << 6; pub const FLAG_PUBLIC: u32 = 1 << 7;
pub const FLAG_READONLY: u32 = 1 << 8; pub const FLAG_OPTIONAL: u32 = 1 << 9;
pub const FLAG_DEFINITE: u32 = 1 << 10;

pub const TYPE_MODIFIERS: u32 = FLAG_ABSTRACT | FLAG_AMBIENT | FLAG_IN | FLAG_OUT
    | FLAG_OVERRIDE | FLAG_PRIVATE | FLAG_PROTECTED | FLAG_PUBLIC | FLAG_READONLY;
pub const NAME_MARKS: u32 = FLAG_OPTIONAL | FLAG_DEFINITE;

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn fromSlice(src: []const u8): ByteBuf {
        if (src.len == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            std.mem.copyForwards(u8, mem, src);
            return ByteBuf{ ptr: mem.ptr, len_val: mem.len, cap_val: mem.len };
        }
    }

    static fn concat2(a: []const u8, b: []const u8): ByteBuf {
        const total = a.len + b.len;
        if (total == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..total], b);
            return ByteBuf{ ptr: mem.ptr, len_val: total, cap_val: total };
        }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn mutSlice(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn pushByte(*_, ch: u8) {
        if (_.len_val >= _.cap_val) _.grow(if (_.cap_val == 0) 32 else _.cap_val * 2);
        unsafe { _.ptr.?[_.len_val] = ch; }
        _.len_val += 1;
    }

    fn extendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
            while (nc < needed) nc *= 2;
            _.grow(nc);
        }
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val..needed], data); }
        _.len_val = needed;
    }

    fn prependByte(*_, ch: u8) {
        const needed = _.len_val + 1;
        if (needed > _.cap_val) _.grow(if (_.cap_val == 0) 32 else _.cap_val * 2);
        if (_.ptr != null) {
            unsafe {
                if (_.len_val > 0) std.mem.copyBackwards(u8, _.ptr.?[1..needed], _.ptr.?[0.._.len_val]);
                _.ptr.?[0] = ch;
            }
        }
        _.len_val = needed;
    }

    fn pushRepeat(*_, count: usize, ch: u8) {
        let i: usize = 0; while (i < count) : (i += 1) _.pushByte(ch);
    }

    fn grow(*_, nc: usize) {
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }

    fn intoRaw(*_): RawBuf {
        const raw = RawBuf{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return raw;
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct RawBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn cloneRaw(): RawBuf { let copy = ByteBuf.fromSlice(_.slice()); return copy.intoRaw(); }
}

fn freeRawBuf(b: *RawBuf) {
    if (b.cap_val > 0) { if (p := b.ptr) { unsafe { std.heap.c_allocator.free(p[0..b.cap_val]); } } }
    b.ptr = null; b.len_val = 0; b.cap_val = 0;
}

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const empty: [0]T = undefined;
        return empty[0..0];
    }
    fn get(index: usize): T { return unsafe { _.ptr.?[index] }; }
    fn set(*_, index: usize, value: T) { unsafe { _.ptr.?[index] = value; } }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn clear(*_) { _.len_val = 0; }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct TypeRange {
    start: u32 = 0, end: u32 = 0, added: u32 = 0, removed_before: i64 = 0,
    fn removedBehind(): i64 { return _.removed_before + i64(_.end - _.start) - i64(_.added); }
}

pub struct ReplacedText { start: u32 = 0, end: u32 = 0, text: RawBuf = RawBuf{} }
pub struct WrittenOverEntry { at: u32 = 0, text: RawBuf = RawBuf{} }
pub struct RangeSpan { start: u32 = 0, end: u32 = 0 }
pub struct RangeTriple { start: u32 = 0, end: u32 = 0, added: u32 = 0 }
pub struct ParenSkip { at: usize = 0, count: usize = 0 }
pub struct ByteSpan { start: usize = 0, end: usize = 0 }

fn writeOver(kept: []u8, written_over: []const WrittenOverEntry) {
    for (entry of written_over) {
        const s = entry.text.slice();
        const at = usize(entry.at);
        if (at + s.len <= kept.len) std.mem.copyForwards(u8, kept[at..at + s.len], s);
    }
}

pub struct TypeRanges {
    ranges: VecBuf<TypeRange> = VecBuf<TypeRange>{},
    written_over: VecBuf<WrittenOverEntry> = VecBuf<WrittenOverEntry>{},

    fn isEmpty(): bool { return _.ranges.isEmpty(); }

    fn removeFrom(text: []const u8): ByteBuf {
        let kept = ByteBuf{};
        let at: usize = 0;
        for (r of _.ranges.slice()) {
            const rs = usize(r.start);
            if (rs > at && rs <= text.len) kept.extendSlice(text[at..rs]);
            kept.pushRepeat(usize(r.added), ' ');
            at = usize(r.end);
        }
        if (at < text.len) kept.extendSlice(text[at..]);
        writeOver(kept.mutSlice(), _.written_over.slice());
        return move kept;
    }

    fn removes(offset: u32): bool {
        const s = _.ranges.slice();
        const next = partitionRangesByEndLe(s, offset);
        return if (next < s.len) s[next].start <= offset else false;
    }

    fn pack(): PackedTypeRanges {
        let bytes = ByteBuf{};
        let at: u32 = 0;
        for (r of _.ranges.slice()) {
            pushNumber(*bytes, r.start - at);
            pushNumber(*bytes, r.end - r.start);
            if (r.start == r.end) pushNumber(*bytes, r.added);
            at = r.end;
        }
        const removed: i64 = if (_.ranges.len() > 0) _.ranges.get(_.ranges.len() - 1).removedBehind() else 0;
        let cloned_over = VecBuf<WrittenOverEntry>{};
        for (entry of _.written_over.slice()) cloned_over.push(WrittenOverEntry{ at: entry.at, text: entry.text.cloneRaw() });
        return PackedTypeRanges{
            is_replacement: false,
            packed_ranges: PackedRanges{ bytes: move bytes, removed: removed, written_over: move cloned_over },
        };
    }

    fn mapOffset(offset: u32): u32 { return _.mapAt(offset, partitionRangesByStartLt(_.ranges.slice(), offset)); }
    fn mapStart(offset: u32): u32 { return _.mapEnd(offset); }
    fn mapEnd(offset: u32): u32 { return _.mapAt(offset, partitionRangesByStartLe(_.ranges.slice(), offset)); }

    fn mapAt(offset: u32, before: usize): u32 {
        if (before == 0) return offset;
        const last = _.ranges.get(before - 1);
        const clamped = if (last.end < offset) last.end else offset;
        const in_range = i64(clamped - last.start) - i64(last.added);
        return u32(i64(offset) - last.removed_before - in_range);
    }

    ~init() {
        _.ranges.~init();
        let i: usize = 0;
        while (i < _.written_over.len()) : (i += 1) { let item = _.written_over.get(i).text; freeRawBuf(*item); }
        _.written_over.~init();
    }
}

pub struct PackedRanges {
    bytes: ByteBuf = ByteBuf{}, removed: i64 = 0, written_over: VecBuf<WrittenOverEntry> = VecBuf<WrittenOverEntry>{},

    fn removeFrom(text: []const u8, kept: []u8) {
        let cur = _.bytes.slice();
        let at: usize = 0;
        let written: usize = 0;
        while (cur.len > 0) {
            const start = at + usize(takeNumber(*cur));
            const removed = usize(takeNumber(*cur));
            const added: usize = if (removed == 0) usize(takeNumber(*cur)) else 0;
            const part = text[at..start];
            std.mem.copyForwards(u8, kept[written..written + part.len], part);
            written += part.len + added;
            at = start + removed;
        }
        const tail = text[at..];
        std.mem.copyForwards(u8, kept[written..written + tail.len], tail);
        writeOver(kept, _.written_over.slice());
    }

    ~init() {
        _.bytes.~init();
        let i: usize = 0;
        while (i < _.written_over.len()) : (i += 1) { let item = _.written_over.get(i).text; freeRawBuf(*item); }
        _.written_over.~init();
    }
}

pub struct PackedTypeRanges {
    is_replacement: bool = false,
    packed_ranges: PackedRanges = PackedRanges{},
    replacement: ByteBuf = ByteBuf{},

    static fn ofText(move text: ByteBuf): PackedTypeRanges { return PackedTypeRanges{ is_replacement: true, replacement: move text }; }
    fn replacementText(): ([]const u8)? { return if (_.is_replacement) _.replacement.slice() else null; }
    fn keptLen(len_of_text: usize): usize { return if (_.is_replacement) _.replacement.slice().len else usize(i64(len_of_text) - _.packed_ranges.removed); }

    fn removeFrom(text: []const u8, kept: []u8) {
        if (_.is_replacement) {
            const rep = _.replacement.slice();
            std.mem.copyForwards(u8, kept[0..rep.len], rep);
        } else {
            _.packed_ranges.removeFrom(text, kept);
        }
    }

    ~init() { _.packed_ranges.~init(); _.replacement.~init(); }
}

pub fn pushNumber(bytes: *ByteBuf, num: u32) {
    let number = num;
    while (number >= 0x80) { bytes.pushByte(u8(number & 0x7f) | 0x80); number >>= 7; }
    bytes.pushByte(u8(number));
}

pub fn takeNumber(bytes: *[]const u8): u32 {
    let number: u32 = 0;
    let shift: u5 = 0;
    let s = bytes.*;
    while (s.len > 0) {
        const b = s[0]; s = s[1..];
        number |= u32(b & 0x7f) << shift;
        if (b < 0x80) break;
        shift += 7;
    }
    bytes.* = s;
    return number;
}

// ── HIR File Model for Erasure ──────────────────────────────────────────────

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct ListAt { at: u32 = 0 }
pub struct Comment { pos: u32 = 0, end: u32 = 0 }
pub struct BodyStart { func: u32 = 0, pos: u32 = 0 }

pub enum BinOp: u8 { Pow, Mul, Div, Rem, Add, Sub, Shl, Shr, UShr, Other }
pub enum UnOp: u8 { PreInc, PreDec, PostInc, PostDec, Other }
pub enum MemberKind: u8 { Property, StaticBlock, Method, Getter, Setter, Constructor, CallSignature, ConstructSignature, IndexSignature }
pub union(enum) ModifierKind { Keyword: u32, Decorator: u32 }
pub union(enum) PatKind { Ident: Atom, Other }
pub struct BinaryExpr { op: BinOp = .Other, left: u32 = ID_NONE, right: u32 = ID_NONE }
pub struct UnaryExpr { op: UnOp = .Other, operand: u32 = ID_NONE }
pub union(enum) ExprKind { As: u32, Satisfies: u32, AsConst: u32, Instantiation: u32, NonNull: u32, Binary: BinaryExpr, Await: u32, Unary: UnaryExpr, Other }
pub struct IfStmt { yes: u32 = ID_NONE, no: u32 = ID_NONE }
pub union(enum) StmtKind { If: IfStmt, LoopBody: u32, Other }

pub struct Expr { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0, parenthesized: bool = false }
pub struct Stmt { kind: StmtKind = .Other, start: u32 = 0, loc: TextRange = TextRange{}, erased: bool = false, nested_namespace: bool = false }
pub struct TypeNode { pos: u32 = 0, end: u32 = 0 }
pub struct TypeParam { start: u32 = 0, end: u32 = 0 }
pub struct Pat { kind: PatKind = .Other, pos: u32 = 0, end: u32 = 0 }
pub struct Param { pat: u32 = ID_NONE, ty: u32 = ID_NONE, flags: u32 = 0, pos: u32 = 0 }
pub struct Func { type_params: IdSpan = IdSpan{}, params: IdSpan = IdSpan{}, ret: u32 = ID_NONE, anchor: u32 = 0, has_body: bool = false }
pub struct ClassNode {
    type_params: IdSpan = IdSpan{}, ext: u32 = ID_NONE, extends_args: IdList = IdList{},
    implements: IdList = IdList{}, other_implements: IdList = IdList{}, members: IdSpan = IdSpan{},
    runtime_ctor_member: u32 = ID_NONE, super_call_stmt: u32 = ID_NONE,
}
pub struct Member {
    kind: MemberKind = .Property, flags: u32 = 0, ty: u32 = ID_NONE, init_expr: u32 = ID_NONE,
    func: u32 = ID_NONE, start: u32 = 0, loc: TextRange = TextRange{}, modifiers: IdSpan = IdSpan{},
}
pub struct VarDecl { pat: u32 = ID_NONE, ty: u32 = ID_NONE, flags: u32 = 0 }
pub struct ImportSpec { start: u32 = 0, end: u32 = 0, type_only: bool = false }
pub struct ExportSpec { start: u32 = 0, end: u32 = 0, type_only: bool = false }
pub struct Modifier { kind: ModifierKind = .Keyword(0), pos: u32 = 0 }
pub struct CallNode { type_args: ListAt = ListAt{} }
pub struct JsxNode { type_args: IdList = IdList{} }

pub struct HirFile {
    text: []const u8 = "", is_js: bool = false, ids: []const u32 = [],
    stmts: []const Stmt = [], exprs: []const Expr = [], types: []const TypeNode = [],
    type_params: []const TypeParam = [], pats: []const Pat = [], params: []const Param = [],
    fns: []const Func = [], classes: []const ClassNode = [], members: []const Member = [],
    var_decls: []const VarDecl = [], import_specs: []const ImportSpec = [],
    export_specs: []const ExportSpec = [], modifiers: []const Modifier = [],
    calls: []const CallNode = [], jsx: []const JsxNode = [], comments: []const Comment = [],
    body_starts: []const BodyStart = [], modifiers_of_params: []const IdSpan = [],

    fn idsSlice(list: IdList): []const u32 {
        const s = usize(list.start); const e = s + usize(list.len);
        if (e > _.ids.len) { const empty: [0]u32 = undefined; return empty[0..0]; }
        return _.ids[s..e];
    }

    fn listAt(at_ref: ListAt): IdList {
        if (at_ref.at == 0 || usize(at_ref.at) + 1 >= _.ids.len) return IdList{};
        return IdList{ start: _.ids[usize(at_ref.at)], len: _.ids[usize(at_ref.at) + 1] };
    }
}

fn modifierText(flag: u32): []const u8 {
    if (flag == FLAG_ABSTRACT) return "abstract";
    if (flag == FLAG_AMBIENT) return "declare";
    if (flag == FLAG_IN) return "in";
    if (flag == FLAG_OUT) return "out";
    if (flag == FLAG_OVERRIDE) return "override";
    if (flag == FLAG_PRIVATE) return "private";
    if (flag == FLAG_PROTECTED) return "protected";
    if (flag == FLAG_PUBLIC) return "public";
    if (flag == FLAG_READONLY) return "readonly";
    return "";
}

// ── Public Entry Points ─────────────────────────────────────────────────────

pub fn findTypeRanges(file: HirFile): TypeRanges {
    let empty = VecBuf<ReplacedText>{};
    return findTypeRangesBeside(file, move empty);
}

pub fn findTypeRangesBeside(file: HirFile, move replaced_in: VecBuf<ReplacedText>): TypeRanges {
    let finder = Finder.create(file);
    if (!file.is_js) finder.run();
    sortRangeSpans(*finder.found);
    let replaced = move replaced_in;
    finder.leaveWhatStandsIn(*replaced);
    let ri: usize = 0;
    while (ri < finder.replaced.len()) : (ri += 1) {
        const part = finder.replaced.get(ri);
        replaced.push(ReplacedText{ start: part.start, end: part.end, text: part.text.cloneRaw() });
    }
    for (part of replaced.slice()) finder.add(part.start + u32(part.text.slice().len), part.end);
    sortRangeSpans(*finder.found);
    let removed = VecBuf<RangeSpan>{};
    for (span of finder.found.slice()) {
        if (removed.len() > 0) {
            let last = removed.get(removed.len() - 1);
            if (span.start <= last.end) {
                if (span.end > last.end) { last.end = span.end; removed.set(removed.len() - 1, last); }
                continue;
            }
        }
        removed.push(span);
    }
    sortU32Vec(*finder.ends_of_statements);
    let last_written: usize? = null;
    for (at of finder.ends_of_statements.slice()) {
        const next = partitionSpansByEndLe(removed.slice(), at);
        let same_as_last = false;
        if (lw := last_written) same_as_last = lw == next;
        if (!same_as_last && next < removed.len()) {
            let r = removed.get(next);
            if (r.start <= at) {
                r.end -= 1; removed.set(next, r);
                let semi = ByteBuf.fromSlice(";");
                replaced.push(ReplacedText{ start: r.end, end: r.end + 1, text: semi.intoRaw() });
                last_written = next;
            }
        }
    }
    let compact_removed = VecBuf<RangeSpan>{};
    for (r of removed.slice()) { if (r.start < r.end) compact_removed.push(r); }
    let kept_replaced = VecBuf<ReplacedText>{};
    for (part of replaced.slice()) {
        const s = part.start;
        const tlen = u32(part.text.slice().len);
        const e = if (part.end < s + tlen) part.end else s + tlen;
        const next = partitionSpansForKept(compact_removed.slice(), s, e);
        if (tlen > 0 && (next >= compact_removed.len() || e <= compact_removed.get(next).start)) {
            kept_replaced.push(ReplacedText{ start: part.start, end: part.end, text: part.text.cloneRaw() });
        }
    }
    sortReplacedByStartEnd(*kept_replaced);
    let dedup_replaced = VecBuf<ReplacedText>{};
    for (part of kept_replaced.slice()) {
        if (dedup_replaced.len() > 0) {
            let prev = dedup_replaced.get(dedup_replaced.len() - 1);
            if (part.start == prev.start && part.end == prev.end) {
                const ps = prev.text.slice();
                const ls = part.text.slice();
                if ((std.mem.eql(u8, ps, " ") || std.mem.eql(u8, ps, ";")) && std.mem.eql(u8, ls, "(")) {
                    let merged = ByteBuf.concat2(ps, ls);
                    freeRawBuf(*prev.text);
                    prev.text = merged.intoRaw();
                    dedup_replaced.set(dedup_replaced.len() - 1, prev);
                }
                continue;
            }
        }
        dedup_replaced.push(ReplacedText{ start: part.start, end: part.end, text: part.text.cloneRaw() });
    }
    let triples = VecBuf<RangeTriple>{};
    for (r of compact_removed.slice()) triples.push(RangeTriple{ start: r.start, end: r.end, added: 0 });
    for (part of dedup_replaced.slice()) {
        const tlen = u32(part.text.slice().len);
        const span_len = part.end - part.start;
        if (tlen > span_len) triples.push(RangeTriple{ start: part.end, end: part.end, added: tlen - span_len });
    }
    sortTriples(*triples);
    let final_ranges = VecBuf<TypeRange>{};
    let removed_before: i64 = 0;
    for (t of triples.slice()) {
        const r = TypeRange{ start: t.start, end: t.end, added: t.added, removed_before: removed_before };
        removed_before = r.removedBehind();
        final_ranges.push(r);
    }
    let out = TypeRanges{ ranges: move final_ranges };
    for (part of dedup_replaced.slice()) {
        const at = if (part.start == part.end) out.mapOffset(part.start) else out.mapStart(part.start);
        out.written_over.push(WrittenOverEntry{ at: at, text: part.text.cloneRaw() });
    }
    freeReplacedVec(*replaced); freeReplacedVec(*kept_replaced); freeReplacedVec(*dedup_replaced);
    return move out;
}

fn freeReplacedVec(v: *VecBuf<ReplacedText>) {
    let i: usize = 0;
    while (i < v.len()) : (i += 1) { let raw = v.get(i).text; freeRawBuf(*raw); }
}

pub fn isPartOfName(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$' || b >= 0x80; }
pub fn isSpace(b: u8): bool { return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c; }
pub fn isLineBreak(b: u8): bool { return b == '\n' || b == '\r'; }

pub struct Finder {
    file: HirFile = HirFile{}, text: []const u8 = "",
    found: VecBuf<RangeSpan> = VecBuf<RangeSpan>{}, replaced: VecBuf<ReplacedText> = VecBuf<ReplacedText>{},
    ends_of_statements: VecBuf<u32> = VecBuf<u32>{}, comments_passed: VecBuf<u32> = VecBuf<u32>{},
    comments_before_last_asked: usize = 0,

    static fn create(file: HirFile): Finder { return Finder{ file: file, text: file.text }; }

    fn run(*_) {
        const f = _.file;
        let si: usize = 0;
        while (si < f.stmts.len) : (si += 1) {
            const st = f.stmts[si];
            if (st.erased && !st.nested_namespace) _.addWhole(st.start, u32(_.endOfErasedStatement(usize(st.loc.end))));
            let b0: u32 = ID_NONE; let b1: u32 = ID_NONE;
            switch (st.kind) { .If ifs => { b0 = ifs.yes; b1 = ifs.no; }, .LoopBody body => { b0 = body; }, .Other => continue }
            if (b0 != ID_NONE && usize(b0) < f.stmts.len && f.stmts[usize(b0)].erased) _.ends_of_statements.push(f.stmts[usize(b0)].start);
            if (b1 != ID_NONE && usize(b1) < f.stmts.len && f.stmts[usize(b1)].erased) _.ends_of_statements.push(f.stmts[usize(b1)].start);
        }
        for (vd of f.var_decls) _.addAnnotation(vd.pat, vd.ty, (vd.flags & FLAG_DEFINITE) != 0);
        for (p of f.params) _.addParameter(p);
        for (fn_node of f.fns) _.addFunction(fn_node);
        for (cls of f.classes) _.addClass(cls);
        if (f.modifiers_of_params.len > 0) {
            let ci: usize = 0; while (ci < f.classes.len) : (ci += 1) _.addParameterProperties(ci);
        }
        for (cls of f.classes) {
            let mi: usize = 0;
            while (mi < usize(cls.members.len)) : (mi += 1) {
                const idx = usize(cls.members.start) + mi;
                if (idx < f.members.len) _.addMember(f.members[idx]);
            }
        }
        for (sp of f.import_specs) { if (sp.type_only) _.addListElement(sp.start, sp.end); }
        for (sp of f.export_specs) { if (sp.type_only) _.addListElement(sp.start, sp.end); }
        for (c of f.calls) _.addTypeArguments(f.listAt(c.type_args));
        for (el of f.jsx) _.addTypeArguments(el.type_args);
        for (ex of f.exprs) _.addExpression(ex);
        for (mod_node of f.modifiers) {
            switch (mod_node.kind) {
                .Keyword flag => {
                    if ((TYPE_MODIFIERS & flag) != 0) {
                        const end = usize(mod_node.pos) + modifierText(flag).len;
                        _.add(mod_node.pos, u32(_.skipSpaces(end)));
                    }
                },
                .Decorator => {},
            }
        }
    }

    fn leaveWhatStandsIn(*_, replaced: *VecBuf<ReplacedText>) {
        if (replaced.isEmpty()) return;
        sortReplacedOutermost(replaced);
        let outermost = VecBuf<ReplacedText>{};
        let i: usize = 0;
        while (i < replaced.len()) : (i += 1) {
            const part = replaced.get(i);
            if (outermost.len() > 0) {
                let last = outermost.get(outermost.len() - 1);
                if (part.start == last.start && part.end == last.end) continue;
                if (part.start < last.end) continue;
                if (part.end == last.end) {
                    let merged = ByteBuf.concat2(last.text.slice(), part.text.slice());
                    freeRawBuf(*last.text);
                    last.text = merged.intoRaw();
                    outermost.set(outermost.len() - 1, last);
                    continue;
                }
            }
            outermost.push(ReplacedText{ start: part.start, end: part.end, text: part.text.cloneRaw() });
        }
        freeReplacedVec(replaced); replaced.clear();
        for (p of outermost.slice()) replaced.push(ReplacedText{ start: p.start, end: p.end, text: p.text.cloneRaw() });
        freeReplacedVec(*outermost);

        let kept_found = VecBuf<RangeSpan>{};
        for (span of _.found.slice()) { if (!standsInReplaced(replaced.slice(), span.start, span.end)) kept_found.push(span); }
        _.found.clear();
        for (span of kept_found.slice()) _.found.push(span);

        let kept_rep = VecBuf<ReplacedText>{};
        for (part of _.replaced.slice()) {
            if (!standsInReplaced(replaced.slice(), part.start, part.end)) {
                kept_rep.push(ReplacedText{ start: part.start, end: part.end, text: part.text.cloneRaw() });
            }
        }
        freeReplacedVec(*_.replaced); _.replaced.clear();
        for (part of kept_rep.slice()) _.replaced.push(ReplacedText{ start: part.start, end: part.end, text: part.text.cloneRaw() });
        freeReplacedVec(*kept_rep);

        let kept_ends = VecBuf<u32>{};
        for (at of _.ends_of_statements.slice()) { if (!standsInReplaced(replaced.slice(), at, at + 1)) kept_ends.push(at); }
        _.ends_of_statements.clear();
        for (at of kept_ends.slice()) _.ends_of_statements.push(at);
    }

    fn endOfErasedStatement(*_, end: usize): usize {
        if (_.byteBefore(end) != ';') return end;
        const last_token_end = _.skipTriviaBack(end - 1);
        return if (_.hasLineBreak(last_token_end, end - 1)) last_token_end else end;
    }

    fn add(*_, start: u32, end: u32) {
        if (start < end && usize(end) <= _.text.len) _.found.push(RangeSpan{ start: start, end: end });
    }

    fn addListElement(*_, start: u32, end: u32) {
        const comma = _.skipTrivia(usize(end));
        if (_.byte(comma) == ',') _.add(start, u32(_.skipSpaces(comma + 1)));
        else _.add(start, end);
    }

    fn byte(at: usize): u8 { return if (at < _.text.len) _.text[at] else 0; }
    fn byteBefore(at: usize): u8 { return if (at == 0) 0 else _.byte(at - 1); }
    fn skipSpaces(start: usize): usize { let at = start; while (isSpace(_.byte(at))) at += 1; return at; }

    fn skipTrivia(start: usize): usize {
        let at = start;
        while (true) {
            at = _.skipSpaces(at);
            if (_.byte(at) != '/') return at;
            const next_b = _.byte(at + 1);
            if (next_b == '/') {
                at += 2; while (at < _.text.len && !isLineBreak(_.text[at])) at += 1;
            } else if (next_b == '*') {
                at += 2;
                while (at + 1 < _.text.len) { if (_.text[at] == '*' && _.text[at + 1] == '/') { at += 2; break; } at += 1; }
            } else return at;
        }
    }

    fn countCommentsBefore(*_, at: usize): usize {
        const comments = _.file.comments;
        const last_asked = _.comments_before_last_asked;
        const prev_ok = last_asked == 0 || usize(comments[last_asked - 1].pos) < at;
        const next_ok = last_asked >= comments.len || !(usize(comments[last_asked].pos) < at);
        if (prev_ok && next_ok) return last_asked;
        let lo: usize = 0; let hi: usize = comments.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (usize(comments[mid].pos) < at) { lo = mid + 1; } else { hi = mid; } }
        _.comments_before_last_asked = lo;
        return lo;
    }

    fn skipTriviaBack(*_, start: usize): usize {
        let at = start;
        const comments = _.file.comments;
        while (true) {
            while (isSpace(_.byteBefore(at))) at -= 1;
            const before = _.countCommentsBefore(at);
            if (before > 0 && usize(comments[before - 1].end) >= at) {
                _.comments_passed.push(u32(before - 1));
                at = usize(comments[before - 1].pos);
            } else return at;
        }
    }

    fn hasLineBreak(from_pos: usize, to_pos: usize): bool {
        if (from_pos >= to_pos || to_pos > _.text.len) return false;
        let i = from_pos;
        while (i < to_pos) : (i += 1) { if (isLineBreak(_.text[i])) return true; }
        return false;
    }

    fn isFollowedByOneOf(end: usize, bytes: []const u8): bool {
        const b = _.byte(_.skipTrivia(end));
        for (c of bytes) { if (c == b) return true; }
        return false;
    }

    fn isFollowedByOperatorWord(end: usize): bool {
        const at = _.skipTrivia(end);
        if (at >= _.text.len) return false;
        const rest = _.text[at..];
        return hasWordPrefix(rest, "instanceof") || hasWordPrefix(rest, "in");
    }

    fn addWhole(*_, start: u32, end: u32) {
        _.add(start, end);
        const after = _.skipTrivia(usize(end));
        if (_.isFollowedByOneOf(after, "([`+-/<*") || _.isFollowedByOperatorWord(after)) _.ends_of_statements.push(start);
    }

    fn skipClosingParentheses(start: usize, count: usize): usize? {
        let end = start;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const at = _.skipTrivia(end);
            if (_.byte(at) != ')') return null;
            end = at + 1;
        }
        return end;
    }

    fn skipOpeningParenthesesBack(*_, start: usize): ParenSkip {
        let at = _.skipTriviaBack(start);
        let count: usize = 0;
        while (_.byteBefore(at) == '(') { at = _.skipTriviaBack(at - 1); count += 1; }
        return ParenSkip{ at: at, count: count };
    }

    fn findAnnotation(*_, ty: u32): ByteSpan? {
        if (ty == ID_NONE || usize(ty) >= _.file.types.len) return null;
        const tn = _.file.types[usize(ty)];
        const ps = _.skipOpeningParenthesesBack(usize(tn.pos));
        if (_.byteBefore(ps.at) != ':') return null;
        const end = _.skipClosingParentheses(usize(tn.end), ps.count) orelse return null;
        return ByteSpan{ start: _.skipTriviaBack(ps.at - 1), end: end };
    }

    fn addAnnotation(*_, name_id: u32, ty: u32, has_mark: bool) {
        if (name_id == ID_NONE || usize(name_id) >= _.file.pats.len) return;
        const name_end = usize(_.file.pats[usize(name_id)].end);
        const mark = if (has_mark) _.skipTrivia(name_end) else name_end;
        const mb = _.byte(mark);
        const mark_end = if (has_mark && (mb == '?' || mb == '!')) mark + 1 else name_end;
        if (ann := _.findAnnotation(ty)) {
            if (ann.start == mark_end) _.add(u32(name_end), u32(ann.end));
        } else if (ty == ID_NONE) {
            _.add(u32(name_end), u32(mark_end));
        }
    }

    fn addMarkBefore(*_, at: usize) {
        const end = _.skipTriviaBack(at);
        const b = _.byteBefore(end);
        if (b == '?' || b == '!') _.add(u32(_.skipTriviaBack(end - 1)), u32(end));
    }

    fn addParameter(*_, parameter: Param) {
        _.addAnnotation(parameter.pat, parameter.ty, (parameter.flags & FLAG_OPTIONAL) != 0);
        if (parameter.pat == ID_NONE || usize(parameter.pat) >= _.file.pats.len) return;
        const name = _.file.pats[usize(parameter.pat)];
        const is_this = switch (name.kind) { .Ident a => a == ATOM_THIS, .Other => false };
        if (!is_this) return;
        let end: u32 = 0;
        if (ann := _.findAnnotation(parameter.ty)) { end = u32(ann.end); }
        else if (parameter.ty == ID_NONE) { end = name.end; }
        else return;
        _.addListElement(parameter.pos, end);
    }

    fn addFunction(*_, function: Func) {
        _.addTypeParameters(function.type_params);
        if (ann := _.findAnnotation(function.ret)) _.add(u32(ann.start), u32(ann.end));
    }

    fn addClass(*_, cls: ClassNode) {
        _.addTypeParameters(cls.type_params);
        _.addTypeArguments(cls.extends_args);
        const imp_ids = _.file.idsSlice(cls.implements);
        if (imp_ids.len == 0 || usize(imp_ids[0]) >= _.file.types.len) return;
        const keyword_end = _.skipTriviaBack(usize(_.file.types[usize(imp_ids[0])].pos));
        const kw = "implements";
        if (keyword_end < kw.len || !std.mem.eql(u8, _.text[keyword_end - kw.len..keyword_end], kw)) return;
        const start = _.skipTriviaBack(keyword_end - kw.len);
        let max_end: u32 = 0;
        for (tid of imp_ids) { if (usize(tid) < _.file.types.len && _.file.types[usize(tid)].end > max_end) max_end = _.file.types[usize(tid)].end; }
        for (tid of _.file.idsSlice(cls.other_implements)) { if (usize(tid) < _.file.types.len && _.file.types[usize(tid)].end > max_end) max_end = _.file.types[usize(tid)].end; }
        _.add(u32(start), max_end);
    }

    fn addParameterProperties(*_, class_idx: usize) {
        const cls = _.file.classes[class_idx];
        if (cls.runtime_ctor_member == ID_NONE || usize(cls.runtime_ctor_member) >= _.file.members.len) return;
        const ctor_fn_id = _.file.members[usize(cls.runtime_ctor_member)].func;
        if (ctor_fn_id == ID_NONE || usize(ctor_fn_id) >= _.file.fns.len) return;
        const ctor = _.file.fns[usize(ctor_fn_id)];
        let fields = ByteBuf{}; let stores = ByteBuf{};
        let pi: usize = 0;
        while (pi < usize(ctor.params.len)) : (pi += 1) {
            const param_idx = usize(ctor.params.start) + pi;
            if (param_idx >= _.file.params.len) continue;
            const p = _.file.params[param_idx];
            if ((p.flags & TYPE_MODIFIERS) == 0 || p.pat == ID_NONE || usize(p.pat) >= _.file.pats.len) continue;
            const pat = _.file.pats[usize(p.pat)];
            if (usize(pat.end) > _.text.len || pat.pos > pat.end) return;
            const name = _.text[usize(pat.pos)..usize(pat.end)];
            fields.extendSlice(name); fields.extendSlice("; ");
            stores.extendSlice(" this."); stores.extendSlice(name);
            stores.extendSlice(" = "); stores.extendSlice(name); stores.extendSlice(";");
        }
        if (fields.slice().len == 0) return;
        let body_pos: u32? = null;
        for (bs of _.file.body_starts) { if (bs.func == ctor_fn_id) { body_pos = bs.pos; break; } }
        const bpos = body_pos orelse return;
        const has_super = cls.ext != ID_NONE && cls.super_call_stmt != ID_NONE && usize(cls.super_call_stmt) < _.file.stmts.len;
        const stores_at = if (has_super) _.file.stmts[usize(cls.super_call_stmt)].loc.end else bpos + 1;
        if (has_super && _.byteBefore(usize(stores_at)) != ';') stores.prependByte(';');
        if (usize(cls.members.start) >= _.file.members.len) return;
        const first_start = _.file.members[usize(cls.members.start)].start;
        _.replaced.push(ReplacedText{ start: first_start, end: first_start, text: fields.intoRaw() });
        _.replaced.push(ReplacedText{ start: stores_at, end: stores_at, text: stores.intoRaw() });
    }

    fn addMember(*_, member: Member) {
        const has_no_code = switch (member.kind) {
            .CallSignature, .ConstructSignature, .IndexSignature => true,
            .Property, .StaticBlock => false,
            else => member.func != ID_NONE && usize(member.func) < _.file.fns.len && !_.file.fns[usize(member.func)].has_body,
        };
        if (has_no_code || (member.flags & (FLAG_AMBIENT | FLAG_ABSTRACT)) != 0) {
            _.addWhole(member.start, member.loc.end);
            return;
        }
        let mi: usize = 0;
        while (mi < usize(member.modifiers.len)) : (mi += 1) {
            const idx = usize(member.modifiers.start) + mi;
            if (idx >= _.file.modifiers.len) break;
            switch (_.file.modifiers[idx].kind) {
                .Keyword flag => {
                    if ((TYPE_MODIFIERS & flag) == 0) break;
                    const end = usize(_.file.modifiers[idx].pos) + modifierText(flag).len;
                    if (_.isFollowedByOneOf(end, "[*") || _.isFollowedByOperatorWord(end)) _.ends_of_statements.push(_.file.modifiers[idx].pos);
                },
                .Decorator => break,
            }
        }
        const ann = _.findAnnotation(member.ty);
        if (a := ann) _.add(u32(a.start), u32(a.end));
        let after_mark: usize = 0;
        if (a := ann) { after_mark = a.start; } else { after_mark = _.findStartAfterName(member); }
        if ((member.flags & NAME_MARKS) != 0) _.addMarkBefore(after_mark);
        _.addEndOfFieldNamedLikeModifier(member, after_mark);
    }

    fn addEndOfFieldNamedLikeModifier(*_, member: Member, after_mark: usize) {
        if (member.kind != .Property || member.init_expr != ID_NONE) return;
        let name_end = _.skipTriviaBack(after_mark);
        const bb = _.byteBefore(name_end);
        if (bb == '?' || bb == '!') name_end = _.skipTriviaBack(name_end - 1);
        if (name_end == 0 || name_end > _.text.len) return;
        const last_ch = _.text[name_end - 1];
        if (last_ch != 'c' && last_ch != 't') return;
        const before = _.text[0..name_end];
        const like_mod = hasWordSuffix(before, "static") || hasWordSuffix(before, "get") || hasWordSuffix(before, "set");
        const end = usize(member.loc.end);
        if (like_mod && _.byteBefore(end) != ';' && !_.isFollowedByOneOf(end, ";}")) _.ends_of_statements.push(u32(name_end));
    }

    fn findStartAfterName(*_, member: Member): usize {
        if (member.func != ID_NONE && usize(member.func) < _.file.fns.len) {
            const f = _.file.fns[usize(member.func)];
            if (f.type_params.len > 0 && usize(f.type_params.start) < _.file.type_params.len) {
                const pos = _.skipTriviaBack(usize(_.file.type_params[usize(f.type_params.start)].start));
                return if (pos > 0) pos - 1 else 0;
            }
            return usize(f.anchor);
        }
        if (member.init_expr != ID_NONE && usize(member.init_expr) < _.file.exprs.len) {
            const eq = _.skipTriviaBack(usize(_.file.exprs[usize(member.init_expr)].pos));
            return if (eq > 0) eq - 1 else 0;
        }
        const end = usize(member.loc.end);
        return if (_.byteBefore(end) == ';') end - 1 else end;
    }

    fn addAngleBrackets(*_, first_start: u32, last_end: u32) {
        const ps = _.skipOpeningParenthesesBack(usize(first_start));
        if (_.byteBefore(ps.at) != '<') return;
        let end = usize(last_end);
        while (true) {
            const at = _.skipTrivia(end);
            const ch = _.byte(at);
            if (ch == ')' || ch == ',') { end = at + 1; }
            else if (ch == '>') { end = at + 1; break; }
            else return;
        }
        const next = _.skipTrivia(end);
        if (_.byte(next) == '(' && _.hasLineBreak(end, next)) end = next;
        _.add(u32(ps.at - 1), u32(end));
    }

    fn addTypeArguments(*_, arguments: IdList) {
        const ids = _.file.idsSlice(arguments);
        if (ids.len == 0) return;
        const first = usize(ids[0]); const last = usize(ids[ids.len - 1]);
        if (first >= _.file.types.len || last >= _.file.types.len) return;
        _.addAngleBrackets(_.file.types[first].pos, _.file.types[last].end);
    }

    fn addTypeParameters(*_, parameters: IdSpan) {
        if (parameters.len == 0) return;
        const first = usize(parameters.start); const last = first + usize(parameters.len) - 1;
        if (last >= _.file.type_params.len) return;
        _.addAngleBrackets(_.file.type_params[first].start, _.file.type_params[last].end);
    }

    fn findOperandThatBindsLooser(op_in: u32, end: usize): u32? {
        const at = _.skipTrivia(end);
        if (at >= _.text.len) return null;
        const rest = _.text[at..];
        let behind: u8 = 0;
        if (rest.len >= 2 && rest[0] == '*' && rest[1] == '*') { behind = 5; }
        else if (rest[0] == '*' || rest[0] == '/' || rest[0] == '%') { behind = 4; }
        else if (rest[0] == '+' || rest[0] == '-') { behind = 3; }
        else if (rest.len >= 2 && ((rest[0] == '<' && rest[1] == '<') || (rest[0] == '>' && rest[1] == '>'))) { behind = 2; }
        else return null;

        let operand = op_in;
        while (usize(operand) < _.file.exprs.len && !_.file.exprs[usize(operand)].parenthesized) {
            switch (_.file.exprs[usize(operand)].kind) {
                .As inner => { operand = inner; }, .Satisfies inner => { operand = inner; },
                .AsConst inner => { operand = inner; }, else => break,
            }
        }
        if (usize(operand) >= _.file.exprs.len) return null;
        const ex = _.file.exprs[usize(operand)];
        const own: u8 = switch (ex.kind) {
            .Binary b => switch (b.op) { .Pow, .Mul, .Div, .Rem => 4, .Add, .Sub => 3, .Shl, .Shr, .UShr => 2, .Other => 1 },
            .Await => 4,
            .Unary u => switch (u.op) { .PreInc, .PreDec, .PostInc, .PostDec => return null, .Other => 4 },
            else => return null,
        };
        return if (own < behind && !ex.parenthesized) operand else null;
    }

    fn addAroundOperand(*_, expression: Expr, operand: u32) {
        if (usize(operand) >= _.file.exprs.len) return;
        const op_node = _.file.exprs[usize(operand)];
        const is_prefix = _.byte(usize(expression.pos)) == '<' && expression.pos < op_node.pos;
        if (!is_prefix) {
            const start = op_node.end;
            if (looser := _.findOperandThatBindsLooser(operand, usize(expression.end))) {
                const open = _.file.exprs[usize(looser)].pos;
                let lp = ByteBuf.fromSlice("("); let rp = ByteBuf.fromSlice(")");
                _.replaced.push(ReplacedText{ start: open, end: open, text: lp.intoRaw() });
                _.replaced.push(ReplacedText{ start: start, end: expression.end, text: rp.intoRaw() });
            } else _.add(start, expression.end);
            if (_.isFollowedByOneOf(usize(expression.end), "([`")) _.ends_of_statements.push(start);
            return;
        }
        let close_end = _.skipTriviaBack(usize(op_node.pos));
        if (_.byteBefore(close_end) != '>') return;
        if (_.hasLineBreak(close_end, usize(op_node.pos))) close_end = usize(op_node.pos);
        if (usize(op_node.pos) > _.text.len) return;
        const rest = _.text[usize(op_node.pos)..];
        const begins_stmt = hasPrefix(rest, "{") || hasPrefix(rest, "function") || hasPrefix(rest, "class") || hasPrefix(rest, "async");
        const joins_names = close_end == usize(op_node.pos) && isPartOfName(_.byteBefore(usize(expression.pos))) && rest.len > 0 && isPartOfName(rest[0]);
        if (!begins_stmt && !joins_names) { _.add(expression.pos, u32(close_end)); return; }
        let rep = ByteBuf.fromSlice(if (begins_stmt) "(" else " ");
        _.replaced.push(ReplacedText{ start: expression.pos, end: u32(close_end), text: rep.intoRaw() });
        if (begins_stmt) {
            let rp = ByteBuf.fromSlice(")");
            _.replaced.push(ReplacedText{ start: op_node.end, end: op_node.end, text: rp.intoRaw() });
        }
    }

    fn addExpression(*_, expression: Expr) {
        switch (expression.kind) {
            .As op => _.addAroundOperand(expression, op),
            .Satisfies op => _.addAroundOperand(expression, op),
            .AsConst op => _.addAroundOperand(expression, op),
            .Instantiation op => _.addAroundOperand(expression, op),
            .NonNull op => { if (usize(op) < _.file.exprs.len) _.add(_.file.exprs[usize(op)].end, expression.end); },
            else => {},
        }
    }

    ~init() {
        _.found.~init(); freeReplacedVec(*_.replaced); _.replaced.~init();
        _.ends_of_statements.~init(); _.comments_passed.~init();
    }
}

// ── Binary Search & Sorting Helpers ─────────────────────────────────────────

fn hasPrefix(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[0..p.len], p); }
fn hasWordPrefix(s: []const u8, word: []const u8): bool { return hasPrefix(s, word) && (s.len == word.len || !isPartOfName(s[word.len])); }
fn hasWordSuffix(s: []const u8, word: []const u8): bool {
    return s.len >= word.len && std.mem.eql(u8, s[s.len - word.len..], word) && (s.len == word.len || !isPartOfName(s[s.len - word.len - 1]));
}

fn partitionRangesByEndLe(s: []const TypeRange, offset: u32): usize {
    let lo: usize = 0; let hi: usize = s.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (s[m].end <= offset) { lo = m + 1; } else { hi = m; } }
    return lo;
}
fn partitionRangesByStartLt(s: []const TypeRange, offset: u32): usize {
    let lo: usize = 0; let hi: usize = s.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (s[m].start < offset) { lo = m + 1; } else { hi = m; } }
    return lo;
}
fn partitionRangesByStartLe(s: []const TypeRange, offset: u32): usize {
    let lo: usize = 0; let hi: usize = s.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (s[m].start <= offset) { lo = m + 1; } else { hi = m; } }
    return lo;
}
fn partitionSpansByEndLe(s: []const RangeSpan, at: u32): usize {
    let lo: usize = 0; let hi: usize = s.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (s[m].end <= at) { lo = m + 1; } else { hi = m; } }
    return lo;
}
fn partitionSpansForKept(s: []const RangeSpan, start: u32, end: u32): usize {
    let lo: usize = 0; let hi: usize = s.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (s[m].end < start || (s[m].end == start && start < end)) { lo = m + 1; } else { hi = m; } }
    return lo;
}
fn standsInReplaced(replaced: []const ReplacedText, start: u32, end: u32): bool {
    let lo: usize = 0; let hi: usize = replaced.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (replaced[m].start < end) { lo = m + 1; } else { hi = m; } }
    if (lo == 0) return false;
    return replaced[lo - 1].start <= start && end <= replaced[lo - 1].end;
}

fn sortRangeSpans(v: *VecBuf<RangeSpan>) {
    let i: usize = 1;
    while (i < v.len()) : (i += 1) {
        const key = v.get(i); let j = i;
        while (j > 0) : (j -= 1) {
            const prev = v.get(j - 1);
            if (prev.start < key.start || (prev.start == key.start && prev.end <= key.end)) break;
            v.set(j, prev);
        }
        v.set(j, key);
    }
}
fn sortU32Vec(v: *VecBuf<u32>) {
    let i: usize = 1;
    while (i < v.len()) : (i += 1) {
        const key = v.get(i); let j = i;
        while (j > 0 && v.get(j - 1) > key) : (j -= 1) v.set(j, v.get(j - 1));
        v.set(j, key);
    }
}
fn sortReplacedByStartEnd(v: *VecBuf<ReplacedText>) {
    let i: usize = 1;
    while (i < v.len()) : (i += 1) {
        const key = v.get(i); let j = i;
        while (j > 0) : (j -= 1) {
            const prev = v.get(j - 1);
            if (prev.start < key.start || (prev.start == key.start && prev.end <= key.end)) break;
            v.set(j, prev);
        }
        v.set(j, key);
    }
}
fn sortReplacedOutermost(v: *VecBuf<ReplacedText>) {
    let i: usize = 1;
    while (i < v.len()) : (i += 1) {
        const key = v.get(i); const key_wo = key.start < key.end; let j = i;
        while (j > 0) : (j -= 1) {
            const prev = v.get(j - 1); const prev_wo = prev.start < prev.end;
            if (prev.start < key.start || (prev.start == key.start && (!prev_wo && key_wo)) || (prev.start == key.start && prev_wo == key_wo && prev.end >= key.end)) break;
            v.set(j, prev);
        }
        v.set(j, key);
    }
}
fn sortTriples(v: *VecBuf<RangeTriple>) {
    let i: usize = 1;
    while (i < v.len()) : (i += 1) {
        const key = v.get(i); let j = i;
        while (j > 0) : (j -= 1) {
            const prev = v.get(j - 1);
            if (prev.start < key.start || (prev.start == key.start && prev.end <= key.end)) break;
            v.set(j, prev);
        }
        v.set(j, key);
    }
}
