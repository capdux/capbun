// Source: bun-v1.5.0 src/sourcemap_jsc/CodeCoverage.rs | Eco: bun-only
// Code coverage reporting and byte range mapping for JSC.
import std from "std";
import bun from "bun";

const LinesHits = bun.collections.BabyList(u32);
const Bitset = bun.bit_set.DynamicBitSetUnmanaged;
const LineOffsetTable = bun.SourceMap.LineOffsetTable;
const LineOffsetList = LineOffsetTable.List;
const BlockList = std.array_list.Aligned(Block, null);
const SourceIDList = std.array_list.Aligned(i32, null);
const Output = bun.Output;
const prettyFmt = Output.prettyFmt;
const ByteRangeMappingHashMap = std.HashMap(u64, ByteRangeMapping, bun.IdentityContext(u64), std.hash_map.default_max_load_percentage);
const Cursor = bun.SourceMap.InternalSourceMap.Cursor;
const Mapping = bun.SourceMap.Mapping;
const AllocatingWriter = std.Io.Writer.Allocating;

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}

pub struct DeinitWithAllocGuard<T> {
    ptr: *T!,
    allocator: std.mem.Allocator,
    ~init() {
        _.ptr.deinit(_.allocator);
    }
}

pub struct ErrDeinitWithAllocGuard<T> {
    ptr: *T!,
    allocator: std.mem.Allocator,
    armed: bool = true,
    ~init() {
        if (_.armed) {
            _.ptr.deinit(_.allocator);
        }
    }
}

pub struct DerefOptGuard<T> {
    opt: T,
    ~init() {
        if (v := _.opt) {
            v.deref();
        }
    }
}

@c struct BasicBlockRange {
    startOffset: c_int = 0,
    endOffset: c_int = 0,
    hasExecuted: bool = false,
    executionCount: usize = 0,
}

pub struct FreeSliceGuard<T> {
    slice: []T,
    allocator: std.mem.Allocator,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub struct ByteRange {
    start: u32,
    end: u32,
}

pub struct Fraction {
    functions: f64 = 0.9,
    lines: f64 = 0.9,
    stmts: f64 = 0.75,
    failing: bool = false,
}

pub struct Block {
    start_line: u32 = 0,
    end_line: u32 = 0,
}

enum BraceKind {
    block,
    object,
    template_expr,
}

enum PrevTokenKind {
    stmt_or_block,
    expr_ok,
    rparen,
    ident_or_kw,
}

struct Generator {
    allocator: std.mem.Allocator,
    byte_range_mapping: *ByteRangeMapping,
    result: *(Report?)!,

    @c pub fn do(
        *_,
        blocks_ptr: [*]const BasicBlockRange!,
        blocks_len: usize,
        function_start_offset: usize,
        ignore_sourcemap: bool,
    ) {
        const end = blocks_len;
        const blocks = unsafe { blocks_ptr[0..function_start_offset] };
        const function_blocks = unsafe { blocks_ptr[function_start_offset..end] };

        if (blocks.len == 0) {
            return;
        }

        let rep = _.byte_range_mapping.generateReportFromBlocks(
            _.allocator,
            _.byte_range_mapping.source_url,
            blocks,
            function_blocks,
            ignore_sourcemap,
        ) catch return;
        unsafe {
            if (_.result.* != null) {
                _.result.*.?.merge(_.allocator, &rep);
                rep.deinit(_.allocator);
            } else {
                _.result.* = rep;
            }
        }
    }
}

type GeneratorCallback = *const fn (
    gen: *Generator,
    blocks_ptr: [*]const BasicBlockRange!,
    blocks_len: usize,
    function_start_offset: usize,
    ignore_sourcemap: bool,
) callconv(.c) void;

extern fn CodeCoverage__withBlocksAndFunctions(
    vm: *bun.jsc.VM,
    source_id: i32,
    ctx: *!,
    ignore_sourcemap: bool,
    cb: GeneratorCallback,
): bool;

pub struct Report {
    source_url: bun.jsc.ZigString.Slice,
    executable_lines: Bitset,
    lines_which_have_executed: Bitset,
    line_hits: LinesHits = {},
    functions: BlockList,
    functions_which_have_executed: Bitset,
    stmts_which_have_executed: Bitset,
    stmts: BlockList,
    total_lines: u32 = 0,

    pub fn linesCoverageFraction(): f64 {
        let intersected: Bitset = bun.handleOom(_.executable_lines.clone(bun.default_allocator));
        const _guard_intersected = DeinitWithAllocGuard<Bitset>{ ptr: &intersected, allocator: bun.default_allocator };
        intersected.setIntersection(_.lines_which_have_executed);

        const total_count: f64 = @floatFromInt(_.executable_lines.count());
        if (total_count == 0) {
            return 1.0;
        }

        const intersected_count: f64 = @floatFromInt(intersected.count());
        return intersected_count / total_count;
    }

    pub fn stmtsCoverageFraction(): f64 {
        const total_count: f64 = @floatFromInt(_.stmts.items.len);
        if (total_count == 0) {
            return 1.0;
        }
        const exec_count: f64 = @floatFromInt(_.stmts_which_have_executed.count());
        return exec_count / total_count;
    }

    pub fn functionCoverageFraction(): f64 {
        const total_count: f64 = @floatFromInt(_.functions.items.len);
        if (total_count == 0) {
            return 1.0;
        }
        const exec_count: f64 = @floatFromInt(_.functions_which_have_executed.count());
        return exec_count / total_count;
    }

    pub const Text = ReportText;
    pub const Lcov = ReportLcov;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.executable_lines.deinit(allocator);
        _.lines_which_have_executed.deinit(allocator);
        _.line_hits.deinit(allocator);
        _.functions.deinit(allocator);
        _.stmts.deinit(allocator);
        _.functions_which_have_executed.deinit(allocator);
        _.stmts_which_have_executed.deinit(allocator);
    }

    static fn mergeBitset(dst: *Bitset, src: Bitset) {
        if (dst.bit_length == src.bit_length) {
            dst.setUnion(src);
        } else {
            let it = src.iterator({});
            while (line := it.next()) {
                if (line < dst.bit_length) dst.set(line);
            }
        }
    }

    pub fn merge(*_, allocator: std.mem.Allocator, other: *const Report) {
        mergeBitset(&_.executable_lines, other.executable_lines);
        mergeBitset(&_.lines_which_have_executed, other.lines_which_have_executed);
        const hits_len = @min(_.line_hits.len, other.line_hits.len);
        let dst_hits = _.line_hits.slice();
        const src_hits = other.line_hits.slice();
        for (idx of 0..hits_len) dst_hits[idx] +|= src_hits[idx];

        let fn_it = other.functions_which_have_executed.iterator({});
        while (fn_idx := fn_it.next()) {
            if (fn_idx >= other.functions.items.len) continue;
            const target_fn = other.functions.items[fn_idx];
            let matched = false;
            for (k of 0.._.functions.items.len) {
                const cur_fn = _.functions.items[k];
                if (cur_fn.start_line == target_fn.start_line && cur_fn.end_line == target_fn.end_line) {
                    _.functions_which_have_executed.set(@as(usize, @intCast(k)));
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                const new_idx = _.functions.items.len;
                bun.handleOom(_.functions.append(allocator, target_fn));
                bun.handleOom(_.functions_which_have_executed.resize(allocator, new_idx + 1, false));
                _.functions_which_have_executed.set(new_idx);
            }
        }

        let stmt_it = other.stmts_which_have_executed.iterator({});
        while (stmt_idx := stmt_it.next()) {
            if (stmt_idx >= other.stmts.items.len) continue;
            const target_stmt = other.stmts.items[stmt_idx];
            for (k of 0.._.stmts.items.len) {
                const cur_stmt = _.stmts.items[k];
                if (cur_stmt.start_line == target_stmt.start_line && cur_stmt.end_line == target_stmt.end_line) {
                    _.stmts_which_have_executed.set(@as(usize, @intCast(k)));
                    break;
                }
            }
        }
    }

    pub static fn generate(
        globalThis: *bun.jsc.JSGlobalObject,
        allocator: std.mem.Allocator,
        byte_range_mapping: *ByteRangeMapping,
        ignore_sourcemap_: bool,
    ): Report? {
        bun.jsc.markBinding(@src());
        const vm = globalThis.vm();
        let result: Report? = null;
        let generator = Generator{ result: unsafe { *result! }, allocator: allocator, byte_range_mapping: byte_range_mapping };
        let any_ok = false;
        for (sid of byte_range_mapping.source_ids.items) {
            if (unsafe { CodeCoverage__withBlocksAndFunctions(vm, sid, *generator as *!, ignore_sourcemap_, &Generator.do) }) any_ok = true;
        }
        return if (any_ok) result else null;
    }

    /// Returns `source_url` relative to `base_path` when it is a filesystem path
    /// that fits within `bun.PathBuffer`; otherwise returns `source_url` as-is
    /// (e.g. long `data:` URLs) to avoid overflowing `bun.path.relative`'s fixed buffer.
    pub static fn relativeSourceUrl(base_path: []const u8, source_url: []const u8): []const u8 {
        if (base_path.len == 0 ||
            bun.strings.startsWith(source_url, "data:") ||
            base_path.len + source_url.len + 2 >= bun.MAX_PATH_BYTES)
        {
            return source_url;
        }
        return bun.path.relative(base_path, source_url);
    }
}

pub struct ReportText {
    pub static fn writeFormatWithValues(
        filename: []const u8,
        max_filename_length: usize,
        vals: Fraction,
        failing: Fraction,
        failed: bool,
        writer: *std.Io.Writer,
        indent_name: bool,
        comptime enable_colors: bool,
    ): ! {
        @if (enable_colors) {
            if (failed) {
                writer.writeAll(prettyFmt("<r><b><red>", true))?;
            } else {
                writer.writeAll(prettyFmt("<r><b><green>", true))?;
            }
        }

        if (indent_name) {
            writer.writeAll(" ")?;
        }

        writer.writeAll(filename)?;
        const pad_extra: usize = @intFromBool(!indent_name);
        writer.splatByteAll(' ', (max_filename_length -| filename.len) + pad_extra)?;
        writer.writeAll(prettyFmt("<r><d> | <r>", enable_colors))?;

        @if (enable_colors) {
            if (vals.functions < failing.functions) {
                writer.writeAll(prettyFmt("<b><red>", true))?;
            } else {
                writer.writeAll(prettyFmt("<b><green>", true))?;
            }
        }

        writer.print("{d: >7.2}", [vals.functions * 100.0])?;
        writer.writeAll(prettyFmt("<r><d> | <r>", enable_colors))?;

        @if (enable_colors) {
            if (vals.lines < failing.lines) {
                writer.writeAll(prettyFmt("<b><red>", true))?;
            } else {
                writer.writeAll(prettyFmt("<b><green>", true))?;
            }
        }

        writer.print("{d: >7.2}", [vals.lines * 100.0])?;
    }

    pub static fn writeFormat(
        report: *const Report,
        max_filename_length: usize,
        fraction: *Fraction,
        base_path: []const u8,
        writer: *std.Io.Writer,
        comptime enable_colors: bool,
    ): ! {
        const failing: Fraction = unsafe { fraction.* };
        const fns = report.functionCoverageFraction();
        const lines = report.linesCoverageFraction();
        const stmts = report.stmtsCoverageFraction();
        fraction.functions = fns;
        fraction.lines = lines;
        fraction.stmts = stmts;

        const failed = fns < failing.functions || lines < failing.lines;
        fraction.failing = failed;

        const filename = Report.relativeSourceUrl(base_path, report.source_url.slice());

        const current_frac: Fraction = unsafe { fraction.* };
        writeFormatWithValues(
            filename,
            max_filename_length,
            current_frac,
            failing,
            failed,
            writer,
            true,
            enable_colors,
        )?;

        writer.writeAll(prettyFmt("<r><d> | <r>", enable_colors))?;

        let executable_lines_that_havent_been_executed: Bitset = bun.handleOom(report.lines_which_have_executed.clone(bun.default_allocator));
        const _guard_unexec = DeinitWithAllocGuard<Bitset>{ ptr: &executable_lines_that_havent_been_executed, allocator: bun.default_allocator };
        executable_lines_that_havent_been_executed.toggleAll();
        executable_lines_that_havent_been_executed.setIntersection(report.executable_lines);

        let iter = executable_lines_that_havent_been_executed.iterator({});
        let start_of_line_range: usize = 0;
        let prev_line: usize = 0;
        let is_first = true;
        let has_range = false;

        while (next_line := iter.next()) {
            if (!has_range) {
                has_range = true;
                start_of_line_range = next_line;
                prev_line = next_line;
                continue;
            }
            if (next_line == prev_line + 1) {
                prev_line = next_line;
                continue;
            }

            if (is_first) {
                is_first = false;
            } else {
                writer.print(prettyFmt("<r><d>,<r>", enable_colors), {})?;
            }

            if (start_of_line_range == prev_line) {
                writer.print(prettyFmt("<red>{d}", enable_colors), [start_of_line_range + 1])?;
            } else {
                writer.print(prettyFmt("<red>{d}-{d}", enable_colors), [start_of_line_range + 1, prev_line + 1])?;
            }

            prev_line = next_line;
            start_of_line_range = next_line;
        }

        if (has_range) {
            if (is_first) {
                is_first = false;
            } else {
                writer.print(prettyFmt("<r><d>,<r>", enable_colors), {})?;
            }

            if (start_of_line_range == prev_line) {
                writer.print(prettyFmt("<red>{d}", enable_colors), [start_of_line_range + 1])?;
            } else {
                writer.print(prettyFmt("<red>{d}-{d}", enable_colors), [start_of_line_range + 1, prev_line + 1])?;
            }
        }
    }
}

pub struct ReportLcov {
    pub static fn writeFormat(
        report: *const Report,
        base_path: []const u8,
        writer: *std.Io.Writer,
    ): ! {
        const filename = Report.relativeSourceUrl(base_path, report.source_url.slice());

        writer.writeAll("TN:\n")?;
        writer.writeAll("SF:")?;
        for (c of filename) {
            writer.writeByte(if (c == '\n' || c == '\r') '?' else c)?;
        }
        writer.writeByte('\n')?;
        writer.print("FNF:{d}\n", [report.functions.items.len])?;
        writer.print("FNH:{d}\n", [report.functions_which_have_executed.count()])?;

        let executable_lines: Bitset = bun.handleOom(report.executable_lines.clone(bun.default_allocator));
        const _guard_exec_lines = DeinitWithAllocGuard<Bitset>{ ptr: &executable_lines, allocator: bun.default_allocator };
        let iter = executable_lines.iterator({});

        const line_hits = report.line_hits.slice();
        while (line := iter.next()) {
            writer.print("DA:{d},{d}\n", [line + 1, line_hits[line]])?;
        }

        writer.print("LF:{d}\n", [report.executable_lines.count()])?;
        writer.print("LH:{d}\n", [report.lines_which_have_executed.count()])?;
        writer.writeAll("end_of_record\n")?;
    }
}

pub struct ByteRangeMapping {
    line_offset_table: LineOffsetList = {},
    source_id: i32,
    source_url: bun.jsc.ZigString.Slice,
    source_ids: SourceIDList = {},
    content_hash: u64 = 0,
    content_len: usize = 0,
    skip_offsets: Bitset = {},
    all_braces: Bitset = {},
    class_starts: Bitset = {},

    pub const HashMap = ByteRangeMappingHashMap;
    @tls pub let map: (*ByteRangeMappingHashMap)? = null;

    pub static fn isLessThan(_: void, a: ByteRangeMapping, b: ByteRangeMapping): bool {
        return bun.strings.order(a.source_url.slice(), b.source_url.slice()) == .lt;
    }

    pub fn deinit(*_) {
        _.line_offset_table.deinit(bun.default_allocator);
        _.source_ids.deinit(bun.default_allocator);
        _.skip_offsets.deinit(bun.default_allocator);
        _.all_braces.deinit(bun.default_allocator);
        _.class_starts.deinit(bun.default_allocator);
    }

    @c pub static fn generate(str: bun.String, source_contents_str: bun.String, source_id: i32) {
        if (map == null) {
            const vm: *bun.jsc.VirtualMachine = bun.jsc.VirtualMachine.get();
            let created = unsafe { bun.handleOom(vm.allocator.create(HashMap)) };
            unsafe {
                created.* = HashMap.init(vm.allocator);
            }
            map = created;
        }
        let _map = map.?;
        let slice = str.toUTF8(bun.default_allocator);
        const hash = bun.hash(slice.slice());
        let entry = bun.handleOom(_map.getOrPut(hash));

        let source_contents = source_contents_str.toUTF8(bun.default_allocator);
        const _guard_source_contents = DeinitGuard<bun.jsc.ZigString.Slice>{ ptr: &source_contents };
        const contents_slice = source_contents.slice();
        const content_hash = bun.hash(contents_slice);
        const content_len = contents_slice.len;

        if (entry.found_existing) {
            unsafe {
                if (entry.value_ptr.content_hash == content_hash && entry.value_ptr.content_len == content_len) {
                    let already_has = false;
                    for (existing_id of entry.value_ptr.source_ids.items) {
                        if (existing_id == source_id) { already_has = true; break; }
                    }
                    if (!already_has) bun.handleOom(entry.value_ptr.source_ids.append(bun.default_allocator, source_id));
                    entry.value_ptr.source_id = source_id;
                    slice.deinit();
                    return;
                }
                entry.value_ptr.deinit();
            }
        }

        const computed = compute(contents_slice, source_id, slice, content_hash, content_len);
        unsafe {
            entry.value_ptr.* = computed;
        }
    }

    @c pub fn getSourceID(*_): i32 {
        return _.source_id;
    }

    @c pub static fn addSourceID(source_url: bun.String, source_contents_str: bun.String, source_id: i32) {
        if (entry_ptr := find(source_url)) {
            let source_contents = source_contents_str.toUTF8(bun.default_allocator);
            const _guard_sc = DeinitGuard<bun.jsc.ZigString.Slice>{ ptr: &source_contents };
            const hash = bun.hash(source_contents.slice());
            if (entry_ptr.content_hash == hash) {
                bun.handleOom(entry_ptr.source_ids.append(bun.default_allocator, source_id));
            }
        }
    }

    @c pub static fn find(path: bun.String): (*ByteRangeMapping)? {
        let slice = path.toUTF8(bun.default_allocator);
        const _guard_slice = DeinitGuard<bun.jsc.ZigString.Slice>{ ptr: &slice };

        if (map == null) {
            return null;
        }
        let map_ = map.?;
        const hash = bun.hash(slice.slice());
        return map_.getPtr(hash);
    }

    static fn markUnexecFn(executable_lines: *Bitset, lines_exec: *Bitset, line_hits_slice: []u32, min_line: u32, max_line: u32, line_count: u32) {
        * = executable_lines;
        const end = @min(max_line + 1, line_count);
        let line: u32 = min_line;
        while (line < end) : (line += 1) {
            if (!lines_exec.isSet(line)) {
                line_hits_slice[line] = 0;
            }
        }
    }

    static fn commitBlockHits(block_lines: *Bitset, line_hits_slice: []u32) {
        let block_iter = block_lines.iterator({});
        while (line := block_iter.next()) line_hits_slice[line] = 1;
    }

    static fn blockLenLessThan(blocks: []const BasicBlockRange, a_idx: usize, b_idx: usize): bool {
        const a = blocks[a_idx];
        const b = blocks[b_idx];
        const a_len: i64 = @as(i64, @max(a.startOffset, a.endOffset)) - @as(i64, @min(a.startOffset, a.endOffset));
        const b_len: i64 = @as(i64, @max(b.startOffset, b.endOffset)) - @as(i64, @min(b.startOffset, b.endOffset));
        if (a_len != b_len) return a_len < b_len;
        return a_idx < b_idx;
    }

    static fn isIdentStart(c: u8): bool {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
    }

    static fn isIdentContinue(c: u8): bool {
        return isIdentStart(c) || (c >= '0' && c <= '9');
    }

    static fn isExprKeyword(word: []const u8): bool {
        return bun.strings.eqlComptime(word, "return") ||
            bun.strings.eqlComptime(word, "throw") ||
            bun.strings.eqlComptime(word, "yield") ||
            bun.strings.eqlComptime(word, "await") ||
            bun.strings.eqlComptime(word, "typeof") ||
            bun.strings.eqlComptime(word, "void") ||
            bun.strings.eqlComptime(word, "delete") ||
            bun.strings.eqlComptime(word, "in") ||
            bun.strings.eqlComptime(word, "instanceof") ||
            bun.strings.eqlComptime(word, "new") ||
            bun.strings.eqlComptime(word, "of");
    }

    static fn computeSourceMasks(allocator: std.mem.Allocator, src: []const u8, skip_offsets: *Bitset, all_braces: *Bitset, class_starts: *Bitset) {
        let stack = std.array_list.Managed(BraceKind).init(allocator);
        defer stack.deinit();

        let prev = PrevTokenKind.stmt_or_block;
        let in_class_header = false;
        let i: usize = 0;
        while (i < src.len) {
            const c = src[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C) {
                if (i < skip_offsets.bit_length) skip_offsets.set(i);
                if (in_class_header && i < class_starts.bit_length) class_starts.set(i);
                i += 1;
                continue;
            }
            if (c == ';') {
                in_class_header = false;
                if (i < skip_offsets.bit_length) skip_offsets.set(i);
                prev = .stmt_or_block;
                i += 1;
                continue;
            }
            if (c == '/' && i + 1 < src.len && src[i + 1] == '/') {
                while (i < src.len && src[i] != '\n') : (i += 1) {
                    if (i < skip_offsets.bit_length) skip_offsets.set(i);
                }
                continue;
            }
            if (c == '/' && i + 1 < src.len && src[i + 1] == '*') {
                if (i < skip_offsets.bit_length) skip_offsets.set(i);
                if (i + 1 < skip_offsets.bit_length) skip_offsets.set(i + 1);
                i += 2;
                while (i < src.len) {
                    if (i < skip_offsets.bit_length) skip_offsets.set(i);
                    if (src[i] == '*' && i + 1 < src.len && src[i + 1] == '/') {
                        if (i + 1 < skip_offsets.bit_length) skip_offsets.set(i + 1);
                        i += 2;
                        break;
                    }
                    i += 1;
                }
                continue;
            }
            if (c == '\'' || c == '"') {
                const quote = c;
                i += 1;
                while (i < src.len) {
                    if (src[i] == '\\' && i + 1 < src.len) {
                        i += 2;
                        continue;
                    }
                    if (src[i] == quote) {
                        i += 1;
                        break;
                    }
                    i += 1;
                }
                prev = .ident_or_kw;
                continue;
            }
            if (c == '`') {
                i += 1;
                while (i < src.len) {
                    if (src[i] == '\\' && i + 1 < src.len) {
                        i += 2;
                        continue;
                    }
                    if (src[i] == '$' && i + 1 < src.len && src[i + 1] == '{') {
                        stack.append(.template_expr) catch {};
                        if (i + 1 < all_braces.bit_length) all_braces.set(i + 1);
                        if (i + 1 < skip_offsets.bit_length) skip_offsets.set(i + 1);
                        i += 2;
                        prev = .expr_ok;
                        break;
                    }
                    if (src[i] == '`') {
                        i += 1;
                        prev = .ident_or_kw;
                        break;
                    }
                    i += 1;
                }
                continue;
            }
            if (c == '{') {
                if (in_class_header) {
                    if (i < class_starts.bit_length) class_starts.set(i);
                    in_class_header = false;
                }
                if (i < all_braces.bit_length) all_braces.set(i);
                const kind: BraceKind = if (prev == .expr_ok) .object else .block;
                stack.append(kind) catch {};
                if (kind == .block && i < skip_offsets.bit_length) skip_offsets.set(i);
                prev = if (kind == .object) .expr_ok else .stmt_or_block;
                i += 1;
                continue;
            }
            if (c == '}') {
                if (i < all_braces.bit_length) all_braces.set(i);
                const kind: BraceKind = stack.pop() ?? .block;
                if (kind == .template_expr) {
                    if (i < skip_offsets.bit_length) skip_offsets.set(i);
                    i += 1;
                    while (i < src.len) {
                        if (src[i] == '\\' && i + 1 < src.len) {
                            i += 2;
                            continue;
                        }
                        if (src[i] == '$' && i + 1 < src.len && src[i + 1] == '{') {
                            stack.append(.template_expr) catch {};
                            if (i + 1 < all_braces.bit_length) all_braces.set(i + 1);
                            if (i + 1 < skip_offsets.bit_length) skip_offsets.set(i + 1);
                            i += 2;
                            prev = .expr_ok;
                            break;
                        }
                        if (src[i] == '`') {
                            i += 1;
                            prev = .ident_or_kw;
                            break;
                        }
                        i += 1;
                    }
                    continue;
                }
                if (kind == .block && i < skip_offsets.bit_length) skip_offsets.set(i);
                prev = if (kind == .object) .ident_or_kw else .stmt_or_block;
                i += 1;
                continue;
            }
            if (c == '=' && i + 1 < src.len && src[i + 1] == '>') {
                in_class_header = false;
                prev = .stmt_or_block;
                i += 2;
                continue;
            }
            if (c == '(' || c == '[' || c == ',' || c == '?' || c == ':' || c == '=' || c == '!' || c == '~' || c == '+' || c == '-' || c == '*' || c == '/' || c == '%' || c == '&' || c == '|' || c == '^' || c == '<' || c == '>') {
                if (c == '(') in_class_header = false;
                prev = .expr_ok;
                i += 1;
                continue;
            }
            if (c == ')') {
                prev = .rparen;
                i += 1;
                continue;
            }
            if (isIdentStart(c)) {
                const start = i;
                i += 1;
                while (i < src.len && isIdentContinue(src[i])) : (i += 1) {}
                const word = src[start..i];
                if (bun.strings.eqlComptime(word, "class")) {
                    in_class_header = true;
                }
                if (in_class_header) {
                    let k: usize = start;
                    while (k < i && k < class_starts.bit_length) : (k += 1) {
                        class_starts.set(k);
                    }
                }
                prev = if (isExprKeyword(word)) .expr_ok else if (bun.strings.eqlComptime(word, "else") || bun.strings.eqlComptime(word, "do") || bun.strings.eqlComptime(word, "try") || bun.strings.eqlComptime(word, "finally")) .stmt_or_block else .ident_or_kw;
                continue;
            }
            if (c >= '0' && c <= '9') {
                while (i < src.len && (isIdentContinue(src[i]) || src[i] == '.')) : (i += 1) {}
                prev = .ident_or_kw;
                continue;
            }
            prev = .ident_or_kw;
            i += 1;
        }
    }

    pub fn generateReportFromBlocks(
        *_,
        allocator: std.mem.Allocator,
        source_url: bun.jsc.ZigString.Slice,
        blocks: []const BasicBlockRange,
        function_blocks: []const BasicBlockRange,
        ignore_sourcemap: bool,
    ): Report! {
        const line_starts = _.line_offset_table.items(.byte_offset_to_start_of_line);

        let executable_lines: Bitset = Bitset{};
        let lines_which_have_executed: Bitset = Bitset{};
        const vm: *bun.jsc.VirtualMachine = bun.jsc.VirtualMachine.get();
        const parsed_mappings_ = vm.source_mappings.get(source_url.slice());
        const _guard_parsed_mappings = DerefOptGuard<@TypeOf(parsed_mappings_)>{ opt: parsed_mappings_ };
        let line_hits = LinesHits{};
        let _guard_line_hits = ErrDeinitWithAllocGuard<LinesHits>{ ptr: &line_hits, allocator: allocator, armed: false };

        let functions = BlockList{};
        functions.ensureTotalCapacityPrecise(allocator, function_blocks.len)?;
        let _guard_functions = ErrDeinitWithAllocGuard<BlockList>{ ptr: &functions, allocator: allocator };
        let functions_which_have_executed: Bitset = Bitset.initEmpty(allocator, function_blocks.len)?;
        let _guard_fns_exec = ErrDeinitWithAllocGuard<Bitset>{ ptr: &functions_which_have_executed, allocator: allocator };
        let stmts_which_have_executed: Bitset = Bitset.initEmpty(allocator, blocks.len)?;
        let _guard_stmts_exec = ErrDeinitWithAllocGuard<Bitset>{ ptr: &stmts_which_have_executed, allocator: allocator };

        let stmts = BlockList{};
        stmts.ensureTotalCapacityPrecise(allocator, function_blocks.len)?;
        let _guard_stmts = ErrDeinitWithAllocGuard<BlockList>{ ptr: &stmts, allocator: allocator };

        let _guard_exec_lines = ErrDeinitWithAllocGuard<Bitset>{ ptr: &executable_lines, allocator: allocator };
        let _guard_lines_exec = ErrDeinitWithAllocGuard<Bitset>{ ptr: &lines_which_have_executed, allocator: allocator };
        let line_count: u32 = 0;

        let sorted_indices = unsafe { allocator.alloc(usize, blocks.len)? };
        const _guard_sorted_indices = FreeSliceGuard<usize>{ slice: sorted_indices, allocator: allocator };
        let idx: usize = 0;
        while (idx < blocks.len) : (idx += 1) sorted_indices[idx] = idx;
        std.sort.pdq(usize, sorted_indices, blocks, blockLenLessThan);

        let max_block_end: usize = 0;
        for (blk of blocks) {
            if (blk.startOffset >= 0 && blk.endOffset >= 0) {
                const end_u: usize = @intCast(@max(blk.startOffset, blk.endOffset));
                max_block_end = @max(max_block_end, end_u);
            }
        }
        for (blk of function_blocks) {
            if (blk.startOffset >= 0 && blk.endOffset >= 0) {
                const end_u: usize = @intCast(@max(blk.startOffset, blk.endOffset));
                max_block_end = @max(max_block_end, end_u);
            }
        }
        let covered_bytes: Bitset = Bitset.initEmpty(allocator, max_block_end)?;
        const _guard_covered = DeinitWithAllocGuard<Bitset>{ ptr: &covered_bytes, allocator: allocator };

        if (ignore_sourcemap || parsed_mappings_ == null) {
            line_count = @truncate(line_starts.len);
            executable_lines = Bitset.initEmpty(allocator, line_count)?;
            lines_which_have_executed = Bitset.initEmpty(allocator, line_count)?;
            line_hits = LinesHits.initCapacity(allocator, line_count)?;
            line_hits.len = line_count;
            let line_hits_slice = line_hits.slice();
            @memset(line_hits_slice, 0);
            _guard_line_hits.armed = true;

            for (i of 0..function_blocks.len) {
                const function = function_blocks[i];
                if (function.endOffset < 0 || function.startOffset < 0) continue;

                const min: usize = @intCast(@min(function.startOffset, function.endOffset));
                const max: usize = @intCast(@max(function.startOffset, function.endOffset));
                if (max - min <= 1) continue;
                if (min < _.class_starts.bit_length && _.class_starts.isSet(min)) continue;
                const did_fn_execute = function.executionCount > 0 || function.hasExecuted;
                let min_line: u32 = std.math.maxInt(u32);
                let max_line: u32 = 0;

                let byte_offset: usize = min;
                while (byte_offset < max) : (byte_offset += 1) {
                    if (!vm.transpiler.options.code_coverage && byte_offset < _.all_braces.bit_length && _.all_braces.isSet(byte_offset)) continue;
                    if (byte_offset < _.skip_offsets.bit_length && _.skip_offsets.isSet(byte_offset)) continue;
                    const start_i32: i32 = @intCast(byte_offset);
                    const new_line_index = LineOffsetTable.findIndex(line_starts, { start: start_i32 }) ?? continue;
                    const line_start_byte_offset = line_starts[new_line_index];
                    if (line_start_byte_offset > byte_offset) continue;

                    const line: u32 = @intCast(new_line_index);
                    min_line = @min(min_line, line);
                    max_line = @max(max_line, line);
                    if (!did_fn_execute) {
                        executable_lines.set(line);
                        if (byte_offset < covered_bytes.bit_length) covered_bytes.set(byte_offset);
                    }
                }

                if (!did_fn_execute && min_line == std.math.maxInt(u32) && max_line == 0) continue;

                const fn_idx = functions.items.len;
                functions.append(allocator, { start_line: min_line, end_line: max_line })?;
                if (did_fn_execute) functions_which_have_executed.set(fn_idx);
            }

            let block_lines: Bitset = Bitset.initEmpty(allocator, line_count)?;
            const _guard_block_lines = DeinitWithAllocGuard<Bitset>{ ptr: &block_lines, allocator: allocator };

            for (i of sorted_indices) {
                const block = blocks[i];
                if (block.endOffset < 0 || block.startOffset < 0) continue;

                const min: usize = @intCast(@min(block.startOffset, block.endOffset));
                const max: usize = @intCast(@max(block.startOffset, block.endOffset));
                let min_line: u32 = std.math.maxInt(u32);
                let max_line: u32 = 0;
                const has_executed = block.hasExecuted || block.executionCount > 0;
                if (has_executed) {
                    block_lines.setRangeValue({ start: 0, end: line_count }, false);
                }

                let byte_offset: usize = min;
                while (byte_offset < max) : (byte_offset += 1) {
                    if (byte_offset < covered_bytes.bit_length && covered_bytes.isSet(byte_offset)) continue;
                    if (!vm.transpiler.options.code_coverage && byte_offset < _.all_braces.bit_length && _.all_braces.isSet(byte_offset)) continue;
                    if (byte_offset < _.skip_offsets.bit_length && _.skip_offsets.isSet(byte_offset)) continue;
                    const start_i32: i32 = @intCast(byte_offset);
                    const new_line_index = LineOffsetTable.findIndex(line_starts, { start: start_i32 }) ?? continue;
                    const line_start_byte_offset = line_starts[new_line_index];
                    if (line_start_byte_offset > byte_offset) continue;

                    const line: u32 = @intCast(new_line_index);
                    if (line < line_count) block_lines.set(line);
                    min_line = @min(min_line, line);
                    max_line = @max(max_line, line);

                    executable_lines.set(line);
                    if (byte_offset < covered_bytes.bit_length) covered_bytes.set(byte_offset);
                    if (has_executed) {
                        lines_which_have_executed.set(line);
                        block_lines.set(line);
                    }
                }
                if (has_executed) commitBlockHits(&block_lines, line_hits_slice);

                if (min_line != std.math.maxInt(u32)) {
                    if (has_executed) stmts_which_have_executed.set(i as usize);
                    stmts.append(allocator, { start_line: min_line, end_line: max_line })?;
                }
            }
        } else if (parsed_mappings_ != null) {
            const parsed_mapping = parsed_mappings_.?;
            const input_lc: u32 = if (parsed_mapping.input_line_count >= std.math.maxInt(i32)) brk_lc: {
                let max_orig_line: u32 = 0;
                switch (parsed_mapping.mappings.impl) {
                    .without_names => |*list| {
                        for (orig of list.items(.original)) {
                            if (orig.lines.isValid()) max_orig_line = @max(max_orig_line, @as(u32, @intCast(orig.lines.zeroBased())));
                        }
                    },
                    .with_names => |*list| {
                        for (orig of list.items(.original)) {
                            if (orig.lines.isValid()) max_orig_line = @max(max_orig_line, @as(u32, @intCast(orig.lines.zeroBased())));
                        }
                    },
                }
                break :brk_lc max_orig_line + 1;
            } else @truncate(parsed_mapping.input_line_count);
            line_count = input_lc + 1;
            executable_lines = Bitset.initEmpty(allocator, line_count)?;
            lines_which_have_executed = Bitset.initEmpty(allocator, line_count)?;
            line_hits = LinesHits.initCapacity(allocator, line_count)?;
            line_hits.len = line_count;
            let line_hits_slice = line_hits.slice();
            @memset(line_hits_slice, 0);
            _guard_line_hits.armed = true;

            let cur_: Cursor? = parsed_mapping.internalCursor();
            let block_lines: Bitset = Bitset.initEmpty(allocator, line_count)?;
            const _guard_block_lines = DeinitWithAllocGuard<Bitset>{ ptr: &block_lines, allocator: allocator };
            const object_braces = parsed_mapping.objectBraces();

            let repeated_col0_lines: Bitset = Bitset.initEmpty(allocator, line_starts.len)?;
            const _guard_repeated_col0_lines = DeinitWithAllocGuard<Bitset>{ ptr: &repeated_col0_lines, allocator: allocator };
            {
                let rep_cur: Cursor? = parsed_mapping.internalCursor();
                let has_prev: bool = false;
                let prev_orig_line: i32 = 0;
                let prev_orig_col: i32 = 0;
                let g_line: i32 = 0;
                const g_line_count: i32 = @intCast(line_starts.len);
                while (g_line < g_line_count) : (g_line += 1) {
                    let first_found: Mapping? = null;
                    if (*rc := rep_cur) {
                        first_found = rc.moveTo(.fromZeroBased(g_line), .fromZeroBased(0));
                    } else {
                        first_found = parsed_mapping.findMapping(.fromZeroBased(g_line), .fromZeroBased(0));
                    }
                    if (first := first_found) {
                        if (first.generated.lines.zeroBased() == g_line && first.generated.columns.zeroBased() == 0) {
                            if (has_prev && first.original.lines.zeroBased() == prev_orig_line && first.original.columns.zeroBased() == prev_orig_col) {
                                repeated_col0_lines.set(@as(usize, @intCast(g_line)));
                            }
                        }
                    }
                    let last_found: Mapping? = null;
                    if (*rc := rep_cur) {
                        last_found = rc.moveTo(.fromZeroBased(g_line), .fromZeroBased(std.math.maxInt(i32) - 1));
                    } else {
                        last_found = parsed_mapping.findMapping(.fromZeroBased(g_line), .fromZeroBased(std.math.maxInt(i32) - 1));
                    }
                    if (last := last_found) {
                        if (last.generated.lines.zeroBased() == g_line) {
                            has_prev = true;
                            prev_orig_line = last.original.lines.zeroBased();
                            prev_orig_col = last.original.columns.zeroBased();
                        }
                    }
                }
            }

            for (i of 0..function_blocks.len) {
                const function = function_blocks[i];
                if (function.endOffset < 0 || function.startOffset < 0) continue;

                const min: usize = @intCast(@min(function.startOffset, function.endOffset));
                const max: usize = @intCast(@max(function.startOffset, function.endOffset));
                if (max - min <= 1) continue;
                if (min < _.class_starts.bit_length && _.class_starts.isSet(min)) continue;

                const fn_start_i32: i32 = @intCast(min);
                const fn_start_line_idx = LineOffsetTable.findIndex(line_starts, { start: fn_start_i32 }) ?? continue;
                const fn_start_line_offset = line_starts[fn_start_line_idx];
                if (fn_start_line_offset > min) continue;
                const fn_start_col = min -| fn_start_line_offset;
                if (parsed_mapping.findMapping(.fromZeroBased(@as(i32, @intCast(fn_start_line_idx))), .fromZeroBased(@as(i32, @intCast(fn_start_col)))) == null) continue;

                const did_fn_execute = function.executionCount > 0 || function.hasExecuted;
                let min_line: u32 = std.math.maxInt(u32);
                let max_line: u32 = 0;

                let byte_offset: usize = min;
                while (byte_offset < max) : (byte_offset += 1) {
                    if ((object_braces.len > 0 || !vm.transpiler.options.code_coverage) && byte_offset < _.all_braces.bit_length && _.all_braces.isSet(byte_offset)) continue;
                    if (byte_offset < _.skip_offsets.bit_length && _.skip_offsets.isSet(byte_offset)) continue;
                    const start_i32: i32 = @intCast(byte_offset);
                    const new_line_index = LineOffsetTable.findIndex(line_starts, { start: start_i32 }) ?? continue;
                    const line_start_byte_offset = line_starts[new_line_index];
                    if (line_start_byte_offset > byte_offset) continue;
                    const column_position = byte_offset -| line_start_byte_offset;

                    const line_zb: i32 = @intCast(new_line_index);
                    const col_zb: i32 = @intCast(column_position);
                    let found: Mapping? = null;
                    if (*c := cur_) {
                        found = c.moveTo(.fromZeroBased(line_zb), .fromZeroBased(col_zb));
                    } else {
                        found = parsed_mapping.findMapping(.fromZeroBased(line_zb), .fromZeroBased(col_zb));
                    }
                    if (point := found) {
                        if (point.generated.lines.zeroBased() != line_zb) continue;
                        if (point.generated.columns.zeroBased() == 0 && new_line_index < repeated_col0_lines.bit_length && repeated_col0_lines.isSet(new_line_index)) continue;
                        if (point.original.lines.zeroBased() < 0) continue;
                        const line: u32 = @intCast(point.original.lines.zeroBased());
                        if (line >= line_count) continue;
                        min_line = @min(min_line, line);
                        max_line = @max(max_line, line);
                        if (!did_fn_execute) {
                            executable_lines.set(line);
                            if (byte_offset < covered_bytes.bit_length) covered_bytes.set(byte_offset);
                        }
                    }
                }

                if (!did_fn_execute) {
                    for (brace of object_braces) {
                        const orig_line_i32 = brace.original.lines.zeroBased();
                        if (orig_line_i32 < 0) continue;
                        const gen_line_i32 = brace.generated.lines.zeroBased();
                        const gen_col_i32 = brace.generated.columns.zeroBased();
                        if (gen_line_i32 < 0 || gen_col_i32 < 0) continue;
                        const gen_line: usize = @intCast(gen_line_i32);
                        if (gen_line >= line_starts.len) continue;
                        const gen_offset: usize = @as(usize, line_starts[gen_line]) + @as(usize, @intCast(gen_col_i32));
                        if (gen_offset < min || gen_offset >= max) continue;
                        if (gen_offset < covered_bytes.bit_length && covered_bytes.isSet(gen_offset)) continue;
                        if (gen_offset < covered_bytes.bit_length) covered_bytes.set(gen_offset);

                        const orig_line: u32 = @intCast(orig_line_i32);
                        if (orig_line >= line_count) continue;
                        executable_lines.set(orig_line);
                        min_line = @min(min_line, orig_line);
                        max_line = @max(max_line, orig_line);
                    }
                }

                if (min_line == std.math.maxInt(u32) && max_line == 0) continue;

                const fn_idx = functions.items.len;
                functions.append(allocator, { start_line: min_line, end_line: max_line })?;
                if (did_fn_execute) functions_which_have_executed.set(fn_idx);
            }

            for (i of sorted_indices) {
                const block = blocks[i];
                if (block.endOffset < 0 || block.startOffset < 0) continue;

                const min: usize = @intCast(@min(block.startOffset, block.endOffset));
                const max: usize = @intCast(@max(block.startOffset, block.endOffset));
                let min_line: u32 = std.math.maxInt(u32);
                let max_line: u32 = 0;
                const has_executed = block.hasExecuted || block.executionCount > 0;
                if (has_executed) {
                    block_lines.setRangeValue({ start: 0, end: line_count }, false);
                }

                let byte_offset: usize = min;
                while (byte_offset < max) : (byte_offset += 1) {
                    if (byte_offset < covered_bytes.bit_length && covered_bytes.isSet(byte_offset)) continue;
                    if ((object_braces.len > 0 || !vm.transpiler.options.code_coverage) && byte_offset < _.all_braces.bit_length && _.all_braces.isSet(byte_offset)) continue;
                    if (byte_offset < _.skip_offsets.bit_length && _.skip_offsets.isSet(byte_offset)) continue;
                    const start_i32: i32 = @intCast(byte_offset);
                    const new_line_index = LineOffsetTable.findIndex(line_starts, { start: start_i32 }) ?? continue;
                    const line_start_byte_offset = line_starts[new_line_index];
                    if (line_start_byte_offset > byte_offset) continue;
                    const column_position = byte_offset -| line_start_byte_offset;

                    const line_zb: i32 = @intCast(new_line_index);
                    const col_zb: i32 = @intCast(column_position);
                    let found: Mapping? = null;
                    if (*c := cur_) {
                        found = c.moveTo(.fromZeroBased(line_zb), .fromZeroBased(col_zb));
                    } else {
                        found = parsed_mapping.findMapping(.fromZeroBased(line_zb), .fromZeroBased(col_zb));
                    }
                    if (point := found) {
                        if (point.generated.lines.zeroBased() != line_zb) continue;
                        if (point.generated.columns.zeroBased() == 0 && new_line_index < repeated_col0_lines.bit_length && repeated_col0_lines.isSet(new_line_index)) continue;
                        if (point.original.lines.zeroBased() < 0) continue;
                        const line: u32 = @intCast(point.original.lines.zeroBased());
                        if (line >= line_count) continue;
                        executable_lines.set(line);
                        if (byte_offset < covered_bytes.bit_length) covered_bytes.set(byte_offset);
                        if (has_executed) {
                            lines_which_have_executed.set(line);
                            block_lines.set(line);
                        }
                        min_line = @min(min_line, line);
                        max_line = @max(max_line, line);
                    }
                }

                for (brace of object_braces) {
                    const orig_line_i32 = brace.original.lines.zeroBased();
                    if (orig_line_i32 < 0) continue;
                    const gen_line_i32 = brace.generated.lines.zeroBased();
                    const gen_col_i32 = brace.generated.columns.zeroBased();
                    if (gen_line_i32 < 0 || gen_col_i32 < 0) continue;
                    const gen_line: usize = @intCast(gen_line_i32);
                    if (gen_line >= line_starts.len) continue;
                    const gen_offset: usize = @as(usize, line_starts[gen_line]) + @as(usize, @intCast(gen_col_i32));
                    if (gen_offset < min || gen_offset >= max) continue;
                    if (gen_offset < covered_bytes.bit_length && covered_bytes.isSet(gen_offset)) continue;
                    if (gen_offset < covered_bytes.bit_length) covered_bytes.set(gen_offset);

                    const orig_line: u32 = @intCast(orig_line_i32);
                    if (orig_line >= line_count) continue;
                    executable_lines.set(orig_line);
                    if (has_executed) {
                        lines_which_have_executed.set(orig_line);
                        block_lines.set(orig_line);
                    }
                    min_line = @min(min_line, orig_line);
                    max_line = @max(max_line, orig_line);
                }

                if (has_executed) commitBlockHits(&block_lines, line_hits_slice);

                if (min_line != std.math.maxInt(u32)) {
                    stmts.append(allocator, { start_line: min_line, end_line: max_line })?;
                    if (has_executed) stmts_which_have_executed.set(i as usize);
                }
            }
        } else {
            unreachable;
        }

        _guard_line_hits.armed = false;
        _guard_functions.armed = false;
        _guard_fns_exec.armed = false;
        _guard_stmts_exec.armed = false;
        _guard_stmts.armed = false;
        _guard_exec_lines.armed = false;
        _guard_lines_exec.armed = false;

        return Report{
            source_url: source_url,
            functions: functions,
            executable_lines: executable_lines,
            lines_which_have_executed: lines_which_have_executed,
            line_hits: line_hits,
            total_lines: line_count,
            stmts: stmts,
            functions_which_have_executed: functions_which_have_executed,
            stmts_which_have_executed: stmts_which_have_executed,
        };
    }

    @c pub static fn findExecutedLines(
        globalThis: *bun.jsc.JSGlobalObject,
        source_url_ptr: *const bun.String!,
        ignore_sourcemap: bool,
    ): bun.jsc.JSValue {
        const source_url = unsafe { source_url_ptr.* };
        const mapping_opt = ByteRangeMapping.find(source_url);
        if (mapping_opt == null) {
            return bun.jsc.JSValue.@"null";
        }
        let mapping = mapping_opt.?;

        const report_opt = Report.generate(globalThis, bun.default_allocator, mapping, ignore_sourcemap);
        if (report_opt == null) {
            return bun.jsc.JSValue.js_undefined;
        }
        let report = report_opt.?;
        const _guard_report = DeinitWithAllocGuard<Report>{ ptr: &report, allocator: bun.default_allocator };

        let coverage_fraction: Fraction = Fraction{};

        let allocating_writer: AllocatingWriter = AllocatingWriter.init(bun.default_allocator);
        const _guard_writer = DeinitGuard<AllocatingWriter>{ ptr: &allocating_writer };
        const buffered_writer = &allocating_writer.writer;

        Report.Text.writeFormat(&report, source_url.utf8ByteLength(), &coverage_fraction, "", buffered_writer, false) catch {
            return globalThis.throwOutOfMemoryValue();
        };

        buffered_writer.flush() catch {
            return globalThis.throwOutOfMemoryValue();
        };

        return bun.String.createUTF8ForJS(globalThis, allocating_writer.written()) catch bun.jsc.JSValue.zero;
    }

    pub static fn compute(
        source_contents: []const u8,
        source_id: i32,
        source_url: bun.jsc.ZigString.Slice,
        content_hash: u64,
        content_len: usize,
    ): ByteRangeMapping {
        let source_ids = SourceIDList{};
        bun.handleOom(source_ids.append(bun.default_allocator, source_id));
        let skip_offsets = bun.handleOom(Bitset.initEmpty(bun.default_allocator, source_contents.len));
        let all_braces = bun.handleOom(Bitset.initEmpty(bun.default_allocator, source_contents.len));
        let class_starts = bun.handleOom(Bitset.initEmpty(bun.default_allocator, source_contents.len));
        computeSourceMasks(bun.default_allocator, source_contents, &skip_offsets, &all_braces, &class_starts);
        return ByteRangeMapping{
            line_offset_table: LineOffsetTable.generate(bun.default_allocator, source_contents, 0),
            source_id: source_id,
            source_url: source_url,
            source_ids: source_ids,
            content_hash: content_hash,
            content_len: content_len,
            skip_offsets: skip_offsets,
            all_braces: all_braces,
            class_starts: class_starts,
        };
    }
}

comptime {
    if (bun.Environment.isNative) {
        @export(&ByteRangeMapping.generate, { name: "ByteRangeMapping__generate" });
        @export(&ByteRangeMapping.addSourceID, { name: "ByteRangeMapping__addSourceID" });
        @export(&ByteRangeMapping.findExecutedLines, { name: "ByteRangeMapping__findExecutedLines" });
        @export(&ByteRangeMapping.find, { name: "ByteRangeMapping__find" });
        @export(&ByteRangeMapping.getSourceID, { name: "ByteRangeMapping__getSourceID" });
    }
}
