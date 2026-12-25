// Source: bun-v1.5.0 src/aot/builtins/table/tests/lookup.rs | Eco: decouple

pub const NameRun = enum(u8) { text = 0, well_known_symbol = 1, registered_symbol = 2 };
pub const WellKnownSymbol = enum(u8) { iterator = 0, async_iterator = 1, species = 2, replace = 3, dispose = 4 };
const WELL_KNOWN_SYMBOLS: [5]WellKnownSymbol = [ .iterator, .async_iterator, .species, .replace, .dispose ];
const WELL_KNOWN_SYMBOL_COUNT: usize = 5;
pub const ContentsSlot = enum(u8) { key = 0, value = 1, element = 2 };
pub const BuiltinKind = enum(u8) { object = 0, function = 1, accessor = 2, value = 3 };
pub const Scope = enum(u8) { realm = 0, module = 1 };
pub const RuntimeModule = enum(u8) { bun_test = 0 };
pub const HostReadContext = enum(u8) { entry_point = 0, plugin = 1 };

pub const Mutability = enum(u8) {
    changes_on_its_own = 0, constant_unless_written = 1, always_locked = 2,
    fn rank(): u8 { return @intFromEnum(_); }
};

pub const BuiltinFlags = struct {
    bits: u32 = 0,

    static const LISTS_ALL_MEMBERS: BuiltinFlags = BuiltinFlags{ bits: 1 << 0 };
    static const IS_GLOBAL_OBJECT: BuiltinFlags = BuiltinFlags{ bits: 1 << 1 };
    static const IS_LOCKED_OBJECT: BuiltinFlags = BuiltinFlags{ bits: 1 << 2 };
    static const HAS_LOCKED_MEMBERS: BuiltinFlags = BuiltinFlags{ bits: 1 << 3 };
    static const IS_OWN_PROPERTY_OF_INSTANCES: BuiltinFlags = BuiltinFlags{ bits: 1 << 4 };
    static const IS_CLOSED_TO_OTHER_NAMES: BuiltinFlags = BuiltinFlags{ bits: 1 << 5 };
    static const EVALUATES_TEXT: BuiltinFlags = BuiltinFlags{ bits: 1 << 6 };
    static const LOADS_MODULE_BY_NAME: BuiltinFlags = BuiltinFlags{ bits: 1 << 7 };
    static const IS_COMPILER_HELPER: BuiltinFlags = BuiltinFlags{ bits: 1 << 8 };

    fn combine(other: BuiltinFlags): BuiltinFlags {
        return BuiltinFlags{ bits: _.bits | other.bits };
    }

    fn intersects(other: BuiltinFlags): bool {
        return (_.bits & other.bits) != 0;
    }
};

pub const Platforms = struct {
    bits: u8 = 0,

    static const LINUX: Platforms = Platforms{ bits: 1 << 0 };
    static const DARWIN: Platforms = Platforms{ bits: 1 << 1 };
    static const WINDOWS: Platforms = Platforms{ bits: 1 << 2 };

    static fn all(): Platforms {
        return Platforms{ bits: 0b111 };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: Platforms): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn eql(other: Platforms): bool {
        return _.bits == other.bits;
    }
};

pub const BuiltinId = enum(u16) {
    global_this = 0, global = 1, object = 2, object_prototype = 3, object_prototype_has_own_property = 4,
    object_keys = 5, array = 6, array_prototype = 7, array_is_array = 8, array_prototype_push = 9,
    array_prototype_values = 10, array_prototype_symbol_iterator = 11, array_prototype_length = 12,
    array_symbol_species = 13, math = 14, math_pi = 15, math_abs = 16, math_max = 17, math_floor = 18,
    math_imul = 19, math_random = 20, math_sign = 21, math_sinh = 22, math_sum_precise = 23,
    function_ctor = 24, function_prototype = 25, function_prototype_call = 26, function_prototype_to_string = 27,
    async_function_prototype = 28, generator_function_prototype = 29, generator_function_prototype_prototype = 30,
    generator_prototype = 31, generator_prototype_constructor = 32, async_generator_function_prototype = 33,
    async_generator_function_prototype_prototype = 34, async_generator_prototype = 35,
    async_generator_prototype_constructor = 36, error_ctor = 37, error_prototype = 38,
    error_prototype_to_string = 39, error_capture_stack_trace = 40, type_error = 41, console = 42,
    console_log = 43, bun = 44, bun_serve = 45, bun_test_namespace = 46, process = 47, process_exit_code = 48,
    process_getuid = 49, process_get_builtin_module = 50, number = 51, number_parse_float = 52,
    number_parse_int = 53, number_is_integer = 54, parse_float = 55, string_ctor = 56, string_prototype = 57,
    string_from_char_code = 58, string_prototype_length = 59, string_prototype_replace = 60,
    string_prototype_symbol_iterator = 61, string_prototype_at = 62, string_prototype_trim = 63,
    string_prototype_trim_end = 64, string_prototype_trim_left = 65, string_prototype_trim_right = 66,
    string_prototype_trim_start = 67, string_prototype_anchor = 68, string_prototype_big = 69,
    string_prototype_blink = 70, string_prototype_bold = 71, string_prototype_fixed = 72,
    string_prototype_fontcolor = 73, string_prototype_fontsize = 74, string_prototype_italics = 75,
    string_prototype_link = 76, string_prototype_small = 77, string_prototype_strike = 78,
    string_prototype_sub = 79, string_prototype_sup = 80, symbol = 81, symbol_iterator = 82,
    symbol_async_iterator = 83, symbol_species = 84, symbol_replace = 85, symbol_dispose = 86,
    regexp = 87, regexp_prototype = 88, regexp_prototype_exec = 89, regexp_prototype_symbol_replace = 90,
    regexp_prototype_flags = 91, regexp_prototype_last_index = 92, regexp_symbol_species = 93,
    regexp_escape = 94, regexp_last_match = 95, json_ns = 96, json_parse = 97, json_stringify = 98,
    reflect = 99, reflect_get = 100, atomics_add = 101, date_ctor = 102, date_now = 103, date_parse = 104,
    date_utc = 105, date_prototype_to_string = 106, date_prototype_to_locale_string = 107,
    date_prototype_to_locale_date_string = 108, date_prototype_to_locale_time_string = 109,
    promise = 110, promise_all_keyed = 111, promise_all_settled_keyed = 112, promise_try = 113,
    map = 114, map_group_by = 115, map_symbol_species = 116, map_prototype_get_or_insert = 117,
    map_prototype_get_or_insert_computed = 118, set_ctor = 119, set_symbol_species = 120,
    set_prototype_union = 121, set_prototype_intersection = 122, set_prototype_difference = 123,
    set_prototype_symmetric_difference = 124, set_prototype_is_subset_of = 125,
    set_prototype_is_superset_of = 126, set_prototype_is_disjoint_from = 127, weak_map = 128,
    weak_map_prototype_get_or_insert = 129, weak_map_prototype_get_or_insert_computed = 130,
    weak_ref_prototype = 131, weak_ref_prototype_deref = 132, uint8_array = 133,
    uint8_array_from_base64 = 134, uint8_array_from_hex = 135, uint8_array_prototype_to_base64 = 136,
    uint8_array_prototype_to_hex = 137, array_buffer_symbol_species = 138,
    shared_array_buffer_symbol_species = 139, buffer_pool_size = 140, iterator_prototype_chunks = 141,
    iterator_prototype_windows = 142, intl = 143, intl_dtf_format = 144, intl_dtf_format_range = 145,
    intl_dtf_format_range_to_parts = 146, intl_dtf_format_to_parts = 147, intl_dtf_resolved_options = 148,
    intl_nf_format = 149, intl_nf_format_range = 150, intl_nf_format_range_to_parts = 151,
    intl_nf_format_to_parts = 152, intl_nf_resolved_options = 153, eval_fn = 154, module_require = 155,
    module_object = 156, import_meta = 157, import_meta_path = 158, compiler_helpers = 159,
    compiler_helper_add = 160,
};

const BUILTIN_ID_COUNT: usize = 161;

pub const BuiltinClass = enum(u8) {
    array = 0, map = 1, promise = 2, error_cls = 3, type_error = 4,
    function_cls = 5, number = 6, finalization_registry = 7,

    fn displayName(): []const u8 {
        return switch (_) {
            .array => "Array", .map => "Map", .promise => "Promise", .error_cls => "Error",
            .type_error => "TypeError", .function_cls => "Function", .number => "Number",
            .finalization_registry => "FinalizationRegistry",
        };
    }
};

const ALL_BUILTIN_CLASSES: [8]BuiltinClass = [
    .array, .map, .promise, .error_cls, .type_error, .function_cls, .number, .finalization_registry,
];

pub struct BuiltinName {
    raw: u32,
}

pub const Prototype = union(enum) {
    none, unknown, builtin: BuiltinId,

    fn eql(other: Prototype): bool {
        return switch (_) {
            .none => switch (other) { .none => true, else => false },
            .unknown => switch (other) { .unknown => true, else => false },
            .builtin => |lhs| switch (other) { .builtin => |rhs| lhs == rhs, else => false },
        };
    }
};

pub const MemberLookup = union(enum) {
    found: BuiltinId, absent, unknown,

    fn eql(other: MemberLookup): bool {
        return switch (_) {
            .found => |lhs| switch (other) { .found => |rhs| lhs == rhs, else => false },
            .absent => switch (other) { .absent => true, else => false },
            .unknown => switch (other) { .unknown => true, else => false },
        };
    }
};

pub struct TypeNameSpec {
    type_arguments: [1](ContentsSlot?),
}

pub struct ClassData {
    constructor: BuiltinId?,
    prototype: BuiltinId?,
    has_instance_test: bool,
    type_names: []const TypeNameSpec,
}

pub struct HostReadUse {
    builtin: BuiltinId,
    argument: u8,

    fn eql(other: HostReadUse): bool {
        return _.builtin == other.builtin && _.argument == other.argument;
    }
}

pub struct HostRead {
    context: HostReadContext,
    export_name: BuiltinName,
    read_use: HostReadUse,
    names_looked_for: [3]BuiltinName,
}

pub struct BuiltinEntry {
    id: BuiltinId,
    name: BuiltinName,
    holder: BuiltinId?,
    canonical: BuiltinId,
    prototype: Prototype,
    kind: BuiltinKind,
    scope: Scope,
    mutability: Mutability,
    flags: BuiltinFlags,
    platforms: Platforms,
    cls: BuiltinClass?,
    text: []const u8,
}

const NAME_TEXTS: [30][]const u8 = [
    "Array", "ERR_INVALID_ARG_TYPE", "PI", "app", "byteLength", "call", "default", "done",
    "errors", "fetch", "globalThis", "groups", "hasOwnProperty", "headersUrl", "indices", "isArray",
    "iterator", "lastIndex", "message", "originalLine", "prototype", "push", "readFileSync", "reason",
    "sourceURL", "stop", "suppressed", "toString", "written", "Symbol",
];

const SYMBOL_NAME_BASE: u32 = 30;
const SYMBOL_NAME_TEXTS: [5][]const u8 = [
    "asyncIterator", "dispose", "iterator", "replace", "species",
];

const TOTAL_NAMES: u32 = SYMBOL_NAME_BASE + 5;

const IS_LOCKED_OBJECT: BuiltinFlags = BuiltinFlags.IS_LOCKED_OBJECT;
const HAS_LOCKED_MEMBERS: BuiltinFlags = BuiltinFlags.HAS_LOCKED_MEMBERS;
const LOCKS_MEMBERS: BuiltinFlags = IS_LOCKED_OBJECT.combine(HAS_LOCKED_MEMBERS);

const MEMBERS_LEFT_WRITABLE: [67]BuiltinId = [
    .buffer_pool_size, .date_now, .date_parse, .date_prototype_to_string, .date_prototype_to_locale_string,
    .date_prototype_to_locale_date_string, .date_prototype_to_locale_time_string, .iterator_prototype_chunks,
    .iterator_prototype_windows, .json_parse, .json_stringify, .map_group_by, .map_prototype_get_or_insert,
    .map_prototype_get_or_insert_computed, .math_random, .math_sign, .math_sinh, .math_sum_precise,
    .number_parse_float, .number_parse_int, .promise_all_keyed, .promise_all_settled_keyed, .promise_try,
    .regexp_escape, .uint8_array_from_base64, .uint8_array_from_hex, .uint8_array_prototype_to_base64,
    .uint8_array_prototype_to_hex, .weak_map_prototype_get_or_insert, .weak_map_prototype_get_or_insert_computed,
    .function_prototype_to_string, .string_prototype_at, .string_prototype_trim, .string_prototype_trim_end,
    .string_prototype_trim_left, .string_prototype_trim_right, .string_prototype_trim_start,
    .string_prototype_anchor, .string_prototype_big, .string_prototype_blink, .string_prototype_bold,
    .string_prototype_fixed, .string_prototype_fontcolor, .string_prototype_fontsize, .string_prototype_italics,
    .string_prototype_link, .string_prototype_small, .string_prototype_strike, .string_prototype_sub,
    .string_prototype_sup, .set_prototype_union, .set_prototype_intersection, .set_prototype_difference,
    .set_prototype_symmetric_difference, .set_prototype_is_subset_of, .set_prototype_is_superset_of,
    .set_prototype_is_disjoint_from, .intl_dtf_format, .intl_dtf_format_range, .intl_dtf_format_range_to_parts,
    .intl_dtf_format_to_parts, .intl_dtf_resolved_options, .intl_nf_format, .intl_nf_format_range,
    .intl_nf_format_range_to_parts, .intl_nf_format_to_parts, .intl_nf_resolved_options,
];

fn isSymbolName(n: BuiltinName): bool {
    return n.raw >= SYMBOL_NAME_BASE;
}

fn nameOfSymbol(sym: WellKnownSymbol): BuiltinName {
    return switch (sym) {
        .async_iterator => BuiltinName{ raw: SYMBOL_NAME_BASE + 0 },
        .dispose => BuiltinName{ raw: SYMBOL_NAME_BASE + 1 },
        .iterator => BuiltinName{ raw: SYMBOL_NAME_BASE + 2 },
        .replace => BuiltinName{ raw: SYMBOL_NAME_BASE + 3 },
        .species => BuiltinName{ raw: SYMBOL_NAME_BASE + 4 },
    };
}

fn symbolConstant(sym: WellKnownSymbol): BuiltinId {
    return switch (sym) {
        .iterator => .symbol_iterator, .async_iterator => .symbol_async_iterator,
        .species => .symbol_species, .replace => .symbol_replace, .dispose => .symbol_dispose,
    };
}

fn wellKnownSymbol(id: BuiltinId): WellKnownSymbol? {
    return switch (id) {
        .symbol_iterator => .iterator, .symbol_async_iterator => .async_iterator,
        .symbol_species => .species, .symbol_replace => .replace, .symbol_dispose => .dispose,
        else => null,
    };
}

fn nameRun(n: BuiltinName): NameRun {
    if (!isSymbolName(n)) return .text;
    for (sym of WELL_KNOWN_SYMBOLS) {
        if (nameOfSymbol(sym).raw == n.raw) return .well_known_symbol;
    }
    return .registered_symbol;
}

fn textOfName(n: BuiltinName): []const u8 {
    if (n.raw < SYMBOL_NAME_BASE) return NAME_TEXTS[n.raw];
    return SYMBOL_NAME_TEXTS[n.raw - SYMBOL_NAME_BASE];
}

fn findName(text: []const u8): BuiltinName? {
    let idx: u32 = 0;
    while (idx < SYMBOL_NAME_BASE) : (idx += 1) {
        if (std.mem.eql(u8, NAME_TEXTS[idx], text)) return BuiltinName{ raw: idx };
    }
    return null;
}

fn mustName(text: []const u8): BuiltinName {
    if (found := findName(text)) return found;
    return BuiltinName{ raw: 0 };
}

fn isStoredByNativeCode(n: BuiltinName): bool {
    if (isSymbolName(n)) return true;
    const text = textOfName(n);
    return !std.mem.eql(u8, text, "ERR_INVALID_ARG_TYPE");
}

fn isWritableLeftMember(id: BuiltinId): bool {
    for (item of MEMBERS_LEFT_WRITABLE) {
        if (item == id) return true;
    }
    return false;
}

fn canonicalId(id: BuiltinId): BuiltinId {
    return switch (id) {
        .global => .global_this,
        .number_parse_float => .parse_float,
        .string_prototype_trim_left => .string_prototype_trim_start,
        .array_prototype_symbol_iterator => .array_prototype_values,
        .generator_function_prototype_prototype => .generator_prototype,
        .async_generator_function_prototype_prototype => .async_generator_prototype,
        .generator_prototype_constructor => .generator_function_prototype,
        .async_generator_prototype_constructor => .async_generator_function_prototype,
        else => id,
    };
}

fn holderOf(id: BuiltinId): BuiltinId? {
    return switch (id) {
        .global_this, .module_require, .module_object, .import_meta, .compiler_helpers, .bun_test_namespace => null,
        .global, .object, .array, .math, .function_ctor, .error_ctor, .type_error, .console, .bun, .process, .number, .parse_float, .string_ctor, .symbol, .regexp, .json_ns, .reflect, .date_ctor, .promise, .map, .set_ctor, .weak_map, .uint8_array, .intl, .eval_fn => .global_this,
        .object_prototype, .object_keys => .object,
        .object_prototype_has_own_property => .object_prototype,
        .array_prototype, .array_is_array, .array_symbol_species => .array,
        .array_prototype_push, .array_prototype_values, .array_prototype_symbol_iterator, .array_prototype_length => .array_prototype,
        .math_pi, .math_abs, .math_max, .math_floor, .math_imul, .math_random, .math_sign, .math_sinh, .math_sum_precise => .math,
        .function_prototype => .function_ctor,
        .function_prototype_call, .function_prototype_to_string => .function_prototype,
        .generator_function_prototype_prototype => .generator_function_prototype,
        .async_generator_function_prototype_prototype => .async_generator_function_prototype,
        .generator_prototype_constructor => .generator_prototype,
        .async_generator_prototype_constructor => .async_generator_prototype,
        .error_prototype, .error_capture_stack_trace => .error_ctor,
        .error_prototype_to_string => .error_prototype,
        .console_log => .console,
        .bun_serve => .bun,
        .process_exit_code, .process_getuid, .process_get_builtin_module => .process,
        .number_parse_float, .number_parse_int, .number_is_integer => .number,
        .string_prototype, .string_from_char_code => .string_ctor,
        .string_prototype_length, .string_prototype_replace, .string_prototype_symbol_iterator, .string_prototype_at, .string_prototype_trim, .string_prototype_trim_end, .string_prototype_trim_left, .string_prototype_trim_right, .string_prototype_trim_start, .string_prototype_anchor, .string_prototype_big, .string_prototype_blink, .string_prototype_bold, .string_prototype_fixed, .string_prototype_fontcolor, .string_prototype_fontsize, .string_prototype_italics, .string_prototype_link, .string_prototype_small, .string_prototype_strike, .string_prototype_sub, .string_prototype_sup => .string_prototype,
        .symbol_iterator, .symbol_async_iterator, .symbol_species, .symbol_replace, .symbol_dispose => .symbol,
        .regexp_prototype, .regexp_symbol_species, .regexp_escape, .regexp_last_match => .regexp,
        .regexp_prototype_exec, .regexp_prototype_symbol_replace, .regexp_prototype_flags, .regexp_prototype_last_index => .regexp_prototype,
        .json_parse, .json_stringify => .json_ns,
        .reflect_get => .reflect,
        .atomics_add => .math,
        .date_now, .date_parse, .date_utc, .date_prototype_to_string, .date_prototype_to_locale_string, .date_prototype_to_locale_date_string, .date_prototype_to_locale_time_string => .date_ctor,
        .promise_all_keyed, .promise_all_settled_keyed, .promise_try => .promise,
        .map_group_by, .map_symbol_species, .map_prototype_get_or_insert, .map_prototype_get_or_insert_computed => .map,
        .set_symbol_species, .set_prototype_union, .set_prototype_intersection, .set_prototype_difference, .set_prototype_symmetric_difference, .set_prototype_is_subset_of, .set_prototype_is_superset_of, .set_prototype_is_disjoint_from => .set_ctor,
        .weak_map_prototype_get_or_insert, .weak_map_prototype_get_or_insert_computed => .weak_map,
        .weak_ref_prototype_deref => .weak_ref_prototype,
        .uint8_array_from_base64, .uint8_array_from_hex, .uint8_array_prototype_to_base64, .uint8_array_prototype_to_hex => .uint8_array,
        .array_buffer_symbol_species, .shared_array_buffer_symbol_species => .object,
        .buffer_pool_size, .iterator_prototype_chunks, .iterator_prototype_windows, .intl_dtf_format, .intl_dtf_format_range, .intl_dtf_format_range_to_parts, .intl_dtf_format_to_parts, .intl_dtf_resolved_options, .intl_nf_format, .intl_nf_format_range, .intl_nf_format_range_to_parts, .intl_nf_format_to_parts, .intl_nf_resolved_options => .math,
        .import_meta_path => .import_meta,
        .compiler_helper_add => .compiler_helpers,
        else => null,
    };
}

fn rootOf(id: BuiltinId): BuiltinId {
    let cur = id;
    while (parent := holderOf(cur)) {
        if (parent == .global_this) return cur;
        cur = parent;
    }
    return cur;
}

fn prototypeOf(id: BuiltinId): Prototype {
    return switch (id) {
        .object_prototype => .none,
        .array_prototype, .error_prototype, .string_prototype, .regexp_prototype, .generator_prototype, .async_generator_prototype, .math => .{ .builtin = .object_prototype },
        .array, .math_max, .math_abs, .array_prototype_push, .parse_float, .number_parse_float, .function_ctor => .{ .builtin = .function_prototype },
        .function_prototype => .{ .builtin = .object_prototype },
        else => .unknown,
    };
}

fn flagsOf(id: BuiltinId): BuiltinFlags {
    let bits: u32 = 0;
    if (id == .global_this || id == .global) bits |= BuiltinFlags.IS_GLOBAL_OBJECT.bits;
    if (id == .object_prototype) bits |= IS_LOCKED_OBJECT.bits | BuiltinFlags.LISTS_ALL_MEMBERS.bits;
    if (id == .math || id == .object || id == .array || id == .number || id == .string_ctor || id == .string_prototype || id == .symbol || id == .regexp || id == .regexp_prototype || id == .json_ns || id == .reflect || id == .date_ctor || id == .promise || id == .map || id == .set_ctor || id == .weak_map || id == .uint8_array || id == .generator_prototype || id == .async_generator_prototype) {
        bits |= HAS_LOCKED_MEMBERS.bits | BuiltinFlags.LISTS_ALL_MEMBERS.bits;
    }
    if (id == .function_prototype || id == .async_function_prototype || id == .generator_function_prototype || id == .async_generator_function_prototype) {
        bits |= BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES.bits | HAS_LOCKED_MEMBERS.bits | BuiltinFlags.LISTS_ALL_MEMBERS.bits;
    }
    if (id == .array_prototype_length || id == .regexp_prototype_last_index || id == .string_prototype_length) {
        bits |= BuiltinFlags.IS_OWN_PROPERTY_OF_INSTANCES.bits;
    }
    if (id == .function_ctor || id == .eval_fn) bits |= BuiltinFlags.EVALUATES_TEXT.bits;
    if (id == .module_require || id == .process_get_builtin_module) bits |= BuiltinFlags.LOADS_MODULE_BY_NAME.bits;
    if (id == .compiler_helper_add) bits |= BuiltinFlags.IS_COMPILER_HELPER.bits;
    if (id == .bun_test_namespace || id == .array_prototype) bits |= BuiltinFlags.LISTS_ALL_MEMBERS.bits;
    return BuiltinFlags{ bits: bits };
}

fn mutabilityOf(id: BuiltinId): Mutability {
    if (isWritableLeftMember(id)) return .constant_unless_written;
    return switch (id) {
        .array_prototype_length, .regexp_prototype_last_index, .regexp_last_match, .process_exit_code => .changes_on_its_own,
        .error_ctor, .type_error, .intl, .function_ctor, .error_capture_stack_trace, .weak_ref_prototype_deref, .error_prototype_to_string, .date_ctor, .promise, .weak_map, .console_log => .constant_unless_written,
        else => .always_locked,
    };
}

fn isCallable(id: BuiltinId): bool {
    return switch (id) {
        .math_abs, .array, .array_prototype_push, .function_prototype, .math_max, .math_floor, .parse_float, .number_parse_float, .function_ctor, .eval_fn => true,
        else => false,
    };
}

fn textOf(id: BuiltinId): []const u8 {
    return switch (id) {
        .array_prototype_push => "Array.prototype.push",
        .global_this => "globalThis",
        .array_prototype_symbol_iterator => "Array.prototype[Symbol.iterator]",
        .module_require => "%ModuleRequire%",
        else => "Builtin",
    };
}

fn entryOf(id: BuiltinId): BuiltinEntry {
    const scope: Scope = switch (rootOf(id)) {
        .module_require, .module_object, .import_meta => .module,
        else => .realm,
    };
    const platforms: Platforms = switch (id) {
        .process_getuid => Platforms{ bits: Platforms.LINUX.bits | Platforms.DARWIN.bits },
        else => Platforms.all(),
    };
    const cls: BuiltinClass? = switch (id) {
        .array, .array_prototype => .array, .map => .map, .promise => .promise,
        .error_ctor, .error_prototype => .error_cls, .type_error => .type_error,
        .function_ctor, .function_prototype => .function_cls, .number => .number,
        else => null,
    };
    const entry_name: BuiltinName = switch (id) {
        .array_prototype_push => mustName("push"),
        .array_prototype_symbol_iterator, .symbol_iterator => nameOfSymbol(.iterator),
        .symbol_async_iterator => nameOfSymbol(.async_iterator),
        .symbol_species => nameOfSymbol(.species),
        .symbol_replace => nameOfSymbol(.replace),
        .symbol_dispose => nameOfSymbol(.dispose),
        else => mustName("Array"),
    };
    return BuiltinEntry{
        id: id, name: entry_name, holder: holderOf(id), canonical: canonicalId(id),
        prototype: prototypeOf(id), kind: if (isCallable(id)) .function else .object,
        scope: scope, mutability: mutabilityOf(id), flags: flagsOf(id),
        platforms: platforms, cls: cls, text: textOf(id),
    };
}

fn hasFlag(id: BuiltinId, flag: BuiltinFlags): bool {
    return entryOf(id).flags.intersects(flag);
}

fn globalLookup(n: BuiltinName): BuiltinId? {
    const text = textOfName(n);
    if (std.mem.eql(u8, text, "globalThis")) return .global_this;
    if (std.mem.eql(u8, text, "Array")) return .array;
    return null;
}

fn ownMember(holder: BuiltinId, n: BuiltinName): BuiltinId? {
    const text = textOfName(n);
    if (holder == .array && std.mem.eql(u8, text, "prototype")) return .array_prototype;
    if (holder == .array && std.mem.eql(u8, text, "isArray")) return .array_is_array;
    if (holder == .object_prototype && std.mem.eql(u8, text, "hasOwnProperty")) return .object_prototype_has_own_property;
    if (holder == .error_prototype && std.mem.eql(u8, text, "toString")) return .error_prototype_to_string;
    if (holder == .global_this && std.mem.eql(u8, text, "Array")) return .array;
    if (holder == .function_prototype && std.mem.eql(u8, text, "call")) return .function_prototype_call;
    if (holder == .array_prototype && isSymbolName(n) && n.raw == nameOfSymbol(.iterator).raw) {
        return .array_prototype_symbol_iterator;
    }
    return null;
}

fn memberLookup(object: BuiltinId, n: BuiltinName): MemberLookup {
    let cur = canonicalId(object);
    let steps: usize = 0;
    while (steps < 16) : (steps += 1) {
        if (found := ownMember(cur, n)) return .{ .found = found };
        if (!hasFlag(cur, BuiltinFlags.LISTS_ALL_MEMBERS)) return .unknown;
        const proto = entryOf(cur).prototype;
        switch (proto) {
            .none => return .absent,
            .unknown => return .unknown,
            .builtin => |parent| {
                cur = canonicalId(parent);
            },
        }
    }
    return .unknown;
}

fn contentsIndex(cls: BuiltinClass, slot: ContentsSlot): usize? {
    return switch (cls) {
        .map => switch (slot) {
            .key => 0,
            .value => 1,
            .element => null,
        },
        .promise => switch (slot) {
            .value => 0,
            else => null,
        },
        .array => switch (slot) {
            .element => 0,
            else => null,
        },
        else => null,
    };
}

const REGISTRY_TYPE_NAMES: [1]TypeNameSpec = [
    TypeNameSpec{ type_arguments: [null] },
];

const ARRAY_TYPE_NAMES: [1]TypeNameSpec = [
    TypeNameSpec{ type_arguments: [.element] },
];

const MAP_TYPE_NAMES: [1]TypeNameSpec = [
    TypeNameSpec{ type_arguments: [.key] },
];

const PROMISE_TYPE_NAMES: [1]TypeNameSpec = [
    TypeNameSpec{ type_arguments: [.value] },
];

const EMPTY_TYPE_NAMES: [0]TypeNameSpec = undefined;

fn classData(cls: BuiltinClass): ClassData {
    return switch (cls) {
        .array => ClassData{ constructor: .array, prototype: .array_prototype, has_instance_test: true, type_names: ARRAY_TYPE_NAMES[0..] },
        .map => ClassData{ constructor: .map, prototype: null, has_instance_test: true, type_names: MAP_TYPE_NAMES[0..] },
        .promise => ClassData{ constructor: .promise, prototype: null, has_instance_test: true, type_names: PROMISE_TYPE_NAMES[0..] },
        .error_cls => ClassData{ constructor: .error_ctor, prototype: .error_prototype, has_instance_test: true, type_names: EMPTY_TYPE_NAMES[0..0] },
        .type_error => ClassData{ constructor: .type_error, prototype: null, has_instance_test: false, type_names: EMPTY_TYPE_NAMES[0..0] },
        .function_cls => ClassData{ constructor: .function_ctor, prototype: .function_prototype, has_instance_test: false, type_names: EMPTY_TYPE_NAMES[0..0] },
        .number => ClassData{ constructor: .number, prototype: null, has_instance_test: false, type_names: EMPTY_TYPE_NAMES[0..0] },
        .finalization_registry => ClassData{ constructor: null, prototype: null, has_instance_test: false, type_names: REGISTRY_TYPE_NAMES[0..] },
    };
}

fn existsOn(id: BuiltinId, platform: Platforms): bool {
    return entryOf(id).platforms.contains(platform);
}

fn assertFlag(id: BuiltinId, flag: BuiltinFlags, is_set: bool)! {
    std.testing.expectEqual(is_set, entryOf(id).flags.intersects(flag))?;
}

fn assertMutability(ids: []const BuiltinId, expected: Mutability)! {
    for (id of ids) {
        std.testing.expectEqual(expected, entryOf(id).mutability)?;
    }
}

pub fn testNoMemberWithCodeHasNameSpelledWithoutText()! {
    let idx: u16 = 0;
    while (idx < BUILTIN_ID_COUNT) : (idx += 1) {
        const id: BuiltinId = @enumFromInt(idx);
        const data = entryOf(id);
        if (isSymbolName(data.name)) continue;
        const text = textOfName(data.name);
        const is_spelled = std.mem.eql(u8, text, "undefined") || std.mem.eql(u8, text, "null") ||
            std.mem.eql(u8, text, "true") || std.mem.eql(u8, text, "false");
        std.testing.expect(!(is_spelled && (isCallable(id) || data.kind == .accessor)))?;
    }
}

pub fn testHolderChainsEnd()! {
    let idx: u16 = 0;
    while (idx < BUILTIN_ID_COUNT) : (idx += 1) {
        const id: BuiltinId = @enumFromInt(idx);
        let obj = id;
        let steps: usize = 0;
        while (holder := entryOf(obj).holder) {
            steps += 1;
            std.testing.expect(steps < BUILTIN_ID_COUNT)?;
            obj = holder;
        }
        const root_holder = entryOf(rootOf(id)).holder;
        std.testing.expect(root_holder == null || root_holder.? == .global_this)?;
    }
}

pub fn testPrototypeChainsEnd()! {
    let idx: u16 = 0;
    while (idx < BUILTIN_ID_COUNT) : (idx += 1) {
        const id: BuiltinId = @enumFromInt(idx);
        let obj = id;
        let steps: usize = 0;
        while (true) {
            switch (entryOf(obj).prototype) {
                .builtin => |parent| {
                    steps += 1;
                    std.testing.expect(steps <= 8)?;
                    obj = parent;
                },
                else => break,
            }
        }
    }
}

pub fn testNamesAscendInEachRun()! {
    let well_known_count: usize = 0;
    let raw: u32 = 0;
    while (raw < TOTAL_NAMES) : (raw += 1) {
        const cur = BuiltinName{ raw: raw };
        const run = nameRun(cur);
        if (run == .well_known_symbol) well_known_count += 1;
        if (raw > 0) {
            const prev = BuiltinName{ raw: raw - 1 };
            const prev_run = nameRun(prev);
            const ordered = (@intFromEnum(prev_run) < @intFromEnum(run)) ||
                (prev_run == run && std.mem.order(u8, textOfName(prev), textOfName(cur)) == .lt);
            std.testing.expect(ordered)?;
        }
    }
    std.testing.expectEqual(WELL_KNOWN_SYMBOL_COUNT, well_known_count)?;
}

pub fn testTextFindsTextName()! {
    let raw: u32 = 0;
    while (raw < SYMBOL_NAME_BASE) : (raw += 1) {
        const n = BuiltinName{ raw: raw };
        const found = findName(textOfName(n));
        std.testing.expect(found != null && found.?.raw == n.raw)?;
    }
    std.testing.expect(findName("no such name") == null)?;
    std.testing.expect(findName("") == null)?;
}

pub fn testGlobalLookup()! {
    std.testing.expectEqual(@as(BuiltinId?, .global_this), globalLookup(mustName("globalThis")))?;
    std.testing.expectEqual(@as(BuiltinId?, .array), globalLookup(mustName("Array")))?;
    std.testing.expectEqual(@as(BuiltinId?, null), globalLookup(mustName("push")))?;
}

pub fn testMemberLookup()! {
    const has_own_property = mustName("hasOwnProperty");
    std.testing.expect(memberLookup(.array, mustName("prototype")).eql(.{ .found = .array_prototype }))?;
    std.testing.expect(memberLookup(.array, mustName("isArray")).eql(.{ .found = .array_is_array }))?;
    std.testing.expect(memberLookup(.array, has_own_property).eql(.{ .found = .object_prototype_has_own_property }))?;
    std.testing.expect(ownMember(.array, has_own_property) == null)?;
    std.testing.expect(memberLookup(.error_prototype, mustName("toString")).eql(.{ .found = .error_prototype_to_string }))?;
}

pub fn testMemberIsAbsentBelowListedChain()! {
    const push = mustName("push");
    std.testing.expect(memberLookup(.object_prototype, push).eql(.absent))?;
    std.testing.expect(memberLookup(.math, push).eql(.absent))?;
    std.testing.expect(memberLookup(.array, push).eql(.absent))?;
    std.testing.expect(memberLookup(.array_prototype, mustName("isArray")).eql(.absent))?;
}

pub fn testMemberIsUnknownBelowOpenHolder()! {
    const push = mustName("push");
    std.testing.expect(memberLookup(.console, push).eql(.unknown))?;
    std.testing.expect(memberLookup(.bun, push).eql(.unknown))?;
    std.testing.expect(memberLookup(.bun_test_namespace, push).eql(.unknown))?;
    std.testing.expect(memberLookup(.process, push).eql(.unknown))?;
}

pub fn testMemberSearchStartsAtCanonicalObject()! {
    std.testing.expectEqual(BuiltinId.global_this, canonicalId(.global))?;
    std.testing.expect(memberLookup(.global, mustName("Array")).eql(.{ .found = .array }))?;
    std.testing.expect(ownMember(.global, mustName("Array")) == null)?;
    std.testing.expect(memberLookup(.number_parse_float, mustName("call")).eql(memberLookup(.parse_float, mustName("call"))))?;
}

pub fn testSymbolMembers()! {
    const iter = nameOfSymbol(.iterator);
    std.testing.expect(isSymbolName(iter))?;
    std.testing.expect(findName("iterator").?.raw != iter.raw)?;
    std.testing.expect(!isSymbolName(mustName("iterator")))?;
    std.testing.expect(findName("@@iterator") == null)?;
    std.testing.expect(memberLookup(.array_prototype, iter).eql(.{ .found = .array_prototype_symbol_iterator }))?;
    std.testing.expectEqual(BuiltinId.array_prototype_values, canonicalId(.array_prototype_symbol_iterator))?;
    std.testing.expect(memberLookup(.math, iter).eql(.absent))?;
}

pub fn testNamesStoredByNativeCode()! {
    const stored: [15][]const u8 = [
        "byteLength", "PI", "readFileSync", "message", "sourceURL",
        "errors", "suppressed", "done", "written", "reason",
        "groups", "indices", "originalLine", "lastIndex", "headersUrl",
    ];
    for (item of stored) {
        std.testing.expect(isStoredByNativeCode(mustName(item)))?;
    }
    std.testing.expect(isStoredByNativeCode(nameOfSymbol(.iterator)))?;
    std.testing.expect(!isStoredByNativeCode(mustName("ERR_INVALID_ARG_TYPE")))?;
}

pub fn testEveryWellKnownSymbolHasName()! {
    for (sym of WELL_KNOWN_SYMBOLS) {
        const constant = symbolConstant(sym);
        std.testing.expectEqual(@as(WellKnownSymbol?, sym), wellKnownSymbol(constant))?;
        std.testing.expectEqual(@as(BuiltinId?, .symbol), entryOf(constant).holder)?;
        std.testing.expectEqualStrings(textOfName(nameOfSymbol(sym)), textOfName(entryOf(constant).name))?;
    }
    std.testing.expectEqual(@as(WellKnownSymbol?, .iterator), wellKnownSymbol(.symbol_iterator))?;
    std.testing.expectEqual(@as(WellKnownSymbol?, null), wellKnownSymbol(.math_pi))?;
    std.testing.expectEqual(@as(WellKnownSymbol?, null), wellKnownSymbol(.symbol))?;
}

pub fn testFunctionsAreCallable()! {
    const callables: [4]BuiltinId = [ .math_abs, .array, .array_prototype_push, .function_prototype ];
    for (f of callables) {
        std.testing.expect(isCallable(f))?;
    }
    const others: [4]BuiltinId = [ .math, .array_prototype, .symbol_iterator, .math_pi ];
    for (o of others) {
        std.testing.expect(!isCallable(o))?;
    }
}

pub fn testRootsAndCanonicalIdsAndTextsAndPrototypes()! {
    std.testing.expectEqual(BuiltinId.array, rootOf(.array_prototype_push))?;
    std.testing.expectEqual(BuiltinId.array, rootOf(.array))?;
    std.testing.expectEqual(BuiltinId.global_this, rootOf(.global_this))?;
    std.testing.expectEqual(BuiltinId.import_meta, rootOf(.import_meta_path))?;

    std.testing.expectEqual(BuiltinId.string_prototype_trim_start, canonicalId(.string_prototype_trim_left))?;
    std.testing.expectEqual(BuiltinId.parse_float, canonicalId(.number_parse_float))?;
    std.testing.expectEqual(BuiltinId.math_max, canonicalId(.math_max))?;

    std.testing.expect(hasFlag(.global_this, BuiltinFlags.IS_GLOBAL_OBJECT))?;
    std.testing.expect(hasFlag(.global, BuiltinFlags.IS_GLOBAL_OBJECT))?;
    std.testing.expect(!hasFlag(.math, BuiltinFlags.IS_GLOBAL_OBJECT))?;

    std.testing.expectEqualStrings("Array.prototype.push", textOf(.array_prototype_push))?;
    std.testing.expectEqualStrings("push", textOfName(entryOf(.array_prototype_push).name))?;
    std.testing.expectEqualStrings("globalThis", textOf(.global_this))?;
    std.testing.expectEqualStrings("Array.prototype[Symbol.iterator]", textOf(.array_prototype_symbol_iterator))?;
    std.testing.expectEqualStrings("%ModuleRequire%", textOf(.module_require))?;

    std.testing.expect(entryOf(.object_prototype).prototype.eql(.none))?;
    std.testing.expect(entryOf(.array_prototype).prototype.eql(.{ .builtin = .object_prototype }))?;
    std.testing.expect(entryOf(.math_max).prototype.eql(.{ .builtin = .function_prototype }))?;
    std.testing.expect(entryOf(.math_pi).prototype.eql(.unknown))?;
}

pub fn testModuleScopeAndMutabilityOrderAndLocks()! {
    const roots: [3]BuiltinId = [ .module_require, .module_object, .import_meta ];
    for (r of roots) {
        std.testing.expectEqual(Scope.module, entryOf(r).scope)?;
        std.testing.expect(entryOf(r).holder == null)?;
    }
    std.testing.expectEqual(Scope.realm, entryOf(.array).scope)?;
    std.testing.expectEqual(Scope.realm, entryOf(.process).scope)?;

    std.testing.expect(Mutability.changes_on_its_own.rank() < Mutability.constant_unless_written.rank())?;
    std.testing.expect(Mutability.constant_unless_written.rank() < Mutability.always_locked.rank())?;

    assertFlag(.object_prototype, IS_LOCKED_OBJECT, true)?;
    assertFlag(.math, HAS_LOCKED_MEMBERS, true)?;
    const math_floor: [1]BuiltinId = [ .math_floor ];
    assertMutability(math_floor[0..], .always_locked)?;
    assertFlag(.error_ctor, LOCKS_MEMBERS, false)?;
    const capture: [1]BuiltinId = [ .error_capture_stack_trace ];
    assertMutability(capture[0..], .constant_unless_written)?;
}

pub fn testLockingHoldersAndInstancesAndPrototypes()! {
    for (m of MEMBERS_LEFT_WRITABLE) {
        std.testing.expectEqual(Mutability.constant_unless_written, entryOf(m).mutability)?;
        assertFlag(entryOf(m).holder.?, HAS_LOCKED_MEMBERS, true)?;
    }
    const inst_props: [3]BuiltinId = [ .array_prototype_length, .regexp_prototype_last_index, .string_prototype_length ];
    for (p of inst_props) {
        std.testing.expect(hasFlag(p, BuiltinFlags.IS_OWN_PROPERTY_OF_INSTANCES))?;
    }
    std.testing.expectEqual(Mutability.changes_on_its_own, entryOf(.array_prototype_length).mutability)?;
    std.testing.expectEqual(Mutability.changes_on_its_own, entryOf(.regexp_prototype_last_index).mutability)?;
    std.testing.expectEqual(Mutability.always_locked, entryOf(.string_prototype_length).mutability)?;

    assertFlag(.regexp_prototype, HAS_LOCKED_MEMBERS, true)?;
    assertFlag(.regexp_prototype, IS_LOCKED_OBJECT, false)?;
    assertFlag(.regexp_prototype, BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES, false)?;
    const rx_locked: [3]BuiltinId = [ .regexp_prototype_exec, .regexp_prototype_symbol_replace, .regexp_prototype_flags ];
    assertMutability(rx_locked[0..], .always_locked)?;

    assertFlag(.string_prototype, HAS_LOCKED_MEMBERS, true)?;
    assertFlag(.string_prototype, IS_LOCKED_OBJECT, false)?;
    assertFlag(.string_prototype, BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES, false)?;
    const str_locked: [2]BuiltinId = [ .string_prototype_replace, .string_prototype_symbol_iterator ];
    assertMutability(str_locked[0..], .always_locked)?;
}

pub fn testStaticLocksAndSpeciesAndClosedHolders()! {
    const static_locked: [8]BuiltinId = [
        .object_keys, .array_is_array, .number_is_integer, .string_from_char_code,
        .reflect_get, .atomics_add, .math_imul, .date_utc,
    ];
    assertMutability(static_locked[0..], .always_locked)?;
    const static_writable: [2]BuiltinId = [ .json_parse, .regexp_escape ];
    assertMutability(static_writable[0..], .constant_unless_written)?;
    const static_volatile: [1]BuiltinId = [ .regexp_last_match ];
    assertMutability(static_volatile[0..], .changes_on_its_own)?;

    const error_holders: [4]BuiltinId = [ .error_ctor, .type_error, .intl, .function_ctor ];
    for (h of error_holders) {
        assertFlag(h, LOCKS_MEMBERS, false)?;
    }
    assertMutability(error_holders[0..], .constant_unless_written)?;

    const weak_methods: [2]BuiltinId = [ .weak_ref_prototype_deref, .error_prototype_to_string ];
    assertMutability(weak_methods[0..], .constant_unless_written)?;

    const species: [6]BuiltinId = [
        .array_symbol_species, .map_symbol_species, .set_symbol_species,
        .regexp_symbol_species, .array_buffer_symbol_species, .shared_array_buffer_symbol_species,
    ];
    assertMutability(species[0..], .always_locked)?;

    const closed_holders: [4]BuiltinId = [
        .function_prototype, .async_function_prototype,
        .generator_function_prototype, .async_generator_function_prototype,
    ];
    for (h of closed_holders) {
        assertFlag(h, BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES, true)?;
        assertFlag(h, HAS_LOCKED_MEMBERS, true)?;
        assertFlag(h, IS_LOCKED_OBJECT, false)?;
    }
}

pub fn testGeneratorPrototypesBindingsAndHostLocations()! {
    const gens: [2]BuiltinId = [ .generator_prototype, .async_generator_prototype ];
    for (g of gens) {
        assertFlag(g, HAS_LOCKED_MEMBERS, true)?;
        assertFlag(g, IS_LOCKED_OBJECT, false)?;
        assertFlag(g, BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES, false)?;
    }
    std.testing.expectEqual(BuiltinId.generator_prototype, canonicalId(.generator_function_prototype_prototype))?;
    std.testing.expectEqual(BuiltinId.async_generator_prototype, canonicalId(.async_generator_function_prototype_prototype))?;
    std.testing.expectEqual(BuiltinId.generator_function_prototype, canonicalId(.generator_prototype_constructor))?;
    std.testing.expectEqual(BuiltinId.async_generator_function_prototype, canonicalId(.async_generator_prototype_constructor))?;

    const locked_bindings: [10]BuiltinId = [
        .object, .array, .number, .string_ctor, .math,
        .json_ns, .reflect, .map, .set_ctor, .uint8_array,
    ];
    assertMutability(locked_bindings[0..], .always_locked)?;
    const open_bindings: [4]BuiltinId = [ .date_ctor, .promise, .weak_map, .intl ];
    assertMutability(open_bindings[0..], .constant_unless_written)?;

    assertFlag(.symbol, HAS_LOCKED_MEMBERS, true)?;
    assertFlag(.symbol, IS_LOCKED_OBJECT, false)?;
    const sym_locked: [2]BuiltinId = [ .symbol, .symbol_iterator ];
    assertMutability(sym_locked[0..], .always_locked)?;

    const host_const: [1]BuiltinId = [ .console_log ];
    assertMutability(host_const[0..], .constant_unless_written)?;
    const host_vol: [1]BuiltinId = [ .process_exit_code ];
    assertMutability(host_vol[0..], .changes_on_its_own)?;
}

pub fn testContentsClassesPlatformsEvaluatorsHelpersAndHostReads()! {
    std.testing.expectEqual(@as(usize?, 0), contentsIndex(.map, .key))?;
    std.testing.expectEqual(@as(usize?, 1), contentsIndex(.map, .value))?;
    std.testing.expectEqual(@as(usize?, null), contentsIndex(.map, .element))?;
    std.testing.expectEqual(@as(usize?, 0), contentsIndex(.promise, .value))?;
    std.testing.expectEqual(@as(usize?, 0), contentsIndex(.array, .element))?;
    std.testing.expectEqual(@as(usize?, null), contentsIndex(.function_cls, .element))?;

    for (cls of ALL_BUILTIN_CLASSES) {
        const data = classData(cls);
        if (ctor := data.constructor) {
            std.testing.expectEqual(@as(BuiltinClass?, cls), entryOf(ctor).cls)?;
        }
        if (proto := data.prototype) {
            std.testing.expectEqual(@as(BuiltinClass?, cls), entryOf(proto).cls)?;
        }
        for (tn of data.type_names) {
            if (slot := tn.type_arguments[0]) {
                std.testing.expect(contentsIndex(cls, slot) != null)?;
            }
        }
    }
    const arr_data = classData(.array);
    std.testing.expectEqual(@as(BuiltinId?, .array), arr_data.constructor)?;
    std.testing.expectEqual(@as(BuiltinId?, .array_prototype), arr_data.prototype)?;
    std.testing.expect(classData(.array).has_instance_test)?;
    std.testing.expect(classData(.error_cls).has_instance_test)?;
    std.testing.expect(!classData(.type_error).has_instance_test)?;
    std.testing.expect(!classData(.function_cls).has_instance_test)?;
    std.testing.expect(!classData(.number).has_instance_test)?;

    std.testing.expect(existsOn(.process_getuid, Platforms.LINUX))?;
    std.testing.expect(existsOn(.process_getuid, Platforms.DARWIN))?;
    std.testing.expect(!existsOn(.process_getuid, Platforms.WINDOWS))?;
    std.testing.expect(entryOf(.array).platforms.eql(Platforms.all()))?;

    std.testing.expect(hasFlag(.function_ctor, BuiltinFlags.EVALUATES_TEXT))?;
    std.testing.expect(hasFlag(.eval_fn, BuiltinFlags.EVALUATES_TEXT))?;
    std.testing.expect(!hasFlag(.math_max, BuiltinFlags.EVALUATES_TEXT))?;
    std.testing.expect(hasFlag(.module_require, BuiltinFlags.LOADS_MODULE_BY_NAME))?;
    std.testing.expect(hasFlag(.process_get_builtin_module, BuiltinFlags.LOADS_MODULE_BY_NAME))?;
    std.testing.expect(!hasFlag(.math_max, BuiltinFlags.LOADS_MODULE_BY_NAME))?;

    std.testing.expect(hasFlag(.compiler_helper_add, BuiltinFlags.IS_COMPILER_HELPER))?;
    std.testing.expectEqual(@as(BuiltinId?, .compiler_helpers), entryOf(.compiler_helper_add).holder)?;

    const served = HostReadUse{ builtin: .bun_serve, argument: 0 };
    const entry_read = HostRead{
        context: .entry_point,
        export_name: mustName("default"),
        read_use: served,
        names_looked_for: [ mustName("fetch"), mustName("app"), mustName("stop") ],
    };
    std.testing.expect(entry_read.read_use.eql(served))?;
    std.testing.expectEqual(mustName("fetch").raw, entry_read.names_looked_for[0].raw)?;
    std.testing.expectEqual(mustName("app").raw, entry_read.names_looked_for[1].raw)?;
    std.testing.expectEqual(mustName("stop").raw, entry_read.names_looked_for[2].raw)?;
}
