// Source: bun-v1.5.0 src/sema/fold/folder_calls.rs | Eco: standalone
//! Constant folding for call, import, and construction expressions (`charCodeAt`, `split`, `join`, `replace`, feature flags).

pub type Atom = u32;
pub type ExprId = u32;
pub type SymbolId = u32;

pub const ATOM_EMPTY: Atom = 0;
pub const ATOM_CHAR_CODE_AT: Atom = 1;
pub const ATOM_JOIN: Atom = 2;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;

pub enum Chain: u8 { No, Start, Continue }
pub enum Effects: u8 { SideEffect, DeadZoneCheck, TypeTest, None }
pub enum MadeByCall: u8 { WholePath, Part }

pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct Call { callee: ExprId, args: IdList, chain: Chain = .No }
pub struct DotExpr { obj: ExprId, name: Atom, chain: Chain }
pub struct RegexExpr { pattern: Atom, flags: Atom }
pub union(enum) ExprKind { String: Atom, Ident: Atom, Array: IdList, Dot: DotExpr, Regex: RegexExpr, As: ExprId, Other: void }
pub union(enum) MemberKey { Name: Atom, Index: u32 }
pub struct MemberKeyEntry { obj: ExprId, key: MemberKey }
pub union(enum) Constant { Undefined: void, Boolean: bool, Number: f64, String: Atom }
pub union(enum) Primitive { Constant: Constant, Other: u32 }
pub union(enum) Value { Known: Primitive, Unknown: void }
pub union(enum) DataValue { String: Atom, Array: []const DataValue }
pub union(enum) Decision { Constant: Constant, Data: *const DataValue! }
pub struct PathState { is_dropped: bool = false, is_left_by_parser: bool = false, user_defined: bool = false }
pub union(enum) Binding { None: void, Symbol: SymbolId }
pub union(enum) ImportSpecifier { Constant: Atom, Pattern: Atom, OneOf: u32, Unknown: void }
pub struct ListAsWritten { items: IdList, effects: Effects }

pub struct Folded {
    value: Value = .Unknown,
    effects: Effects = .SideEffect,
    static fn unknown(): Folded { return Folded{ value: .Unknown, effects: .SideEffect }; }
    static fn new(value: Value, effects: Effects): Folded { return Folded{ value: value, effects: effects }; }
}

pub struct FolderHost {
    ctx: *!? = null,
    skip_type_assertions: *const fn (*!?, ExprId) ExprId,
    type_assertion_operand: *const fn (*!?, ExprId) ExprId?,
    expr_kind: *const fn (*!?, ExprId) ExprKind,
    is_js: *const fn (*!?) bool,
    list_item: *const fn (*!?, IdList, u32) ExprId,
    member_key: *const fn (*!?, ExprId) MemberKeyEntry?,
    features_are_unknown: *const fn (*!?) bool,
    has_feature: *const fn (*!?, Atom) bool,
    find_feature_flag: *const fn (*!?, ExprId) Atom?,
    record_call_error: *const fn (*!?, ExprId),
    holds_under_minify_syntax: *const fn (*!?, Call) f64?,
    mark_folded_under_minify_syntax_alone: *const fn (*!?, ExprId),
    mark_folded_by_build_alone: *const fn (*!?, ExprId),
    decide: *const fn (*!?, ExprId, Decision) Folded,
    path_state: *const fn (*!?, ExprId) PathState?,
    fold_short_circuit: *const fn (*!?, ExprId, ExprId, Chain) Folded?,
    call_site_arguments: *const fn (*!?, ExprId) IdList?,
    folded: *const fn (*!?, ExprId) Folded,
    is_literal_to_bun_run: *const fn (*!?, ExprId) bool,
    to_constant: *const fn (*!?, Primitive) Constant,
    is_string: *const fn (*!?, Primitive) bool,
    is_nullish: *const fn (*!?, Primitive) bool,
    is_enum_member_written_in_place: *const fn (*!?, ExprId) bool,
    is_kept_in_one_piece: *const fn (*!?, ExprId, Atom) bool,
    first_addend: *const fn (*!?, ExprId) ExprId,
    atom_bytes: *const fn (*!?, Atom) []const u8,
    intern_atom: *const fn (*!?, []const u8) Atom,
    name_of_join: *const fn (*!?) Atom?,
    name_of_split: *const fn (*!?) Atom?,
    name_of_replace: *const fn (*!?) Atom?,
    add_all: *const fn (*!?, []const Value) Value,
    binding: *const fn (*!?, ExprId) Binding,
    find_const_initializer: *const fn (*!?, ExprId) ExprId?,
    is_evaluated_ident: *const fn (*!?, ExprId) bool,
    is_store_target: *const fn (*!?, ExprId) bool,
    is_visible_to_eval: *const fn (*!?, SymbolId) bool,
    is_reached_without_mention: *const fn (*!?, SymbolId) bool,
    is_handed_on: *const fn (*!?, SymbolId, Atom?) bool,
    alloc_data_array: *const fn (*!?, []const DataValue) *const DataValue!,
    push_text_has_dollar: *const fn (*!?, Primitive) bool,
    is_known_literal_construction: *const fn (*!?, Call) bool,
    insert_condition: *const fn (*!?, ExprId, bool),
    may_construct_worker: *const fn (*!?, ExprId) bool,
    find_specifier: *const fn (*!?, ExprId) ImportSpecifier,
    starts_with_whole_path_made_by_call: *const fn (*!?, ExprId) bool,
    starts_at_own_directory: *const fn (*!?, ExprId) bool,
    push_specifier: *const fn (*!?, ExprId, ImportSpecifier),
    push_name_made_by_call: *const fn (*!?, ExprId, MadeByCall),
    push_path_made_by_call: *const fn (*!?, ExprId),
    push_path_from_own_dir: *const fn (*!?, ExprId),
    set_followed_path_call: *const fn (*!?, bool),
    get_followed_path_call: *const fn (*!?) bool,
}

fn minEffects(a: Effects, b: Effects): Effects { return if (u8(a) <= u8(b)) a else b; }

fn indexOfBytes(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || needle.len > haystack.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return i;
    }
    return null;
}

fn isAsciiBytes(bytes: []const u8): bool {
    for (b of bytes) { if (b >= 0x80) return false; }
    return true;
}

pub struct FolderCalls {
    host: FolderHost,
    feature_symbol: SymbolId = SYMBOL_NONE,

    fn foldCall(*_, e: ExprId, call: Call): Folded {
        const ctx = _.host.ctx;
        const callee = _.host.skip_type_assertions(ctx, call.callee);
        if (call.chain == .No && _.isFeatureCallee(callee) && !_.host.features_are_unknown(ctx)) return _.foldFeatureCall(e);
        const key = _.host.member_key(ctx, callee);
        if (mk := key) {
            const is_cc = switch (mk.key) { .Name n => n == ATOM_CHAR_CODE_AT, .Index => false };
            if (is_cc) {
                if (code := _.host.holds_under_minify_syntax(ctx, call)) {
                    if (_.findCharCodeInWrittenText(call) == null) _.host.mark_folded_under_minify_syntax_alone(ctx, e);
                    return _.host.decide(ctx, e, Decision{ Constant: Constant{ Number: code } });
                }
            }
        }
        let is_dropped = false;
        let is_user_def = false;
        if (st := _.host.path_state(ctx, call.callee)) {
            is_dropped = st.is_dropped && !st.is_left_by_parser;
            is_user_def = st.user_defined;
        }
        if (!(is_dropped && is_user_def)) _.host.mark_folded_by_build_alone(ctx, e);
        if (is_dropped) return _.host.decide(ctx, e, Decision{ Constant: .Undefined });
        if (call.chain != .No) {
            if (folded := _.host.fold_short_circuit(ctx, e, call.callee, call.chain)) return folded;
        }
        if (given := _.host.call_site_arguments(ctx, e)) _.recordSpecifier(given);
        const dot_info = switch (_.host.expr_kind(ctx, callee)) { .Dot d => d, else => return Folded.unknown() };
        if (dot_info.chain != .No || call.chain != .No) return Folded.unknown();
        if (call.args.len == 1) {
            if (pieces := _.splitWrittenText(call, dot_info.obj, dot_info.name)) return _.host.decide(ctx, e, Decision{ Data: pieces });
        }
        if (mk := key) {
            const is_join = switch (mk.key) { .Name n => n == ATOM_JOIN, .Index => false };
            if (is_join) {
                if (joined := _.foldJoinOfConstants(call, mk.obj)) {
                    if (joined.effects == .None) {
                        switch (joined.value) {
                            .Known prim => return _.host.decide(ctx, e, Decision{ Constant: _.host.to_constant(ctx, prim) }),
                            .Unknown => {}
                        }
                    }
                    return joined;
                }
            }
        }
        if (call.args.len != 2) return Folded.unknown();
        return _.foldReplaceAtEndOfText(call, dot_info.obj, dot_info.name) ?? Folded.unknown();
    }

    fn constantOf(e: ExprId): Constant? {
        const ctx = _.host.ctx;
        return switch (_.host.folded(ctx, e).value) {
            .Known prim => if (_.host.is_literal_to_bun_run(ctx, e)) _.host.to_constant(ctx, prim) else null,
            .Unknown => null,
        };
    }

    fn findCharCodeInWrittenText(call: Call): f64? {
        const ctx = _.host.ctx;
        const callee = _.host.skip_type_assertions(ctx, call.callee);
        const obj = switch (_.host.expr_kind(ctx, callee)) { .Dot d => d.obj, else => return null };
        if (call.args.len != 1 || _.host.is_enum_member_written_in_place(ctx, obj)) return null;
        const text = switch (_.constantOf(obj) ?? return null) { .String s => s, else => return null };
        const index = switch (_.constantOf(_.host.list_item(ctx, call.args, 0)) ?? return null) { .Number n => n, else => return null };
        let first_piece = text;
        if (!_.host.is_kept_in_one_piece(ctx, obj, text)) {
            const addend = _.host.first_addend(ctx, _.host.skip_type_assertions(ctx, obj));
            first_piece = switch (_.host.expr_kind(ctx, addend)) {
                .String written => if (written != ATOM_EMPTY) written else return null,
                else => return null,
            };
        }
        const bytes = _.host.atom_bytes(ctx, first_piece);
        const len_f = @as(f64, @floatFromInt(bytes.len));
        if (@rem(index, 1.0) == 0.0 && index >= 0.0 && index < len_f && isAsciiBytes(bytes)) {
            return @as(f64, @floatFromInt(bytes[@as(usize, @intFromFloat(index))]));
        }
        return null;
    }

    fn foldJoinOfConstants(call: Call, list: ExprId): Folded? {
        const ctx = _.host.ctx;
        if ((_.host.name_of_join(ctx) ?? return null) != ATOM_JOIN || call.args.len > 1) return null;
        const comma = Value{ Known: Primitive{ Constant: Constant{ String: _.host.intern_atom(ctx, ",") } } };
        let separator = Folded.new(comma, .None);
        if (call.args.len == 1) {
            const given = _.host.folded(ctx, _.host.list_item(ctx, call.args, 0));
            switch (given.value) {
                .Known prim => {
                    if (_.host.is_string(ctx, prim)) {
                        separator = given;
                    } else {
                        const is_undef = switch (prim) { .Constant c => c == .Undefined, .Other => false };
                        if (!is_undef) return null;
                        separator = Folded.new(comma, given.effects);
                    }
                }
                .Unknown => return null,
            }
        }
        const list_info = _.findListAsWritten(list) ?? return null;
        let parts = unsafe { std.heap.page_allocator.alloc(Value, usize(list_info.items.len) * 2 + 1) catch return null };
        defer unsafe { std.heap.page_allocator.free(parts); }
        let count: usize = 0;
        parts[count] = Value{ Known: Primitive{ Constant: Constant{ String: ATOM_EMPTY } } };
        count += 1;
        let i: u32 = 0;
        while (i < list_info.items.len) : (i += 1) {
            const elem = switch (_.host.folded(ctx, _.host.list_item(ctx, list_info.items, i)).value) { .Known p => p, .Unknown => return null };
            if (i > 0) { parts[count] = separator.value; count += 1; }
            if (!_.host.is_nullish(ctx, elem)) { parts[count] = Value{ Known: elem }; count += 1; }
        }
        return Folded.new(_.host.add_all(ctx, parts[0..count]), minEffects(list_info.effects, separator.effects));
    }

    fn effectsOfItems(items: IdList): Effects {
        const ctx = _.host.ctx;
        let eff: Effects = .None;
        let i: u32 = 0;
        while (i < items.len) : (i += 1) eff = minEffects(eff, _.host.folded(ctx, _.host.list_item(ctx, items, i)).effects);
        return eff;
    }

    fn findListAsWritten(written: ExprId): ListAsWritten? {
        const ctx = _.host.ctx;
        const casts_eff = _.effectsOfCastsAround(written);
        const inner = _.host.skip_type_assertions(ctx, written);
        switch (_.host.expr_kind(ctx, inner)) {
            .Array items => return ListAsWritten{ items: items, effects: minEffects(casts_eff, _.effectsOfItems(items)) },
            .Ident => {}
            else => return null,
        }
        const holder = switch (_.host.binding(ctx, inner)) { .Symbol sym => sym, .None => return null };
        const init_expr = _.host.find_const_initializer(ctx, inner) ?? return null;
        const items = switch (_.host.expr_kind(ctx, _.host.skip_type_assertions(ctx, init_expr))) { .Array arr => arr, else => return null };
        const stays = _.host.is_evaluated_ident(ctx, inner)
            && !_.host.is_store_target(ctx, inner)
            && !_.host.is_visible_to_eval(ctx, holder)
            && u8(_.effectsOfItems(items)) >= u8(Effects.TypeTest)
            && !_.host.is_reached_without_mention(ctx, holder)
            && !_.host.is_handed_on(ctx, holder, _.host.name_of_join(ctx));
        return if (stays) ListAsWritten{ items: items, effects: minEffects(casts_eff, .DeadZoneCheck) } else null;
    }

    fn effectsOfCastsAround(written_start: ExprId): Effects {
        const ctx = _.host.ctx;
        let written = written_start;
        let eff: Effects = .None;
        while (operand := _.host.type_assertion_operand(ctx, written)) {
            if (!_.host.is_js(ctx) && _.host.expr_kind(ctx, written) == .As) eff = .TypeTest;
            written = operand;
        }
        return eff;
    }

    fn splitWrittenText(call: Call, obj: ExprId, name: Atom): *const DataValue!? {
        const ctx = _.host.ctx;
        if (call.args.len == 0) return null;
        const text = _.writtenText(obj) ?? return null;
        const sep = _.writtenText(_.host.list_item(ctx, call.args, 0)) ?? return null;
        if ((_.host.name_of_split(ctx) ?? return null) != name || sep.len == 0 || !std.unicode.utf8ValidateSlice(text) || !std.unicode.utf8ValidateSlice(sep)) return null;
        let pieces = unsafe { std.heap.page_allocator.alloc(DataValue, text.len + 1) catch return null };
        defer unsafe { std.heap.page_allocator.free(pieces); }
        let count: usize = 0;
        let rest = text;
        while (found := indexOfBytes(rest, sep)) {
            pieces[count] = DataValue{ String: _.host.intern_atom(ctx, rest[0..found]) };
            count += 1;
            rest = rest[found + sep.len..];
        }
        pieces[count] = DataValue{ String: _.host.intern_atom(ctx, rest) };
        return _.host.alloc_data_array(ctx, pieces[0..count + 1]);
    }

    fn writtenText(e: ExprId): ([]const u8)? {
        const ctx = _.host.ctx;
        return switch (_.host.expr_kind(ctx, _.host.skip_type_assertions(ctx, e))) { .String text => _.host.atom_bytes(ctx, text), else => null };
    }

    fn foldReplaceAtEndOfText(call: Call, obj: ExprId, name: Atom): Folded? {
        const ctx = _.host.ctx;
        if (call.args.len != 2) return null;
        const regex = switch (_.host.expr_kind(ctx, _.host.list_item(ctx, call.args, 0))) { .Regex r => r, else => return null };
        if (_.host.atom_bytes(ctx, regex.flags).len != 0) return null;
        const text = _.foldedText(obj) ?? return null;
        const replacement = _.foldedText(_.host.list_item(ctx, call.args, 1)) ?? return null;
        if ((_.host.name_of_replace(ctx) ?? return null) != name) return null;
        const prim = switch (replacement) { .Known p => p, .Unknown => return null };
        if (_.host.push_text_has_dollar(ctx, prim)) return null;
        const pat_bytes = _.host.atom_bytes(ctx, regex.pattern);
        let parts: [2]Value = [text, replacement];
        if (std.mem.eql(u8, pat_bytes, "^")) parts = [replacement, text]
        else if (!std.mem.eql(u8, pat_bytes, "$")) return null;
        return Folded.new(_.host.add_all(ctx, parts[0..2]), .None);
    }

    fn foldedText(e: ExprId): Value? {
        const ctx = _.host.ctx;
        const f = _.host.folded(ctx, e);
        if (f.effects != .None) return null;
        return switch (f.value) { .Known prim => if (_.host.is_string(ctx, prim)) f.value else null, .Unknown => null };
    }

    fn foldImportCall(*_, args: IdList): Folded { _.recordSpecifier(args); return Folded.unknown(); }

    fn foldConstruction(*_, e: ExprId, call: Call): Folded {
        const ctx = _.host.ctx;
        if (_.host.is_known_literal_construction(ctx, call)) {
            _.host.insert_condition(ctx, e, true);
            _.host.mark_folded_under_minify_syntax_alone(ctx, e);
        }
        if (call.args.len > 0) {
            const arg = _.host.list_item(ctx, call.args, 0);
            if (_.host.expr_kind(ctx, arg) != .String && _.host.may_construct_worker(ctx, call.callee)) {
                const spec = _.host.find_specifier(ctx, arg);
                switch (spec) {
                    .Constant url => { if (std.mem.startsWith(u8, _.host.atom_bytes(ctx, url), "data:")) _.host.push_specifier(ctx, arg, spec); }
                    else => {}
                }
            }
        }
        return Folded.unknown();
    }

    fn isFeatureCallee(callee: ExprId): bool {
        if (_.feature_symbol == SYMBOL_NONE) return false;
        const ctx = _.host.ctx;
        if (_.host.expr_kind(ctx, callee) != .Ident) return false;
        return switch (_.host.binding(ctx, callee)) { .Symbol s => s == _.feature_symbol, .None => false };
    }

    fn foldFeatureCall(*_, e: ExprId): Folded {
        const ctx = _.host.ctx;
        let is_enabled = false;
        if (flag := _.host.find_feature_flag(ctx, e)) is_enabled = _.host.has_feature(ctx, flag)
        else _.host.record_call_error(ctx, e);
        return _.host.decide(ctx, e, Decision{ Constant: Constant{ Boolean: is_enabled } });
    }

    fn recordSpecifier(*_, args: IdList) {
        if (args.len == 0) return;
        const ctx = _.host.ctx;
        const arg = _.host.list_item(ctx, args, 0);
        if (_.host.expr_kind(ctx, arg) == .String) return;
        _.host.set_followed_path_call(ctx, false);
        const spec = _.host.find_specifier(ctx, arg);
        const followed = _.host.get_followed_path_call(ctx);
        if (_.host.starts_with_whole_path_made_by_call(ctx, arg)) _.host.push_name_made_by_call(ctx, arg, .WholePath)
        else if (followed) _.host.push_name_made_by_call(ctx, arg, .Part);
        switch (spec) {
            .Constant => { if (followed) _.host.push_path_made_by_call(ctx, arg); }
            .Pattern => {}
            .OneOf => { return; }
            .Unknown => { return; }
        }
        _.host.push_specifier(ctx, arg, spec);
        if (_.host.starts_at_own_directory(ctx, arg)) _.host.push_path_from_own_dir(ctx, arg);
    }
}
