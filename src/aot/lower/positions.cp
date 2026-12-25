// Source: bun-v1.5.0 src/aot/lower/positions.rs | Eco: decouple

pub import bindings from "./positions/bindings.cp";
pub import functions from "./positions/functions.cp";
pub import written from "./positions/written.cp";

import types_mod from "./types.cp";
import ir_declared from "../ir/declared.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_types from "../ir/types.cp";

pub const comes_from_elsewhere = bindings.comes_from_elsewhere;
pub const is_made_by_its_file = bindings.is_made_by_its_file;
pub const last_token_position = written.last_token_position;

pub const DeclaredType = ir_declared.DeclaredType;
pub const Mapped = ir_declared.Mapped;
pub const PositionFlags = ir_declared.PositionFlags;
pub const TypeId = ir_ids.TypeId;
pub const LayoutKey = ir_keys.LayoutKey;
pub const Primitives = ir_types.Primitives;
pub const Type = ir_types.Type;
pub const TypeTable = ir_types.TypeTable;

pub const CheckerTypeId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const TypeNodeId = u32;

pub struct Sym {
    file: FileId,
    id: SymbolId,
}

pub struct FunctionPositions {
    receiver: DeclaredType,
    parameters: std.array_list.Managed(DeclaredType),
    result: DeclaredType,
    returned: DeclaredType,
    yielded: DeclaredType,

    static fn init(
        allocator: std.mem.Allocator,
        receiver: DeclaredType,
        result: DeclaredType,
        returned: DeclaredType,
        yielded: DeclaredType,
    ): FunctionPositions {
        return FunctionPositions{
            receiver: receiver,
            parameters: std.array_list.Managed(DeclaredType).init(allocator),
            result: result,
            returned: returned,
            yielded: yielded,
        };
    }

    ~init() {
        _.parameters.deinit();
    }
}

pub struct NamedVariable {
    position: DeclaredType,
    is_constant_zero: bool,
}

const SYMBOLS_OF_PAGE: usize = 64;

pub struct NamedVariablePage {
    entries: [SYMBOLS_OF_PAGE]NamedVariable?,

    static fn init(): NamedVariablePage {
        return NamedVariablePage{
            entries: [null] ** SYMBOLS_OF_PAGE,
        };
    }
}

pub struct NamedVariables {
    pages: std.array_list.Managed(NamedVariablePage?),

    static fn init(allocator: std.mem.Allocator): NamedVariables {
        return NamedVariables{
            pages: std.array_list.Managed(NamedVariablePage?).init(allocator),
        };
    }

    ~init() { _.pages.deinit(); }

    fn get(symbol: SymbolId): NamedVariable? {
        const idx = @as(usize, symbol);
        const page_idx = idx / SYMBOLS_OF_PAGE;
        if (page_idx >= _.pages.items.len) return null;
        if (page := _.pages.items[page_idx]) return page.entries[idx % SYMBOLS_OF_PAGE];
        return null;
    }

    fn insert(*_, symbol: SymbolId, named: NamedVariable)! {
        const idx = @as(usize, symbol);
        const at = idx / SYMBOLS_OF_PAGE;
        while (_.pages.items.len <= at) _.pages.append(null)?;
        if (_.pages.items[at] == null) _.pages.items[at] = NamedVariablePage.init();
        _.pages.items[at].?.entries[idx % SYMBOLS_OF_PAGE] = named;
    }
}

pub struct BuiltPositionKey {
    pair: u64,
    mask: u8,
}

pub struct PositionState {
    annotations: std.AutoHashMap(TypeNodeId, DeclaredType),
    named_variables: NamedVariables,
    variables: std.AutoHashMap(Sym, DeclaredType),
    constant_zeros: std.AutoHashMap(Sym, void),
    functions: std.AutoHashMap(FnId, FunctionPositions),
    built: std.AutoHashMap(BuiltPositionKey, DeclaredType),
    shapes_being_mapped: u32,
    has_int32_promise: bool,

    static fn init(allocator: std.mem.Allocator): PositionState {
        return PositionState{
            annotations: std.AutoHashMap(TypeNodeId, DeclaredType).init(allocator),
            named_variables: NamedVariables.init(allocator),
            variables: std.AutoHashMap(Sym, DeclaredType).init(allocator),
            constant_zeros: std.AutoHashMap(Sym, void).init(allocator),
            functions: std.AutoHashMap(FnId, FunctionPositions).init(allocator),
            built: std.AutoHashMap(BuiltPositionKey, DeclaredType).init(allocator),
            shapes_being_mapped: 0,
            has_int32_promise: false,
        };
    }

    ~init() {
        _.annotations.deinit();
        _.variables.deinit();
        _.constant_zeros.deinit();
        let it = _.functions.valueIterator();
        while (fp := it.next()) fp.~init();
        _.functions.deinit();
        _.built.deinit();
    }

    fn begin_mapping_shape(*_) { _.shapes_being_mapped += 1; }
    fn end_mapping_shape(*_) { _.shapes_being_mapped -= 1; }
}

const MAX_DEPTH_OF_LISTED_MEMBERS: u32 = 8;

enum TypeOrigin {
    Checked,
    Written,
}

struct PositionSource {
    ty: CheckerTypeId,
    mapped: Mapped,
    listed_nullish: Primitives,
    origin: TypeOrigin,
}

fn map_source(file: auto, ty: CheckerTypeId, origin: TypeOrigin): PositionSource {
    let mapped = file.map_type_at(ty);
    if (mapped.ty.to_word() == TypeTable.NEVER.to_word()) {
        mapped = Mapped.UNKNOWN;
    }
    return PositionSource{
        ty: ty,
        mapped: mapped,
        listed_nullish: find_listed_nullish_at(file, ty, mapped.ty),
        origin: origin,
    };
}

fn find_listed_nullish_at(file: auto, ty: CheckerTypeId, mapped: TypeId): Primitives {
    const says_which = file.is_checked() && file.queries.files().options.strict_null_checks;
    const held = file.fragment.types.get(mapped).primitives;
    if (!says_which || !held.intersects(Primitives.NULLISH)) {
        return Primitives.NULLISH;
    }
    const row = @as(usize, file.queries.row_of_type(ty));
    if (listed := file.task.memo.find_listed_nullish(row)) {
        return listed;
    }
    let gives_up = false;
    const unstable_answers = file.queries.count_unstable_answers();
    const listed = find_listed_nullish(file, ty, 0, &gives_up);
    if (!gives_up && file.queries.count_unstable_answers() == unstable_answers) {
        file.task.memo.keep_listed_nullish(row, listed);
    }
    return listed;
}

fn find_listed_nullish(file: auto, ty: CheckerTypeId, depth: u32, gives_up: *bool): Primitives {
    if (depth > MAX_DEPTH_OF_LISTED_MEMBERS) {
        return Primitives.NULLISH;
    }
    const shape_opt = file.queries.type_shape_opt(ty);
    if (shape_opt == null) {
        gives_up.* = true;
        return Primitives.NULLISH;
    }
    const shape = shape_opt.?;
    if (!shape.trust.is_trusted()) {
        return Primitives.NULLISH;
    }
    return switch (shape.kind) {
        .Undefined => Primitives.UNDEFINED,
        .Null => Primitives.NULL,
        .Anything, .Never => Primitives.NULLISH,
        .TypeVariable tv => blk: {
            if (constraint := tv.constraint) {
                break :blk find_listed_nullish(file, constraint, depth + 1, gives_up);
            }
            break :blk Primitives.NULLISH;
        },
        .Union members => blk: {
            let listed = Primitives.empty();
            for (member of members) {
                listed = listed.union_with(find_listed_nullish(file, member, depth + 1, gives_up));
            }
            break :blk listed;
        },
        .Int32 i32_shape => find_listed_nullish(file, i32_shape.base, depth + 1, gives_up),
        else => Primitives.empty(),
    };
}

fn find_omitted_nullish(file: auto, source: PositionSource): PositionFlags {
    const held = file.fragment.types.get(source.mapped.ty).primitives;
    const omitted = held.intersect(Primitives.NULLISH).without(source.listed_nullish);
    let flags = PositionFlags.empty();
    if (omitted.is_empty()) {
        return flags;
    }
    if (omitted.contains(Primitives.NULL)) {
        flags = flags.union_with(PositionFlags.OMITS_NULL);
    }
    if (omitted.contains(Primitives.UNDEFINED)) {
        flags = flags.union_with(PositionFlags.OMITS_UNDEFINED);
    }
    return flags;
}

fn choose_source(file: auto, pos_types: auto): PositionSource? {
    let checked: PositionSource? = null;
    if (checked_ty := pos_types.checked_ok()) {
        checked = map_source(file, checked_ty, TypeOrigin.Checked);
    }
    const written_opt = pos_types.written.written();
    if (written_opt == null) {
        return checked;
    }
    const written_ty = written_opt.?;
    let source: PositionSource = undefined;
    if (c := checked) {
        if (c.ty == written_ty) {
            source = c;
            source.origin = TypeOrigin.Written;
        } else {
            source = map_source(file, written_ty, TypeOrigin.Written);
        }
    } else {
        source = map_source(file, written_ty, TypeOrigin.Written);
    }
    if (source.mapped.ty.to_word() == TypeTable.ANYTHING.to_word()) {
        if (c := checked) {
            let res = c;
            res.mapped = Mapped.expected(c.mapped.ty);
            return res;
        }
        return null;
    }
    if (c := checked) {
        const listed = file.fragment.types.get(c.mapped.ty).primitives.intersect(Primitives.NULLISH);
        if (!file.fragment.types.get(source.mapped.ty).primitives.contains(listed)) {
            const listed_id = file.fragment.types.intern(Type.primitives(listed));
            source.mapped.ty = file.fragment.types.union_types(source.mapped.ty, listed_id);
        }
        source.listed_nullish = source.listed_nullish.union_with(c.listed_nullish);
    }
    return source;
}

fn find_promise(file: auto, source: PositionSource): PositionFlags {
    const is_tested = file.is_checked()
        && source.mapped.is_checked
        && source.mapped.ty.to_word() != TypeTable.ANYTHING.to_word();
    if (!is_tested
        || source.origin == TypeOrigin.Checked
        || !file.queries.is_int32_written()
        || !types_mod.lists_int32(file, source.ty))
    {
        return PositionFlags.empty();
    }
    if (file.is_in_dependency()) {
        return PositionFlags.IS_INT32_PROMISE.union_with(PositionFlags.IS_DECLARED_BY_DEPENDENCY);
    }
    return PositionFlags.IS_INT32_PROMISE;
}

fn finish_position(file: auto, source: PositionSource, flags: PositionFlags): DeclaredType {
    const mapped = if (file.is_checked()) source.mapped else Mapped.expected(source.mapped.ty);
    if (flags.contains(PositionFlags.IS_INT32_PROMISE)) {
        file.types.positions.has_int32_promise = true;
    }
    return DeclaredType.new(mapped, null, flags);
}

fn build_position_anew(file: auto, pos_types: auto): DeclaredType {
    const source_opt = choose_source(file, pos_types);
    if (source_opt == null) {
        return DeclaredType.untyped();
    }
    const source = source_opt.?;
    const flags = find_promise(file, source).union_with(find_omitted_nullish(file, source));
    return finish_position(file, source, flags);
}

fn build_position_of_types(file: auto, pos_types: auto): DeclaredType {
    if (file.types.positions.shapes_being_mapped != 0) {
        return build_position_anew(file, pos_types);
    }
    let written_val: u32 = 0;
    let is_written: u8 = 0;
    switch (pos_types.written) {
        .Written ty => {
            written_val = ty;
            is_written = 1;
        }
        .Unwritten, .GaveUp => {}
    }
    let checked_val: u32 = 0;
    let is_checked: u8 = 0;
    if (c_ty := pos_types.checked_ok()) {
        checked_val = c_ty;
        is_checked = 2;
    }
    const key = BuiltPositionKey{
        pair: (@as(u64, written_val) << 32) | @as(u64, checked_val),
        mask: is_written | is_checked,
    };
    if (existing := file.types.positions.built.get(key)) {
        return existing;
    }
    const unstable_before = file.queries.count_unstable_answers();
    const position = build_position_anew(file, pos_types);
    if (file.queries.count_unstable_answers() == unstable_before) {
        file.types.positions.built.put(key, position) catch unreachable;
    }
    return position;
}

pub fn create_position(file: auto, pos_types: auto): DeclaredType {
    const position = build_position_of_types(file, pos_types);
    if (file.fragment.types.get(position.ty).layouts.len != 0) {
        file.note_layouts_of_objects(position.ty);
    }
    return position;
}

pub fn create_written_position(file: auto, pos_types: auto): DeclaredType {
    if (pos_types.written.written() != null) {
        return create_position(file, pos_types);
    }
    return DeclaredType.untyped();
}

pub fn create_expected_position(file: auto, pos_types: auto, admits_records: bool): DeclaredType {
    const source_opt = choose_source(file, pos_types);
    if (source_opt == null) {
        return DeclaredType.untyped();
    }
    let source = source_opt.?;
    let names_classes_alone = true;
    for (layout of file.fragment.types.get(source.mapped.ty).layouts) {
        const is_cls = switch (file.fragment.layout_key(layout)) {
            .Class, .ConstructorFunction, .Library => true,
            else => false,
        };
        if (!is_cls) {
            names_classes_alone = false;
            break;
        }
    }
    if (!names_classes_alone && !admits_records) {
        return DeclaredType.untyped();
    }
    source.mapped = Mapped.expected(source.mapped.ty);
    const flags = find_omitted_nullish(file, source);
    return finish_position(file, source, flags);
}

pub fn create_member_position(file: auto, pos_types: auto): DeclaredType {
    const position = build_position_of_types(file, pos_types);
    const written_ty = pos_types.written.written();
    const ty: CheckerTypeId? = written_ty ?? pos_types.checked_ok();
    return mark_never(file, position, ty);
}

pub fn mark_never(file: auto, position_in: DeclaredType, ty_opt: CheckerTypeId?): DeclaredType {
    let position = position_in;
    if (position.ty.to_word() == TypeTable.ANYTHING.to_word() && file.is_checked()) {
        if (ty := ty_opt) {
            if (file.map_type_at(ty).ty.to_word() == TypeTable.NEVER.to_word()) {
                position.flags = position.flags.union_with(PositionFlags.IS_NEVER);
            }
        }
    }
    return position;
}

pub fn add_undefined(file: auto, position_in: DeclaredType): DeclaredType {
    let position = position_in;
    const has_undef = file.fragment.types.get(position.ty).primitives.contains(Primitives.UNDEFINED);
    if (!has_undef) {
        position.ty = file.fragment.types.union_types(position.ty, TypeTable.UNDEFINED);
    }
    position.flags = position.flags.without(PositionFlags.OMITS_UNDEFINED);
    return position;
}

pub fn annotation_position(file: auto, annotation: TypeNodeId): DeclaredType {
    if (file.hir.is_type_node_none(annotation)) {
        return DeclaredType.untyped();
    }
    if (existing := file.types.positions.annotations.get(annotation)) {
        return existing;
    }
    let position = DeclaredType.untyped();
    switch (file.queries.written_type(annotation)) {
        .Written ty => {
            const source = map_source(file, ty, TypeOrigin.Written);
            const flags = find_promise(file, source).union_with(find_omitted_nullish(file, source));
            position = finish_position(file, source, flags);
        }
        .Unwritten, .GaveUp => {}
    }
    file.note_layouts_of_objects(position.ty);
    file.types.positions.annotations.put(annotation, position) catch unreachable;
    return position;
}

fn named_variable(file: auto, symbol: SymbolId): NamedVariable {
    if (named := file.types.positions.named_variables.get(symbol)) {
        return named;
    }
    return find_named_variable(file, symbol);
}

fn find_named_variable(file: auto, symbol: SymbolId): NamedVariable {
    const variable: Sym = switch (file.inputs.modules.import_binding(file.file, symbol)) {
        .Variable exported => exported,
        else => file.queries.canonical_symbol(file.file, symbol),
    };
    const position = variable_position(file, variable);
    const is_replaceable = file.inputs.modules.is_replaceable(variable);
    const named = NamedVariable{
        position: position,
        is_constant_zero: file.types.positions.constant_zeros.contains(variable) && !is_replaceable,
    };
    file.types.positions.named_variables.insert(symbol, named) catch unreachable;
    return named;
}

pub fn binding_position(file: auto, symbol: SymbolId): DeclaredType {
    return named_variable(file, symbol).position;
}

pub fn is_constant_zero(file: auto, symbol: SymbolId): bool {
    return named_variable(file, symbol).is_constant_zero;
}

pub fn variable_position(file: auto, symbol: Sym): DeclaredType {
    if (existing := file.types.positions.variables.get(symbol)) {
        return existing;
    }
    const position = file.compute_variable_position(symbol);
    file.types.positions.variables.put(symbol, position) catch unreachable;
    return position;
}

pub fn function_positions(file: auto, function: FnId): FunctionPositions {
    if (existing := file.types.positions.functions.get(function)) return existing;
    const computed = functions.compute_function_positions(file, function);
    file.types.positions.functions.put(function, computed) catch unreachable;
    return file.types.positions.functions.get(function).?;
}

pub fn has_int32_promise(file: auto): bool {
    return file.types.positions.has_int32_promise;
}
