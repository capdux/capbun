// Source: bun-v1.5.0 src/aot/lower/types/memo.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const Mapped = ir_declared.Mapped;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const TypeId = ir_ids.TypeId;
pub const Primitives = ir_types.Primitives;
pub const TypeTable = ir_types.TypeTable;

pub const CheckerTypeId = u32;
pub const ClassId = u32;
pub const FileId = u32;
pub const FnId = u32;

pub const NO_WEIGHT: u32 = 0xFFFF_FFFF;

pub struct ClassRef {
    file: FileId,
    cls: ClassId,

    fn eql(other: ClassRef): bool {
        return _.file == other.file && _.cls == other.cls;
    }
}

pub struct FunctionRef {
    file: FileId,
    function: FnId,

    fn eql(other: FunctionRef): bool {
        return _.file == other.file && _.function == other.function;
    }
}

pub struct MappedType {
    mapped: Mapped,
    weight: u32? = null,
}

pub struct ObjectLayoutLookup {
    layout: LayoutId?,
}

pub union(enum) LeftInFile {
    Unknown,
    Nothing,
    Class: ClassRef,
    ConstructorFunction: FunctionRef,
    ObjectType: LayoutId?,

    fn isUnknown(): bool {
        return switch (_.*) {
            .Unknown => true,
            else => false,
        };
    }
}

pub struct MemoEntry {
    mapped: Mapped = Mapped.UNKNOWN,
    weight: u32 = NO_WEIGHT,
    seen_in: u32 = 0,
    found_in: u32 = 0,
    shallow: Mapped = Mapped.UNKNOWN,
    shallow_seen_in: u32 = 0,
    is_alike_in_every_file: bool = false,
    left_in_file: LeftInFile = LeftInFile.Unknown,
    first_function_type: u32 = 0,
    function_type_count: u32 = 0,
    object_type: LayoutId? = null,
    object_type_found_in: u32 = 0,
    said_by: [2]u32 = [0, 0],
    said_in: u32 = 0,
    listed_nullish: Primitives? = null,
    object_layout: LayoutId? = null,
    object_layout_found_in: u32 = 0,

    static fn empty(): MemoEntry {
        return MemoEntry{};
    }

    fn names_type_from(first: u32): bool {
        return _.mapped.ty.to_word() >= first || _.shallow.ty.to_word() >= first;
    }

    fn is_stamped_by(visit: u32): bool {
        return _.seen_in == visit ||
            _.shallow_seen_in == visit ||
            _.object_type_found_in == visit ||
            _.said_in == visit ||
            _.object_layout_found_in == visit;
    }

    fn last_stamp(): u32 {
        let best = _.seen_in;
        if (_.shallow_seen_in > best) best = _.shallow_seen_in;
        if (_.object_type_found_in > best) best = _.object_type_found_in;
        if (_.said_in > best) best = _.said_in;
        if (_.object_layout_found_in > best) best = _.object_layout_found_in;
        return best;
    }
}

pub struct TypeMemo {
    allocator: std.mem.Allocator,
    rows: std.array_list.Managed(MemoEntry),
    is_plain_cache: std.array_list.Managed(bool),
    function_types: std.array_list.Managed(FunctionId),

    static fn init(allocator: std.mem.Allocator): TypeMemo {
        return TypeMemo{
            allocator: allocator,
            rows: std.array_list.Managed(MemoEntry).init(allocator),
            is_plain_cache: std.array_list.Managed(bool).init(allocator),
            function_types: std.array_list.Managed(FunctionId).init(allocator),
        };
    }

    ~init() {
        _.rows.deinit();
        _.is_plain_cache.deinit();
        _.function_types.deinit();
    }

    fn ensure_row(*_, row: usize)! {
        while (_.rows.items.len <= row) {
            _.rows.append(MemoEntry.empty())?;
        }
    }

    fn get_row(row: usize): MemoEntry? {
        if (row >= _.rows.items.len) {
            return null;
        }
        return _.rows.items[row];
    }

    /// The layout of an object type in the file of `visit`, or that it has none.
    fn find_object_layout(row: usize, visit: u32): ObjectLayoutLookup? {
        const entry = _.get_row(row) ?? return null;
        if (entry.object_layout_found_in == visit) {
            return ObjectLayoutLookup{ layout: entry.object_layout };
        }
        return null;
    }

    fn keep_object_layout(*_, row: usize, visit: u32, layout: LayoutId?)! {
        _.ensure_row(row)?;
        _.rows.items[row].object_layout = layout;
        _.rows.items[row].object_layout_found_in = visit;
    }

    fn find_listed_nullish(row: usize): Primitives? {
        const entry = _.get_row(row) ?? return null;
        return entry.listed_nullish;
    }

    fn keep_listed_nullish(*_, row: usize, listed: Primitives)! {
        _.ensure_row(row)?;
        _.rows.items[row].listed_nullish = listed;
    }

    fn is_alike_in_every_file(row: usize): bool {
        if (entry := _.get_row(row)) {
            return entry.is_alike_in_every_file;
        }
        return false;
    }

    fn is_plain(*_, types: auto, ty: TypeId): bool! {
        const target_idx = ty.index();
        if (target_idx < _.is_plain_cache.items.len) {
            return _.is_plain_cache.items[target_idx];
        }
        let idx = _.is_plain_cache.items.len;
        while (idx <= target_idx) : (idx += 1) {
            const described = types.describedAt(idx);
            let plain = described.layouts.len == 0 &&
                described.functions.len == 0 &&
                described.environment == null;
            if (plain) {
                for (part of described.classes) {
                    for (held of part.contents) {
                        if (!_.is_plain_cache.items[held.index()]) {
                            plain = false;
                            break;
                        }
                    }
                    if (!plain) {
                        break;
                    }
                }
            }
            _.is_plain_cache.append(plain)?;
        }
        return _.is_plain_cache.items[target_idx];
    }

    fn hand_on(move _): TypeMemo {
        let next = TypeMemo{
            allocator: _.allocator,
            rows: std.array_list.Managed(MemoEntry).init(_.allocator),
            is_plain_cache: _.is_plain_cache,
            function_types: std.array_list.Managed(FunctionId).init(_.allocator),
        };
        _.rows.deinit();
        _.function_types.deinit();
        return next;
    }

    fn forget_types_from(*_, first: u32) {
        let last_visit: u32 = 0;
        for (entry of _.rows.items) {
            const stamp = entry.last_stamp();
            if (stamp > last_visit) {
                last_visit = stamp;
            }
        }
        let i: usize = 0;
        while (i < _.rows.items.len) : (i += 1) {
            const entry = _.rows.items[i];
            if (entry.names_type_from(first) || entry.is_stamped_by(last_visit)) {
                _.rows.items[i] = MemoEntry.empty();
            }
        }
        const limit: usize = first;
        if (_.is_plain_cache.items.len > limit) {
            _.is_plain_cache.items.len = limit;
        }
    }
}

pub fn depends_on_file(kind: auto): bool {
    return switch (kind) {
        .AnyObject,
        .Function,
        .ClassConstructor,
        .Class,
        .ConstructorFunctionInstance,
        .Object,
        => true,
        .Anything,
        .TypeVariable,
        .Never,
        .Undefined,
        .Null,
        .Boolean,
        .BooleanLiteral,
        .Number,
        .NumberLiteral,
        .NumericEnumMember,
        .BigInt,
        .BigIntLiteral,
        .String,
        .StringLiteral,
        .TemplateLiteral,
        .Symbol,
        .Array,
        .Tuple,
        .Builtin,
        .Union,
        .Int32,
        => false,
    };
}

fn has_only_parts_alike_in_every_file(
    file: auto,
    ty: CheckerTypeId,
    edges_mod: auto,
): bool {
    const shape = file.queries.type_shape_ok(ty) ?? return true;
    if (depends_on_file(shape.kind)) {
        return false;
    }
    const edges = edges_mod.collect_edges(file, ty);
    for (edge of edges) {
        const row: usize = file.queries.row_of_type(edge.target);
        if (!file.task.memo.is_alike_in_every_file(row)) {
            return false;
        }
    }
    return true;
}

fn is_mapped_alike_in_every_file(
    file: auto,
    ty: CheckerTypeId,
    entry: MappedType,
    unstable_answers_before: u64,
    edges_mod: auto,
): bool! {
    if (entry.weight == null) {
        return false;
    }
    if (file.queries.count_unstable_answers() != unstable_answers_before) {
        return false;
    }
    const plain = file.task.memo.is_plain(file.fragment.types, entry.mapped.ty)?;
    if (!plain) {
        return false;
    }
    return has_only_parts_alike_in_every_file(file, ty, edges_mod);
}

fn find_what_is_left_in_file(file: auto, ty: CheckerTypeId): LeftInFile {
    const shape = file.queries.type_shape_ok(ty) ?? return LeftInFile.Nothing;
    return switch (shape.kind) {
        .AnyObject => if (file.is_type_of_module(ty)) LeftInFile.Unknown else LeftInFile.Nothing,
        .Class cls => LeftInFile.Class(cls),
        .ConstructorFunctionInstance function => LeftInFile.ConstructorFunction(function),
        .Object => LeftInFile.ObjectType(file.object_type_layout(ty)),
        else => LeftInFile.Nothing,
    };
}

pub fn meet_again(file: auto, explored: auto, row: usize): bool! {
    if (file.queries.answers_only_what_is_known()) {
        return false;
    }
    const ty = explored.ty;
    const entry = file.task.memo.get_row(row) ?? return false;
    if (entry.left_in_file.isUnknown()) {
        return false;
    }
    for (edge of explored.edges) {
        if (edge.target == ty) {
            return false;
        }
        const part_row: usize = file.queries.row_of_type(edge.target);
        const part = file.task.memo.get_row(part_row) ?? return false;
        if (part.found_in > entry.found_in) {
            return false;
        }
    }

    switch (entry.left_in_file) {
        .Unknown, .Nothing => {},
        .Class cls => {
            * = file.class_type_layout(cls, ty);
        }
        .ConstructorFunction function => {
            * = file.declare_constructor_function_layout(function);
        }
        .ObjectType layout => {
            if (file.object_type_layout(ty) != layout) {
                return false;
            }
        }
    }

    const first: usize = entry.first_function_type;
    const end: usize = first + entry.function_type_count;
    let index = first;
    while (index < end) : (index += 1) {
        const function_type = file.task.memo.function_types.items[index];
        file.declare_function_type_again(function_type);
    }
    file.task.memo.ensure_row(row)?;
    file.task.memo.rows.items[row].seen_in = file.task.visit;
    return true;
}

pub fn is_said_by_an_earlier_file(file: auto, ty: CheckerTypeId): bool {
    const row: usize = file.queries.row_of_type(ty);
    const checked_idx: usize = if (file.is_checked()) 1 else 0;
    let said_by: u32 = 0;
    if (entry := file.task.memo.get_row(row)) {
        said_by = entry.said_by[checked_idx];
    }
    if (said_by != 0 && said_by - 1 < file.file) {
        return true;
    }
    if (earlier := file.inputs.said_types.find(ty, file.is_checked())) {
        return earlier < file.file;
    }
    return false;
}

pub fn note_that_the_file_has_said(file: auto, ty: CheckerTypeId)! {
    const row: usize = file.queries.row_of_type(ty);
    const checked_idx: usize = if (file.is_checked()) 1 else 0;
    const file_num = file.file;
    const visit = file.task.visit;
    file.task.memo.ensure_row(row)?;
    file.task.memo.rows.items[row].said_by[checked_idx] = file_num + 1;
    file.task.memo.rows.items[row].said_in = visit;
    if (file.queries.is_known_to_every_task(ty)) {
        file.fragment.note_said_type(ty);
    }
}

pub fn find_number_of_object_type(file: auto, ty: CheckerTypeId): ObjectLayoutLookup? {
    const row: usize = file.queries.row_of_type(ty);
    const entry = file.task.memo.get_row(row) ?? return null;
    if (entry.object_type_found_in != 0) {
        return ObjectLayoutLookup{ layout: entry.object_type };
    }
    return null;
}

pub fn keep_number_of_object_type(file: auto, ty: CheckerTypeId, layout: LayoutId?)! {
    const row: usize = file.queries.row_of_type(ty);
    const visit = file.task.visit;
    file.task.memo.ensure_row(row)?;
    file.task.memo.rows.items[row].object_type = layout;
    file.task.memo.rows.items[row].object_type_found_in = visit;
}

pub fn find_mapped(file: auto, ty: CheckerTypeId): MappedType? {
    const row: usize = file.queries.row_of_type(ty);
    return find_mapped_in_row(file, row);
}

pub fn find_mapped_in_row(file: auto, row: usize): MappedType? {
    const visit = file.task.visit;
    if (row >= file.task.memo.rows.items.len) {
        return null;
    }
    const entry = file.task.memo.rows.items[row];
    if (entry.seen_in != visit && !entry.is_alike_in_every_file) {
        return null;
    }
    file.task.memo.rows.items[row].seen_in = visit;
    return MappedType{
        mapped: entry.mapped,
        weight: if (entry.weight != NO_WEIGHT) entry.weight else null,
    };
}

pub fn keep_mapped(
    file: auto,
    ty: CheckerTypeId,
    row: usize,
    entry: MappedType,
    unstable_answers_before: u64,
    function_types_opt: ([]const FunctionId)?,
    edges_mod: auto,
)! {
    const is_alike = is_mapped_alike_in_every_file(file, ty, entry, unstable_answers_before, edges_mod)?;
    const can_say = function_types_opt != null &&
        entry.weight != null &&
        file.queries.count_unstable_answers() == unstable_answers_before;
    let left_in_file = if (can_say) find_what_is_left_in_file(file, ty) else LeftInFile.Unknown;
    if (file.queries.count_unstable_answers() != unstable_answers_before) {
        left_in_file = LeftInFile.Unknown;
    }

    const visit = file.task.visit;
    const weight = entry.weight ?? NO_WEIGHT;
    const first_function_type: u32 = u32(file.task.memo.function_types.items.len);
    if (!left_in_file.isUnknown()) {
        if (fn_types := function_types_opt) {
            for (ft of fn_types) {
                file.task.memo.function_types.append(ft)?;
            }
        }
    }
    const function_type_count: u32 = u32(file.task.memo.function_types.items.len) - first_function_type;

    file.task.memo.ensure_row(row)?;
    const prev = file.task.memo.rows.items[row];
    if (prev.seen_in == 0 || !prev.mapped.eql(entry.mapped) || prev.weight != weight) {
        file.task.memo.rows.items[row].found_in = visit;
    }
    file.task.memo.rows.items[row].mapped = entry.mapped;
    file.task.memo.rows.items[row].weight = weight;
    file.task.memo.rows.items[row].seen_in = visit;
    file.task.memo.rows.items[row].is_alike_in_every_file = is_alike;
    file.task.memo.rows.items[row].left_in_file = left_in_file;
    file.task.memo.rows.items[row].first_function_type = first_function_type;
    file.task.memo.rows.items[row].function_type_count = function_type_count;
}

pub fn find_shallow(file: auto, ty: CheckerTypeId): Mapped? {
    const row: usize = file.queries.row_of_type(ty);
    const entry = file.task.memo.get_row(row) ?? return null;
    if (entry.shallow_seen_in == file.task.visit) {
        return entry.shallow;
    }
    return null;
}

pub fn keep_shallow(file: auto, ty: CheckerTypeId, mapped: Mapped)! {
    const row: usize = file.queries.row_of_type(ty);
    const visit = file.task.visit;
    file.task.memo.ensure_row(row)?;
    file.task.memo.rows.items[row].shallow = mapped;
    file.task.memo.rows.items[row].shallow_seen_in = visit;
}

pub fn make_test_memo_entry(ty: TypeId, seen_in: u32): MemoEntry {
    let entry = MemoEntry.empty();
    entry.mapped = Mapped.checked(ty);
    entry.weight = 1;
    entry.seen_in = seen_in;
    entry.is_alike_in_every_file = true;
    return entry;
}
