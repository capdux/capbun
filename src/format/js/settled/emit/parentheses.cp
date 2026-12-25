// Source: bun-v1.5.0 src/format/js/settled/emit/parentheses.rs | Eco: standalone
//! Parentheses placement rules for settled JS/TS expressions and types.
import tree from "../tree.cp";
import expr_mod from "./expression.cp";
import bin_mod from "./binary.cp";

pub const Id = tree.Id;
pub const NONE = tree.NONE;
pub const K = tree.K;
pub const T = tree.TokenKind;
pub const Flag = tree.Flag;
pub const Node = tree.Node;
pub const Side = tree.Side;
pub const Flavor = expr_mod.Flavor;
pub const LeftEdge = expr_mod.LeftEdge;
pub const Precedence = bin_mod.Precedence;

/// For an operand of `parent` that has an operator itself.
pub fn operandNeedsParentheses(parent: T, op: T, side: Side): bool {
    const above = bin_mod.precedence(parent);
    const own = bin_mod.precedence(op);
    const above_v = @intFromEnum(above);
    const own_v = @intFromEnum(own);
    const and_v = @intFromEnum(Precedence.LogicalAnd);
    if (above_v <= and_v && own_v <= and_v) {
        return parent != op;
    }
    return above_v > own_v
        || (above_v == own_v && (side == .Right || !bin_mod.shouldFlatten(parent, op)))
        || (above_v < own_v && op == .Percent && above.isAdditive())
        || above.isBitwise()
        || above.isShift();
}

pub const NodeFn = *const fn (*!?, Id) Node;
pub const KindFn = *const fn (*!?, Id) K;
pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const IdBoolFn = *const fn (*!?, Id) bool;

pub struct ParensHooks {
    ctx: *!? = null,
    node_fn: NodeFn? = null,
    kind_fn: KindFn? = null,
    list_of_fn: ListOfFn? = null,
    is_chain_root_fn: IdBoolFn? = null,
}

pub struct ParensEmitter {
    flavor: Flavor = .Prettier,
    hooks: ParensHooks = ParensHooks{},

    fn node(id: Id): Node {
        if (f := _.hooks.node_fn) return f(_.hooks.ctx, id);
        return tree.NODE_NONE;
    }

    fn kind(id: Id): K {
        if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id);
        return .None;
    }

    fn listOf(target: Node): []const Id {
        if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, target);
        let empty: [0]Id = undefined;
        return empty[0..0];
    }

    fn isChainRoot(id: Id): bool {
        if (f := _.hooks.is_chain_root_fn) return f(_.hooks.ctx, id);
        return false;
    }

    fn needsParentheses(id: Id): bool {
        const n = _.node(id);
        return switch (n.kind) {
            .Ident => n.op != .Ident && _.identifierNeedsParentheses(id),
            .This, .Super, .Null, .Bool, .BigInt, .Str, .Regex,
            .Template, .Meta, .PrivateName, .Array, .Spread => false,
            else => _.needsParenthesesInPosition(id, n),
        };
    }

    fn identifierNeedsParentheses(id: Id): bool {
        const n = _.node(id);
        const is_contextual = switch (n.op) {
            .Module, .Using, .Component, .Hook, .Type => true,
            else => false,
        };
        if (!is_contextual) return false;
        let ancestor = n.parent;
        while (true) {
            const ak = _.kind(ancestor);
            if (ak == .As || ak == .Satisfies) {
                ancestor = _.node(ancestor).parent;
            } else {
                break;
            }
        }
        return ancestor != n.parent && _.kind(ancestor) == .ExprStmt;
    }

    /// Returns the last expression that starts with `id`, and its parent.
    fn leftEdgeEnd(id: Id): LeftEdge {
        let current = id;
        while (true) {
            const parent = _.node(current).parent;
            const n = _.node(parent);
            let continues = false;
            switch (n.kind) {
                .Assign => continues = n.a == current && !n.has(Flag.TARGET),
                .Binary, .Logical, .Dot, .Index, .Cond => continues = n.a == current,
                .Tagged, .Call => continues = n.a == current && _.kind(current) != .Fn,
                .Update => continues = !n.has(Flag.PREFIX),
                .Seq => {
                    const items = _.listOf(n);
                    continues = items.len > 0 && items[0] == current;
                },
                .NonNull, .As, .Satisfies => continues = true,
                else => continues = false,
            }
            if (!continues) return LeftEdge{ start: current, end: parent };
            current = parent;
        }
    }

    fn needsParenthesesInPosition(id: Id, n: Node): bool {
        const parent = _.node(n.parent);
        const is_first = parent.a == id;
        const is_object_or_callee = is_first && switch (parent.kind) {
            .Dot, .Index, .Call, .New => true,
            else => false,
        };
        switch (parent.kind) {
            .Args, .Declarator, .Array => {
                if (n.kind != .Assign && n.kind != .Seq) return false;
            },
            .Extends => {
                let superclass = n;
                while (superclass.kind == .NonNull) {
                    superclass = _.node(superclass.a);
                }
                const ok = switch (superclass.kind) {
                    .Dot, .Index, .Call, .Ident, .Class => true,
                    else => false,
                };
                if (!ok) return true;
            },
            .ExportDefault => {
                if (_.shouldWrapFunctionForExportDefault(id)) return true;
            },
            else => {},
        }
        return switch (n.kind) {
            .Dot, .Index, .Call, .NonNull => {
                if (_.isChainRoot(id)) {
                    return switch (parent.kind) {
                        .NonNull, .Tagged, .New => is_first,
                        .Dot, .Index, .Call => is_first && !parent.has(Flag.OPTIONAL),
                        else => false,
                    };
                }
                return parent.kind == .New && is_first && _.hasCallOnLeftEdge(id);
            },
            .Tagged, .ImportCall => parent.kind == .New && is_first && _.hasCallOnLeftEdge(id),
            .Object => {
                if (n.has(Flag.TARGET)) return false;
                const edge = _.leftEdgeEnd(id);
                return switch (_.kind(edge.end)) {
                    .ExprStmt => true,
                    .Arrow => {
                        const tk = _.kind(edge.start);
                        return tk != .Assign && tk != .Seq;
                    },
                    else => false,
                };
            },
            .Fn, .Class => {
                if (_.kind(_.leftEdgeEnd(id).end) == .ExprStmt) return true;
                if (n.kind == .Fn) {
                    return is_first && switch (parent.kind) {
                        .Tagged, .Call, .New => true,
                        else => false,
                    };
                }
                return is_first && parent.kind == .New;
            },
            .Num => switch (_.flavor) {
                .Oxfmt => parent.kind == .Dot,
                .Prettier => is_first && (parent.kind == .Dot || parent.kind == .Index),
            },
            .Unary, .Update => switch (parent.kind) {
                .Unary => {
                    if (n.kind == .Update && !n.has(Flag.PREFIX)) return false;
                    return switch (n.op) {
                        .PlusPlus => parent.op == .Plus,
                        .MinusMinus => parent.op == .Minus,
                        .Plus, .Minus => parent.op == n.op,
                        else => false,
                    };
                },
                .Tagged, .NonNull => true,
                .Binary => is_first && switch (parent.op) {
                    .StarStar => true,
                    .In, .Instanceof => n.kind == .Unary,
                    else => false,
                },
                else => is_object_or_callee,
            },
            .Seq => parent.kind != .For && parent.kind != .Arrow,
            .Binary, .Logical, .As, .Satisfies => _.binaryOrCastNeedsParentheses(id, n, parent),
            .Yield, .Await => switch (parent.kind) {
                .Await => n.kind == .Yield,
                .Tagged, .Unary, .Logical, .Binary, .Spread, .As, .Satisfies, .NonNull => true,
                .Cond => is_first,
                else => is_object_or_callee,
            },
            .Assign => _.assignmentNeedsParentheses(id, n, parent),
            .Cond => switch (parent.kind) {
                .Tagged, .Unary, .Spread, .Binary, .Logical, .Await,
                .JsxSpreadAttr, .As, .Satisfies, .NonNull => true,
                .Cond => is_first,
                else => is_object_or_callee,
            },
            .Arrow => switch (parent.kind) {
                .Binary, .As, .Satisfies, .NonNull, .Tagged, .Unary, .Logical, .Await => true,
                .Cond => is_first,
                else => is_object_or_callee,
            },
            .Jsx => _.jsxNeedsParentheses(id, parent),
            else => false,
        };
    }

    fn shouldWrapFunctionForExportDefault(declaration: Id): bool {
        let current = declaration;
        while (true) {
            const n = _.node(current);
            const is_decl = current == declaration;
            if (n.kind == .Fn || n.kind == .Class) {
                return is_decl || !_.needsParentheses(current);
            }
            if (!is_decl && _.needsParentheses(current)) return false;
            switch (n.kind) {
                .Seq => {
                    const items = _.listOf(n);
                    current = if (items.len > 0) items[0] else NONE;
                },
                .Update => {
                    if (n.has(Flag.PREFIX)) return false;
                    current = n.a;
                },
                .Binary, .Logical, .Assign, .Cond, .Dot, .Index, .Call,
                .Tagged, .As, .Satisfies, .NonNull => current = n.a,
                else => return false,
            }
        }
    }

    fn assignmentNeedsParentheses(id: Id, n: Node, parent: Node): bool {
        if (n.has(Flag.TARGET)) return false;
        return switch (parent.kind) {
            .For => !(parent.a == id || parent.c == id),
            .ExprStmt => _.kind(n.a) == .Object,
            .Assign => parent.has(Flag.TARGET),
            .Seq => {
                const above = _.node(parent.parent);
                return !(above.kind == .For && (above.a == n.parent || above.c == n.parent));
            },
            else => true,
        };
    }

    fn binaryOrCastNeedsParentheses(id: Id, n: Node, parent: Node): bool {
        const is_cast = n.kind == .As || n.kind == .Satisfies;
        return switch (parent.kind) {
            .As, .Satisfies => !is_cast,
            .Cond => is_cast || n.op == .QuestionQuestion,
            .Tagged, .JsxSpreadAttr, .Spread, .Await, .NonNull, .Update, .Unary => true,
            .Assign => is_cast && parent.a == id,
            .Logical, .Binary => {
                const side: Side = if (parent.b == id) .Right else .Left;
                return is_cast || operandNeedsParentheses(parent.op, n.op, side);
            },
            .Dot, .Index, .Call, .New => parent.a == id,
            else => false,
        };
    }

    fn hasCallOnLeftEdge(id: Id): bool {
        let current = id;
        while (true) {
            if (current != id && _.isChainRoot(current)) return false;
            const n = _.node(current);
            switch (n.kind) {
                .Call, .ImportCall => return true,
                .Index, .Dot, .Tagged, .NonNull => current = n.a,
                else => return false,
            }
        }
    }

    fn jsxNeedsParentheses(id: Id, parent: Node): bool {
        if (parent.kind == .Binary) return parent.op == .Lt && parent.a == id;
        if (parent.kind == .Call || parent.kind == .New) return true;
        if (_.flavor == .Oxfmt) {
            return switch (parent.kind) {
                .As, .Satisfies, .Await, .Dot, .Index, .Seq, .Unary,
                .NonNull, .Spread, .Tagged, .JsxSpreadAttr => true,
                else => false,
            };
        }
        return switch (parent.kind) {
            .Assign, .AssignPattern, .Param, .Cond, .ExprStmt, .Arrow,
            .Jsx, .JsxContainer, .Logical, .Prop, .Return, .Throw,
            .Yield, .ExportDefault => false,
            else => true,
        };
    }

    fn typeNeedsParentheses(id: Id, n: Node): bool {
        const parent = _.node(n.parent);
        const is_in_operator = switch (parent.kind) {
            .ArrayType, .TypeOperator, .RestType, .OptionalType => true,
            .IndexedAccess => parent.a == id,
            else => false,
        };
        const is_member = parent.kind == .Union || parent.kind == .Intersection;
        return switch (n.kind) {
            .FnType => switch (parent.kind) {
                .Arrow => n.op != .New,
                .Conditional => parent.a == id || (parent.b == id && _.returnsPredicateOrInfer(n)),
                else => is_member || is_in_operator,
            },
            .Infer => {
                if (is_member) return _.node(n.a).b != NONE || _.flavor == .Oxfmt;
                if (parent.kind == .RestType) return false;
                return is_in_operator;
            },
            .Union, .Intersection => is_member || is_in_operator,
            .Conditional => switch (parent.kind) {
                .Conditional => parent.a == id || parent.b == id,
                .TypeParam => parent.b == id,
                else => is_member || is_in_operator,
            },
            .TypeOperator => is_in_operator,
            .ImportType => {
                if (!n.has(Flag.TYPEOF)) return false;
                return is_in_operator && (parent.kind == .ArrayType || parent.kind == .IndexedAccess);
            },
            .TypeQuery => is_in_operator && (parent.kind == .ArrayType || parent.kind == .IndexedAccess),
            else => false,
        };
    }

    fn returnsPredicateOrInfer(function_node: Node): bool {
        let returned = _.node(function_node.c);
        if (returned.kind == .Predicate && returned.b != NONE) {
            if (_.flavor == .Oxfmt) return true;
            returned = _.node(returned.b);
        }
        return returned.kind == .Infer && _.node(returned.a).b != NONE;
    }
}
