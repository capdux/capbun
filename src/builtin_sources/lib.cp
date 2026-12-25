// Source: bun-v1.5.0 src/builtin_sources/lib.rs | Eco: decouple
//! Manifest parser and embedded archive reader for Bun's builtin JS/TS sources.

const HEADER: []const u8 = "bun-builtins-manifest\t6";
pub const VIRTUAL_ROOT: []const u8 = "/$bun/js/";
const NAME_LEN: usize = 63;
const RECORD_LEN: usize = 1 + NAME_LEN + 4 + 4 + 4;

pub struct OwnedSlice {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,

    static fn empty(): OwnedSlice { return OwnedSlice{ ptr: null, len_val: 0 }; }

    static fn fromSlice(data: []const u8): OwnedSlice {
        if (data.len == 0) return OwnedSlice.empty();
        unsafe {
            let buf = std.heap.c_allocator.alloc(u8, data.len) catch @panic("OOM");
            @memcpy(buf, data);
            return OwnedSlice{ ptr: buf.ptr, len_val: buf.len };
        }
    }

    static fn concat2(a: []const u8, b: []const u8): OwnedSlice {
        const total = a.len + b.len;
        if (total == 0) return OwnedSlice.empty();
        unsafe {
            let buf = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            @memcpy(buf[0..a.len], a);
            @memcpy(buf[a.len..total], b);
            return OwnedSlice{ ptr: buf.ptr, len_val: buf.len };
        }
    }

    static fn joinTwo(a: []const u8, sep: u8, b: []const u8): OwnedSlice {
        const total = a.len + 1 + b.len;
        unsafe {
            let buf = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            @memcpy(buf[0..a.len], a);
            buf[a.len] = sep;
            @memcpy(buf[a.len + 1 .. total], b);
            return OwnedSlice{ ptr: buf.ptr, len_val: buf.len };
        }
    }

    fn asSlice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr.?[0.._.len_val] }; }

    ~init() {
        if (_.len_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.len_val]); }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

pub struct RangePair { start: u32, end: u32 }

pub struct RangeList {
    ptr: ([*]RangePair!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): RangeList { return RangeList{ ptr: null, len_val: 0, cap_val: 0 }; }

    fn asSlice(): []const RangePair {
        if (_.len_val == 0) { let empty_arr: [0]RangePair = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn push(*_, item: RangePair) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(RangePair, new_cap) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Module {
    id: u32,
    path: OwnedSlice?,
    specifier: OwnedSlice?,

    fn pathSlice(): ([]const u8)? { return if (_.path == null) null else _.path.?.asSlice(); }
    fn specifierSlice(): ([]const u8)? { return if (_.specifier == null) null else _.specifier.?.asSlice(); }
    ~init() {
        if (_.path != null) _.path.?.~init();
        if (_.specifier != null) _.specifier.?.~init();
    }
}

pub struct PartSeenByEveryFile {
    seen: RangeList,
    asked: RangeList,
    ~init() { _.seen.~init(); _.asked.~init(); }
}

pub struct Native {
    name: OwnedSlice,
    is_also_member_of_global_this: bool,
    ~init() { _.name.~init(); }
}

pub struct SlicePair {
    key: OwnedSlice,
    val: OwnedSlice,
    ~init() { _.key.~init(); _.val.~init(); }
}

pub struct FileDeclEntry {
    file: OwnedSlice,
    part: PartSeenByEveryFile,
    ~init() { _.file.~init(); _.part.~init(); }
}

pub struct FunctionIdEntry {
    key: OwnedSlice,
    id: u32,
    ~init() { _.key.~init(); }
}

pub struct U32Pair { first: u32, second: u32 }
struct PendingFunction { id: u32, file: []const u8, line: usize }
struct FileIndexEntry { file: []const u8, idx: u32 }

struct RaiiList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): RaiiList<T> { return RaiiList<T>{ ptr: null, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }

    fn asSlice(): []const T {
        if (_.len_val == 0) { let empty_arr: [0]T = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn asMutSlice(*_): []T {
        if (_.len_val == 0) { let empty_arr: [0]T = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn push(*_, move item: T) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(T, new_cap) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

struct PodList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PodList<T> { return PodList<T>{ ptr: null, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }

    fn asSlice(): []const T {
        if (_.len_val == 0) { let empty_arr: [0]T = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn asMutSlice(*_): []T {
        if (_.len_val == 0) { let empty_arr: [0]T = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(T, new_cap) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct ParseError { line: usize }

pub union(enum) ParseResult {
    Ok: Manifest,
    Err: ParseError,
    ~init() { switch (_) { .Ok => |*m| m.~init(), .Err => {} } }
}

fn compareBytes(a: []const u8, b: []const u8): std.math.Order { return std.mem.order(u8, a, b); }
fn lessFuncId(_: void, a: FunctionIdEntry, b: FunctionIdEntry): bool { return compareBytes(a.key.asSlice(), b.key.asSlice()) == .lt; }
fn lessFileDecl(_: void, a: FileDeclEntry, b: FileDeclEntry): bool { return compareBytes(a.file.asSlice(), b.file.asSlice()) == .lt; }
fn lessFileIndex(_: void, a: FileIndexEntry, b: FileIndexEntry): bool { return compareBytes(a.file, b.file) == .lt; }
fn lessU32Pair(_: void, a: U32Pair, b: U32Pair): bool { return a.first < b.first; }

fn parseU32(field: []const u8): u32? {
    if (field.len == 0) return null;
    let val: u64 = 0;
    for (b of field) {
        if (b < '0' || b > '9') return null;
        val = val * 10 + @as(u64, b - '0');
        if (val > std.math.maxInt(u32)) return null;
    }
    return @as(u32, @truncate(val));
}

fn parseRanges(field: []const u8): RangeList? {
    if (std.mem.eql(u8, field, "-")) return RangeList.init();
    let out = RangeList.init();
    let it = std.mem.splitScalar(u8, field, ' ');
    while (start_tok := it.next()) {
        const end_tok = it.next() ?? return null;
        const s = parseU32(start_tok) ?? return null;
        const e = parseU32(end_tok) ?? return null;
        out.push(RangePair{ start: s, end: e });
    }
    return move out;
}

fn parseOptional(field: []const u8): OwnedSlice? {
    return if (std.mem.eql(u8, field, "-")) null else OwnedSlice.fromSlice(field);
}

fn nextNonEmptyField(it: *std.mem.SplitIterator(u8, .scalar)): ([]const u8)? {
    const tok = it.next() ?? return null;
    return if (tok.len == 0) null else tok;
}

pub struct Manifest {
    defines_list: RaiiList<SlicePair>,
    natives_list: RaiiList<Native>,
    modules_list: RaiiList<Module>,
    function_files_list: RaiiList<OwnedSlice>,
    module_declarations_list: RaiiList<OwnedSlice>,
    files_declaring_for_every_file: RaiiList<FileDeclEntry>,
    builtin_functions: RaiiList<FunctionIdEntry>,
    function_file_indexes: PodList<U32Pair>,
    parts_of_modules: RaiiList<SlicePair>,

    static fn init(): Manifest {
        return Manifest{
            defines_list: RaiiList<SlicePair>.init(),
            natives_list: RaiiList<Native>.init(),
            modules_list: RaiiList<Module>.init(),
            function_files_list: RaiiList<OwnedSlice>.init(),
            module_declarations_list: RaiiList<OwnedSlice>.init(),
            files_declaring_for_every_file: RaiiList<FileDeclEntry>.init(),
            builtin_functions: RaiiList<FunctionIdEntry>.init(),
            function_file_indexes: PodList<U32Pair>.init(),
            parts_of_modules: RaiiList<SlicePair>.init(),
        };
    }

    static fn parse(text: []const u8): ParseResult {
        let manifest = Manifest.init();
        let functions = PodList<PendingFunction>.init();
        let line_it = std.mem.splitScalar(u8, text, '\n');
        let line_idx: usize = 0;

        while (line := line_it.next()) : (line_idx += 1) {
            const line_no = line_idx + 1;
            if (line_idx == 0) {
                if (!std.mem.eql(u8, line, HEADER)) return ParseResult{ Err: ParseError{ line: line_no } };
                continue;
            }
            if (line.len == 0) continue;

            let fields = std.mem.splitScalar(u8, line, '\t');
            const kind = fields.next() ?? return ParseResult{ Err: ParseError{ line: line_no } };

            if (std.mem.eql(u8, kind, "define")) {
                const k = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const v = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.defines_list.push(SlicePair{ key: OwnedSlice.fromSlice(k), val: OwnedSlice.fromSlice(v) });
            } else if (std.mem.eql(u8, kind, "native")) {
                const n = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const mode = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                let is_member: bool = false;
                if (std.mem.eql(u8, mode, "name")) {
                    is_member = false;
                } else if (std.mem.eql(u8, mode, "name-or-member")) {
                    is_member = true;
                } else {
                    return ParseResult{ Err: ParseError{ line: line_no } };
                }
                manifest.natives_list.push(Native{ name: OwnedSlice.fromSlice(n), is_also_member_of_global_this: is_member });
            } else if (std.mem.eql(u8, kind, "module")) {
                const id_s = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const p_s = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const sp_s = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const id = parseU32(id_s) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.modules_list.push(Module{ id: id, path: parseOptional(p_s), specifier: parseOptional(sp_s) });
            } else if (std.mem.eql(u8, kind, "functions")) {
                const f = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.function_files_list.push(OwnedSlice.fromSlice(f));
            } else if (std.mem.eql(u8, kind, "declarations")) {
                const d = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.module_declarations_list.push(OwnedSlice.fromSlice(d));
            } else if (std.mem.eql(u8, kind, "declares-for-every-file")) {
                const f = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const s_tok = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const a_tok = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                let seen = parseRanges(s_tok) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                let asked = parseRanges(a_tok) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.files_declaring_for_every_file.push(FileDeclEntry{
                    file: OwnedSlice.fromSlice(f),
                    part: PartSeenByEveryFile{ seen: move seen, asked: move asked },
                });
            } else if (std.mem.eql(u8, kind, "part")) {
                const p = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const w = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.parts_of_modules.push(SlicePair{ key: OwnedSlice.fromSlice(p), val: OwnedSlice.fromSlice(w) });
            } else if (std.mem.eql(u8, kind, "function")) {
                const id_s = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const file_s = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const fn_s = nextNonEmptyField(&fields) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                const id = parseU32(id_s) ?? return ParseResult{ Err: ParseError{ line: line_no } };
                manifest.builtin_functions.push(FunctionIdEntry{ key: OwnedSlice.joinTwo(file_s, '\t', fn_s), id: id });
                functions.push(PendingFunction{ id: id, file: file_s, line: line_no });
            } else {
                return ParseResult{ Err: ParseError{ line: line_no } };
            }
        }

        const empty_ctx: void = undefined;
        std.mem.sort(FunctionIdEntry, manifest.builtin_functions.asMutSlice(), empty_ctx, lessFuncId);
        std.mem.sort(FileDeclEntry, manifest.files_declaring_for_every_file.asMutSlice(), empty_ctx, lessFileDecl);

        let sorted_files = PodList<FileIndexEntry>.init();
        const ff_slice = manifest.function_files_list.asSlice();
        let fi: usize = 0;
        while (fi < ff_slice.len) : (fi += 1) {
            sorted_files.push(FileIndexEntry{ file: ff_slice[fi].asSlice(), idx: @as(u32, @intCast(fi)) });
        }
        std.mem.sort(FileIndexEntry, sorted_files.asMutSlice(), empty_ctx, lessFileIndex);

        const sorted_slice = sorted_files.asSlice();
        for (pending of functions.asSlice()) {
            let lo: usize = 0;
            let hi: usize = sorted_slice.len;
            let found_idx: u32? = null;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const ord = compareBytes(sorted_slice[mid].file, pending.file);
                if (ord == .eq) { found_idx = sorted_slice[mid].idx; break; }
                if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
            }
            const file_index = found_idx ?? return ParseResult{ Err: ParseError{ line: pending.line } };
            manifest.function_file_indexes.push(U32Pair{ first: pending.id, second: file_index });
        }
        std.mem.sort(U32Pair, manifest.function_file_indexes.asMutSlice(), empty_ctx, lessU32Pair);
        return ParseResult{ Ok: move manifest };
    }

    fn defines(): []const SlicePair { return _.defines_list.asSlice(); }
    fn natives(): []const Native { return _.natives_list.asSlice(); }
    fn modules(): []const Module { return _.modules_list.asSlice(); }
    fn functionFiles(): []const OwnedSlice { return _.function_files_list.asSlice(); }
    fn moduleDeclarations(): []const OwnedSlice { return _.module_declarations_list.asSlice(); }

    fn resolve(specifier: []const u8, importer: []const u8): u32? {
        if (id := _.moduleBySpecifier(specifier)) return id;
        let dir: []const u8 = "";
        if (slash := std.mem.lastIndexOfScalar(u8, importer, '/')) dir = importer[0..slash];
        if (id := _.resolvePath(dir, specifier)) return id;
        return _.resolvePath("", specifier);
    }

    fn resolvePath(directory: []const u8, specifier: []const u8): u32? {
        let parts = PodList<[]const u8>.init();
        let d_it = std.mem.splitScalar(u8, directory, '/');
        while (p := d_it.next()) {
            if (p.len == 0 || std.mem.eql(u8, p, ".")) continue;
            if (std.mem.eql(u8, p, "..")) { if (parts.pop() == null) return null; } else parts.push(p);
        }
        let s_it = std.mem.splitScalar(u8, specifier, '/');
        while (p := s_it.next()) {
            if (p.len == 0 || std.mem.eql(u8, p, ".")) continue;
            if (std.mem.eql(u8, p, "..")) { if (parts.pop() == null) return null; } else parts.push(p);
        }

        const p_slice = parts.asSlice();
        let total_len: usize = 0;
        let pi: usize = 0;
        while (pi < p_slice.len) : (pi += 1) {
            if (pi > 0) total_len += 1;
            total_len += p_slice[pi].len;
        }
        let joined = OwnedSlice.empty();
        if (total_len > 0) {
            unsafe {
                let buf = std.heap.c_allocator.alloc(u8, total_len) catch @panic("OOM");
                let pos: usize = 0;
                pi = 0;
                while (pi < p_slice.len) : (pi += 1) {
                    if (pi > 0) { buf[pos] = '/'; pos += 1; }
                    @memcpy(buf[pos .. pos + p_slice[pi].len], p_slice[pi]);
                    pos += p_slice[pi].len;
                }
                joined = OwnedSlice{ ptr: buf.ptr, len_val: buf.len };
            }
        }

        const exts: [3][]const u8 = ["", ".ts", ".js"];
        for (ext of exts) {
            const cand = OwnedSlice.concat2(joined.asSlice(), ext);
            const cand_s = cand.asSlice();
            for (m of _.modules_list.asSlice()) {
                if (mp := m.pathSlice()) { if (std.mem.eql(u8, mp, cand_s)) return m.id; }
            }
        }
        return null;
    }

    fn module(id: u32): (*const Module)? {
        const ms = _.modules_list.asSlice();
        let i: usize = 0;
        while (i < ms.len) : (i += 1) { if (ms[i].id == id) return &ms[i]; }
        return null;
    }

    fn moduleBySpecifier(specifier: []const u8): u32? {
        for (m of _.modules_list.asSlice()) {
            if (sp := m.specifierSlice()) { if (std.mem.eql(u8, sp, specifier)) return m.id; }
        }
        return null;
    }

    fn hasSource(id: u32): bool {
        if (m := _.module(id)) return m.path != null;
        return false;
    }

    fn moduleHeldInPart(module_id: u32): u32? {
        const m = _.module(module_id) ?? return null;
        const p = m.pathSlice() ?? return null;
        let whole_path: ([]const u8)? = null;
        for (entry of _.parts_of_modules.asSlice()) {
            if (std.mem.eql(u8, entry.key.asSlice(), p)) { whole_path = entry.val.asSlice(); break; }
        }
        const wp = whole_path ?? return null;
        for (cand of _.modules_list.asSlice()) {
            if (cp := cand.pathSlice()) { if (std.mem.eql(u8, cp, wp)) return cand.id; }
        }
        return null;
    }

    fn declaresForEveryFile(file: []const u8): bool { return _.partSeenByEveryFile(file) != null; }

    fn partSeenByEveryFile(file: []const u8): (*const PartSeenByEveryFile)? {
        const files = _.files_declaring_for_every_file.asSlice();
        let lo: usize = 0;
        let hi: usize = files.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = compareBytes(files[mid].file.asSlice(), file);
            if (ord == .eq) return &files[mid].part;
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    fn builtinFunctionId(path: []const u8, name: []const u8): u32? {
        let trimmed = path;
        if (std.mem.startsWith(u8, path, VIRTUAL_ROOT)) trimmed = path[VIRTUAL_ROOT.len..];
        const key = OwnedSlice.joinTwo(trimmed, '\t', name);
        const key_s = key.asSlice();
        const funcs = _.builtin_functions.asSlice();
        let lo: usize = 0;
        let hi: usize = funcs.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = compareBytes(funcs[mid].key.asSlice(), key_s);
            if (ord == .eq) return funcs[mid].id;
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    fn functionFile(function_id: u32): ([]const u8)? {
        const indexes = _.function_file_indexes.asSlice();
        let lo: usize = 0;
        let hi: usize = indexes.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (indexes[mid].first == function_id) {
                return _.function_files_list.asSlice()[@as(usize, indexes[mid].second)].asSlice();
            }
            if (indexes[mid].first < function_id) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    ~init() {
        _.defines_list.~init();
        _.natives_list.~init();
        _.modules_list.~init();
        _.function_files_list.~init();
        _.module_declarations_list.~init();
        _.files_declaring_for_every_file.~init();
        _.builtin_functions.~init();
        _.function_file_indexes.~init();
        _.parts_of_modules.~init();
    }
}

/// Decoupled decompression hooks supplied by host runtime (e.g. `bun_zstd` + embedded archive).
pub type DecompressFn = *const fn ([]const u8) OwnedSlice?;
pub type DecompressWithPrefixFn = *const fn ([]const u8, []const u8) OwnedSlice?;
pub type EvaluatedTextFn = *const fn (u32) ([]const u8)?;

pub struct ArchiveHooks {
    archive_bytes: []const u8,
    decompress: DecompressFn,
    decompress_with_prefix: DecompressWithPrefixFn,
    evaluated_text: EvaluatedTextFn,
}

fn u32At(bytes: []const u8): usize {
    return @as(usize, @as(u32, bytes[0]) | (@as(u32, bytes[1]) << 8) | (@as(u32, bytes[2]) << 16) | (@as(u32, bytes[3]) << 24));
}

fn recordName(record: []const u8): []const u8 { return record[1 .. 1 + @as(usize, record[0])]; }

pub struct Archive {
    manifest_val: Manifest,
    paths: RaiiList<OwnedSlice>,
    has_path: PodList<bool>,
    records_buf: OwnedSlice,
    hooks: ArchiveHooks,

    static fn open(hooks: ArchiveHooks): Archive? {
        if (hooks.archive_bytes.len < 4) return null;
        const toc_len = u32At(hooks.archive_bytes);
        if (4 + toc_len > hooks.archive_bytes.len) return null;
        const decompress_fn = hooks.decompress;
        let records_buf = decompress_fn(hooks.archive_bytes[4 .. 4 + toc_len]) ?? return null;
        const manifest_bytes = Archive.readWithRecords(records_buf.asSlice(), hooks, "manifest") ?? return null;
        let parsed = Manifest.parse(manifest_bytes.asSlice());
        switch (parsed) {
            .Err => return null,
            .Ok => |*m| {
                let paths = RaiiList<OwnedSlice>.init();
                let has_path = PodList<bool>.init();
                for (mod of m.modules()) {
                    const mp = mod.pathSlice() ?? continue;
                    const idx = @as(usize, mod.id);
                    while (paths.len() <= idx) {
                        paths.push(OwnedSlice.empty());
                        has_path.push(false);
                    }
                    unsafe {
                        paths.asMutSlice()[idx].~init();
                        paths.asMutSlice()[idx] = OwnedSlice.concat2(VIRTUAL_ROOT, mp);
                        has_path.asMutSlice()[idx] = true;
                    }
                }
                const moved_m = move m.*;
                return Archive{
                    manifest_val: move moved_m,
                    paths: move paths,
                    has_path: move has_path,
                    records_buf: move records_buf,
                    hooks: hooks,
                };
            },
        }
    }

    fn manifest(*_): *const Manifest { return &_.manifest_val; }

    fn path(id: u32): ([]const u8)? {
        const idx = @as(usize, id);
        if (idx >= _.has_path.len() || !_.has_path.asSlice()[idx]) return null;
        return _.paths.asSlice()[idx].asSlice();
    }

    static fn findRecord(records_bytes: []const u8, name: []const u8): usize? {
        const count = records_bytes.len / RECORD_LEN;
        let lo: usize = 0;
        let hi: usize = count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = records_bytes[mid * RECORD_LEN .. (mid + 1) * RECORD_LEN];
            const ord = compareBytes(recordName(rec), name);
            if (ord == .eq) return mid;
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    static fn readWithRecords(records_bytes: []const u8, hooks: ArchiveHooks, name: []const u8): OwnedSlice? {
        const idx = Archive.findRecord(records_bytes, name) ?? return null;
        const numbers = records_bytes[idx * RECORD_LEN + 1 + NAME_LEN .. (idx + 1) * RECORD_LEN];
        const files = hooks.archive_bytes[4 + u32At(hooks.archive_bytes) ..];
        const offset = u32At(numbers[0..4]);
        const length = u32At(numbers[4..8]);
        const frame = files[offset .. offset + length];
        const prefix_tag = u32At(numbers[8..12]);
        const decompress_fn = hooks.decompress;
        if (prefix_tag == 0) return decompress_fn(frame);
        const eval_fn = hooks.evaluated_text;
        const prefix = eval_fn(@as(u32, @intCast(prefix_tag - 1))) ?? return null;
        const decompress_prefix_fn = hooks.decompress_with_prefix;
        return decompress_prefix_fn(frame, prefix);
    }

    fn read(name: []const u8): OwnedSlice? { return Archive.readWithRecords(_.records_buf.asSlice(), _.hooks, name); }
    fn has(name: []const u8): bool { return Archive.findRecord(_.records_buf.asSlice(), name) != null; }

    ~init() {
        _.manifest_val.~init();
        _.paths.~init();
        _.has_path.~init();
        _.records_buf.~init();
    }
}
