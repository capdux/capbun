// Source: bun-v1.5.0 src/aot/builtins/resolve/mention_use.rs | Eco: decouple

import resolve_mod from "../resolve.cp";
import mentions from "./mentions.cp";
import resolver_mod from "./resolver.cp";
import written_members from "./written_members.cp";
import aliases_mod from "./aliases.cp";
import paths_mod from "./paths.cp";
import module_objects from "./module_objects.cp";
import table from "../table.cp";
import names_mod from "../names.cp";
import ir from "../../ir/mod.cp";

pub const SourceDialect = resolve_mod.SourceDialect;
pub const ExprState = resolver_mod.ExprState;
pub const HolderKind = resolver_mod.HolderKind;
pub const HooksOfInstanceof = resolver_mod.HooksOfInstanceof;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const Intrinsic = table.Intrinsic;
pub const Platforms = table.Platforms;
pub const Prototype = table.Prototype;
pub const Scope = table.Scope;
pub const Opcode = ir.Opcode;
pub const Atom = names_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const BindingStability = resolve_mod.BindingStability;
pub const Parent = resolve_mod.Parent;
pub const SymbolId = resolve_mod.SymbolId;
pub const HirFile = resolve_mod.HirFile;
pub const BinOp = resolve_mod.BinOp;
pub const CallId = resolve_mod.CallId;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const MemberKey = resolve_mod.MemberKey;
pub const NodeData = resolve_mod.NodeData;
pub const PatId = resolve_mod.PatId;
pub const PatKind = resolve_mod.PatKind;
pub const StmtId = resolve_mod.StmtId;
pub const StmtKind = resolve_mod.StmtKind;
pub const UnOp = resolve_mod.UnOp;
pub const VarDeclId = resolve_mod.VarDeclId;

pub union(enum) MentionUse {
    Holder: void,
    ReadByComputedKey: void,
    Called: ExprId,
    Inspected: void,
    Aliased: void,
    Destructured: PatId,
    Exposed: void,
}

union(enum) FlowStep {
    Done: MentionUse,
    Next: ExprId,
}

fn contains_builtin_id(slice: []const BuiltinId, needle: BuiltinId): bool {
    for (item of slice) {
        if (item == needle) return true;
    }
    return false;
}

fn contains_builtin_name(slice: []const BuiltinName, needle: BuiltinName): bool {
    for (item of slice) {
        if (item == needle) return true;
    }
    return false;
}

/// The table knows what stands above every prototype object but one above which native code puts
/// an object of the program while the program runs. What lies there gets whoever was asked as `this`.
/// Without a name: a name that no built-in object has.
pub fn lookup_passes_holder_linked_anew(
    holder: BuiltinId,
    name: BuiltinName?,
    dialect: SourceDialect,
    platform: Platforms,
): bool {
    let object = table.canonical_id(holder);
    while (true) {
        if (n := name) {
            if (member := table.own_member(object, n)) {
                if (table.exists_on(member, platform)) {
                    const created_sometimes = contains_builtin_id(
                        table.MEMBERS_CREATED_IN_SOME_RUNS,
                        table.canonical_id(member),
                    );
                    if (dialect != .Program || !created_sometimes) {
                        return false;
                    }
                }
            }
        }
        const entry = table.entry(object);
        switch (entry.prototype) {
            .Unknown => return entry.kind == .Prototype,
            .Null => return false,
            .Builtin parent => { object = table.canonical_id(parent); },
        }
    }
}

fn looks_at_first_operand(builtin: BuiltinId): bool {
    return builtin == .ObjectKeys ||
        builtin == .ObjectGetOwnPropertyNames ||
        builtin == .ObjectGetOwnPropertySymbols ||
        builtin == .ReflectOwnKeys;
}

fn classify_stmt_parent(hir: *const HirFile, node: ExprId, stmt: StmtId): MentionUse {
    return switch (hir.stmt(stmt).kind) {
        .Expr, .Switch => .Inspected,
        .If test_e => if (node.eql(test_e)) .Inspected else .Exposed,
        .While test_e => if (node.eql(test_e)) .Inspected else .Exposed,
        .DoWhile test_e => if (node.eql(test_e)) .Inspected else .Exposed,
        .For fd => blk: {
            const matches_test = fd.test_expr != null && node.eql(fd.test_expr.?);
            const matches_upd = fd.update != null && node.eql(fd.update.?);
            break :blk if (matches_test || matches_upd) .Inspected else .Exposed;
        },
        .ForIn, .With => .Exposed,
        .Other => .Exposed,
    };
}

fn classify_where_hooks_are(r: *Resolver, e: ExprId, supposed: HooksOfInstanceof): MentionUse {
    r.hooks_of_instanceof_supposed = supposed;
    const found = classify_use(r, e);
    r.hooks_of_instanceof_supposed = .OnWhatIsNoBuiltin;
    return found;
}

pub fn is_handed_to_hook_of_instanceof_alone(r: *Resolver, e: ExprId): bool {
    if (r.input.dialect != .Program || r.input.runs_tests) return false;
    const with_everywhere = classify_where_hooks_are(r, e, .Everywhere);
    const is_exp = switch (with_everywhere) {
        .Exposed => true,
        else => false,
    };
    if (!is_exp) return false;
    const with_nowhere = classify_where_hooks_are(r, e, .Nowhere);
    return switch (with_nowhere) {
        .Inspected => true,
        else => false,
    };
}

fn may_have_hook_of_instanceof(r: *const Resolver, right: ExprId): bool {
    return switch (r.hooks_of_instanceof_supposed) {
        .OnWhatIsNoBuiltin => blk: {
            const skipped = r.input.hir.skip_type_assertions(right);
            break :blk !r.is_resolved(skipped) || is_own_exports(r, skipped);
        },
        .Nowhere => false,
        .Everywhere => true,
    };
}

fn is_own_exports(r: *const Resolver, e: ExprId): bool {
    let val = r.value_of(e);
    if (val == null) val = r.held_value_of(e);
    if (v := val) return v.path.id == .ModuleObjectExports;
    return false;
}

/// The outermost operator of a row of `||`, `??` and `&&` that may answer with what `operand` answers.
pub fn find_end_of_row(r: *Resolver, operand: ExprId): ExprId {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let node = operand;
    let climbed = std.array_list.Managed(ExprId).init(r.allocator);
    defer climbed.deinit();
    while (true) {
        const parent = switch (bound.parent_of_expr(node)) {
            .Expr p => p,
            else => break,
        };
        const continues = switch (hir.expr(parent).kind) {
            .Binary bin => switch (bin.op) {
                .Or, .Nullish => true,
                .And => node.eql(bin.right),
                else => false,
            },
            else => false,
        };
        if (!continues) break;
        node = parent;
        if (end := r.ends_of_rows.get(node.raw)) {
            node = end;
            break;
        }
        climbed.append(node) catch break;
    }
    if (climbed.items.len > 0) {
        for (expr_item of climbed.items) {
            r.ends_of_rows.put(expr_item.raw, node) catch {};
        }
    }
    return node;
}

pub fn classify_use(r: *const Resolver, e: ExprId): MentionUse {
    const input = r.input;
    let node = e;
    let steps: usize = 0;
    while (true) {
        steps += 1;
        if (steps % mentions.STEPS_CLIMBED_WITHOUT_NOTES == 0) {
            if (end := r.ends_of_rows.get(node.raw)) {
                node = end;
            }
        }
        const flow: FlowStep = switch (input.bound.parent_of_expr(node)) {
            .Expr parent => classify_expr_parent(r, e, node, parent),
            .Stmt stmt => FlowStep{ Done: classify_stmt_parent(input.hir, node, stmt) },
            .VarInit declarator => FlowStep{ Done: classify_initializer(r, e, declarator) },
            .None, .File, .ParamDefault, .PatPropDefault, .PatElemDefault, .Prop,
            .MemberInit, .FnBody, .EnumInit, .ClassExtends, .ClassDecorator,
            .MemberDecorator, .ParamDecorator, .Module => FlowStep{ Done: .Exposed },
            else => FlowStep{ Done: .Inspected },
        };
        switch (flow) {
            .Done mention_use => return mention_use,
            .Next parent => { node = parent; },
        }
    }
}

fn classify_expr_parent(r: *const Resolver, e: ExprId, node: ExprId, parent: ExprId): FlowStep {
    const hir = r.input.hir;
    const mention_use: MentionUse = switch (hir.expr(parent).kind) {
        .Binary bin => blk: {
            if (bin.op == .In && node.eql(bin.right)) break :blk .Exposed;
            if (bin.op == .And && node.eql(bin.left)) break :blk .Inspected;
            if (bin.op == .And || bin.op == .Or || bin.op == .Nullish) {
                return FlowStep{ Next: parent };
            }
            if (bin.op == .Comma && node.eql(bin.right)) {
                return FlowStep{ Next: parent };
            }
            const is_this = switch (hir.expr(e).kind) {
                .This => true,
                else => false,
            };
            if (bin.op == .Instanceof && node.eql(bin.left) && !is_this && may_have_hook_of_instanceof(r, bin.right)) {
                break :blk .Exposed;
            }
            break :blk .Inspected;
        },
        .Cond cond => blk: {
            if (!node.eql(cond.test_expr)) {
                if (r.is_resolved(parent)) break :blk .Aliased;
                return FlowStep{ Next: parent };
            }
            break :blk .Inspected;
        },
        .Dot => classify_object(r, e, node, parent),
        .Index ix => if (node.eql(ix.obj)) classify_object(r, e, node, parent) else .Inspected,
        .Call call => if (node.eql(hir.call(call).callee)) MentionUse{ Called: parent } else classify_operand(r, call, node),
        .New call => if (node.eql(hir.call(call).callee)) MentionUse{ Called: parent } else classify_operand(r, call, node),
        .TaggedTemplate call => if (node.eql(hir.call(call).callee)) MentionUse{ Called: parent } else .Exposed,
        .Assign assign => blk: {
            if (op := assign.op) {
                if ((op == .And || op == .Or || op == .Nullish) && node.eql(assign.target)) {
                    return FlowStep{ Next: parent };
                }
            }
            if (node.eql(assign.target)) break :blk .Inspected;
            if (assign.op == null && hir.skip_type_assertions(assign.value).eql(e)) {
                if (is_kept_for_unlisted_members(r, e, assign.target)) break :blk .Inspected;
                if (is_kept_to_be_read_by_name(r, e, assign.target, parent)) break :blk .Aliased;
            }
            break :blk .Exposed;
        },
        .Template => if (is_tagged_template(r, parent)) .Exposed else .Inspected,
        .Unary => .Inspected,
        .Spread => .Exposed,
        .Missing, .Ident, .PrivateIdentifier, .This, .Super, .Null, .True, .False,
        .Number, .String, .BigInt, .Regex, .Array, .Object, .Fn, .Class, .Await,
        .Yield, .Jsx, .ImportCall, .ImportMeta, .NewTarget, .JsxText => .Exposed,
        else => return FlowStep{ Next: parent },
    };
    return FlowStep{ Done: mention_use };
}

fn is_nothing_expr(hir: *const HirFile, other: ExprId): bool {
    return switch (hir.expr(hir.skip_type_assertions(other)).kind) {
        .Null => true,
        .Unary un => if (un.op == .Void) switch (hir.expr(un.operand).kind) {
            .Number => true,
            else => false,
        } else false,
        else => false,
    };
}

/// `(a = process) === null`, `(a = process) == null`, `a = process;`: the store is the only one
/// to `a`, and nothing but `a` has the object from it.
fn is_kept_to_be_read_by_name(r: *const Resolver, e: ExprId, target: ExprId, assignment: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const val_opt = r.value_of(e);
    if (val_opt == null || !aliases_mod.is_followed_through_a_store(r, val_opt.?)) return false;
    if (!aliases_mod.is_local_alias_filled_by_a_store(r, target)) return false;
    const whole = r.outermost_assertion_of(assignment);
    return switch (bound.parent_of_expr(whole)) {
        .Stmt statement => switch (hir.stmt(statement).kind) {
            .Expr => true,
            else => false,
        },
        .Expr user => switch (hir.expr(user).kind) {
            .Binary bin => blk: {
                if (bin.op == .EqEqEq || bin.op == .NotEqEq || bin.op == .EqEq || bin.op == .NotEq) {
                    const other = if (bin.left.eql(whole)) bin.right else bin.left;
                    break :blk is_nothing_expr(hir, other);
                }
                if (bin.op == .Comma) break :blk bin.left.eql(whole);
                break :blk false;
            },
            else => false,
        },
        else => false,
    };
}

fn is_kept_for_unlisted_members(r: *const Resolver, e: ExprId, target: ExprId): bool {
    const input = r.input;
    const obj_opt = r.value_of(e);
    if (obj_opt == null) return false;
    const object = obj_opt.?;
    const variable = switch (input.bound.binding(target)) {
        .Symbol v => v,
        else => return false,
    };
    const id = table.canonical_id(object.path.id);
    const entry = table.entry(id);
    const lists_members = object.kind == .Object &&
        entry.scope == .Realm &&
        (entry.kind == .Namespace || entry.kind == .Prototype);
    const is_ident = switch (input.hir.expr(target).kind) {
        .Ident => true,
        else => false,
    };
    if (input.dialect != .Program ||
        !lists_members ||
        written_members.follows_unlisted_names_of(id) ||
        !is_ident ||
        !is_filled_by_stores_in_sight(r, variable))
    {
        return false;
    }
    const cache_key: u64 = (@as(u64, variable.raw) << 32) | @as(u64, id.to_wire());
    if (known := r.kept_variables.get(cache_key)) return known;
    return stands_only_in_front_of_unlisted_names(r, variable, object);
}

fn stands_only_in_front_of_unlisted_names(
    r: *const Resolver,
    variable: SymbolId,
    object: ResolvedValue,
): bool {
    const bound = r.input.bound;
    for (st of bound.stores_to(variable)) {
        if (!stores_object(r, st.target, object)) return false;
    }
    for (name of r.names_of(variable)) {
        if (bound.dynamic_lookup_scope(NodeData{ Expr: name }) != null) return false;
        if (!bound.is_store_target(name) && !is_asked_for_unlisted_member(r, name, object)) {
            return false;
        }
    }
    return true;
}

fn is_filled_by_stores_in_sight(r: *const Resolver, variable: SymbolId): bool {
    const bound = r.input.bound;
    return bound.binding_stability(variable) == .Stored &&
        bound.initializing_declaration(variable) == null &&
        !r.is_exported(variable);
}

fn stores_object(r: *const Resolver, target: ExprId, object: ResolvedValue): bool {
    const assignment = switch (r.input.bound.parent_of_expr(target)) {
        .Expr e => e,
        else => return false,
    };
    const assign = switch (r.input.hir.expr(assignment).kind) {
        .Assign a => if (a.op == null) a else return false,
        else => return false,
    };
    if (!assign.target.eql(target)) return false;
    const val_opt = r.value_of(assign.value);
    if (val_opt == null) return false;
    const val = val_opt.?;
    const same_obj = val.kind == object.kind &&
        table.canonical_id(val.path.id) == table.canonical_id(object.path.id);
    return same_obj && is_asked_for_unlisted_member(r, assignment, object);
}

fn is_asked_for_unlisted_member(r: *const Resolver, holder_in: ExprId, object: ResolvedValue): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const holder = r.outermost_assertion_of(holder_in);
    const member = switch (bound.parent_of_expr(holder)) {
        .Expr m => m,
        .Stmt statement => return switch (hir.stmt(statement).kind) {
            .Expr => true,
            else => false,
        },
        else => return false,
    };
    const mk_opt = hir.member_key(member);
    if (mk_opt == null) return false;
    const name = switch (mk_opt.?.key) {
        .Name n => n,
        else => return false,
    };
    return mk_opt.?.object.eql(holder) &&
        !is_inherited_object_prototype_member(r, object.path.id, name) &&
        !may_be_answered_by_accessor_above(r, object.path.id, name) &&
        !is_deleted(r, member) &&
        !is_callee(r, member) &&
        paths_mod.find_named_member(r, object, name) == null;
}

fn classify_operand(r: *const Resolver, call: CallId, operand: ExprId): MentionUse {
    const hir = r.input.hir;
    const callee = hir.skip_type_assertions(hir.call(call).callee);
    const args = hir.ids(hir.call(call).args);
    const is_first = args.len > 0 && args[0].eql(operand);
    if (is_first && r.input.runs_tests && is_receiver_of_own_method(r, operand, callee)) {
        return .Inspected;
    }
    if (takes_receiver(r, call, operand)) return .Inspected;
    const b_opt = mentions.mentioned_id(r.state(callee));
    if (b_opt == null) return .Exposed;
    const builtin = table.canonical_id(b_opt.?);
    if (is_first && looks_at_first_operand(builtin)) return .Inspected;
    // Native code makes every member of the object before it deletes one.
    if (is_first &&
        r.input.runs_tests &&
        written_members.writes_on_first_operand(builtin) &&
        builtin != .ReflectDeleteProperty &&
        !is_of_loader_expr(r, operand) &&
        !r.exposes_first_operand(call, operand, builtin))
    {
        return .Inspected;
    }
    return .Exposed;
}

fn is_of_loader_expr(r: *const Resolver, object: ExprId): bool {
    const skipped = r.input.hir.skip_type_assertions(object);
    if (id := mentions.mentioned_id(r.state(skipped))) {
        return resolver_mod.is_of_loader(id);
    }
    return true;
}

pub fn is_receiver(r: *const Resolver, object: ExprId): bool {
    const operand = r.outermost_assertion_of(object);
    return switch (r.input.bound.parent_of_expr(operand)) {
        .Expr user => switch (r.input.hir.expr(user).kind) {
            .Call call => takes_receiver(r, call, operand),
            else => false,
        },
        else => false,
    };
}

fn takes_receiver(r: *const Resolver, call: CallId, operand: ExprId): bool {
    const hir = r.input.hir;
    if (r.input.dialect == .Program) return false;
    const callee = hir.skip_type_assertions(hir.call(call).callee);
    switch (r.state(callee)) {
        .Intrinsic intr => switch (intr) {
            .Operation op => {
                if (op == .FindsDeclaredMember || op == .FindsNoMember) return true;
            },
            else => {},
        },
        else => {},
    }
    const args = hir.ids(hir.call(call).args);
    return args.len > 0 && args[0].eql(operand) && is_receiver_of_own_method(r, operand, callee);
}

fn is_receiver_of_own_method(r: *const Resolver, operand: ExprId, callee: ExprId): bool {
    const hir = r.input.hir;
    if (!hands_function_on(r, callee)) return false;
    const mk_opt = hir.member_key(callee);
    if (mk_opt == null) return false;
    const fn_id_opt = mentions.mentioned_id(r.state(hir.skip_type_assertions(mk_opt.?.object)));
    if (fn_id_opt == null) return false;
    const holder = table.entry(table.canonical_id(fn_id_opt.?)).holder;
    if (holder == null) return false;
    let obj_opt = r.value_of(operand);
    if (obj_opt == null) obj_opt = r.held_value_of(operand);
    if (obj_opt == null) return false;
    return table.canonical_id(holder.?) == table.canonical_id(obj_opt.?.path.id);
}

fn classify_object(r: *const Resolver, e: ExprId, node: ExprId, member: ExprId): MentionUse {
    const hir = r.input.hir;
    if (!hir.skip_type_assertions(node).eql(e)) return .Exposed;
    if (is_deleted(r, member) || hands_function_on(r, member)) return .Exposed;
    if (!r.is_resolved(member) && is_callee(r, member)) return .Exposed;
    const object = mentions.mentioned_id(r.state(e));
    const mk_opt = hir.member_key(member);
    if (mk_opt == null) return .Exposed;
    return switch (mk_opt.?.key) {
        .Name name => if (is_inherited_object_prototype_member(r, object, name)) .Exposed else .Holder,
        .PrivateName => .Holder,
        .Computed key => blk: {
            if (r.is_resolved(member)) break :blk .Holder;
            if (r.names_no_builtin_member(object, key)) break :blk .Holder;
            break :blk .ReadByComputedKey;
        },
    };
}

pub fn is_inherited_object_prototype_member(
    r: *const Resolver,
    object: BuiltinId?,
    name: Atom,
): bool {
    const bname = r.input.names.get(name);
    if (bname == null) return false;
    const holds_member_itself = if (obj := object)
        table.own_member(written_members.holder_of(obj), bname.?) != null
    else
        false;
    return table.own_member(.ObjectPrototype, bname.?) != null && !holds_member_itself;
}

/// Whether the language looks above `object` here: for a name that neither it nor the built-in
/// objects above it have, or for what makes a text, a number or a key of it.
pub fn is_handed_to_code_laid_above(r: *const Resolver, e: ExprId, object: BuiltinId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const input = r.input;
    const holder = written_members.holder_of(object);
    if (!lookup_passes_holder_linked_anew(holder, null, input.dialect, input.platform)) {
        return false;
    }
    let node = e;
    let steps: usize = 0;
    while (true) {
        steps += 1;
        if (steps % mentions.STEPS_CLIMBED_WITHOUT_NOTES == 0) {
            if (end := r.ends_of_rows.get(node.raw)) {
                node = end;
            }
        }
        const parent = switch (bound.parent_of_expr(node)) {
            .Expr p => p,
            .PropKey, .MethodKey, .PatKey, .MemberKey => return true,
            else => return false,
        };
        switch (hir.expr(parent).kind) {
            .Binary bin => {
                if (bin.op == .EqEqEq || bin.op == .NotEqEq) return false;
                if (bin.op == .And && node.eql(bin.left)) return false;
                if (bin.op == .Comma && node.eql(bin.left)) return false;
                if (bin.op == .Instanceof) return !node.eql(bin.left);
                if (bin.op == .In) return node.eql(bin.left);
                if (bin.op == .And || bin.op == .Or || bin.op == .Nullish || bin.op == .Comma) {
                    // continue climbing
                } else {
                    return true;
                }
            },
            .Template => return true,
            .Unary un => {
                return un.op != .Not && un.op != .Typeof && un.op != .Void && un.op != .Delete;
            },
            .Assign assign => {
                if (assign.op != null && node.eql(assign.target)) {
                    const op = assign.op.?;
                    return op != .And && op != .Or && op != .Nullish;
                }
                return false;
            },
            .Cond cond => {
                if (node.eql(cond.test_expr)) return false;
            },
            .As, .Satisfies, .AsConst, .NonNull => {},
            .Index ix => {
                if (!node.eql(ix.obj)) return true;
                if (mk := hir.member_key(parent)) {
                    return switch (mk.key) {
                        .Name name => may_be_answered_by_accessor_above(r, object, name),
                        else => false,
                    };
                }
                return false;
            },
            .Dot => {
                if (mk := hir.member_key(parent)) {
                    return switch (mk.key) {
                        .Name name => may_be_answered_by_accessor_above(r, object, name),
                        else => false,
                    };
                }
                return false;
            },
            else => return false,
        }
        node = parent;
    }
}

pub fn may_be_answered_by_accessor_above(r: *const Resolver, object: BuiltinId, name: Atom): bool {
    return lookup_passes_holder_linked_anew(
        written_members.holder_of(object),
        r.input.names.get(name),
        r.input.dialect,
        r.input.platform,
    );
}

pub fn stands_below_prototype_linked_anew(r: *const Resolver, object: BuiltinId): bool {
    const input = r.input;
    return lookup_passes_holder_linked_anew(
        written_members.holder_of(object),
        null,
        input.dialect,
        input.platform,
    );
}

pub fn is_inherited_from_node_events(r: *const Resolver, object: BuiltinId, name: Atom): bool {
    const listed = r.input.names.get(name);
    if (listed == null) return false;
    return contains_builtin_name(table.NAMES_FOUND_ABOVE_PROTOTYPES_LINKED_ANEW, listed.?) &&
        may_be_answered_by_accessor_above(r, object, name);
}

pub fn is_asked_for_member_of_node_events(r: *const Resolver, e: ExprId, object: BuiltinId): bool {
    const member = module_objects.find_member_of(r, e);
    if (member == null) return false;
    const mk = r.input.hir.member_key(member.?);
    if (mk == null) return false;
    return switch (mk.?.key) {
        .Name name => is_inherited_from_node_events(r, object, name),
        else => false,
    };
}

fn hands_function_on(r: *const Resolver, member: ExprId): bool {
    const st = r.state(member);
    switch (st) {
        .Intrinsic intr => switch (intr) {
            .Call, .Apply => return true,
            else => {},
        },
        else => {},
    }
    if (mid := mentions.mentioned_id(st)) {
        const canon = table.canonical_id(mid);
        return canon == .FunctionPrototypeApply ||
            canon == .FunctionPrototypeBind ||
            canon == .FunctionPrototypeCall;
    }
    return false;
}

pub fn is_deleted(r: *const Resolver, member: ExprId): bool {
    const hir = r.input.hir;
    let node = member;
    while (true) {
        const parent = switch (r.input.bound.parent_of_expr(node)) {
            .Expr p => p,
            else => return false,
        };
        switch (hir.expr(parent).kind) {
            .As, .Satisfies, .AsConst, .NonNull => { node = parent; },
            .Unary un => return un.op == .Delete,
            else => return false,
        }
    }
}

fn is_callee(r: *const Resolver, function: ExprId): bool {
    const hir = r.input.hir;
    const func_expr = r.outermost_assertion_of(function);
    const parent = switch (r.input.bound.parent_of_expr(func_expr)) {
        .Expr p => p,
        else => return false,
    };
    return switch (hir.expr(parent).kind) {
        .Call call => hir.call(call).callee.eql(func_expr),
        .TaggedTemplate call => hir.call(call).callee.eql(func_expr),
        else => false,
    };
}

fn is_tagged_template(r: *const Resolver, template: ExprId): bool {
    const hir = r.input.hir;
    const parent = switch (r.input.bound.parent_of_expr(template)) {
        .Expr p => p,
        else => return false,
    };
    return switch (hir.expr(parent).kind) {
        .TaggedTemplate call => hir.template_of(call).eql(template),
        else => false,
    };
}

pub fn ends_row_of_tests(r: *const Resolver, row: ExprId, e: ExprId): bool {
    const hir = r.input.hir;
    const skipped_row = hir.skip_type_assertions(row);
    let last = skipped_row;
    while (true) {
        switch (hir.expr(last).kind) {
            .Binary bin => {
                if (bin.op == .And) {
                    last = hir.skip_type_assertions(bin.right);
                    continue;
                }
                break;
            },
            else => break,
        }
    }
    return last.eql(e) && !last.eql(skipped_row);
}

fn classify_initializer(r: *const Resolver, e: ExprId, declarator: VarDeclId): MentionUse {
    const hir = r.input.hir;
    const declaration = hir.var_decl(declarator);
    const is_whole_initializer = hir.skip_type_assertions(declaration.init).eql(e);
    return switch (hir.pat(declaration.pat).kind) {
        .Ident => blk: {
            if (is_whole_initializer &&
                aliases_mod.is_local_alias(r, declaration.pat) &&
                r.held_value_of(e) == null)
            {
                break :blk .Aliased;
            }
            if (aliases_mod.is_local_alias(r, declaration.pat) &&
                aliases_mod.find_object_only_held_by(r, declaration.init) != null &&
                (is_whole_initializer ||
                    (r.held_value_of(e) == null && ends_row_of_tests(r, declaration.init, e))))
            {
                break :blk .Aliased;
            }
            break :blk .Exposed;
        },
        .Object => blk: {
            const is_cond = switch (hir.expr(e).kind) {
                .Cond => true,
                else => false,
            };
            if (is_whole_initializer && !is_cond) {
                break :blk MentionUse{ Destructured: declaration.pat };
            }
            break :blk .Exposed;
        },
        .Array, .Missing => .Exposed,
    };
}
