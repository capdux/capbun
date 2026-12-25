// Source: bun-v1.5.0 src/sema/driver/incremental/state.rs | Eco: standalone
//! Incremental check persisted state and chained-checksum block encoding/decoding.

pub type Name = u64;
pub const MAGIC: []const u8 = "bun check\x00";
pub const NO_FILE: u32 = 0xFFFF_FFFF; pub const NO_PART: u32 = 0xFFFF_FFFF;
pub const IS_CHECKED: u32 = 1 << 0; pub const DECLARES_GLOBALS: u32 = 1 << 1;
pub const SPECIFIES_ESM: u32 = 1 << 2; pub const IS_UNPARSED: u32 = 1 << 3;
pub const HAS_INCLUDE_PROBLEMS: u32 = 1 << 4; pub const SEARCHES_PROGRAM: u32 = 1 << 5;
pub const SHARES_ERRORS: u32 = 1 << 6; pub const IS_PENDING: u32 = 1 << 7;

pub enum QueryKind: u8 { FileExists = 0, DirExists = 1, Realpath = 2, ReadDir = 3 }
pub enum Detail: u8 { Opaque = 0, Imports = 1, Parts = 2 }
pub enum Category: u8 { Warning = 0, Error = 1, Suggestion = 2, Message = 3 }
pub enum DiagnosticClass: u8 { General = 0, Semantic = 1, Syntax = 2 }
pub enum DiagnosticSubject: u8 { None = 0 }

@c pub struct Facts {
    stamp: u64 = 0, text: u64 = 0, format: u64 = 0, links: u64 = 0,
    reported_once: u64 = 0, first_importer: u32 = 0, flags: u32 = 0,
}
@c pub struct Edge { specifier: Name = 0, target: u32 = 0, mode: u8 = 0 }
@c pub struct SurfacePart { hash: u64 = 0 }
@c pub struct SurfaceUse { src_part: u32 = 0, dst_part: u32 = 0 }
@c pub struct SurfaceImport { part: u32 = 0, hash: u64 = 0 }
@c pub struct SurfaceExport { part: u32 = 0, hash: u64 = 0 }
@c pub struct SurfaceCall { part: u32 = 0, hash: u64 = 0 }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }
    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
        }
    }
    fn push(*_, item: T) { if (_.len == _.cap) _.reserve(1); unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(items.len);
        let i: usize = 0;
        while (i < items.len) : (i += 1) unsafe { _.ptr.?[_.len + i] = items[i]; }
        _.len += items.len;
    }
    fn cloneCopy(): VecBuf<T> { let out = VecBuf<T>{}; out.extendSlice(_.slice()); return out; }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct CowBytes {
    borrowed: []const u8 = "", owned: VecBuf<u8> = VecBuf<u8>{}, is_owned: bool = false,
    static fn fromBorrowed(s: []const u8): CowBytes { return CowBytes{ borrowed: s, is_owned: false }; }
    static fn fromOwned(move buf: VecBuf<u8>): CowBytes { return CowBytes{ owned: move buf, is_owned: true }; }
    fn slice(): []const u8 { return if (_.is_owned) _.owned.slice() else _.borrowed; }
    fn cloneCow(): CowBytes {
        if (_.is_owned) return CowBytes.fromOwned(_.owned.cloneCopy());
        return CowBytes.fromBorrowed(_.borrowed);
    }
    ~init() {}
}

pub struct Query { path: CowBytes = CowBytes{}, kind: QueryKind = .FileExists, answer: u64 = 0, stamp: u64 = 0, ~init() {} }

pub struct Surface {
    detail: Detail = .Opaque, declares_globals: bool = false,
    frame: u64 = 0, specifiers: u64 = 0, names: u64 = 0, aliases: u64 = 0,
    parts: VecBuf<SurfacePart> = VecBuf<SurfacePart>{}, uses: VecBuf<SurfaceUse> = VecBuf<SurfaceUse>{},
    imports: VecBuf<SurfaceImport> = VecBuf<SurfaceImport>{}, exports: VecBuf<SurfaceExport> = VecBuf<SurfaceExport>{},
    calls: VecBuf<SurfaceCall> = VecBuf<SurfaceCall>{}, ignoring_this: VecBuf<u32> = VecBuf<u32>{},
    inferred: VecBuf<u64> = VecBuf<u64>{}, exported_aliases: VecBuf<u32> = VecBuf<u32>{},
    ~init() {}
}

pub struct Results {
    semantic: CowBytes = CowBytes{}, declaration: CowBytes = CowBytes{},
    related: VecBuf<u64> = VecBuf<u64>{}, encounters: VecBuf<u64> = VecBuf<u64>{},
    declaration_file: CowBytes? = null,
    fn cloneResults(): Results {
        let df: CowBytes? = null;
        if (d := _.declaration_file) df = d.cloneCow();
        return Results{
            semantic: _.semantic.cloneCow(), declaration: _.declaration.cloneCow(),
            related: _.related.cloneCopy(), encounters: _.encounters.cloneCopy(),
            declaration_file: move df,
        };
    }
    ~init() {}
}

pub struct FileEntry {
    path: CowBytes = CowBytes{}, facts: Facts = Facts{},
    edges: VecBuf<Edge> = VecBuf<Edge>{}, redirects: VecBuf<u32> = VecBuf<u32>{},
    surface_bytes: CowBytes = CowBytes{}, variances: VecBuf<[2]u64> = VecBuf<[2]u64>{},
    results: Results = Results{},

    fn has(flags: u32): bool { return (_.facts.flags & flags) != 0; }
    fn set(*_, flag: u32, is_set: bool) {
        const bit: u32 = if (is_set) flag else 0;
        _.facts.flags = (_.facts.flags & ~flag) | bit;
    }
    fn hasDiagnostics(): bool { return _.results.semantic.slice().len > 0 || _.results.declaration.slice().len > 0; }
    fn borrowed(): FileEntry {
        return FileEntry{
            path: CowBytes.fromBorrowed(_.path.slice()), facts: _.facts,
            edges: _.edges.cloneCopy(), redirects: _.redirects.cloneCopy(),
            surface_bytes: CowBytes.fromBorrowed(_.surface_bytes.slice()),
            variances: _.variances.cloneCopy(), results: _.results.cloneResults(),
        };
    }
    fn surface(): Surface {
        let rd = Reader{ data: _.surface_bytes.slice() };
        if (s := rd.readSurface()) return move s;
        return Surface{};
    }
    fn setSurface(*_, s: Surface) {
        _.set(DECLARES_GLOBALS, s.declares_globals);
        _.set(IS_UNPARSED, s.detail == .Imports);
        let out = Writer{};
        out.number(@intFromEnum(s.detail));
        out.number(if (s.declares_globals) 1 else 0);
        out.writeU64(s.frame); out.writeU64(s.specifiers); out.writeU64(s.names); out.writeU64(s.aliases);
        out.writePodList(SurfacePart, s.parts.slice()); out.writePodList(SurfaceUse, s.uses.slice());
        out.writePodList(SurfaceImport, s.imports.slice()); out.writePodList(SurfaceExport, s.exports.slice());
        out.writePodList(SurfaceCall, s.calls.slice()); out.writePodList(u32, s.ignoring_this.slice());
        out.writePodList(u64, s.inferred.slice()); out.writePodList(u32, s.exported_aliases.slice());
        _.surface_bytes = CowBytes.fromOwned(move out.buf);
    }
    ~init() {}
}

pub struct State {
    config_path: []const u8 = "", roots: u64 = 0, disputed: u64 = 0, has_bun_types_installed: bool = false,
    queries: VecBuf<Query> = VecBuf<Query>{}, files: VecBuf<FileEntry> = VecBuf<FileEntry>{}, tail: u64? = null,

    fn encode(key: u64): VecBuf<u8> {
        let est: usize = 64;
        for (f of _.files.slice()) {
            est += 64 + f.path.slice().len + f.edges.len * @sizeOf(Edge) + f.surface_bytes.slice().len + f.results.semantic.slice().len;
        }
        for (q of _.queries.slice()) est += 16 + q.path.slice().len;
        let out = Writer{};
        out.buf.reserve(est);
        out.buf.extendSlice(MAGIC);
        const block = out.startBlock();
        out.writeBytes(_.config_path); out.writeU64(_.roots); out.writeU64(_.disputed);
        out.number(if (_.has_bun_types_installed) 1 else 0);
        out.number(_.queries.len);
        for (q of _.queries.slice()) {
            out.writeBytes(q.path.slice()); out.number(@intFromEnum(q.kind));
            out.number(q.answer as usize); out.number(q.stamp as usize);
        }
        out.number(_.files.len);
        let i: usize = 0;
        while (i < _.files.len) : (i += 1) out.writeFile(unsafe { &_.files.ptr.?[i] });
        return out.endBlock(block, key);
    }

    fn encodeUpdate(is_replaced: []const bool): VecBuf<u8>? {
        if (_.tail == null) return null;
        const prev = _.tail.?;
        let out = Writer{};
        const block = out.startBlock();
        let i: usize = 0;
        while (i < _.files.len && i < is_replaced.len) : (i += 1) {
            if (is_replaced[i]) { out.number(i); out.writeFile(unsafe { &_.files.ptr.?[i] }); }
        }
        return out.endBlock(block, prev);
    }

    static fn decode(bytes: []const u8, key: u64): State? {
        if (bytes.len < MAGIC.len) return null;
        let m: usize = 0;
        while (m < MAGIC.len) : (m += 1) { if (bytes[m] != MAGIC[m]) return null; }
        let blocks = Reader{ data: bytes[MAGIC.len..] };
        let checksum: u64 = key;
        const first_opt = blocks.readBlock(checksum); if (first_opt == null) return null;
        let rd = first_opt.?.reader;
        checksum = first_opt.?.checksum;
        const has_room = blocks.data.len < rd.data.len / 2;
        const cp_opt = rd.readBytes(); if (cp_opt == null) return null; const config_path = cp_opt.?;
        const r_opt = rd.readU64(); if (r_opt == null) return null; const roots = r_opt.?;
        const d_opt = rd.readU64(); if (d_opt == null) return null; const disputed = d_opt.?;
        const bt_opt = rd.number(); if (bt_opt == null) return null; const has_bt = bt_opt.? != 0;
        const qc_opt = rd.number(); if (qc_opt == null) return null; const q_count = qc_opt.?;
        let queries = VecBuf<Query>{};
        let qi: usize = 0;
        while (qi < q_count) : (qi += 1) {
            const qp = rd.readBytes(); if (qp == null) return null;
            const qk = rd.readQueryKind(); if (qk == null) return null;
            const qa = rd.number(); if (qa == null) return null;
            const qs = rd.number(); if (qs == null) return null;
            queries.push(Query{ path: CowBytes.fromBorrowed(qp.?), kind: qk.?, answer: qa.? as u64, stamp: qs.? as u64 });
        }
        const fc_opt = rd.number(); if (fc_opt == null) return null; const f_count = fc_opt.?;
        let files = VecBuf<FileEntry>{};
        let fi: usize = 0;
        while (fi < f_count) : (fi += 1) {
            if (fe := rd.readFile()) { files.push(move fe); } else return null;
        }
        while (upd_blk := blocks.readBlock(checksum)) {
            checksum = upd_blk.checksum;
            let upd = upd_blk.reader;
            while (upd.data.len > 0) {
                const idx_opt = upd.number(); if (idx_opt == null) return null;
                const idx = idx_opt.?;
                if (idx >= files.len) return null;
                if (fe := upd.readFile()) { unsafe { files.ptr.?[idx] = move fe; } } else return null;
            }
        }
        let ci: usize = 0;
        while (ci < files.len) : (ci += 1) {
            for (edge of unsafe { files.ptr.?[ci].edges.slice() }) {
                if ((edge.target as usize) >= files.len) return null;
            }
        }
        const tail_opt: u64? = if (has_room && blocks.data.len == 0) checksum else null;
        return State{
            config_path: config_path, roots: roots, disputed: disputed,
            has_bun_types_installed: has_bt, queries: move queries, files: move files, tail: tail_opt,
        };
    }
    ~init() {}
}

pub type ByteBuf = VecBuf<u8>;

pub struct MessageChain {
    code: u32 = 0, args: VecBuf<ByteBuf> = VecBuf<ByteBuf>{}, children: VecBuf<MessageChain> = VecBuf<MessageChain>{},
    ~init() {}
}

pub struct Diagnostic {
    path: VecBuf<u8> = VecBuf<u8>{}, code: u32 = 0, start: u32 = 0, end: u32 = 0,
    line: u32 = 0, column: u32 = 0, end_line: u32 = 0, end_column: u32 = 0, source_line: u32 = 0,
    has_undefined_range: bool = false, category: Category = .Error,
    text: VecBuf<u8> = VecBuf<u8>{}, source: VecBuf<ByteBuf> = VecBuf<ByteBuf>{},
    args: VecBuf<ByteBuf> = VecBuf<ByteBuf>{}, message_chain: VecBuf<MessageChain> = VecBuf<MessageChain>{},
    related: VecBuf<Diagnostic> = VecBuf<Diagnostic>{}, project: u32 = 0,
    diag_class: DiagnosticClass = .General, subject: DiagnosticSubject = .None,
    ~init() {}
}

pub type DiagList = VecBuf<Diagnostic>;

fn fnvHashBytes(seed: u64, bytes: []const u8): u64 {
    let h: u64 = seed;
    for (b of bytes) { h ^= b as u64; h *%= 0x0000_0100_0000_01B3; }
    return h;
}

fn checksumAfter(previous: u64, block: []const u8): u64 {
    const bh = fnvHashBytes(0xCBF2_9CE4_8422_2325, block);
    let pair: [16]u8 = undefined;
    std.mem.writeInt(u64, pair[0..8], previous, .little);
    std.mem.writeInt(u64, pair[8..16], bh, .little);
    return fnvHashBytes(0xCBF2_9CE4_8422_2325, pair[0..16]);
}

pub fn encodeDiagnostics(diagnostics: []const Diagnostic): VecBuf<u8> {
    let out = Writer{};
    out.number(diagnostics.len);
    let i: usize = 0;
    while (i < diagnostics.len) : (i += 1) {
        const it = unsafe { &diagnostics[i] };
        out.writeDiagnostic(it);
        const rel = unsafe { it.related.slice() };
        out.number(rel.len);
        let r: usize = 0;
        while (r < rel.len) : (r += 1) {
            const rp = unsafe { &rel[r] };
            out.writeBytes(unsafe { rp.path.slice() });
            out.writeDiagnostic(rp);
        }
    }
    return move out.buf;
}

pub fn decodeDiagnostics(path: []const u8, bytes: []const u8): VecBuf<DiagList>? {
    let rd = Reader{ data: bytes };
    let lists = VecBuf<DiagList>{};
    while (rd.data.len > 0) {
        const c_opt = rd.number(); if (c_opt == null || c_opt.? == 0) return null;
        const count = c_opt.?;
        let list = VecBuf<Diagnostic>{};
        let i: usize = 0;
        while (i < count) : (i += 1) {
            if (d := rd.readDiagnostic(path)) {
                let diag = move d;
                const rc_opt = rd.number(); if (rc_opt == null) return null;
                let r: usize = 0;
                while (r < rc_opt.?) : (r += 1) {
                    const rp_opt = rd.readBytes(); if (rp_opt == null) return null;
                    if (rdiag := rd.readDiagnostic(rp_opt.?)) { diag.related.push(move rdiag); } else return null;
                }
                list.push(move diag);
            } else return null;
        }
        lists.push(move list);
    }
    return move lists;
}

struct Writer {
    buf: VecBuf<u8> = VecBuf<u8>{},

    fn number(*_, num_in: usize) {
        let num = num_in;
        while (num >= 0x80) { _.buf.push(((num & 0x7F) as u8) | 0x80); num >>= 7; }
        _.buf.push(num as u8);
    }
    fn writeU64(*_, v: u64) {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, tmp[0..8], v, .little);
        _.buf.extendSlice(tmp[0..8]);
    }
    fn writeBytes(*_, bytes: []const u8) { _.number(bytes.len); _.buf.extendSlice(bytes); }
    fn writePodValue(*_, comptime T: type, val: *const T!) { _.buf.extendSlice(unsafe { std.mem.asBytes(val) }); }
    fn writePodList(*_, comptime T: type, items: []const T) {
        const bytes = unsafe { std.mem.sliceAsBytes(items) };
        _.number(bytes.len); _.buf.extendSlice(bytes);
    }
    fn startBlock(*_): usize { const header = _.buf.len; _.writeU64(0); _.writeU64(0); return header; }
    fn endBlock(move _, header: usize, previous: u64): VecBuf<u8> {
        let b = move _.buf;
        const start = header + 16;
        const block = b.slice()[start..];
        let hdr: [16]u8 = undefined;
        std.mem.writeInt(u64, hdr[0..8], block.len as u64, .little);
        std.mem.writeInt(u64, hdr[8..16], checksumAfter(previous, block), .little);
        let i: usize = 0;
        while (i < 16) : (i += 1) unsafe { b.ptr.?[header + i] = hdr[i]; }
        return move b;
    }
    fn writeFile(*_, f: *const FileEntry!) {
        unsafe {
            _.writeBytes(f.path.slice()); _.writePodValue(Facts, &f.facts);
            _.writePodList(Edge, f.edges.slice()); _.writePodList(u32, f.redirects.slice());
            _.writeBytes(f.surface_bytes.slice()); _.writePodList([2]u64, f.variances.slice());
            _.writeBytes(f.results.semantic.slice()); _.writeBytes(f.results.declaration.slice());
            _.writePodList(u64, f.results.related.slice()); _.writePodList(u64, f.results.encounters.slice());
            if (df := f.results.declaration_file) { _.number(1); _.writeBytes(df.slice()); } else _.number(0);
        }
    }
    fn writeDiagnostic(*_, it: *const Diagnostic!) {
        unsafe {
            const nums: [10]u32 = [
                it.code, it.start, it.end, it.line, it.column, it.end_line, it.end_column,
                it.source_line, if (it.has_undefined_range) 1 else 0, @intFromEnum(it.category),
            ];
            for (n of nums) _.number(n as usize);
            _.writeBytes(it.text.slice()); _.number(it.source.len);
            let si: usize = 0;
            while (si < it.source.len) : (si += 1) _.writeBytes(it.source.ptr.?[si].slice());
            _.writeArgs(it.args.slice());
            let entries = VecBuf<*const MessageChain!>{};
            let pending = VecBuf<*const MessageChain!>{};
            let ci: usize = 0;
            while (ci < it.message_chain.len) : (ci += 1) pending.push(&it.message_chain.ptr.?[ci]);
            while (pending.len > 0) {
                pending.len -= 1;
                const entry = pending.ptr.?[pending.len];
                entries.push(entry);
                let ki: usize = 0;
                while (ki < entry.children.len) : (ki += 1) pending.push(&entry.children.ptr.?[ki]);
            }
            _.number(entries.len);
            let ei = entries.len;
            while (ei > 0) {
                ei -= 1;
                const entry = entries.ptr.?[ei];
                _.number(entry.children.len); _.number(entry.code as usize); _.writeArgs(entry.args.slice());
            }
        }
    }
    fn writeArgs(*_, args: []const ByteBuf) {
        _.number(args.len);
        let i: usize = 0;
        while (i < args.len) : (i += 1) _.writeBytes(args[i].slice());
    }
    ~init() {}
}

struct BlockRead { reader: Reader, checksum: u64 }

struct Reader {
    data: []const u8,

    fn number(*_): usize? {
        let num: usize = 0; let shift: u6 = 0;
        while (shift < 64) {
            if (_.data.len == 0) return null;
            const byte = _.data[0]; _.data = _.data[1..];
            num |= ((byte & 0x7F) as usize) << shift;
            if (byte < 0x80) return num;
            if (shift >= 57) return null;
            shift += 7;
        }
        return null;
    }
    fn readU32(*_): u32? {
        const n = _.number(); if (n == null || n.? > 0xFFFF_FFFF) return null;
        return n.? as u32;
    }
    fn readU64(*_): u64? {
        if (_.data.len < 8) return null;
        const v = std.mem.readInt(u64, _.data[0..8], .little);
        _.data = _.data[8..];
        return v;
    }
    fn readBytes(*_): ([]const u8)? {
        const len_opt = _.number(); if (len_opt == null) return null;
        const len = len_opt.?;
        if (_.data.len < len) return null;
        const s = _.data[0..len]; _.data = _.data[len..];
        return s;
    }
    fn readPodValue(*_, comptime T: type): T? {
        const sz = @sizeOf(T);
        if (_.data.len < sz) return null;
        let out: T = undefined;
        unsafe { let dst = std.mem.asBytes(&out); let i: usize = 0; while (i < sz) : (i += 1) dst[i] = _.data[i]; }
        _.data = _.data[sz..];
        return out;
    }
    fn readPodList(*_, comptime T: type): VecBuf<T>? {
        const raw_opt = _.readBytes(); if (raw_opt == null) return null;
        const raw = raw_opt.?; const sz = @sizeOf(T);
        if (sz == 0 || (raw.len % sz) != 0) return null;
        const count = raw.len / sz;
        let out = VecBuf<T>{}; out.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            let item: T = undefined;
            unsafe { let dst = std.mem.asBytes(&item); let k: usize = 0; while (k < sz) : (k += 1) dst[k] = raw[i * sz + k]; }
            out.push(item);
        }
        return move out;
    }
    fn readQueryKind(*_): QueryKind? {
        const idx = _.number(); if (idx == null) return null;
        return switch (idx.?) { 0 => .FileExists, 1 => .DirExists, 2 => .Realpath, 3 => .ReadDir, else => null };
    }
    fn readBlock(*_, checksum: u64): BlockRead? {
        let rest = Reader{ data: _.data };
        const blen_opt = rest.readU64(); if (blen_opt == null) return null;
        const exp_opt = rest.readU64(); if (exp_opt == null) return null;
        const blen = blen_opt.? as usize; const expected = exp_opt.?;
        if (rest.data.len < blen) return null;
        const block = rest.data[0..blen]; rest.data = rest.data[blen..];
        if (checksumAfter(checksum, block) != expected) return null;
        _.data = rest.data;
        return BlockRead{ reader: Reader{ data: block }, checksum: expected };
    }
    fn readFile(*_): FileEntry? {
        const path = _.readBytes(); if (path == null) return null;
        const facts = _.readPodValue(Facts); if (facts == null) return null;
        let edges = VecBuf<Edge>{}; if (v := _.readPodList(Edge)) { edges = move v; } else return null;
        let redirects = VecBuf<u32>{}; if (v := _.readPodList(u32)) { redirects = move v; } else return null;
        const surf = _.readBytes(); if (surf == null) return null;
        let variances = VecBuf<[2]u64>{}; if (v := _.readPodList([2]u64)) { variances = move v; } else return null;
        const sem = _.readBytes(); if (sem == null) return null;
        const decl = _.readBytes(); if (decl == null) return null;
        let related = VecBuf<u64>{}; if (v := _.readPodList(u64)) { related = move v; } else return null;
        let encounters = VecBuf<u64>{}; if (v := _.readPodList(u64)) { encounters = move v; } else return null;
        const has_df = _.number(); if (has_df == null) return null;
        let df: CowBytes? = null;
        if (has_df.? != 0) { const dfb = _.readBytes(); if (dfb == null) return null; df = CowBytes.fromBorrowed(dfb.?); }
        return FileEntry{
            path: CowBytes.fromBorrowed(path.?), facts: facts.?, edges: move edges, redirects: move redirects,
            surface_bytes: CowBytes.fromBorrowed(surf.?), variances: move variances,
            results: Results{
                semantic: CowBytes.fromBorrowed(sem.?), declaration: CowBytes.fromBorrowed(decl.?),
                related: move related, encounters: move encounters, declaration_file: move df,
            },
        };
    }
    fn readSurface(*_): Surface? {
        const dnum = _.number(); if (dnum == null) return null;
        const detail: Detail = switch (dnum.?) { 0 => .Opaque, 1 => .Imports, 2 => .Parts, else => return null };
        const dg = _.number(); if (dg == null) return null;
        const frame = _.readU64(); if (frame == null) return null;
        const specifiers = _.readU64(); if (specifiers == null) return null;
        const names = _.readU64(); if (names == null) return null;
        const aliases = _.readU64(); if (aliases == null) return null;
        let parts = VecBuf<SurfacePart>{}; if (v := _.readPodList(SurfacePart)) { parts = move v; } else return null;
        let uses = VecBuf<SurfaceUse>{}; if (v := _.readPodList(SurfaceUse)) { uses = move v; } else return null;
        let imports = VecBuf<SurfaceImport>{}; if (v := _.readPodList(SurfaceImport)) { imports = move v; } else return null;
        let exports = VecBuf<SurfaceExport>{}; if (v := _.readPodList(SurfaceExport)) { exports = move v; } else return null;
        let calls = VecBuf<SurfaceCall>{}; if (v := _.readPodList(SurfaceCall)) { calls = move v; } else return null;
        let ignoring_this = VecBuf<u32>{}; if (v := _.readPodList(u32)) { ignoring_this = move v; } else return null;
        let inferred = VecBuf<u64>{}; if (v := _.readPodList(u64)) { inferred = move v; } else return null;
        let exported_aliases = VecBuf<u32>{}; if (v := _.readPodList(u32)) { exported_aliases = move v; } else return null;
        const plen = parts.len;
        for (u of uses.slice()) { if ((u.src_part as usize) >= plen || (u.dst_part as usize) >= plen) return null; }
        for (ex of exports.slice()) { if ((ex.part as usize) >= plen) return null; }
        for (ea of exported_aliases.slice()) { if ((ea as usize) >= plen) return null; }
        for (im of imports.slice()) { if (im.part != NO_PART && (im.part as usize) >= plen) return null; }
        for (cl of calls.slice()) { if (cl.part != NO_PART && (cl.part as usize) >= plen) return null; }
        return Surface{
            detail: detail, declares_globals: dg.? != 0, frame: frame.?, specifiers: specifiers.?,
            names: names.?, aliases: aliases.?, parts: move parts, uses: move uses, imports: move imports,
            exports: move exports, calls: move calls, ignoring_this: move ignoring_this,
            inferred: move inferred, exported_aliases: move exported_aliases,
        };
    }
    fn readArgs(*_): VecBuf<ByteBuf>? {
        const count = _.number(); if (count == null) return null;
        let out = VecBuf<ByteBuf>{};
        let i: usize = 0;
        while (i < count.?) : (i += 1) {
            const b = _.readBytes(); if (b == null) return null;
            let item = VecBuf<u8>{}; item.extendSlice(b.?); out.push(move item);
        }
        return move out;
    }
    fn readMessageChain(*_): VecBuf<MessageChain>? {
        const count = _.number(); if (count == null) return null;
        let chain = VecBuf<MessageChain>{};
        let i: usize = 0;
        while (i < count.?) : (i += 1) {
            const cc = _.number(); if (cc == null || cc.? > chain.len) return null;
            const split_at = chain.len - cc.?;
            let children = VecBuf<MessageChain>{};
            let k = split_at;
            while (k < chain.len) : (k += 1) children.push(unsafe { move chain.ptr.?[k] });
            chain.len = split_at;
            const code = _.readU32(); if (code == null) return null;
            let args = VecBuf<ByteBuf>{}; if (a := _.readArgs()) { args = move a; } else return null;
            chain.push(MessageChain{ code: code.?, args: move args, children: move children });
        }
        return move chain;
    }
    fn readDiagnostic(*_, path: []const u8): Diagnostic? {
        const code = _.readU32(); if (code == null) return null;
        const start = _.readU32(); if (start == null) return null;
        const end = _.readU32(); if (end == null) return null;
        const line = _.readU32(); if (line == null) return null;
        const column = _.readU32(); if (column == null) return null;
        const end_line = _.readU32(); if (end_line == null) return null;
        const end_column = _.readU32(); if (end_column == null) return null;
        const source_line = _.readU32(); if (source_line == null) return null;
        const has_undef = _.number(); if (has_undef == null) return null;
        const cat_n = _.number(); if (cat_n == null) return null;
        const category: Category = switch (cat_n.?) { 0 => .Warning, 1 => .Error, 2 => .Suggestion, 3 => .Message, else => return null };
        const text_b = _.readBytes(); if (text_b == null) return null;
        let text = VecBuf<u8>{}; text.extendSlice(text_b.?);
        const src_count = _.number(); if (src_count == null) return null;
        let source = VecBuf<ByteBuf>{};
        let si: usize = 0;
        while (si < src_count.?) : (si += 1) {
            const lb = _.readBytes(); if (lb == null) return null;
            let line_buf = VecBuf<u8>{}; line_buf.extendSlice(lb.?); source.push(move line_buf);
        }
        let args = VecBuf<ByteBuf>{}; if (a := _.readArgs()) { args = move a; } else return null;
        let mc = VecBuf<MessageChain>{}; if (m := _.readMessageChain()) { mc = move m; } else return null;
        let pbuf = VecBuf<u8>{}; pbuf.extendSlice(path);
        return Diagnostic{
            path: move pbuf, code: code.?, start: start.?, end: end.?, line: line.?, column: column.?,
            end_line: end_line.?, end_column: end_column.?, source_line: source_line.?,
            has_undefined_range: has_undef.? != 0, category: category,
            text: move text, source: move source, args: move args, message_chain: move mc,
        };
    }
}
