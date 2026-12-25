// Source: bun-v1.5.0 src/aot/builtins/resolve/unnamed_uses.rs | Eco: decouple

import mention_use from "./mention_use.cp";
import mentions from "./mentions.cp";
import resolver_mod from "./resolver.cp";
import resolve_mod from "../resolve.cp";
import names_mod from "../names.cp";
import runtime_uses from "../runtime_uses.cp";
import table from "../table.cp";

pub const MentionUse = mention_use.MentionUse;
pub const ExprState = resolver_mod.ExprState;
pub const Resolver = resolver_mod.Resolver;
pub const LanguageMembers = resolve_mod.LanguageMembers;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const BuiltinNames = names_mod.BuiltinNames;
pub const RoadsToNamespaces = runtime_uses.RoadsToNamespaces;
pub const SyntaxWithHelpers = runtime_uses.SyntaxWithHelpers;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinName = table.BuiltinName;
pub const Intrinsic = table.Intrinsic;
pub const Mutability = table.Mutability;
pub const Platforms = table.Platforms;
pub const Atom = names_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const BindingInitializer = resolve_mod.BindingInitializer;
pub const BindingKind = resolve_mod.BindingKind;
pub const BindingStability = resolve_mod.BindingStability;
pub const Decl = resolve_mod.Decl;
pub const Parent = resolve_mod.Parent;
pub const PatParent = resolve_mod.PatParent;
pub const StoreKind = resolve_mod.StoreKind;
pub const SymbolId = resolve_mod.SymbolId;
pub const Constant = resolve_mod.Constant;
pub const Decision = resolve_mod.Decision;
pub const Decisions = resolve_mod.Decisions;
pub const FoldedValue = resolve_mod.FoldedValue;
pub const HirFile = resolve_mod.HirFile;
pub const BinOp = resolve_mod.BinOp;
pub const Chain = resolve_mod.Chain;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const Flags = resolve_mod.Flags;
pub const FnKind = resolve_mod.FnKind;
pub const ImportPhase = resolve_mod.ImportPhase;
pub const MemberKey = resolve_mod.MemberKey;
pub const MemberKind = resolve_mod.MemberKind;
pub const PatId = resolve_mod.PatId;
pub const PatKind = resolve_mod.PatKind;
pub const PropKey = resolve_mod.PropKey;
pub const StmtKind = resolve_mod.StmtKind;
pub const TemplatePart = resolve_mod.TemplatePart;
pub const UnOp = resolve_mod.UnOp;
pub const VarDeclId = resolve_mod.VarDeclId;
pub const VarKind = resolve_mod.VarKind;
pub const DataValue = resolve_mod.DataValue;
pub const ByteRange = resolve_mod.ByteRange;

pub const MOST_VARIABLES_FOLLOWED: u32 = 4;

enum Head: u8 {
    OfNoWalk,
    OfWalkOverNames,
    OfWalkOverValues,
}

pub struct SyntaxMark { pos: u32, asked: SyntaxWithHelpers }
pub struct PatternMark { pos: u32, pat: PatId }
pub struct ExprMark { pos: u32, target: ExprId }

pub struct SyntaxOutsideExpressions {
    marks: std.array_list.Managed(SyntaxMark),
    dynamic_scopes: std.array_list.Managed(u32),
    object_patterns: std.array_list.Managed(PatternMark),
    written_targets: std.array_list.Managed(ExprMark),
    names_that_spell_constructor: std.array_list.Managed(u32),

    static fn init_empty(allocator: std.mem.Allocator): SyntaxOutsideExpressions {
        return SyntaxOutsideExpressions{
            marks: std.array_list.Managed(SyntaxMark).init(allocator),
            dynamic_scopes: std.array_list.Managed(u32).init(allocator),
            object_patterns: std.array_list.Managed(PatternMark).init(allocator),
            written_targets: std.array_list.Managed(ExprMark).init(allocator),
            names_that_spell_constructor: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.marks.deinit(); _.dynamic_scopes.deinit();
        _.object_patterns.deinit(); _.written_targets.deinit();
        _.names_that_spell_constructor.deinit();
    }

    static fn of(allocator: std.mem.Allocator, hir: *const HirFile): SyntaxOutsideExpressions! {
        let syntax = SyntaxOutsideExpressions.init_empty(allocator);
        errdefer syntax.~init();

        for (decorator of hir.decorators) {
            syntax.marks.append(SyntaxMark{
                pos: hir.expr(decorator.written).pos,
                asked: SyntaxWithHelpers.DECORATOR,
            })?;
        }

        for (decl of hir.var_decls) {
            const asked: SyntaxWithHelpers = switch (decl.kind) {
                .Using => SyntaxWithHelpers.DISPOSAL,
                .AwaitUsing => SyntaxWithHelpers.DISPOSAL
                    .union_with(SyntaxWithHelpers.ASYNC_DISPOSAL)
                    .union_with(SyntaxWithHelpers.PROMISE),
                else => continue,
            };
            syntax.marks.append(SyntaxMark{ pos: hir.pat(decl.pat).pos, asked: asked })?;
        }

        const spells_constructor = PropKey{ Name: resolve_mod.KNOWN_CONSTRUCTOR };
        for (property of hir.props) {
            if (property.key.eql(spells_constructor)) syntax.names_that_spell_constructor.append(property.start)?;
        }
        for (member of hir.enum_members) {
            if (member.name.eql(resolve_mod.KNOWN_CONSTRUCTOR)) syntax.names_that_spell_constructor.append(member.pos)?;
        }
        for (cls of hir.classes) {
            if (cls.name.eql(resolve_mod.KNOWN_CONSTRUCTOR)) syntax.names_that_spell_constructor.append(cls.start)?;
            for (member of cls.members) {
                if (hir.runtime_member_kind(member) != .Constructor && hir.member(member).key.eql(spells_constructor)) {
                    syntax.names_that_spell_constructor.append(hir.member(member).start)?;
                }
            }
        }
        for (function of hir.fns) {
            if (function.name.eql(resolve_mod.KNOWN_CONSTRUCTOR) && (function.kind == .Decl || function.kind == .Expr)) {
                syntax.names_that_spell_constructor.append(function.start)?;
            }
            let asked = SyntaxWithHelpers.empty();
            if (function.flags.contains(Flags.ASYNC)) asked.bitor_assign(SyntaxWithHelpers.PROMISE);
            if (function.flags.contains(Flags.GENERATOR)) asked.bitor_assign(SyntaxWithHelpers.GENERATOR);
            if (!asked.is_empty()) syntax.marks.append(SyntaxMark{ pos: function.start, asked: asked })?;
        }
        for (statement of hir.stmts) {
            let left_opt: resolve_mod.StmtId? = null;
            switch (statement.kind) {
                .ForOf fo => {
                    let asked = SyntaxWithHelpers.ITERATION;
                    if (fo.is_await) asked.bitor_assign(SyntaxWithHelpers.PROMISE);
                    syntax.marks.append(SyntaxMark{ pos: statement.start, asked: asked })?;
                    left_opt = fo.left;
                },
                .ForIn fi => { left_opt = fi.left; },
                .With => { syntax.dynamic_scopes.append(statement.start)?; continue; },
                else => continue,
            }
            if (left := left_opt) {
                switch (hir.stmt(left).kind) {
                    .Expr target => syntax.written_targets.append(ExprMark{ pos: statement.start, target: target })?,
                    else => {},
                }
            }
        }
        let pat_idx: u32 = 0;
        for (pattern of hir.pats) {
            switch (pattern.kind) {
                .Array => syntax.marks.append(SyntaxMark{ pos: pattern.pos, asked: SyntaxWithHelpers.ITERATION })?,
                .Object => syntax.object_patterns.append(PatternMark{ pos: pattern.pos, pat: PatId{ raw: pat_idx } })?,
                .Ident name => {
                    if (name.eql(resolve_mod.KNOWN_CONSTRUCTOR)) syntax.names_that_spell_constructor.append(pattern.pos)?;
                },
                else => {},
            }
            pat_idx += 1;
        }

        sort_by_pos(SyntaxMark, *syntax.marks);
        sort_u32(*syntax.dynamic_scopes);
        sort_u32(*syntax.names_that_spell_constructor);
        sort_by_pos(PatternMark, *syntax.object_patterns);
        sort_by_pos(ExprMark, *syntax.written_targets);
        return syntax;
    }
}

fn sort_u32(list: *std.array_list.Managed(u32)) {
    let items = list.items; let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1] > key) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}
fn sort_by_pos(comptime T: type, list: *std.array_list.Managed(T)) {
    let items = list.items; let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1].pos > key.pos) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}
fn partition_u32(slice: []const u32, needle: u32): usize {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (slice[mid] < needle) { lo = mid + 1; } else { hi = mid; } }
    return lo;
}
fn partition_by_pos(comptime T: type, slice: []const T, needle: u32): usize {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (slice[mid].pos < needle) { lo = mid + 1; } else { hi = mid; } }
    return lo;
}

fn contains_atom(slice: []const Atom, needle: Atom): bool {
    for (item of slice) { if (item.eql(needle)) return true; }
    return false;
}

fn is_prop_key_in(key: PropKey, cooked: []const Atom): bool {
    return switch (key) {
        .Name name => contains_atom(cooked, name),
        else => false,
    };
}

pub fn can_lay_key_that_native_code_asks_of_process(
    allocator: std.mem.Allocator,
    hir: *const HirFile,
    decisions: *const Decisions,
    names: *const BuiltinNames,
    platform: Platforms,
): bool! {
    let asked = std.array_list.Managed(BuiltinName).init(allocator);
    defer asked.deinit();
    for (member of table.MEMBERS_CREATED_IN_SOME_RUNS) {
        const ent = table.entry(member);
        if (holder := ent.holder) {
            if (mention_use.lookup_passes_holder_linked_anew(holder, ent.name, .Program, platform)) {
                asked.append(ent.name)?;
            }
        }
    }

    let cooked = std.array_list.Managed(Atom).init(allocator);
    defer cooked.deinit();
    for (name of asked.items) {
        if (atom := names.atom_of(name)) cooked.append(atom)?;
    }

    const text = hir.text;
    for (name of asked.items) {
        if (std.mem.indexOf(u8, text, table.text_of_name(name)) != null) return true;
    }

    for (item of decisions.decided()) {
        switch (item.decision) {
            .Constant c => switch (c) {
                .String made => { if (contains_atom(cooked.items, made)) return true; },
                else => {},
            },
            else => {},
        }
    }
    for (made of decisions.folded_texts()) {
        if (contains_atom(cooked.items, made)) return true;
    }

    for (property of hir.props) { if (is_prop_key_in(property.key, cooked.items)) return true; }
    for (member of hir.members) { if (is_prop_key_in(member.key, cooked.items)) return true; }
    for (part of hir.template_parts) {
        if (c := part.cooked) { if (contains_atom(cooked.items, c)) return true; }
    }
    for (expr of hir.exprs) {
        switch (expr.kind) {
            .String t => { if (contains_atom(cooked.items, t)) return true; },
            .JsxText t => { if (contains_atom(cooked.items, t)) return true; },
            .Ident n => { if (contains_atom(cooked.items, n)) return true; },
            .Dot d => { if (contains_atom(cooked.items, d.name)) return true; },
            else => {},
        }
    }
    return false;
}

fn makes_number(op: BinOp): bool {
    return switch (op) {
        .Sub, .Mul, .Div, .Rem, .Pow, .Shl, .Shr, .UShr, .BitAnd, .BitOr, .BitXor => true,
        else => false,
    };
}

pub fn collect_syntax_inside_expressions(r: *Resolver)! {
    const exprs = r.evaluated_exprs();
    for (expr of exprs) {
        note_texts_that_may_come_to_be_keys(r, expr)?;
        r.output.may_hand_values_to_natives =
            r.output.may_hand_values_to_natives || !hands_natives_nothing_to_ask(r, expr);
        const st = r.state(expr);
        switch (st) {
            .NotEvaluated => {},
            .Intrinsic intr => {
                if (intr == .IteratorGenericNext
                    || intr == .IteratorGenericClose
                    || intr == .IfAbruptCloseIterator)
                {
                    r.output.syntax.bitor_assign(SyntaxWithHelpers.ITERATION);
                } else if (r.input.hir.expr(expr).kind == .This) {
                    r.output.global_object_may_be_looked_through =
                        r.output.global_object_may_be_looked_through || mentions.may_be_global_object(r, expr);
                } else {
                    note_syntax_of_expression(r, r.input.hir.expr(expr).kind)?;
                }
            },
            else => {
                if (r.input.hir.expr(expr).kind == .This) {
                    r.output.global_object_may_be_looked_through =
                        r.output.global_object_may_be_looked_through || mentions.may_be_global_object(r, expr);
                } else {
                    note_syntax_of_expression(r, r.input.hir.expr(expr).kind)?;
                }
            },
        }
    }
}

fn is_bound_to_builtin(r: *const Resolver, expr: ExprId): bool {
    return switch (r.state(expr)) {
        .Builtin, .Held => true,
        else => false,
    };
}

fn hands_natives_nothing_to_ask(r: *const Resolver, expr: ExprId): bool {
    if (r.state(expr) == .NotEvaluated) return true;
    if (mentions.folds_to_primitive(r, expr)) return true;
    return switch (r.input.hir.expr(expr).kind) {
        .Fn => mentions.is_function_that_quiet_call_wants(r, expr),
        .Ident, .Dot => {
            if (!is_bound_to_builtin(r, expr)) return false;
            return switch (mention_use.classify_use(r, expr)) {
                .Holder, .Called, .Inspected => true,
                else => false,
            };
        },
        .Call call => {
            if (!is_bound_to_builtin(r, r.input.hir.call(call).callee)) return false;
            if (mention_use.classify_use(r, expr) == .Inspected) return true;
            if (quiet := mentions.find_quiet_call(r, expr)) {
                return mentions.hands_on_no_object(r, expr, quiet);
            }
            return false;
        },
        else => false,
    };
}

fn note_texts_that_may_come_to_be_keys(r: *Resolver, expr: ExprId)! {
    const input = r.input;
    if (input.dialect != .Program) return;
    switch (input.hir.expr(expr).kind) {
        .JsxText text => note_text_that_may_come_to_be_key(r, text, expr)?,
        .Ident name => {
            if (name.eql(resolve_mod.KNOWN_CONSTRUCTOR)) {
                note_text_that_may_come_to_be_key(r, name, expr)?;
            }
        },
        .Template => {
            for (part of input.hir.template_parts(expr)) {
                if (cooked := part.cooked) note_text_that_may_come_to_be_key(r, cooked, expr)?;
            }
        },
        else => {},
    }
    switch (input.decisions.constant(input.hir, expr)) {
        .Constant c => switch (c) {
            .String text => note_text_that_may_come_to_be_key(r, text, expr)?,
            else => {},
        },
        .ConstantOutsideDeadZone c => switch (c) {
            .String text => note_text_that_may_come_to_be_key(r, text, expr)?,
            else => {},
        },
        .Unknown => {},
    }
    switch (input.decisions.decision(expr)) {
        .Constant c => switch (c) {
            .String text => note_text_that_may_come_to_be_key(r, text, expr)?,
            else => {},
        },
        .Data data => note_texts_of_data_that_may_come_to_be_keys(r, data, expr)?,
        .DeferredData => note_text_that_may_come_to_be_key(r, resolve_mod.KNOWN_CONSTRUCTOR, expr)?,
        else => {},
    }
}

fn note_texts_of_data_that_may_come_to_be_keys(r: *Resolver, data: *const DataValue, at: ExprId)! {
    let waiting = std.array_list.Managed(*const DataValue).init(r.allocator);
    defer waiting.deinit();
    waiting.append(data)?;
    while (val_ptr := waiting.pop()) {
        switch (val_ptr.*) {
            .String text => note_text_that_may_come_to_be_key(r, text, at)?,
            .Array items => {
                for (item of items) { waiting.append(&item)?; }
            },
            .Object entries => {
                for (entry of entries) {
                    if (entry.key.eql(resolve_mod.KNOWN_CONSTRUCTOR)) {
                        note_text_that_may_come_to_be_key(r, entry.key, at)?;
                    }
                    waiting.append(&entry.value)?;
                }
            },
            else => {},
        }
    }
}

fn is_written_as_key(r: *const Resolver, text: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const read = ExprId{ raw: text.raw + 1 };
    if (read.idx() < hir.exprs.len && hir.is_written_in_brackets(read)) return true;
    const user = switch (bound.parent_of_expr(r.outermost_assertion_of(text))) {
        .Expr u => u,
        else => return false,
    };
    const unwrapped = hir.skip_type_assertions(text);
    return switch (hir.written_kind(user)) {
        .Binary b => b.op == .In && hir.skip_type_assertions(b.left).eql(unwrapped),
        .Index idx => hir.skip_type_assertions(idx.index).eql(unwrapped),
        else => false,
    };
}

fn note_text_that_may_come_to_be_key(r: *Resolver, text: Atom, at: ExprId)! {
    if (r.input.names.is_name_of_method_that_hands_out_global_object(text) && !is_written_as_key(r, at)) {
        note_method_taken_off_value_nobody_knows(r, text)?;
    }
    note_text_under_which_evaluator_hangs(r, text)?;
}

fn note_text_under_which_evaluator_hangs(r: *Resolver, text: Atom)! {
    r.output.reads_name_leading_to_hook_of_instanceof =
        r.output.reads_name_leading_to_hook_of_instanceof || r.input.names.leads_to_hook_of_instanceof(text);
    if (name := r.input.names.find_name_of_language_member(text)) {
        if (runtime_uses.is_name_under_which_evaluator_hangs(name)) {
            r.output.members_read.append(name)?;
        }
    }
}

fn note_syntax_of_expression(r: *Resolver, kind: ExprKind)! {
    switch (kind) {
        .Spread => r.output.syntax.bitor_assign(SyntaxWithHelpers.ITERATION),
        .Yield y => { if (y.star) r.output.syntax.bitor_assign(SyntaxWithHelpers.ITERATION); },
        .Await => r.output.syntax.bitor_assign(SyntaxWithHelpers.PROMISE),
        .ImportCall ic => {
            r.output.syntax.bitor_assign(SyntaxWithHelpers.PROMISE.union_with(SyntaxWithHelpers.IMPORT_CALL));
            switch (ic.phase) {
                .Evaluation => {},
                .Defer => r.output.syntax.bitor_assign(SyntaxWithHelpers.DEFERRED_IMPORT_CALL),
                .Source => r.output.syntax.bitor_assign(SyntaxWithHelpers.SOURCE_IMPORT_CALL),
            }
        },
        .Assign a => {
            if (a.op == null) {
                switch (r.input.hir.expr(a.target).kind) {
                    .Array, .Object => r.written_patterns.append(a.target)?,
                    else => {},
                }
            }
        },
        else => {},
    }
}

fn note_name_read(r: *Resolver, name: BuiltinName)! {
    if (runtime_uses.is_name_of_language_member_with_code(name)) {
        r.output.members_read.append(name)?;
    }
}

fn note_method_taken_off_value_nobody_knows(r: *Resolver, name: Atom)! {
    if (r.input.dialect == .Program && r.input.names.is_name_of_method_that_hands_out_global_object(name)) {
        r.output.method_that_hands_out_global_object_may_come_out = true;
        mentions.mention(r, .GlobalThis)?;
        mentions.expose(r, .GlobalThis)?;
    }
}

fn is_asked_name(names: *const BuiltinNames, name: Atom): bool {
    return names.is_name_of_method_that_hands_out_global_object(name)
        || names.leads_to_hook_of_instanceof(name);
}

fn is_asked_prop_key(r: *const Resolver, key: PropKey): bool {
    return switch (key) {
        .Name name => is_asked_name(r.input.names, name),
        .Computed k => {
            if (t := r.constant_text(k)) return is_asked_name(r.input.names, t);
            return false;
        },
        .None, .Private => false,
    };
}

pub fn spells_name_that_every_file_is_asked_for(r: *const Resolver): bool {
    if (r.input.dialect != .Program) return false;
    const hir = r.input.hir;
    const names = r.input.names;
    const decisions = r.input.decisions;

    for (item of decisions.decided()) {
        switch (item.decision) {
            .Constant c => switch (c) {
                .String made => { if (is_asked_name(names, made)) return true; },
                else => {},
            },
            else => {},
        }
    }
    for (made of decisions.folded_texts()) {
        if (is_asked_name(names, made)) return true;
    }
    for (read of r.computed.items) {
        if (mk := hir.member_key(read)) {
            switch (mk.key) {
                .Computed k => {
                    if (t := r.constant_text(k)) {
                        if (is_asked_name(names, t)) return true;
                    }
                },
                else => {},
            }
        }
    }
    for (property of hir.props) { if (is_asked_prop_key(r, property.key)) return true; }
    for (property of hir.pat_props) { if (is_asked_prop_key(r, property.key)) return true; }
    for (part of hir.template_parts) {
        if (c := part.cooked) { if (is_asked_name(names, c)) return true; }
    }
    for (expr of hir.exprs) {
        switch (expr.kind) {
            .Dot d => { if (is_asked_name(names, d.name)) return true; },
            .String n => { if (is_asked_name(names, n)) return true; },
            .JsxText n => { if (is_asked_name(names, n)) return true; },
            else => {},
        }
    }
    return false;
}

pub fn may_read_function_constructor(r: *const Resolver): bool {
    if (r.output.may_call_evaluator) return true;
    const hir = r.input.hir;
    for (read of r.constructor_reads.items) {
        if (mk := hir.member_key(read)) {
            switch (mk.key) {
                .Name name => {
                    if (name.eql(resolve_mod.KNOWN_CONSTRUCTOR)) {
                        const use = mention_use.classify_use(r, read);
                        if (use != .Holder && use != .Inspected) return true;
                    }
                },
                else => {},
            }
        }
    }
    const ctor_key = PropKey{ Name: resolve_mod.KNOWN_CONSTRUCTOR };
    for (property of hir.pat_props) {
        if (property.key.eql(ctor_key)) return true;
    }
    return false;
}

fn note_text_taken_by_pattern(r: *Resolver, name: Atom)! {
    r.output.may_call_evaluator = r.output.may_call_evaluator || name.eql(resolve_mod.KNOWN_CONSTRUCTOR);
    note_method_taken_off_value_nobody_knows(r, name)?;
    note_text_read(r, name)?;
}

pub fn note_names_of_path(r: *Resolver, path: []const Atom)! {
    if (r.input.language_members != .AskedOfText) return;
    if (path.len <= 1) return;
    let idx: usize = 1;
    while (idx < path.len) : (idx += 1) {
        note_text_taken_by_pattern(r, path[idx])?;
    }
}

fn note_text_read(r: *Resolver, name: Atom)! {
    r.output.reads_name_leading_to_hook_of_instanceof =
        r.output.reads_name_leading_to_hook_of_instanceof || r.input.names.leads_to_hook_of_instanceof(name);
    if (bname := r.input.names.find_name_of_language_member(name)) {
        r.output.members_read.append(bname)?;
    }
    if (r.input.dialect != .Program) return;
    if (bname := r.input.names.get(name)) {
        if (runtime_uses.is_name_of_prototype_property(bname)) {
            r.output.roads_to_namespaces.bitor_assign(RoadsToNamespaces.CLIMBS_PROTOTYPES);
        }
        if (runtime_uses.is_name_of_namespace_member_with_code(bname)) {
            r.output.namespace_names_read.append(bname)?;
        }
    }
}

fn head_of(r: *const Resolver, declaration: VarDeclId): Head {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const head = bound.var_stmt[declaration.idx()];
    const walk = switch (bound.parent_of_stmt(head)) {
        .Stmt s => s,
        else => return .OfNoWalk,
    };
    return switch (hir.stmt(walk).kind) {
        .ForIn fi => if (fi.left.eql(head)) .OfWalkOverNames else .OfNoWalk,
        .ForOf fo => if (fo.left.eql(head)) .OfWalkOverValues else .OfNoWalk,
        else => .OfNoWalk,
    };
}

fn var_decl_of_decl(bound: *const resolve_mod.Bound, decl: Decl): VarDeclId? {
    return switch (decl) {
        .Var name => switch (bound.pat_parent[name.idx()]) {
            .Var declaration => declaration,
            else => null,
        },
        else => null,
    };
}

fn is_plain_variable(r: *const Resolver, variable: SymbolId): bool {
    const bound = r.input.bound;
    const kind = bound.binding_kind(variable);
    if (kind != .Var && kind != .Let && kind != .Const) return false;
    const stability = bound.binding_stability(variable);
    if (stability != .Stable && stability != .Stored && stability != .NotInitializedOnce) return false;
    if (bound.runtime.is_stored_by_function_of_block(variable)) return false;
    if (bound.is_appended_symbol(variable)) return false;
    for (redecl of bound.runtime.redeclared_commonjs_variables()) {
        if (redecl.symbol.eql(variable) && resolve_mod.reads_what_wrapper_hands_in(r.input.hir, bound, variable)) {
            return false;
        }
    }
    for (decl of bound.symbol(variable).decls) {
        if (var_decl_of_decl(bound, decl) == null) return false;
    }
    return true;
}

fn holds_numbers_alone(r: *Resolver, variable: SymbolId, followed: u32): bool! {
    if (followed == MOST_VARIABLES_FOLLOWED) return false;
    const asked = resolver_mod.NumberQueryKey{ symbol: variable, followed: followed };
    if (answer := r.variables_asked_for_numbers.get(asked)) return answer;
    const answer = is_given_numbers_alone(r, variable, followed)?;
    r.variables_asked_for_numbers.put(asked, answer)?;
    return answer;
}

fn is_given_numbers_alone(r: *Resolver, variable: SymbolId, followed: u32): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    if (!is_plain_variable(r, variable)) return false;
    for (decl of bound.symbol(variable).decls) {
        if (declaration := var_decl_of_decl(bound, decl)) {
            if (head_of(r, declaration) != .OfNoWalk) return false;
            if (first := hir.var_decl(declaration).init.some()) {
                if (!is_number_by_syntax(r, first, followed + 1)?) return false;
            }
        }
    }
    for (store of bound.stores_to(variable)) {
        switch (store.kind) {
            .Update => {},
            .CompoundAssign op => {
                if (makes_number(op)) {
                    // stays numeric
                } else if (op == .Add) {
                    if (!store_assigns_number(r, store.target, followed)?) return false;
                } else {
                    return false;
                }
            },
            .Assign => {
                if (!store_assigns_number(r, store.target, followed)?) return false;
            },
            .Destructure, .ForIn, .ForOf => return false,
        }
    }
    return true;
}

fn store_assigns_number(r: *Resolver, target: ExprId, followed: u32): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const assignment = switch (bound.parent_of_expr(r.outermost_assertion_of(target))) {
        .Expr a => a,
        else => return false,
    };
    return switch (hir.expr(assignment).kind) {
        .Assign a => is_number_by_syntax(r, a.value, followed + 1)?,
        else => false,
    };
}

fn is_number_by_syntax(r: *Resolver, init_value: ExprId, followed: u32): bool! {
    const hir = r.input.hir;
    const is_of_program = r.input.dialect == .Program;
    let value = init_value;
    while (true) {
        value = hir.skip_type_assertions(value);
        switch (hir.expr(value).kind) {
            .Binary b => {
                if (b.op == .UShr) return true;
                if (b.op == .Add) {
                    if (!is_number_by_syntax(r, b.right, followed)?) return false;
                    value = b.left;
                } else if (!makes_number(b.op)) {
                    return false;
                } else if (!is_of_program || is_number_by_syntax(r, b.right, followed)?) {
                    return true;
                } else {
                    value = b.left;
                }
            },
            else => return is_number_operand_by_syntax(r, value, followed),
        }
    }
}

fn is_number_operand_by_syntax(r: *Resolver, value: ExprId, followed: u32): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const is_of_program = r.input.dialect == .Program;
    return switch (hir.expr(value).kind) {
        .Number => true,
        .BigInt => !is_of_program,
        .Unary u => {
            if (u.op == .Plus) return true;
            const keeps_kind = u.op == .Minus
                || u.op == .BitNot
                || u.op == .PreInc
                || u.op == .PreDec
                || u.op == .PostInc
                || u.op == .PostDec;
            if (!keeps_kind) return false;
            return !is_of_program || is_number_by_syntax(r, u.operand, followed)?;
        },
        .Ident => switch (bound.binding(value)) {
            .Symbol variable => holds_numbers_alone(r, variable, followed)?,
            .Arguments, .CommonJs, .Free => false,
        },
        else => false,
    };
}

fn note_key_read_by_pattern(r: *Resolver, key: ExprId)! {
    const folded = find_constant_that_key_is(r, key);
    const is_name = r.symbol_that_key_is(key) != null || folded != .Unknown;
    r.output.reads_by_unknown_key = r.output.reads_by_unknown_key || !is_name;
    note_key_read(r, key, false)?;
}

pub fn find_constant_that_key_is(r: *const Resolver, key: ExprId): FoldedValue {
    const hir = r.input.hir;
    const folded = r.input.decisions.constant(hir, hir.skip_type_assertions(key));
    return switch (folded) {
        .Constant value => if (!resolve_mod.passes_every_assertion(hir, key, value)) .Unknown else folded,
        .ConstantOutsideDeadZone value => if (!resolve_mod.passes_every_assertion(hir, key, value)) .Unknown else folded,
        .Unknown => .Unknown,
    };
}

fn note_key_read(r: *Resolver, key: ExprId, is_only_looked_at: bool)! {
    const input = r.input;
    if (sym := r.symbol_that_key_is(key)) {
        note_name_read(r, table.name_of_symbol(sym.symbol))?;
        return;
    }
    const folded = find_constant_that_key_is(r, key);
    const unwrapped = input.hir.skip_type_assertions(key);
    switch (folded) {
        .Constant c => note_constant_key_read(r, c, is_only_looked_at)?,
        .ConstantOutsideDeadZone c => note_constant_key_read(r, c, is_only_looked_at)?,
        .Unknown => {
            const is_num = is_number_by_syntax(r, unwrapped, 0)?;
            r.output.reads_by_unknown_key = r.output.reads_by_unknown_key || !is_num;
        },
    }
}

fn note_constant_key_read(r: *Resolver, c: Constant, is_only_looked_at: bool)! {
    switch (c) {
        .String name => {
            r.output.may_call_evaluator =
                r.output.may_call_evaluator || (name.eql(resolve_mod.KNOWN_CONSTRUCTOR) && !is_only_looked_at);
            note_text_read(r, name)?;
        },
        .BigInt => {
            r.output.reads_by_unknown_key = r.output.reads_by_unknown_key || (r.input.dialect == .Program);
        },
        else => {},
    }
}

fn note_names_of_written_pattern(r: *Resolver, root_pattern: ExprId)! {
    const hir = r.input.hir;
    let waiting = std.array_list.Managed(ExprId).init(r.allocator);
    defer waiting.deinit();
    waiting.append(root_pattern)?;
    while (pattern := waiting.pop()) {
        switch (hir.expr(hir.skip_type_assertions(pattern)).kind) {
            .Array items => {
                r.output.syntax.bitor_assign(SyntaxWithHelpers.ITERATION);
                for (item of hir.ids(items)) { waiting.append(item)?; }
            },
            .Object properties => {
                for (prop_id of properties) {
                    const property = hir.prop(prop_id);
                    switch (property.key) {
                        .Name name => note_text_taken_by_pattern(r, name)?,
                        .Computed key => note_key_read_by_pattern(r, key)?,
                        .None, .Private => {},
                    }
                    if (val := property.value.some()) waiting.append(val)?;
                }
            },
            .Assign a => waiting.append(a.target)?,
            .Spread target => waiting.append(target)?,
            else => {},
        }
    }
}

fn note_syntax_outside_expressions(
    r: *Resolver,
    syntax: *const SyntaxOutsideExpressions,
    range: ByteRange,
)! {
    const hir = r.input.hir;
    const m_start = partition_by_pos(SyntaxMark, syntax.marks.items, range.start);
    const m_end_raw = partition_by_pos(SyntaxMark, syntax.marks.items, range.end);
    const m_end = if (m_end_raw > m_start) m_end_raw else m_start;
    let mi = m_start;
    while (mi < m_end) : (mi += 1) {
        r.output.syntax.bitor_assign(syntax.marks.items[mi].asked);
    }

    const ds_first = partition_u32(syntax.dynamic_scopes.items, range.start);
    const has_dynamic_scope = ds_first < syntax.dynamic_scopes.items.len
        && syntax.dynamic_scopes.items[ds_first] < range.end;
    r.output.reads_by_unknown_key = r.output.reads_by_unknown_key || has_dynamic_scope;

    const ctor_first = partition_u32(syntax.names_that_spell_constructor.items, range.start);
    if (r.input.dialect == .Program
        && ctor_first < syntax.names_that_spell_constructor.items.len
        && syntax.names_that_spell_constructor.items[ctor_first] < range.end)
    {
        note_text_under_which_evaluator_hangs(r, resolve_mod.KNOWN_CONSTRUCTOR)?;
    }

    const wt_start = partition_by_pos(ExprMark, syntax.written_targets.items, range.start);
    const wt_end_raw = partition_by_pos(ExprMark, syntax.written_targets.items, range.end);
    const wt_end = if (wt_end_raw > wt_start) wt_end_raw else wt_start;
    let wi = wt_start;
    while (wi < wt_end) : (wi += 1) {
        r.written_patterns.append(syntax.written_targets.items[wi].target)?;
    }

    const op_start = partition_by_pos(PatternMark, syntax.object_patterns.items, range.start);
    const op_end_raw = partition_by_pos(PatternMark, syntax.object_patterns.items, range.end);
    const op_end = if (op_end_raw > op_start) op_end_raw else op_start;
    let oi = op_start;
    while (oi < op_end) : (oi += 1) {
        const pattern = syntax.object_patterns.items[oi].pat;
        switch (hir.pat(pattern).kind) {
            .Object properties => {
                for (prop_id of properties) {
                    switch (hir.pat_prop(prop_id).key) {
                        .Name name => note_text_taken_by_pattern(r, name)?,
                        .Computed key => note_key_read_by_pattern(r, key)?,
                        .None, .Private => {},
                    }
                }
            },
            else => {},
        }
    }
}

fn collect_syntax_outside_expressions(r: *Resolver)! {
    if (facts := r.facts()) {
        const syntax = facts.syntax_outside_expressions(r.input.hir);
        apply_syntax_ranges(r, syntax)?;
    } else {
        const of_file = SyntaxOutsideExpressions.of(r.allocator, r.input.hir)?;
        apply_syntax_ranges(r, &of_file)?;
    }
    let taken = std.array_list.Managed(ExprId).init(r.allocator);
    defer taken.deinit();
    taken.appendSlice(r.written_patterns.items)?;
    r.written_patterns.clearRetainingCapacity();
    for (pattern of taken.items) {
        note_names_of_written_pattern(r, pattern)?;
    }
}

fn apply_syntax_ranges(r: *Resolver, syntax: *const SyntaxOutsideExpressions)! {
    if (ranges := r.ranges()) {
        for (range of ranges) {
            note_syntax_outside_expressions(r, syntax, range)?;
        }
    } else {
        note_syntax_outside_expressions(r, syntax, ByteRange{ start: 0, end: std.math.maxInt(u32) })?;
    }
}

fn is_read_off_variable_that_may_be_undefined(r: *Resolver, read: ExprId): bool! {
    if (r.input.dialect != .Program) return false;
    const hir = r.input.hir;
    const bound = r.input.bound;
    let followed = std.array_list.Managed(SymbolId).init(r.allocator);
    defer followed.deinit();
    let current = read;
    let answer = false;
    while (true) {
        current = hir.skip_type_assertions(current);
        switch (hir.expr(current).kind) {
            .Dot d => {
                const is_constant = if (val := r.value_of(current)) val.path.mutability == .AlwaysLocked else false;
                if (followed.items.len > 0 && d.chain != .No && !is_constant) {
                    answer = true;
                    break;
                }
                if (mk := hir.member_key(current)) { current = mk.object; } else { break; }
            },
            .Index idx => {
                const is_constant = if (val := r.value_of(current)) val.path.mutability == .AlwaysLocked else false;
                if (followed.items.len > 0 && idx.chain != .No && !is_constant) {
                    answer = true;
                    break;
                }
                if (mk := hir.member_key(current)) { current = mk.object; } else { break; }
            },
            .Binary b => {
                if (b.op == .Comma) { current = b.right; } else { break; }
            },
            .Ident => {
                const variable = switch (bound.binding(current)) {
                    .Symbol sym => sym,
                    else => break,
                };
                if (known := r.variables_that_may_be_undefined.get(variable)) {
                    answer = known;
                    break;
                }
                r.variables_that_may_be_undefined.put(variable, false)?;
                followed.append(variable)?;
                switch (bound.binding_initializer(hir, variable)) {
                    .Expression initializer => { current = initializer; },
                    .PatternProperty pp => { current = pp.source; },
                    else => break,
                }
            },
            else => break,
        }
    }
    if (answer) {
        for (variable of followed.items) {
            r.variables_that_may_be_undefined.put(variable, true)?;
        }
    }
    return answer;
}

fn collect_members_read(r: *Resolver)! {
    let index: usize = 0;
    while (index < r.computed.items.len) : (index += 1) {
        const expr = r.computed.items[index];
        switch (r.state(expr)) {
            .Intrinsic intr => {
                switch (intr) {
                    .Apply => {
                        const apply_name = table.entry(.FunctionPrototypeApply).name;
                        r.output.members_read.append(apply_name)?;
                        continue;
                    },
                    .SymbolKey sym => {
                        note_name_read(r, table.name_of_symbol(sym))?;
                        continue;
                    },
                    else => continue,
                }
            },
            .Builtin, .Held => {
                if (!is_read_off_variable_that_may_be_undefined(r, expr)?) continue;
            },
            else => {},
        }
        const use_kind = mention_use.classify_use(r, expr);
        const is_only_looked_at = use_kind == .Holder || use_kind == .Inspected;
        if (mk := r.input.hir.member_key(expr)) {
            switch (mk.key) {
                .Name name => {
                    if (name.eql(resolve_mod.KNOWN_CONSTRUCTOR)) {
                        r.output.may_call_evaluator = r.output.may_call_evaluator || !is_only_looked_at;
                        note_text_read(r, name)?;
                    } else {
                        const obj = r.input.hir.skip_type_assertions(mk.object);
                        if (name.eql(resolve_mod.KNOWN_PROTO) && mentions.mentioned_id(r.state(obj)) != null) {
                            r.output.roads_to_namespaces.bitor_assign(RoadsToNamespaces.HANDS_ON_BUILTIN);
                        }
                        if (r.input.names.is_name_of_method_that_hands_out_global_object(name)
                            && mentions.is_taken_as_value(r, expr))
                        {
                            note_method_taken_off_value_nobody_knows(r, name)?;
                        }
                        note_text_read(r, name)?;
                    }
                },
                .Computed key => {
                    const text = r.constant_text(r.input.hir.skip_type_assertions(key));
                    if (name := text) {
                        if (mentions.is_taken_as_value(r, expr)) {
                            note_method_taken_off_value_nobody_knows(r, name)?;
                        }
                    }
                    note_key_read(r, key, is_only_looked_at)?;
                },
                .PrivateName => {},
            }
        }
    }
}

pub fn asks_for_symbol_that_host_ignores(r: *const Resolver, call_expr: ExprId, id: BuiltinId): bool {
    const input = r.input;
    if (table.canonical_id(id) != .SymbolFor) return false;
    const call = switch (input.hir.expr(call_expr).kind) {
        .Call c => c,
        else => return false,
    };
    const args = input.hir.ids(input.hir.call(call).args);
    if (args.len == 0) return false;
    const operand = input.hir.skip_type_assertions(args[0]);
    return switch (input.decisions.constant(input.hir, operand)) {
        .Constant c => switch (c) {
            .String text => !input.names.is_text_of_symbol_that_host_looks_for(text),
            else => false,
        },
        .ConstantOutsideDeadZone c => switch (c) {
            .String text => !input.names.is_text_of_symbol_that_host_looks_for(text),
            else => false,
        },
        .Unknown => false,
    };
}

pub fn collect_what_is_reached_without_a_name(r: *Resolver)! {
    collect_syntax_inside_expressions(r)?;
    collect_syntax_outside_expressions(r)?;
    collect_members_read(r)?;
}
