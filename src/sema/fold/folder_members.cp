// Source: bun-v1.5.0 src/sema/fold/folder_members.rs | Eco: standalone

pub type Atom = u32;
pub type ExprId = u32;
pub type PropId = u32;
pub type ExprIdOpt = ExprId?;
pub type BoolOpt = bool?;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const KNOWN_PROTO: Atom = 1;
pub const KNOWN_LENGTH: Atom = 2;

pub enum Chain: u8 { None = 0, Start = 1, Continue = 2 }
pub enum NameKind: u8 { Identifier = 0, StringLiteral = 1, Other = 2 }
pub enum PropKind: u8 { Init = 0, Method = 1, Getter = 2, Setter = 3 }
pub union(enum) PropKey { Name: Atom, Other: void }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId, Private: Atom }
pub struct MemberAccess { object: ExprId, key: MemberKey }
pub type MemberAccessOpt = MemberAccess?;

pub enum Effects: u8 {
    Unknown = 0, TypeTest = 1, DeadZoneCheck = 2, MemberRead = 3,
    LeftOutUnderMinifySyntax = 4, LeftOutByBunRun = 5, None = 6,

    fn min_with(other: Effects): Effects {
        return if (@intFromEnum(_) <= @intFromEnum(other)) _ else other;
    }
}

pub union(enum) Constant { Undefined: void, Number: f64, String: Atom, Other: void }
pub union(enum) Value { Unknown: void, Known: Constant }

pub struct Folded {
    value: Value = .Unknown, effects: Effects = .Unknown,
    static fn unknown(): Folded { return Folded{ value: .Unknown, effects: .Unknown }; }
    static fn from_const(c: Constant): Folded { return Folded{ value: Value{ Known: c }, effects: .None }; }
    static fn make(value: Value, effects: Effects): Folded { return Folded{ value: value, effects: effects }; }
}

pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct PropSpan { start: u32 = 0, len: u32 = 0 }
pub struct PropData { kind: PropKind = .Init, name_kind: NameKind = .Other, key: PropKey = .Other, value: ExprId = ID_NONE }
pub union(enum) ExprKind { Array: IdList, Object: PropSpan, Spread: ExprId, Missing: void, Other: void }
pub struct IndexMatch { position: usize, index: ExprId }
pub struct MemberText { value: Constant, index: ExprId? = null }

pub const MemberKeyFn = *const fn (*!?, ExprId) MemberAccessOpt;
pub const ExprKindFn = *const fn (*!?, ExprId) ExprKind;
pub const U32MapFn = *const fn (*!?, u32) u32;
pub const ExprOptFn = *const fn (*!?, ExprId) ExprIdOpt;
pub const BoolExprFn = *const fn (*!?, ExprId) bool;
pub const BoolCtxFn = *const fn (*!?) bool;
pub const FoldedFn = *const fn (*!?, ExprId) Folded;
pub const IdAtFn = *const fn (*!?, IdList, usize) ExprId;
pub const PropAtFn = *const fn (*!?, PropSpan, usize) PropData;
pub const WritePlaceFn = *const fn (*!?, ExprId, ExprId) void;
pub const MarkExprFn = *const fn (*!?, ExprId) void;
pub const BoolOptExprFn = *const fn (*!?, ExprId) BoolOpt;
pub const KeptOnePieceFn = *const fn (*!?, ExprId, Atom) bool;
pub const AtomBytesFn = *const fn (*!?, Atom) []const u8;
pub const AtomInternFn = *const fn (*!?, []const u8) Atom;

fn is_ascii(bytes: []const u8): bool {
    for (b of bytes) { if (b >= 0x80) return false; }
    return true;
}

pub fn wtf8_len_utf16(bytes: []const u8): u32 {
    let units: u32 = 0;
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b < 0x80) { units += 1; i += 1; }
        else if ((b & 0xE0) == 0xC0) { units += 1; i += 2; }
        else if ((b & 0xF0) == 0xE0) { units += 1; i += 3; }
        else { units += 2; i += 4; }
    }
    return units;
}

pub struct MemberFolder {
    ctx: *!? = null,
    member_key: MemberKeyFn, expr_kind: ExprKindFn, skip_type_assertions: U32MapFn,
    written_in_place_get: ExprOptFn, written_in_place_insert: WritePlaceFn, copy_condition: WritePlaceFn,
    folded_of: FoldedFn, is_assignment_target: BoolExprFn, is_delete_operand: BoolExprFn,
    is_removed_if_unused_by_bun_run: BoolExprFn, is_folded_by_bun_run: BoolExprFn,
    is_truthy_in_bun_run: BoolOptExprFn, is_constant_read_behind_decl: BoolExprFn,
    is_kept_in_one_piece: KeptOnePieceFn, minifies_syntax: BoolCtxFn, would_minify_syntax: BoolCtxFn,
    mark_folded_by_build_alone: MarkExprFn, mark_folded_under_minify_syntax: MarkExprFn,
    mark_cond_told_by_shape: MarkExprFn, mark_cond_told_under_minify: MarkExprFn,
    id_at: IdAtFn, prop_at: PropAtFn, atom_bytes: AtomBytesFn, atom_intern: AtomInternFn,

    fn fold_read_out_of_literal(*_, access: ExprId, chain: Chain): Folded {
        const opt_acc = _.member_key(_.ctx, access);
        let acc = MemberAccess{ object: ID_NONE, key: MemberKey{ Name: 0 } };
        if (a := opt_acc) acc = a else return Folded.unknown();
        const written = _.find_written_in_place(acc.object);
        const wk = _.expr_kind(_.ctx, written);
        let is_spelled_out = false;
        switch (wk) {
            .Array, .Object => is_spelled_out = true,
            else => { switch (_.folded_of(_.ctx, acc.object).value) { .Known => is_spelled_out = true, .Unknown => {} } },
        }
        const is_read = is_spelled_out && chain != .Continue &&
            !_.is_assignment_target(_.ctx, access) && !_.is_delete_operand(_.ctx, access);
        if (!is_read) return Folded.unknown();
        switch (wk) {
            .Array items => return _.fold_item_read(access, written, items, acc.key),
            .Object props => return _.fold_only_property_read(access, props, acc.key),
            else => return _.fold_member_of_text(access, acc.object, acc.key),
        }
    }

    fn find_written_in_place(e: ExprId): ExprId {
        const u = _.skip_type_assertions(_.ctx, e);
        if (w := _.written_in_place_get(_.ctx, u)) return w;
        return u;
    }

    fn find_index(key: MemberKey): IndexMatch? {
        let idx_expr: ExprId = ID_NONE;
        switch (key) { .Computed c => idx_expr = c, else => return null }
        switch (_.folded_of(_.ctx, idx_expr).value) {
            .Known c => {
                switch (c) {
                    .Number n => return if (n >= 0.0 && @trunc(n) == n && n <= 4294967295.0) IndexMatch{ position: @as(usize, @intFromFloat(n)), index: idx_expr } else null,
                    else => return null,
                }
            },
            .Unknown => return null,
        }
    }

    fn fold_item_read(*_, access: ExprId, list: ExprId, items: IdList, key: MemberKey): Folded {
        let m = IndexMatch{ position: 0, index: ID_NONE };
        if (found := _.find_index(key)) m = found else return Folded.unknown();
        if (m.position >= items.len) return Folded.unknown();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            switch (_.expr_kind(_.ctx, _.id_at(_.ctx, items, i))) { .Spread => return Folded.unknown(), else => {} }
        }
        if (items.len == 1 || _.is_removed_if_unused_by_bun_run(_.ctx, list)) return _.put_in_place(access, _.id_at(_.ctx, items, m.position), m.index);
        return Folded.unknown();
    }

    fn fold_only_property_read(*_, access: ExprId, properties: PropSpan, key: MemberKey): Folded {
        if (properties.len != 1) return Folded.unknown();
        let name: Atom = 0;
        switch (key) { .Name n => name = n, else => return Folded.unknown() }
        const prop = _.prop_at(_.ctx, properties, 0);
        let key_matches = false;
        switch (prop.key) { .Name pn => key_matches = pn == name, .Other => {} }
        const ok = prop.kind == .Init && (prop.name_kind == .Identifier || prop.name_kind == .StringLiteral) &&
            key_matches && name != KNOWN_PROTO;
        return if (ok) _.put_in_place(access, prop.value, null) else Folded.unknown();
    }

    fn put_in_place(*_, access: ExprId, part: ExprId, index: ExprId?): Folded {
        let folded = Folded.unknown();
        switch (_.expr_kind(_.ctx, part)) {
            .Missing => folded = Folded.from_const(.Undefined),
            else => folded = _.folded_of(_.ctx, part),
        }
        const written = _.find_written_in_place(part);
        let is_literal = false;
        switch (_.expr_kind(_.ctx, written)) { .Array, .Object => is_literal = true, else => {} }
        let is_unknown = false;
        switch (folded.value) { .Unknown => is_unknown = true, .Known => {} }
        if (!is_literal && is_unknown) return Folded.unknown();
        let effects_of_index: Effects = .None;
        if (idx := index) effects_of_index = _.folded_of(_.ctx, idx).effects;
        let evaluates_index = true;
        switch (effects_of_index) {
            .None, .LeftOutByBunRun => evaluates_index = false,
            .LeftOutUnderMinifySyntax => evaluates_index = !_.minifies_syntax(_.ctx),
            .Unknown, .TypeTest, .DeadZoneCheck, .MemberRead => evaluates_index = true,
        }
        if (is_literal && evaluates_index) return Folded.unknown();
        _.written_in_place_insert(_.ctx, access, written);
        _.copy_condition(_.ctx, access, part);
        _.note_who_writes_in_place(access, part, index);
        _.note_condition_told_in_place(access, part, index);
        return Folded.make(folded.value, folded.effects.min_with(effects_of_index));
    }

    fn is_index_folded(index: ExprId?): bool { if (idx := index) return _.is_folded_by_bun_run(_.ctx, idx); return true; }

    fn note_who_writes_in_place(*_, access: ExprId, part: ExprId, index: ExprId?) {
        const base = _.is_folded_by_bun_run(_.ctx, part) && _.is_index_folded(index);
        if (!(_.minifies_syntax(_.ctx) && base)) {
            _.mark_folded_by_build_alone(_.ctx, access);
            if (_.would_minify_syntax(_.ctx) && base) _.mark_folded_under_minify_syntax(_.ctx, access);
        }
    }

    fn note_condition_told_in_place(*_, access: ExprId, part: ExprId, index: ExprId?) {
        const base = !_.is_folded_by_bun_run(_.ctx, part) && _.is_truthy_in_bun_run(_.ctx, part) != null && _.is_index_folded(index);
        if (_.minifies_syntax(_.ctx) && base) _.mark_cond_told_by_shape(_.ctx, access);
        else if (_.would_minify_syntax(_.ctx) && base) _.mark_cond_told_under_minify(_.ctx, access);
    }

    fn fold_member_of_text(*_, access: ExprId, object: ExprId, key: MemberKey): Folded {
        const obj_folded = _.folded_of(_.ctx, object);
        let text: Atom = 0;
        switch (obj_folded.value) {
            .Known c => { switch (c) { .String s => text = s, else => return Folded.unknown() } },
            .Unknown => return Folded.unknown(),
        }
        let effects = obj_folded.effects;
        if (effects == .DeadZoneCheck && _.is_constant_read_behind_decl(_.ctx, object)) effects = .None;
        const bytes = _.atom_bytes(_.ctx, text);
        const ascii = is_ascii(bytes);
        const one_piece = _.is_kept_in_one_piece(_.ctx, object, text);
        let result = MemberText{ value: .Undefined, index: null };
        switch (key) {
            .Name name => {
                if (name == KNOWN_LENGTH && (ascii || one_piece)) {
                    result = MemberText{ value: Constant{ Number: @as(f64, @floatFromInt(wtf8_len_utf16(bytes))) }, index: null };
                } else return Folded.unknown();
            },
            .Computed => {
                if (!(ascii && one_piece)) return Folded.unknown();
                let m = IndexMatch{ position: 0, index: ID_NONE };
                if (found := _.find_index(key)) m = found else return Folded.unknown();
                if (m.position >= bytes.len) return Folded.unknown();
                result = MemberText{ value: Constant{ String: _.atom_intern(_.ctx, bytes[m.position..m.position + 1]) }, index: m.index };
            },
            .Private => return Folded.unknown(),
        }
        _.note_who_writes_in_place(access, object, result.index);
        let effects_of_index: Effects = .None;
        if (idx := result.index) effects_of_index = _.folded_of(_.ctx, idx).effects;
        return Folded.make(Value{ Known: result.value }, effects.min_with(effects_of_index));
    }
}
