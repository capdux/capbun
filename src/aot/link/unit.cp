// Source: bun-v1.5.0 src/aot/link/unit.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import load_proj from "../load/project.cp";
import pkeys from "./program_keys.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const DataId = ir_ids.DataId;
pub const EvalScopeId = ir_ids.EvalScopeId;
pub const ExpectedResultId = ir_ids.ExpectedResultId;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const VariableId = ir_ids.VariableId;
pub const InParallel = ir_parallel.InParallel;
pub const FileId = load_proj.FileId;
pub const ProgramFile = load_proj.ProgramFile;
pub const KeyContext = pkeys.KeyContext;

const FUNCTIONS_PACKED_AT_A_TIME: usize = 1 << 11;

pub struct TableLengths {
    strings: u32 = 0,
    property_keys: u32 = 0,
    types: u32 = 0,
    functions: u32 = 0,
    layouts: u32 = 0,
    variables: u32 = 0,
    modules: u32 = 0,
    module_failures: u32 = 0,
    eval_scopes: u32 = 0,
    data: u32 = 0,
    expected_results: u32 = 0,

    fn max(other: TableLengths): TableLengths {
        return TableLengths{
            strings: @max(_.strings, other.strings),
            property_keys: @max(_.property_keys, other.property_keys),
            types: @max(_.types, other.types),
            functions: @max(_.functions, other.functions),
            layouts: @max(_.layouts, other.layouts),
            variables: @max(_.variables, other.variables),
            modules: @max(_.modules, other.modules),
            module_failures: @max(_.module_failures, other.module_failures),
            eval_scopes: @max(_.eval_scopes, other.eval_scopes),
            data: @max(_.data, other.data),
            expected_results: @max(_.expected_results, other.expected_results),
        };
    }

    fn eql(other: TableLengths): bool {
        return std.meta.eql(_, other);
    }
}

pub struct PositionTable {
    line_starts: std.array_list.Managed(u32),
    column_adjustments: std.array_list.Managed(u32),
    quoted_sources: std.array_list.Managed(u32),
    quoted_source_text: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): PositionTable {
        return PositionTable{
            line_starts: std.array_list.Managed(u32).init(allocator),
            column_adjustments: std.array_list.Managed(u32).init(allocator),
            quoted_sources: std.array_list.Managed(u32).init(allocator),
            quoted_source_text: std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.line_starts.deinit();
        _.column_adjustments.deinit();
        _.quoted_sources.deinit();
        _.quoted_source_text.deinit();
    }
}

pub struct AppendedText {
    position: u32,
    text_offset: u32,
    text_len: u32,
}

pub struct PackedTypeRanges {
    bytes: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): PackedTypeRanges {
        return PackedTypeRanges{ bytes: std.array_list.Managed(u8).init(allocator) };
    }

    ~init() {
        _.bytes.deinit();
    }
}

pub struct ModuleFragment {
    positions: PositionTable,
    erased_type_ranges: PackedTypeRanges? = null,
    appended_texts: std.array_list.Managed(AppendedText),

    ~init() {
        if (*r := _.erased_type_ranges) {
            r.~init();
        }
        _.appended_texts.deinit();
    }
}

pub struct FileTypeRanges {
    file: ProgramFile,
    ranges: PackedTypeRanges,
}

pub struct FileAppendedTexts {
    file: ProgramFile,
    texts: std.array_list.Managed(AppendedText),
}

pub struct LayoutPair {
    sub: LayoutId,
    super: LayoutId,
}

pub struct FunctionPair {
    sub: FunctionId,
    super: FunctionId,
}

pub struct FunctionBuiltinPair {
    function: FunctionId,
    builtin: BuiltinId,
}

pub struct NameOfHeirEntry {
    heir: LayoutId,
    name: PropertyKeyId,
    parent_kind: u8,
}

pub struct LinkUnit {
    file: ProgramFile,
    is_checked: bool,
    shared_handle: usize,
    lengths: TableLengths,
    tables: u32,
    layouts_named_by_code: std.array_list.Managed(LayoutId),
    allocated_layouts: std.array_list.Managed(LayoutId),
    names_of_heirs: std.array_list.Managed(NameOfHeirEntry),
    written_keys: std.array_list.Managed(PropertyKeyId),
    read_keys: std.array_list.Managed(PropertyKeyId),
    keys_laid_by_descriptors: std.array_list.Managed(PropertyKeyId),
    keys_written_by_parsers: std.array_list.Managed(PropertyKeyId),
    supertype_edges: std.array_list.Managed(LayoutPair),
    function_type_edges: std.array_list.Managed(FunctionPair),
    builtin_members: std.array_list.Managed(FunctionBuiltinPair),
    module: ModuleFragment,

    fn takeErasedTypeRanges(*_): FileTypeRanges? {
        if (_.module.erased_type_ranges == null) return null;
        const ranges = _.module.erased_type_ranges.?;
        _.module.erased_type_ranges = null;
        return FileTypeRanges{ file: _.file, ranges: move ranges };
    }

    fn takeAppendedTexts(*_): FileAppendedTexts? {
        if (_.module.appended_texts.items.len == 0) return null;
        const alloc = _.module.appended_texts.allocator;
        const taken = _.module.appended_texts;
        _.module.appended_texts = std.array_list.Managed(AppendedText).init(alloc);
        return FileAppendedTexts{ file: _.file, texts: move taken };
    }

    fn trimPositions(*_)! {
        trimList(u32, &_.module.positions.line_starts)?;
        trimList(u32, &_.module.positions.column_adjustments)?;
        trimList(u32, &_.module.positions.quoted_sources)?;
        trimList(u8, &_.module.positions.quoted_source_text)?;
    }

    ~init() {
        _.layouts_named_by_code.deinit();
        _.allocated_layouts.deinit();
        _.names_of_heirs.deinit();
        _.written_keys.deinit();
        _.read_keys.deinit();
        _.keys_laid_by_descriptors.deinit();
        _.keys_written_by_parsers.deinit();
        _.supertype_edges.deinit();
        _.function_type_edges.deinit();
        _.builtin_members.deinit();
    }
}

/// The allocator leaves a block that is at least half used as long as it is.
pub fn trimList(comptime T: type, list: *std.array_list.Managed(T))! {
    const cap = list.capacity;
    const len = list.items.len;
    if (cap > len && (cap - len) > (len / 8)) {
        list.shrinkAndFree(len)?;
    }
}

pub fn packRunCount(total_functions: usize): usize {
    if (total_functions <= FUNCTIONS_PACKED_AT_A_TIME) return 1;
    return (total_functions + FUNCTIONS_PACKED_AT_A_TIME - 1) / FUNCTIONS_PACKED_AT_A_TIME;
}
