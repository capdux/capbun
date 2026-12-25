// Source: bun-v1.5.0 src/aot/ir/packed_layout.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import packed_body from "./packed_body.cp";

pub const DeclaredType = gen.DeclaredType;
pub const Field = gen.Field;
pub const FieldFlags = gen.FieldFlags;
pub const FieldForm = gen.FieldForm;
pub const Layout = gen.Layout;
pub const LayoutFlags = gen.LayoutFlags;
pub const LayoutKind = gen.LayoutKind;
pub const PositionFlags = gen.PositionFlags;
pub const StaticField = gen.StaticField;
pub const FunctionId = ids.FunctionId;
pub const LayoutId = ids.LayoutId;
pub const ModuleId = ids.ModuleId;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const TypeSiteId = ids.TypeSiteId;
pub const VariableId = ids.VariableId;

const SAYS_TYPE: u32 = 1 << 0;
const HAS_SITE: u32 = 1 << 1;
const HAS_COMPUTED_KEY: u32 = 1 << 2;
const HAS_ORIGIN_LAYOUT: u32 = 1 << 3;
const HAS_ORIGIN_FIELD: u32 = 1 << 4;
const HAS_VARIABLE_NAME: u32 = 1 << 5;
const FORM_AT: u32 = 6;
const POSITION_AT: u32 = FORM_AT + bitWidth(FieldForm.ALL.bits);
const FLAGS_AT: u32 = POSITION_AT + bitWidth(PositionFlags.ALL.bits);
const RARE_FLAGS: u32 = HAS_SITE | HAS_COMPUTED_KEY | HAS_ORIGIN_LAYOUT | HAS_ORIGIN_FIELD | HAS_VARIABLE_NAME;
const MOST_WORDS_OF_FIELD: usize = 8;

const POSITION: usize = 0;
const MODULE: usize = 1;
const BASE: usize = 2;
const PLAIN_WORDS: usize = 3;

fn bitWidth(all: u32): u32 {
    return 32 - @clz(all);
}

pub struct WordReader {
    words: []const u32,
    index: usize,

    fn next(*_): u32 {
        if (_.index >= _.words.len) @panic("a packed record has its words");
        const w = _.words[_.index];
        _.index += 1;
        return w;
    }

    fn nextOptional(*_): u32? {
        const word = _.next();
        if (word == ids.optionalWord(null)) return null;
        return word;
    }

    fn nextId(*_, comptime I: type): I {
        return I.fromWord(_.next());
    }

    fn nextOptionalId(*_, comptime I: type): I? {
        return ids.optionalIdFromWord(I, _.next());
    }
}

pub struct PackScratch {
    bytes: std.array_list.Managed(u8),
    words: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): PackScratch {
        return PackScratch{
            bytes: std.array_list.Managed(u8).init(allocator),
            words: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.words.deinit();
        _.bytes.deinit();
    }

    fn unpack(*_, packed: []const u32): (WordReader)! {
        const count = packed_body.unpackedCount(packed);
        _.words.clearRetainingCapacity();
        _.words.resize(count)?;
        const slice = packed_body.unpackWords(packed, _.words.items);
        return WordReader{
            words: slice,
            index: 0,
        };
    }
}

pub fn countOf(comptime T: type, list: []const T): u32 {
    std.debug.assert(list.len <= std.math.maxInt(u32));
    return @intCast(list.len);
}

struct FieldBefore {
    key: u32,
    ty: u32,
    description: u32,

    static fn zero(): FieldBefore {
        return FieldBefore{ key: 0, ty: 0, description: 0 };
    }
}

fn pushField(field: Field, before: *FieldBefore, words: *std.array_list.Managed(u32))! {
    const unsaid_ty = DeclaredType.unsaid().ty;
    let description: u32 = (field.form.bits << @intCast(FORM_AT))
        | (field.declared.flags.bits << @intCast(POSITION_AT))
        | (field.flags.bits << @intCast(FLAGS_AT));
    if (field.declared.ty.toWord() != unsaid_ty.toWord()) description |= SAYS_TYPE;
    if (field.declared.site != null) description |= HAS_SITE;
    if (field.computed_key != null) description |= HAS_COMPUTED_KEY;
    if (field.origin_layout != null) description |= HAS_ORIGIN_LAYOUT;
    if (field.origin_field != null) description |= HAS_ORIGIN_FIELD;
    if (field.variable_name != null) description |= HAS_VARIABLE_NAME;

    const key_word = ids.optionalIdToWord(PropertyKeyId, field.key);
    let of_field: [MOST_WORDS_OF_FIELD]u32 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
    of_field[0] = key_word -% before.key;
    of_field[1] = description ^ before.description;
    let count: usize = 2;
    before.key = key_word;
    before.description = description;

    if ((description & SAYS_TYPE) != 0) {
        const ty_word = field.declared.ty.toWord();
        of_field[count] = ty_word -% before.ty;
        count += 1;
        before.ty = ty_word;
    }
    if ((description & RARE_FLAGS) != 0) {
        if (site := field.declared.site) {
            of_field[count] = site.toWord();
            count += 1;
        }
        if (ck := field.computed_key) {
            of_field[count] = ck;
            count += 1;
        }
        if (ol := field.origin_layout) {
            of_field[count] = ol.toWord();
            count += 1;
        }
        if (of_val := field.origin_field) {
            of_field[count] = of_val;
            count += 1;
        }
        if (vn := field.variable_name) {
            of_field[count] = vn.toWord();
            count += 1;
        }
    }
    words.appendSlice(of_field[0..count])?;
}

fn readField(before: *FieldBefore, reader: *WordReader): Field {
    const key_word = reader.next() +% before.key;
    const description = reader.next() ^ before.description;
    before.key = key_word;
    before.description = description;

    const ty = if ((description & SAYS_TYPE) != 0) blk: {
        before.ty = reader.next() +% before.ty;
        break :blk TypeId.fromWord(before.ty);
    } else DeclaredType.unsaid().ty;

    const site: TypeSiteId? = if ((description & HAS_SITE) != 0) reader.nextId(TypeSiteId) else null;
    const computed_key: u32? = if ((description & HAS_COMPUTED_KEY) != 0) reader.next() else null;
    const origin_layout: LayoutId? = if ((description & HAS_ORIGIN_LAYOUT) != 0) reader.nextId(LayoutId) else null;
    const origin_field: u32? = if ((description & HAS_ORIGIN_FIELD) != 0) reader.next() else null;
    const variable_name: StringId? = if ((description & HAS_VARIABLE_NAME) != 0) reader.nextId(StringId) else null;

    const pos_bits = (description >> @intCast(POSITION_AT)) & PositionFlags.ALL.bits;
    const pos_flags = PositionFlags.fromWire(pos_bits) ?? @panic("a packed field has the flags of its position");
    const fld_bits = (description >> @intCast(FLAGS_AT)) & FieldFlags.ALL.bits;
    const fld_flags = FieldFlags.fromWire(fld_bits) ?? @panic("a packed field has its flags");
    const form_bits = (description >> @intCast(FORM_AT)) & FieldForm.ALL.bits;
    const form = FieldForm.fromWire(form_bits) ?? @panic("a packed field has its form");

    return Field{
        key: ids.optionalIdFromWord(PropertyKeyId, key_word),
        declared: DeclaredType{
            ty: ty,
            site: site,
            flags: pos_flags,
        },
        computed_key: computed_key,
        flags: fld_flags,
        form: form,
        origin_layout: origin_layout,
        origin_field: origin_field,
        variable_name: variable_name,
    };
}

pub struct PackedLayout {
    data: std.array_list.Managed(u32),

    ~init() {
        _.data.deinit();
    }

    static fn new(allocator: std.mem.Allocator, layout: Layout, scratch: *PackScratch): (PackedLayout)! {
        scratch.words.clearRetainingCapacity();
        const header: [10]u32 = [
            layout.kind.toWire(),
            ids.optionalIdToWord(StringId, layout.name),
            ids.optionalIdToWord(FunctionId, layout.constructor),
            layout.computed_key_count,
            layout.flags.toWire(),
            ids.optionalWord(layout.place),
            countOf(Field, layout.fields.items),
            countOf(StaticField, layout.static_fields.items),
            countOf(LayoutId, layout.supertypes.items),
            countOf(u32, layout.declared_order.items),
        ];
        scratch.words.appendSlice(&header)?;
        let before = FieldBefore.zero();
        scratch.words.ensureUnusedCapacity(layout.fields.items.len * MOST_WORDS_OF_FIELD)?;
        for (field of layout.fields.items) {
            pushField(field, &before, &scratch.words)?;
        }
        for (sf of layout.static_fields.items) {
            scratch.words.append(sf.key.toWord())?;
            scratch.words.append(sf.variable.toWord())?;
        }
        for (st of layout.supertypes.items) {
            scratch.words.append(st.toWord())?;
        }
        scratch.words.appendSlice(layout.declared_order.items)?;

        let plain: [PLAIN_WORDS]u32 = [ 0, 0, 0 ];
        plain[POSITION] = layout.position;
        plain[MODULE] = ids.optionalIdToWord(ModuleId, layout.module);
        plain[BASE] = ids.optionalIdToWord(LayoutId, layout.base);
        let packed = packed_body.packWords(allocator, &plain, scratch.words.items, &scratch.bytes)?;
        return PackedLayout{ data: move packed };
    }

    fn position(): u32 {
        return _.data.items[POSITION];
    }

    fn hasModule(): bool {
        return _.data.items[MODULE] != ids.optionalWord(null);
    }

    fn base(): LayoutId? {
        return ids.optionalIdFromWord(LayoutId, _.data.items[BASE]);
    }

    fn setBase(*_, next_base: LayoutId?) {
        _.data.items[BASE] = ids.optionalIdToWord(LayoutId, next_base);
    }

    fn unpack(allocator: std.mem.Allocator, scratch: *PackScratch): (Layout)! {
        let reader = scratch.unpack(_.data.items[PLAIN_WORDS..])?;
        const kind = LayoutKind.fromWire(reader.next()) ?? @panic("a packed layout has a kind");
        const name = reader.nextOptionalId(StringId);
        const constructor = reader.nextOptionalId(FunctionId);
        const computed_key_count = reader.next();
        const flags = LayoutFlags.fromWire(reader.next()) ?? @panic("a packed layout has its flags");
        const place = reader.nextOptional();
        const field_count = reader.next();
        const static_field_count = reader.next();
        const supertype_count = reader.next();
        const order_count = reader.next();

        let before = FieldBefore.zero();
        let fields = std.array_list.Managed(Field).init(allocator);
        errdefer fields.deinit();
        let i: u32 = 0;
        while (i < field_count) : (i += 1) {
            fields.append(readField(&before, &reader))?;
        }

        let static_fields = std.array_list.Managed(StaticField).init(allocator);
        errdefer static_fields.deinit();
        i = 0;
        while (i < static_field_count) : (i += 1) {
            const key = reader.nextId(PropertyKeyId);
            const variable = reader.nextId(VariableId);
            static_fields.append(StaticField{ key: key, variable: variable })?;
        }

        let supertypes = std.array_list.Managed(LayoutId).init(allocator);
        errdefer supertypes.deinit();
        i = 0;
        while (i < supertype_count) : (i += 1) {
            supertypes.append(reader.nextId(LayoutId))?;
        }

        let declared_order = std.array_list.Managed(u32).init(allocator);
        errdefer declared_order.deinit();
        i = 0;
        while (i < order_count) : (i += 1) {
            declared_order.append(reader.next())?;
        }

        return Layout{
            kind: kind,
            name: name,
            module: ids.optionalIdFromWord(ModuleId, _.data.items[MODULE]),
            position: _.position(),
            base: _.base(),
            constructor: constructor,
            fields: move fields,
            static_fields: move static_fields,
            supertypes: move supertypes,
            computed_key_count: computed_key_count,
            flags: flags,
            declared_order: move declared_order,
            place: place,
        };
    }
}

const TEST_IDS: [8]u32 = [
    0,
    1,
    0x7F,
    0x80,
    0xFFFF,
    0x1_0000,
    0x00FF_FFFF,
    std.math.maxInt(u32) - 1,
];

pub fn buildFieldsInAllForms(allocator: std.mem.Allocator): (std.array_list.Managed(Field))! {
    let fields = std.array_list.Managed(Field).init(allocator);
    errdefer fields.deinit();
    const limit: u32 = @as(u32, 1) << @intCast(FORM_AT);
    let parts: u32 = 0;
    while (parts < limit) : (parts += 1) {
        const p: usize = @as(usize, parts);
        const key: PropertyKeyId? = if (parts % 5 != 0) PropertyKeyId.fromWord(TEST_IDS[(p + 0) % TEST_IDS.len]) else null;
        const computed_key: u32? = if ((parts & HAS_COMPUTED_KEY) != 0) TEST_IDS[(p + 1) % TEST_IDS.len] else null;
        const declared = if ((parts & SAYS_TYPE) != 0) DeclaredType{
            ty: TypeId.fromWord(TEST_IDS[(p + 2) % TEST_IDS.len]),
            site: if ((parts & HAS_SITE) != 0) TypeSiteId.fromWord(TEST_IDS[(p + 3) % TEST_IDS.len]) else null,
            flags: PositionFlags{ bits: parts & PositionFlags.ALL.bits },
        } else DeclaredType.unsaid();
        const origin_layout: LayoutId? = if ((parts & HAS_ORIGIN_LAYOUT) != 0) LayoutId.fromWord(TEST_IDS[(p + 4) % TEST_IDS.len]) else null;
        const origin_field: u32? = if ((parts & HAS_ORIGIN_FIELD) != 0) TEST_IDS[(p + 5) % TEST_IDS.len] else null;
        const variable_name: StringId? = if ((parts & HAS_VARIABLE_NAME) != 0) StringId.fromWord(TEST_IDS[(p + 6) % TEST_IDS.len]) else null;
        fields.append(Field{
            key: key,
            computed_key: computed_key,
            declared: declared,
            flags: FieldFlags{ bits: (parts *% 37) & FieldFlags.ALL.bits },
            form: FieldForm{ bits: parts & FieldForm.ALL.bits },
            origin_layout: origin_layout,
            origin_field: origin_field,
            variable_name: variable_name,
        })?;
    }
    return move fields;
}

pub fn runPackedLayoutSelfTests(allocator: std.mem.Allocator)! {
    let fields = buildFieldsInAllForms(allocator)?;
    defer fields.deinit();
    std.debug.assert(fields.items.len == (@as(usize, 1) << @intCast(FORM_AT)));
    let scratch = PackScratch.init(allocator);
    defer scratch.~init();
    std.debug.assert(bitWidth(0) == 0);
    std.debug.assert(bitWidth(0xF) == 4);
}
