// Source: bun-v1.5.0 src/aot/link/unused_records.rs | Eco: decouple

import builtins_table from "../builtins/table.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_strings from "../ir/strings.cp";

pub const Field = ir_gen.Field;
pub const FieldFlags = ir_gen.FieldFlags;
pub const Layout = ir_gen.Layout;
pub const LayoutFlags = ir_gen.LayoutFlags;
pub const LayoutKind = ir_gen.LayoutKind;
pub const PropertyKey = ir_gen.PropertyKey;
pub const PropertyKeyKind = ir_gen.PropertyKeyKind;

pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const InParallel = ir_parallel.InParallel;
pub const PropertyKeyTable = ir_pkeys.PropertyKeyTable;
pub const StringTable = ir_strings.StringTable;

const UNITS_IN_A_TASK: usize = 64;
const LAYOUTS_IN_A_TASK: usize = 1024;

pub struct AtomicMark {
    value: std.atomic.Value(bool),

    static fn init(initial: bool): AtomicMark {
        return AtomicMark{ value: std.atomic.Value(bool).init(initial) };
    }

    fn load(): bool {
        return _.value.load(.monotonic);
    }

    fn store(*_, flag: bool) {
        _.value.store(flag, .monotonic);
    }
}

pub struct AtomicMarkList {
    items: std.array_list.Managed(AtomicMark),

    static fn init(allocator: std.mem.Allocator, count: usize): AtomicMarkList! {
        let items = std.array_list.Managed(AtomicMark).init(allocator);
        errdefer items.deinit();
        items.ensureTotalCapacity(count)?;
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            items.appendAssumeCapacity(AtomicMark.init(false));
        }
        return AtomicMarkList{ items: move items };
    }

    fn len(): usize {
        return _.items.items.len;
    }

    fn slice(): []AtomicMark {
        return _.items.items;
    }

    fn sliceConst(): []const AtomicMark {
        return _.items.items;
    }

    ~init() {
        _.items.deinit();
    }
}

pub struct UseTableIdsView {
    layouts: []const LayoutId?,
    property_keys: []const PropertyKeyId?,
}

pub struct UseUnitView {
    tables: u32,
    allocated_layouts: []const LayoutId,
    written_keys: []const PropertyKeyId,
    read_keys: []const PropertyKeyId,
    keys_written_by_parsers: []const PropertyKeyId,
    keys_laid_by_descriptors: []const PropertyKeyId,
}

pub struct UseNumberingView {
    layout_count: usize,
    tables: []const UseTableIdsView,
}

pub struct UseInput {
    units: []const UseUnitView,
    numbering: UseNumberingView,
    property_keys: *const PropertyKeyTable,
    strings: *const StringTable,
    in_parallel: InParallel,

    fn forEachUnit(
        ctx: auto,
        comptime visit: fn (@TypeOf(ctx), *const UseUnitView, *const UseTableIdsView),
    ) {
        const chunk_count = (_.units.len + UNITS_IN_A_TASK - 1) / UNITS_IN_A_TASK;
        if (chunk_count == 0) return;
        const UnitLoopState = struct {
            units: []const UseUnitView,
            tables: []const UseTableIdsView,
            ctx: @TypeOf(ctx),

            static fn step(raw: *!?, task_idx: usize) {
                const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
                const start = task_idx * UNITS_IN_A_TASK;
                const end = @min(start + UNITS_IN_A_TASK, st.units.len);
                let idx = start;
                while (idx < end) : (idx += 1) {
                    const unit = &st.units[idx];
                    const table_ids = &st.tables[@as(usize, unit.tables)];
                    visit(st.ctx, unit, table_ids);
                }
            }
        };
        let state = UnitLoopState{
            units: _.units,
            tables: _.numbering.tables,
            ctx: ctx,
        };
        _.in_parallel.run(chunk_count, unsafe { @ptrCast(&state) }, UnitLoopState.step);
    }

    fn forEachLayout(
        layouts: []Layout,
        marks: []const AtomicMark,
        ctx: auto,
        comptime visit: fn (@TypeOf(ctx), *Layout, bool),
    ) {
        std.debug.assert(layouts.len == marks.len);
        const chunk_count = (layouts.len + LAYOUTS_IN_A_TASK - 1) / LAYOUTS_IN_A_TASK;
        if (chunk_count == 0) return;
        const LayoutLoopState = struct {
            layouts: []Layout,
            marks: []const AtomicMark,
            ctx: @TypeOf(ctx),

            static fn step(raw: *!?, task_idx: usize) {
                const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
                const start = task_idx * LAYOUTS_IN_A_TASK;
                const end = @min(start + LAYOUTS_IN_A_TASK, st.layouts.len);
                let idx = start;
                while (idx < end) : (idx += 1) {
                    visit(st.ctx, &st.layouts[idx], st.marks[idx].load());
                }
            }
        };
        let state = LayoutLoopState{
            layouts: layouts,
            marks: marks,
            ctx: ctx,
        };
        _.in_parallel.run(chunk_count, unsafe { @ptrCast(&state) }, LayoutLoopState.step);
    }
}

pub fn unmarked(allocator: std.mem.Allocator, count: usize): AtomicMarkList! {
    return AtomicMarkList.init(allocator, count);
}

pub fn setMark(mark: *AtomicMark) {
    if (!mark.load()) {
        mark.store(true);
    }
}

pub fn isPlainRecord(layout: *const Layout): bool {
    return layout.kind == .Record && layout.constructor == null;
}

fn findAllocatedLayouts(allocator: std.mem.Allocator, input: *const UseInput): AtomicMarkList! {
    let is_allocated = unmarked(allocator, input.numbering.layout_count)?;
    const AllocCtx = struct {
        marks: []AtomicMark,

        fn visit(c: @This(), unit: *const UseUnitView, ids: *const UseTableIdsView) {
            for (layout_id of unit.allocated_layouts) {
                if (prog_id := ids.layouts[layout_id.index()]) {
                    setMark(&c.marks[prog_id.index()]);
                }
            }
        }
    };
    input.forEachUnit(AllocCtx{ marks: is_allocated.slice() }, AllocCtx.visit);
    return move is_allocated;
}

fn findWrittenKeys(
    allocator: std.mem.Allocator,
    layouts: []const Layout,
    input: *const UseInput,
): AtomicMarkList! {
    let is_written = unmarked(allocator, input.property_keys.len())?;
    const WrittenUnitCtx = struct {
        marks: []AtomicMark,

        fn visit(c: @This(), unit: *const UseUnitView, ids: *const UseTableIdsView) {
            for (key of unit.written_keys) {
                if (prog_id := ids.property_keys[key.index()]) {
                    setMark(&c.marks[prog_id.index()]);
                }
            }
        }
    };
    input.forEachUnit(WrittenUnitCtx{ marks: is_written.slice() }, WrittenUnitCtx.visit);

    const chunk_count = (layouts.len + LAYOUTS_IN_A_TASK - 1) / LAYOUTS_IN_A_TASK;
    if (chunk_count > 0) {
        const NonPlainCtx = struct {
            layouts: []const Layout,
            marks: []AtomicMark,

            static fn step(raw: *!?, task_idx: usize) {
                const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
                const start = task_idx * LAYOUTS_IN_A_TASK;
                const end = @min(start + LAYOUTS_IN_A_TASK, st.layouts.len);
                let idx = start;
                while (idx < end) : (idx += 1) {
                    const layout = &st.layouts[idx];
                    if (isPlainRecord(layout)) continue;
                    for (field of layout.fields.items) {
                        if (key := field.key) {
                            setMark(&st.marks[key.index()]);
                        }
                    }
                    for (static_field of layout.static_fields.items) {
                        setMark(&st.marks[static_field.key.index()]);
                    }
                }
            }
        };
        let state = NonPlainCtx{
            layouts: layouts,
            marks: is_written.slice(),
        };
        input.in_parallel.run(chunk_count, unsafe { @ptrCast(&state) }, NonPlainCtx.step);
    }
    return move is_written;
}

/// Nothing else that the executable holds spells a key which only a parser writes and nobody reads.
fn addKeysWrittenByParsers(
    allocator: std.mem.Allocator,
    is_written: []AtomicMark,
    input: *const UseInput,
)! {
    let is_read = unmarked(allocator, input.property_keys.len())?;
    const ReadCtx = struct {
        marks: []AtomicMark,

        fn visit(c: @This(), unit: *const UseUnitView, ids: *const UseTableIdsView) {
            for (key of unit.read_keys) {
                if (prog_id := ids.property_keys[key.index()]) {
                    setMark(&c.marks[prog_id.index()]);
                }
            }
        }
    };
    input.forEachUnit(ReadCtx{ marks: is_read.slice() }, ReadCtx.visit);

    const ParserCtx = struct {
        is_read: []const AtomicMark,
        is_written: []AtomicMark,

        fn visit(c: @This(), unit: *const UseUnitView, ids: *const UseTableIdsView) {
            for (key of unit.keys_written_by_parsers) {
                if (prog_id := ids.property_keys[key.index()]) {
                    if (c.is_read[prog_id.index()].load()) {
                        setMark(&c.is_written[prog_id.index()]);
                    }
                }
            }
        }
    };
    input.forEachUnit(
        ParserCtx{ is_read: is_read.sliceConst(), is_written: is_written },
        ParserCtx.visit,
    );
}

fn findKeysReadAndLaidByNoDescriptor(
    allocator: std.mem.Allocator,
    input: *const UseInput,
): AtomicMarkList! {
    let is_read = unmarked(allocator, input.property_keys.len())?;
    errdefer drop(is_read);
    let is_laid = unmarked(allocator, input.property_keys.len())?;

    const ReadAndLaidCtx = struct {
        is_read: []AtomicMark,
        is_laid: []AtomicMark,

        fn visit(c: @This(), unit: *const UseUnitView, ids: *const UseTableIdsView) {
            for (key of unit.read_keys) {
                if (prog_id := ids.property_keys[key.index()]) {
                    setMark(&c.is_read[prog_id.index()]);
                }
            }
            for (key of unit.keys_laid_by_descriptors) {
                if (prog_id := ids.property_keys[key.index()]) {
                    setMark(&c.is_laid[prog_id.index()]);
                }
            }
        }
    };
    input.forEachUnit(
        ReadAndLaidCtx{ is_read: is_read.slice(), is_laid: is_laid.slice() },
        ReadAndLaidCtx.visit,
    );

    const read_marks = is_read.slice();
    const laid_marks = is_laid.sliceConst();
    let idx: usize = 0;
    while (idx < read_marks.len) : (idx += 1) {
        if (laid_marks[idx].load()) {
            read_marks[idx].store(false);
        }
    }
    return move is_read;
}

fn isStoredByNativeCode(input: *const UseInput, key_id: PropertyKeyId): bool {
    const key = input.property_keys.get(key_id);
    if (key.kind != .Text) return false;
    const text_id = key.text ?? return false;
    const builtin_name = input.strings.builtinName(text_id) ?? return false;
    return builtins_table.is_stored_by_native_code(builtin_name);
}

pub fn markUnusedRecords(
    allocator: std.mem.Allocator,
    layouts: []Layout,
    input: *const UseInput,
)! {
    let is_allocated = findAllocatedLayouts(allocator, input)?;
    let is_written = findWrittenKeys(allocator, layouts, input)?;
    addKeysWrittenByParsers(allocator, is_written.slice(), input)?;
    let is_read = findKeysReadAndLaidByNoDescriptor(allocator, input)?;

    const MarkCtx = struct {
        input: *const UseInput,
        is_written: []const AtomicMark,
        is_read: []const AtomicMark,

        fn visit(c: @This(), layout: *Layout, allocated: bool) {
            if (!isPlainRecord(layout)) return;
            if (!allocated) {
                layout.flags.bits |= LayoutFlags.IS_NEVER_ALLOCATED.bits;
            }
            for (*field of layout.fields.items) {
                const key_id = field.key ?? continue;
                if (c.input.property_keys.get(key_id).kind != .Text) continue;
                const is_required = field.flags.contains(FieldFlags.IS_REQUIRED);
                if (c.is_written[key_id.index()].load() ||
                    (is_required && isStoredByNativeCode(c.input, key_id)))
                {
                    continue;
                }
                field.flags = FieldFlags{ bits: field.flags.bits & ~FieldFlags.IS_REQUIRED.bits };
                field.flags.bits |= FieldFlags.IS_NEVER_WRITTEN.bits;
                if (is_required && c.is_read[key_id.index()].load()) {
                    field.flags.bits |= FieldFlags.WAS_REQUIRED_AND_READ.bits;
                }
            }
        }
    };
    input.forEachLayout(
        layouts,
        is_allocated.sliceConst(),
        MarkCtx{
            input: input,
            is_written: is_written.sliceConst(),
            is_read: is_read.sliceConst(),
        },
        MarkCtx.visit,
    );
}

fn makeRecordWithKeys(allocator: std.mem.Allocator, count: usize): Layout! {
    let layout = Layout.default(allocator);
    errdefer layout.deinit();
    layout.kind = .Record;
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        let f = Field.default();
        f.key = PropertyKeyId.new(idx);
        layout.fields.append(f)?;
    }
    return move layout;
}

pub fn runUnusedRecordsSelfTest(allocator: std.mem.Allocator)! {
    let strings = StringTable.init(allocator);
    defer strings.deinit();
    let property_keys = PropertyKeyTable.init(allocator);
    defer property_keys.deinit();

    const names: [3]string = [ "a", "b", "c" ];
    for (name of names) {
        const text_id = strings.intern(name)?;
        * = property_keys.intern(ir_pkeys.propertyKeyFromText(text_id))?;
    }

    const alloc0: [1]LayoutId = [ LayoutId.new(0) ];
    const written0: [1]PropertyKeyId = [ PropertyKeyId.new(0) ];
    const empty_keys: [0]PropertyKeyId = undefined;

    const unit0 = UseUnitView{
        tables: 0,
        allocated_layouts: alloc0[0..],
        written_keys: written0[0..],
        read_keys: empty_keys[0..0],
        keys_written_by_parsers: empty_keys[0..0],
        keys_laid_by_descriptors: empty_keys[0..0],
    };
    const unit1 = UseUnitView{
        tables: 1,
        allocated_layouts: alloc0[0..],
        written_keys: written0[0..],
        read_keys: empty_keys[0..0],
        keys_written_by_parsers: empty_keys[0..0],
        keys_laid_by_descriptors: empty_keys[0..0],
    };
    const units: [2]UseUnitView = [ unit0, unit1 ];

    const tbl0_layouts: [1]LayoutId? = [ LayoutId.new(2) ];
    const tbl0_keys: [1]PropertyKeyId? = [ PropertyKeyId.new(0) ];
    const tbl1_layouts: [1]LayoutId? = [ LayoutId.new(0) ];
    const tbl1_keys: [1]PropertyKeyId? = [ PropertyKeyId.new(2) ];
    const tables: [2]UseTableIdsView = [
        UseTableIdsView{ layouts: tbl0_layouts[0..], property_keys: tbl0_keys[0..] },
        UseTableIdsView{ layouts: tbl1_layouts[0..], property_keys: tbl1_keys[0..] },
    ];

    let layouts: [3]Layout = [
        makeRecordWithKeys(allocator, 3)?,
        makeRecordWithKeys(allocator, 3)?,
        makeRecordWithKeys(allocator, 3)?,
    ];
    defer {
        for (*l of layouts) l.deinit();
    }

    const input = UseInput{
        units: units[0..],
        numbering: UseNumberingView{ layout_count: 3, tables: tables[0..] },
        property_keys: &property_keys,
        strings: &strings,
        in_parallel: InParallel.serial(),
    };
    markUnusedRecords(allocator, layouts[0..], &input)?;

    const expected_alloc: [3]bool = [ true, false, true ];
    let idx: usize = 0;
    while (idx < 3) : (idx += 1) {
        const never_alloc = layouts[idx].flags.contains(LayoutFlags.IS_NEVER_ALLOCATED);
        std.debug.assert(never_alloc == !expected_alloc[idx]);
        std.debug.assert(layouts[idx].fields.items[0].flags.bits == FieldFlags.default().bits);
        std.debug.assert(layouts[idx].fields.items[1].flags.bits == FieldFlags.IS_NEVER_WRITTEN.bits);
        std.debug.assert(layouts[idx].fields.items[2].flags.bits == FieldFlags.default().bits);
    }
}
