// Source: bun-v1.5.0 src/aot/lower/context.rs | Eco: decouple

pub import function from "./context/function.cp";
pub import function_table from "./context/function_table.cp";
pub import private_names from "./context/private_names.cp";
pub import shown_names from "./context/shown_names.cp";

import builtins_id from "../builtins/id.cp";
import diag_sink from "../diagnostics/sink.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_pkeys from "../ir/property_keys.cp";
import class_mod from "./class.cp";
import counted_places_mod from "./counted_places.cp";
import fragment_mod from "./fragment.cp";
import layouts_mod from "./layouts.cp";
import module_mod from "./module.cp";
import parts_mod from "./parts.cp";
import scope_mod from "./scope.cp";
import tables_mod from "./tables.cp";
import types_mod from "./types.cp";

pub const FunctionLowering = function.FunctionLowering;
pub const CreatedRequire = function.CreatedRequire;
pub const TypeofVariable = function.TypeofVariable;
pub const FunctionTable = function_table.FunctionTable;
pub const MARK_OF_MINIFIED_NAME = shown_names.MARK_OF_MINIFIED_NAME;
pub const ShownNames = shown_names.ShownNames;

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const DiagnosticBuffer = diag_sink.DiagnosticBuffer;
pub const FunctionRole = ir_gen.FunctionRole;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const PropertyKey = ir_pkeys.PropertyKey;
pub const WellKnownSymbol = ir_pkeys.WellKnownSymbol;
pub const ClassState = class_mod.ClassState;
pub const CountedPlaces = counted_places_mod.CountedPlaces;
pub const FragmentBuilder = fragment_mod.FragmentBuilder;
pub const ModuleFragment = fragment_mod.ModuleFragment;
pub const LayoutState = layouts_mod.LayoutState;
pub const ModuleState = module_mod.ModuleState;
pub const PartState = parts_mod.PartState;
pub const SharedOfFile = parts_mod.SharedOfFile;
pub const ScopeAnalysis = scope_mod.ScopeAnalysis;
pub const TaskState = tables_mod.TaskState;
pub const TypeState = types_mod.TypeState;

pub const Atom = u32;
pub const FileId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const SymbolId = u32;

const FIRST_ASCII: u32 = 0x20;
const LAST_ASCII: u32 = 0x7E;
const ATOM_NONE: Atom = 0;
const NAME_IN_GLOBAL_PREFIX: string = "\x00global:";

fn is_printed_as_written(character: u32): bool {
    return character >= FIRST_ASCII && character <= LAST_ASCII;
}

fn hex_nibble(nibble: u8): u8 {
    if (nibble < 10) {
        return '0' + nibble;
    }
    return 'a' + (nibble - 10);
}

fn format_bmp_escape(cp: u32): [6]u8 {
    let out: [6]u8 = [
        '\\',
        'u',
        hex_nibble(u8((cp >> 12) & 0xF)),
        hex_nibble(u8((cp >> 8) & 0xF)),
        hex_nibble(u8((cp >> 4) & 0xF)),
        hex_nibble(u8(cp & 0xF)),
    ];
    return out;
}

fn format_surrogate_pair_escape(cp: u32): [12]u8 {
    const adjusted = cp - 0x10000;
    const high = 0xD800 + (adjusted >> 10);
    const low = 0xDC00 + (adjusted & 0x3FF);
    const hi_esc = format_bmp_escape(high);
    const lo_esc = format_bmp_escape(low);
    let out: [12]u8 = [
        hi_esc[0], hi_esc[1], hi_esc[2], hi_esc[3], hi_esc[4], hi_esc[5],
        lo_esc[0], lo_esc[1], lo_esc[2], lo_esc[3], lo_esc[4], lo_esc[5],
    ];
    return out;
}

pub fn pop_unpaired_backslash(printed: *std.array_list.Managed(u8)) {
    let backslashes: usize = 0;
    let idx: usize = printed.items.len;
    while (idx > 0) {
        idx -= 1;
        if (printed.items[idx] == '\\') {
            backslashes += 1;
        } else {
            break;
        }
    }
    if ((backslashes % 2) == 1 && printed.items.len > 0) {
        printed.items.len -= 1;
    }
}

pub fn regexp_pattern_as_printed(
    allocator: std.mem.Allocator,
    written: []const u8,
): std.array_list.Managed(u8)! {
    let all_ascii = true;
    for (byte of written) {
        if (!is_printed_as_written(u32(byte))) {
            all_ascii = false;
            break;
        }
    }
    let printed = std.array_list.Managed(u8).init(allocator);
    errdefer printed.deinit();
    if (all_ascii) {
        printed.appendSlice(written)?;
        return printed;
    }
    printed.ensureTotalCapacity(written.len * 2)?;
    let pos: usize = 0;
    while (pos < written.len) {
        const first = written[pos];
        let cp: u32 = u32(first);
        let step: usize = 1;
        if (first < 0x80) {
            cp = u32(first);
            step = 1;
        } else if ((first & 0xE0) == 0xC0 && pos + 1 < written.len) {
            cp = (u32(first & 0x1F) << 6) | u32(written[pos + 1] & 0x3F);
            step = 2;
        } else if ((first & 0xF0) == 0xE0 && pos + 2 < written.len) {
            cp = (u32(first & 0x0F) << 12)
                | (u32(written[pos + 1] & 0x3F) << 6)
                | u32(written[pos + 2] & 0x3F);
            step = 3;
        } else if ((first & 0xF8) == 0xF0 && pos + 3 < written.len) {
            cp = (u32(first & 0x07) << 18)
                | (u32(written[pos + 1] & 0x3F) << 12)
                | (u32(written[pos + 2] & 0x3F) << 6)
                | u32(written[pos + 3] & 0x3F);
            step = 4;
        }
        pos += step;
        if (!is_printed_as_written(cp)) {
            pop_unpaired_backslash(*printed);
        }
        if (is_printed_as_written(cp)) {
            printed.append(u8(cp))?;
        } else if (cp <= 0xFFFF) {
            const esc = format_bmp_escape(cp);
            printed.appendSlice(esc[0..6])?;
        } else {
            const esc = format_surrogate_pair_escape(cp);
            printed.appendSlice(esc[0..12])?;
        }
    }
    return printed;
}

pub enum SourceDialect {
    Program,
    Runtime,
}

pub union(enum) SourceKind {
    Program,
    RuntimeModule: RuntimeModule,
    RuntimeFunctions,

    fn dialect(): SourceDialect {
        return switch (_) {
            .Program => SourceDialect.Program,
            .RuntimeModule, .RuntimeFunctions => SourceDialect.Runtime,
        };
    }

    fn function_role(): FunctionRole {
        return switch (_) {
            .Program => FunctionRole.Source,
            .RuntimeModule, .RuntimeFunctions => FunctionRole.Library,
        };
    }
}

pub struct FileInputs {
    source: SourceKind,
    builtins: *const anyopaque_tag,

    fn makes_registries(canonical_registry_ctor: BuiltinId?, mentioned: []const BuiltinId): bool {
        if (ctor := canonical_registry_ctor) {
            for (id of mentioned) {
                if (id == ctor) {
                    return true;
                }
            }
        }
        return false;
    }
}

pub struct anyopaque_tag {}

pub struct LoweringOptions {
    platform: u32,
    embeds_function_source: bool,
    reparses_function_sources: bool,
    removable_flags: u32,
    minifies_identifiers: bool,
    minifies_whitespace: bool,
    obfuscates: bool,
    lists_names_in_map: bool,
    counts_executions: bool,
    runs_tests: bool,
    divides_small_files: bool,
}

pub struct AddedBuiltinName {
    holder: BuiltinId,
    name: Atom,
}

pub struct Span {
    file: FileId,
    start: u32,
    end: u32,
}

pub struct LoweringInputs {
    unreached_files: []const FileId,
    files_of_dependencies: []const FileId,
    makes_registries: bool,
    reads_source_paths: bool,
    may_have_plugins: bool,
    may_replace_evaluators: bool,
    replaced_builtins: []const u32,
    names_added_to_builtins: []const AddedBuiltinName,
    options: LoweringOptions,

    fn names_lie_on_object_prototype(): bool {
        const added = _.names_added_to_builtins;
        let lo: usize = 0;
        let hi: usize = added.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (@intFromEnum(added[mid].holder) < @intFromEnum(BuiltinId.ObjectPrototype)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo < added.len) {
            return added[lo].holder == BuiltinId.ObjectPrototype;
        }
        return false;
    }

    fn is_left_out(file: FileId, module_left_out: bool): bool {
        if (module_left_out) {
            return true;
        }
        return binary_search_u32(_.unreached_files, file);
    }
}

pub fn binary_search_u32(slice: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = slice[mid];
        if (val < needle) {
            lo = mid + 1;
        } else if (val > needle) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

pub struct StoresByNameInList {
    looked_at_from: u32,
    last_store_of: std.AutoHashMap(SymbolId, u32),
    kept_plain_below_null: std.AutoHashMap(SymbolId, void),
    names_stored_on: std.AutoHashMap(SymbolId, std.array_list.Managed(Atom)),

    static fn init(allocator: std.mem.Allocator, looked_at_from: u32): StoresByNameInList {
        return StoresByNameInList{
            looked_at_from: looked_at_from,
            last_store_of: std.AutoHashMap(SymbolId, u32).init(allocator),
            kept_plain_below_null: std.AutoHashMap(SymbolId, void).init(allocator),
            names_stored_on: std.AutoHashMap(SymbolId, std.array_list.Managed(Atom)).init(allocator),
        };
    }

    ~init() {
        let it = _.names_stored_on.valueIterator();
        while (list_ptr := it.next()) {
            list_ptr.deinit();
        }
        _.names_stored_on.deinit();
        _.kept_plain_below_null.deinit();
        _.last_store_of.deinit();
    }
}

pub struct ListsOfFile {
    literals_named_as_prototype_objects: std.AutoHashMap(ExprId, void),
    places_of_this_super_and_return: std.array_list.Managed(u32),
    has_prototype_literals: bool,
    has_places: bool,

    static fn init(allocator: std.mem.Allocator): ListsOfFile {
        return ListsOfFile{
            literals_named_as_prototype_objects: std.AutoHashMap(ExprId, void).init(allocator),
            places_of_this_super_and_return: std.array_list.Managed(u32).init(allocator),
            has_prototype_literals: false,
            has_places: false,
        };
    }

    ~init() {
        _.places_of_this_super_and_return.deinit();
        _.literals_named_as_prototype_objects.deinit();
    }
}

pub struct ScopesOfFile {
    fields_under_signed_members: std.array_list.Managed(MemberId),

    static fn init(allocator: std.mem.Allocator): ScopesOfFile {
        return ScopesOfFile{
            fields_under_signed_members: std.array_list.Managed(MemberId).init(allocator),
        };
    }

    ~init() {
        _.fields_under_signed_members.deinit();
    }
}

pub struct InvalidRegExpItem {
    literal: ExprId,
    sentence: string,
}

pub struct LoweredFileResult {
    diagnostics_count: usize,
    function_sources_reparsed: u64,
}

pub enum FileRoleKind {
    Checked,
    Inferred,
    TypesOnly,
}

pub struct FileLoweringState {
    allocator: std.mem.Allocator,
    file: FileId,
    role: FileRoleKind,
    source: SourceKind,
    simplified_expressions: std.array_list.Managed(ExprId),
    invalid_regexp_literals_left_out: std.array_list.Managed(ExprId),
    levels_of_literals_inside_built_ones: std.AutoHashMap(ExprId, u64),
    namespaces_with_two_tables: std.AutoHashMap(SymbolId, bool),
    names_word_that_mock_looks_for: bool?,
    counted_places: CountedPlaces?,
    written_path: std.array_list.Managed(u8),
    function_sources_reparsed: u64,
    is_checked_flag: bool,

    static fn init(
        allocator: std.mem.Allocator,
        file: FileId,
        role: FileRoleKind,
        source: SourceKind,
    ): FileLoweringState {
        return FileLoweringState{
            allocator: allocator,
            file: file,
            role: role,
            source: source,
            simplified_expressions: std.array_list.Managed(ExprId).init(allocator),
            invalid_regexp_literals_left_out: std.array_list.Managed(ExprId).init(allocator),
            levels_of_literals_inside_built_ones: std.AutoHashMap(ExprId, u64).init(allocator),
            namespaces_with_two_tables: std.AutoHashMap(SymbolId, bool).init(allocator),
            names_word_that_mock_looks_for: null,
            counted_places: null,
            written_path: std.array_list.Managed(u8).init(allocator),
            function_sources_reparsed: 0,
            is_checked_flag: role == FileRoleKind.Checked,
        };
    }

    ~init() {
        if (cp := _.counted_places) {
            let owned = move cp;
            drop(owned);
        }
        _.written_path.deinit();
        _.namespaces_with_two_tables.deinit();
        _.levels_of_literals_inside_built_ones.deinit();
        _.invalid_regexp_literals_left_out.deinit();
        _.simplified_expressions.deinit();
    }

    fn is_invalid_regexp_literal_left_out(literal: ExprId): bool {
        return binary_search_u32(_.invalid_regexp_literals_left_out.items, literal);
    }

    fn is_simplified(expression: ExprId): bool {
        return binary_search_u32(_.simplified_expressions.items, expression);
    }

    fn is_checked(): bool {
        return switch (_.role) {
            .Checked => true,
            .Inferred, .TypesOnly => false,
        };
    }

    fn span_at(position: u32): Span {
        return Span{
            file: _.file,
            start: position,
            end: position,
        };
    }
}

pub fn refuse_invalid_regexp_literals(
    file_ctx: auto,
    allocator: std.mem.Allocator,
) {
    if (!file_ctx.inputs.sources.is_program_source(file_ctx.file)) {
        return;
    }
    const decisions = file_ctx.decisions();
    let invalid = std.array_list.Managed(InvalidRegExpItem).init(allocator);
    defer invalid.deinit();

    const exprs = file_ctx.hir.exprs;
    let index: usize = 0;
    while (index < exprs.len) : (index += 1) {
        const expr = exprs[index];
        switch (expr.kind) {
            .Regex rx => {
                const literal: ExprId = u32(index);
                if (decisions.is_dead_expr(literal)) {
                    continue;
                }
                const raw_pat = file_ctx.queries.atom_bytes(rx.pattern);
                let printed = regexp_pattern_as_printed(allocator, raw_pat) catch continue;
                defer printed.deinit();
                const flags = file_ctx.queries.atom_bytes(rx.flags);
                if (sentence := file_ctx.describe_regexp_syntax_error(printed.items, flags)) {
                    invalid.append(InvalidRegExpItem{
                        literal: literal,
                        sentence: sentence,
                    }) catch {};
                }
            },
            else => {},
        }
    }
    if (invalid.items.len == 0) {
        return;
    }
    const left_out = file_ctx.find_regexp_literals_left_out();
    for (item of invalid.items) {
        if (binary_search_u32(left_out, item.literal)) {
            file_ctx.invalid_regexp_literals_left_out.append(item.literal) catch {};
        } else {
            const span = file_ctx.span_of_expr(item.literal);
            file_ctx.report_invalid_regexp(span, item.sentence);
        }
    }
}

pub fn lies_in_package(file_ctx: auto): bool {
    return file_ctx.is_in_node_modules(file_ctx.file_name());
}

pub fn is_in_dependency(file_ctx: auto): bool {
    return binary_search_u32(file_ctx.inputs.files_of_dependencies, file_ctx.file);
}

pub fn is_path_from_own_directory(file_ctx: auto, argument: ExprId): bool {
    return file_ctx.compiled.analysis.is_path_from_own_directory(argument);
}

pub fn find_resolved_form(file_ctx: auto, argument: ExprId): u32? {
    return file_ctx.compiled.analysis.find_resolved_form(argument);
}

pub fn intern_bytes(file_ctx: auto, bytes: []const u8): StringId {
    return file_ctx.fragment.strings.intern(bytes);
}

pub fn intern_atom(file_ctx: auto, atom: Atom): StringId {
    std.debug.assert(atom != ATOM_NONE);
    if (existing := file_ctx.task.atoms.get(atom)) {
        return existing;
    }
    let bytes = file_ctx.queries.atom_bytes(atom);
    if (std.mem.startsWith(u8, bytes, NAME_IN_GLOBAL_PREFIX)) {
        bytes = bytes[NAME_IN_GLOBAL_PREFIX.len..];
    }
    const id = file_ctx.fragment.strings.intern(bytes);
    file_ctx.task.atoms.put(atom, id) catch {};
    file_ctx.fragment.note_atom_first_met(atom);
    return id;
}

pub fn intern_binding_name(file_ctx: auto, binding: auto, written: Atom): StringId {
    if (short_name := file_ctx.short_binding_name(binding)) {
        return short_name;
    }
    return intern_written_name(file_ctx, written);
}

pub fn intern_written_name(file_ctx: auto, name: Atom): StringId {
    const bytes = file_ctx.queries.atom_bytes(name);
    let shown: []const u8 = bytes;
    if (ns_name := file_ctx.shown_name_of_namespace(bytes)) {
        shown = ns_name;
    } else {
        shown = file_ctx.written_name_of_local(bytes);
    }
    if (shown.len == bytes.len) {
        return intern_atom(file_ctx, name);
    }
    return intern_bytes(file_ctx, shown);
}

pub fn text_key(file_ctx: auto, text: StringId): PropertyKeyId {
    return file_ctx.fragment.property_keys.intern(PropertyKey.from_text(text));
}

pub fn atom_key(file_ctx: auto, atom: Atom): PropertyKeyId {
    if (existing := file_ctx.task.atom_keys.get(atom)) {
        return existing;
    }
    const text = intern_atom(file_ctx, atom);
    const key = text_key(file_ctx, text);
    file_ctx.task.atom_keys.put(atom, key) catch {};
    file_ctx.fragment.note_atom_first_met(atom);
    return key;
}

pub fn symbol_key(file_ctx: auto, symbol: WellKnownSymbol): PropertyKeyId {
    const key = PropertyKey.from_well_known_symbol(symbol);
    return file_ctx.fragment.property_keys.intern(key);
}

pub fn module_id(file_ctx: auto): ModuleId {
    return file_ctx.fragment.declare_module_file(file_ctx.file);
}

pub fn span_of_expr(file_ctx: auto, expr: ExprId): Span {
    return file_ctx.span_of_node_expr(file_ctx.file, expr);
}

pub fn finish_file_lowering(file_ctx: auto, module_frag: ModuleFragment): LoweredFileResult {
    file_ctx.fragment.is_checked = file_ctx.is_checked();
    file_ctx.task.layout_places = file_ctx.layouts.into_places();
    file_ctx.task.function_places = file_ctx.functions.into_places();
    const diag_count = file_ctx.diagnostics.len();
    const reparsed = file_ctx.function_sources_reparsed;
    * = file_ctx.fragment.finish(module_frag, file_ctx.task);
    return LoweredFileResult{
        diagnostics_count: diag_count,
        function_sources_reparsed: reparsed,
    };
}

pub fn abandon_file_lowering(file_ctx: auto) {
    file_ctx.task.layout_places = file_ctx.layouts.into_places();
    file_ctx.task.function_places = file_ctx.functions.into_places();
    file_ctx.fragment.abandon(file_ctx.task);
}
