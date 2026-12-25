// Source: bun-v1.5.0 src/aot/builtins/resolve/mentions.rs | Eco: decouple

import resolve_mod from "../resolve.cp";
import mention_use from "./mention_use.cp";
import module_cache from "./module_cache.cp";
import module_objects from "./module_objects.cp";
import module_values from "./module_values.cp";
import paths_mod from "./paths.cp";
import resolver_mod from "./resolver.cp";
import unnamed_uses from "./unnamed_uses.cp";
import written_members from "./written_members.cp";
import runtime_uses from "../runtime_uses.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const SourceDialect = resolve_mod.SourceDialect;
pub const MentionUse = mention_use.MentionUse;
pub const ExprState = resolver_mod.ExprState;
pub const FunctionsReadingThis = resolver_mod.FunctionsReadingThis;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const RoadsToNamespaces = runtime_uses.RoadsToNamespaces;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const CallsForTexts = table.CallsForTexts;
pub const Intrinsic = table.Intrinsic;
pub const Prototype = table.Prototype;
pub const QuietCall = table.QuietCall;
pub const Scope = table.Scope;
pub const WrittenOperand = table.WrittenOperand;
pub const Atom = names_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const BindingStability = resolve_mod.BindingStability;
pub const Decl = resolve_mod.Decl;
pub const FnOwner = resolve_mod.FnOwner;
pub const ImplicitReference = resolve_mod.ImplicitReference;
pub const ImplicitReferenceKind = resolve_mod.ImplicitReferenceKind;
pub const Parent = resolve_mod.Parent;
pub const PatParent = resolve_mod.PatParent;
pub const Constant = resolve_mod.Constant;
pub const FoldedValue = resolve_mod.FoldedValue;
pub const HirFile = resolve_mod.HirFile;
pub const BinOp = resolve_mod.BinOp;
pub const CallId = resolve_mod.CallId;
pub const ExportSpecId = resolve_mod.ExportSpecId;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const FnBody = resolve_mod.FnBody;
pub const FnId = resolve_mod.FnId;
pub const FnKind = resolve_mod.FnKind;
pub const MemberKey = resolve_mod.MemberKey;
pub const PatId = resolve_mod.PatId;
pub const PatKind = resolve_mod.PatKind;
pub const PropKey = resolve_mod.PropKey;
pub const PropKind = resolve_mod.PropKind;
pub const ImportSiteKind = resolve_mod.ImportSiteKind;

pub union(enum) WhoseThis {
    OfFunction: FnId,
    OfFileOrMember,
    Unknown,
}

/// A climb from an expression that is longer than this notes where it came.
pub const STEPS_CLIMBED_WITHOUT_NOTES: u32 = 32;

pub fn expose_in(
    called: *std.array_list.Managed(BuiltinId),
    exposed: *std.array_list.Managed(BuiltinId),
    id: BuiltinId,
)! {
    called.append(id)?;
    if (makes_require(id)) called.append(.ModuleRequire)?;
    if (table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT)) {
        exposed.append(.GlobalThis)?;
    } else if (exposes_members(id)) {
        exposed.append(id)?;
    }
}

/// `require.resolve` is a function of one file, not of the realm, and may be replaced too.
fn may_be_replaced_by_a_method(id: BuiltinId): bool {
    return keeps_what_is_laid_over_it(id) || table.is_callable(table.canonical_id(id));
}

pub fn keeps_what_is_laid_over_it(id: BuiltinId): bool {
    const ent = table.entry(table.canonical_id(id));
    return ent.kind != .Accessor && ent.scope == .Realm;
}

fn exposes_members(id: BuiltinId): bool {
    const mlist = table.members(id);
    const kind = table.entry(id).kind;
    if (kind == .Function || kind == .Method) {
        for (member of mlist) {
            if (table.entry(member).kind != .DataProperty || table.members(member).len > 0) {
                return true;
            }
        }
        return false;
    }
    return mlist.len > 0;
}

const EVENTS_THAT_NATIVE_CODE_DISPATCHES_ON_GLOBAL_OBJECT: [3]string = [ "error", "message", "messageerror" ];

fn contains_id(slice: []const BuiltinId, target: BuiltinId): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}

fn binary_search_u32(slice: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == needle) return true;
        if (slice[mid] < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn hands_out_global_object(id: BuiltinId): bool {
    return contains_id(table.ENTRIES_THAT_HAND_OUT_THE_GLOBAL_OBJECT[0..], table.canonical_id(id));
}

fn is_method_that_hands_out_global_object(id: BuiltinId): bool {
    if (!hands_out_global_object(id)) return false;
    if (holder := table.entry(table.canonical_id(id)).holder) {
        return table.entry(holder).kind == .Prototype;
    }
    return false;
}

fn finds_method_that_hands_out_global_object(holder: BuiltinId, name: BuiltinName?): bool {
    let object = table.canonical_id(holder);
    while (true) {
        for (member of table.members(object)) {
            const name_matches = if (n := name) table.entry(member).name.eql(n) else true;
            if (name_matches && is_method_that_hands_out_global_object(member)) return true;
        }
        switch (table.entry(object).prototype) {
            .Builtin parent => { object = table.canonical_id(parent); },
            .Unknown, .Null => return false,
        }
    }
}

fn adds_listener(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    return canon == .AddEventListener || canon == .EventTargetPrototypeAddEventListener;
}

fn makes_require(id: BuiltinId): bool {
    return table.canonical_id(id) == .NodeModuleCreateRequire;
}

pub fn mentioned_id(state: ExprState): BuiltinId? {
    const intr = switch (state) {
        .Builtin val => return val.path.id,
        .Held val => return val.path.id,
        .Intrinsic i => i,
        .Unvisited, .InProgress, .NotEvaluated, .Unresolved, .DynamicGlobal => return null,
    };
    return switch (intr) {
        .Builtin id => id,
        .Construct id => id,
        .IsHolderWithoutAddedNames id => id,
        .NativeBinding id => id,
        else => null,
    };
}

fn implicit_reference_path(
    allocator: std.mem.Allocator,
    hir: *const HirFile,
    reference: *const ImplicitReference,
): std.array_list.Managed(Atom)! {
    let out = std.array_list.Managed(Atom).init(allocator);
    errdefer out.deinit();
    switch (reference.kind) {
        .DecoratorMetadata dm => switch (dm) {
            .TypeName node => {
                for (text of hir.decorator_entity_texts(node)) { out.append(text)?; }
                return out;
            },
            else => {},
        },
        else => {},
    }
    out.append(reference.name)?;
    return out;
}

pub fn collect_exported_symbols(r: *Resolver)! {
    if (r.facts() != null) return;
    const input = r.input;
    let spec_idx: u32 = 0;
    while (spec_idx < input.hir.export_specs.len) : (spec_idx += 1) {
        const spec_id = ExportSpecId{ raw: spec_idx };
        const spec = input.hir.export_spec(spec_id);
        const exp = input.hir.export_decl(spec.export_decl);
        if (!exp.has_module_specifier && !exp.type_only && !spec.type_only) {
            switch (input.bound.exported_binding(spec_id)) {
                .Symbol sym => r.exported_symbols.put(sym, {})?,
                .Arguments, .CommonJs, .Free => {},
            }
        }
    }
    for (reference of input.bound.runtime.implicit_references()) {
        switch (reference.binding) {
            .Symbol sym => r.exported_symbols.put(sym, {})?,
            .Arguments, .CommonJs, .Free => {},
        }
    }
}

fn note_names_of_jsx_paths(r: *Resolver)! {
    const input = r.input;
    const jsx = input.bound.runtime.jsx_paths();
    const kinds: [2]ImplicitReferenceKind = [ .JsxFactory, .JsxFragment ];
    const written_arr: [2](Atom?) = [ jsx.factory, jsx.fragment ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const written = written_arr[i] ?? continue;
        let has_ref = false;
        for (reference of input.bound.runtime.implicit_references()) {
            if (reference.kind.eql(kinds[i])) { has_ref = true; break; }
        }
        if (!has_ref) continue;
        let path = std.array_list.Managed(Atom).init(r.allocator);
        defer path.deinit();
        let iter = std.mem.splitScalar(u8, input.atoms.bytes(written), '.');
        while (part := iter.next()) {
            path.append(input.atoms.intern(part))?;
        }
        unnamed_uses.note_names_of_path(r, path.items)?;
    }
}

pub fn visit_implicit_references(r: *Resolver)! {
    const input = r.input;
    note_names_of_jsx_paths(r)?;
    for (reference of input.bound.runtime.implicit_references()) {
        switch (reference.binding) {
            .Free => {
                let path = implicit_reference_path(r.allocator, input.hir, &reference)?;
                defer path.deinit();
                switch (paths_mod.resolve_global_path(r, path.items)) {
                    .Builtin value => expose(r, value.path.id)?,
                    else => {},
                }
            },
            .CommonJs variable => module_values.expose_commonjs_variable(r, variable),
            .Symbol, .Arguments => {},
        }
    }
}

pub fn mention(r: *Resolver, id: BuiltinId)! {
    r.output.gets_at_entries_of_module_cache = r.output.gets_at_entries_of_module_cache || module_cache.is_module_cache(id);
    r.output.mentions_text_evaluator_indirectly = r.output.mentions_text_evaluator_indirectly || resolver_mod.evaluates_text(id);
    r.output.mentioned.append(id)?;
}

/// Nothing of the program stands above the object until node:events is loaded. Its text is told
/// what the files of the program do, and exposes the object there.
fn hand_to_code_laid_above(r: *Resolver, id: BuiltinId, is_handed: bool)! {
    switch (r.input.dialect) {
        .Program => {
            r.output.process_reaches_code_on_its_prototypes =
                r.output.process_reaches_code_on_its_prototypes || is_handed;
        },
        .Runtime => { if (is_handed) expose(r, id)?; },
    }
}

pub fn expose(r: *Resolver, id: BuiltinId)! {
    if (r.input.dialect == .Program) {
        r.output.roads_to_namespaces.bitor_assign(RoadsToNamespaces.HANDS_ON_BUILTIN);
    }
    note_escaped_object(r, id)?;
    expose_in(*r.output.called, *r.output.exposed, id)?;
}

fn note_escaped_object(r: *Resolver, id: BuiltinId)! {
    if (runtime_uses.holds_name_of_member_with_code(id)) {
        r.output.escaped_objects.append(table.canonical_id(id))?;
    }
}

pub fn may_be_global_object(r: *Resolver, this_expr: ExprId): bool! {
    const hir = r.input.hir;
    const is_strict = hir.is_strict() && hir.known_evaluations.len == 0;
    if (is_strict || r.input.dialect != .Program) return false;
    return switch (find_whose_this(r, this_expr)?) {
        .OfFunction function => !hir.func(function).is_strict(),
        .OfFileOrMember => false,
        .Unknown => !hir.is_strict(),
    };
}

fn find_whose_this(r: *Resolver, this_expr: ExprId): WhoseThis! {
    let climbed = std.array_list.Managed(ExprId).init(r.allocator);
    defer climbed.deinit();
    const found = climb_to_whose_this(r, this_expr, *climbed)?;
    for (expr of climbed.items) {
        r.whose_this_is_below.put(expr, found)?;
    }
    return found;
}

/// Adds to `climbed` what a later climb need not climb again.
fn climb_to_whose_this(r: *const Resolver, this_expr: ExprId, climbed: *std.array_list.Managed(ExprId)): WhoseThis! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let parent = bound.parent_of_expr(this_expr);
    let steps: u32 = 0;
    while (true) {
        let function: FnId = undefined;
        switch (parent) {
            .Expr user => {
                steps += 1;
                if (steps > STEPS_CLIMBED_WITHOUT_NOTES) {
                    if (found := r.whose_this_is_below.get(user)) return found;
                    climbed.append(user)?;
                }
                parent = bound.parent_of_expr(user);
                continue;
            },
            .Stmt user => { parent = bound.parent_of_stmt(user); continue; },
            .VarInit decl => { parent = bound.parent_of_stmt(bound.var_stmt[decl.idx()]); continue; },
            .Case c => { parent = bound.parent_of_stmt(bound.case_stmt[c.idx()]); continue; },
            .Prop p => { parent = bound.parent_of_expr(bound.prop_owner[p.idx()]); continue; },
            .PropKey p => { parent = bound.parent_of_expr(bound.prop_owner[p.idx()]); continue; },
            .MethodKey p => { parent = bound.parent_of_expr(bound.prop_owner[p.idx()]); continue; },
            .FnBody f => { function = f; },
            .ParamDefault param => { function = bound.param_fn[param.idx()]; },
            .None, .File, .MemberInit => return .OfFileOrMember,
            else => return .Unknown,
        }
        if (hir.func(function).kind == .Arrow) {
            switch (bound.fns[function.idx()].owner) {
                .Expr written => { parent = bound.parent_of_expr(written); },
                else => return .Unknown,
            }
        } else {
            return WhoseThis{ OfFunction: function };
        }
    }
}

fn reads_this(r: *Resolver, function: FnId): bool! {
    if (!r.functions_reading_this_ready) {
        const hir = r.input.hir;
        let idx: u32 = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const expr = ExprId{ raw: idx };
            const kind = hir.expr(expr).kind;
            if (kind != .This && kind != .Super && kind != .Jsx) continue;
            switch (find_whose_this(r, expr)?) {
                .OfFunction owner => r.functions_reading_this.found.put(owner, {})?,
                .OfFileOrMember => {},
                .Unknown => { r.functions_reading_this.is_any_this_of_nobody_known = true; },
            }
        }
        r.functions_reading_this_ready = true;
    }
    return r.functions_reading_this.is_any_this_of_nobody_known
        || r.functions_reading_this.found.contains(function);
}

fn may_answer_what_reads_this(r: *Resolver, getter: ExprId): bool! {
    const hir = r.input.hir;
    return switch (hir.expr(hir.skip_type_assertions(getter)).kind) {
        .Fn function => switch (hir.func(function).body) {
            .Expr answer => may_read_this(r, answer)?,
            .Block, .None => true,
        },
        else => true,
    };
}

pub fn may_read_this(r: *Resolver, operand: ExprId): bool! {
    return may_read_this_behind_constants(r, operand, 0);
}

fn may_read_this_behind_constants(r: *Resolver, raw_operand: ExprId, followed: u32): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const operand = hir.skip_type_assertions(raw_operand);
    return switch (hir.expr(operand).kind) {
        .Fn function => hir.func(function).kind != .Arrow && reads_this(r, function)?,
        .Ident => {
            const name = switch (bound.binding(operand)) {
                .Symbol sym => sym,
                else => return !folds_to_primitive(r, operand),
            };
            const is_stable = bound.binding_stability(name) == .Stable;
            const decls = bound.symbol(name).decls;
            if (decls.len == 1 && is_stable) {
                switch (decls[0]) {
                    .Fn function => return reads_this(r, function)?,
                    .Var pattern => {
                        if (followed < unnamed_uses.MOST_VARIABLES_FOLLOWED) {
                            switch (bound.pat_parent[pattern.idx()]) {
                                .Var declaration => {
                                    if (init_expr := hir.var_decl(declaration).init.some()) {
                                        return may_read_this_behind_constants(r, init_expr, followed + 1);
                                    }
                                },
                                else => {},
                            }
                        }
                        return true;
                    },
                    else => return true,
                }
            }
            return true;
        },
        .Object, .Array, .Class, .Regex, .Template => false,
        .New made => {
            const callee = hir.skip_type_assertions(hir.call(made).callee);
            if (cls := mentioned_id(r.state(callee))) {
                const canon = table.canonical_id(cls);
                return canon == .Proxy || runtime_uses.is_evaluator(canon);
            }
            return true;
        },
        else => !folds_to_primitive(r, operand),
    };
}

/// Unlike may_read_this(), false for a value whose function is not written in this file.
pub fn is_function_reading_this(r: *Resolver, raw_value: ExprId): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let value = hir.skip_type_assertions(raw_value);
    let step: u32 = 0;
    while (step <= unnamed_uses.MOST_VARIABLES_FOLLOWED) : (step += 1) {
        switch (hir.expr(value).kind) {
            .Fn function => return hir.func(function).kind != .Arrow && reads_this(r, function)?,
            .Ident => {},
            else => return false,
        }
        const name = switch (bound.binding(value)) {
            .Symbol sym => sym,
            else => return false,
        };
        const decls = bound.symbol(name).decls;
        if (decls.len != 1) return false;
        switch (decls[0]) {
            .Fn function => return reads_this(r, function)?,
            .Var pattern => switch (bound.pat_parent[pattern.idx()]) {
                .Var declaration => {
                    if (init_expr := hir.var_decl(declaration).init.some()) {
                        value = hir.skip_type_assertions(init_expr);
                    } else {
                        return false;
                    }
                },
                else => return false,
            },
            else => return false,
        }
    }
    return false;
}

fn is_stored_over_by_what_may_read_this(r: *Resolver, member: ExprId, id: BuiltinId): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    if (r.input.dialect != .Program || !may_be_replaced_by_a_method(id)) return false;
    const stored_to = r.outermost_assertion_of(member);
    switch (bound.parent_of_expr(stored_to)) {
        .Expr store => switch (hir.expr(store).kind) {
            .Assign a => {
                if (a.target.eql(stored_to)) {
                    let preserves_fn = true;
                    if (op := a.op) {
                        preserves_fn = (op == .And || op == .Or || op == .Nullish);
                    }
                    return preserves_fn && may_read_this(r, a.value)?;
                }
                return bound.is_write_only_access(hir, stored_to);
            },
            else => return bound.is_write_only_access(hir, stored_to),
        },
        else => return bound.is_write_only_access(hir, stored_to),
    }
}

fn lays_what_may_read_this_over_member(
    r: *Resolver,
    object: ExprId,
    name: Atom,
    descriptor: ExprId,
): bool! {
    const hir = r.input.hir;
    const holder = r.value_of(object) ?? r.held_value_of(object);
    const member_opt = if (h := holder) paths_mod.find_named_member(r, h, name) else null;
    const properties = switch (hir.expr(hir.skip_type_assertions(descriptor)).kind) {
        .Object p => p,
        else => return true,
    };
    if (r.input.dialect != .Program) return false;
    const member = member_opt ?? return false;
    const cid = table.canonical_id(member.id);
    if (table.entry(cid).scope != .Realm && !table.is_callable(cid)) return false;
    for (prop_id of properties) {
        const property = hir.prop(prop_id);
        switch (property.key) {
            .Name kname => {
                if (kname.eql(resolve_mod.KNOWN_VALUE) && may_read_this(r, property.value)?) return true;
                if (kname.eql(resolve_mod.KNOWN_GET) && may_answer_what_reads_this(r, property.value)?) return true;
            },
            else => {},
        }
    }
    return false;
}

fn note_name_that_tests_may_lay_above(r: *Resolver, id: BuiltinId, name: Atom)! {
    if (r.input.runs_tests
        && r.input.dialect == .Program
        && table.entry(table.canonical_id(id)).kind == .Namespace)
    {
        r.output.names_asked_for_that_are_not_listed.append(resolver_mod.BuiltinAtomPair{ id: id, name: name })?;
    }
}

fn lists_member(r: *const Resolver, object: BuiltinId, name: Atom): bool {
    if (bname := r.input.names.get(name)) {
        return table.own_member(written_members.holder_of(object), bname) != null;
    }
    return false;
}

fn note_names_that_tests_may_lay_above(r: *Resolver, id: BuiltinId, holders: []const ExprId)! {
    const hir = r.input.hir;
    for (holder of holders) {
        const member = module_objects.find_member_of(r, holder) ?? continue;
        const mk = hir.member_key(member) ?? continue;
        let name: Atom = undefined;
        switch (mk.key) {
            .Name n => { name = n; },
            .Computed key => {
                const folded = unnamed_uses.find_constant_that_key_is(r, key);
                const s_opt: Atom? = switch (folded) {
                    .Constant c => switch (c) { .String s => s, else => null },
                    .ConstantOutsideDeadZone c => switch (c) { .String s => s, else => null },
                    .Unknown => null,
                };
                if (s := s_opt) {
                    if (!lists_member(r, id, s)) { name = s; } else continue;
                } else continue;
            },
            .PrivateName => continue,
        }
        if (mentioned_id(r.state(member)) == null) {
            note_name_that_tests_may_lay_above(r, id, name)?;
        }
    }
}

fn find_where_variable_holds_what_is_stored(r: *Resolver, stored: ExprId): std.array_list.Managed(ExprId)! {
    let out = std.array_list.Managed(ExprId).init(r.allocator);
    errdefer out.deinit();
    const hir = r.input.hir;
    const bound = r.input.bound;
    const assignment = switch (bound.parent_of_expr(r.outermost_assertion_of(stored))) {
        .Expr a => a,
        else => return out,
    };
    const assign_data = switch (hir.expr(assignment).kind) {
        .Assign a => a,
        else => return out,
    };
    if (assign_data.op != null) return out;
    const variable = switch (bound.binding(assign_data.target)) {
        .Symbol sym => sym,
        else => return out,
    };
    if (!r.input.runs_tests || !hir.skip_type_assertions(assign_data.value).eql(stored)) return out;
    const names = r.names_of(variable)?;
    for (n of names) { out.append(n)?; }
    out.append(assignment)?;
    return out;
}

pub fn find_receiver_handed_to_operands(r: *Resolver, function: ExprId, id: BuiltinId): (BuiltinId?)! {
    const hir = r.input.hir;
    if (r.input.dialect != .Program) return null;
    const ent_id = table.canonical_id(id);
    let last_called: usize? = null;
    for (item of table.OPERANDS_CALLED_WITH_RECEIVER) {
        if (item.id == ent_id) {
            const pos = usize(item.arg_index);
            if (prev := last_called) {
                if (pos > prev) last_called = pos;
            } else {
                last_called = pos;
            }
        }
    }
    const max_pos = last_called ?? return null;
    const call = switch (mention_use.classify_use(r, function)) {
        .Called c => c,
        else => return null,
    };
    const operands = switch (hir.expr(call).kind) {
        .Call c => c,
        else => return null,
    };
    const mk = hir.member_key(function) ?? return null;
    const receiver = mentioned_id(r.state(hir.skip_type_assertions(mk.object))) ?? return null;
    const args = hir.ids(hir.call(operands).args);
    const limit = if (args.len < max_pos + 1) args.len else max_pos + 1;
    let index: usize = 0;
    while (index < limit) : (index += 1) {
        const operand = args[index];
        if (hir.expr(operand).kind == .Spread) return receiver;
        let is_called_pos = false;
        for (item of table.OPERANDS_CALLED_WITH_RECEIVER) {
            if (item.id == ent_id && usize(item.arg_index) == index) { is_called_pos = true; break; }
        }
        if (is_called_pos && may_read_this(r, operand)?) return receiver;
    }
    return null;
}

pub fn find_receiver_held_as_answer(r: *const Resolver, function: ExprId, id: BuiltinId): BuiltinId? {
    const hir = r.input.hir;
    const mk = hir.member_key(function) ?? return null;
    const receiver = mentioned_id(r.state(hir.skip_type_assertions(mk.object))) ?? return null;
    if (!contains_id(table.ENTRIES_THAT_MAY_ANSWER_RECEIVER[0..], table.canonical_id(id))) return null;
    const call = switch (mention_use.classify_use(r, function)) {
        .Called c => c,
        else => return null,
    };
    if (!is_answer_dropped(r, call) || mention_use.is_handed_to_code_laid_above(r, call, receiver)) {
        return receiver;
    }
    return null;
}

fn find_global_read_off(r: *const Resolver, this_expr: ExprId): BuiltinId? {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const member = module_objects.find_member_of(r, this_expr) ?? return null;
    const mk = hir.member_key(member) ?? return null;
    const name = switch (mk.key) {
        .Name n => n,
        else => return null,
    };
    if (bound.is_write_only_access(hir, r.outermost_assertion_of(member))) return null;
    if (g := paths_mod.find_global(r, name)) return g.id;
    return null;
}

pub fn find_global_out_of_sight_through(r: *Resolver, this_expr: ExprId): (BuiltinId?)! {
    if (!may_be_global_object(r, this_expr)?) return null;
    if (r.input.hir.expr(this_expr).kind == .Super) return .GlobalThis;
    return switch (mention_use.classify_use(r, this_expr)) {
        .Inspected, .Called => null,
        .Holder => find_global_read_off(r, this_expr),
        .ReadByComputedKey, .Aliased, .Destructured, .Exposed => .GlobalThis,
    };
}

pub fn classify_mentions(r: *Resolver)! {
    if (r.may_hold_made_require) {
        for (expr of r.evaluated_exprs()) { classify_mention(r, expr)?; }
        return;
    }
    let index: usize = 0;
    while (index < r.found_or_this.items.len) : (index += 1) {
        classify_mention(r, r.found_or_this.items[index])?;
    }
}

fn classify_mention(r: *Resolver, expr: ExprId)! {
    let state = r.state(expr);
    if (state == .Unresolved) {
        const kind = r.input.hir.expr(expr).kind;
        if (kind == .This || kind == .Super) {
            if (global := find_global_out_of_sight_through(r, expr)?) {
                mention(r, global)?;
                expose(r, global)?;
            }
            return;
        }
        if (made := module_objects.find_made_require(r, expr)) {
            state = ExprState{ Held: made };
        } else {
            return;
        }
    }
    switch (state) {
        .DynamicGlobal path => {
            mention(r, path.id)?;
            expose(r, path.id)?;
            return;
        },
        .Intrinsic intr => switch (intr) {
            .LinkedFunction function => {
                r.output.linked_functions.append(function)?;
                return;
            },
            else => {},
        },
        else => {},
    }
    const id = mentioned_id(state) ?? return;
    const is_held = switch (state) { .Held => true, else => false };
    const makes_value = !is_held || r.input.hir.member_key(expr) != null;
    if (makes_value && is_called_with_other_texts(r, expr, id)) {
        r.output.called_with_other_texts.append(id)?;
    } else if (makes_value && is_only_called_without_other_code(r, expr)) {
        r.output.called_without_other_code.append(id)?;
    } else if (makes_value) {
        r.output.mentioned.append(id)?;
    }
    if (global := find_global_handed_out(r, expr, id)) {
        r.output.method_that_hands_out_global_object_may_come_out = true;
        mention(r, global)?;
        expose(r, global)?;
    }
    if (module_cache.is_module_cache(id)) module_cache.note_use_of_module_cache(r, expr)?;
    if (module_cache.is_table_of_loaders(id)) module_cache.note_use_of_table_of_loaders(r, expr)?;
    if (module_cache.is_function_that_loader_calls(id)) module_cache.note_use_of_function_that_loader_calls(r, expr);
    const is_handed = mention_use.is_handed_to_code_laid_above(r, expr, id);
    hand_to_code_laid_above(r, id, is_handed)?;
    r.output.inspects_prototype_chain_of_process =
        r.output.inspects_prototype_chain_of_process || mention_use.is_asked_for_member_of_node_events(r, expr, id);
    if (receiver := find_receiver_handed_to_operands(r, expr, id)?) expose(r, receiver)?;
    if (receiver := find_receiver_held_as_answer(r, expr, id)) expose(r, receiver)?;
    if (is_stored_over_by_what_may_read_this(r, expr, id)?) {
        let holder_opt: BuiltinId? = null;
        if (mk := r.input.hir.member_key(expr)) {
            holder_opt = mentioned_id(r.state(r.input.hir.skip_type_assertions(mk.object)));
        } else {
            const is_builtin = switch (r.state(expr)) { .Builtin => true, else => false };
            if (is_builtin) {
                if (h := table.entry(id).holder) {
                    if (table.canonical_id(h) == .GlobalThis) holder_opt = h;
                }
            }
        }
        if (holder := holder_opt) expose(r, holder)?;
    }
    mention_members_read_under_written_keys(r, expr)?;
    const m_use = mention_use.classify_use(r, expr);
    const changes_member = is_stored_to_member(r, expr)
        && !table.has_flag(table.canonical_id(id), BuiltinFlags.IS_GLOBAL_OBJECT);
    if (m_use == .Exposed || module_cache.is_stored_to(r, expr) || changes_member) {
        note_escaped_object(r, id)?;
    }
    switch (m_use) {
        .Called call => {
            if (!is_import_site(r, call) && !unnamed_uses.asks_for_symbol_that_host_ignores(r, call, id)) {
                r.output.called.append(id)?;
                if (makes_require(id) && module_objects.find_made_require(r, call) == null) {
                    r.output.called.append(.ModuleRequire)?;
                }
            }
        },
        .Holder => {
            const single: [1]ExprId = [ expr ];
            note_names_that_tests_may_lay_above(r, id, single[0..])?;
        },
        .Inspected => {
            if (mention_use.is_handed_to_hook_of_instanceof_alone(r, expr)) {
                r.output.handed_to_hooks_of_instanceof.append(id)?;
            } else {
                if (mention_use.is_receiver(r, expr)) {
                    r.output.receivers.append(table.canonical_id(id))?;
                }
                mention_use.note_imported_replacements(r, expr, id)?;
                let holders = find_where_variable_holds_what_is_stored(r, expr)?;
                defer holders.deinit();
                note_names_that_tests_may_lay_above(r, id, holders.items)?;
            }
        },
        .Aliased => {
            r.output.aliases_global_object =
                r.output.aliases_global_object || table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT);
        },
        .ReadByComputedKey => {
            const single: [1]ExprId = [ expr ];
            note_names_that_tests_may_lay_above(r, id, single[0..])?;
            module_cache.note_holder_of_loader_functions_out_of_sight(r, expr, id)?;
            expose(r, id)?;
        },
        .Exposed => {
            if (mention_use.is_handed_to_hook_of_instanceof_alone(r, expr)) {
                module_cache.note_holder_of_loader_functions_out_of_sight(r, expr, id)?;
                r.output.handed_to_hooks_of_instanceof.append(id)?;
            } else {
                module_cache.note_holder_of_loader_functions_out_of_sight(r, expr, id)?;
                expose_to_user(r, expr, id)?;
            }
        },
        .Destructured pattern => {
            if (val := r.value_of(expr) ?? r.held_value_of(expr)) {
                destructure(r, val, pattern)?;
            } else {
                module_cache.note_holder_of_loader_functions_out_of_sight(r, expr, id)?;
                expose(r, id)?;
            }
        },
    }
}

fn is_stored_to_member(r: *const Resolver, raw_object: ExprId): bool {
    const object = r.outermost_assertion_of(raw_object);
    const member = switch (r.input.bound.parent_of_expr(object)) {
        .Expr m => m,
        else => return false,
    };
    const mk = r.input.hir.member_key(member) ?? return false;
    return mk.object.eql(object) && (module_cache.is_stored_to(r, member) || mention_use.is_deleted(r, member));
}

fn mention_members_read_under_written_keys(r: *Resolver, holder: ExprId)! {
    const hir = r.input.hir;
    const written = r.outermost_assertion_of(holder);
    let user: ExprId = undefined;
    switch (r.input.bound.parent_of_expr(written)) {
        .Expr u => { user = u; },
        else => { return; },
    }
    let key_opt: ExprId? = null;
    if (mk := hir.member_key(user)) {
        if (mk.object.eql(written)) {
            switch (mk.key) {
                .Computed k => { key_opt = k; },
                else => {},
            }
        }
    }
    if (key_opt == null) {
        if (found := find_call_taking_first(r, written)) {
            const is_reader = found.function == table.canonical_id(.ReflectGet)
                || found.function == table.canonical_id(.ReflectGetOwnPropertyDescriptor)
                || found.function == table.canonical_id(.ObjectGetOwnPropertyDescriptor);
            if (is_reader) {
                const args = hir.ids(hir.call(found.call).args);
                if (args.len > 1) key_opt = args[1];
            }
        }
    }
    const obj_opt = r.value_of(holder) ?? r.held_value_of(holder);
    if (key := key_opt) {
        if (object := obj_opt) {
            mention_members_under_written_key(r, object, key)?;
        }
    }
}

fn mention_members_under_written_key(r: *Resolver, object: ResolvedValue, key: ExprId)! {
    let names = paths_mod.find_names_written_as_key(r, key)?;
    defer names.deinit();
    for (name of names.items) {
        if (member := paths_mod.find_member(r, object, name)) {
            mention(r, member.id)?;
        }
    }
}

struct CallTakingFirst {
    user: ExprId,
    call: CallId,
    function: BuiltinId,
}

fn find_call_taking_first(r: *const Resolver, operand: ExprId): CallTakingFirst? {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const user = switch (bound.parent_of_expr(operand)) {
        .Expr u => u,
        else => return null,
    };
    const call = switch (hir.expr(user).kind) {
        .Call c => c,
        else => return null,
    };
    const args = hir.ids(hir.call(call).args);
    if (args.len == 0 || !args[0].eql(operand)) return null;
    const callee = hir.skip_type_assertions(hir.call(call).callee);
    const function = mentioned_id(r.state(callee)) ?? return null;
    return CallTakingFirst{ user: user, call: call, function: table.canonical_id(function) };
}

fn is_answer_dropped(r: *const Resolver, call: ExprId): bool {
    return mention_use.classify_use(r, call) == .Inspected;
}

struct StepEntry {
    value: ExprId,
    steps: u32,
}

fn count_steps_up_where_only_looked_at(r: *Resolver, start_value: ExprId): (u32?)! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const is_of_bun = r.input.dialect == .Runtime;
    let most: u32 = 0;
    let pending = std.array_list.Managed(StepEntry).init(r.allocator);
    defer pending.deinit();
    pending.append(StepEntry{ value: start_value, steps: 0 })?;
    while (item := pending.pop()) {
        switch (mention_use.classify_use(r, item.value)) {
            .Inspected => { if (item.steps > most) most = item.steps; },
            .Aliased => {
                const declaration = switch (bound.parent_of_expr(r.outermost_assertion_of(item.value))) {
                    .VarInit d => d,
                    else => return null,
                };
                const holder = switch (bound.initialized_binding(hir.var_decl(declaration).pat)) {
                    .Symbol sym => sym,
                    else => return null,
                };
                if (item.steps > most) most = item.steps;
                const names = r.names_of(holder)?;
                for (read of names) {
                    pending.append(StepEntry{ value: read, steps: item.steps })?;
                }
            },
            .Exposed => {
                const operand = r.outermost_assertion_of(item.value);
                const found = find_call_taking_first(r, operand) ?? return null;
                if (found.function == .ObjectGetPrototypeOf || found.function == .ReflectGetPrototypeOf) {
                    pending.append(StepEntry{ value: found.user, steps: item.steps + 1 })?;
                } else if (found.function == .ReflectSetPrototypeOf && is_of_bun) {
                    if (item.steps > most) most = item.steps;
                } else if (found.function == .ObjectSetPrototypeOf && is_of_bun && is_answer_dropped(r, found.user)) {
                    if (item.steps > most) most = item.steps;
                } else {
                    return null;
                }
            },
            .Holder, .ReadByComputedKey, .Called, .Destructured => return null,
        }
    }
    return most;
}

fn hands_holder_to_nobody(r: *const Resolver, descriptor: ExprId): bool {
    const hir = r.input.hir;
    const properties = switch (hir.expr(hir.skip_type_assertions(descriptor)).kind) {
        .Object p => p,
        else => return false,
    };
    for (prop_id of properties) {
        const property = hir.prop(prop_id);
        const name = switch (property.key) {
            .Name n => n,
            else => return false,
        };
        const is_accessor = name.eql(resolve_mod.KNOWN_GET) || name.eql(resolve_mod.KNOWN_SET);
        switch (property.kind) {
            .Init => {
                if (is_accessor) {
                    const func_expr = hir.skip_type_assertions(property.value);
                    const is_arrow = switch (hir.expr(func_expr).kind) {
                        .Fn f => hir.func(f).kind == .Arrow,
                        else => false,
                    };
                    if (!is_arrow) return false;
                }
            },
            .Shorthand, .Method => { if (is_accessor) return false; },
            .Spread, .Getter, .Setter => return false,
        }
    }
    return true;
}

fn expose_to_user(r: *Resolver, object: ExprId, id: BuiltinId)! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const operand = r.outermost_assertion_of(object);
    switch (bound.parent_of_expr(operand)) {
        .Expr user => switch (hir.expr(user).kind) {
            .Binary b => {
                if (b.op == .In && b.right.eql(operand)) {
                    search_for(r, object, id, b.left)?;
                    return;
                }
            },
            else => {},
        },
        else => {},
    }
    const found_opt = find_call_taking_first(r, operand);
    if (found_opt == null) {
        expose(r, id)?;
        return;
    }
    const found = found_opt.?;
    const climbs = found.function == .ObjectGetPrototypeOf || found.function == .ReflectGetPrototypeOf;
    if (climbs) {
        if (further := count_steps_up_where_only_looked_at(r, found.user)?) {
            r.output.inspects_prototype_chain_of_process =
                r.output.inspects_prototype_chain_of_process
                || (further > 0 && mention_use.stands_below_prototype_linked_anew(r, id));
            return;
        }
    }
    const args = hir.ids(hir.call(found.call).args);
    const second: ExprId? = if (args.len > 1) args[1] else null;
    const third: ExprId? = if (args.len > 2) args[2] else null;
    if (found.function == .ReflectDefineProperty) {
        if (key := second) {
            if (descriptor := third) {
                if (hands_holder_to_nobody(r, descriptor)
                    && !defines_what_may_read_this_over_member(r, object, key, descriptor)?)
                {
                    search_for(r, object, id, key)?;
                    return;
                }
            }
        }
    } else if (found.function == .ObjectDefineProperty) {
        if (key := second) {
            if (descriptor := third) {
                if (is_answer_dropped(r, found.user)
                    && hands_holder_to_nobody(r, descriptor)
                    && !defines_what_may_read_this_over_member(r, object, key, descriptor)?)
                {
                    r.output.global_object_may_be_looked_through =
                        r.output.global_object_may_be_looked_through
                        || table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT);
                    search_for(r, object, id, key)?;
                    return;
                }
            }
        }
    } else if (found.function == .ObjectDefineProperties) {
        if (descriptors := second) {
            if (is_answer_dropped(r, found.user)) {
                r.output.global_object_may_be_looked_through =
                    r.output.global_object_may_be_looked_through
                    || table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT);
                search_for_keys_of(r, object, id, descriptors)?;
                return;
            }
        }
    }
    expose(r, id)?;
}

fn defines_what_may_read_this_over_member(
    r: *Resolver,
    object: ExprId,
    key: ExprId,
    descriptor: ExprId,
): bool! {
    return switch (r.input.hir.expr(r.input.hir.skip_type_assertions(key)).kind) {
        .String name => lays_what_may_read_this_over_member(r, object, name, descriptor),
        else => false,
    };
}

fn search_for(r: *Resolver, object: ExprId, id: BuiltinId, key: ExprId)! {
    const hir = r.input.hir;
    switch (hir.expr(hir.skip_type_assertions(key)).kind) {
        .String name => {
            if (!mention_use.is_inherited_object_prototype_member(r, id, name)) {
                r.output.inspects_prototype_chain_of_process =
                    r.output.inspects_prototype_chain_of_process
                    || mention_use.is_inherited_from_node_events(r, id, name);
                mention_member(r, object, name)?;
                return;
            }
        },
        else => {},
    }
    expose(r, id)?;
}

fn search_for_keys_of(r: *Resolver, object: ExprId, id: BuiltinId, descriptors: ExprId)! {
    const hir = r.input.hir;
    const properties = switch (hir.expr(hir.skip_type_assertions(descriptors)).kind) {
        .Object p => p,
        else => { expose(r, id)?; return; },
    };
    for (prop_id of properties) {
        const property = hir.prop(prop_id);
        const name = switch (property.key) {
            .Name n => n,
            else => { expose(r, id)?; return; },
        };
        if (mention_use.is_inherited_object_prototype_member(r, id, name)
            || lays_what_may_read_this_over_member(r, object, name, property.value)?
            || property.kind != .Init
            || !hands_holder_to_nobody(r, property.value))
        {
            expose(r, id)?;
            return;
        }
    }
    for (prop_id of properties) {
        switch (hir.prop(prop_id).key) {
            .Name name => mention_member(r, object, name)?,
            else => {},
        }
    }
}

fn mention_member(r: *Resolver, object: ExprId, name: Atom)! {
    if (holder := r.value_of(object) ?? r.held_value_of(object)) {
        if (member := paths_mod.find_named_member(r, holder, name)) {
            mention(r, member.id)?;
        }
    }
}

fn walks_lists_as_the_language_says(r: *const Resolver): bool {
    const input = r.input;
    if (input.runs_tests) return false;
    const stays_iter = table.is_locked(.ArrayPrototypeSymbolIterator)
        && !binary_search_u32(input.replaced, BuiltinId.ArrayPrototypeSymbolIterator.to_wire());
    const stays_next = table.is_locked(.ArrayIteratorPrototypeNext)
        && !binary_search_u32(input.replaced, BuiltinId.ArrayIteratorPrototypeNext.to_wire());
    return stays_iter && stays_next;
}

fn is_other_text(input: *const resolve_mod.ResolveInput, listed: *const CallsForTexts, value: Constant): bool {
    return switch (value) {
        .String text => {
            if (name := input.names.get(text)) {
                for (t of listed.texts) { if (t.eql(name)) return false; }
            }
            return true;
        },
        .Undefined, .Null, .Boolean, .Number, .BigInt => false,
    };
}

fn writes_other_text(r: *Resolver, call: CallId, listed: *const CallsForTexts): bool {
    const input = r.input;
    const hir = input.hir;
    const position = usize(listed.argument);
    const args = hir.ids(hir.call(call).args);
    if (args.len <= position) return false;
    let i: usize = 0;
    while (i <= position) : (i += 1) {
        if (hir.expr(args[i]).kind == .Spread) return false;
    }
    const operand = hir.skip_type_assertions(args[position]);
    const folded = input.decisions.constant(hir, operand);
    switch (folded) {
        .Constant val => return is_other_text(input, listed, val),
        .ConstantOutsideDeadZone val => return is_other_text(input, listed, val),
        .Unknown => {
            if (!walks_lists_as_the_language_says(r)) return false;
            const known = r.known_set(operand);
            if (known.len == 0) return false;
            for (val of known) {
                if (!is_other_text(input, listed, val)) return false;
            }
            return true;
        },
    }
}

pub fn folds_to_primitive(r: *const Resolver, expr: ExprId): bool {
    return switch (r.input.decisions.constant(r.input.hir, expr)) {
        .Constant, .ConstantOutsideDeadZone => true,
        .Unknown => false,
    };
}

fn writes_operand(r: *const Resolver, raw_operand: ExprId?, expected: WrittenOperand): bool {
    const hir = r.input.hir;
    const operand = if (op := raw_operand) hir.skip_type_assertions(op) else null;
    if (op := operand) {
        if (hir.expr(op).kind == .Spread) return false;
    }
    let written: Constant? = null;
    if (op := operand) {
        switch (r.input.decisions.constant(hir, op)) {
            .Constant val => { written = val; },
            .ConstantOutsideDeadZone val => { written = val; },
            .Unknown => {},
        }
    }
    return switch (expected) {
        .Any, .AnyFurther => true,
        .Function => {
            if (op := operand) {
                return switch (hir.expr(op).kind) {
                    .Fn function => hir.func(function).kind == .Arrow,
                    else => false,
                };
            }
            return false;
        },
        .Integer spec => {
            if (operand == null) return spec.may_be_left_out;
            if (w := written) {
                return switch (w) {
                    .Number num => {
                        const is_neg_zero = num == 0.0 && std.math.signbit(num);
                        return @trunc(num) == num
                            && !is_neg_zero
                            && num >= @as(f64, @floatFromInt(spec.least))
                            && num <= @as(f64, @floatFromInt(spec.most));
                    },
                    else => false,
                };
            }
            return false;
        },
        .PrimitivesFurther spec => {
            if (w := written) {
                return switch (w) {
                    .Null => spec.@"null",
                    .Boolean => spec.boolean,
                    .Number => spec.number,
                    .String => spec.str,
                    else => false,
                };
            }
            return false;
        },
    };
}

fn writes_operands(r: *const Resolver, call: CallId, expected: []const WrittenOperand): bool {
    const args = r.input.hir.ids(r.input.hir.call(call).args);
    let arg_idx: usize = 0;
    for (exp of expected) {
        switch (exp) {
            .AnyFurther, .PrimitivesFurther => {
                while (arg_idx < args.len) : (arg_idx += 1) {
                    if (!writes_operand(r, args[arg_idx], exp)) return false;
                }
                return true;
            },
            else => {
                const next_arg: ExprId? = if (arg_idx < args.len) args[arg_idx] else null;
                if (arg_idx < args.len) arg_idx += 1;
                if (!writes_operand(r, next_arg, exp)) return false;
            },
        }
    }
    return arg_idx == args.len;
}

pub fn find_quiet_call(r: *const Resolver, call_expr: ExprId): (*const QuietCall)? {
    const operands = switch (r.input.hir.expr(call_expr).kind) {
        .Call c => c,
        else => return null,
    };
    const id = mentioned_id(r.state(r.input.hir.call(operands).callee)) ?? return null;
    const ent = table.entry(table.canonical_id(id));
    if (r.input.dialect != .Program || table.entry_calls_for_texts(ent).len > 0) return null;
    const quiets = table.entry_calls_that_run_no_other_code(ent);
    let i: usize = 0;
    while (i < quiets.len) : (i += 1) {
        if (writes_operands(r, operands, quiets[i].operands)) return &quiets[i];
    }
    return null;
}

pub fn is_function_that_quiet_call_wants(r: *const Resolver, function: ExprId): bool {
    const hir = r.input.hir;
    const call = switch (r.input.bound.parent_of_expr(function)) {
        .Expr c => c,
        else => return false,
    };
    const quiet = find_quiet_call(r, call) ?? return false;
    const operands = switch (hir.expr(call).kind) {
        .Call c => c,
        else => return false,
    };
    if (!hands_on_no_object(r, call, quiet)) return false;
    const args = hir.ids(hir.call(operands).args);
    let pos: usize = 0;
    while (pos < args.len) : (pos += 1) {
        if (args[pos].eql(function)) {
            return pos < quiet.operands.len && quiet.operands[pos] == .Function;
        }
    }
    return false;
}

pub fn hands_on_no_object(r: *const Resolver, call: ExprId, quiet: *const QuietCall): bool {
    if (quiet.answers_primitive) return true;
    return switch (r.input.bound.parent_of_expr(call)) {
        .Stmt => mention_use.classify_use(r, call) == .Inspected,
        .FnBody function => switch (r.input.bound.fns[function.idx()].owner) {
            .Expr written => is_function_that_quiet_call_wants(r, written),
            else => false,
        },
        else => false,
    };
}

fn is_only_called_without_other_code(r: *const Resolver, function: ExprId): bool {
    const call = switch (mention_use.classify_use(r, function)) {
        .Called c => c,
        else => return false,
    };
    if (quiet := find_quiet_call(r, call)) return hands_on_no_object(r, call, quiet);
    return false;
}

fn is_called_with_other_texts(r: *Resolver, function: ExprId, id: BuiltinId): bool {
    const lists = table.entry_calls_for_texts(table.entry(table.canonical_id(id)));
    if (lists.len == 0) return false;
    const call = switch (mention_use.classify_use(r, function)) {
        .Called c => c,
        else => return false,
    };
    const operands = switch (r.input.hir.expr(call).kind) {
        .Call c => c,
        else => return false,
    };
    if (mention_use.classify_use(r, call) != .Inspected) return false;
    for (listed of lists) {
        if (!writes_other_text(r, operands, &listed)) return false;
    }
    return true;
}

pub fn is_taken_as_value(r: *const Resolver, read: ExprId): bool {
    const hir = r.input.hir;
    const is_super = if (mk := hir.member_key(read)) hir.expr(mk.object).kind == .Super else false;
    return switch (mention_use.classify_use(r, read)) {
        .Inspected => false,
        .Called user => {
            if (is_super) return true;
            return switch (hir.expr(user).kind) {
                .Call call => !hir.skip_type_assertions(hir.call(call).callee).eql(read),
                .TaggedTemplate call => !hir.skip_type_assertions(hir.call(call).callee).eql(read),
                else => true,
            };
        },
        else => true,
    };
}

fn is_handed_to_what_hands_out_what_lies_under_keys(r: *const Resolver, holder: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const user = switch (bound.parent_of_expr(r.outermost_assertion_of(holder))) {
        .Expr u => u,
        else => return false,
    };
    const call = switch (hir.expr(user).kind) {
        .Call c => c,
        else => return false,
    };
    const callee = hir.skip_type_assertions(hir.call(call).callee);
    if (function := mentioned_id(r.state(callee))) {
        return contains_id(table.ENTRIES_HANDING_OUT_WHAT_LIES_UNDER_KEYS[0..], table.canonical_id(function));
    }
    return false;
}

fn is_handed_to_nobody(r: *const Resolver, prototype: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const user = switch (bound.parent_of_expr(r.outermost_assertion_of(prototype))) {
        .Expr u => u,
        else => return false,
    };
    return switch (hir.expr(user).kind) {
        .Binary b => b.op == .In && hir.skip_type_assertions(b.right).eql(prototype),
        .Call call => {
            const args = hir.ids(hir.call(call).args);
            return args.len > 0
                && hir.skip_type_assertions(args[0]).eql(prototype)
                && written_members.is_run_by_plain_call(r, user, .ObjectCreate);
        },
        else => false,
    };
}

fn is_prototype_that_is_handed_on(r: *const Resolver, holder: ExprId, id: BuiltinId): bool {
    return table.entry(table.canonical_id(id)).kind == .Prototype && !is_handed_to_nobody(r, holder);
}

fn takes_method_that_hands_out_global_object_off(r: *const Resolver, holder: ExprId, id: BuiltinId): bool {
    return switch (mention_use.classify_use(r, holder)) {
        .Inspected, .Called, .Aliased => false,
        .Holder => {
            const read = switch (r.input.bound.parent_of_expr(holder)) {
                .Expr e => e,
                else => return false,
            };
            const mk = r.input.hir.member_key(read) ?? return false;
            const name = switch (mk.key) {
                .Name n => n,
                else => return false,
            };
            if (bname := r.input.names.get(name)) {
                return finds_method_that_hands_out_global_object(id, bname) && is_taken_as_value(r, read);
            }
            return false;
        },
        .Exposed => {
            if (!is_prototype_that_is_handed_on(r, holder, id)
                && !is_handed_to_what_hands_out_what_lies_under_keys(r, holder))
            {
                return false;
            }
            return finds_method_that_hands_out_global_object(id, null);
        },
        .ReadByComputedKey, .Destructured => finds_method_that_hands_out_global_object(id, null),
    };
}

pub fn find_global_handed_out(r: *const Resolver, expr: ExprId, id: BuiltinId): BuiltinId? {
    const hands_it_out = r.input.dialect == .Program
        && (takes_method_that_hands_out_global_object_off(r, expr, id)
            || (hands_out_global_object(id)
                && !listens_for_event_that_program_alone_dispatches(r, expr, id)));
    return if (hands_it_out) .GlobalThis else null;
}

fn listens_for_event_that_program_alone_dispatches(r: *const Resolver, function: ExprId, id: BuiltinId): bool {
    if (!adds_listener(id)) return false;
    const call = switch (mention_use.classify_use(r, function)) {
        .Called c => c,
        else => return false,
    };
    const operands = switch (r.input.hir.expr(call).kind) {
        .Call c => c,
        else => return false,
    };
    const args = r.input.hir.ids(r.input.hir.call(operands).args);
    if (args.len == 0) return false;
    const text = r.constant_text(args[0]) ?? return false;
    const bytes = r.input.atoms.bytes(text);
    for (ev of EVENTS_THAT_NATIVE_CODE_DISPATCHES_ON_GLOBAL_OBJECT) {
        if (std.mem.eql(u8, bytes, ev)) return false;
    }
    return true;
}

fn is_import_site(r: *const Resolver, call: ExprId): bool {
    return r.input.targets.has_site(ImportSiteKind{ Require: call })
        || r.input.targets.has_site(ImportSiteKind{ ImportMetaRequire: call })
        || r.input.targets.has_site(ImportSiteKind{ GetBuiltinModule: call });
}

struct DestructureItem {
    holder: ResolvedValue,
    pattern: PatId,
}

fn destructure(r: *Resolver, root_holder: ResolvedValue, root_pattern: PatId)! {
    const input = r.input;
    let work_stack = std.array_list.Managed(DestructureItem).init(r.allocator);
    defer work_stack.deinit();
    work_stack.append(DestructureItem{ holder: root_holder, pattern: root_pattern })?;
    while (item := work_stack.pop()) {
        const props = switch (input.hir.pat(item.pattern).kind) {
            .Object p => p,
            else => continue,
        };
        for (prop_id of props) {
            const prop = input.hir.pat_prop(prop_id);
            const name = switch (prop.key) {
                .Name n => n,
                .Computed key => {
                    mention_members_under_written_key(r, item.holder, key)?;
                    expose(r, item.holder.path.id)?;
                    continue;
                },
                .None, .Private => {
                    expose(r, item.holder.path.id)?;
                    continue;
                },
            };
            if (prop.is_rest) {
                expose(r, item.holder.path.id)?;
                continue;
            }
            const is_handed = mention_use.may_be_answered_by_accessor_above(r, item.holder.path.id, name);
            hand_to_code_laid_above(r, item.holder.path.id, is_handed)?;
            r.output.inspects_prototype_chain_of_process =
                r.output.inspects_prototype_chain_of_process
                || mention_use.is_inherited_from_node_events(r, item.holder.path.id, name);
            if (mention_use.is_inherited_object_prototype_member(r, item.holder.path.id, name)) {
                expose(r, item.holder.path.id)?;
            }
            const member_opt = paths_mod.find_named_member(r, item.holder, name);
            if (member_opt == null) {
                note_name_that_tests_may_lay_above(r, item.holder.path.id, name)?;
                continue;
            }
            const member = member_opt.?;
            mention(r, member.id)?;
            switch (input.hir.pat(prop.value).kind) {
                .Ident => {
                    if (!mention_use.is_local_alias(r, prop.value)) expose(r, member.id)?;
                },
                .Array => expose(r, member.id)?,
                .Object => work_stack.append(DestructureItem{
                    holder: ResolvedValue.object(member),
                    pattern: prop.value,
                })?,
                .Missing => {},
            }
        }
    }
}
