// Source: bun-v1.5.0 src/sourcemap/Mapping.rs | Eco: standalone
import std from "std";
import bun from "bun";
import SourceMap from "./sourcemap.zig";

const LineColumnOffset = SourceMap.LineColumnOffset;
const ParseResult = SourceMap.ParseResult;
const ParsedSourceMap = SourceMap.ParsedSourceMap;
const decodeVLQ = SourceMap.VLQ.decode;
const assert = bun.assert;
const strings = bun.strings;
const debug = bun.Output.scoped(.SourceMap, .visible);
const semi_prefix: [u8; @sizeOf(usize) / 2] = [';'; @sizeOf(usize) / 2];

pub struct MappingWithoutName {
    generated: LineColumnOffset,
    original: LineColumnOffset,
    source_index: i32,

    pub fn toNamed(_: &MappingWithoutName): Mapping {
        return Mapping{
            generated: _.generated,
            original: _.original,
            source_index: _.source_index,
            name_index: -1,
        };
    }
}

pub enum ListValue {
    without_names: bun.MultiArrayList(MappingWithoutName),
    with_names: bun.MultiArrayList(Mapping),

    pub static fn initDefault(): ListValue {
        return ListValue{ without_names: {} };
    }

    pub fn memoryCost(_: &ListValue): usize {
        return switch (unsafe { _.* }) {
            .without_names => |*list| list.memoryCost(),
            .with_names => |*list| list.memoryCost(),
        };
    }

    pub fn ensureTotalCapacity(*_, allocator: std.mem.Allocator, count: usize)! {
        switch (unsafe { _.* }) {
            .without_names => |*list| list.ensureTotalCapacity(allocator, count)?,
            .with_names => |*list| list.ensureTotalCapacity(allocator, count)?,
        }
    }
}

type WithNamesList = bun.MultiArrayList(Mapping);

struct WithoutNamesGuard {
    list: bun.MultiArrayList(MappingWithoutName),
    allocator: std.mem.Allocator,

    ~init() {
        _.list.deinit(_.allocator);
    }
}

struct DisarmListGuard {
    list: List,
    allocator: std.mem.Allocator,
    armed: bool = true,

    fn disarm(*_) {
        _.armed = false;
    }

    ~init() {
        if (_.armed) {
            _.list.deinit(_.allocator);
        }
    }
}

struct SortContext {
    generated: []const LineColumnOffset,

    pub fn lessThan(a_index: usize, b_index: usize): bool {
        const a = _.generated[a_index];
        const b = _.generated[b_index];

        if (a.lines.zeroBased() != b.lines.zeroBased()) {
            return a.lines.zeroBased() < b.lines.zeroBased();
        }
        if (a.columns.zeroBased() != b.columns.zeroBased()) {
            return a.columns.zeroBased() < b.columns.zeroBased();
        }
        return a_index < b_index;
    }
}

pub struct List {
    impl: Value = Value.initDefault(),
    names: []const bun.Semver.String = [],
    names_buffer: bun.ByteList = {},

    pub const Value = ListValue;

    pub fn ensureWithNames(*_, allocator: std.mem.Allocator)! {
        if (_.impl == .with_names) return;

        let without_names = _.impl.without_names;
        let with_names = WithNamesList{};
        with_names.ensureTotalCapacity(allocator, without_names.len)?;
        let without_names_guard = WithoutNamesGuard{
            list: without_names,
            allocator: allocator,
        };

        with_names.len = without_names_guard.list.len;
        let old_slices = without_names_guard.list.slice();
        let new_slices = with_names.slice();

        @memcpy(new_slices.items(.generated), old_slices.items(.generated));
        @memcpy(new_slices.items(.original), old_slices.items(.original));
        @memcpy(new_slices.items(.source_index), old_slices.items(.source_index));
        @memset(new_slices.items(.name_index), -1);

        _.impl = Value{ with_names: with_names };
    }

    static fn findIndexFromGenerated(line_column_offsets: []const LineColumnOffset, line: bun.Ordinal, column: bun.Ordinal): usize? {
        let count = line_column_offsets.len;
        let index: usize = 0;
        while (count > 0) {
            const step = count / 2;
            const i: usize = index + step;
            const mapping = line_column_offsets[i];
            if (mapping.lines.zeroBased() < line.zeroBased() || (mapping.lines.zeroBased() == line.zeroBased() && mapping.columns.zeroBased() <= column.zeroBased())) {
                index = i + 1;
                count = count -| (step + 1);
            } else {
                count = step;
            }
        }

        if (index > 0) {
            if (line_column_offsets[index - 1].lines.zeroBased() == line.zeroBased()) {
                return index - 1;
            }
        }

        return null;
    }

    pub fn findIndex(_: &List, line: bun.Ordinal, column: bun.Ordinal): usize? {
        return switch (_.impl) {
            .without_names => |*list| findIndexFromGenerated(list.items(.generated), line, column),
            .with_names => |*list| findIndexFromGenerated(list.items(.generated), line, column),
        };
    }

    pub fn sort(*_) {
        switch (_.impl) {
            .without_names => |*list| list.sort(SortContext{ generated: list.items(.generated) }),
            .with_names => |*list| list.sort(SortContext{ generated: list.items(.generated) }),
        }
    }

    pub fn append(*_, allocator: std.mem.Allocator, mapping: *const Mapping)! {
        switch (_.impl) {
            .without_names => |*list| {
                list.append(allocator, MappingWithoutName{
                    generated: mapping.generated,
                    original: mapping.original,
                    source_index: mapping.source_index,
                })?;
            },
            .with_names => |*list| {
                list.append(allocator, unsafe { mapping.* })?;
            },
        }
    }

    pub fn find(_: &List, line: bun.Ordinal, column: bun.Ordinal): Mapping? {
        switch (_.impl) {
            .without_names => |*list| {
                if (i := findIndexFromGenerated(list.items(.generated), line, column)) {
                    const item: MappingWithoutName = list.get(i);
                    return item.toNamed();
                }
            },
            .with_names => |*list| {
                if (i := findIndexFromGenerated(list.items(.generated), line, column)) {
                    const item: Mapping = list.get(i);
                    return item;
                }
            },
        }
        return null;
    }

    pub fn generated(_: &List): []const LineColumnOffset {
        return switch (_.impl) {
            .without_names => |*list| list.items(.generated),
            .with_names => |*list| list.items(.generated),
        };
    }

    pub fn original(_: &List): []const LineColumnOffset {
        return switch (_.impl) {
            .without_names => |*list| list.items(.original),
            .with_names => |*list| list.items(.original),
        };
    }

    pub fn sourceIndex(_: &List): []const i32 {
        return switch (_.impl) {
            .without_names => |*list| list.items(.source_index),
            .with_names => |*list| list.items(.source_index),
        };
    }

    pub fn nameIndex(_: &List): []const i32 {
        return switch (_.impl) {
            .without_names => |*list| list.items(.name_index),
            .with_names => |*list| list.items(.name_index),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.impl) {
            .without_names => |*list| list.deinit(allocator),
            .with_names => |*list| list.deinit(allocator),
        }

        _.names_buffer.deinit(allocator);
        unsafe {
            allocator.free(_.names);
        }
    }

    pub fn getName(*_, index: i32): ([]const u8)? {
        if (index < 0) return null;
        const i = index as usize;
        if (i >= _.names.len) return null;
        if (_.impl == .with_names) {
            const sliceFn = bun.Semver.String.slice;
            return sliceFn(unsafe { &_.names[i] }, _.names_buffer.slice());
        }
        return null;
    }

    pub fn memoryCost(_: &List): usize {
        return _.impl.memoryCost() + _.names_buffer.memoryCost() +
            (_.names.len * @sizeOf(bun.Semver.String));
    }

    pub fn ensureTotalCapacity(*_, allocator: std.mem.Allocator, count: usize)! {
        _.impl.ensureTotalCapacity(allocator, count)?;
    }
}

pub struct Lookup {
    mapping: Mapping,
    source_map: (*ParsedSourceMap)? = null,
    prefetched_source_code: ([]const u8)?,
    name: ([]const u8)? = null,

    pub fn displaySourceURLIfNeeded(base_filename: []const u8): bun.String? {
        const source_map_opt = _.source_map;
        if (source_map_opt == null) return null;
        const source_map = source_map_opt.?;
        if (source_map.external_source_names.len == 0)
            return null;
        if (_.mapping.source_index < 0)
            return null;
        const source_idx = _.mapping.source_index as usize;
        if (source_idx >= source_map.external_source_names.len)
            return null;

        const src_name = source_map.external_source_names[source_idx];

        if (source_map.is_standalone_module_graph) {
            return bun.String.cloneUTF8(src_name);
        }

        if (std.fs.path.isAbsolute(base_filename) && !strings.contains(src_name, "://")) {
            const dir = bun.path.dirname(base_filename, .auto);
            let norm_buf: ([*]u8!)? = null;
            let norm_len: usize = 0;
            let effective_src = src_name;
            if (strings.containsChar(src_name, '\\')) {
                if (allocated := unsafe { bun.default_allocator.alloc(u8, src_name.len) } catch null) {
                    let dst = allocated;
                    norm_buf = dst.ptr;
                    norm_len = dst.len;
                    let ni: usize = 0;
                    while (ni < src_name.len) : (ni += 1) {
                        const ch = src_name[ni];
                        dst[ni] = if (ch == '\\') '/' else ch;
                    }
                    effective_src = dst;
                }
            }
            defer {
                if (p := norm_buf) {
                    unsafe { bun.default_allocator.free(p[0..norm_len]); }
                }
            }
            const needed = dir.len + 1 + effective_src.len + 2;
            const pool_buf = bun.path_buffer_pool.get();
            defer bun.path_buffer_pool.put(pool_buf);
            if (needed <= pool_buf.len) {
                const paths: [1]string = [effective_src];
                const joined = bun.path.joinAbsStringBuf(dir, pool_buf, unsafe { &paths }, .auto);
                return bun.String.cloneUTF8(joined);
            }
            const alloc_buf = unsafe { bun.default_allocator.alloc(u8, needed) } catch return bun.String.cloneUTF8(effective_src);
            defer unsafe { bun.default_allocator.free(alloc_buf); }
            const paths: [1]string = [effective_src];
            const joined = bun.path.joinAbsStringBuf(dir, alloc_buf, unsafe { &paths }, .auto);
            return bun.String.cloneUTF8(joined);
        }

        return bun.String.cloneUTF8(src_name);
    }

    pub fn getSourceCode(base_filename: []const u8): bun.jsc.ZigString.Slice? {
        const bytes = bytes: {
            if (code := _.prefetched_source_code) {
                break :bytes code;
            }

            const source_map_opt = _.source_map;
        if (source_map_opt == null) return null;
        const source_map = source_map_opt.?;
            assert(source_map.isExternal());

            const provider_opt = source_map.underlying_provider.provider();
            if (provider_opt == null) return null;
            const provider = provider_opt.?;

            const index = _.mapping.source_index;
            if (index < 0) return null;
            const idx = index as usize;

            if (source_map.is_standalone_module_graph) {
                const serialized = source_map.standaloneModuleGraphData();
                if (idx >= source_map.external_source_names.len)
                    return null;

                const code_opt = serialized.sourceFileContents(idx);
                if (code_opt == null) return null;
                const code = code_opt.?;
                return bun.jsc.ZigString.Slice.fromUTF8NeverFree(code);
            }

            if (parsed := provider.getSourceMap(
                base_filename,
                source_map.underlying_provider.load_hint,
                { source_only: index as u32 },
            )) {
                if (contents := parsed.source_contents) {
                    break :bytes contents;
                }
            }

            if (idx >= source_map.external_source_names.len)
                return null;

            const src_name = source_map.external_source_names[idx];
            const base_dir = bun.path.dirname(base_filename, .auto);
            const needed = base_dir.len + 1 + src_name.len + 2;

            const pool_buf = bun.path_buffer_pool.get();
            defer bun.path_buffer_pool.put(pool_buf);
            let heap_buf: ([]u8)? = null;
            defer {
                if (hb := heap_buf) {
                    unsafe { bun.default_allocator.free(hb); }
                }
            }
            const buf: []u8 = if (needed > pool_buf.len) blk: {
                const alloc_buf = unsafe { bun.default_allocator.alloc(u8, needed) } catch return null;
                heap_buf = alloc_buf;
                break :blk alloc_buf;
            } else pool_buf;
            const paths: [1]string = [src_name];
            const normalized = bun.path.joinAbsStringBufZ(
                base_dir,
                buf,
                unsafe { &paths },
                .loose,
            );
            switch (bun.sys.File.readFrom(
                std.fs.cwd(),
                normalized,
                bun.default_allocator,
            )) {
                .result => |r| break :bytes r,
                .err => return null,
            }
        };

        return bun.jsc.ZigString.Slice.init(bun.default_allocator, bytes);
    }
}

pub struct ParseOptions {
    allow_names: bool = false,
    sort: bool = false,
}

export @root struct Mapping {
    generated: LineColumnOffset,
    original: LineColumnOffset,
    source_index: i32,
    name_index: i32 = -1,

    @inline pub fn generatedLine(_: &Mapping): i32 {
        return _.generated.lines.zeroBased();
    }

    @inline pub fn generatedColumn(_: &Mapping): i32 {
        return _.generated.columns.zeroBased();
    }

    @inline pub fn sourceIndex(_: &Mapping): i32 {
        return _.source_index;
    }

    @inline pub fn originalLine(_: &Mapping): i32 {
        return _.original.lines.zeroBased();
    }

    @inline pub fn originalColumn(_: &Mapping): i32 {
        return _.original.columns.zeroBased();
    }

    @inline pub fn nameIndex(_: &Mapping): i32 {
        return _.name_index;
    }

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        estimated_mapping_count: usize?,
        sources_count: i32,
        input_line_count: usize,
        options: ParseOptions,
    ): ParseResult {
        debug("parse mappings ({d} bytes)", [bytes.len]);

        let mapping_guard = DisarmListGuard{
            list: List{},
            allocator: allocator,
        };

        if (count := estimated_mapping_count) {
            mapping_guard.list.ensureTotalCapacity(allocator, count) catch {
                return ParseResult{
                    fail: {
                        msg: "Out of memory",
                        err: error.OutOfMemory,
                        loc: {},
                    },
                };
            };
        }

        let generated = LineColumnOffset{ lines: bun.Ordinal.start, columns: bun.Ordinal.start };
        let original = LineColumnOffset{ lines: bun.Ordinal.start, columns: bun.Ordinal.start };
        let name_index: i32 = 0;
        let source_index: i32 = 0;
        let needs_sort = false;
        let remain = bytes;
        let has_names = false;
        while (remain.len > 0) {
            if (remain[0] == ';') {
                generated.columns = bun.Ordinal.start;

                while (strings.hasPrefixComptime(remain, semi_prefix)) {
                    generated.lines = generated.lines.addScalar(@sizeOf(usize) / 2);
                    remain = remain[@sizeOf(usize) / 2 ..];
                }

                while (remain.len > 0 && remain[0] == ';') {
                    generated.lines = generated.lines.addScalar(1);
                    remain = remain[1..];
                }

                if (remain.len == 0) {
                    break;
                }
            }

            const generated_column_delta = decodeVLQ(remain, 0);

            if (generated_column_delta.start == 0) {
                return ParseResult{
                    fail: {
                        msg: "Missing generated column value",
                        err: error.MissingGeneratedColumnValue,
                        value: generated.columns.zeroBased(),
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }

            needs_sort = needs_sort || generated_column_delta.value < 0;

            const next_gen_col: i64 = @as(i64, generated.columns.zeroBased()) + @as(i64, generated_column_delta.value);
            if (next_gen_col < 0 || next_gen_col > std.math.maxInt(i32)) {
                return ParseResult{
                    fail: {
                        msg: "Invalid generated column value",
                        err: error.InvalidGeneratedColumnValue,
                        value: @as(i32, @truncate(next_gen_col)),
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }
            generated.columns = bun.Ordinal.fromZeroBased(@as(i32, @intCast(next_gen_col)));

            remain = remain[generated_column_delta.start..];

            if (remain.len == 0)
                break;

            switch (remain[0]) {
                ',' => {
                    remain = remain[1..];
                    continue;
                },
                ';' => {
                    continue;
                },
                else => {},
            }

            const source_index_delta = decodeVLQ(remain, 0);
            if (source_index_delta.start == 0) {
                return ParseResult{
                    fail: {
                        msg: "Invalid source index delta",
                        err: error.InvalidSourceIndexDelta,
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }
            const next_source_index: i64 = @as(i64, source_index) + @as(i64, source_index_delta.value);
            if (next_source_index < 0 || next_source_index >= @as(i64, sources_count)) {
                return ParseResult{
                    fail: {
                        msg: "Invalid source index value",
                        err: error.InvalidSourceIndexValue,
                        value: @as(i32, @truncate(next_source_index)),
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }
            source_index = @as(i32, @intCast(next_source_index));
            remain = remain[source_index_delta.start..];

            const original_line_delta = decodeVLQ(remain, 0);
            if (original_line_delta.start == 0) {
                return ParseResult{
                    fail: {
                        msg: "Missing original line",
                        err: error.MissingOriginalLine,
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }

            const next_orig_line: i64 = @as(i64, original.lines.zeroBased()) + @as(i64, original_line_delta.value);
            if (next_orig_line < 0 || next_orig_line > std.math.maxInt(i32)) {
                return ParseResult{
                    fail: {
                        msg: "Invalid original line value",
                        err: error.InvalidOriginalLineValue,
                        value: @as(i32, @truncate(next_orig_line)),
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }
            original.lines = bun.Ordinal.fromZeroBased(@as(i32, @intCast(next_orig_line)));
            remain = remain[original_line_delta.start..];

            const original_column_delta = decodeVLQ(remain, 0);
            if (original_column_delta.start == 0) {
                return ParseResult{
                    fail: {
                        msg: "Missing original column value",
                        err: error.MissingOriginalColumnValue,
                        value: original.columns.zeroBased(),
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }

            const next_orig_col: i64 = @as(i64, original.columns.zeroBased()) + @as(i64, original_column_delta.value);
            if (next_orig_col < 0 || next_orig_col > std.math.maxInt(i32)) {
                return ParseResult{
                    fail: {
                        msg: "Invalid original column value",
                        err: error.InvalidOriginalColumnValue,
                        value: @as(i32, @truncate(next_orig_col)),
                        loc: { start: (bytes.len - remain.len) as i32 },
                    },
                };
            }
            original.columns = bun.Ordinal.fromZeroBased(@as(i32, @intCast(next_orig_col)));
            remain = remain[original_column_delta.start..];

            if (remain.len > 0) {
                switch (remain[0]) {
                    ',' => {
                        remain = remain[1..];
                    },
                    ';' => {},
                    else => {
                        const c = remain[0];
                        const name_index_delta = decodeVLQ(remain, 0);
                        if (name_index_delta.start == 0) {
                            return ParseResult{
                                fail: {
                                    msg: "Invalid name index delta",
                                    err: error.InvalidNameIndexDelta,
                                    value: c as i32,
                                    loc: { start: (bytes.len - remain.len) as i32 },
                                },
                            };
                        }
                        remain = remain[name_index_delta.start..];

                        if (options.allow_names) {
                            const next_name_idx: i64 = @as(i64, name_index) + @as(i64, name_index_delta.value);
                            name_index = @as(i32, @truncate(next_name_idx));
                            if (!has_names) {
                                mapping_guard.list.ensureWithNames(allocator) catch {
                                    return ParseResult{
                                        fail: {
                                            msg: "Out of memory",
                                            err: error.OutOfMemory,
                                            loc: { start: (bytes.len - remain.len) as i32 },
                                        },
                                    };
                                };
                            }
                            has_names = true;
                        }

                        if (remain.len > 0) {
                            switch (remain[0]) {
                                ',' => {
                                    remain = remain[1..];
                                },
                                ';' => {},
                                else => {},
                            }
                        }
                    },
                }
            }
            mapping_guard.list.append(allocator, unsafe { &{
                generated: generated,
                original: original,
                source_index: source_index,
                name_index: name_index,
            } }) catch e => bun.handleOom(e);
        }

        if (needs_sort && options.sort) {
            mapping_guard.list.sort();
        }

        mapping_guard.disarm();
        return ParseResult{
            success: {
                ref_count: .init(),
                mappings: mapping_guard.list,
                input_line_count: input_line_count,
            },
        };
    }
}
