// Source: bun-v1.5.0 src/sema/check/aot/diagnostic_class.rs | Eco: standalone

pub const MISSING_DECLARATION_CODES: [43]u32 = [
    2304, 2307, 2311, 2318, 2468, 2503, 2550, 2552, 2580, 2581, 2582, 2583, 2584, 2585, 2591, 2592,
    2593, 2662, 2663, 2664, 2665, 2688, 2694, 2726, 2727, 2732, 2812, 2833, 2834, 2835, 2867, 2868,
    2874, 2875, 2879, 2882, 6053, 6263, 6305, 7016, 7042, 18004, 18140,
];

pub const MODULE_SYNTAX_CODES: [27]u32 = [
    1205, 1269, 1272, 1280, 1281, 1282, 1283, 1284, 1285, 1286, 1287, 1288, 1289, 1290, 1291, 1292,
    1293, 1294, 1295, 1448, 1484, 1485, 2748, 2865, 2866, 18055, 18056,
];

pub const EMITTED_OUTPUT_CODES: [28]u32 = [
    1202, 1203, 1218, 1309, 1323, 1324, 1343, 1378, 1432, 1470, 1471, 1479, 1541, 1542, 1543, 1544,
    2343, 2354, 2725, 2807, 2823, 2854, 2856, 6059, 6142, 6307, 17004, 18057,
];

pub const STYLE_CODES: [68]u32 = [
    1313, 1345, 2564, 2578, 2683, 2774, 2801, 2845, 2869, 2871, 2872, 2873, 4111, 4112, 4113, 4114,
    4115, 4116, 4117, 4119, 4120, 4121, 4122, 4123, 4127, 4128, 6133, 6138, 6192, 6196, 6198, 6199,
    6205, 7005, 7006, 7008, 7009, 7010, 7011, 7012, 7013, 7015, 7017, 7018, 7019, 7020, 7022, 7023,
    7024, 7025, 7026, 7027, 7028, 7029, 7030, 7031, 7032, 7033, 7034, 7039, 7041, 7051, 7052, 7053,
    7054, 7055, 7057, 7062,
];

fn binary_search_u32(table: []const u32, code: u32): bool {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = table[mid];
        if (val == code) return true;
        if (val < code) lo = mid + 1 else hi = mid;
    }
    return false;
}

pub const DIAGNOSTIC_CLASS_COUNT: usize = 7;

pub const DIAGNOSTIC_CLASS_ALL: [7]DiagnosticClass = [
    .EarlyError,
    .TypeScriptGrammar,
    .Semantic,
    .MissingDeclaration,
    .Style,
    .DeclarationFile,
    .EmittedOutput,
];

pub enum DiagnosticClass: u8 {
    EarlyError = 0,
    TypeScriptGrammar = 1,
    Semantic = 2,
    MissingDeclaration = 3,
    Style = 4,
    DeclarationFile = 5,
    EmittedOutput = 6,

    static fn default(): DiagnosticClass {
        return .EarlyError;
    }

    static fn of_code(code: u32): DiagnosticClass {
        if (binary_search_u32(STYLE_CODES[0..68], code)) {
            return .Style;
        } else if (binary_search_u32(MISSING_DECLARATION_CODES[0..43], code)) {
            return .MissingDeclaration;
        } else if (binary_search_u32(MODULE_SYNTAX_CODES[0..27], code)) {
            return .TypeScriptGrammar;
        } else if (binary_search_u32(EMITTED_OUTPUT_CODES[0..28], code)) {
            return .EmittedOutput;
        } else {
            return .Semantic;
        }
    }

    static fn of_grammar_code(code: u32): DiagnosticClass {
        switch (DiagnosticClass.of_code(code)) {
            .EmittedOutput => return .EmittedOutput,
            else => return .TypeScriptGrammar,
        }
    }

    static fn early_error_if(is_early_error: bool, otherwise: DiagnosticClass): DiagnosticClass {
        return if (is_early_error) .EarlyError else otherwise;
    }

    fn stricter(other: DiagnosticClass): DiagnosticClass {
        if (@intFromEnum(other) < @intFromEnum(_)) {
            return other;
        }
        return _;
    }
}

fn is_strictly_sorted(table: []const u32): bool {
    let i: usize = 1;
    while (i < table.len) : (i += 1) {
        if (table[i - 1] >= table[i]) return false;
    }
    return true;
}

fn tables_are_disjoint(a: []const u32, b: []const u32): bool {
    for (code of a) {
        if (binary_search_u32(b, code)) return false;
    }
    return true;
}

/// Self-check verifying all diagnostic class invariants (ordering, commutativity, sorted disjoint tables).
pub fn verify_diagnostic_class_invariants(): bool {
    if (DiagnosticClass.default() != .EarlyError || @intFromEnum(DiagnosticClass.default()) != 0) return false;
    let idx: usize = 0;
    while (idx < DIAGNOSTIC_CLASS_COUNT) : (idx += 1) {
        if (@intFromEnum(DIAGNOSTIC_CLASS_ALL[idx]) != idx) return false;
    }
    for (a of DIAGNOSTIC_CLASS_ALL) {
        for (b of DIAGNOSTIC_CLASS_ALL) {
            const ab = a.stricter(b);
            if (ab != b.stricter(a)) return false;
            const min_val = if (@intFromEnum(a) < @intFromEnum(b)) @intFromEnum(a) else @intFromEnum(b);
            if (@intFromEnum(ab) != min_val) return false;
        }
    }
    const t0 = MISSING_DECLARATION_CODES[0..43];
    const t1 = MODULE_SYNTAX_CODES[0..27];
    const t2 = EMITTED_OUTPUT_CODES[0..28];
    const t3 = STYLE_CODES[0..68];
    if (!is_strictly_sorted(t0) || !is_strictly_sorted(t1) || !is_strictly_sorted(t2) || !is_strictly_sorted(t3)) {
        return false;
    }
    if (!tables_are_disjoint(t0, t1) || !tables_are_disjoint(t0, t2) || !tables_are_disjoint(t0, t3)) return false;
    if (!tables_are_disjoint(t1, t2) || !tables_are_disjoint(t1, t3) || !tables_are_disjoint(t2, t3)) return false;
    if (DiagnosticClass.of_code(2322) != .Semantic) return false;
    if (DiagnosticClass.of_code(6059) != .EmittedOutput) return false;
    if (DiagnosticClass.of_code(7006) != .Style || DiagnosticClass.of_code(6133) != .Style) return false;
    if (DiagnosticClass.of_code(1484) != .TypeScriptGrammar) return false;
    if (DiagnosticClass.of_code(2304) != .MissingDeclaration) return false;
    return true;
}
