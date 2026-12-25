// Source: bun-v1.5.0 src/aot/builtins/resolve/module_objects.rs | Eco: decouple

import mention_use from "./mention_use.cp";
import mentions from "./mentions.cp";
import module_cache from "./module_cache.cp";
import aliases_mod from "./aliases.cp";
import paths_mod from "./paths.cp";
import resolver_mod from "./resolver.cp";
import resolve_mod from "../resolve.cp";
import table from "../table.cp";

pub const MentionUse = mention_use.MentionUse;
pub const ExprState = resolver_mod.ExprState;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinPath = resolve_mod.BuiltinPath;
pub const ModuleField = resolve_mod.ModuleField;
pub const ModuleObjectMention = resolve_mod.ModuleObjectMention;
pub const ModuleObjectOwner = resolve_mod.ModuleObjectOwner;
pub const ModuleObjectUse = resolve_mod.ModuleObjectUse;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const Mutability = table.Mutability;
pub const Binding = resolve_mod.Binding;
pub const CommonJsVariable = resolve_mod.CommonJsVariable;
pub const Parent = resolve_mod.Parent;
pub const Constant = resolve_mod.Constant;
pub const FoldedValue = resolve_mod.FoldedValue;
pub const BinOp = resolve_mod.BinOp;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const MemberKey = resolve_mod.MemberKey;
pub const NodeData = resolve_mod.NodeData;
pub const PatId = resolve_mod.PatId;
pub const PatKind = resolve_mod.PatKind;
pub const PropKey = resolve_mod.PropKey;
pub const PropKind = resolve_mod.PropKind;
pub const StmtKind = resolve_mod.StmtKind;
pub const UnOp = resolve_mod.UnOp;
pub const SpanRange = resolve_mod.SpanRange;

pub struct OwnerUse {
    owner: ModuleObjectOwner,
    object_use: ModuleObjectUse,
}

const HOLDER_ESCAPED = OwnerUse{
    owner: .EntryPoint,
    object_use: .HolderEscaped,
};

fn leads_to_main_module(global: BuiltinId): bool {
    return table.has_flag(global, BuiltinFlags.IS_GLOBAL_OBJECT) ||
        table.canonical_id(global) == .Process;
}

fn is_method_or_slot(member: BuiltinId): bool {
    return table.is_callable(member) || mentions.keeps_what_is_laid_over_it(member);
}

fn field_of(member: BuiltinId): ModuleField? {
    return switch (member) {
        .ModuleObjectId => .Id,
        .ModuleObjectFilename => .Filename,
        .ModuleObjectPath => .Path,
        .ModuleObjectLoaded => .Loaded,
        else => null,
    };
}

fn some_module_object(): ResolvedValue {
    return ResolvedValue.object(BuiltinPath{
        id: .ModuleObject,
        mutability: .ChangesOnItsOwn,
    });
}

pub fn find_module_object_in(location: ResolvedValue): ResolvedValue? {
    const canon = table.canonical_id(location.path.id);
    if (canon == .ModuleRequireMain || canon == .ProcessMainModule || canon == .ModuleObjectParent) {
        return some_module_object();
    }
    return null;
}

pub fn find_listed_module(holder: ResolvedValue, key: MemberKey): ResolvedValue? {
    const is_list = table.canonical_id(holder.path.id) == .ModuleObjectChildren;
    return switch (key) {
        .Computed => if (module_cache.is_module_cache(holder.path.id) || is_list) some_module_object() else null,
        .Name => if (module_cache.is_module_cache(holder.path.id)) some_module_object() else null,
        .PrivateName => null,
    };
}

fn made_require(): ResolvedValue {
    return ResolvedValue.object(BuiltinPath{
        id: .ModuleRequire,
        mutability: .ChangesOnItsOwn,
    });
}

pub fn find_made_require(r: *const Resolver, object: ExprId): ResolvedValue? {
    const input = r.input;
    if (!r.may_hold_made_require ||
        input.dialect != .Program ||
        !table.exists_on(.ModuleRequire, input.platform))
    {
        return null;
    }
    if (resolve_mod.is_made_require(input.hir, input.bound, object)) {
        return made_require();
    }
    if (own_req := resolve_mod.find_own_require(input.hir, input.bound, input.decisions, object)) {
        switch (own_req) {
            .OfOtherFile, .MadeInOtherFile => return made_require(),
            .Own => {},
        }
    }
    return null;
}

/// The table in `const { cache } = createRequire(import.meta.url)` and in `make().cache`.
pub fn find_created_require_cache(r: *const Resolver, require_expr: ExprId): ResolvedValue? {
    const input = r.input;
    const is_require = input.dialect == .Program &&
        (find_made_require(r, require_expr) != null ||
            resolve_mod.answers_with_require(input.hir, input.bound, input.decisions, require_expr));
    if (!is_require) return null;
    const cache = paths_mod.find_member(r, made_require(), module_cache.name_of_module_cache());
    if (cache == null) return null;
    return ResolvedValue.object(cache.?);
}

pub fn is_nullish_constant(r: *const Resolver, e_in: ExprId): bool {
    const input = r.input;
    const e = input.hir.skip_type_assertions(e_in);
    const names_undefined = switch (input.hir.expr(e).kind) {
        .Ident name => name.eql(resolve_mod.KNOWN_UNDEFINED),
        else => false,
    };
    const is_global_undefined = names_undefined &&
        input.bound.binding(e).is_free() &&
        input.bound.dynamic_lookup_scope(NodeData{ Expr: e }) == null;
    if (is_global_undefined) return true;
    return switch (input.decisions.constant(input.hir, e)) {
        .Constant c => switch (c) {
            .Undefined, .Null => true,
            else => false,
        },
        else => false,
    };
}

pub fn is_only_tested(r: *const Resolver, e: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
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
            .Stmt statement => return resolve_mod.is_condition_or_unused(hir, node, statement),
            else => return false,
        };
        switch (hir.expr(parent).kind) {
            .As, .Satisfies, .AsConst, .NonNull, .Instantiation => {},
            .Unary un => {
                if (un.op == .Not || un.op == .Typeof || un.op == .Void) return true;
                return false;
            },
            .Binary bin => {
                if ((bin.op == .And || bin.op == .Comma) && node.eql(bin.left)) return true;
                if (bin.op == .And || bin.op == .Or || bin.op == .Nullish || bin.op == .Comma) {
                    // continue
                } else if (bin.op == .EqEq || bin.op == .NotEq || bin.op == .EqEqEq || bin.op == .NotEqEq) {
                    const other = if (node.eql(bin.left)) bin.right else bin.left;
                    return is_nullish_constant(r, other);
                } else {
                    return false;
                }
            },
            .Cond cond => {
                if (node.eql(cond.test_expr)) return true;
            },
            else => return false,
        }
        node = parent;
    }
}

pub fn find_member_of(r: *const Resolver, object: ExprId): ExprId? {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let node = object;
    while (true) {
        const parent = switch (bound.parent_of_expr(node)) {
            .Expr p => p,
            else => return null,
        };
        if (hir.type_assertion_operand(parent) == null) {
            const mk = hir.member_key(parent);
            if (mk == null) return null;
            if (mk.?.object.eql(node)) return parent;
            return null;
        }
        node = parent;
    }
}

fn goes_out_of_sight(r: *const Resolver, e: ExprId): bool {
    const escapes = switch (mention_use.classify_use(r, e)) {
        .Exposed, .ReadByComputedKey => true,
        else => false,
    };
    if (!escapes || is_only_tested(r, e)) return false;
    if (member := find_member_of(r, e)) {
        if (mention_use.is_deleted(r, member)) return false;
    }
    return true;
}

fn is_plain_read(r: *const Resolver, member: ExprId): bool {
    return !r.input.bound.is_stored_to(r.input.hir, member) && !mention_use.is_deleted(r, member);
}

fn find_owner(r: *const Resolver, object: ExprId): ModuleObjectOwner? {
    const skipped = r.input.hir.skip_type_assertions(object);
    let value: ResolvedValue = undefined;
    let is_held = false;
    switch (r.state(skipped)) {
        .Builtin v => { value = v; is_held = false; },
        .Held v => { value = v; is_held = true; },
        else => return null,
    }
    return switch (table.canonical_id(value.path.id)) {
        .ModuleObject => if (is_held) .Related else .OwnFile,
        .ModuleRequireMain, .ProcessMainModule => .EntryPoint,
        .ModuleObjectParent => .Related,
        else => null,
    };
}

fn is_cjs_locked(r: *const Resolver, variable: CommonJsVariable): bool {
    if (path := r.commonjs.get(variable)) {
        return path.mutability == .AlwaysLocked;
    }
    return false;
}

fn is_certainly_of(r: *const Resolver, object: ExprId, owner: ModuleObjectOwner): bool {
    const value = switch (r.state(r.input.hir.skip_type_assertions(object))) {
        .Builtin v => v,
        else => return false,
    };
    return switch (owner) {
        .OwnFile => is_cjs_locked(r, .Module),
        .EntryPoint => table.canonical_id(value.path.id) == .ModuleRequireMain && is_cjs_locked(r, .Require),
        .Related => false,
    };
}

fn is_what_its_exports_are_called_with(r: *const Resolver, object: ExprId): bool {
    const member = find_member_of(r, object);
    if (member == null) return false;
    const call = switch (mention_use.classify_use(r, member.?)) {
        .Called c => c,
        else => return false,
    };
    const mid = mentions.mentioned_id(r.state(member.?));
    if (mid == null || table.canonical_id(mid.?) != .ModuleObjectExports) return false;
    return switch (r.input.hir.expr(call).kind) {
        .New => false,
        else => true,
    };
}

fn is_answered_without_object(r: *const Resolver, object: ExprId, owner: ModuleObjectOwner): bool {
    const member_opt = find_member_of(r, object);
    if (member_opt == null) return false;
    const member = member_opt.?;
    const mid = mentions.mentioned_id(r.state(member));
    if (mid == null) return false;
    const id = table.canonical_id(mid.?);
    const is_certain = is_certainly_of(r, object, owner);
    const is_of_own_file = is_certain && owner == .OwnFile;
    return switch (id) {
        .ModuleObjectExports => is_of_own_file && !mention_use.is_deleted(r, member),
        .ModuleObjectPaths, .ModuleRequire => is_of_own_file && is_plain_read(r, member),
        .ModuleObjectParent, .ModuleObjectChildren => is_plain_read(r, member),
        else => is_certain && field_of(id) != null && is_plain_read(r, member),
    };
}

fn u32LessThan(ctx: void, a: u32, b: u32): bool {
    * = ctx;
    return a < b;
}

fn names_this_within(r: *Resolver, range: SpanRange): bool {
    const hir = r.input.hir;
    if (!r.places_of_this_ready) {
        for (it of hir.exprs) {
            const is_this = switch (it.kind) {
                .This, .Super => true,
                else => false,
            };
            if (is_this) {
                r.places_of_this.append(it.pos) catch {};
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(u32, r.places_of_this.items, empty_ctx, u32LessThan);
        r.places_of_this_ready = true;
    }
    const places = r.places_of_this.items;
    let lo: usize = 0;
    let hi: usize = places.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (places[mid] < range.start) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < places.len && places[lo] < range.end;
}

fn is_given_exports_by_descriptor(r: *Resolver, e: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const operand = r.outermost_assertion_of(e);
    const user = switch (bound.parent_of_expr(operand)) {
        .Expr u => u,
        else => return false,
    };
    const call = switch (hir.expr(user).kind) {
        .Call c => c,
        else => return false,
    };
    const statement = switch (bound.parent_of_expr(user)) {
        .Stmt s => s,
        else => return false,
    };
    const operands = hir.ids(hir.call(call).args);
    const callee_id = mentions.mentioned_id(r.state(hir.skip_type_assertions(hir.call(call).callee)));
    if (callee_id == null) return false;
    const canon_callee = table.canonical_id(callee_id.?);
    const defines = canon_callee == .ObjectDefineProperty || canon_callee == .ReflectDefineProperty;
    const is_expr_stmt = switch (hir.stmt(statement).kind) {
        .Expr => true,
        else => false,
    };
    if (!defines || !is_expr_stmt || operands.len < 3 || !operands[0].eql(operand)) {
        return false;
    }
    const names_exports = switch (hir.expr(hir.skip_type_assertions(operands[1])).kind) {
        .String name => name.eql(resolve_mod.KNOWN_EXPORTS),
        else => false,
    };
    if (!names_exports) return false;
    const members = switch (hir.expr(hir.skip_type_assertions(operands[2])).kind) {
        .Object props => props,
        else => return false,
    };
    for (member_id of members) {
        const member = hir.prop(member_id);
        const is_fn = switch (hir.expr(hir.skip_type_assertions(member.value)).kind) {
            .Fn => true,
            else => false,
        };
        const ok = switch (member.kind) {
            .Method => switch (member.key) {
                .Name => true,
                else => false,
            },
            .Init => switch (member.key) {
                .Name name => is_fn || (!name.eql(resolve_mod.KNOWN_GET) && !name.eql(resolve_mod.KNOWN_SET)),
                else => false,
            },
            else => false,
        };
        if (!ok) return false;
    }
    const uexpr = hir.expr(user);
    return !names_this_within(r, SpanRange{ start: uexpr.pos, end: uexpr.end });
}

fn find_use_of_object(r: *Resolver, e: ExprId, owner: ModuleObjectOwner): ModuleObjectUse? {
    if (r.input.bound.is_stored_to(r.input.hir, e)) return .Object;
    if (is_only_tested(r, e)) {
        return switch (owner) {
            .EntryPoint => .Tested,
            .OwnFile, .Related => null,
        };
    }
    switch (mention_use.classify_use(r, e)) {
        .Aliased => return null,
        .Holder => {
            if (is_what_its_exports_are_called_with(r, e)) return .Escaped;
            if (is_answered_without_object(r, e, owner)) return null;
        },
        else => {},
    }
    if (is_given_exports_by_descriptor(r, e)) return .Object;
    if (goes_out_of_sight(r, e)) return .Escaped;
    return .Object;
}

fn find_use_of_member(r: *const Resolver, member: ExprId, id: BuiltinId): OwnerUse? {
    const mk = r.input.hir.member_key(member);
    if (mk == null) return null;
    const object = mk.?.object;
    const owner_opt = find_owner(r, object);
    if (owner_opt == null) return null;
    const owner = owner_opt.?;
    let member_use: ModuleObjectUse = undefined;
    if (id == .ModuleObjectChildren) {
        if (!is_plain_read(r, member) || goes_out_of_sight(r, member)) {
            member_use = .Escaped;
        } else {
            member_use = .Children;
        }
    } else if (!is_plain_read(r, member)) {
        return null;
    } else if (id == .ModuleObjectParent) {
        if (is_only_tested(r, member)) {
            member_use = .ParentTested;
        } else if (goes_out_of_sight(r, member)) {
            member_use = .Escaped;
        } else {
            member_use = .Parent;
        }
    } else if (is_certainly_of(r, object, owner)) {
        const fld = field_of(id);
        if (fld == null) return null;
        member_use = ModuleObjectUse{ Field: fld.? };
    } else {
        return null;
    }
    return OwnerUse{ owner: owner, object_use: member_use };
}

fn reads_member_that_it_does_not_name(r: *const Resolver, holder: BuiltinId, pattern: PatId): bool {
    const hir = r.input.hir;
    const props = switch (hir.pat(pattern).kind) {
        .Object ps => ps,
        else => return false,
    };
    for (prop_id of props) {
        const prop = hir.prop(prop_id);
        switch (prop.key) {
            .Name name => {
                if (prop.is_rest) return true;
                if (mention_use.is_inherited_object_prototype_member(r, holder, name)) return true;
            },
            else => return true,
        }
    }
    return false;
}

fn does_holder_escape(r: *const Resolver, e: ExprId, holder: BuiltinId): bool {
    return switch (mention_use.classify_use(r, e)) {
        .Exposed => true,
        .Destructured pattern => reads_member_that_it_does_not_name(r, holder, pattern),
        .Holder, .ReadByComputedKey, .Called, .Inspected, .Aliased => false,
    };
}

fn is_kept_in_var(r: *const Resolver, e: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const outermost_e = r.outermost_assertion_of(e);
    let whole = outermost_e;
    while (true) {
        const parent = switch (bound.parent_of_expr(whole)) {
            .Expr p => p,
            else => break,
        };
        const is_and_right = switch (hir.expr(parent).kind) {
            .Binary bin => bin.op == .And && bin.right.eql(whole),
            else => false,
        };
        if (!is_and_right) break;
        whole = r.outermost_assertion_of(parent);
    }
    const stands_behind_tests = !whole.eql(outermost_e);
    const declarator = switch (bound.parent_of_expr(whole)) {
        .VarInit d => d,
        else => return false,
    };
    const name = hir.var_decl(declarator).pat;
    switch (hir.pat(name).kind) {
        .Ident => {},
        else => return false,
    }
    const variable = switch (bound.initialized_binding(name)) {
        .Symbol s => s,
        else => return false,
    };
    const val = r.value_of(e);
    if (val == null) return false;
    return stands_behind_tests || aliases_mod.may_still_be_undefined(r, variable, val.?);
}

fn stores_method_that_may_read_receiver(r: *const Resolver, member: ExprId, holder: BuiltinId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const stored_to = r.outermost_assertion_of(member);
    const asks_every_function = holder == .Process || holder == .ModuleRequire;
    const store = switch (bound.parent_of_expr(stored_to)) {
        .Expr s => s,
        else => return asks_every_function,
    };
    return switch (hir.expr(store).kind) {
        .Assign assign => if (assign.target.eql(stored_to))
            if (asks_every_function) r.may_read_this(assign.value) else r.is_function_reading_this(assign.value)
        else
            asks_every_function,
        else => asks_every_function,
    };
}

fn find_holder_that_member_hands_on(r: *const Resolver, member: ExprId): OwnerUse? {
    const hir = r.input.hir;
    const id = mentions.mentioned_id(r.state(member));
    if (bid := id) {
        if (r.find_global_handed_out(member, bid) != null) return HOLDER_ESCAPED;
    }
    const mk = hir.member_key(member);
    if (mk == null) return null;
    const holder_id = mentions.mentioned_id(r.state(hir.skip_type_assertions(mk.?.object)));
    if (holder_id == null) return null;
    const holder = table.canonical_id(holder_id.?);
    let handed: OwnerUse = undefined;
    if (holder == .ModuleRequire) {
        handed = OwnerUse{ owner: .EntryPoint, object_use: .Escaped };
    } else if (leads_to_main_module(holder)) {
        handed = HOLDER_ESCAPED;
    } else {
        return null;
    }
    let is_handed_on = false;
    if (r.input.bound.is_stored_to(hir, member)) {
        const may_be_method = if (bid := id)
            is_method_or_slot(bid)
        else
            holder == .Process && switch (mk.?.key) {
                .Computed => true,
                else => false,
            };
        is_handed_on = may_be_method && stores_method_that_may_read_receiver(r, member, holder);
    } else if (bid := id) {
        is_handed_on = r.find_receiver_handed_to_operands(member, bid) != null ||
            r.find_receiver_held_as_answer(member, bid) != null;
    }
    if (is_handed_on) return handed;
    return null;
}

fn find_module_object_mention(r: *Resolver, e: ExprId): OwnerUse? {
    let value: ResolvedValue = undefined;
    let is_held = false;
    switch (r.state(e)) {
        .Builtin v => { value = v; is_held = false; },
        .Held v => { value = v; is_held = true; },
        else => return null,
    }
    const escaped_use = OwnerUse{ owner: .Related, object_use: .Escaped };
    const canon = table.canonical_id(value.path.id);
    let owner: ModuleObjectOwner = .OwnFile;
    if (canon == .ModuleObject) {
        if (is_held) {
            if (goes_out_of_sight(r, e) || is_what_its_exports_are_called_with(r, e)) {
                return escaped_use;
            }
            return null;
        }
        owner = .OwnFile;
    } else if (canon == .ModuleObjectChildren || canon == .ModuleObjectParent) {
        if (r.input.hir.member_key(e) == null) {
            if (goes_out_of_sight(r, e)) return escaped_use;
            return null;
        }
        return find_use_of_member(r, e, canon);
    } else if (canon == .ModuleRequireMain || canon == .ProcessMainModule) {
        owner = .EntryPoint;
    } else if (canon == .ModuleRequire) {
        if (does_holder_escape(r, e, .ModuleRequire)) {
            return OwnerUse{ owner: .EntryPoint, object_use: .Escaped };
        }
        return null;
    } else if (canon == .Process) {
        if (does_holder_escape(r, e, .Process)) return HOLDER_ESCAPED;
        return null;
    } else if (table.has_flag(canon, BuiltinFlags.IS_GLOBAL_OBJECT)) {
        const read_computed = switch (mention_use.classify_use(r, e)) {
            .ReadByComputedKey => true,
            else => false,
        };
        if (does_holder_escape(r, e, .GlobalThis) || read_computed) return HOLDER_ESCAPED;
        return null;
    } else if (field_of(canon) != null) {
        return find_use_of_member(r, e, canon);
    } else {
        return null;
    }
    const is_aliased = switch (mention_use.classify_use(r, e)) {
        .Aliased => true,
        else => false,
    };
    const obj_use_opt: ModuleObjectUse? = if (is_aliased && is_kept_in_var(r, e))
        .Object
    else
        find_use_of_object(r, e, owner);
    if (obj_use_opt == null) return null;
    return OwnerUse{ owner: owner, object_use: obj_use_opt.? };
}

struct PatternWorkItem {
    owner: ModuleObjectOwner,
    pattern: PatId,
}

fn push_ways_that_pattern_reads(
    r: *const Resolver,
    object: ExprId,
    out_mentions: *std.array_list.Managed(ModuleObjectMention),
)! {
    const hir = r.input.hir;
    const owner_opt = find_owner(r, object);
    if (owner_opt == null) return;
    const pattern = switch (mention_use.classify_use(r, object)) {
        .Destructured p => p,
        else => { return; },
    };
    let work_stack = std.array_list.Managed(PatternWorkItem).init(r.allocator);
    defer work_stack.deinit();
    work_stack.append(PatternWorkItem{ owner: owner_opt.?, pattern: pattern })?;
    while (work_stack.items.len > 0) {
        const item = work_stack.pop().?;
        const props = switch (hir.pat(item.pattern).kind) {
            .Object ps => ps,
            else => continue,
        };
        for (prop_id of props) {
            const prop = hir.prop(prop_id);
            let member: BuiltinPath? = null;
            let escaped = false;
            switch (prop.key) {
                .Name name => {
                    if (!prop.is_rest && !mention_use.is_inherited_object_prototype_member(r, .ModuleObject, name)) {
                        member = paths_mod.find_named_member(r, some_module_object(), name);
                    } else {
                        escaped = true;
                    }
                },
                else => { escaped = true; },
            }
            if (escaped) {
                out_mentions.append(ModuleObjectMention{
                    expr: object,
                    owner: item.owner,
                    object_use: .Escaped,
                })?;
                continue;
            }
            if (m := member) {
                const canon = table.canonical_id(m.id);
                if (canon == .ModuleObjectParent) {
                    out_mentions.append(ModuleObjectMention{
                        expr: object,
                        owner: item.owner,
                        object_use: .Parent,
                    })?;
                    work_stack.append(PatternWorkItem{
                        owner: .Related,
                        pattern: PatId{ raw: prop.value.raw },
                    })?;
                } else if (canon == .ModuleObjectChildren) {
                    out_mentions.append(ModuleObjectMention{
                        expr: object,
                        owner: item.owner,
                        object_use: .Children,
                    })?;
                }
            }
        }
    }
}

fn find_way_that_computed_key_reads(r: *const Resolver, member: ExprId): OwnerUse? {
    const mk = r.input.hir.member_key(member);
    if (mk == null) return null;
    switch (mk.?.key) {
        .Computed => {},
        else => return null,
    }
    if (holds_main_module(r, mk.?.object) && is_plain_read(r, member)) {
        return OwnerUse{ owner: .EntryPoint, object_use: .Escaped };
    }
    return null;
}

fn holds_main_module(r: *const Resolver, object: ExprId): bool {
    const value = switch (r.state(r.input.hir.skip_type_assertions(object))) {
        .Builtin v => v,
        .Held v => v,
        else => return false,
    };
    const canon = table.canonical_id(value.path.id);
    return canon == .ModuleRequire || canon == .Process;
}

fn find_require_out_of_sight(r: *const Resolver, e: ExprId, state: ExprState, id: BuiltinId?): OwnerUse? {
    let is_out_of_sight = false;
    switch (state) {
        .Unresolved => {
            const is_exp = switch (mention_use.classify_use(r, e)) {
                .Exposed => true,
                else => false,
            };
            const is_var_init = switch (r.input.bound.parent_of_expr(e)) {
                .VarInit => true,
                else => false,
            };
            is_out_of_sight = find_made_require(r, e) != null && is_exp && !is_var_init;
        },
        else => {
            if (id != null && id.? == .NodeModuleCreateRequire) {
                is_out_of_sight = switch (mention_use.classify_use(r, e)) {
                    .Called call => find_made_require(r, call) == null,
                    .Exposed, .ReadByComputedKey, .Destructured => true,
                    .Holder, .Inspected, .Aliased => false,
                };
            }
        },
    }
    if (is_out_of_sight) {
        return OwnerUse{ owner: .EntryPoint, object_use: .Escaped };
    }
    return null;
}

fn may_store_path_of_main_module(r: *const Resolver, e: ExprId, id: BuiltinId?, holds_path: BuiltinId?): bool {
    if (id != null && holds_path != null && id.? == holds_path.?) {
        return !is_plain_read(r, e);
    }
    if (id != null && id.? == .Bun) {
        return switch (mention_use.classify_use(r, e)) {
            .Exposed, .ReadByComputedKey => true,
            else => false,
        };
    }
    return false;
}

fn push_module_object_mentions_at(
    r: *Resolver,
    expr: ExprId,
    holds_path: BuiltinId?,
    out_mentions: *std.array_list.Managed(ModuleObjectMention),
): bool! {
    const hir = r.input.hir;
    const state = r.state(expr);
    let id: BuiltinId? = null;
    if (mid := mentions.mentioned_id(state)) {
        id = table.canonical_id(mid);
    }
    const may_store_path = may_store_path_of_main_module(r, expr, id, holds_path);
    if (req_out := find_require_out_of_sight(r, expr, state, id)) {
        out_mentions.append(ModuleObjectMention{
            expr: expr,
            owner: req_out.owner,
            object_use: req_out.object_use,
        })?;
        return may_store_path;
    }
    const is_this_or_super = switch (hir.expr(expr).kind) {
        .This, .Super => true,
        else => false,
    };
    if (is_this_or_super) {
        const is_evaluated = switch (state) {
            .Unresolved => true,
            else => false,
        };
        if (is_evaluated) {
            if (global := r.find_global_out_of_sight_through(expr)) {
                if (leads_to_main_module(global)) {
                    out_mentions.append(ModuleObjectMention{
                        expr: expr,
                        owner: HOLDER_ESCAPED.owner,
                        object_use: HOLDER_ESCAPED.object_use,
                    })?;
                }
            }
        }
        return may_store_path;
    }
    const stands_for_builtin = switch (state) {
        .Builtin, .Held => true,
        else => false,
    };
    const is_index = switch (hir.expr(expr).kind) {
        .Index => true,
        else => false,
    };
    if (!stands_for_builtin && !is_index && hir.type_assertion_operand(expr) == null) {
        return may_store_path;
    }
    if (found := find_module_object_mention(r, expr)) {
        out_mentions.append(ModuleObjectMention{
            expr: expr,
            owner: found.owner,
            object_use: found.object_use,
        })?;
    }
    if (read_k := find_way_that_computed_key_reads(r, expr)) {
        out_mentions.append(ModuleObjectMention{
            expr: expr,
            owner: read_k.owner,
            object_use: read_k.object_use,
        })?;
    }
    if (handed := find_holder_that_member_hands_on(r, expr)) {
        out_mentions.append(ModuleObjectMention{
            expr: expr,
            owner: handed.owner,
            object_use: handed.object_use,
        })?;
    }
    push_ways_that_pattern_reads(r, expr, out_mentions)?;
    return may_store_path;
}

pub fn collect_module_object_mentions(r: *Resolver)! {
    if (r.input.dialect != .Program) return;
    const hir = r.input.hir;
    let holds_path: BuiltinId? = null;
    if (main_name := r.input.names.get(resolve_mod.KNOWN_MAIN)) {
        if (own_m := table.own_member(.Bun, main_name)) {
            holds_path = table.canonical_id(own_m);
        }
    }
    let may_store_path = false;
    let out_mentions = std.array_list.Managed(ModuleObjectMention).init(r.allocator);
    errdefer out_mentions.deinit();
    let found_or_this = r.found_or_this.items;
    let any_read_off = false;
    for (f of found_or_this) {
        if (find_owner(r, f) != null || holds_main_module(r, f)) {
            any_read_off = true;
            break;
        }
    }
    if (r.may_hold_made_require || any_read_off) {
        let cursor: usize = 0;
        for (expr of r.evaluated_exprs()) {
            while (cursor < found_or_this.len && found_or_this[cursor].raw < expr.raw) {
                cursor += 1;
            }
            const at_found = cursor < found_or_this.len && found_or_this[cursor].eql(expr);
            const is_idx = switch (hir.expr(expr).kind) {
                .Index => true,
                else => false,
            };
            if (r.may_hold_made_require || at_found || is_idx || hir.type_assertion_operand(expr) != null) {
                if (push_module_object_mentions_at(r, expr, holds_path, &out_mentions)?) {
                    may_store_path = true;
                }
            }
        }
    } else {
        for (expr of found_or_this) {
            if (push_module_object_mentions_at(r, expr, holds_path, &out_mentions)?) {
                may_store_path = true;
            }
        }
    }
    if (r.exposes_own_module_object) {
        out_mentions.append(ModuleObjectMention{
            expr: ExprId.NONE,
            owner: .OwnFile,
            object_use: .Object,
        })?;
    }
    if (r.exposes_own_require) {
        out_mentions.append(ModuleObjectMention{
            expr: ExprId.NONE,
            owner: .EntryPoint,
            object_use: .Escaped,
        })?;
    }
    r.output.module_object_mentions.deinit();
    r.output.module_object_mentions = out_mentions;
    r.output.may_store_path_of_main_module = may_store_path;
}
