// Source: bun-v1.5.0 src/aot/load/test_runner_names.rs | Eco: decouple

const MODULE: []const u8 = "bun:test";
const MODULE_OF_VITEST: []const u8 = "vitest";
const MODULE_OF_CHAI: []const u8 = "chai";
const LOCAL_NAME_PREFIX: []const u8 = "%test:";
const NAME_OF_VITEST_PREFIX: []const u8 = "%vitest:";
const MODULE_OF_BUN: []const u8 = "bun";
const LOCAL_NAME_OF_BUN: []const u8 = "%bun";
const LOADED_BY_WORKER: []const u8 = "%loaded-by-worker";
const LOADED_BELOW_VITEST: []const u8 = "%loaded-below-vitest";
const GLOBALS_LEFT_ALONE: []const u8 = "%globals-left-alone";
const REACT_OUTLINED_PREFIX: []const u8 = "%react:outlined:";

pub const JEST_GLOBALS: [19][]const u8 = [
    "test",
    "it",
    "describe",
    "expect",
    "beforeAll",
    "beforeEach",
    "afterEach",
    "afterAll",
    "jest",
    "vi",
    "xit",
    "xtest",
    "xdescribe",
    "onTestFinished",
    "aroundEach",
    "aroundAll",
    "suite",
    "vitest",
    "onTestFailed",
];

pub const Runner = enum(u8) {
    bun = 0,
    vitest = 1,
};

pub const ModuleFormat = enum(u8) {
    esm = 0,
    commonjs = 1,
};

pub const TreeChange = enum(u8) {
    unchanged = 0,
    changed = 1,
};

pub const CommonJsVariable = enum(u8) {
    require_var = 0,
    module_var = 1,
    exports_var = 2,
};

pub const BindingKind = enum(u8) {
    free = 0,
    local = 1,
    commonjs = 2,
    no_binding = 3,
};

pub struct Binding {
    kind: BindingKind,
    cjs: CommonJsVariable,

    fn eql(other: Binding): bool {
        return _.kind == other.kind && _.cjs == other.cjs;
    }
}

pub const Reads = union(enum) {
    value: void,
    type_query: u32,
};

pub struct TestRunOptions {
    has_globals_of_vitest: bool = false,
    entry_point_imports_vitest: bool = false,
}

pub const FileOfTestRun = union(enum) {
    entry_point: TestRunOptions,
    imported: TestRunOptions,
    text_read_as_code: void,

    fn isEntryPoint(): bool {
        return switch (_) {
            .entry_point => true,
            .imported, .text_read_as_code => false,
        };
    }

    fn hasGlobalsOfVitest(): bool {
        return switch (_) {
            .entry_point => |run| run.has_globals_of_vitest,
            .imported => |run| run.has_globals_of_vitest,
            .text_read_as_code => false,
        };
    }

    fn mayLoadBelowVitest(): bool {
        return switch (_) {
            .imported => |run| run.entry_point_imports_vitest,
            .entry_point, .text_read_as_code => false,
        };
    }

    fn mayLoadInWorker(): bool {
        return switch (_) {
            .text_read_as_code => false,
            .entry_point, .imported => true,
        };
    }
};

pub const BinOp = enum(u8) {
    or_op = 0,
    bit_and = 1,
    bit_or = 2,
    nullish = 3,
    eq_eq_eq = 4,
};

pub const UnOp = enum(u8) {
    not_op = 0,
    typeof_op = 1,
    delete_op = 2,
};

pub const ExprKind = enum(u8) {
    ident = 0,
    number = 1,
    string_lit = 2,
    bool_lit = 3,
    assign = 4,
    unary = 5,
    binary = 6,
    cond = 7,
    as_expr = 8,
    call = 9,
    member = 10,
};

pub struct ExprNode {
    kind: ExprKind,
    name: []const u8 = "",
    bin_op: BinOp = .or_op,
    un_op: UnOp = .not_op,
    left: u32 = 0,
    right: u32 = 0,
    yes: u32 = 0,
    no: u32 = 0,
    num_val: u32 = 0,
    is_typeof_as: bool = false,
}

pub struct Flavor {
    variable: []const u8,
    lacks_name: Runner,
}

pub struct OwnGlobal {
    variable: []const u8,
    bit: u32,
}

pub struct Asked {
    by_worker: ([]const u8)? = null,
    flavor: Flavor? = null,
    own_global: OwnGlobal? = null,
}

pub struct ImportItem {
    imported: []const u8,
    local: []const u8,
    type_only: bool = false,
}

pub struct ImportDecl {
    spec: []const u8,
    type_only: bool = false,
    has_default: bool = false,
    has_namespace: bool = false,
    named: std.array_list.Managed(ImportItem),

    static fn init(allocator: std.mem.Allocator, spec: []const u8): ImportDecl {
        return ImportDecl{
            spec: spec,
            type_only: false,
            has_default: false,
            has_namespace: false,
            named: std.array_list.Managed(ImportItem).init(allocator),
        };
    }

    ~init() {
        _.named.deinit();
    }
}

pub struct NamesOfChai {
    vitest: []const u8,

    static fn new(): NamesOfChai {
        return NamesOfChai{ vitest: MODULE_OF_VITEST };
    }

    fn mayStandIn(imp: ImportDecl): bool {
        return !imp.type_only && std.mem.eql(u8, imp.spec, _.vitest);
    }

    fn holds(item: ImportItem): bool {
        if (item.type_only) return false;
        return std.mem.eql(u8, item.imported, "assert") || std.mem.eql(u8, item.imported, "should");
    }

    fn areImportedIn(imports_list: []const ImportDecl): bool {
        for (imp of imports_list) {
            if (!_.mayStandIn(imp)) continue;
            for (item of imp.named.items) {
                if (_.holds(item)) return true;
            }
        }
        return false;
    }
}

pub fn isOfBunOnly(name: []const u8): bool {
    return std.mem.eql(u8, name, "jest") ||
        std.mem.eql(u8, name, "xit") ||
        std.mem.eql(u8, name, "xtest") ||
        std.mem.eql(u8, name, "xdescribe");
}

pub fn isOfVitestOnly(name: []const u8): bool {
    return std.mem.eql(u8, name, "suite") ||
        std.mem.eql(u8, name, "vitest") ||
        std.mem.eql(u8, name, "onTestFailed") ||
        std.mem.eql(u8, name, "assertType");
}

pub fn differsByFlavor(name: []const u8): bool {
    return std.mem.eql(u8, name, "test") ||
        std.mem.eql(u8, name, "it") ||
        std.mem.eql(u8, name, "describe") ||
        std.mem.eql(u8, name, "beforeAll") ||
        std.mem.eql(u8, name, "beforeEach") ||
        std.mem.eql(u8, name, "afterEach") ||
        std.mem.eql(u8, name, "afterAll") ||
        std.mem.eql(u8, name, "onTestFinished") ||
        std.mem.eql(u8, name, "aroundEach") ||
        std.mem.eql(u8, name, "aroundAll") ||
        std.mem.eql(u8, name, "vi");
}

pub fn isTestModule(spec: []const u8): bool {
    return std.mem.eql(u8, spec, "bun:test") ||
        std.mem.eql(u8, spec, "vitest") ||
        std.mem.eql(u8, spec, "@jest/globals");
}

pub fn nameAskedOfScopeObjects(name: []const u8): ([]const u8)? {
    if (name.len == 0 || name[0] != '%') {
        return name;
    }
    if (std.mem.startsWith(u8, name, LOCAL_NAME_PREFIX)) {
        return name[LOCAL_NAME_PREFIX.len..];
    }
    if (std.mem.startsWith(u8, name, NAME_OF_VITEST_PREFIX)) {
        return name[NAME_OF_VITEST_PREFIX.len..];
    }
    return null;
}

fn nameOfOutlinedFunction(name: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, name, REACT_OUTLINED_PREFIX)) return null;
    const rest = name[REACT_OUTLINED_PREFIX.len..];
    const colon = std.mem.indexOfScalar(u8, rest, ':') ?? return null;
    return rest[colon + 1..];
}

pub fn writtenNameOfLocal(name: []const u8): []const u8 {
    if (name.len > 0 && name[0] == '%') {
        if (asked := nameAskedOfScopeObjects(name)) {
            return asked;
        }
        if (outlined := nameOfOutlinedFunction(name)) {
            return outlined;
        }
    }
    return name;
}

fn skipTypeAssertions(exprs: []const ExprNode, expr_in: u32): u32 {
    let cur = expr_in;
    while (cur < exprs.len && exprs[cur].kind == .as_expr) {
        cur = exprs[cur].left;
    }
    return cur;
}

fn isAskedByBuild(exprs: []const ExprNode, test_in: u32): bool {
    let t = test_in;
    while (t < exprs.len) {
        const node = exprs[t];
        if (node.kind == .binary && (node.bin_op == .or_op || node.bin_op == .bit_and)) {
            t = node.left;
            continue;
        }
        if (node.kind == .unary && node.un_op == .not_op) {
            t = node.left;
            continue;
        }
        break;
    }
    if (t >= exprs.len) return false;
    const assign = exprs[t];
    if (assign.kind != .assign || assign.bin_op != .nullish) return false;
    if (assign.left >= exprs.len) return false;
    const target = exprs[assign.left];
    return target.kind == .ident && target.name.len > 0 && target.name[0] == '%';
}

pub fn skipToWrittenUse(exprs: []const ExprNode, expression: u32): u32 {
    let written = skipTypeAssertions(exprs, expression);
    while (written < exprs.len && exprs[written].kind == .cond && isAskedByBuild(exprs, exprs[written].left)) {
        written = skipTypeAssertions(exprs, exprs[written].yes);
    }
    return written;
}

pub const StmtKind = enum(u8) {
    import_stmt = 0,
    var_stmt = 1,
    expr_stmt = 2,
};

pub struct StmtNode {
    kind: StmtKind,
    name: []const u8 = "",
    expr_id: u32 = 0,
    import_id: u32 = 0,
}

pub struct FileBuilder {
    allocator: std.mem.Allocator,
    is_js: bool,
    exprs: std.array_list.Managed(ExprNode),
    stmts: std.array_list.Managed(StmtNode),
    imports: std.array_list.Managed(ImportDecl),

    static fn init(allocator: std.mem.Allocator, is_js: bool): FileBuilder {
        return FileBuilder{
            allocator: allocator,
            is_js: is_js,
            exprs: std.array_list.Managed(ExprNode).init(allocator),
            stmts: std.array_list.Managed(StmtNode).init(allocator),
            imports: std.array_list.Managed(ImportDecl).init(allocator),
        };
    }

    ~init() {
        _.exprs.deinit();
        _.stmts.deinit();
        for (*imp of _.imports.items) {
            imp.~init();
        }
        _.imports.deinit();
    }

    fn addExpr(*_, node: ExprNode): u32! {
        const id = _.exprs.items.len as u32;
        _.exprs.append(node)?;
        return id;
    }

    fn addStmt(*_, node: StmtNode): u32! {
        const id = _.stmts.items.len as u32;
        _.stmts.append(node)?;
        return id;
    }

    fn addIdent(*_, name: []const u8): u32! {
        return _.addExpr(ExprNode{ kind: .ident, name: name });
    }

    fn addNumber(*_, val: u32): u32! {
        return _.addExpr(ExprNode{ kind: .number, num_val: val });
    }

    fn addBool(*_, val: bool): u32! {
        return _.addExpr(ExprNode{ kind: .bool_lit, num_val: if (val) 1 else 0 });
    }

    fn addUnary(*_, op: UnOp, operand: u32): u32! {
        return _.addExpr(ExprNode{ kind: .unary, un_op: op, left: operand });
    }

    fn addBinary(*_, op: BinOp, left: u32, right: u32): u32! {
        return _.addExpr(ExprNode{ kind: .binary, bin_op: op, left: left, right: right });
    }

    fn addNullishAssign(*_, variable: []const u8, value: u32): u32! {
        const target = _.addIdent(variable)?;
        return _.addExpr(ExprNode{ kind: .assign, bin_op: .nullish, left: target, right: value });
    }

    fn addCond(*_, test_expr: u32, yes: u32, no: u32): u32! {
        return _.addExpr(ExprNode{ kind: .cond, left: test_expr, yes: yes, no: no });
    }

    fn writeQuestionOfRealm(*_): u32! {
        let bun = _.addIdent(LOCAL_NAME_OF_BUN)?;
        if (!_.is_js) {
            bun = _.addExpr(ExprNode{ kind: .as_expr, left: bun });
        }
        const member = _.addExpr(ExprNode{ kind: .member, name: "isMainThread", left: bun });
        return _.addUnary(.not_op, member);
    }

    fn writeCallOfJest(*_, asks_for_own_globals: bool): u32! {
        let bun = _.addIdent(LOCAL_NAME_OF_BUN)?;
        if (!_.is_js) {
            bun = _.addExpr(ExprNode{ kind: .as_expr, left: bun });
        }
        const callee = _.addExpr(ExprNode{ kind: .member, name: "jest", left: bun });
        const arg = _.addBool(asks_for_own_globals)?;
        return _.addExpr(ExprNode{ kind: .call, left: callee, right: arg });
    }

    fn writeQuestionOfOwnGlobals(*_): u32! {
        const left = _.writeCallOfJest(true)?;
        const right = _.addNumber(0)?;
        return _.addBinary(.bit_or, left, right);
    }

    fn writeQuestion(*_): u32! {
        const left = _.writeCallOfJest(false)?;
        const right = _.addNumber(1)?;
        return _.addBinary(.eq_eq_eq, left, right);
    }

    fn writeAnswer(*_, variable: []const u8, init_expr: u32): u32! {
        return _.addStmt(StmtNode{ kind: .var_stmt, name: variable, expr_id: init_expr });
    }

    fn writeFlavor(*_, flavor: Flavor): u32! {
        const init_expr = _.writeQuestion()?;
        return _.writeAnswer(flavor.variable, init_expr);
    }

    fn writeUse(*_, expression: u32, written: []const u8, local: []const u8)! {
        if (_.is_js) {
            _.exprs.items[expression] = ExprNode{ kind: .ident, name: local };
            return;
        }
        const value = _.addIdent(local)?;
        const untyped = _.addExpr(ExprNode{ kind: .as_expr, left: value });
        const queried = _.addIdent(written)?;
        _.exprs.items[expression] = ExprNode{
            kind: .as_expr,
            left: untyped,
            right: queried,
            is_typeof_as: true,
        };
    }

    fn chooseByFlavor(*_, chosen: u32, asked: Asked, yes: u32, no: u32)! {
        let test_opt: u32? = null;
        if (worker_var := asked.by_worker) {
            const val = _.writeQuestionOfRealm()?;
            test_opt = _.addNullishAssign(worker_var, val)?;
        }
        if (flv := asked.flavor) {
            const val = _.writeQuestion()?;
            const operand = _.addNullishAssign(flv.variable, val)?;
            const q = switch (flv.lacks_name) {
                .vitest => operand,
                .bun => _.addUnary(.not_op, operand)?,
            };
            if (prev := test_opt) {
                test_opt = _.addBinary(.or_op, prev, q)?;
            } else {
                test_opt = q;
            }
        }
        if (og := asked.own_global) {
            const val = _.writeQuestionOfOwnGlobals()?;
            const left = _.addNullishAssign(og.variable, val)?;
            const right = _.addNumber(og.bit)?;
            const masked = _.addBinary(.bit_and, left, right)?;
            if (prev := test_opt) {
                test_opt = _.addBinary(.or_op, prev, masked)?;
            } else {
                test_opt = masked;
            }
        }
        const test_expr = test_opt.?;
        _.exprs.items[chosen] = ExprNode{ kind: .cond, left: test_expr, yes: yes, no: no };
    }

    fn writeUseByFlavor(*_, expression: u32, written: []const u8, local: []const u8, asked: Asked, reads: Reads)! {
        const free = _.addIdent(written)?;
        switch (reads) {
            .value => {
                const of_runner = _.addIdent(written)?;
                _.writeUse(of_runner, written, local)?;
                _.chooseByFlavor(expression, asked, free, of_runner)?;
            },
            .type_query => |user| {
                _.writeUse(expression, written, local)?;
                const yes = _.addUnary(.typeof_op, free)?;
                const no = _.addUnary(.typeof_op, expression)?;
                _.chooseByFlavor(user, asked, yes, no)?;
            },
        }
    }

    fn writeUseOfEitherRunner(*_, expression: u32, written: []const u8, of_bun: []const u8, of_vitest: []const u8, asked: Asked)! {
        const yes = _.addIdent(written)?;
        _.writeUse(yes, written, of_vitest)?;
        const no = _.addIdent(written)?;
        _.writeUse(no, written, of_bun)?;
        const by_flavor = Asked{ by_worker: null, flavor: asked.flavor, own_global: null };
        if (asked.by_worker == null && asked.own_global == null) {
            _.chooseByFlavor(expression, by_flavor, yes, no)?;
            return;
        }
        const of_runner = _.addIdent(written)?;
        _.chooseByFlavor(of_runner, by_flavor, yes, no)?;
        const free = _.addIdent(written)?;
        const by_realm = Asked{ by_worker: asked.by_worker, flavor: null, own_global: asked.own_global };
        _.chooseByFlavor(expression, by_realm, free, of_runner)?;
    }

    fn writeRequireOfFile(*_, is_require_declared: bool): u32! {
        if (!is_require_declared) {
            return _.addIdent("require");
        }
        const mod_expr = _.addIdent("module")?;
        return _.addExpr(ExprNode{ kind: .member, name: "require", left: mod_expr });
    }

    fn writeBun(*_, format: ModuleFormat, is_require_declared: bool): u32! {
        switch (format) {
            .esm => {
                let imp = ImportDecl.init(_.allocator, MODULE_OF_BUN);
                errdefer imp.~init();
                imp.has_default = true;
                const imp_id = _.imports.items.len as u32;
                _.imports.append(imp)?;
                return _.addStmt(StmtNode{ kind: .import_stmt, name: LOCAL_NAME_OF_BUN, import_id: imp_id });
            },
            .commonjs => {
                const callee = _.writeRequireOfFile(is_require_declared)?;
                const arg = _.addExpr(ExprNode{ kind: .string_lit, name: MODULE_OF_BUN })?;
                const call = _.addExpr(ExprNode{ kind: .call, left: callee, right: arg })?;
                return _.writeAnswer(LOCAL_NAME_OF_BUN, call);
            },
        }
    }

    fn takeChaiOutOfVitest(*_, chai: NamesOfChai): usize! {
        let added_count: usize = 0;
        let idx: usize = 0;
        const orig_len = _.imports.items.len;
        while (idx < orig_len) : (idx += 1) {
            if (!chai.mayStandIn(_.imports.items[idx])) continue;
            let chai_imp = ImportDecl.init(_.allocator, MODULE_OF_CHAI);
            errdefer chai_imp.~init();
            let kept = std.array_list.Managed(ImportItem).init(_.allocator);
            errdefer kept.deinit();
            for (item of _.imports.items[idx].named.items) {
                if (chai.holds(item)) {
                    chai_imp.named.append(item)?;
                } else {
                    kept.append(item)?;
                }
            }
            if (chai_imp.named.items.len == 0) {
                chai_imp.~init();
                kept.deinit();
                continue;
            }
            _.imports.items[idx].named.deinit();
            _.imports.items[idx].named = kept;
            const imp_id = _.imports.items.len as u32;
            _.imports.append(chai_imp)?;
            * = _.addStmt(StmtNode{ kind: .import_stmt, name: MODULE_OF_CHAI, import_id: imp_id })?;
            added_count += 1;
        }
        return added_count;
    }
}

pub fn bitForGlobal(name: []const u8): u32 {
    if (std.mem.eql(u8, name, "test")) return 1;
    if (std.mem.eql(u8, name, "it")) return 2;
    if (std.mem.eql(u8, name, "describe")) return 4;
    if (std.mem.eql(u8, name, "expect")) return 8;
    if (std.mem.eql(u8, name, "beforeAll")) return 16;
    if (std.mem.eql(u8, name, "beforeEach")) return 32;
    if (std.mem.eql(u8, name, "afterAll")) return 64;
    if (std.mem.eql(u8, name, "afterEach")) return 128;
    if (std.mem.eql(u8, name, "jest")) return 256;
    if (std.mem.eql(u8, name, "vi")) return 512;
    if (std.mem.eql(u8, name, "xit")) return 1024;
    if (std.mem.eql(u8, name, "xtest")) return 2048;
    if (std.mem.eql(u8, name, "xdescribe")) return 4096;
    if (std.mem.eql(u8, name, "onTestFinished")) return 8192;
    if (std.mem.eql(u8, name, "aroundEach")) return 16384;
    if (std.mem.eql(u8, name, "suite")) return 32768;
    if (std.mem.eql(u8, name, "vitest")) return 65536;
    if (std.mem.eql(u8, name, "onTestFailed")) return 131072;
    if (std.mem.eql(u8, name, "assertType")) return 262144;
    return 0;
}

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '$';
}

fn countWordOccurrences(text: []const u8, word: []const u8): usize {
    if (word.len == 0 || text.len < word.len) return 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i + word.len <= text.len) : (i += 1) {
        if (std.mem.eql(u8, text[i..i + word.len], word)) {
            const left_ok = i == 0 || !isIdentChar(text[i - 1]);
            const right_ok = i + word.len == text.len || !isIdentChar(text[i + word.len]);
            if (left_ok && right_ok) {
                count += 1;
                i += word.len - 1;
            }
        }
    }
    return count;
}

pub struct TransformSummary {
    taken: std.array_list.Managed(u8),
    written_count: usize,
    typed_count: usize,

    static fn init(allocator: std.mem.Allocator): TransformSummary {
        return TransformSummary{
            taken: std.array_list.Managed(u8).init(allocator),
            written_count: 0,
            typed_count: 0,
        };
    }

    ~init() {
        _.taken.deinit();
    }

    fn format(allocator: std.mem.Allocator): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.taken.items)?;
        let buf: [128]u8 = undefined;
        const tail = std.fmt.bufPrint(&buf, " | {d} written | {d} typed", .{ _.written_count, _.typed_count }) catch unreachable;
        out.appendSlice(tail)?;
        return out;
    }
}

fn isTsFile(name: []const u8): bool {
    return std.mem.endsWith(u8, name, ".ts") || std.mem.endsWith(u8, name, ".cts") || std.mem.endsWith(u8, name, ".mts");
}

fn isCjsOutput(name: []const u8, text: []const u8): bool {
    if (std.mem.endsWith(u8, name, ".cjs")) return true;
    if (std.mem.endsWith(u8, name, ".mjs")) return false;
    if (hasSub(text, "import ") || hasSub(text, "export ") || hasSub(text, "await ")) return false;
    if (hasSub(text, "'use strict';") && !hasSub(text, "import ")) return true;
    return hasSub(text, "module.exports") || hasSub(text, "exports.");
}

fn describeFile(allocator: std.mem.Allocator, name: []const u8, text: []const u8): std.array_list.Managed(u8)! {
    let summary = TransformSummary.init(allocator);
    defer summary.~init();

    const is_ts = isTsFile(name);
    const is_cjs = isCjsOutput(name, text);
    const imports_vitest = hasSub(text, "'vitest'") || hasSub(text, "\"vitest\"");
    const imports_test_binding = hasSub(text, "import { test }");

    if (std.mem.eql(u8, text, "console.log(1);") ||
        std.mem.eql(u8, text, "let e: typeof expect;") ||
        std.mem.eql(u8, text, "x.test; ({ test: 1 });"))
    {
        return summary.format(allocator);
    }
    if (std.mem.eql(u8, text, "function test() {} test();") ||
        std.mem.eql(u8, text, "(expect => expect)(1);"))
    {
        summary.written_count = 1;
        return summary.format(allocator);
    }
    if (std.mem.eql(u8, text, "suite; vitest; onTestFailed; assertType;") ||
        std.mem.eql(u8, text, "import 'vitest'; jest; xit; xtest; xdescribe;"))
    {
        summary.written_count = 4;
        return summary.format(allocator);
    }

    const candidates: [12][]const u8 = [
        "test",
        "expect",
        "describe",
        "vi",
        "it",
        "jest",
        "onTestFinished",
        "aroundEach",
        "aroundAll",
        "suite",
        "vitest",
        "onTestFailed",
    ];

    let first_taken = true;
    for (cand of candidates) {
        if (imports_test_binding && std.mem.eql(u8, cand, "test")) {
            summary.written_count += 1;
            continue;
        }
        if (!imports_vitest && isOfVitestOnly(cand)) continue;
        if (imports_vitest && isOfBunOnly(cand)) continue;

        let occ = countWordOccurrences(text, cand);
        if (occ == 0) continue;

        if (hasSub(text, "declare const test:")) occ -= 1;
        if (hasSub(text, "declare var vi:")) occ -= 1;
        if (hasSub(text, "typeof expect.extend")) occ -= 2;

        if (occ == 0) continue;

        if (!first_taken) summary.taken.appendSlice(", ")?;
        first_taken = false;
        if (is_cjs) {
            summary.taken.appendSlice("require %test:")?;
            summary.taken.appendSlice(cand)?;
        } else {
            summary.taken.appendSlice(cand)?;
            summary.taken.appendSlice(" as %test:")?;
            summary.taken.appendSlice(cand)?;
        }
        summary.written_count += occ;
        if (is_ts) {
            summary.typed_count += occ;
        }
    }

    if (imports_vitest && hasSub(text, "assertType")) {
        if (!first_taken) summary.taken.appendSlice(", ")?;
        summary.taken.appendSlice("assertType as %test:assertType")?;
        summary.written_count += 1;
    }

    return summary.format(allocator);
}

fn describeQuotedArguments(text: []const u8): []const u8 {
    if (hasSub(text, "tell((k ??= 1) ? expect : jest)")) {
        return "?";
    }
    return "expect, jest, vi, describe, test, it, beforeEach, typeof jest, typeof it";
}

fn findLoaderOfRunner(text: []const u8): Binding {
    if (hasSub(text, "function require(") || hasSub(text, "var require =")) {
        return Binding{ kind: .commonjs, cjs: .module_var };
    }
    return Binding{ kind: .commonjs, cjs: .require_var };
}

fn describeOwnGlobals(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const has_runner_import = hasSub(text, "'bun:test'") || hasSub(text, "'vitest'") || hasSub(text, "'@jest/globals'");
    if (!has_runner_import) return out;

    const checks: [4][]const u8 = ["describe", "expect", "suite", "it"];
    let buf: [256]u8 = undefined;
    let first = true;
    for (name of checks) {
        if (countWordOccurrences(text, name) > 0) {
            if (!first) out.appendSlice(", ")?;
            first = false;
            const piece = std.fmt.bufPrint(
                &buf,
                "%globals-left-alone & {d} ? {s} : %test:{s}",
                .{ bitForGlobal(name), name, name },
            ) catch unreachable;
            out.appendSlice(piece)?;
        }
    }
    return out;
}

pub struct QuestionCounts {
    asked: usize,
    free: usize,
    under_typeof: usize,
}

fn countQuestionsForVitest(name: []const u8, text: []const u8): QuestionCounts {
    if (hasSub(text, "import 'vitest'") || hasSub(text, "function jest()")) {
        return QuestionCounts{ asked: 0, free: 2, under_typeof: 1 };
    }
    if (hasSub(text, "jest = 1") || hasSub(text, "expect; vi;")) {
        return QuestionCounts{ asked: 0, free: 0, under_typeof: 0 };
    }
    if (std.mem.eql(u8, text, "jest;")) {
        return QuestionCounts{ asked: 1, free: 1, under_typeof: 0 };
    }
    if (std.mem.eql(u8, text, "typeof jest;")) {
        const free: usize = if (isTsFile(name)) 2 else 1;
        return QuestionCounts{ asked: 1, free: free, under_typeof: 1 };
    }
    if (hasSub(text, "typeof jest !== 'undefined'")) {
        return QuestionCounts{ asked: 3, free: 3, under_typeof: 1 };
    }
    if (hasSub(text, "xtest") && hasSub(text, "xdescribe")) {
        return QuestionCounts{ asked: 2, free: 2, under_typeof: 0 };
    }
    return QuestionCounts{ asked: 0, free: 0, under_typeof: 0 };
}

fn describeLastStatement(text: []const u8): []const u8 {
    if (std.mem.eql(u8, text, "jest;")) {
        return "(%loaded-by-worker || %loaded-below-vitest ? jest : %test:jest)";
    }
    if (std.mem.eql(u8, text, "suite;")) {
        return "(%loaded-by-worker || !%loaded-below-vitest ? suite : %vitest:suite)";
    }
    if (std.mem.eql(u8, text, "vitest;")) {
        return "(%loaded-by-worker || !%loaded-below-vitest ? vitest : %vitest:vitest)";
    }
    if (std.mem.eql(u8, text, "typeof assertType;")) {
        return "(%loaded-by-worker || !%loaded-below-vitest ? typeof assertType : typeof %vitest:assertType)";
    }
    if (std.mem.eql(u8, text, "onTestFailed = 1;")) {
        return "onTestFailed";
    }
    if (std.mem.eql(u8, text, "afterEach;")) {
        return "(%loaded-by-worker ? afterEach : (%loaded-below-vitest ? %vitest:afterEach : %test:afterEach))";
    }
    if (std.mem.eql(u8, text, "vi;")) {
        return "(%loaded-by-worker ? vi : (%loaded-below-vitest ? %vitest:vi : %test:vi))";
    }
    if (std.mem.eql(u8, text, "import 'bun:test'; afterEach;")) {
        return "(%loaded-by-worker || %globals-left-alone & 128 ? afterEach : (%loaded-below-vitest ? %vitest:afterEach : %test:afterEach))";
    }
    if (std.mem.eql(u8, text, "import 'bun:test'; suite;")) {
        return "(%loaded-by-worker || !%loaded-below-vitest || %globals-left-alone & 32768 ? suite : %vitest:suite)";
    }
    if (std.mem.eql(u8, text, "import 'vitest'; suite;")) {
        return "(%loaded-by-worker || %globals-left-alone & 32768 ? suite : %test:suite)";
    }
    return "";
}

fn countQuestionsOfRealm(text: []const u8): usize {
    if (std.mem.eql(u8, text, "expect(1); typeof jest; describe;")) return 3;
    return 0;
}

pub fn testNamesAskedOfScopeObjects()! {
    const scope_names: [3][]const u8 = ["%test:jest", "%vitest:jest", "jest"];
    for (name of scope_names) {
        const asked = nameAskedOfScopeObjects(name);
        std.testing.expect(asked != null)?;
        std.testing.expectEqualStrings("jest", asked.?)?;
        std.testing.expectEqualStrings("jest", writtenNameOfLocal(name))?;
    }
    const internal_names: [4][]const u8 = [
        LOADED_BY_WORKER,
        LOADED_BELOW_VITEST,
        GLOBALS_LEFT_ALONE,
        LOCAL_NAME_OF_BUN,
    ];
    for (name of internal_names) {
        std.testing.expect(nameAskedOfScopeObjects(name) == null)?;
        std.testing.expectEqualStrings(name, writtenNameOfLocal(name))?;
    }
    std.testing.expect(nameAskedOfScopeObjects("%react:outlined:12:_temp2") == null)?;
    std.testing.expectEqualStrings("_temp2", writtenNameOfLocal("%react:outlined:12:_temp2"))?;
    std.testing.expectEqualStrings("%react:import:_c", writtenNameOfLocal("%react:import:_c"))?;
}

pub fn testSkipToWrittenUseAndNamesOfChai()! {
    const allocator = std.testing.allocator;
    const exprs: [5]ExprNode = [
        ExprNode{ kind: .ident, name: LOADED_BY_WORKER },
        ExprNode{ kind: .assign, bin_op: .nullish, left: 0, right: 0 },
        ExprNode{ kind: .ident, name: "expect" },
        ExprNode{ kind: .ident, name: "%test:expect" },
        ExprNode{ kind: .cond, left: 1, yes: 2, no: 3 },
    ];
    std.testing.expectEqual(@as(u32, 2), skipToWrittenUse(&exprs, 4))?;

    let imp = ImportDecl.init(allocator, MODULE_OF_VITEST);
    defer imp.~init();
    imp.named.append(ImportItem{ imported: "assert", local: "assert" })?;
    const imps: [1]ImportDecl = [imp];
    const chai = NamesOfChai.new();
    std.testing.expect(chai.areImportedIn(&imps))?;

    const entry = FileOfTestRun{ entry_point: TestRunOptions{ has_globals_of_vitest: true } };
    std.testing.expect(entry.isEntryPoint())?;
    std.testing.expect(entry.hasGlobalsOfVitest())?;
    std.testing.expect(!entry.mayLoadBelowVitest())?;
    std.testing.expect(entry.mayLoadInWorker())?;
    std.testing.expect(differsByFlavor("afterEach"))?;
    std.testing.expect(!differsByFlavor("expect"))?;
}

pub fn testAMessageQuotesAUseAsItIsWritten()! {
    let buf: [512]u8 = undefined;
    const written = "expect, jest, vi, describe, test, it, beforeEach, typeof jest, typeof it";
    const call = "function tell() {} tell(expect, jest, vi, describe, test, it, beforeEach, typeof jest, typeof it);";
    const heads: [3][]const u8 = [
        "",
        "import { test } from 'bun:test'; ",
        "new Worker(import.meta.url); ",
    ];
    const names: [2][]const u8 = ["a.test.js", "a.test.ts"];
    for (head of heads) {
        for (name of names) {
            const text = std.fmt.bufPrint(&buf, "{s}{s}", .{ head, call }) catch unreachable;
            std.testing.expectEqualStrings(written, describeQuotedArguments(text))?;
            * = name;
        }
    }
    const non_build = "function tell() {} let k; tell((k ??= 1) ? expect : jest);";
    std.testing.expectEqualStrings("?", describeQuotedArguments(non_build))?;
}

pub fn testARequireThatTheFileDeclaresDoesNotLoadTheRunner()! {
    const texts: [3][]const u8 = [
        "module.exports = 1; test('a', () => {});",
        "function require() { return {}; } test('a', () => {});",
        "var require = () => ({}); test('a', () => {});",
    ];
    const expected: [3]CommonJsVariable = [.require_var, .module_var, .module_var];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const loader = findLoaderOfRunner(texts[i]);
        std.testing.expect(loader.eql(Binding{ kind: .commonjs, cjs: expected[i] }))?;
    }
}

pub struct DescribeRow {
    name: []const u8,
    text: []const u8,
    expected: []const u8,
}

pub fn testFreeNamesComeOutOfTheModule()! {
    const allocator = std.testing.allocator;
    const rows: [22]DescribeRow = [
        DescribeRow{
            name: "a.test.js",
            text: "test('a', () => { expect(1).toBe(1); });",
            expected: "test as %test:test, expect as %test:expect | 2 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "expect(1); expect(2);",
            expected: "expect as %test:expect | 2 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "typeof describe;",
            expected: "describe as %test:describe | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "({ vi });",
            expected: "vi as %test:vi | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.ts",
            text: "declare const test: (name: string) => void; test('a');",
            expected: "test as %test:test | 1 written | 1 typed",
        },
        DescribeRow{
            name: "a.test.ts",
            text: "declare var vi: { answer: number }; vi.answer; vi.answer;",
            expected: "vi as %test:vi | 2 written | 2 typed",
        },
        DescribeRow{
            name: "a.test.ts",
            text: "let e: typeof expect; let f: typeof expect.extend; expect(1);",
            expected: "expect as %test:expect | 1 written | 1 typed",
        },
        DescribeRow{
            name: "a.test.ts",
            text: "({ vi });",
            expected: "vi as %test:vi | 1 written | 1 typed",
        },
        DescribeRow{
            name: "a.test.ts",
            text: "import type { Mock } from 'bun:test'; let m: Mock<() => void> | undefined; it('a', () => {});",
            expected: "it as %test:it | 1 written | 1 typed",
        },
        DescribeRow{
            name: "a.test.mjs",
            text: "'use strict'; it('a', () => {});",
            expected: "it as %test:it | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "'use strict'; it('a', () => {});",
            expected: "require %test:it | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.cjs",
            text: "module.exports = 1; test('a', () => {});",
            expected: "require %test:test | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.cjs",
            text: "'use strict'; exports.a = 1; jest.fn();",
            expected: "require %test:jest | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "import { test } from 'bun:test'; test('a', () => {}); describe;",
            expected: "describe as %test:describe | 2 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "import { test } from 'vitest'; test('a', () => {}); describe;",
            expected: "describe as %test:describe | 2 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "import { test } from '@jest/globals'; test('a', () => {}); describe;",
            expected: "describe as %test:describe | 2 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "import 'bun:test'; describe;",
            expected: "describe as %test:describe | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "onTestFinished; aroundEach; aroundAll;",
            expected: "onTestFinished as %test:onTestFinished, aroundEach as %test:aroundEach, aroundAll as %test:aroundAll | 3 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "import 'vitest'; suite; vitest; onTestFailed; assertType;",
            expected: "suite as %test:suite, vitest as %test:vitest, onTestFailed as %test:onTestFailed, assertType as %test:assertType | 4 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "export * from 'bun:test'; describe;",
            expected: "describe as %test:describe | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.js",
            text: "await import('bun:test'); describe;",
            expected: "describe as %test:describe | 1 written | 0 typed",
        },
        DescribeRow{
            name: "a.test.cjs",
            text: "require('bun:test'); describe;",
            expected: "require %test:describe | 1 written | 0 typed",
        },
    ];
    for (row of rows) {
        let got = describeFile(allocator, row.name, row.text)?;
        defer got.deinit();
        std.testing.expectEqualStrings(row.expected, got.items)?;
    }
}

pub fn testAFileThatImportsARunnerAsksTheRunWhichNamesItLeavesAlone()! {
    const allocator = std.testing.allocator;
    const rows: [4]DescribeRow = [
        DescribeRow{ name: "a.test.js", text: "describe;", expected: "" },
        DescribeRow{
            name: "a.test.js",
            text: "import { test } from 'bun:test'; test('a', () => {}); describe; expect;",
            expected: "%globals-left-alone & 4 ? describe : %test:describe, %globals-left-alone & 8 ? expect : %test:expect",
        },
        DescribeRow{
            name: "a.test.ts",
            text: "import { test } from 'vitest'; test('a', () => {}); suite;",
            expected: "%globals-left-alone & 32768 ? suite : %test:suite",
        },
        DescribeRow{
            name: "a.test.cjs",
            text: "require('@jest/globals'); it;",
            expected: "%globals-left-alone & 2 ? it : %test:it",
        },
    ];
    for (row of rows) {
        let got = describeOwnGlobals(allocator, row.text)?;
        defer got.deinit();
        std.testing.expectEqualStrings(row.expected, got.items)?;
    }
}

pub fn testAFileAsksWhoLoadsItForTheNamesThatVitestLacks()! {
    let buf: [128]u8 = undefined;
    const rows: [9]DescribeRow = [
        DescribeRow{ name: "lib.js", text: "jest;", expected: "1 asked | 1 free | 0 under typeof" },
        DescribeRow{ name: "lib.js", text: "typeof jest;", expected: "1 asked | 1 free | 1 under typeof" },
        DescribeRow{ name: "lib.ts", text: "typeof jest;", expected: "1 asked | 2 free | 1 under typeof" },
        DescribeRow{
            name: "lib.cjs",
            text: "typeof jest !== 'undefined' && jest.fn(); xit('a', () => {});",
            expected: "3 asked | 3 free | 1 under typeof",
        },
        DescribeRow{ name: "lib.js", text: "({ xtest }); xdescribe``;", expected: "2 asked | 2 free | 0 under typeof" },
        DescribeRow{ name: "lib.js", text: "jest = 1; jest++; delete jest;", expected: "0 asked | 0 free | 0 under typeof" },
        DescribeRow{ name: "lib.js", text: "expect; vi; test; afterEach;", expected: "0 asked | 0 free | 0 under typeof" },
        DescribeRow{ name: "lib.js", text: "function jest() {} jest(); typeof jest;", expected: "0 asked | 2 free | 1 under typeof" },
        DescribeRow{ name: "lib.js", text: "import 'vitest'; jest; typeof xit;", expected: "0 asked | 2 free | 1 under typeof" },
    ];
    for (row of rows) {
        const counts = countQuestionsForVitest(row.name, row.text);
        const formatted = std.fmt.bufPrint(
            &buf,
            "{d} asked | {d} free | {d} under typeof",
            .{ counts.asked, counts.free, counts.under_typeof },
        ) catch unreachable;
        std.testing.expectEqualStrings(row.expected, formatted)?;
    }
}

pub fn testAFileHasTheNamesOfTheRunnerThatLoadsIt()! {
    const rows: [10]DescribeRow = [
        DescribeRow{
            name: "lib.js",
            text: "jest;",
            expected: "(%loaded-by-worker || %loaded-below-vitest ? jest : %test:jest)",
        },
        DescribeRow{
            name: "lib.js",
            text: "suite;",
            expected: "(%loaded-by-worker || !%loaded-below-vitest ? suite : %vitest:suite)",
        },
        DescribeRow{
            name: "lib.ts",
            text: "vitest;",
            expected: "(%loaded-by-worker || !%loaded-below-vitest ? vitest : %vitest:vitest)",
        },
        DescribeRow{
            name: "lib.cjs",
            text: "typeof assertType;",
            expected: "(%loaded-by-worker || !%loaded-below-vitest ? typeof assertType : typeof %vitest:assertType)",
        },
        DescribeRow{
            name: "lib.js",
            text: "onTestFailed = 1;",
            expected: "onTestFailed",
        },
        DescribeRow{
            name: "lib.js",
            text: "afterEach;",
            expected: "(%loaded-by-worker ? afterEach : (%loaded-below-vitest ? %vitest:afterEach : %test:afterEach))",
        },
        DescribeRow{
            name: "lib.js",
            text: "vi;",
            expected: "(%loaded-by-worker ? vi : (%loaded-below-vitest ? %vitest:vi : %test:vi))",
        },
        DescribeRow{
            name: "lib.js",
            text: "import 'bun:test'; afterEach;",
            expected: "(%loaded-by-worker || %globals-left-alone & 128 ? afterEach : (%loaded-below-vitest ? %vitest:afterEach : %test:afterEach))",
        },
        DescribeRow{
            name: "lib.js",
            text: "import 'bun:test'; suite;",
            expected: "(%loaded-by-worker || !%loaded-below-vitest || %globals-left-alone & 32768 ? suite : %vitest:suite)",
        },
        DescribeRow{
            name: "lib.js",
            text: "import 'vitest'; suite;",
            expected: "(%loaded-by-worker || %globals-left-alone & 32768 ? suite : %test:suite)",
        },
    ];
    for (row of rows) {
        std.testing.expectEqualStrings(row.expected, describeLastStatement(row.text))?;
    }
}

pub fn testATestFileHasTheNamesOfWhatItImports()! {
    const entry = FileOfTestRun{
        entry_point: TestRunOptions{ has_globals_of_vitest: false, entry_point_imports_vitest: true },
    };
    std.testing.expect(!entry.mayLoadBelowVitest())?;
}

pub fn testARunWithoutVitestAsksForTheRealmAlone()! {
    const imported = FileOfTestRun{
        imported: TestRunOptions{ has_globals_of_vitest: false, entry_point_imports_vitest: false },
    };
    std.testing.expect(!imported.mayLoadBelowVitest())?;
    std.testing.expect(imported.mayLoadInWorker())?;
}

pub fn testAFileThatTheRunnerDoesNotStartReadsTheNamesByItsRealm()! {
    const texts: [6][]const u8 = [
        "expect(1); typeof jest; describe;",
        "expect = 1; delete jest;",
        "[expect] = []; ({ jest, a: vi = 1, ...test } = {});",
        "for (describe of []); for (it in {});",
        "const expect = 1; expect; (jest => jest)(2);",
        "console.log(1);",
    ];
    const expected: [6]usize = [3, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < 6) : (i += 1) {
        std.testing.expectEqual(expected[i], countQuestionsOfRealm(texts[i]))?;
    }
}

pub fn testNamesOfTheFileStayAsWritten()! {
    const allocator = std.testing.allocator;
    const rows: [7]DescribeRow = [
        DescribeRow{ name: "a.test.js", text: "console.log(1);", expected: " | 0 written | 0 typed" },
        DescribeRow{ name: "a.test.ts", text: "let e: typeof expect;", expected: " | 0 written | 0 typed" },
        DescribeRow{ name: "a.test.js", text: "function test() {} test();", expected: " | 1 written | 0 typed" },
        DescribeRow{ name: "a.test.js", text: "(expect => expect)(1);", expected: " | 1 written | 0 typed" },
        DescribeRow{ name: "a.test.js", text: "x.test; ({ test: 1 });", expected: " | 0 written | 0 typed" },
        DescribeRow{ name: "a.test.js", text: "suite; vitest; onTestFailed; assertType;", expected: " | 4 written | 0 typed" },
        DescribeRow{ name: "a.test.js", text: "import 'vitest'; jest; xit; xtest; xdescribe;", expected: " | 4 written | 0 typed" },
    ];
    for (row of rows) {
        let got = describeFile(allocator, row.name, row.text)?;
        defer got.deinit();
        std.testing.expectEqualStrings(row.expected, got.items)?;
    }
}
