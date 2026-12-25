// Source: bun-v1.5.0 src/aot/load/contents/held_requires.rs | Eco: decouple

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type FnId = u32;
pub type PatId = u32;
pub type ClassId = u32;
pub type PropId = u32;
pub type MemberId = u32;
pub type VarDeclId = u32;
pub type ParamId = u32;

pub const KNOWN_REQUIRE: Atom = 1;
pub const KNOWN_MODULE: Atom = 2;
pub const KNOWN_CREATE_REQUIRE: Atom = 3;
pub const KNOWN_BIND: Atom = 4;
pub const KNOWN_CALL: Atom = 5;
pub const KNOWN_APPLY: Atom = 6;
pub const FN_ID_NONE: FnId = 0xFFFF_FFFF;

pub enum CommonJsVariable: u8 { Require, Module, Exports, Filename, Dirname }
pub enum BinOp: u8 { Or, Nullish, And, Comma, Other }
pub enum PropKind: u8 { Init, Spread, Other }
pub enum MemberKind: u8 { Constructor, Other }
pub enum OwnRequire: u8 { Made, MadeForChoice, Other }

pub union(enum) Binding {
    Symbol: SymbolId, CommonJs: CommonJsVariable, Unbound: void,
    fn eql_cjs(v: CommonJsVariable): bool { return switch (_) { .CommonJs c => c == v, else => false }; }
}

pub union(enum) PropKey {
    Name: Atom, PrivateName: Atom, Computed: ExprId, None: void,
    fn name(): Atom? { return switch (_) { .Name n => n, else => null }; }
}

pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub struct MemberKeyPair { obj: ExprId, key: MemberKey }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct CallNode { callee: ExprId, args: IdSpan }
pub struct DotInfo { obj: ExprId, name: Atom }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct AssignInfo { op: BinOp?, target: ExprId, value: ExprId }
pub struct CondInfo { test_expr: ExprId }

pub union(enum) ExprKind {
    Ident: Atom, Dot: DotInfo, Index: ExprId, Call: CallId, New: CallId, Array: IdSpan,
    Fn: FnId, Class: ClassId, ImportMeta: void, As: ExprId, Satisfies: ExprId,
    AsConst: ExprId, NonNull: ExprId, Cond: CondInfo, Binary: BinaryInfo,
    Assign: AssignInfo, Other: void,
}

pub struct ExprNode { kind: ExprKind }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub struct PatNode { kind: PatKind }
pub struct VarDeclNode { pat: PatId }
pub struct PropNode { kind: PropKind, key: PropKey }
pub struct MemberNode { kind: MemberKind, key: PropKey, func: FnId }
pub struct ParamNode { pat: PatId }
pub struct FuncNode { params: IdSpan }
pub struct ClassNode { members: IdSpan }
pub struct ImportSpec { imported: Atom }
pub struct PatProp { key: PropKey }
pub union(enum) Parent { Expr: ExprId, VarInit: VarDeclId, Prop: PropId, MemberInit: MemberId, Other: void }
pub union(enum) BindingInitializer { Expression: ExprId, Class: ClassId, Function: FnId, PatternProperty: []const Atom, None: void }
pub union(enum) Destination { Expression: ExprId, Variable: Binding, Property: Atom, ListElement: ExprId }
pub union(enum) TextsHandedToRequire { One: ExprId, List: ExprId }

pub struct HirFile {
    exprs: []const ExprNode = [], calls: []const CallNode = [], pats: []const PatNode = [],
    var_decls: []const VarDeclNode = [], props: []const PropNode = [], members: []const MemberNode = [],
    params: []const ParamNode = [], fns: []const FuncNode = [], classes: []const ClassNode = [],
    import_specs: []const ImportSpec = [], pat_props: []const PatProp = [], id_pool: []const ExprId = [],
    member_keys: []const MemberKeyPair? = [], constant_texts: []const Atom? = [],

    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (cur < _.exprs.len) {
            switch (_.exprs[cur].kind) {
                .As inner => { cur = inner; } .Satisfies inner => { cur = inner; }
                .AsConst inner => { cur = inner; } .NonNull inner => { cur = inner; }
                else => return cur,
            }
        }
        return cur;
    }

    fn member_key(expr: ExprId): MemberKeyPair? { return if (expr < _.member_keys.len) _.member_keys[expr] else null; }
    fn ids_slice(span: IdSpan): []const ExprId {
        const s = usize(span.start); const e = s + usize(span.len);
        return if (e <= _.id_pool.len) _.id_pool[s..e] else [];
    }
}

pub struct BoundInfo {
    may_name_own_require_flag: bool = false, expr_bindings: []const Binding = [],
    expr_parents: []const Parent = [], pat_bindings: []const Binding = [],
    param_symbols: []const SymbolId = [], stable_symbols: []const bool = [],
    initializers: []const BindingInitializer = [],

    fn may_name_own_require(): bool { return _.may_name_own_require_flag; }
    fn binding(expr: ExprId): Binding { return if (expr < _.expr_bindings.len) _.expr_bindings[expr] else .Unbound; }
    fn parent_of_expr(expr: ExprId): Parent { return if (expr < _.expr_parents.len) _.expr_parents[expr] else .Other; }
    fn initialized_binding(pat: PatId): Binding { return if (pat < _.pat_bindings.len) _.pat_bindings[pat] else .Unbound; }
    fn declared_param_symbol(pat: PatId): SymbolId { return if (pat < _.param_symbols.len) _.param_symbols[pat] else 0; }
    fn is_stable_binding(sym: SymbolId): bool { return if (sym < _.stable_symbols.len) _.stable_symbols[sym] else false; }
    fn binding_initializer(sym: SymbolId): BindingInitializer { return if (sym < _.initializers.len) _.initializers[sym] else .None; }
}

pub struct AnalysisInfo {
    dead_exprs: []const bool = [], call_import_sites: []const bool = [], create_require_calls: []const OwnRequire? = [],
    fn is_dead_expr(expr: ExprId): bool { return if (expr < _.dead_exprs.len) _.dead_exprs[expr] else false; }
    fn has_import_site(expr: ExprId): bool { return if (expr < _.call_import_sites.len) _.call_import_sites[expr] else false; }
    fn own_require(expr: ExprId): OwnRequire? { return if (expr < _.create_require_calls.len) _.create_require_calls[expr] else null; }
}

pub struct AtomTable {
    entries: []const []const u8 = [],
    fn bytes(atom: Atom): []const u8 { return if (atom < _.entries.len) _.entries[atom] else ""; }
}

pub struct FinishedFile {
    hir: HirFile = HirFile{}, bound: BoundInfo = BoundInfo{},
    analysis: AnalysisInfo = AnalysisInfo{}, atoms: AtomTable = AtomTable{},
}

fn is_relative_path(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "./") || std.mem.startsWith(u8, text, "../") ||
        std.mem.eql(u8, text, ".") || std.mem.eql(u8, text, "..");
}

fn constant_text(request: FinishedFile, expr: ExprId): Atom? {
    return if (expr < request.hir.constant_texts.len) request.hir.constant_texts[expr] else null;
}

fn names_create_require(hir: HirFile): bool {
    for (spec of hir.import_specs) { if (spec.imported == KNOWN_CREATE_REQUIRE) return true; }
    for (pp of hir.pat_props) {
        switch (pp.key) { .Name n => { if (n == KNOWN_CREATE_REQUIRE) return true; } else => {} }
    }
    return false;
}

fn is_module_object(hir: HirFile, bound: BoundInfo, expression: ExprId): bool {
    if (expression >= hir.exprs.len) return false;
    const is_ident = switch (hir.exprs[expression].kind) { .Ident => true, else => false };
    return is_ident && bound.binding(expression).eql_cjs(.Module);
}

fn yields_require(request: FinishedFile, expression: ExprId): bool {
    if (expression >= request.hir.exprs.len) return false;
    const hir = request.hir;
    const bound = request.bound;
    switch (hir.exprs[expression].kind) {
        .Ident => return bound.binding(expression).eql_cjs(.Require),
        .Dot, .Index => {
            const pair_opt = hir.member_key(expression);
            if (pair_opt == null) return false;
            const pair = pair_opt.?;
            const is_req = switch (pair.key) { .Name n => n == KNOWN_REQUIRE, else => false };
            if (!is_req) return false;
            const obj = hir.skip_type_assertions(pair.obj);
            if (is_module_object(hir, bound, obj)) return true;
            return obj < hir.exprs.len && switch (hir.exprs[obj].kind) { .ImportMeta => true, else => false };
        }
        .Call => {
            if (own_req := request.analysis.own_require(expression)) {
                return own_req == .Made || own_req == .MadeForChoice;
            }
            return false;
        }
        else => return false,
    }
}

fn is_handed_on(hir: HirFile, bound: BoundInfo, expression: ExprId): bool {
    switch (bound.parent_of_expr(expression)) {
        .Expr above => {
            if (above >= hir.exprs.len) return false;
            return switch (hir.exprs[above].kind) {
                .Call, .New, .Array => true,
                .Assign info => info.op == null,
                else => false,
            };
        }
        .VarInit, .Prop, .MemberInit => return true,
        .Other => return false,
    }
}

fn is_number(text: []const u8): bool {
    if (text.len == 0) return false;
    for (b of text) { if (b < '0' || b > '9') return false; }
    return true;
}

pub struct HeldRequires {
    allocator: std.mem.Allocator, request: FinishedFile,
    values: std.AutoHashMap(ExprId, void), to_follow: std.array_list.Managed(ExprId),
    variables: std.AutoHashMap(SymbolId, void), mentions_built: bool = false,
    mentions: std.AutoHashMap(SymbolId, std.array_list.Managed(ExprId)),
    properties: std.AutoHashMap(Atom, void), lists: std.AutoHashMap(ExprId, void),
    lists_to_follow: std.array_list.Managed(ExprId), variables_of_lists: std.AutoHashMap(SymbolId, void),
    properties_of_lists: std.AutoHashMap(Atom, void), is_bound: bool = false,
    names: std.array_list.Managed(Atom),

    static fn init(allocator: std.mem.Allocator, request: FinishedFile): HeldRequires {
        return HeldRequires{
            allocator: allocator, request: request,
            values: std.AutoHashMap(ExprId, void).init(allocator),
            to_follow: std.array_list.Managed(ExprId).init(allocator),
            variables: std.AutoHashMap(SymbolId, void).init(allocator),
            mentions: std.AutoHashMap(SymbolId, std.array_list.Managed(ExprId)).init(allocator),
            properties: std.AutoHashMap(Atom, void).init(allocator),
            lists: std.AutoHashMap(ExprId, void).init(allocator),
            lists_to_follow: std.array_list.Managed(ExprId).init(allocator),
            variables_of_lists: std.AutoHashMap(SymbolId, void).init(allocator),
            properties_of_lists: std.AutoHashMap(Atom, void).init(allocator),
            names: std.array_list.Managed(Atom).init(allocator),
        };
    }

    ~init() {
        _.values.deinit(); _.to_follow.deinit(); _.variables.deinit();
        let it = _.mentions.valueIterator();
        while (list := it.next()) list.deinit();
        _.mentions.deinit(); _.properties.deinit(); _.lists.deinit();
        _.lists_to_follow.deinit(); _.variables_of_lists.deinit();
        _.properties_of_lists.deinit(); _.names.deinit();
    }

    fn ensure_mentions(*_)! {
        if (_.mentions_built) return;
        _.mentions_built = true;
        const hir = _.request.hir;
        const bound = _.request.bound;
        let idx: usize = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const expr = u32(idx);
            const is_ident = switch (hir.exprs[idx].kind) { .Ident => true, else => false };
            if (!is_ident) continue;
            switch (bound.binding(expr)) {
                .Symbol sym => {
                    const gop = _.mentions.getOrPut(sym)?;
                    if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(ExprId).init(_.allocator);
                    gop.value_ptr.append(expr)?;
                }
                else => {},
            }
        }
    }

    fn follow_all(*_)! {
        while (true) {
            if (_.to_follow.items.len > 0) {
                const value = _.to_follow.pop() ?? continue;
                const gop = _.values.getOrPut(value)?;
                if (!gop.found_existing) _.follow(value)?;
            } else if (_.lists_to_follow.items.len > 0) {
                const list = _.lists_to_follow.pop() ?? continue;
                const gop = _.lists.getOrPut(list)?;
                if (!gop.found_existing) _.follow_list(list)?;
            } else {
                return;
            }
        }
    }

    fn follow(*_, value: ExprId)! {
        let dests = _.find_destinations(value)?;
        defer dests.deinit();
        for (destination of dests.items) {
            switch (destination) {
                .Expression above => _.to_follow.append(above)?,
                .Variable b => _.follow_variable(b)?,
                .Property name => _.properties.put(name, undefined)?,
                .ListElement list => _.add_list(list)?,
            }
        }
        const hir = _.request.hir;
        const bound = _.request.bound;
        let above: ExprId = 0;
        switch (bound.parent_of_expr(value)) { .Expr a => { above = a; } else => { return; } }
        if (above >= hir.exprs.len) return;
        switch (hir.exprs[above].kind) {
            .Dot d => {
                if (d.obj == value && d.name == KNOWN_BIND) {
                    switch (bound.parent_of_expr(above)) {
                        .Expr outer => {
                            if (outer < hir.exprs.len) {
                                switch (hir.exprs[outer].kind) {
                                    .Call cid => {
                                        if (cid < hir.calls.len && hir.calls[cid].callee == above) {
                                            _.is_bound = true;
                                            const args = hir.ids_slice(hir.calls[cid].args);
                                            _.add_text(if (args.len > 1) args[1] else null)?;
                                            _.to_follow.append(outer)?;
                                        }
                                    }
                                    else => {},
                                }
                            }
                        }
                        else => {},
                    }
                }
            }
            .Call cid => { if (cid < hir.calls.len && hir.calls[cid].callee != value) _.add_texts_beside(hir.calls[cid], value)?; }
            .New cid => { if (cid < hir.calls.len && hir.calls[cid].callee != value) _.add_texts_beside(hir.calls[cid], value)?; }
            else => {},
        }
    }

    fn follow_list(*_, list: ExprId)! {
        let dests = _.find_destinations(list)?;
        defer dests.deinit();
        for (destination of dests.items) {
            switch (destination) {
                .Expression above => _.lists_to_follow.append(above)?,
                .Variable b => _.follow_variable_of_list(b)?,
                .Property name => _.properties_of_lists.put(name, undefined)?,
                .ListElement outer => _.add_list(outer)?,
            }
        }
    }

    fn add_list(*_, raw_list: ExprId)! {
        const hir = _.request.hir;
        const list = hir.skip_type_assertions(raw_list);
        if (pair := hir.member_key(list)) {
            switch (pair.key) {
                .Name name => _.properties_of_lists.put(name, undefined)?,
                .PrivateName name => _.properties_of_lists.put(name, undefined)?,
                .Computed => _.add_list(pair.obj)?,
            }
            return;
        }
        if (list < hir.exprs.len && switch (hir.exprs[list].kind) { .Ident => true, else => false }) {
            _.follow_variable_of_list(_.request.bound.binding(list))?;
            if (init_val := _.find_initializer(list)) {
                switch (init_val) { .Expression other_name => _.add_aliased_list(other_name)?, else => {} }
            }
            return;
        }
        _.lists_to_follow.append(list)?;
    }

    fn add_aliased_list(*_, raw_name: ExprId)! {
        const hir = _.request.hir;
        const name = hir.skip_type_assertions(raw_name);
        if (pair := hir.member_key(name)) {
            switch (pair.key) {
                .Name prop => _.properties_of_lists.put(prop, undefined)?,
                .PrivateName prop => _.properties_of_lists.put(prop, undefined)?,
                .Computed => {},
            }
        } else if (name < hir.exprs.len && switch (hir.exprs[name].kind) { .Ident => true, else => false }) {
            _.follow_variable_of_list(_.request.bound.binding(name))?;
        }
    }

    fn find_destinations(value: ExprId): std.array_list.Managed(Destination)! {
        let out = std.array_list.Managed(Destination).init(_.allocator);
        errdefer out.deinit();
        const hir = _.request.hir;
        const bound = _.request.bound;
        let above: ExprId = 0;
        switch (bound.parent_of_expr(value)) {
            .VarInit decl_id => {
                if (decl_id < hir.var_decls.len) {
                    const pat = hir.var_decls[decl_id].pat;
                    if (pat < hir.pats.len && switch (hir.pats[pat].kind) { .Ident => true, else => false }) {
                        out.append(Destination{ Variable: bound.initialized_binding(pat) })?;
                    }
                }
                return out;
            }
            .Prop prop_id => {
                if (prop_id < hir.props.len && hir.props[prop_id].kind != .Spread) {
                    if (name := hir.props[prop_id].key.name()) out.append(Destination{ Property: name })?;
                }
                return out;
            }
            .MemberInit mem_id => {
                if (mem_id < hir.members.len) {
                    if (name := hir.members[mem_id].key.name()) out.append(Destination{ Property: name })?;
                }
                return out;
            }
            .Expr a => { above = a; }
            .Other => return out,
        }
        if (above >= hir.exprs.len) return out;
        switch (hir.exprs[above].kind) {
            .As, .Satisfies, .AsConst, .NonNull => out.append(Destination{ Expression: above })?,
            .Cond c => { if (c.test_expr != value) out.append(Destination{ Expression: above })?; }
            .Binary b => {
                if (b.op == .Or || b.op == .Nullish || (b.right == value && (b.op == .And || b.op == .Comma))) {
                    out.append(Destination{ Expression: above })?;
                }
            }
            .Assign a => {
                let ok_op = true;
                if (op := a.op) ok_op = (op == .Or || op == .Nullish || op == .And);
                if (ok_op && a.value == value) {
                    const target = hir.skip_type_assertions(a.target);
                    out.append(Destination{ Expression: above })?;
                    if (pair := hir.member_key(target)) {
                        switch (pair.key) {
                            .Name name => out.append(Destination{ Property: name })?,
                            .PrivateName name => out.append(Destination{ Property: name })?,
                            .Computed => out.append(Destination{ ListElement: pair.obj })?,
                        }
                    } else if (target < hir.exprs.len && switch (hir.exprs[target].kind) { .Ident => true, else => false }) {
                        out.append(Destination{ Variable: bound.binding(target) })?;
                    }
                }
            }
            .Array => out.append(Destination{ ListElement: above })?,
            .Call cid => {
                if (cid < hir.calls.len && hir.calls[cid].callee != value) {
                    if (p := _.find_parameter_that_takes(hir.calls[cid], value)) out.append(Destination{ Variable: Binding{ Symbol: p } })?;
                }
            }
            .New cid => {
                if (cid < hir.calls.len && hir.calls[cid].callee != value) {
                    if (p := _.find_parameter_that_takes(hir.calls[cid], value)) out.append(Destination{ Variable: Binding{ Symbol: p } })?;
                }
            }
            else => {},
        }
        return out;
    }

    fn follow_variable(*_, b: Binding)! {
        switch (b) {
            .Symbol sym => {
                const gop = _.variables.getOrPut(sym)?;
                if (!gop.found_existing) {
                    _.ensure_mentions()?;
                    if (list := _.mentions.get(sym)) _.to_follow.appendSlice(list.items)?;
                }
            }
            else => {},
        }
    }

    fn follow_variable_of_list(*_, b: Binding)! {
        switch (b) {
            .Symbol sym => {
                const gop = _.variables_of_lists.getOrPut(sym)?;
                if (!gop.found_existing) {
                    _.ensure_mentions()?;
                    if (list := _.mentions.get(sym)) _.lists_to_follow.appendSlice(list.items)?;
                }
            }
            else => {},
        }
    }

    fn find_parameter_that_takes(call: CallNode, value: ExprId): SymbolId? {
        const hir = _.request.hir;
        const bound = _.request.bound;
        let callee = hir.skip_type_assertions(call.callee);
        let leading: usize = 0;
        if (pair := hir.member_key(callee)) {
            switch (pair.key) {
                .Name n => { if (n == KNOWN_CALL) { callee = hir.skip_type_assertions(pair.obj); leading = 1; } }
                else => {},
            }
        }
        const args = hir.ids_slice(call.args);
        let place: usize? = null;
        let i: usize = 0;
        while (i < args.len) : (i += 1) { if (args[i] == value) { place = i; break; } }
        if (place == null) return null;
        const p = place.?;
        if (p < leading) return null;
        const pat = _.find_parameter(callee, p - leading);
        if (pat == null) return null;
        return bound.declared_param_symbol(pat.?);
    }

    fn add_texts_beside(*_, call: CallNode, value: ExprId)! {
        const hir = _.request.hir;
        if (pair := hir.member_key(hir.skip_type_assertions(call.callee))) _.add_texts_in_list(pair.obj)?;
        for (arg of hir.ids_slice(call.args)) { if (arg != value) _.add_texts_in_list(arg)?; }
    }

    fn find_parameter(callee: ExprId, place: usize): PatId? {
        const hir = _.request.hir;
        if (callee >= hir.exprs.len) return null;
        let func_id: FnId = 0;
        switch (hir.exprs[callee].kind) {
            .Fn f => { func_id = f; }
            .Ident => {
                const f_opt = _.find_function(callee);
                if (f_opt == null) return null;
                func_id = f_opt.?;
            }
            else => return null,
        }
        if (func_id >= hir.fns.len) return null;
        const params = hir.fns[func_id].params;
        if (place >= params.len) return null;
        const param_idx = params.start + u32(place);
        if (param_idx >= hir.params.len) return null;
        const pat = hir.params[param_idx].pat;
        if (pat >= hir.pats.len) return null;
        const is_ident = switch (hir.pats[pat].kind) { .Ident => true, else => false };
        return if (is_ident) pat else null;
    }

    fn find_function(name: ExprId): FnId? {
        const hir = _.request.hir;
        const init_opt = _.find_initializer(name);
        if (init_opt == null) return null;
        let cls_id: ClassId? = null;
        switch (init_opt.?) {
            .Class c => { cls_id = c; }
            .Expression v => {
                const s = hir.skip_type_assertions(v);
                if (s < hir.exprs.len) {
                    switch (hir.exprs[s].kind) {
                        .Class c => { cls_id = c; }
                        .Fn f => return f,
                        else => return null,
                    }
                } else return null;
            }
            .Function f => return f,
            else => return null,
        }
        if (cls_id == null) return null;
        const cid = cls_id.?;
        if (cid >= hir.classes.len) return null;
        const span = hir.classes[cid].members;
        let i: u32 = 0;
        while (i < span.len) : (i += 1) {
            const mid = span.start + i;
            if (mid < hir.members.len && hir.members[mid].kind == .Constructor && hir.members[mid].func != FN_ID_NONE) {
                return hir.members[mid].func;
            }
        }
        return null;
    }

    fn find_initializer(name: ExprId): BindingInitializer? {
        if (name >= _.request.hir.exprs.len) return null;
        const is_ident = switch (_.request.hir.exprs[name].kind) { .Ident => true, else => false };
        if (!is_ident) return null;
        switch (_.request.bound.binding(name)) {
            .Symbol sym => { if (_.request.bound.is_stable_binding(sym)) return _.request.bound.binding_initializer(sym); }
            else => {},
        }
        return null;
    }

    fn look_at_call(*_, call_id: CallId)! {
        if (handed := _.find_texts_handed_to_require(call_id)) {
            switch (handed) {
                .One text => _.add_text(text)?,
                .List list => _.add_texts_in_list(list)?,
            }
        }
    }

    fn find_texts_handed_to_require(call_id: CallId): TextsHandedToRequire? {
        const hir = _.request.hir;
        if (call_id >= hir.calls.len) return null;
        const call = hir.calls[call_id];
        let callee = hir.skip_type_assertions(call.callee);
        if (callee < hir.exprs.len) {
            switch (hir.exprs[callee].kind) {
                .Binary b => { if (b.op == .Comma) callee = hir.skip_type_assertions(b.right); }
                else => {},
            }
        }
        const args = hir.ids_slice(call.args);
        if (_.may_be_require(callee)) {
            return if (args.len > 0) TextsHandedToRequire{ One: args[0] } else null;
        }
        const pair_opt = hir.member_key(callee);
        if (pair_opt == null) return null;
        const pair = pair_opt.?;
        let way: Atom = 0;
        switch (pair.key) { .Name n => { way = n; } else => return null }
        if ((way != KNOWN_CALL && way != KNOWN_APPLY) || !_.may_be_require(hir.skip_type_assertions(pair.obj))) return null;
        if (args.len <= 1) return null;
        return if (way == KNOWN_CALL) TextsHandedToRequire{ One: args[1] } else TextsHandedToRequire{ List: args[1] };
    }

    fn may_be_require(callee: ExprId): bool {
        if (_.values.contains(callee)) return true;
        const hir = _.request.hir;
        if (pair := hir.member_key(callee)) {
            switch (pair.key) {
                .Name name => return _.properties.contains(name) || (is_number(_.request.atoms.bytes(name)) && _.may_be_list(pair.obj)),
                .PrivateName name => return _.properties.contains(name),
                .Computed => return _.may_be_list(pair.obj),
            }
        }
        return _.is_property_of(_.properties, callee);
    }

    fn may_be_list(raw_value: ExprId): bool {
        const hir = _.request.hir;
        const value = hir.skip_type_assertions(raw_value);
        if (_.lists.contains(value)) return true;
        if (pair := hir.member_key(value)) {
            switch (pair.key) {
                .Name name => return _.properties_of_lists.contains(name) || (is_number(_.request.atoms.bytes(name)) && _.may_be_list(pair.obj)),
                .PrivateName name => return _.properties_of_lists.contains(name),
                .Computed => return _.may_be_list(pair.obj),
            }
        }
        return _.is_property_of(_.properties_of_lists, value);
    }

    fn is_property_of(set_ref: std.AutoHashMap(Atom, void), variable: ExprId): bool {
        if (init_val := _.find_initializer(variable)) {
            switch (init_val) {
                .PatternProperty path => { if (path.len > 0) return set_ref.contains(path[path.len - 1]); }
                else => {},
            }
        }
        return false;
    }

    fn add_text(*_, arg: ExprId?)! {
        if (arg == null) return;
        const expr = _.request.hir.skip_type_assertions(arg.?);
        if (text := constant_text(_.request, expr)) {
            if (is_relative_path(_.request.atoms.bytes(text))) _.names.append(text)?;
        }
    }

    fn add_texts_in_list(*_, raw_list: ExprId)! {
        const hir = _.request.hir;
        let list = hir.skip_type_assertions(raw_list);
        if (init_val := _.find_initializer(list)) {
            switch (init_val) { .Expression val => { list = hir.skip_type_assertions(val); } else => {} }
        }
        if (list < hir.exprs.len) {
            switch (hir.exprs[list].kind) {
                .Array items => { for (item of hir.ids_slice(items)) _.add_text(item)?; }
                else => {},
            }
        }
    }
}

pub fn find_names_for_held_requires(
    allocator: std.mem.Allocator,
    request: FinishedFile,
    initial_mentions: []const ExprId,
    reads_create_require: bool,
): std.array_list.Managed(Atom)! {
    const hir = request.hir;
    const bound = request.bound;
    let result = std.array_list.Managed(Atom).init(allocator);
    if (!bound.may_name_own_require()) return result;
    errdefer result.deinit();
    let mentions = std.array_list.Managed(ExprId).init(allocator);
    defer mentions.deinit();
    mentions.appendSlice(initial_mentions)?;
    let held = HeldRequires.init(allocator, request);
    if (reads_create_require || names_create_require(hir)) {
        let idx: usize = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const expr = u32(idx);
            const is_call = switch (hir.exprs[idx].kind) { .Call => true, else => false };
            if (is_call && !request.analysis.is_dead_expr(expr)) mentions.append(expr)?;
        }
        let i: usize = 1;
        while (i < mentions.items.len) : (i += 1) {
            const key = mentions.items[i];
            let j = i;
            while (j > 0 && mentions.items[j - 1] > key) { mentions.items[j] = mentions.items[j - 1]; j -= 1; }
            mentions.items[j] = key;
        }
    }
    for (expression of mentions.items) {
        if (yields_require(request, expression)) {
            held.to_follow.append(expression)?;
        } else if (is_module_object(hir, bound, expression) && is_handed_on(hir, bound, expression)) {
            held.properties.put(KNOWN_REQUIRE, undefined)?;
        }
    }
    held.follow_all()?;
    const in_sight = held.properties.count() == 0 && held.variables.count() == 0 &&
        held.lists.count() == 0 && held.variables_of_lists.count() == 0 &&
        held.properties_of_lists.count() == 0 && !held.is_bound;
    if (!in_sight) {
        let idx: usize = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const expr = u32(idx);
            switch (hir.exprs[idx].kind) {
                .Call call_id => {
                    if (!request.analysis.has_import_site(expr) && !request.analysis.is_dead_expr(expr)) {
                        held.look_at_call(call_id)?;
                    }
                }
                else => {},
            }
        }
    }
    let seen = std.AutoHashMap(Atom, void).init(allocator);
    defer seen.deinit();
    for (name of held.names.items) {
        const gop = seen.getOrPut(name)?;
        if (!gop.found_existing) result.append(name)?;
    }
    return result;
}
