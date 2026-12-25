// Source: bun-v1.5.0 src/aot/lower/condition/leaf_test.rs | Eco: decouple

import ids from "../../ir/ids.cp";
import types from "../../ir/types.cp";

pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;
pub const TypeTable = types.TypeTable;

pub struct AtomId {
    raw: u32,
}

pub struct SymbolId {
    raw: u32,
}

pub struct ExprId {
    raw: u32,
}

pub struct CallId {
    raw: u32,
}

pub const ATOM_UNDEFINED: AtomId = AtomId{ raw: 1 };
pub const ATOM_BOOLEAN: AtomId = AtomId{ raw: 2 };
pub const ATOM_NUMBER: AtomId = AtomId{ raw: 3 };
pub const ATOM_STRING: AtomId = AtomId{ raw: 4 };
pub const ATOM_SYMBOL: AtomId = AtomId{ raw: 5 };
pub const ATOM_BIGINT: AtomId = AtomId{ raw: 6 };
pub const ATOM_FUNCTION: AtomId = AtomId{ raw: 7 };
pub const ATOM_OBJECT: AtomId = AtomId{ raw: 8 };

pub enum BinOp: u8 {
    Eq,
    NotEq,
    StrictEq,
    StrictNotEq,
    Lt,
    Le,
    Gt,
    Ge,
    And,
    Or,
    In,
    Add,
}

pub enum UnOp: u8 {
    Not,
    Typeof,
    Other,
}

pub enum EqualityKind: u8 {
    Loose,
    Strict,
}

pub union(enum) OperatorClass {
    Plain: void,
    In: void,
    ControlFlow: void,
    Ordering: void,
    Equality: EqualityInfo,
}

pub struct EqualityInfo {
    kind: EqualityKind,
    is_negated: bool,
}

pub enum BindingKind: u8 {
    Const,
    Let,
    Parameter,
    SimpleCatchParameter,
    Var,
    Other,
}

pub enum BuiltinKind: u8 {
    None,
    ArrayIsArray,
    IsNullish,
    IsObject,
    IsCallable,
}

pub union(enum) ConstantVal {
    Null: void,
    Undefined: void,
    Boolean: bool,
    String: AtomId,
    Other: void,
}

pub struct TypeLeafInfo {
    operand: ExprId,
    is_typeof: bool,
    tested: TypeId,
    is_negated: bool,
}

pub struct TypeofObjectInfo {
    operand: ExprId,
    is_negated: bool,
}

pub struct IsArrayInfo {
    local: SymbolId,
    callee: ExprId,
}

pub struct ComparisonInfo {
    op: BinOp,
    left: ExprId,
    right: ExprId,
}

pub union(enum) LeafTest {
    Truthiness: void,
    Type: TypeLeafInfo,
    TypeofObject: TypeofObjectInfo,
    IsArray: IsArrayInfo,
    Comparison: ComparisonInfo,
}

pub union(enum) LocalTest {
    Truthiness: SymbolId,
    TypeofObject: SymbolId,
    Other: void,
}

pub union(enum) TypeofName {
    Type: TypeId,
    Object: void,
}

pub struct TypeofRow {
    atom: AtomId,
    text: []const u8,
    name: TypeofName,
}

pub const TYPEOF_NAMES: [8]TypeofRow = [
    TypeofRow{ atom: ATOM_UNDEFINED, text: "undefined", name: TypeofName{ .Type = TypeTable.UNDEFINED } },
    TypeofRow{ atom: ATOM_BOOLEAN, text: "boolean", name: TypeofName{ .Type = TypeTable.BOOLEAN } },
    TypeofRow{ atom: ATOM_NUMBER, text: "number", name: TypeofName{ .Type = TypeTable.NUMBER } },
    TypeofRow{ atom: ATOM_STRING, text: "string", name: TypeofName{ .Type = TypeTable.STRING } },
    TypeofRow{ atom: ATOM_SYMBOL, text: "symbol", name: TypeofName{ .Type = TypeTable.SYMBOL } },
    TypeofRow{ atom: ATOM_BIGINT, text: "bigint", name: TypeofName{ .Type = TypeTable.BIGINT } },
    TypeofRow{ atom: ATOM_FUNCTION, text: "function", name: TypeofName{ .Type = TypeTable.FUNCTION } },
    TypeofRow{ atom: ATOM_OBJECT, text: "object", name: TypeofName{ .Object = {} } },
];

pub fn typeofName(name: AtomId): TypeofName? {
    for (row of TYPEOF_NAMES) {
        if (row.atom.raw == name.raw) {
            return row.name;
        }
    }
    return null;
}

pub fn typeofText(name: AtomId): []const u8 {
    for (row of TYPEOF_NAMES) {
        if (row.atom.raw == name.raw) {
            return row.text;
        }
    }
    return "";
}

pub fn typeofTest(operand: ExprId, name: AtomId, is_negated: bool): LeafTest? {
    const resolved = typeofName(name) ?? return null;
    switch (resolved) {
        .Type => |tested| return LeafTest{
            .Type = TypeLeafInfo{
                operand: operand,
                is_typeof: true,
                tested: tested,
                is_negated: is_negated,
            },
        },
        .Object => return LeafTest{
            .TypeofObject = TypeofObjectInfo{
                operand: operand,
                is_negated: is_negated,
            },
        },
    }
}

pub fn classifyOperator(op: BinOp): OperatorClass {
    switch (op) {
        .Eq => return OperatorClass{ .Equality = EqualityInfo{ kind: .Loose, is_negated: false } },
        .NotEq => return OperatorClass{ .Equality = EqualityInfo{ kind: .Loose, is_negated: true } },
        .StrictEq => return OperatorClass{ .Equality = EqualityInfo{ kind: .Strict, is_negated: false } },
        .StrictNotEq => return OperatorClass{ .Equality = EqualityInfo{ kind: .Strict, is_negated: true } },
        .Lt, .Le, .Gt, .Ge => return OperatorClass{ .Ordering = {} },
        .In => return OperatorClass{ .In = {} },
        .And, .Or => return OperatorClass{ .ControlFlow = {} },
        .Add => return OperatorClass{ .Plain = {} },
    }
}

pub fn findNullishType(constant: ConstantVal, kind: EqualityKind): TypeId? {
    switch (constant) {
        .Null => {
            if (kind == .Loose) return TypeTable.NULLISH;
            return TypeTable.NULL;
        },
        .Undefined => {
            if (kind == .Loose) return TypeTable.NULLISH;
            return TypeTable.UNDEFINED;
        },
        .Boolean, .String, .Other => return null,
    }
}

pub fn classifyTypeofOrder(
    op: BinOp,
    operand: ExprId,
    bound: []const u8,
    is_typeof_on_the_left: bool,
): LeafTest? {
    let passing_count: usize = 0;
    let failing_count: usize = 0;
    let last_passing = ATOM_UNDEFINED;
    let last_failing = ATOM_UNDEFINED;
    for (row of TYPEOF_NAMES) {
        let ord = std.mem.order(u8, row.text, bound);
        if (!is_typeof_on_the_left) {
            if (ord == .lt) {
                ord = .gt;
            } else if (ord == .gt) {
                ord = .lt;
            }
        }
        let passes = false;
        switch (op) {
            .Lt => passes = ord == .lt,
            .Le => passes = ord == .lt || ord == .eq,
            .Gt => passes = ord == .gt,
            .Ge => passes = ord == .gt || ord == .eq,
            else => passes = false,
        }
        if (passes) {
            passing_count += 1;
            last_passing = row.atom;
        } else {
            failing_count += 1;
            last_failing = row.atom;
        }
    }
    if (passing_count == 1) {
        return typeofTest(operand, last_passing, false);
    }
    if (failing_count == 1) {
        return typeofTest(operand, last_failing, true);
    }
    return null;
}

pub struct KeptTypeof {
    symbol: SymbolId,
    operand: SymbolId?,
    assigned_value: ValueId,
    is_operand_unchanged: bool,
}

pub struct LeafExpr {
    kind: LeafExprKind,
    op: BinOp,
    un_op: UnOp,
    left: ExprId,
    right: ExprId,
    builtin: BuiltinKind,
    symbol: SymbolId?,
    constant: ConstantVal?,
    is_statically_resolved: bool,
    is_truthy_without_effects: bool,
    is_written_as_boolean: bool,
    is_chained: bool,
    is_spread_arg: bool,
}

pub enum LeafExprKind: u8 {
    Ident,
    Call,
    Binary,
    Unary,
    Other,
}

pub struct LeafClassifier {
    allocator: std.mem.Allocator,
    exprs: []const LeafExpr,
    counted_places: bool,
    typeof_variables: std.array_list.Managed(KeptTypeof),

    static fn init(allocator: std.mem.Allocator, exprs: []const LeafExpr): LeafClassifier {
        return LeafClassifier{
            allocator: allocator,
            exprs: exprs,
            counted_places: false,
            typeof_variables: std.array_list.Managed(KeptTypeof).init(allocator),
        };
    }

    ~init() {
        _.typeof_variables.deinit();
    }

    fn findTypeTestCall(expr: LeafExpr): LeafTest? {
        if (expr.is_chained || expr.is_spread_arg) return null;
        let tested: TypeId? = null;
        switch (expr.builtin) {
            .IsNullish => tested = TypeTable.NULLISH,
            .IsObject => tested = TypeTable.OBJECT,
            .IsCallable => tested = TypeTable.FUNCTION,
            .None, .ArrayIsArray => return null,
        }
        return LeafTest{
            .Type = TypeLeafInfo{
                operand: expr.left,
                is_typeof: false,
                tested: tested.?,
                is_negated: false,
            },
        };
    }

    fn findIsArrayCall(expr: LeafExpr): LeafTest? {
        if (expr.builtin != .ArrayIsArray || expr.is_chained) return null;
        const arg_id = expr.left;
        if (arg_id.raw >= _.exprs.len) return null;
        const arg = _.exprs[arg_id.raw];
        if (arg.kind != .Ident) return null;
        const local = arg.symbol ?? return null;
        return LeafTest{
            .IsArray = IsArrayInfo{
                local: local,
                callee: expr.right,
            },
        };
    }

    fn findTypeofOperand(side: ExprId): ExprId? {
        if (side.raw >= _.exprs.len) return null;
        const node = _.exprs[side.raw];
        if (node.kind != .Unary || node.un_op != .Typeof) return null;
        if (node.is_statically_resolved || node.constant != null) return null;
        return node.left;
    }

    fn classifyEquality(
        op: BinOp,
        kind: EqualityKind,
        is_negated: bool,
        left: ExprId,
        right: ExprId,
    ): LeafTest {
        const pairs: [2][2]ExprId = [ [ left, right ], [ right, left ] ];
        for (pair of pairs) {
            const side = pair[0];
            const other = pair[1];
            if (operand := _.findTypeofOperand(side)) {
                if (other.raw < _.exprs.len) {
                    if (c := _.exprs[other.raw].constant) {
                        switch (c) {
                            .String => |name| {
                                return typeofTest(operand, name, is_negated) ?? LeafTest{
                                    .Comparison = ComparisonInfo{ op: op, left: left, right: right },
                                };
                            },
                            else => {},
                        }
                    }
                }
            }
        }
        for (pair of pairs) {
            const side = pair[0];
            const other = pair[1];
            if (side.raw < _.exprs.len && other.raw < _.exprs.len) {
                if (c := _.exprs[side.raw].constant) {
                    if (tested := findNullishType(c, kind)) {
                        if (_.exprs[other.raw].constant == null) {
                            return LeafTest{
                                .Type = TypeLeafInfo{
                                    operand: other,
                                    is_typeof: false,
                                    tested: tested,
                                    is_negated: is_negated,
                                },
                            };
                        }
                    }
                }
            }
        }
        return LeafTest{ .Comparison = ComparisonInfo{ op: op, left: left, right: right } };
    }

    fn classifyTest(expression: ExprId): LeafTest {
        if (expression.raw >= _.exprs.len) return LeafTest{ .Truthiness = {} };
        const node = _.exprs[expression.raw];
        if (node.kind == .Call) {
            if (t := _.findTypeTestCall(node)) return t;
            if (a := _.findIsArrayCall(node)) return a;
            return LeafTest{ .Truthiness = {} };
        }
        if (node.kind != .Binary || node.constant != null) {
            return LeafTest{ .Truthiness = {} };
        }
        switch (classifyOperator(node.op)) {
            .Plain, .In, .ControlFlow => return LeafTest{ .Truthiness = {} },
            .Equality => |eq| return _.classifyEquality(node.op, eq.kind, eq.is_negated, node.left, node.right),
            .Ordering => {
                if (operand := _.findTypeofOperand(node.left)) {
                    if (node.right.raw < _.exprs.len) {
                        if (c := _.exprs[node.right.raw].constant) {
                            switch (c) {
                                .String => |atom| {
                                    if (t := classifyTypeofOrder(node.op, operand, typeofText(atom), true)) {
                                        return t;
                                    }
                                },
                                else => {},
                            }
                        }
                    }
                }
                return LeafTest{ .Comparison = ComparisonInfo{ op: node.op, left: node.left, right: node.right } };
            },
        }
    }

    fn placeOfKeptTypeof(symbol: SymbolId): usize? {
        let idx: usize = 0;
        while (idx < _.typeof_variables.items.len) : (idx += 1) {
            if (_.typeof_variables.items[idx].symbol.raw == symbol.raw) return idx;
        }
        return null;
    }

    fn hadItsValueBefore(kind: BindingKind, operand: SymbolId, kept: SymbolId): bool {
        if (kind != .Var) return true;
        const op_pos = _.placeOfKeptTypeof(operand) ?? return false;
        const kept_pos = _.placeOfKeptTypeof(kept) ?? return false;
        return op_pos < kept_pos;
    }

    fn clearKeptFlags(*_) {
        for (*kept of _.typeof_variables.items) {
            kept.is_operand_unchanged = false;
        }
    }
}

pub fn testLeafTestClassification()! {
    std.testing.expect(typeofName(ATOM_STRING) != null)?;
    std.testing.expect(typeofName(ATOM_OBJECT) != null)?;
    const ordered = classifyTypeofOrder(.Lt, ExprId{ raw: 0 }, "boolean", true);
    std.testing.expect(ordered != null)?;
    const nullish = findNullishType(ConstantVal{ .Null = {} }, .Loose);
    std.testing.expectEqual(@as(TypeId?, TypeTable.NULLISH), nullish)?;
    const strict_null = findNullishType(ConstantVal{ .Null = {} }, .Strict);
    std.testing.expectEqual(@as(TypeId?, TypeTable.NULL), strict_null)?;
}
