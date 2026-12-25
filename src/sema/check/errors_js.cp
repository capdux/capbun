// Source: bun-v1.5.0 src/sema/check/errors_js.rs | Eco: standalone
//! JavaScript files: which diagnostics apply to them.

pub type FileId = u32;
pub type StmtId = u32;
pub type ExprId = u32;

pub const FLAG_AMBIENT: u32 = 1;
pub const FLAG_EXPORT: u32 = 2;
pub const FLAG_DEFAULT: u32 = 4;

/// `plainJSErrors` (compiler/program.go): codes reported for unchecked JavaScript. Sorted.
pub const PLAIN_JS_ERRORS: [98]u32 = [
    1005, 1009, 1013, 1014, 1029, 1030, 1031, 1042, 1044, 1048, 1049, 1053, 1054, 1089, 1090, 1091,
    1097, 1100, 1101, 1102, 1104, 1105, 1106, 1107, 1111, 1113, 1114, 1115, 1116, 1123, 1155, 1156,
    1162, 1171, 1172, 1174, 1182, 1184, 1186, 1188, 1189, 1190, 1191, 1193, 1197, 1200, 1210, 1211,
    1214, 1215, 1248, 1255, 1258, 1262, 1308, 1312, 1325, 1341, 1344, 1358, 1359, 1368, 1450, 1451,
    1473, 1474, 2451, 2462, 2480, 2492, 2501, 2528, 2566, 2633, 2752, 2753, 2803, 2839, 2852, 5076,
    17000, 17001, 17012, 18006, 18007, 18012, 18013, 18016, 18036, 18038, 18041, 18061, 18111,
    18112, 18113, 18114, 18115, 18117,
];

/// Codes TypeScript's checker only reports through `grammarErrorOnNode`, never with parse errors. Sorted.
pub const GRAMMAR_ERRORS: [172]u32 = [
    1014, 1015, 1016, 1017, 1018, 1019, 1020, 1022, 1024, 1028, 1029, 1030, 1031, 1035, 1036, 1038,
    1039, 1040, 1042, 1044, 1046, 1047, 1048, 1049, 1051, 1052, 1053, 1054, 1070, 1071, 1079, 1089,
    1090, 1092, 1093, 1094, 1095, 1096, 1097, 1098, 1099, 1106, 1107, 1108, 1111, 1113, 1114, 1117,
    1118, 1119, 1120, 1123, 1155, 1163, 1171, 1172, 1173, 1174, 1175, 1176, 1182, 1183, 1187, 1191,
    1193, 1196, 1197, 1200, 1202, 1203, 1207, 1211, 1216, 1218, 1221, 1222, 1242, 1243, 1246, 1247,
    1248, 1249, 1254, 1257, 1265, 1266, 1268, 1273, 1274, 1275, 1277, 1300, 1312, 1317, 1318, 1323,
    1324, 1325, 1326, 1330, 1331, 1332, 1333, 1334, 1335, 1337, 1338, 1354, 1358, 1363, 1392, 1450,
    1451, 1454, 1491, 1492, 1493, 1494, 1495, 1545, 1546, 1547, 1548, 1552, 1553, 1554, 1555, 1556,
    1557, 1558, 2410, 2480, 2492, 2501, 2566, 2633, 2639, 2666, 2667, 2714, 2737, 2803, 2823, 2856,
    5076, 5085, 5086, 5087, 7060, 7061, 8020, 17000, 17001, 17012, 18006, 18007, 18010, 18019,
    18036, 18038, 18041, 18057, 18058, 18059, 18060, 18061, 18111, 18112, 18113, 18114, 18115,
    18117,
];

pub enum FileKind: u8 { Js, Ts, Declaration, Json }
pub enum StmtKind: u8 { Fn, Class, Enum, Module, Var, Other }
pub enum DecoratorOwnerKind: u8 { Param, Other }
pub enum DiagnosticClass: u8 { EarlyError, Normal }

pub struct FileFacts {
    is_js: bool = false,
    has_check_directive: bool = false,
    check_js_option: bool? = null,
    skips_type_checking: bool = false,
    is_check_js: bool = false,
}

pub struct StmtEntry {
    kind: StmtKind = .Other,
    start: u32 = 0,
    modifier_flags: u32 = 0,
}

pub struct DecoratorEntry {
    owner_kind: DecoratorOwnerKind = .Other,
    owner_id: u32 = 0,
    decorator: ExprId = 0,
    at_sign: u32 = 0,
    end_pos: u32 = 0,
    param_in_class: bool = false,
}

pub struct HirJsView {
    kind: FileKind = .Ts,
    legacy_decorators: bool = false,
    stmts: []const StmtEntry = [],
    decorators: []const DecoratorEntry = [],
}

pub const EndOfTokenBeforeFn = *const fn (*!?, FileId, u32) u32;
pub const ReportDiagFn = *const fn (*!?, FileId, u32, u32, u32, DiagnosticClass) void;

pub struct JsErrorsChecker {
    ctx: *!? = null,
    end_of_token_before: EndOfTokenBeforeFn,
    report_diag: ReportDiagFn,

    fn isCheckJs(facts: FileFacts): bool {
        return facts.is_check_js;
    }

    /// `IsPlainJSFile`: JavaScript for which checking is neither enabled nor disabled.
    fn isPlainJs(facts: FileFacts): bool {
        return facts.is_js && !facts.has_check_directive && facts.check_js_option == null;
    }

    /// True if anything other than syntax errors is reported.
    fn reportsSemanticErrors(facts: FileFacts): bool {
        return !facts.skips_type_checking;
    }

    /// `checkGrammarSourceFile`: 1046. Top-level value declaration in a `.d.ts` needs `declare` or `export`.
    fn checkDeclareModifiers(*_, file: FileId, hir: HirJsView) {
        if (hir.kind != .Declaration) return;
        const req_mask = FLAG_AMBIENT | FLAG_EXPORT | FLAG_DEFAULT;
        for (s of hir.stmts) {
            const is_val = s.kind == .Fn || s.kind == .Class || s.kind == .Enum || s.kind == .Module || s.kind == .Var;
            if (is_val && (s.modifier_flags & req_mask) == 0) {
                _.report_diag(_.ctx, file, s.start, 0, 1046, .Normal);
                return;
            }
        }
    }

    /// `getAdditionalJSSyntacticDiagnostics`: first decorator of each parameter in an unchecked JS file.
    fn getAdditionalJsSyntacticDiagnostics(*_, file: FileId, facts: FileFacts, hir: HirJsView) {
        if (hir.kind != .Js || hir.legacy_decorators || _.isCheckJs(facts)) return;
        let has_prev = false;
        let prev_kind: DecoratorOwnerKind = .Other;
        let prev_id: u32 = 0;
        for (entry of hir.decorators) {
            const same = has_prev && prev_kind == entry.owner_kind && prev_id == entry.owner_id;
            has_prev = true;
            prev_kind = entry.owner_kind;
            prev_id = entry.owner_id;
            if (!same && entry.owner_kind == .Param) {
                const pos = _.end_of_token_before(_.ctx, file, entry.at_sign);
                const diag_class: DiagnosticClass = if (!entry.param_in_class) .EarlyError else .Normal;
                _.report_diag(_.ctx, file, pos, entry.end_pos, 1206, diag_class);
            }
        }
    }
}
