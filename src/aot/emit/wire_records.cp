// Typed AOT wire record builders matching JSC AOTWire.h / aot_schema.rs.
// Sizes:
//   Types         = 72B  (18 words)
//   ClassParts    = 12B  (3 words)
//   DeclaredTypes = 12B  (3 words)
//   Modules       = 148B (37 words)
//   Functions     = 120B (30 words)
//   Entries       = 12B  (3 words)

import tables from "./tables.cp";

pub const NONE: u32 = 0xFFFF_FFFF;

pub const MODULE_KIND_SOURCE_TEXT: u32 = 0;
pub const FUNCTION_KIND_PLAIN: u32 = 0;
pub const FUNCTION_KIND_ARROW: u32 = 1;
pub const FUNCTION_KIND_MODULE: u32 = 8;
pub const FUNCTION_ROLE_SOURCE: u32 = 0;
pub const FUNCTION_FLAG_IS_ASYNC: u32 = 1 << 0;
pub const FUNCTION_FLAG_HAS_REST_PARAMETER: u32 = 1 << 3;
pub const MODULE_FLAG_HAS_TOP_LEVEL_AWAIT: u32 = 1 << 0;
pub const MODULE_FLAG_MAY_BE_MOCKED: u32 = 1 << 13;
pub const MODULE_FLAG_MAY_BE_EVICTED: u32 = 1 << 14;
pub const MODULE_FLAG_IS_LISTED_IN_CACHE: u32 = 1 << 15;
pub const MODULE_FLAG_MAY_BE_REEVALUATED: u32 = 1 << 16;
pub const MODULE_FLAG_IS_EXPOSED_BY_REQUIRE_CACHE: u32 = 1 << 20;
pub const MODULE_FLAG_IS_EXPOSED_BY_TEST_RUNNER: u32 = 1 << 23;
pub const MODULE_FLAG_IS_RELOADABLE: u32 = 1 << 30;
pub const MODULE_FLAGS_TEST_RUN: u32 =
    MODULE_FLAG_MAY_BE_MOCKED | MODULE_FLAG_MAY_BE_EVICTED | MODULE_FLAG_IS_LISTED_IN_CACHE |
    MODULE_FLAG_MAY_BE_REEVALUATED | MODULE_FLAG_IS_EXPOSED_BY_REQUIRE_CACHE |
    MODULE_FLAG_IS_EXPOSED_BY_TEST_RUNNER | MODULE_FLAG_IS_RELOADABLE;
pub const MODULE_FLAGS_REQUIRE_CACHE: u32 =
    MODULE_FLAG_MAY_BE_EVICTED | MODULE_FLAG_IS_LISTED_IN_CACHE |
    MODULE_FLAG_IS_EXPOSED_BY_REQUIRE_CACHE | MODULE_FLAG_IS_RELOADABLE;
pub const FUNCTION_SYNTAX_HAS_LIVE_AWAIT: u32 = 1 << 0;
pub const FUNCTION_SYNTAX_MAY_IMPORT_OWN_ORIGINAL: u32 = 1 << 4;
pub const FUNCTION_FLAG_HAS_THIS: u32 = 1 << 4;

pub const REGEXP_FLAG_HAS_INDICES: u32 = 1 << 0;
pub const REGEXP_FLAG_GLOBAL: u32 = 1 << 1;
pub const REGEXP_FLAG_IGNORE_CASE: u32 = 1 << 2;
pub const REGEXP_FLAG_MULTILINE: u32 = 1 << 3;
pub const REGEXP_FLAG_DOT_ALL: u32 = 1 << 4;
pub const REGEXP_FLAG_UNICODE: u32 = 1 << 5;
pub const REGEXP_FLAG_UNICODE_SETS: u32 = 1 << 6;
pub const REGEXP_FLAG_STICKY: u32 = 1 << 7;

pub const PRIMITIVE_UNDEFINED: u32 = 1 << 0;
pub const PRIMITIVE_NULL: u32 = 1 << 1;
pub const PRIMITIVE_BOOLEAN: u32 = (1 << 2) | (1 << 3);
pub const PRIMITIVE_NULLISH: u32 = PRIMITIVE_UNDEFINED | PRIMITIVE_NULL;
pub const PRIMITIVE_NUMBER: u32 = 1 << 4;
pub const PRIMITIVE_STRING: u32 = 1 << 5;
pub const PRIMITIVE_SYMBOL: u32 = 1 << 6;
pub const PRIMITIVE_BIG_INT: u32 = 1 << 7;
pub const PRIMITIVE_ABSENT: u32 = 1 << 8;
pub const PRIMITIVE_OBSERVABLE: u32 = 0xFF;
pub const PRIMITIVE_ALL: u32 = 0x1FF;

pub const TYPE_FLAG_HAS_INTEGERS: u32 = 1 << 0;
pub const TYPE_FLAG_ANY_OBJECT: u32 = 1 << 1;
pub const TYPE_FLAG_ANY_FUNCTION: u32 = 1 << 2;
pub const TYPE_FLAG_ANY_OBJ_OR_FN: u32 = TYPE_FLAG_ANY_OBJECT | TYPE_FLAG_ANY_FUNCTION;

pub const BUILTIN_CLASS_ARRAY: u32 = 8;

pub const WELL_KNOWN_TYPE_COUNT: usize = 17;
pub const TYPE_UNDEFINED: u32 = 1;
pub const TYPE_ANYTHING: u32 = 13;
pub const TYPE_ARRAY: u32 = 15;

pub const BLOCK_ROLE_ORDINARY: u32 = 0;
pub const BLOCK_ROLE_CATCH_HANDLER: u32 = 1;
pub const BLOCK_FREQUENCY_NORMAL: u32 = 0;
pub const OPCODE_UNDEFINED: u32 = 0;
pub const OPCODE_NULL: u32 = 1;
pub const OPCODE_ABSENT: u32 = 2;
pub const OPCODE_BOOLEAN: u32 = 3;
pub const OPCODE_INTEGER: u32 = 4;
pub const OPCODE_DOUBLE: u32 = 5;
pub const OPCODE_STRING: u32 = 6;
pub const OPCODE_BUILTIN: u32 = 8;
pub const OPCODE_MODULE_BUILTIN: u32 = 9;
pub const OPCODE_NEW_CLOSURE: u32 = 11;
pub const OPCODE_NEW_DICTIONARY: u32 = 18;
pub const OPCODE_FINISH_OBJECT: u32 = 19;
pub const OPCODE_NEW_ARRAY: u32 = 20;
pub const OPCODE_APPEND_ELEMENT: u32 = 21;
pub const OPCODE_GET_MODULE_VARIABLE: u32 = 12;
pub const OPCODE_PUT_MODULE_VARIABLE: u32 = 13;
pub const OPCODE_APPEND_SPREAD: u32 = 22;
pub const OPCODE_APPEND_HOLE: u32 = 23;
pub const OPCODE_NEW_REG_EXP: u32 = 24;
pub const OPCODE_PROP_GET: u32 = 32;
pub const OPCODE_PROP_SET: u32 = 33;
pub const OPCODE_PROP_DEFINE: u32 = 34;
pub const OPCODE_PROP_HAS: u32 = 35;
pub const OPCODE_PROP_DELETE: u32 = 36;
pub const OPCODE_ELEM_GET: u32 = 37;
pub const OPCODE_ELEM_SET: u32 = 38;
pub const OPCODE_ELEM_HAS: u32 = 39;
pub const OPCODE_ELEM_DELETE: u32 = 40;
pub const OPCODE_ELEM_DEFINE: u32 = 41;
pub const OPCODE_COPY_DATA_PROPERTIES: u32 = 48;
pub const OPCODE_COPY_OBJECT: u32 = 49;
pub const OPCODE_ADD: u32 = 53;
pub const OPCODE_SUB: u32 = 54;
pub const OPCODE_MUL: u32 = 55;
pub const OPCODE_DIV: u32 = 56;
pub const OPCODE_MOD: u32 = 57;
pub const OPCODE_POW: u32 = 58;
pub const OPCODE_BIT_AND: u32 = 59;
pub const OPCODE_BIT_OR: u32 = 60;
pub const OPCODE_BIT_XOR: u32 = 61;
pub const OPCODE_L_SHIFT: u32 = 62;
pub const OPCODE_R_SHIFT: u32 = 63;
pub const OPCODE_UR_SHIFT: u32 = 64;
pub const OPCODE_NEGATE: u32 = 65;
pub const OPCODE_BIT_NOT: u32 = 69;
pub const OPCODE_LESS: u32 = 71;
pub const OPCODE_LESS_EQ: u32 = 72;
pub const OPCODE_GREATER: u32 = 73;
pub const OPCODE_GREATER_EQ: u32 = 74;
pub const OPCODE_EQ: u32 = 75;
pub const OPCODE_STRICT_EQ: u32 = 76;
pub const OPCODE_INSTANCE_OF: u32 = 77;
pub const OPCODE_LOGICAL_NOT: u32 = 79;
pub const OPCODE_TYPE_OF: u32 = 80;
pub const OPCODE_TO_STRING: u32 = 81;
pub const OPCODE_TO_THIS: u32 = 85;
pub const OPCODE_CALL: u32 = 96;
pub const OPCODE_CONSTRUCT: u32 = 97;
pub const OPCODE_CALL_DIRECT: u32 = 100;
pub const OPCODE_CATCH_VALUE: u32 = 103;
pub const OPCODE_CATCH_EXCEPTION: u32 = 104;
pub const OPCODE_LOOP_HINT: u32 = 105;
pub const OPCODE_AWAIT: u32 = 124;
pub const OPCODE_MODULE_NAMESPACE: u32 = 128;
pub const OPCODE_IMPORT_MODULE: u32 = 129;
pub const OPCODE_IMPORT_DYNAMIC: u32 = 148;
pub const OPCODE_REQUIRE_DYNAMIC: u32 = 149;
pub const OPCODE_RESOLVE_DYNAMIC: u32 = 150;
pub const TERMINATOR_JUMP: u32 = 0;
pub const TERMINATOR_BRANCH: u32 = 1;
pub const TERMINATOR_RETURN: u32 = 4;
pub const TERMINATOR_THROW: u32 = 6;

pub const BUILTIN_GLOBAL_THIS: u32 = 0;
pub const BUILTIN_IMPORT_META: u32 = 65;
pub const BUILTIN_MODULE_CACHE: u32 = 91;
pub const BUILTIN_MODULE_REQUIRE: u32 = 95;
pub const PROPERTY_KEY_KIND_TEXT: u32 = 0;

pub const TYPE_WORDS: usize = 18;
pub const CLASS_PART_WORDS: usize = 3;
pub const DECLARED_TYPE_WORDS: usize = 3;
pub const DECLARED_CAPTURE_WORDS: usize = 4;
pub const MODULE_WORDS: usize = 37;
pub const FUNCTION_WORDS: usize = 30;
pub const ENTRY_WORDS: usize = 3;
pub const PROPERTY_KEY_WORDS: usize = 6;
pub const MINIMAL_BODY_CODE_WORDS: usize = 12;
pub const CONSOLE_LOG_HELLO_CODE_WORDS: usize = 41;
pub const CONSOLE_LOG_HELLO_VALUE_COUNT: u32 = 6;

pub struct TypeRecord {
    words: [18]u32,

    static fn init(
        primitives: u32,
        flags: u32,
        min_u64: u64,
        max_u64: u64,
        classes_first: u32,
        classes_count: u32,
    ): TypeRecord {
        let w: [18]u32 = @splat(@as(u32, 0));
        w[0] = primitives;
        w[1] = flags;
        w[2] = NONE;
        w[3] = NONE;
        w[4] = @as(u32, @truncate(min_u64));
        w[5] = @as(u32, @truncate(min_u64 >> 32));
        w[6] = @as(u32, @truncate(max_u64));
        w[7] = @as(u32, @truncate(max_u64 >> 32));
        w[12] = classes_first;
        w[13] = classes_count;
        return TypeRecord{ words: w };
    }
}

pub struct ClassPartRecord {
    words: [3]u32,

    static fn init(builtin_class: u32, contents_first: u32, contents_count: u32): ClassPartRecord {
        let w: [3]u32 = [ builtin_class, contents_first, contents_count ];
        return ClassPartRecord{ words: w };
    }
}

pub struct DeclaredTypeRecord {
    words: [3]u32,

    static fn init(ty: u32, site: u32, flags: u32): DeclaredTypeRecord {
        let w: [3]u32 = [ ty, site, flags ];
        return DeclaredTypeRecord{ words: w };
    }

    static fn untyped(): DeclaredTypeRecord {
        return DeclaredTypeRecord.init(TYPE_ANYTHING, NONE, 0);
    }
}

pub struct DeclaredCaptureRecord {
    words: [4]u32,

    static fn init(ty: u32, site: u32, flags: u32, variable_name: u32): DeclaredCaptureRecord {
        let w: [4]u32 = [ ty, site, flags, variable_name ];
        return DeclaredCaptureRecord{ words: w };
    }

    static fn untyped(): DeclaredCaptureRecord {
        return DeclaredCaptureRecord.init(TYPE_ANYTHING, NONE, 0, NONE);
    }
}

pub const VARIABLE_WORDS: usize = 10;
pub const MODULE_REQUEST_WORDS: usize = 7;
pub const MODULE_EXPORT_WORDS: usize = 14;
pub const VAR_INIT_UNINITIALIZED: u32 = 0;
pub const VAR_INIT_UNDEFINED: u32 = 1;
pub const EXPORT_KIND_VARIABLE: u32 = 0;
pub const EXPORT_KIND_NAMESPACE: u32 = 1;
pub const EXPORT_KIND_INDIRECT: u32 = 2;

pub struct ModuleRequestRecord {
    words: [7]u32,

    static fn importEval(target_mod_id: u32): ModuleRequestRecord {
        const w: [7]u32 = [
            target_mod_id, // target (ModuleId)
            0,             // phase (Evaluation)
            0,             // is_dynamic_star_export
            0,             // kind (Import)
            1,             // completes
            0,             // is_hoisted
            NONE,          // star_place
        ];
        return ModuleRequestRecord{ words: w };
    }
}

pub struct VariableRecord {
    words: [10]u32,

    static fn init(name_sid: u32, module_id: u32, init_kind: u32): VariableRecord {
        let w: [10]u32 = @splat(@as(u32, 0));
        w[0] = name_sid;      // name (Option<StringId>)
        w[1] = module_id;     // module (ModuleId)
        w[2] = TYPE_ANYTHING; // declared.ty (TypeId)
        w[3] = NONE;          // declared.site
        w[4] = 0;             // declared.flags
        w[5] = init_kind;     // initialization
        w[6] = NONE;          // function
        w[7] = NONE;          // owner
        w[8] = 0;             // flags
        w[9] = NONE;          // place
        return VariableRecord{ words: w };
    }
}

pub struct ModuleExportRecord {
    words: [14]u32,

    static fn variable(name_sid: u32, var_id: u32): ModuleExportRecord {
        let w: [14]u32 = @splat(@as(u32, 0));
        w[0] = name_sid;             // name (StringId)
        w[1] = EXPORT_KIND_VARIABLE; // kind
        w[2] = var_id;               // variable (Option<VariableId>)
        w[3] = NONE;                 // module
        w[4] = NONE;                 // import_name
        w[5] = 0;                    // phase (Evaluation)
        w[6] = 0;                    // is_from_star_export
        w[7] = 0;                    // is_hidden_until_initialized
        w[8] = 0;                    // is_omitted
        w[9] = NONE;                 // writer
        w[10] = NONE;                // layout
        w[11] = NONE;                // field
        w[12] = NONE;                // link
        w[13] = NONE;                // requested
        return ModuleExportRecord{ words: w };
    }

    static fn indirect(name_sid: u32, module_id: u32, import_name_sid: u32): ModuleExportRecord {
        let w: [14]u32 = @splat(@as(u32, 0));
        w[0] = name_sid;             // name (StringId)
        w[1] = EXPORT_KIND_INDIRECT; // kind
        w[2] = NONE;                 // variable
        w[3] = module_id;            // module (Option<ModuleId>)
        w[4] = import_name_sid;      // import_name (Option<StringId>)
        w[5] = 0;                    // phase (Evaluation)
        w[6] = 0;                    // is_from_star_export
        w[7] = 0;                    // is_hidden_until_initialized
        w[8] = 0;                    // is_omitted
        w[9] = NONE;                 // writer
        w[10] = NONE;                // layout
        w[11] = NONE;                // field
        w[12] = NONE;                // link
        w[13] = NONE;                // requested
        return ModuleExportRecord{ words: w };
    }
}

pub struct ModuleRecord {
    words: [37]u32,

    static fn sourceText(
        path_string_id: u32,
        display_path_string_id: u32,
        body_fn: u32,
        line_starts_first: u32,
        line_starts_count: u32,
        has_top_level_await: bool,
    ): ModuleRecord {
        return ModuleRecord.sourceTextWithFlags(
            path_string_id,
            display_path_string_id,
            body_fn,
            line_starts_first,
            line_starts_count,
            has_top_level_await,
            0,
        );
    }

    static fn sourceTextWithFlags(
        path_string_id: u32,
        display_path_string_id: u32,
        body_fn: u32,
        line_starts_first: u32,
        line_starts_count: u32,
        has_top_level_await: bool,
        extra_flags: u32,
    ): ModuleRecord {
        let w: [37]u32 = @splat(@as(u32, 0));
        w[0] = path_string_id;
        w[1] = display_path_string_id;
        w[2] = MODULE_KIND_SOURCE_TEXT;
        w[3] = (if (has_top_level_await) MODULE_FLAG_HAS_TOP_LEVEL_AWAIT else 0) | extra_flags; // flags (byte 12)
        w[7] = NONE;  // typeAttribute (byte 28)
        w[8] = NONE;  // runtimeModule (byte 32)
        w[9] = NONE;  // referrer (byte 36)
        w[10] = body_fn; // body (byte 40)
        w[11] = NONE; // exportsVariable (byte 44)
        w[12] = NONE; // data (byte 48)
        w[27] = line_starts_first; // positions.line_starts.first (byte 108)
        w[28] = line_starts_count; // positions.line_starts.count (byte 112)
        return ModuleRecord{ words: w };
    }

    fn setFunctionSource(*_, first: u32, count: u32) {
        _.words[35] = first; // functionSource.first (byte 140)
        _.words[36] = count; // functionSource.count (byte 144)
    }
}

pub struct FunctionWireRecord {
    words: [30]u32,

    static fn moduleBody(
        module_index: u32,
        results_first: u32,
        results_count: u32,
        code_start: u32,
        code_count: u32,
        block_count: u32,
        value_count: u32,
        is_async: bool,
    ): FunctionWireRecord {
        let w: [30]u32 = @splat(@as(u32, 0));
        w[0] = NONE;                 // name (byte 0)
        w[1] = module_index;         // module (byte 4)
        w[5] = FUNCTION_KIND_MODULE; // kind (byte 20)
        w[6] = FUNCTION_ROLE_SOURCE; // role (byte 24)
        w[7] = if (is_async) FUNCTION_FLAG_IS_ASYNC else 0; // flags (byte 28)
        w[9] = if (is_async) FUNCTION_SYNTAX_HAS_LIVE_AWAIT else 0; // syntaxFlags (byte 36)
        w[10] = NONE;                // enclosingRuntimeFunction (byte 40)
        w[13] = TYPE_ANYTHING;       // thisType.ty (byte 52, non-optional TypeId)
        w[14] = NONE;                // thisType.site (byte 56)
        w[15] = 0;                   // thisType.flags (byte 60)
        w[18] = results_first;       // results.first (byte 72)
        w[19] = results_count;       // results.count (byte 76)
        w[20] = code_start;          // body.code.start (byte 80)
        w[21] = code_count;          // body.code.count (byte 84)
        w[22] = block_count;         // body.blockCount (byte 88)
        w[23] = value_count;         // body.valueCount (byte 92)
        return FunctionWireRecord{ words: w };
    }

    static fn plain(
        name_string_id: u32,
        module_index: u32,
        captures_first: u32,
        captures_count: u32,
        params_first: u32,
        params_count: u32,
        results_first: u32,
        results_count: u32,
        code_start: u32,
        code_count: u32,
        block_count: u32,
        value_count: u32,
        is_async: bool,
    ): FunctionWireRecord {
        return FunctionWireRecord.plainWithRest(
            name_string_id,
            module_index,
            captures_first,
            captures_count,
            params_first,
            params_count,
            results_first,
            results_count,
            code_start,
            code_count,
            block_count,
            value_count,
            is_async,
            false,
            false,
        );
    }

    static fn plainWithRest(
        name_string_id: u32,
        module_index: u32,
        captures_first: u32,
        captures_count: u32,
        params_first: u32,
        params_count: u32,
        results_first: u32,
        results_count: u32,
        code_start: u32,
        code_count: u32,
        block_count: u32,
        value_count: u32,
        is_async: bool,
        has_rest: bool,
        may_import_own_original: bool,
    ): FunctionWireRecord {
        let w: [30]u32 = @splat(@as(u32, 0));
        w[0] = name_string_id;       // name (byte 0)
        w[1] = module_index;         // module (byte 4)
        w[5] = FUNCTION_KIND_PLAIN;  // kind (byte 20)
        w[6] = FUNCTION_ROLE_SOURCE; // role (byte 24)
        w[7] = FUNCTION_FLAG_HAS_THIS | (if (is_async) FUNCTION_FLAG_IS_ASYNC else 0) | (if (has_rest) FUNCTION_FLAG_HAS_REST_PARAMETER else 0); // flags (byte 28)
        w[8] = if (has_rest && params_count > 0) params_count - 1 else params_count; // length (byte 32)
        w[9] = (if (is_async) FUNCTION_SYNTAX_HAS_LIVE_AWAIT else 0) | (if (may_import_own_original) FUNCTION_SYNTAX_MAY_IMPORT_OWN_ORIGINAL else 0); // syntaxFlags (byte 36)
        w[10] = NONE;                // enclosingRuntimeFunction (byte 40)
        w[11] = captures_first;      // captures.first (byte 44)
        w[12] = captures_count;      // captures.count (byte 48)
        w[13] = TYPE_ANYTHING;       // thisType.ty (byte 52)
        w[14] = NONE;                // thisType.site (byte 56)
        w[15] = 0;                   // thisType.flags (byte 60)
        w[16] = params_first;        // parameters.first (byte 64)
        w[17] = params_count;        // parameters.count (byte 68)
        w[18] = results_first;       // results.first (byte 72)
        w[19] = results_count;       // results.count (byte 76)
        w[20] = code_start;          // body.code.start (byte 80)
        w[21] = code_count;          // body.code.count (byte 84)
        w[22] = block_count;         // body.blockCount (byte 88)
        w[23] = value_count;         // body.valueCount (byte 92)
        return FunctionWireRecord{ words: w };
    }

    fn setSourceRange(*_, start: u32, end: u32) {
        _.words[2] = start; // position (byte 8)
        _.words[3] = start; // sourceRange.start (byte 12)
        _.words[4] = end;   // sourceRange.end (byte 16)
    }
}

pub struct EntryRecord {
    words: [3]u32,

    static fn init(module_index: u32, host_reads_first: u32, host_reads_count: u32): EntryRecord {
        let w: [3]u32 = [ module_index, host_reads_first, host_reads_count ];
        return EntryRecord{ words: w };
    }
}

pub struct PropertyKeyRecord {
    words: [6]u32,

    static fn text(string_id: u32): PropertyKeyRecord {
        let w: [6]u32 = [ PROPERTY_KEY_KIND_TEXT, string_id, NONE, NONE, NONE, NONE ];
        return PropertyKeyRecord{ words: w };
    }
}

pub fn writeWellKnownTypes(sections: *tables.SectionWriter)! {
    const i32_min: u64 = (@as(u64, 0xFFFF_FFFF) << 32) | 0x8000_0000;
    const types: [17]TypeRecord = [
        TypeRecord.init(0, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_UNDEFINED, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_NULL, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_NULLISH, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_BOOLEAN, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_NUMBER, 0, 0, 0, 0, 0),
        TypeRecord.init(0, TYPE_FLAG_HAS_INTEGERS, i32_min, 0x7FFF_FFFF, 0, 0),
        TypeRecord.init(0, TYPE_FLAG_HAS_INTEGERS, 0, 0xFFFF_FFFF, 0, 0),
        TypeRecord.init(PRIMITIVE_STRING, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_SYMBOL, 0, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_BIG_INT, 0, 0, 0, 0, 0),
        TypeRecord.init(0, TYPE_FLAG_ANY_OBJECT, 0, 0, 0, 0),
        TypeRecord.init(0, TYPE_FLAG_ANY_FUNCTION, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_OBSERVABLE, TYPE_FLAG_ANY_OBJ_OR_FN, 0, 0, 0, 0),
        TypeRecord.init(PRIMITIVE_ABSENT, 0, 0, 0, 0, 0),
        TypeRecord.init(0, 0, 0, 0, 0, 1),
        TypeRecord.init(PRIMITIVE_ALL, TYPE_FLAG_ANY_OBJ_OR_FN, 0, 0, 0, 0),
    ];
    for (rec of types) {
        sections.pushRecords(.Types, rec.words[0..TYPE_WORDS], 1)?;
    }
    const array_part = ClassPartRecord.init(BUILTIN_CLASS_ARRAY, 1, 1);
    sections.pushRecords(.ClassParts, array_part.words[0..CLASS_PART_WORDS], 1)?;
}

pub fn writeMinimalUndefinedBody(sections: *tables.SectionWriter)! {
    const code: [12]u32 = [
        0, 1, BLOCK_ROLE_ORDINARY, NONE, 0, BLOCK_FREQUENCY_NORMAL,
        OPCODE_UNDEFINED, NONE,
        TERMINATOR_RETURN, NONE, 0, 0,
    ];
    sections.pushRecords(.Code, code[0..MINIMAL_BODY_CODE_WORDS], MINIMAL_BODY_CODE_WORDS)?;
}

/// Emits a 1-block module body evaluating `console.log("hello")` and returning `undefined`.
/// Expects PropertyKey 0 = "console", PropertyKey 1 = "log", String `hello_str_id` = "hello".
pub fn writeConsoleLogHelloBody(sections: *tables.SectionWriter, hello_str_id: u32)! {
    const code: [41]u32 = [
        // Block header (6w): 0 params, 6 instructions, ordinary, no handler, loop_depth=0, normal freq
        0, 6, BLOCK_ROLE_ORDINARY, NONE, 0, BLOCK_FREQUENCY_NORMAL,
        // v0 = Builtin(is_not_read_from_holder=false, BuiltinId::GlobalThis=0) (4w)
        OPCODE_BUILTIN, NONE, 0, BUILTIN_GLOBAL_THIS,
        // v1 = PropGet(flags=0, obj=v0, key=PropertyKey[0]="console") (5w)
        OPCODE_PROP_GET, 0, 0, 0, 0,
        // v2 = PropGet(flags=0, obj=v1, key=PropertyKey[1]="log") (5w)
        OPCODE_PROP_GET, 0, 0, 1, 1,
        // v3 = String(hello_str_id) (3w)
        OPCODE_STRING, NONE, hello_str_id,
        // v4 = Call(flags=0, callee=v2, this=v1, argc=1, arg0=v3, key=1, name=NONE, expected=NONE, builtin=NONE, call_num=NONE) (12w)
        OPCODE_CALL, 0, 0, 2, 1, 1, 3, 1, NONE, NONE, NONE, NONE,
        // v5 = Undefined (2w)
        OPCODE_UNDEFINED, NONE,
        // TerminatorHead(Return, NONE, targetCount=0) + returnValue=v5 (4w)
        TERMINATOR_RETURN, NONE, 0, 5,
    ];
    sections.pushRecords(.Code, code[0..CONSOLE_LOG_HELLO_CODE_WORDS], CONSOLE_LOG_HELLO_CODE_WORDS)?;
}

pub fn writeU32LE(buf: []u8, offset: usize, value: u32) {
    buf[offset] = @as(u8, @truncate(value));
    buf[offset + 1] = @as(u8, @truncate(value >> 8));
    buf[offset + 2] = @as(u8, @truncate(value >> 16));
    buf[offset + 3] = @as(u8, @truncate(value >> 24));
}

pub fn writeWordsLE(buf: []u8, base_offset: usize, words: []const u32) {
    let i: usize = 0;
    while (i < words.len) : (i += 1) {
        writeU32LE(buf, base_offset + i * 4, words[i]);
    }
}
