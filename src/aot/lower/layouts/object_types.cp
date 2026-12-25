// Source: bun-v1.5.0 src/aot/lower/layouts/object_types.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";
import own_fields_mod from "./own_fields.cp";
pub const BuiltinId = builtins_id.BuiltinId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const DeclaredRecord = ir_generated.DeclaredRecord;
pub const Field = ir_generated.Field;
pub const FieldFlags = ir_generated.FieldFlags;
pub const Layout = ir_generated.Layout;
pub const LayoutKind = ir_generated.LayoutKind;
pub const LimitId = ir_generated.LimitId;
pub const NameClass = ir_generated.NameClass;
pub const PositionFlags = ir_generated.PositionFlags;
pub const PropertyKeyKind = ir_generated.PropertyKeyKind;
pub const WellKnownSymbol = ir_generated.WellKnownSymbol;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const TypeId = ir_ids.TypeId;
pub const LayoutKey = ir_keys.LayoutKey;
pub const ObjectOrigin = ir_keys.ObjectOrigin;
pub const TypeIdentity = ir_keys.TypeIdentity;
pub const TypeTable = ir_types.TypeTable;
pub const OwnFields = own_fields_mod.OwnFields;
pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const KIND_OF_TEXT: u8 = 0;
pub const KIND_OF_CREATED_SYMBOL: u8 = 4;
pub const FEW_LISTED_TYPES: usize = 8;
pub const FEWEST_FIELDS_OF_TABLE: usize = 8;
/// Kind of member listed on an object type or object literal.
pub enum ObjectMemberKind: u8 {
    Field = 0,
    Method = 1,
    Getter = 2,
    Setter = 3,
}
/// Name representation of a listed member from the type checker.
pub union(enum) MemberName {
    String: Atom,
    Symbol: u32,
    Private: u32,
    fn atom(): Atom {
        switch (_) { .String a => return a, else => unreachable }
    }
}
/// A single member listed by the checker on an object type.
pub struct ListedMember { name: MemberName, kind: ObjectMemberKind, is_optional: bool, property_index: u32 }
/// A key + member kind pair used for untyped layouts and literal member collection.
pub struct MemberEntry { key: PropertyKeyId, kind: ObjectMemberKind }
/// Managed list of `MemberEntry` with deterministic RAII cleanup.
pub struct MemberList {
    items: std.array_list.Managed(MemberEntry),
    static fn init(allocator: std.mem.Allocator): MemberList {
        return MemberList{ items: std.array_list.Managed(MemberEntry).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn push(*_, key: PropertyKeyId, kind: ObjectMemberKind)! {
        _.items.append(MemberEntry{ key: key, kind: kind })?;
    }
    fn containsKey(key: PropertyKeyId): bool {
        for (entry of _.items.items) { if (entry.key == key) return true; }
        return false;
    }
    fn len(): usize { return _.items.items.len; }
    fn isEmpty(): bool { return _.items.items.len == 0; }
}
/// Byte buffer describing a property key for lexicographic ordering and hashing.
pub struct KeyDescription {
    bytes: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator): KeyDescription {
        return KeyDescription{ bytes: std.array_list.Managed(u8).init(allocator) };
    }
    ~init() { _.bytes.deinit(); }
    fn push(*_, b: u8)! { _.bytes.append(b)?; }
    fn appendSlice(*_, data: []const u8)! { _.bytes.appendSlice(data)?; }
    fn asSlice(): []const u8 { return _.bytes.items; }
}
/// Split result for a created symbol description: prefix bytes and home file id.
pub struct SplitHome { rest: []const u8, home: FileId }
/// What `describe_key()` says of a created symbol: the rest, and the file that creates it.
pub fn splitHome(key: []const u8): SplitHome? {
    if (key.len < 5) return null;
    if (key[0] != KIND_OF_CREATED_SYMBOL) return null;
    const split_at = key.len - 4;
    const rest = key[0..split_at];
    const home_val = readBeU32(key[split_at..key.len]);
    return SplitHome{ rest: rest, home: home_val };
}
fn readBeU32(bytes: []const u8): u32 {
    return std.mem.readInt(u32, bytes[0..4], .big);
}
fn readBeU64(bytes: []const u8): u64 {
    return std.mem.readInt(u64, bytes[0..8], .big);
}
fn writeBeU32(val: u32): [4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    std.mem.writeInt(u32, &out, val, .big);
    return out;
}
fn writeLeU32(val: u32): [4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    std.mem.writeInt(u32, &out, val, .little);
    return out;
}
fn writeLeU64(val: u64): [8]u8 {
    let out: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    std.mem.writeInt(u64, &out, val, .little);
    return out;
}
/// Pair of described key slice and its member kind for identity hashing.
pub struct DescribedKeyEntry { bytes: []const u8, kind: ObjectMemberKind }
/// `mark`: what else tells the layout apart. It is no key.
///
/// Layouts are numbered in the order of their identities, the first word first, and the number of a
/// file moves with the files that are merely listed. So the first word says nothing of the files
/// that create the symbols among the keys, and the file of the first of them breaks ties.
pub fn identityOfKeys(
    allocator: std.mem.Allocator,
    keys: []const DescribedKeyEntry,
    mark: ([]const u8)?,
): TypeIdentity! {
    let whole_input = std.array_list.Managed(DescribedKeyEntry).init(allocator);
    defer whole_input.deinit();
    whole_input.ensureTotalCapacity(keys.len + 1)?;
    for (entry of keys) { whole_input.append(entry)?; }
    if (m := mark) {
        whole_input.append(DescribedKeyEntry{ bytes: m, kind: .Field })?;
    }
    const whole = hashUntypedMembers(whole_input.items);
    let first_home: FileId? = null;
    for (entry of keys) {
        if (split := splitHome(entry.bytes)) { first_home = split.home; break; }
    }
    if (first_home == null) return whole;
    const home = first_home.?;
    let text_input = std.array_list.Managed(DescribedKeyEntry).init(allocator);
    defer text_input.deinit();
    text_input.ensureTotalCapacity(keys.len + 1)?;
    for (entry of keys) {
        let stripped = entry.bytes;
        if (split := splitHome(entry.bytes)) { stripped = split.rest; }
        text_input.append(DescribedKeyEntry{ bytes: stripped, kind: entry.kind })?;
    }
    if (m := mark) {
        text_input.append(DescribedKeyEntry{ bytes: m, kind: .Field })?;
    }
    const stripped_id = hashUntypedMembers(text_input.items);
    const combined = TypeIdentity{ words: [stripped_id.words[0], whole.words[1]] };
    return mixIdentityWithFile(combined, home);
}
fn hashUntypedMembers(entries: []const DescribedKeyEntry): TypeIdentity {
    let h0: u64 = ((0xCBF29CE4 as u64) << 32) | (0x84222325 as u64);
    let h1: u64 = ((0x84222325 as u64) << 32) | (0xCBF29CE4 as u64);
    const prime0: u64 = ((0x00000100 as u64) << 32) | (0x000001B3 as u64);
    const prime1: u64 = ((0x00000100 as u64) << 32) | (0x000001D7 as u64);
    for (entry of entries) {
        const k: u64 = @intFromEnum(entry.kind);
        h0 = (h0 ^ k) *% prime0;
        h1 = (h1 ^ (k +% 0x5A)) *% prime1;
        for (b of entry.bytes) {
            const bv: u64 = b;
            h0 = (h0 ^ bv) *% prime0;
            h1 = (h1 ^ bv) *% prime1;
        }
        h0 = (h0 ^ 0xFF) *% prime0;
        h1 = (h1 ^ 0xEE) *% prime1;
    }
    return TypeIdentity{ words: [h0, h1] };
}
fn mixIdentityWithFile(identity: TypeIdentity, home: FileId): TypeIdentity {
    const prime: u64 = ((0x00000100 as u64) << 32) | (0x000001B3 as u64);
    const hv: u64 = home;
    const second = (identity.words[1] ^ hv) *% prime;
    return TypeIdentity{ words: [identity.words[0], second] };
}
/// True when an object literal writes at least one property and every property is a method or function initializer.
pub fn literalWritesFunctionsAlone(hir: auto, literal: ExprId): bool {
    switch (hir.exprAt(literal).kind) {
        .Object properties => {
            if (properties.len == 0) return false;
            let idx: u32 = 0;
            while (idx < properties.len) : (idx += 1) {
                const prop_id = properties.at(idx);
                const prop = hir.propAt(prop_id);
                switch (prop.kind) {
                    .Method => {},
                    .Init => {
                        switch (hir.exprAt(prop.value).kind) {
                            .Fn => {},
                            else => return false,
                        }
                    },
                    else => return false,
                }
            }
            return true;
        },
        else => return false,
    }
}
/// Pair of resolved field name and its listed member metadata.
pub struct SortedMember { name: FieldName, member: ListedMember }
/// Unique key identifying an object type definition on a layout.
pub union(enum) ObjectTypeKey {
    Type: ObjectTypeKeyType,
    Names: ObjectTypeKeyNames,
    Literals: ObjectTypeKeyLiterals,
    fn eql(other: ObjectTypeKey): bool {
        switch (_) {
            .Type a => {
                switch (other) {
                    .Type b => {
                        return a.is_checked == b.is_checked
                            && a.identity.words[0] == b.identity.words[0]
                            && a.identity.words[1] == b.identity.words[1]
                            && a.origin.eql(b.origin);
                    },
                    else => return false,
                }
            },
            .Names a => {
                switch (other) {
                    .Names b => {
                        return a.has_place == b.has_place
                            && a.flags.words[0] == b.flags.words[0]
                            && a.flags.words[1] == b.flags.words[1];
                    },
                    else => return false,
                }
            },
            .Literals a => {
                switch (other) { .Literals b => return a.file == b.file, else => return false }
            },
        }
    }
}

pub struct ObjectTypeKeyType { origin: ObjectOrigin, identity: TypeIdentity, is_checked: bool }

pub struct ObjectTypeKeyNames { flags: TypeIdentity, has_place: bool }

pub struct ObjectTypeKeyLiterals { file: FileId }
/// Pair of `(TypeIdentity, ObjectTypeKey)` used to check whether an earlier file already emitted a type.
pub struct SaidKey { instantiation: TypeIdentity, key: ObjectTypeKey }
/// Computed fields and declared source order for a single checker type.
pub struct FieldsOfType {
    fields: std.array_list.Managed(Field),
    declared_order: std.array_list.Managed(u32),
    is_kept: bool,
    static fn init(allocator: std.mem.Allocator): FieldsOfType {
        return FieldsOfType{
            fields: std.array_list.Managed(Field).init(allocator),
            declared_order: std.array_list.Managed(u32).init(allocator),
            is_kept: true,
        };
    }
    ~init() { _.fields.deinit(); _.declared_order.deinit(); }
}
/// What names in the order of a list say of a layout, whichever type lists them.
pub struct OrderOfNames {
    /// The places of the fields in the list, in the order of the layout.
    places: std.array_list.Managed(u32),
    identity: TypeIdentity,
    static fn init(allocator: std.mem.Allocator, identity: TypeIdentity): OrderOfNames {
        return OrderOfNames{ places: std.array_list.Managed(u32).init(allocator), identity: identity };
    }
    ~init() { _.places.deinit(); }
}
/// Pair of `(Atom, ObjectMemberKind)` representing an entry in a list of names.
pub struct NameAndKind {
    atom: Atom,
    kind: ObjectMemberKind,
    fn eql(other: NameAndKind): bool { return _.atom == other.atom && _.kind == other.kind; }
}
/// Entry stored in `KnownOrders.of_types`.
pub struct CachedTypeOrder {
    ty: CheckerTypeId,
    address: usize,
    sorted: std.array_list.Managed(SortedMember),
    static fn init(allocator: std.mem.Allocator, ty: CheckerTypeId, address: usize): CachedTypeOrder {
        return CachedTypeOrder{ ty: ty, address: address, sorted: std.array_list.Managed(SortedMember).init(allocator) };
    }
    ~init() { _.sorted.deinit(); }
}
/// Entry stored in `KnownOrders.of_names`.
pub struct CachedNameOrder {
    names: std.array_list.Managed(NameAndKind),
    order: OrderOfNames,
    static fn init(allocator: std.mem.Allocator, identity: TypeIdentity): CachedNameOrder {
        return CachedNameOrder{
            names: std.array_list.Managed(NameAndKind).init(allocator),
            order: OrderOfNames.init(allocator, identity),
        };
    }
    ~init() { _.names.deinit(); _.order.~init(); }
    fn matches(target: []const NameAndKind): bool {
        if (_.names.items.len != target.len) return false;
        let i: usize = 0;
        while (i < target.len) : (i += 1) { if (!_.names.items[i].eql(target[i])) return false; }
        return true;
    }
}
/// Cross-file cache of sorted member orders by checker type and by name list.
pub struct KnownOrders {
    allocator: std.mem.Allocator,
    of_types: std.array_list.Managed(CachedTypeOrder),
    /// No name of these is one that a task has yet to publish.
    of_names: std.array_list.Managed(CachedNameOrder),
    static fn init(allocator: std.mem.Allocator): KnownOrders {
        return KnownOrders{
            allocator: allocator,
            of_types: std.array_list.Managed(CachedTypeOrder).init(allocator),
            of_names: std.array_list.Managed(CachedNameOrder).init(allocator),
        };
    }
    ~init() {
        for (*entry of _.of_types.items) { entry.~init(); }
        _.of_types.deinit();
        for (*entry of _.of_names.items) { entry.~init(); }
        _.of_names.deinit();
    }
    /// Hand on `of_names` to the next lowering task while discarding per-file `of_types`.
    fn handOn(move _): KnownOrders {
        for (*entry of _.of_types.items) { entry.~init(); }
        _.of_types.deinit();
        const fresh_types = std.array_list.Managed(CachedTypeOrder).init(_.allocator);
        return KnownOrders{ allocator: _.allocator, of_types: fresh_types, of_names: _.of_names };
    }
    fn find(ty: CheckerTypeId, members: []const ListedMember): ([]const SortedMember)? {
        const address: usize = unsafe { @intFromPtr(members.ptr) };
        for (entry of _.of_types.items) {
            if (entry.ty == ty) { if (entry.address == address) return entry.sorted.items; return null; }
        }
        return null;
    }
    fn keep(*_, ty: CheckerTypeId, members: []const ListedMember, sorted: []const SortedMember)! {
        const address: usize = unsafe { @intFromPtr(members.ptr) };
        for (*entry of _.of_types.items) {
            if (entry.ty == ty) {
                entry.address = address;
                entry.sorted.clearRetainingCapacity();
                entry.sorted.appendSlice(sorted)?;
                return;
            }
        }
        let item = CachedTypeOrder.init(_.allocator, ty, address);
        errdefer item.~init();
        item.sorted.appendSlice(sorted)?;
        _.of_types.append(move item)?;
    }
    fn findByNames(names: []const NameAndKind): usize? {
        let idx: usize = 0;
        while (idx < _.of_names.items.len) : (idx += 1) { if (_.of_names.items[idx].matches(names)) return idx; }
        return null;
    }
    fn insertByNames(*_, names: []const NameAndKind, identity: TypeIdentity, places: []const u32): usize! {
        let entry = CachedNameOrder.init(_.allocator, identity);
        errdefer entry.~init();
        entry.names.appendSlice(names)?;
        entry.order.places.appendSlice(places)?;
        const idx = _.of_names.items.len;
        _.of_names.append(move entry)?;
        return idx;
    }
}
/// Resolved name of a field: either a program atom or an interned property key.
pub union(enum) FieldName {
    Text: Atom,
    Key: PropertyKeyId,
    fn eql(other: FieldName): bool {
        switch (_) {
            .Text a => {
                switch (other) { .Text b => return a == b, else => return false }
            },
            .Key a => {
                switch (other) { .Key b => return a == b, else => return false }
            },
        }
    }
}
/// Ordering result matching Rust `core::cmp::Ordering`.
pub enum CmpOrder: i8 {
    Less = -1,
    Equal = 0,
    Greater = 1,
}
fn compareBytes(a: []const u8, b: []const u8): CmpOrder {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return .Less;
        if (a[i] > b[i]) return .Greater;
    }
    if (a.len < b.len) return .Less;
    if (a.len > b.len) return .Greater;
    return .Equal;
}
fn compareU8(a: u8, b: u8): CmpOrder {
    if (a < b) return .Less;
    if (a > b) return .Greater;
    return .Equal;
}
fn compareU32(a: u32, b: u32): CmpOrder {
    if (a < b) return .Less;
    if (a > b) return .Greater;
    return .Equal;
}
fn compareU64(a: u64, b: u64): CmpOrder {
    if (a < b) return .Less;
    if (a > b) return .Greater;
    return .Equal;
}
/// Descriptor for a single field name inside `DescribedNames`.
pub struct DescribedName {
    first_bytes: u64,
    start: u32,
    end: u32,
    field: u32,
    fn description(text: []const u8): []const u8 {
        const s: usize = @intCast(_.start);
        const e: usize = @intCast(_.end);
        return text[s..e];
    }
    fn isDescribed(): bool { return _.start < _.end; }
    fn isDescribedLike(other: DescribedName, text: []const u8): bool {
        if (_.first_bytes != other.first_bytes) return false;
        return compareBytes(_.description(text), other.description(text)) == .Equal;
    }
    fn compare(other: DescribedName, text: []const u8): CmpOrder {
        const first_cmp = compareU64(_.first_bytes, other.first_bytes);
        if (first_cmp != .Equal) return first_cmp;
        const desc_cmp = compareBytes(_.description(text), other.description(text));
        if (desc_cmp != .Equal) return desc_cmp;
        return compareU32(_.field, other.field);
    }
}
/// The member whose types are being mapped, and the type that lists it.
pub struct HolderInProgress {
    ty: CheckerTypeId,
    member: ListedMember,
    /// Whether the member's types hang on the type arguments of `ty`, once an object type among them asks.
    hangs_on_arguments: bool? = null,
    static fn create(ty: CheckerTypeId, member: ListedMember): HolderInProgress {
        return HolderInProgress{ ty: ty, member: member, hangs_on_arguments: null };
    }
}
/// Reusable scratch buffer for describing, sorting, and deduplicating listed field names.
pub struct DescribedNames {
    allocator: std.mem.Allocator,
    ty: CheckerTypeId? = null,
    text: std.array_list.Managed(u8),
    names: std.array_list.Managed(DescribedName),
    fields: std.array_list.Managed(SortedMember),
    /// The places of `fields` in the list that they come from.
    places: std.array_list.Managed(u32),
    static fn init(allocator: std.mem.Allocator): DescribedNames {
        return DescribedNames{
            allocator: allocator,
            ty: null,
            text: std.array_list.Managed(u8).init(allocator),
            names: std.array_list.Managed(DescribedName).init(allocator),
            fields: std.array_list.Managed(SortedMember).init(allocator),
            places: std.array_list.Managed(u32).init(allocator),
        };
    }
    ~init() {
        _.text.deinit();
        _.names.deinit();
        _.fields.deinit();
        _.places.deinit();
    }
    fn clear(*_) {
        _.ty = null;
        _.text.clearRetainingCapacity();
        _.names.clearRetainingCapacity();
        _.fields.clearRetainingCapacity();
        _.places.clearRetainingCapacity();
    }
    fn addText(*_, slice: []const u8)! {
        const start = _.text.items.len;
        _.text.append(KIND_OF_TEXT)?;
        _.text.appendSlice(slice)?;
        _.endName(start)?;
    }
    fn add(*_, description: ([]const u8)?)! {
        const start = _.text.items.len;
        if (desc := description) _.text.appendSlice(desc)?;
        _.endName(start)?;
    }
    fn endName(*_, start: usize)! {
        _.names.append(DescribedName{
            first_bytes: 0,
            start: @intCast(start),
            end: @intCast(_.text.items.len),
            field: @intCast(_.names.items.len),
        })?;
    }
    fn sort(*_)! {
        const pad: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        _.text.appendSlice(pad[0..8])?;
        const text = _.text.items;
        for (*name of _.names.items) {
            const start: usize = @intCast(name.start);
            let first_bytes: u64 = 0;
            if (start + 8 <= text.len) first_bytes = readBeU64(text[start..start + 8]);
            const length = name.end - name.start;
            if (length < 8) {
                const shift: u6 = @intCast(8 * length);
                const max_u64: u64 = std.math.maxInt(u64);
                const mask: u64 = ~(max_u64 >> shift);
                name.first_bytes = first_bytes & mask;
            } else {
                name.first_bytes = first_bytes;
            }
        }
        sortDescribedNames(_.names.items, text);
    }
    fn dropRepeatedNames(*_)! {
        const text = _.text.items;
        const names = _.names.items;
        let has_repeated_name = false;
        let index: usize = 1;
        while (index < names.len) : (index += 1) {
            if (names[index - 1].isDescribedLike(names[index], text)) { has_repeated_name = true; }
        }
        if (!has_repeated_name) return;
        let kept = std.array_list.Managed(DescribedName).init(_.allocator);
        errdefer kept.deinit();
        kept.ensureTotalCapacity(names.len)?;
        let start_of_run: usize = 0;
        for (name of names) {
            if (kept.items.len > 0) {
                const last = kept.items[kept.items.len - 1];
                if (!last.isDescribedLike(name, text)) { start_of_run = kept.items.len; }
            }
            const field_idx: usize = @intCast(name.field);
            const field_name = _.fields.items[field_idx].name;
            let already_seen = false;
            let r: usize = start_of_run;
            while (r < kept.items.len) : (r += 1) {
                const earlier_idx: usize = @intCast(kept.items[r].field);
                if (_.fields.items[earlier_idx].name.eql(field_name)) { already_seen = true; break; }
            }
            if (!already_seen) kept.append(name)?;
        }
        _.names.deinit();
        _.names = kept;
    }
}
fn sortDescribedNames(items: []DescribedName, text: []const u8) {
    if (items.len <= 1) return;
    let gap: usize = items.len / 2;
    while (gap > 0) : (gap /= 2) {
        let i: usize = gap;
        while (i < items.len) : (i += 1) {
            const temp = items[i];
            let j: usize = i;
            while (j >= gap && items[j - gap].compare(temp, text) == .Greater) : (j -= gap) {
                items[j] = items[j - gap];
            }
            items[j] = temp;
        }
    }
}
/// Pair of `(CheckerTypeId, ListedMember)` stored on a `ListedField`.
pub struct TypeAndMember { ty: CheckerTypeId, member: ListedMember }
/// Cached united declaration and count of processed members for a `ListedField`.
pub struct DeclaredCache { declared: DeclaredType? = null, count: usize = 0 }
/// Per-field metadata accumulated across all source types sharing an object type layout.
pub struct ListedField {
    name: FieldName,
    flags: FieldFlags,
    members: std.array_list.Managed(TypeAndMember),
    said: std.array_list.Managed(DeclaredType?),
    declared: DeclaredCache,
    static fn init(allocator: std.mem.Allocator, name: FieldName, flags: FieldFlags): ListedField {
        return ListedField{
            name: name,
            flags: flags,
            members: std.array_list.Managed(TypeAndMember).init(allocator),
            said: std.array_list.Managed(DeclaredType?).init(allocator),
            declared: DeclaredCache{},
        };
    }
    ~init() { _.members.deinit(); _.said.deinit(); }
}
/// Cached mapping from `CheckerTypeId` to its index in `ListedField.members`.
pub struct TypePlaceEntry { ty: CheckerTypeId, place: u32 }
/// All listed fields for an object type layout, with lazy position resolution and key caching.
pub struct ListedFields {
    allocator: std.mem.Allocator,
    fields: std.array_list.Managed(ListedField),
    is_known: bool,
    places_of_types: std.array_list.Managed(TypePlaceEntry),
    types_of_literals: std.array_list.Managed(bool),
    number_looked_at: usize,
    keys: std.array_list.Managed(PropertyKeyId),
    static fn init(allocator: std.mem.Allocator): ListedFields {
        return ListedFields{
            allocator: allocator,
            fields: std.array_list.Managed(ListedField).init(allocator),
            is_known: false,
            places_of_types: std.array_list.Managed(TypePlaceEntry).init(allocator),
            types_of_literals: std.array_list.Managed(bool).init(allocator),
            number_looked_at: 0,
            keys: std.array_list.Managed(PropertyKeyId).init(allocator),
        };
    }
    ~init() {
        for (*field of _.fields.items) { field.~init(); }
        _.fields.deinit();
        _.places_of_types.deinit();
        _.types_of_literals.deinit();
        _.keys.deinit();
    }
    fn find(allocator: std.mem.Allocator, file: auto, key: PropertyKeyId): u32?! {
        const desc_opt = describeKey(allocator, file, key)?;
        if (desc_val := desc_opt) {
            let desc = move desc_val;
            defer desc.~init();
            let lo: usize = 0;
            let hi: usize = _.fields.items.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const ord = compareName(allocator, file, _.fields.items[mid].name, desc.asSlice())?;
                switch (ord) {
                    .Less => lo = mid + 1,
                    .Greater => hi = mid,
                    .Equal => return @intCast(mid),
                }
            }
            return null;
        }
        let idx: usize = 0;
        while (idx < _.fields.items.len) : (idx += 1) {
            if (_.fields.items[idx].name.eql(FieldName{ Key: key })) { return @intCast(idx); }
        }
        return null;
    }
    fn keysSlice(): []const PropertyKeyId { return _.keys.items; }
    fn requiresMethod(): bool {
        for (field of _.fields.items) {
            const flags = field.flags;
            if (flags.contains(FieldFlags.IS_REQUIRED) && flags.contains(FieldFlags.IS_METHOD)) { return true; }
        }
        return false;
    }
    fn countTypes(): usize { if (_.fields.items.len == 0) return 0; return _.fields.items[0].members.items.len; }
    fn collectTypesSaid(allocator: std.mem.Allocator, first: usize): std.array_list.Managed(TypeId)! {
        let out = std.array_list.Managed(TypeId).init(allocator);
        errdefer out.deinit();
        for (field of _.fields.items) {
            let last: TypeId? = null;
            let idx: usize = first;
            while (idx < field.said.items.len) : (idx += 1) {
                if (said := field.said.items[idx]) {
                    let is_same = false;
                    if (prev := last) is_same = prev.eql(said.ty);
                    last = said.ty;
                    if (!is_same) out.append(said.ty)?;
                }
            }
        }
        return out;
    }
    fn findPlaceOfType(*_, ty: CheckerTypeId): usize?! {
        if (_.fields.items.len == 0) return null;
        const members = _.fields.items[0].members.items;
        if (members.len <= FEW_LISTED_TYPES) {
            let i: usize = 0;
            while (i < members.len) : (i += 1) { if (members[i].ty == ty) return i; }
            return null;
        }
        let place: usize = _.places_of_types.items.len;
        while (place < members.len) : (place += 1) {
            _.places_of_types.append(TypePlaceEntry{ ty: members[place].ty, place: @intCast(place) })?;
        }
        for (entry of _.places_of_types.items) { if (entry.ty == ty) return @intCast(entry.place); }
        return null;
    }
    fn addType(*_, ty: CheckerTypeId, members: []const SortedMember)! {
        std.debug.assert(_.fields.items.len == members.len);
        let idx: usize = 0;
        while (idx < _.fields.items.len) : (idx += 1) {
            const field = &_.fields.items[idx];
            const entry = members[idx];
            std.debug.assert(field.name.eql(entry.name));
            if (entry.member.is_optional) field.flags = field.flags.without(FieldFlags.IS_REQUIRED);
            field.members.append(TypeAndMember{ ty: ty, member: entry.member })?;
        }
    }
}
/// Entry used while sorting and deduplicating members of an untyped object literal layout.
pub struct UntypedMember {
    description: KeyDescription,
    key: PropertyKeyId,
    kind: ObjectMemberKind,
    source_index: usize,
    ~init() { _.description.~init(); }
}
/// True when a classified property name can be represented as an object field rather than an index or `__proto__`.
pub fn isFieldNameClass(name_class: NameClass): bool {
    switch (name_class) { .Index, .CanonicalNumericString, .Proto => return false, else => return true }
}
/// Compute `FieldFlags` from a `ListedMember`.
pub fn listedMemberFlags(member: ListedMember): FieldFlags { return memberFlags(member.kind, member.is_optional); }
/// Compute `FieldFlags` from a member kind and optionality.
pub fn memberFlags(kind: ObjectMemberKind, is_optional: bool): FieldFlags {
    let raw: u32 = 0;
    if (!is_optional) raw |= FieldFlags.IS_REQUIRED.raw;
    if (kind == .Method) raw |= FieldFlags.IS_METHOD.raw;
    return FieldFlags.fromWire(raw) ?? FieldFlags.empty();
}
/// True when `key` can be lowered as a layout field in `file`.
pub fn canBeField(file: auto, key: PropertyKeyId): bool {
    const prop_key = file.fragment.property_keys.get(key);
    switch (prop_key.kind) {
        .Text => {
            if (text := prop_key.text) return isFieldNameClass(file.fragment.strings.name_class(text));
            return false;
        },
        else => return true,
    }
}
/// Hash the distinct `FieldFlags` values present across a set of listed fields.
pub fn describeFlags(allocator: std.mem.Allocator, flags_list: []const FieldFlags): TypeIdentity! {
    let distinct = std.array_list.Managed([4]u8).init(allocator);
    defer distinct.deinit();
    for (flags of flags_list) {
        const bytes = writeLeU32(flags.raw);
        let found = false;
        for (existing of distinct.items) {
            if (existing[0] == bytes[0] && existing[1] == bytes[1] && existing[2] == bytes[2] && existing[3] == bytes[3]) {
                found = true;
                break;
            }
        }
        if (!found) distinct.append(bytes)?;
    }
    let entries = std.array_list.Managed(DescribedKeyEntry).init(allocator);
    defer entries.deinit();
    entries.ensureTotalCapacity(distinct.items.len)?;
    let idx: usize = 0;
    while (idx < distinct.items.len) : (idx += 1) {
        entries.append(DescribedKeyEntry{ bytes: distinct.items[idx][0..4], kind: .Field })?;
    }
    return hashUntypedMembers(entries.items);
}
/// Result of `describeNames`: the layout identity and whether there were no described fields.
pub struct DescribedNamesSummary { identity: TypeIdentity, is_empty: bool }
/// Declaration site `(home, position)` in a source file.
pub struct DeclarationSite { home: FileId, position: u32 }
/// Result of `findDefinitionBy`: `(object, property_name, writes_accessor)`.
pub struct PropertyDefinitionSite { object: ExprId, name: Atom, writes_accessor: bool }
/// Pair of `(Atom, SymbolId)` returned for namespace spread properties.
pub struct NamespaceSpreadName { name: Atom, symbol: SymbolId }
/// Pair of `(SymbolId, ExprId)` mapping a loop variable to the object literal it writes into.
pub struct LoopStoreTarget { key: SymbolId, literal: ExprId }
/// Pair of `(SymbolId, ExprId)` mapping a loop variable to the array expression it iterates over.
pub struct IteratedListEntry { symbol: SymbolId, list: ExprId }
/// Pair of `(ExprId, Atom)` tracking non-accessor property definitions on a literal.
pub struct DefinedOtherwiseKey { literal: ExprId, name: Atom }
/// Per-literal list of added property names discovered from `Object.defineProperty` or loops.
pub struct LiteralAddedNames {
    literal: ExprId,
    names: std.array_list.Managed(Atom),
    static fn init(allocator: std.mem.Allocator, literal: ExprId): LiteralAddedNames {
        return LiteralAddedNames{ literal: literal, names: std.array_list.Managed(Atom).init(allocator) };
    }
    ~init() { _.names.deinit(); }
    fn contains(atom: Atom): bool {
        for (a of _.names.items) { if (a == atom) return true; }
        return false;
    }
    fn pushUnique(*_, atom: Atom)! {
        if (!_.contains(atom)) { _.names.append(atom)?; }
    }
}
/// Map from object literal `ExprId` to added `Atom` names.
pub struct LiteralNamesMap {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(LiteralAddedNames),
    static fn init(allocator: std.mem.Allocator): LiteralNamesMap {
        return LiteralNamesMap{
            allocator: allocator,
            entries: std.array_list.Managed(LiteralAddedNames).init(allocator),
        };
    }
    ~init() {
        for (*entry of _.entries.items) { entry.~init(); }
        _.entries.deinit();
    }
    fn getNames(literal: ExprId): ([]const Atom)? {
        for (entry of _.entries.items) { if (entry.literal == literal) return entry.names.items; }
        return null;
    }
    fn addName(*_, literal: ExprId, atom: Atom)! {
        for (*entry of _.entries.items) {
            if (entry.literal == literal) { entry.pushUnique(atom)?; return; }
        }
        let item = LiteralAddedNames.init(_.allocator, literal);
        errdefer item.~init();
        item.pushUnique(atom)?;
        _.entries.append(move item)?;
    }
    fn removeWhere(*_, excluded: []const DefinedOtherwiseKey) {
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.entries.items.len) : (read_idx += 1) {
            const entry = &_.entries.items[read_idx];
            let nw: usize = 0;
            let nr: usize = 0;
            while (nr < entry.names.items.len) : (nr += 1) {
                const atom = entry.names.items[nr];
                let is_excluded = false;
                for (ex of excluded) {
                    if (ex.literal == entry.literal && ex.name == atom) { is_excluded = true; break; }
                }
                if (!is_excluded) { entry.names.items[nw] = atom; nw += 1; }
            }
            entry.names.items.len = nw;
            if (entry.names.items.len > 0) {
                if (write_idx != read_idx) _.entries.items[write_idx] = _.entries.items[read_idx];
                write_idx += 1;
            } else {
                entry.~init();
            }
        }
        _.entries.items.len = write_idx;
    }
}
/// Describe the sorted member names of `ty` and return its layout identity and emptiness flag.
pub fn describeNames(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, members: []const ListedMember): DescribedNamesSummary! {
    const has_other_optional = file.queries.has_other_optional_members_than_mapped_type(ty);
    if (!has_other_optional) {
        const order_idx = findOrderOfNames(allocator, file, members)?;
        if (idx := order_idx) {
            const cached = &file.task.orders.of_names.items[idx];
            return DescribedNamesSummary{ identity: cached.order.identity, is_empty: cached.order.places.items.len == 0 };
        }
    }
    const fields = sortListedFields(allocator, file, ty, members)?;
    let described_matches = false;
    if (cur_ty := file.layouts.described_names.ty) described_matches = (cur_ty == ty);
    if (!described_matches) describeSortedNames(allocator, file, ty, fields)?;
    let bytes_of_flags = std.array_list.Managed(u8).init(allocator);
    defer bytes_of_flags.deinit();
    if (has_other_optional) {
        let flags_buf = std.array_list.Managed(FieldFlags).init(allocator);
        defer flags_buf.deinit();
        flags_buf.ensureTotalCapacity(fields.len)?;
        for (field of fields) { flags_buf.append(listedMemberFlags(field.member))?; }
        const flags_id = describeFlags(allocator, flags_buf.items)?;
        const w0 = writeLeU64(flags_id.words[0]);
        const w1 = writeLeU64(flags_id.words[1]);
        bytes_of_flags.appendSlice(w0[0..8])?;
        bytes_of_flags.appendSlice(w1[0..8])?;
    }
    const described = &file.layouts.described_names;
    let desc_entries = std.array_list.Managed(DescribedKeyEntry).init(allocator);
    defer desc_entries.deinit();
    const count = if (described.names.items.len < fields.len)
        described.names.items.len
    else
        fields.len;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const name_desc = described.names.items[i];
        if (name_desc.isDescribed()) {
            desc_entries.append(DescribedKeyEntry{ bytes: name_desc.description(described.text.items), kind: fields[i].member.kind })?;
        }
    }
    const is_empty = desc_entries.items.len == 0;
    let mark: ([]const u8)? = null;
    if (has_other_optional) mark = bytes_of_flags.items;
    const identity = identityOfKeys(allocator, desc_entries.items, mark)?;
    return DescribedNamesSummary{ identity: identity, is_empty: is_empty };
}
/// Populate `file.layouts.described_names` from already-sorted fields of `ty`.
pub fn describeSortedNames(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, fields: []const SortedMember)! {
    const described = &file.layouts.described_names;
    described.clear();
    for (entry of fields) {
        switch (entry.name) {
            .Text atom => { described.addText(file.queries.atom_bytes(atom))?; },
            .Key key => {
                const desc_opt = describeKey(allocator, file, key)?;
                if (desc_val := desc_opt) {
                    let desc = move desc_val;
                    defer desc.~init();
                    described.add(desc.asSlice())?;
                } else {
                    described.add(null)?;
                }
            },
        }
    }
    described.ty = ty;
}
/// Detect recursive generic object type growth along the current holder chain.
pub fn growsWithoutEnd(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId): bool! {
    const holder_opt = file.layouts.holder_in_progress;
    if (holder_opt == null) return false;
    const holder = holder_opt.?;
    if (holder.ty == ty) return false;
    let hangs = false;
    if (cached := holder.hangs_on_arguments) hangs = cached; else {
        hangs = file.queries.listed_member_hangs_on_type_arguments(holder.ty, holder.member);
    }
    file.layouts.holder_in_progress = HolderInProgress{ ty: holder.ty, member: holder.member, hangs_on_arguments: hangs };
    if (!hangs) return false;
    file.layouts.holders.put(ty, holder.ty)?;
    let path = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer path.deinit();
    path.append(ty)?;
    let last = ty;
    while (parent := file.layouts.holders.get(last)) {
        std.debug.assert(path.items.len <= file.layouts.holders.count());
        path.append(parent)?;
        last = parent;
    }
    std.mem.reverse(CheckerTypeId, path.items);
    return file.queries.grows_along(path.items);
}
/// Record the required field keys of a declared record parameter for a function.
pub fn noteDeclaredRecord(allocator: std.mem.Allocator, file: auto, function: FnId, parameter: u32, ty: CheckerTypeId)! {
    const is_written_by_declaration = switch (file.queries.object_origin(ty)) {
        .Symbol, .TypeLiteral, .MappedType => true,
        else => false,
    };
    if (!is_written_by_declaration || file.is_dictionary_type(ty)) { return; }
    const members_opt = file.queries.listed_members_opt(ty);
    if (members_opt == null) return;
    const members = members_opt.?;
    const fields = sortListedFields(allocator, file, ty, members)?;
    let names = std.array_list.Managed(PropertyKeyId).init(allocator);
    errdefer names.deinit();
    for (field of fields) { if (!field.member.is_optional) names.append(findKey(file, field.name))?; }
    if (names.items.len > 0) {
        const module = file.module_id();
        const declared = DeclaredRecord{ module: module, position: 0, parameter: parameter, names: names.items };
        file.declared_records_without_position.append(function, declared)?;
    } else {
        names.deinit();
    }
}
/// Memoized lookup/creation of the `LayoutId` for a checker object type.
pub fn objectTypeLayout(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId): LayoutId?! {
    const row: usize = @intCast(file.queries.row_of_type(ty));
    const visit = file.task.visit;
    if (cached := file.task.memo.find_object_layout(row, visit)) { return cached; }
    const layout = findObjectTypeLayout(allocator, file, ty)?;
    file.task.memo.keep_object_layout(row, visit, layout);
    return layout;
}
/// Resolve a `FieldName` into an interned `PropertyKeyId`.
pub fn findKey(file: auto, name: FieldName): PropertyKeyId {
    switch (name) {
        .Text atom => return file.atom_key(atom),
        .Key key => return key,
    }
}
/// Sort the listed members of `ty` into canonical key order, using per-file and cross-file caches.
pub fn sortListedFields(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, members: []const ListedMember): ([]const SortedMember)! {
    if (cached := file.layouts.sorted_members.get(ty)) { return cached; }
    let has_symbol = false;
    for (member of members) {
        switch (member.name) {
            .Symbol => {
                has_symbol = true;
                break;
            },
            else => {},
        }
    }
    const is_program = switch (file.source.dialect()) { .Program => true, else => false };
    const is_alike_in_every_file = is_program && !has_symbol;
    if (is_alike_in_every_file) {
        if (known := file.task.orders.find(ty, members)) {
            file.layouts.sorted_members.put(ty, known)?;
            return known;
        }
    }
    let sorted_buf = std.array_list.Managed(SortedMember).init(allocator);
    errdefer sorted_buf.deinit();
    const order_idx = findOrderOfNames(allocator, file, members)?;
    if (idx := order_idx) {
        const places = file.task.orders.of_names.items[idx].order.places.items;
        sorted_buf.ensureTotalCapacity(places.len)?;
        for (place of places) {
            const member = members[usize(place)];
            sorted_buf.append(SortedMember{
                name: FieldName{ Text: member.name.atom() },
                member: member,
            })?;
        }
    } else {
        describeInOrder(allocator, file, members)?;
        const described = &file.layouts.described_names;
        sorted_buf.ensureTotalCapacity(described.names.items.len)?;
        for (name_desc of described.names.items) {
            const field_idx: usize = @intCast(name_desc.field);
            sorted_buf.append(described.fields.items[field_idx])?;
        }
        described.ty = ty;
    }
    const slice = sorted_buf.toOwnedSlice()?;
    if (is_alike_in_every_file) file.task.orders.keep(ty, members, slice)?;
    file.layouts.sorted_members.put(ty, slice)?;
    return slice;
}
/// Look up or compute the shared `OrderOfNames` for a list of non-own string member names.
pub fn findOrderOfNames(allocator: std.mem.Allocator, file: auto, members: []const ListedMember): usize?! {
    const is_program = switch (file.source.dialect()) { .Program => true, else => false };
    if (!is_program) return null;
    let names = std.array_list.Managed(NameAndKind).init(allocator);
    defer names.deinit();
    names.ensureTotalCapacity(members.len)?;
    for (member of members) {
        switch (member.name) {
            .String atom => {
                if (file.queries.atom_is_own(atom)) return null;
                names.append(NameAndKind{ atom: atom, kind: member.kind })?;
            },
            .Symbol, .Private => return null,
        }
    }
    if (known_idx := file.task.orders.findByNames(names.items)) { return known_idx; }
    describeInOrder(allocator, file, members)?;
    const described = &file.layouts.described_names;
    let keys = std.array_list.Managed(DescribedKeyEntry).init(allocator);
    defer keys.deinit();
    keys.ensureTotalCapacity(described.names.items.len)?;
    let places = std.array_list.Managed(u32).init(allocator);
    defer places.deinit();
    places.ensureTotalCapacity(described.names.items.len)?;
    for (name_desc of described.names.items) {
        const field_idx: usize = @intCast(name_desc.field);
        const field = described.fields.items[field_idx];
        keys.append(DescribedKeyEntry{ bytes: name_desc.description(described.text.items), kind: field.member.kind })?;
        places.append(described.places.items[field_idx])?;
    }
    const identity = identityOfKeys(allocator, keys.items, null)?;
    return file.task.orders.insertByNames(names.items, identity, places.items)?;
}
/// Populate `file.layouts.described_names` with all valid field members, sorted, deduplicated, and truncated to limit.
pub fn describeInOrder(allocator: std.mem.Allocator, file: auto, members: []const ListedMember)! {
    const described = &file.layouts.described_names;
    described.clear();
    const is_program = switch (file.source.dialect()) { .Program => true, else => false };
    let place: u32 = 0;
    for (listed_member of members) {
        let resolved_name: FieldName? = null;
        switch (listed_member.name) {
            .String atom => {
                if (is_program) {
                    resolved_name = FieldName{ Text: atom };
                } else {
                    resolved_name = FieldName{ Key: file.name_key(atom) };
                }
            },
            .Symbol sym_name => {
                if (key := file.symbol_key_of_member(sym_name)) {
                    resolved_name = FieldName{ Key: key };
                }
            },
            .Private => {},
        }
        if (name := resolved_name) {
            let keep = true;
            switch (name) {
                .Text atom => {
                    const text = file.queries.atom_bytes(atom);
                    if (!isFieldNameClass(file.classify_name(text))) { keep = false; } else {
                        described.addText(text)?;
                    }
                },
                .Key key => {
                    if (!canBeField(file, key)) { keep = false; } else {
                        const desc_opt = describeKey(allocator, file, key)?;
                        if (desc_val := desc_opt) {
                            let desc = move desc_val;
                            defer desc.~init();
                            described.add(desc.asSlice())?;
                        } else {
                            described.add(null)?;
                        }
                    }
                },
            }
            if (keep) {
                described.fields.append(SortedMember{ name: name, member: listed_member })?;
                described.places.append(place)?;
            }
        }
        place += 1;
    }
    described.sort()?;
    described.dropRepeatedNames()?;
    const limit: usize = @intCast(file.inputs.limits.get(LimitId.FieldsInKeyOrder));
    if (described.names.items.len > limit) described.names.items.len = limit;
}
/// Build `ListedFields` for all source types associated with `layout`.
pub fn computeListedFields(allocator: std.mem.Allocator, file: auto, layout: LayoutId): ListedFields! {
    const src_types = file.layouts.source_types(layout);
    let types_copy = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer types_copy.deinit();
    types_copy.appendSlice(src_types)?;
    std.debug.assert(types_copy.items.len > 0);
    let listed = ListedFields.init(allocator);
    errdefer listed.~init();
    let idx: usize = 0;
    while (idx < types_copy.items.len) : (idx += 1) {
        const ty = types_copy.items[idx];
        const members_opt = file.queries.listed_members_opt(ty);
        if (members_opt == null) { listed.~init(); return ListedFields.init(allocator); }
        const fields_of_type = sortListedFields(allocator, file, ty, members_opt.?)?;
        if (idx > 0) { listed.addType(ty, fields_of_type)?; continue; }
        listed.fields.ensureTotalCapacity(fields_of_type.len)?;
        for (entry of fields_of_type) {
            let lf = ListedField.init(allocator, entry.name, listedMemberFlags(entry.member));
            errdefer lf.~init();
            lf.members.append(TypeAndMember{ ty: ty, member: entry.member })?;
            listed.fields.append(move lf)?;
        }
        listed.is_known = true;
    }
    return move listed;
}
/// True when `layout` has at least one listed field.
pub fn listsSomeField(allocator: std.mem.Allocator, file: auto, layout: LayoutId): bool! {
    const listed = listFields(allocator, file, layout)?;
    return listed.fields.items.len > 0;
}
/// Retrieve or compute and cache `ListedFields` for `layout`.
pub fn listFields(allocator: std.mem.Allocator, file: auto, layout: LayoutId): *ListedFields! {
    if (existing := file.layouts.stored_listed_fields(layout)) { return existing; }
    let computed = computeListedFields(allocator, file, layout)?;
    return file.layouts.store_listed_fields(layout, move computed)?;
}
/// True when `ty` originates from an object literal.
pub fn isTypeOfLiteral(file: auto, ty: CheckerTypeId): bool {
    switch (file.queries.object_origin(ty)) { .ObjectLiteral => return true, else => return false }
}
/// Memoized literal-origin check for the `place`-th source type of `listed`.
pub fn isListedTypeOfLiteral(file: auto, listed: *ListedFields, place: usize, ty: CheckerTypeId): bool! {
    if (place < listed.types_of_literals.items.len) return listed.types_of_literals.items[place];
    const is_of_literal = isTypeOfLiteral(file, ty);
    if (listed.types_of_literals.items.len == place) listed.types_of_literals.append(is_of_literal)?;
    return is_of_literal;
}
/// Compute and cache the united `DeclaredType` for `field` on `layout`.
pub fn listedFieldPosition(allocator: std.mem.Allocator, file: auto, layout: LayoutId, listed: *ListedFields, field_idx: u32): DeclaredType! {
    const f_idx: usize = @intCast(field_idx);
    const cache = listed.fields.items[f_idx].declared;
    const ok = makePositionsOfMembers(allocator, file, layout, listed, field_idx)?;
    if (!ok) return ir_declared.declaredTypeUntyped();
    const field = &listed.fields.items[f_idx];
    if (cache.count == field.said.items.len) {
        if (u := cache.declared) return u;
        return ir_declared.declaredTypeUntyped();
    }
    let said = std.array_list.Managed(DeclaredType).init(allocator);
    defer said.deinit();
    if (u := cache.declared) said.append(u)?;
    let pos_idx: usize = cache.count;
    while (pos_idx < field.said.items.len) : (pos_idx += 1) {
        if (position := field.said.items[pos_idx]) said.append(position)?;
    }
    const number_said = field.said.items.len;
    const united = uniteAllPositions(allocator, file, said.items)?;
    field.declared = DeclaredCache{ declared: united, count: number_said };
    if (u := united) return u;
    return ir_declared.declaredTypeUntyped();
}
/// Resolve member positions for any newly added source types on `field_idx`.
pub fn makePositionsOfMembers(allocator: std.mem.Allocator, file: auto, layout: LayoutId, listed: *ListedFields, field_idx: u32): bool! {
    const f_idx: usize = @intCast(field_idx);
    const number_seen = listed.fields.items[f_idx].said.items.len;
    const number_listed = listed.fields.items[f_idx].members.items.len;
    let made = std.array_list.Managed(DeclaredType?).init(allocator);
    defer made.deinit();
    let place: usize = number_seen;
    while (place < number_listed) : (place += 1) {
        if (file.layouts.is_growing(layout)) { return false; }
        const members = listed.fields.items[f_idx].members.items;
        if (place >= members.len) break;
        const entry = members[place];
        if (isListedTypeOfLiteral(file, listed, place, entry.ty)?) { made.append(null)?; continue; }
        const pos = positionDeclaredByMember(file, entry.ty, entry.member);
        made.append(pos)?;
    }
    if (file.layouts.is_growing(layout)) { return false; }
    const said = &listed.fields.items[f_idx].said;
    if (said.items.len > number_seen) said.items.len = number_seen;
    for (position of made.items) { said.append(position)?; }
    if (said.items.len < listed.number_looked_at) listed.number_looked_at = said.items.len;
    return true;
}
/// Resolve all member positions and interned property keys for `layout` without computing unions.
pub fn listFieldsWithoutUnions(allocator: std.mem.Allocator, file: auto, layout: LayoutId): (*ListedFields)?! {
    const listed_opt = file.find_fields_without_types(layout);
    if (listed_opt == null) return null;
    const listed = listed_opt.?;
    while (true) {
        const number_of_types = file.layouts.source_types(layout).len;
        const number_listed = listed.countTypes();
        if (listed.number_looked_at < number_listed) {
            let all_ok = true;
            let idx: u32 = 0;
            const total: u32 = @intCast(listed.fields.items.len);
            while (idx < total) : (idx += 1) {
                if (!makePositionsOfMembers(allocator, file, layout, listed, idx)?) { all_ok = false; break; }
            }
            if (all_ok) listed.number_looked_at = number_listed;
        }
        if (file.layouts.source_types(layout).len == number_of_types) { break; }
    }
    if (listed.keys.items.len < listed.fields.items.len) {
        listed.keys.clearRetainingCapacity();
        listed.keys.ensureTotalCapacity(listed.fields.items.len)?;
        for (field of listed.fields.items) { listed.keys.append(findKey(file, field.name))?; }
    }
    return listed;
}
/// Materialize field positions for `layout`, falling back to `own_fields` for non-object-type layouts.
pub fn makePositionsOfFields(allocator: std.mem.Allocator, file: auto, layout: LayoutId)! {
    const listed_opt = listFieldsWithoutUnions(allocator, file, layout)?;
    if (listed_opt == null) file.own_fields_for(layout);
}
/// Look up the position of `field_idx` under a specific written checker type `ty`.
pub fn fieldPositionUnderWrittenType(allocator: std.mem.Allocator, file: auto, layout: LayoutId, field_idx: u32, ty: CheckerTypeId): DeclaredType?! {
    switch (file.fragment.layout_key(layout)) {
        .ObjectType => {},
        else => return null,
    }
    const listed = listFields(allocator, file, layout)?;
    if (!makePositionsOfMembers(allocator, file, layout, listed, field_idx)?) { return null; }
    const place_opt = listed.findPlaceOfType(ty)?;
    if (place_opt == null) return null;
    const place = place_opt.?;
    const said = listed.fields.items[usize(field_idx)].said.items;
    if (place < said.len) return said[place];
    return null;
}
/// Compute the declared position of a single listed member while tracking `holder_in_progress`.
pub fn positionDeclaredByMember(file: auto, ty: CheckerTypeId, member: ListedMember): DeclaredType {
    const outer = file.layouts.holder_in_progress;
    file.layouts.holder_in_progress = HolderInProgress.create(ty, member);
    const types = file.queries.listed_member_types(ty, member);
    const declared = file.create_member_position(types);
    file.layouts.holder_in_progress = outer;
    if (member.is_optional) return file.add_undefined(declared);
    return declared;
}
/// Determine the `DeclaredType` for initializing `field_idx` on `layout`, optionally refining from a literal property value.
pub fn positionOfMember(allocator: std.mem.Allocator, file: auto, layout: LayoutId, field_idx: u32, value_opt: ExprId?): DeclaredType! {
    let property_id: u32? = null;
    if (val := value_opt) {
        switch (file.bound.parent_of_expr(val)) {
            .Prop prop => property_id = prop,
            else => {},
        }
    }
    if (property_id == null) return file.field_position(layout, field_idx);
    const literal = file.bound.prop_owner[property_id.?];
    if (written := file.layouts.written_types_of_literals.get(literal)) {
        if (written.layout.eql(layout)) {
            const under_opt = fieldPositionUnderWrittenType(allocator, file, layout, field_idx, written.ty)?;
            if (position := under_opt) return position;
        }
    }
    const united = file.field_position(layout, field_idx);
    let matches_literal = false;
    if (lit_layout := file.layouts.literals.get(literal)) { matches_literal = lit_layout.eql(layout); }
    if (!file.has_int32_promise() || !matches_literal || file.layouts.is_growing(layout)) { return united; }
    const ctx_result = file.queries.contextual_type_result(literal);
    switch (ctx_result) {
        .Some context => {
            switch (file.fragment.layout_key(layout)) {
                .ObjectType => {},
                else => return united,
            }
            const listed = listFields(allocator, file, layout)?;
            const place_opt = listed.findPlaceOfType(context)?;
            if (place := place_opt) {
                const f_idx: usize = @intCast(field_idx);
                if (f_idx < listed.fields.items.len) {
                    const members = listed.fields.items[f_idx].members.items;
                    if (place < members.len) {
                        const entry = members[place];
                        return positionDeclaredByMember(file, entry.ty, entry.member);
                    }
                }
            }
            return united;
        },
        .None => {
            if (isReachedThroughMembersAlone(allocator, file, literal)?) {
                return ir_declared.declaredTypeUntyped();
            }
            return united;
        },
        .Err => return united,
    }
}
/// True when an object literal initializes a stable local variable that is never observed as a whole object.
pub fn isReachedThroughMembersAlone(allocator: std.mem.Allocator, file: auto, literal: ExprId): bool! {
    const hir = file.hir;
    const bound = file.bound;
    const properties_opt = switch (hir.exprAt(literal).kind) { .Object props => props, else => return false };
    const declaration = switch (bound.parent_of_expr(literal)) { .VarInit decl_id => decl_id, else => return false };
    const name = hir.varDeclAt(declaration).pat;
    const variable_opt = bound.declared_symbol_var(name);
    if (variable_opt == null) return false;
    const variable = variable_opt.?;
    const is_ident_pat = switch (hir.patAt(name).kind) { .Ident => true, else => false };
    if (!is_ident_pat) return false;
    let idx: u32 = 0;
    while (idx < properties_opt.len) : (idx += 1) {
        const prop = hir.propAt(properties_opt.at(idx));
        const ok_prop = switch (prop.kind) { .Init, .Shorthand, .Method => true, else => false };
        if (!ok_prop) return false;
    }
    const is_const_or_let = switch (bound.binding_kind(variable)) { .Const, .Let => true, else => false };
    if (!is_const_or_let) return false;
    if (!bound.is_stable(variable)) return false;
    if (bound.is_visible_to_eval(variable)) return false;
    const in_function = switch (bound.code_unit(bound.symbol_scope(variable))) { .Function => true, else => false };
    if (!in_function) return false;
    const escaped = variablesThatLeaveWhole(allocator, file)?;
    return !escaped.contains(variable);
}
/// Lazily compute the set of local symbols that escape as whole values rather than member-only accesses.
pub fn variablesThatLeaveWhole(allocator: std.mem.Allocator, file: auto): std.AutoHashMap(SymbolId, void)! {
    if (cached := file.layouts.variables_that_leave_whole) return cached;
    const hir = file.hir;
    const bound = file.bound;
    let found = std.AutoHashMap(SymbolId, void).init(allocator);
    errdefer found.deinit();
    const total: u32 = @intCast(hir.exprs.len);
    let mention: ExprId = 0;
    while (mention < total) : (mention += 1) {
        const is_ident = switch (hir.exprAt(mention).kind) { .Ident => true, else => false };
        if (is_ident && bound.is_evaluated_ident(mention)) {
            switch (bound.binding(mention)) {
                .Symbol variable => {
                    if (!reachesMemberAlone(hir, bound, mention)) { found.put(variable, undefined)?; }
                },
                else => {},
            }
        }
    }
    file.layouts.variables_that_leave_whole = found;
    return file.layouts.variables_that_leave_whole.?;
}
/// Compute `OwnFields` for an object type layout once all source types have stabilized.
pub fn computeObjectTypeFields(allocator: std.mem.Allocator, file: auto, layout: LayoutId): OwnFields! {
    const listed = listFields(allocator, file, layout)?;
    if (!listed.is_known) return OwnFields.init(allocator);
    while (true) {
        const number_of_types = file.layouts.source_types(layout).len;
        let idx: u32 = 0;
        const total: u32 = @intCast(listed.fields.items.len);
        while (idx < total) : (idx += 1) { * = listedFieldPosition(allocator, file, layout, listed, idx)?; }
        if (file.layouts.source_types(layout).len == number_of_types) { break; }
    }
    const is_growing = file.layouts.is_growing(layout);
    let fields = OwnFields.init(allocator);
    errdefer fields.~init();
    for (field of listed.fields.items) {
        let declared = ir_declared.declaredTypeUntyped();
        if (!is_growing) { if (d := field.declared.declared) declared = d; }
        fields.add(Field{ key: findKey(file, field.name), declared: declared, flags: field.flags })?;
    }
    fields.finish();
    return move fields;
}
/// Construct an `ObjectTypeKey` for a non-computed `ObjectOrigin`.
pub fn findObjectTypeKey(file: auto, ty: CheckerTypeId, origin: ObjectOrigin): ObjectTypeKey? {
    switch (origin) {
        .Computed => return null,
        .Symbol, .TypeLiteral, .MappedType, .ObjectLiteral => {},
    }
    const identity_opt = file.queries.type_identity_opt(ty);
    if (identity_opt == null) return null;
    return ObjectTypeKey{
        Type: ObjectTypeKeyType{ origin: origin, identity: identity_opt.?, is_checked: file.is_checked() },
    };
}
/// Compute all fields, declared order, and cacheability for a single checker type.
pub fn computeFieldsOfType(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId): FieldsOfType?! {
    const members_opt = file.queries.listed_members_opt(ty);
    if (members_opt == null) return null;
    const listed = sortListedFields(allocator, file, ty, members_opt.?)?;
    let out = FieldsOfType.init(allocator);
    errdefer out.~init();
    out.fields.ensureTotalCapacity(listed.len)?;
    let is_kept = true;
    const outer = file.layouts.holder_in_progress;
    for (entry of listed) {
        file.layouts.holder_in_progress = HolderInProgress.create(ty, entry.member);
        const types = file.queries.listed_member_types(ty, entry.member);
        is_kept = is_kept && file.queries.keeps_listed_member_types(ty, entry.member);
        let declared = file.create_member_position(types);
        if (entry.member.is_optional) declared = file.add_undefined(declared);
        out.fields.append(Field{ key: findKey(file, entry.name), declared: declared, flags: listedMemberFlags(entry.member) })?;
    }
    file.layouts.holder_in_progress = outer;
    let order = findDeclaredOrder(allocator, file, ty, listed)?;
    defer order.deinit();
    out.declared_order.appendSlice(order.items)?;
    out.is_kept = is_kept;
    return move out;
}
/// True when `home` is compiled and not left out of the program.
pub fn hasModule(file: auto, home: FileId): bool {
    return file.queries.files().is_compiled(home) && !file.inputs.is_left_out(home);
}
/// Define the names-only record layout for `ty` without a pre-fetched origin.
pub fn defineNamesOfType(allocator: std.mem.Allocator, file: auto, layout: LayoutId, ty: CheckerTypeId)! {
    defineNamesOfTypeFrom(allocator, file, layout, ty, null)?;
}
/// Define or refine the names-only record layout for `ty` from an optional origin.
pub fn defineNamesOfTypeFrom(allocator: std.mem.Allocator, file: auto, layout: LayoutId, ty: CheckerTypeId, origin: ObjectOrigin?)! {
    const members_opt = file.queries.listed_members_opt(ty);
    if (members_opt == null) return;
    const listed = sortListedFields(allocator, file, ty, members_opt.?)?;
    const place = findPlace(file, ty, origin);
    let flags_buf = std.array_list.Managed(FieldFlags).init(allocator);
    defer flags_buf.deinit();
    flags_buf.ensureTotalCapacity(listed.len)?;
    for (entry of listed) { flags_buf.append(listedMemberFlags(entry.member))?; }
    const key = ObjectTypeKey{
        Names: ObjectTypeKeyNames{ flags: describeFlags(allocator, flags_buf.items)?, has_place: place != null },
    };
    const said_opt = file.layouts.named_types_get(layout, key);
    if (said := said_opt) {
        if (placeLessOrEqual(said.place, place)) { return; }
    }
    const s_key = saidKey(file, layout, key);
    if (said_opt == null && isKeySaidByAnEarlierFile(file, s_key)) { return; }
    let fields = std.array_list.Managed(Field).init(allocator);
    defer fields.deinit();
    fields.ensureTotalCapacity(listed.len)?;
    for (entry of listed) {
        fields.append(Field{
            key: findKey(file, entry.name),
            declared: ir_declared.declaredTypeUnsaid(),
            flags: listedMemberFlags(entry.member),
        })?;
    }
    let order = findDeclaredOrder(allocator, file, ty, listed)?;
    defer order.deinit();
    const definition = createDefinition(file, place, fields.items, order.items);
    let index: u32 = 0;
    if (said := said_opt) { file.fragment.define_object_type_anew(said.index, definition); index = said.index; } else {
        if (sk := s_key) file.fragment.note_said_key(sk.instantiation, sk.key);
        index = file.fragment.define_object_type(layout, definition, key);
    }
    file.layouts.named_types_put(layout, key, index, place)?;
}
fn placeLessOrEqual(a: DeclarationSite?, b: DeclarationSite?): bool {
    if (a == null) return true;
    if (b == null) return false;
    const sa = a.?;
    const sb = b.?;
    if (sa.home != sb.home) return sa.home < sb.home;
    return sa.position <= sb.position;
}
/// Build a `SaidKey` when `layout` is a computed `ObjectType` layout.
pub fn saidKey(file: auto, layout: LayoutId, key: ObjectTypeKey): SaidKey? {
    switch (file.fragment.layout_key(layout)) {
        .ObjectType ot => {
            switch (ot.origin) {
                .Computed => return SaidKey{ instantiation: ot.instantiation, key: key },
                else => return null,
            }
        },
        else => return null,
    }
}
/// True when `s_key` was already emitted by a file with a smaller `FileId`.
pub fn isKeySaidByAnEarlierFile(file: auto, s_key: SaidKey?): bool {
    if (sk := s_key) {
        if (said_by := file.inputs.said_types.find_key(sk)) { return said_by < file.file; }
    }
    return false;
}
/// Emit all object type layout definitions for `layout` from its accumulated source `types`.
pub fn defineObjectTypeLayout(allocator: std.mem.Allocator, file: auto, layout: LayoutId, types: []const CheckerTypeId)! {
    const has_home = file.fragment.layout_key(layout).home_file() != null;
    let literals = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer literals.deinit();
    let has_written_type = false;
    for (ty of types) {
        let origin: ObjectOrigin? = null;
        if (!has_home) origin = file.queries.object_origin(ty);
        if (orig := origin) {
            switch (orig) {
                .ObjectLiteral lit => {
                    defineNamesOfTypeFrom(allocator, file, layout, ty, origin)?;
                    if (lit.file == file.file) literals.append(ty)?;
                    continue;
                },
                else => {},
            }
        }
        has_written_type = true;
        if (!has_home && file.is_said_by_an_earlier_file(ty)) { continue; }
        const unstable_answers = file.queries.count_unstable_answers();
        let key: ObjectTypeKey? = null;
        if (orig := origin) key = findObjectTypeKey(file, ty, orig);
        let s_key: SaidKey? = null;
        if (k := key) s_key = saidKey(file, layout, k);
        if (isKeySaidByAnEarlierFile(file, s_key)) { continue; }
        const found_opt = computeFieldsOfType(allocator, file, ty)?;
        if (found_opt == null) continue;
        let found = found_opt.?;
        defer found.~init();
        const place = findPlace(file, ty, origin);
        let definition = createDefinition(file, place, found.fields.items, found.declared_order.items);
        let is_computed = false;
        if (orig := origin) {
            switch (orig) {
                .Computed => is_computed = true,
                else => {},
            }
        }
        if ((key != null || is_computed)
            && found.is_kept
            && file.queries.count_unstable_answers() == unstable_answers)
        {
            file.note_that_the_file_has_said(ty);
            if (sk := s_key) file.fragment.note_said_key(sk.instantiation, sk.key);
        }
        defineType(file, layout, &definition, key);
    }
    if (!has_written_type && !file.layouts.is_growing(layout)) {
        if (file.is_checked() || areTablesOfInstances(file, literals.items)) {
            defineTypesOfLiterals(allocator, file, layout, literals.items)?;
        }
    }
}
/// `const types = { num: new TokenType("num"), .. }` of an unchecked file: every field holds an instance of a class.
pub fn areTablesOfInstances(file: auto, literals: []const CheckerTypeId): bool {
    if (literals.len == 0) return false;
    for (ty of literals) {
        const members_opt = file.queries.listed_members_opt(ty);
        if (members_opt == null) return false;
        const members = members_opt.?;
        if (members.len < FEWEST_FIELDS_OF_TABLE) return false;
        for (member of members) { if (!isMemberInstance(file, ty, member)) return false; }
    }
    return true;
}
/// True when `member` on `ty` is typed as a class instance or constructor-function instance.
pub fn isMemberInstance(file: auto, ty: CheckerTypeId, member: ListedMember): bool {
    const checked_opt = file.queries.listed_member_types(ty, member).checked_opt();
    if (checked_opt == null) return false;
    const shape_opt = file.queries.type_shape_opt(checked_opt.?);
    if (shape_opt == null) return false;
    switch (shape_opt.?.kind) { .Class, .ConstructorFunctionInstance => return true, else => return false }
}
/// The types that the checker infers for the fields of literals without a written type.
/// They say what a field is expected to hold, and only where no written type does.
pub fn defineTypesOfLiterals(allocator: std.mem.Allocator, file: auto, layout: LayoutId, literals: []const CheckerTypeId)! {
    let united_opt: FieldsOfType? = null;
    defer {
        if (united_opt != null) {
            let u = united_opt.?;
            u.~init();
        }
    }
    for (ty of literals) {
        const found_opt = inferFieldsOfLiteral(allocator, file, ty)?;
        if (found_opt == null) return;
        let found = found_opt.?;
        if (united_opt == null) united_opt = move found; else {
            defer found.~init();
            const united = &united_opt.?;
            let idx: usize = 0;
            while (idx < united.fields.items.len) : (idx += 1) {
                const field = &united.fields.items[idx];
                const other = found.fields.items[idx];
                std.debug.assert(field.key == other.key);
                field.declared.ty = file.fragment.types.unionTypes(field.declared.ty, other.declared.ty);
                field.declared.flags = PositionFlags.fromRaw(field.declared.flags.raw & other.declared.flags.raw);
            }
        }
    }
    if (united_opt == null) return;
    const united = &united_opt.?;
    let all_untyped = true;
    for (field of united.fields.items) {
        if (!field.declared.ty.eql(TypeTable.ANYTHING)) { all_untyped = false; break; }
    }
    if (all_untyped || file.layouts.is_growing(layout)) { return; }
    for (*field of united.fields.items) { field.declared = ir_declared.declaredTypeInferred(field.declared); }
    const key = ObjectTypeKey{
        Literals: ObjectTypeKeyLiterals{ file: file.file },
    };
    const definition = createDefinition(file, null, united.fields.items, united.declared_order.items);
    * = file.fragment.define_object_type(layout, definition, key);
}
/// Infer the fields of an object literal type, leaving function-valued members untyped.
pub fn inferFieldsOfLiteral(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId): FieldsOfType?! {
    const members_opt = file.queries.listed_members_opt(ty);
    if (members_opt == null) return null;
    const listed = sortListedFields(allocator, file, ty, members_opt.?)?;
    let out = FieldsOfType.init(allocator);
    errdefer out.~init();
    out.fields.ensureTotalCapacity(listed.len)?;
    for (entry of listed) {
        let declared = ir_declared.declaredTypeUntyped();
        if (!isMemberFunction(file, ty, entry.member)) {
            declared = positionDeclaredByMember(file, ty, entry.member);
        }
        out.fields.append(Field{ key: findKey(file, entry.name), declared: declared, flags: listedMemberFlags(entry.member) })?;
    }
    let order = findDeclaredOrder(allocator, file, ty, listed)?;
    defer order.deinit();
    out.declared_order.appendSlice(order.items)?;
    out.is_kept = true;
    return move out;
}
/// True when `member` on `ty` is a method, function, or class constructor.
pub fn isMemberFunction(file: auto, ty: CheckerTypeId, member: ListedMember): bool {
    if (member.kind == .Method) return true;
    const checked_opt = file.queries.listed_member_types(ty, member).checked_opt();
    if (checked_opt == null) return false;
    const shape_opt = file.queries.type_shape_opt(checked_opt.?);
    if (shape_opt == null) return false;
    switch (shape_opt.?.kind) { .Function, .ClassConstructor => return true, else => return false }
}
/// Find the declaration site of `ty` if its home module is compiled and included.
pub fn findPlace(file: auto, ty: CheckerTypeId, origin: ObjectOrigin?): DeclarationSite? {
    const decl_opt = findDeclaration(file, ty, origin);
    if (decl := decl_opt) {
        if (hasModule(file, decl.home)) { return decl; }
    }
    return null;
}
/// Build a `Layout` record definition from an optional declaration site, fields, and declared order.
pub fn createDefinition(file: auto, place: DeclarationSite?, fields: []const Field, declared_order: []const u32): Layout {
    let module_opt: ir_ids.ModuleId? = null;
    let position: u32 = 0;
    if (p := place) { module_opt = file.fragment.declare_module_file(p.home); position = p.position; }
    return Layout{
        kind: LayoutKind.Record,
        module: module_opt,
        position: position,
        fields: fields,
        declared_order: declared_order,
    };
}
/// Commit a `Layout` definition to `file.fragment`, erasing declared field types if `layout` is growing.
pub fn defineType(file: auto, layout: LayoutId, definition: *Layout, key: ObjectTypeKey?) {
    if (file.layouts.is_growing(layout)) {
        for (*field of definition.fields) { field.declared = ir_declared.declaredTypeUntyped(); }
    }
    * = file.fragment.define_object_type(layout, definition.*, key);
}
/// Lexicographically compare a `FieldName` against a serialized `description` slice.
pub fn compareName(allocator: std.mem.Allocator, file: auto, name: FieldName, description: []const u8): CmpOrder! {
    switch (name) {
        .Text atom => {
            if (description.len == 0) return .Greater;
            const kind_cmp = compareU8(KIND_OF_TEXT, description[0]);
            if (kind_cmp != .Equal) return kind_cmp;
            return compareBytes(file.queries.atom_bytes(atom), description[1..description.len]);
        },
        .Key key => {
            const written = file.fragment.property_keys.get(key);
            if (written.kind == .Text && description.len > 0) {
                if (text_id := written.text) {
                    const kind_cmp = compareU8(KIND_OF_TEXT, description[0]);
                    if (kind_cmp != .Equal) return kind_cmp;
                    return compareBytes(
                        file.fragment.strings.get(text_id),
                        description[1..description.len],
                    );
                }
            }
            const described_opt = describeKey(allocator, file, key)?;
            if (desc_val := described_opt) {
                let desc = move desc_val;
                defer desc.~init();
                return compareBytes(desc.asSlice(), description);
            }
            return .Less;
        },
    }
}
/// Serialize `key` into a canonical `KeyDescription` byte sequence for sorting and hashing.
pub fn describeKey(allocator: std.mem.Allocator, file: auto, key: PropertyKeyId): KeyDescription?! {
    const prop_key = file.fragment.property_keys.get(key);
    let description = KeyDescription.init(allocator);
    errdefer description.~init();
    description.push(@intCast(prop_key.kind.toWire()))?;
    switch (prop_key.kind) {
        .Text, .EnginePrivateName, .ModulePrivateName, .RegisteredSymbol => {
            if (text_id := prop_key.text) description.appendSlice(file.fragment.strings.get(text_id))?; else {
                description.~init();
                return null;
            }
        },
        .WellKnownSymbol => {
            if (sym := prop_key.symbol) description.push(@intCast(sym.toWire()))?; else {
                description.~init();
                return null;
            }
        },
        .CreatedSymbol => {
            if (mod_id := prop_key.module) {
                const home_opt = file.fragment.module_ref_file(mod_id);
                if (home_opt == null) { description.~init(); return null; }
                if (call_num := prop_key.call_number) {
                    const call_bytes = writeBeU32(call_num);
                    description.appendSlice(call_bytes[0..4])?;
                } else {
                    description.~init();
                    return null;
                }
                if (text_id := prop_key.text) description.appendSlice(file.fragment.strings.get(text_id))?;
                const home_bytes = writeBeU32(home_opt.?);
                description.appendSlice(home_bytes[0..4])?;
            } else {
                description.~init();
                return null;
            }
        },
        .PrivateName => {
            description.~init();
            return null;
        },
    }
    return move description;
}
/// Create or fetch an untyped object layout for `members` without a site discriminator.
pub fn untypedLayout(allocator: std.mem.Allocator, file: auto, members: []const MemberEntry): LayoutId! {
    return untypedLayoutMadeAt(allocator, file, members, null);
}
/// Create or fetch an untyped object layout for `members` optionally discriminated by `site`.
pub fn untypedLayoutMadeAt(allocator: std.mem.Allocator, file: auto, members: []const MemberEntry, site: ExprId?): LayoutId! {
    if (s := site) {
        let tag_buf: [13]u8 = [
            0xFF, 'm', 'a', 'd', 'e', ' ', 'a', 't', ' ', 0, 0, 0, 0,
        ];
        const le = writeLeU32(s);
        tag_buf[9] = le[0];
        tag_buf[10] = le[1];
        tag_buf[11] = le[2];
        tag_buf[12] = le[3];
        return untypedLayoutIdentifiedBy(allocator, file, members, tag_buf[0..13]);
    }
    return untypedLayoutIdentifiedBy(allocator, file, members, null);
}
/// The object that a module of a bundle finds as its exports. No other object shares its layout.
pub fn innerModuleExportsLayout(allocator: std.mem.Allocator, file: auto, callback: FnId): LayoutId! {
    let tag_buf: [16]u8 = [
        0xFF, 'e', 'x', 'p', 'o', 'r', 't', 's', ' ', 'o', 'f', ' ', 0, 0, 0, 0,
    ];
    const le = writeLeU32(callback);
    tag_buf[12] = le[0];
    tag_buf[13] = le[1];
    tag_buf[14] = le[2];
    tag_buf[15] = le[3];
    let empty: [0]MemberEntry = undefined;
    return untypedLayoutIdentifiedBy(allocator, file, empty[0..0], tag_buf[0..16]);
}
/// Core untyped layout construction: filter, sort, deduplicate, cap to limit, hash, and define.
pub fn untypedLayoutIdentifiedBy(
    allocator: std.mem.Allocator,
    file: auto,
    members: []const MemberEntry,
    site: ([]const u8)?,
): LayoutId! {
    let sorted = std.array_list.Managed(UntypedMember).init(allocator);
    defer {
        for (*m of sorted.items) { m.~init(); }
        sorted.deinit();
    }
    sorted.ensureTotalCapacity(members.len)?;
    let source_index: usize = 0;
    for (entry of members) {
        const keep_kind = switch (entry.kind) { .Field, .Method => true, else => false };
        if (keep_kind && canBeField(file, entry.key)) {
            const desc_opt = describeKey(allocator, file, entry.key)?;
            if (desc := desc_opt) {
                sorted.append(UntypedMember{ description: move desc, key: entry.key, kind: entry.kind, source_index: source_index })?;
            }
        }
        source_index += 1;
    }
    sortUntypedMembers(sorted.items);
    dedupUntypedMembers(&sorted);
    const limit: usize = @intCast(file.inputs.limits.get(LimitId.FieldsInKeyOrder));
    if (sorted.items.len > limit) {
        let source_indexes = std.array_list.Managed(usize).init(allocator);
        defer source_indexes.deinit();
        source_indexes.ensureTotalCapacity(sorted.items.len)?;
        for (m of sorted.items) { source_indexes.append(m.source_index)?; }
        sortUsizeSlice(source_indexes.items);
        const first_dropped = source_indexes.items[limit];
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < sorted.items.len) : (read_idx += 1) {
            if (sorted.items[read_idx].source_index < first_dropped) {
                if (write_idx != read_idx) sorted.items[write_idx] = sorted.items[read_idx];
                write_idx += 1;
            } else {
                sorted.items[read_idx].~init();
            }
        }
        sorted.items.len = write_idx;
    }
    let descriptions = std.array_list.Managed(DescribedKeyEntry).init(allocator);
    defer descriptions.deinit();
    descriptions.ensureTotalCapacity(sorted.items.len)?;
    for (m of sorted.items) {
        descriptions.append(DescribedKeyEntry{ bytes: m.description.asSlice(), kind: m.kind })?;
    }
    const members_id = identityOfKeys(allocator, descriptions.items, site)?;
    const layout = file.fragment.declare_layout(LayoutKey{
        UntypedLiteral: ir_keys.UntypedLiteralKey{ file: file.file, members: members_id },
    });
    if (file.fragment.is_layout_defined(layout)) { return layout; }
    let fields = OwnFields.init(allocator);
    errdefer fields.~init();
    for (m of sorted.items) {
        fields.add(Field{ key: m.key, declared: ir_declared.declaredTypeUntyped(), flags: memberFlags(m.kind, true) })?;
    }
    fields.finish();
    const stored_slice = file.layouts.store_fields(layout, move fields);
    let source_places = std.array_list.Managed(u32).init(allocator);
    defer source_places.deinit();
    source_places.ensureTotalCapacity(sorted.items.len)?;
    for (m of sorted.items) { source_places.append(@intCast(m.source_index))?; }
    let declared_order = orderFieldsByPlaces(allocator, source_places.items)?;
    defer declared_order.deinit();
    const definition = Layout{
        kind: LayoutKind.Record,
        module: file.module_id(),
        position: 0,
        fields: stored_slice,
        declared_order: declared_order.items,
    };
    file.fragment.define_layout(layout, definition);
    return layout;
}
fn sortUntypedMembers(items: []UntypedMember) {
    if (items.len <= 1) return;
    let gap: usize = items.len / 2;
    while (gap > 0) : (gap /= 2) {
        let i: usize = gap;
        while (i < items.len) : (i += 1) {
            const temp = items[i];
            let j: usize = i;
            while (j >= gap
                && compareBytes(items[j - gap].description.asSlice(), temp.description.asSlice()) == .Greater)
                : (j -= gap)
            {
                items[j] = items[j - gap];
            }
            items[j] = temp;
        }
    }
}
fn dedupUntypedMembers(list: *std.array_list.Managed(UntypedMember)) {
    if (list.items.len <= 1) return;
    let write_idx: usize = 0;
    let read_idx: usize = 1;
    while (read_idx < list.items.len) : (read_idx += 1) {
        if (list.items[read_idx].key == list.items[write_idx].key) {
            list.items[write_idx].kind = list.items[read_idx].kind;
            list.items[read_idx].~init();
        } else {
            write_idx += 1;
            if (write_idx != read_idx) list.items[write_idx] = list.items[read_idx];
        }
    }
    list.items.len = write_idx + 1;
}
fn sortUsizeSlice(items: []usize) {
    if (items.len <= 1) return;
    let gap: usize = items.len / 2;
    while (gap > 0) : (gap /= 2) {
        let i: usize = gap;
        while (i < items.len) : (i += 1) {
            const temp = items[i];
            let j: usize = i;
            while (j >= gap && items[j - gap] > temp) : (j -= gap) { items[j] = items[j - gap]; }
            items[j] = temp;
        }
    }
}
/// Cached untyped layout for an object literal `literal`.
pub fn layoutOfNames(allocator: std.mem.Allocator, file: auto, literal: ExprId, members: []const MemberEntry): LayoutId! {
    if (existing := file.layouts.literals.get(literal)) { return existing; }
    const layout = untypedLayout(allocator, file, members)?;
    file.layouts.literals.put(literal, layout)?;
    return layout;
}
/// Cached untyped layout for an object literal discriminated by `site`.
pub fn layoutOfNamesMadeAt(allocator: std.mem.Allocator, file: auto, site: ExprId, members: []const MemberEntry): LayoutId! {
    if (existing := file.layouts.literals.get(site)) { return existing; }
    const layout = untypedLayoutMadeAt(allocator, file, members, site)?;
    file.layouts.literals.put(site, layout)?;
    return layout;
}
/// True when `name` can be stored as a field on an object layout.
pub fn isFieldName(file: auto, name: Atom): bool { const key = file.name_key(name); return canBeField(file, key); }
/// True when `name` is present on `Object.prototype` (either built-in or dynamically added).
pub fn isNameOnObjectPrototype(file: auto, name: Atom): bool {
    let is_listed = false;
    if (builtin_name := file.inputs.builtin_names.get(name)) {
        if (!file.builtin_member_is_absent(BuiltinId.ObjectPrototype, builtin_name)) { is_listed = true; }
    }
    if (is_listed) return true;
    return file.inputs.names_added_to_builtins.contains(BuiltinId.ObjectPrototype, name);
}
/// Look up namespace export names spread from `source`, if `source` is a namespace object.
pub fn findNamesOfNamespaceSpread(allocator: std.mem.Allocator, file: auto, source: ExprId): std.array_list.Managed(NamespaceSpreadName)?! {
    const spread = file.hir.skip_type_assertions(source);
    const names_opt = file.inputs.modules.names_of_namespace_spread(file.file, spread);
    if (names_opt == null) return null;
    const names = names_opt.?;
    let out = std.array_list.Managed(NamespaceSpreadName).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(names.len)?;
    for (entry of names) {
        out.append(NamespaceSpreadName{ name: entry.name, symbol: entry.symbol })?;
    }
    return out;
}
/// Collect property keys copied into an object literal via spread from `source`.
pub fn collectNamesCopiedFromLiteral(allocator: std.mem.Allocator, file: auto, source: ExprId, members: *MemberList)! {
    const ns_opt = findNamesOfNamespaceSpread(allocator, file, source)?;
    if (ns_val := ns_opt) {
        let ns_list = ns_val;
        defer ns_list.deinit();
        for (entry of ns_list.items) { members.push(file.name_key(entry.name), .Field)?; }
        return;
    }
    if (ty := file.queries.expression_type_opt(source)) {
        const is_lit = switch (file.queries.object_origin(ty)) { .ObjectLiteral => true, else => false };
        if (is_lit) { collectNamesListedBy(allocator, file, ty, members)?; return; }
    }
    if (param_ty := findLiteralTypeExpectedOfParameter(file, source)) {
        collectNamesListedBy(allocator, file, param_ty, members)?;
    }
}
/// In unchecked files, find the object-literal type expected of a parameter passed only by written calls.
pub fn findLiteralTypeExpectedOfParameter(file: auto, source: ExprId): CheckerTypeId? {
    if (file.is_checked()) return null;
    const is_ident = switch (file.hir.exprAt(source).kind) { .Ident => true, else => false };
    if (!is_ident) return null;
    const named_opt = file.bound.symbol_of_expr_opt(source);
    if (named_opt == null) return null;
    const named = named_opt.?;
    const pattern_opt = file.bound.single_param_decl(named);
    if (pattern_opt == null) return null;
    const pattern = pattern_opt.?;
    if (!file.queries.is_given_by_written_calls_alone(pattern)) return null;
    const binding_ty_opt = file.queries.binding_type_opt(pattern);
    if (binding_ty_opt == null) return null;
    const expected_opt = file.queries.without_nullish_opt(binding_ty_opt.?);
    if (expected_opt == null) return null;
    const expected = expected_opt.?;
    const is_written_literal = switch (file.queries.object_origin(expected)) { .ObjectLiteral => true, else => false };
    if (is_written_literal) return expected;
    return null;
}
/// True when `literal` spreads a parameter with a known literal type and adds at least one new property name.
pub fn addsNamesToLiteralExpectedOfParameter(allocator: std.mem.Allocator, file: auto, literal: ExprId): bool! {
    const hir = file.hir;
    const properties = switch (hir.exprAt(literal).kind) { .Object props => props, else => return false };
    if (properties.len == 0) return false;
    const first = hir.propAt(properties.at(0));
    if (first.kind != .Spread) return false;
    const expected_opt = findLiteralTypeExpectedOfParameter(file, first.value);
    if (expected_opt == null) return false;
    let copied = MemberList.init(allocator);
    defer copied.~init();
    collectNamesListedBy(allocator, file, expected_opt.?, &copied)?;
    let idx: u32 = 1;
    while (idx < properties.len) : (idx += 1) {
        const prop_id = properties.at(idx);
        const prop = hir.propAt(prop_id);
        const is_written_value = switch (prop.kind) { .Init, .Shorthand, .Method => true, else => false };
        if (!is_written_value) continue;
        switch (hir.runtime_property_key(prop_id)) {
            .Name atom => { if (!copied.containsKey(file.name_key(atom))) return true; },
            else => {},
        }
    }
    return false;
}
/// Collect all statically known property keys written or spread into object literal `literal`.
pub fn collectLiteralMembers(allocator: std.mem.Allocator, file: auto, literal: ExprId): MemberList! {
    const hir = file.hir;
    const properties = switch (hir.exprAt(literal).kind) {
        .Object props => props,
        else => {
            std.debug.assert(false);
            return MemberList.init(allocator);
        },
    };
    let members = MemberList.init(allocator);
    errdefer members.~init();
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const prop_id = properties.at(idx);
        const prop = hir.propAt(prop_id);
        let kind = ObjectMemberKind.Field;
        switch (prop.kind) {
            .Init, .Shorthand => kind = .Field,
            .Method => kind = .Method,
            .Spread => {
                collectNamesCopiedFromLiteral(allocator, file, prop.value, &members)?;
                continue;
            },
            .Getter, .Setter => continue,
        }
        switch (hir.runtime_property_key(prop_id)) {
            .Name atom => { members.push(file.name_key(atom), kind)?; },
            .Computed computed => {
                if (key := file.find_locked_symbol_key(computed)) { members.push(key, kind)?; }
            },
            .None, .Private => {},
        }
    }
    return move members;
}
/// True when `literal` writes a property that matches an index signature on `ty`.
pub fn writesNameUnderIndexSignature(file: auto, literal: ExprId, ty: CheckerTypeId): bool {
    if (!file.queries.has_index_signatures(ty)) return false;
    const hir = file.hir;
    const properties = switch (hir.exprAt(literal).kind) { .Object props => props, else => return false };
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const prop_id = properties.at(idx);
        switch (hir.runtime_property_key(prop_id)) {
            .Name atom => { if (file.queries.find_member_is_index(ty, atom)) return true; },
            else => {},
        }
    }
    return false;
}
/// Find the contextual layout for `literal` from a birth target or checker contextual type.
pub fn findContextualLayout(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId?! {
    if (found := file.find_target_layout(literal)) { return found; }
    const ty_opt = file.queries.contextual_type_opt(literal);
    if (ty_opt == null) return null;
    const ty = ty_opt.?;
    if (writesNameUnderIndexSignature(file, literal, ty)) { return null; }
    const layout_opt = objectTypeLayout(allocator, file, ty)?;
    if (layout_opt == null) return null;
    const layout = layout_opt.?;
    const is_written = switch (file.queries.object_origin(ty)) {
        .Symbol, .TypeLiteral, .MappedType => true,
        else => false,
    };
    if (is_written && file.is_checked()) { file.layouts.written_types_of_literals.put(literal, layout, ty)?; }
    return layout;
}
/// Recursively collect listed string member keys of `ty` (expanding unions) in `property_index` order.
pub fn collectNamesListedBy(allocator: std.mem.Allocator, file: auto, root_ty: CheckerTypeId, members: *MemberList)! {
    let pending = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer pending.deinit();
    pending.append(root_ty)?;
    while (pending.items.len > 0) {
        const ty = pending.items[pending.items.len - 1];
        pending.items.len -= 1;
        const shape_opt = file.queries.type_shape_opt(ty);
        if (shape_opt == null) continue;
        switch (shape_opt.?.kind) {
            .Union parts => {
                let p_idx: usize = parts.len;
                while (p_idx > 0) {
                    p_idx -= 1;
                    pending.append(parts[p_idx])?;
                }
            },
            .Object => {
                if (file.is_dictionary_type(ty)) continue;
                const listed_opt = file.queries.listed_members_opt(ty);
                if (listed_opt == null) continue;
                let sorted = std.array_list.Managed(ListedMember).init(allocator);
                defer sorted.deinit();
                sorted.appendSlice(listed_opt.?)?;
                sortListedMembersByPropertyIndex(sorted.items);
                for (m of sorted.items) {
                    switch (m.name) {
                        .String atom => { members.push(file.name_key(atom), .Field)?; },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
}
fn sortListedMembersByPropertyIndex(items: []ListedMember) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && cur.property_index < items[j - 1].property_index) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = cur;
    }
}
/// For `Object.assign({ ... }, src1, src2)`, build an untyped layout combining literal and source keys.
pub fn findLayoutOfAssignedNames(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId?! {
    const hir = file.hir;
    const parent = switch (file.bound.parent_of_expr(literal)) { .Expr p => p, else => return null };
    const call_id = switch (hir.exprAt(parent).kind) { .Call c => c, else => return null };
    const call = hir.callAt(call_id);
    const args = hir.ids(call.args);
    if (args.len == 0 || args[0] != literal) return null;
    const callee = hir.skip_type_assertions(call.callee);
    const builtin_opt = file.builtins.builtin_of_expression(callee);
    if (builtin_opt == null) return null;
    if (file.canonical_builtin_id(builtin_opt.?) != BuiltinId.ObjectAssign) { return null; }
    let members = collectLiteralMembers(allocator, file, literal)?;
    defer members.~init();
    const number_written = members.len();
    let idx: usize = 1;
    while (idx < args.len) : (idx += 1) {
        const source = args[idx];
        const is_spread = switch (hir.exprAt(source).kind) { .Spread => true, else => false };
        if (is_spread) return null;
        if (ty := file.queries.expression_type_opt(source)) {
            collectNamesListedBy(allocator, file, ty, &members)?;
        }
    }
    if (members.len() > number_written) { return untypedLayout(allocator, file, members.items.items)?; }
    return null;
}
/// `Object.defineProperty(record, "size", { get() { .. } })`: the object, the name, and whether the descriptor writes an accessor.
pub fn findDefinitionBy(file: auto, call_expr: ExprId): PropertyDefinitionSite? {
    const hir = file.hir;
    const call_id = switch (hir.exprAt(call_expr).kind) { .Call c => c, else => return null };
    const call = hir.callAt(call_id);
    if (call.args.len != 3) return null;
    const name_expr = hir.skip_type_assertions(hir.id_at(call.args, 1));
    const name = switch (hir.exprAt(name_expr).kind) { .String atom => atom, else => return null };
    const descriptor = hir.skip_type_assertions(hir.id_at(call.args, 2));
    let writes_accessor = false;
    switch (hir.exprAt(descriptor).kind) {
        .Object properties => {
            let idx: u32 = 0;
            while (idx < properties.len) : (idx += 1) {
                const prop_id = properties.at(idx);
                switch (hir.runtime_property_key(prop_id)) {
                    .Name prop_name => {
                        if (file.is_known_get_or_set(prop_name)) { writes_accessor = true; break; }
                    },
                    else => {},
                }
            }
        },
        else => {},
    }
    const callee = hir.skip_type_assertions(call.callee);
    const builtin_opt = file.builtins.builtin_of_expression(callee);
    if (builtin_opt == null) return null;
    if (file.canonical_builtin_id(builtin_opt.?) != BuiltinId.ObjectDefineProperty) { return null; }
    return PropertyDefinitionSite{ object: hir.id_at(call.args, 0), name: name, writes_accessor: writes_accessor };
}
/// The literal that `object` is or is initialized with.
pub fn findLiteralHeldBy(file: auto, object_raw: ExprId): ExprId? {
    const hir = file.hir;
    const bound = file.bound;
    let object = hir.skip_type_assertions(object_raw);
    const is_ident = switch (hir.exprAt(object).kind) { .Ident => true, else => false };
    if (is_ident) {
        switch (bound.binding(object)) {
            .Symbol sym => {
                switch (bound.binding_initializer(hir, sym)) {
                    .Expression val => object = hir.skip_type_assertions(val),
                    else => {},
                }
            },
            else => {},
        }
    }
    const is_lit = switch (hir.exprAt(object).kind) { .Object, .Array => true, else => false };
    if (is_lit) return object;
    return null;
}
/// Extract all string literal elements of a written array literal expression.
pub fn textsOfWrittenList(allocator: std.mem.Allocator, file: auto, list: ExprId): std.array_list.Managed(Atom)?! {
    const hir = file.hir;
    const held_opt = findLiteralHeldBy(file, list);
    if (held_opt == null) return null;
    const elements = switch (hir.exprAt(held_opt.?).kind) { .Array elems => elems, else => return null };
    const ids = hir.ids(elements);
    let out = std.array_list.Managed(Atom).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(ids.len)?;
    for (element of ids) {
        const inner = hir.skip_type_assertions(element);
        switch (hir.exprAt(inner).kind) {
            .String text => out.append(text)?,
            else => {
                out.deinit();
                return null;
            },
        }
    }
    return out;
}
/// `for (const key of ["x", "y"])`, `["x", "y"].forEach(key => ..)`: the lists that the variables go through.
pub fn collectIteratedLists(allocator: std.mem.Allocator, file: auto, calls: []const ExprId): std.array_list.Managed(IteratedListEntry)! {
    const hir = file.hir;
    const bound = file.bound;
    let lists = std.array_list.Managed(IteratedListEntry).init(allocator);
    errdefer lists.deinit();
    const total_stmts: u32 = @intCast(hir.stmts.len);
    let stmt_id: StmtId = 0;
    while (stmt_id < total_stmts) : (stmt_id += 1) {
        switch (hir.stmtAt(stmt_id).kind) {
            .ForOf for_of => {
                if (!for_of.is_await) {
                    switch (hir.stmtAt(for_of.left).kind) {
                        .Var decls => {
                            if (decls.len > 0) {
                                const pattern = hir.varDeclAt(decls.at(0)).pat;
                                const is_ident = switch (hir.patAt(pattern).kind) { .Ident => true, else => false };
                                if (is_ident) {
                                    if (sym := bound.declared_symbol_var(pattern)) {
                                        putIteratedList(&lists, sym, for_of.expr)?;
                                    }
                                }
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    for (call_expr of calls) {
        const site = switch (hir.exprAt(call_expr).kind) { .Call c => c, else => continue };
        const call = hir.callAt(site);
        const args = hir.ids(call.args);
        if (args.len == 0) continue;
        const cb = hir.skip_type_assertions(args[0]);
        const function = switch (hir.exprAt(cb).kind) { .Fn f => f, else => continue };
        const member_opt = hir.member_key(hir.skip_type_assertions(call.callee));
        if (member_opt == null) continue;
        const member = member_opt.?;
        const is_for_each = switch (member.key) {
            .Name atom => compareBytes(file.queries.atom_bytes(atom), "forEach") == .Equal,
            else => false,
        };
        if (!is_for_each) continue;
        const fn_node = hir.fnAt(function);
        if (fn_node.params.len == 0) continue;
        const pattern = hir.paramAt(fn_node.params.at(0)).pat;
        const is_ident = switch (hir.patAt(pattern).kind) { .Ident => true, else => false };
        if (is_ident) {
            if (sym := bound.declared_symbol_param(pattern)) { putIteratedList(&lists, sym, member.object)?; }
        }
    }
    return lists;
}
fn putIteratedList(
    lists: *std.array_list.Managed(IteratedListEntry),
    symbol: SymbolId,
    list: ExprId,
)! {
    for (*entry of lists.items) {
        if (entry.symbol == symbol) { entry.list = list; return; }
    }
    lists.append(IteratedListEntry{ symbol: symbol, list: list })?;
}
fn lookupIteratedList(lists: []const IteratedListEntry, symbol: SymbolId): ExprId? {
    for (entry of lists) { if (entry.symbol == symbol) return entry.list; }
    return null;
}
/// `for (const level of ["info", "warn"]) logger[level] = ..`
pub fn addNamesFromLoops(allocator: std.mem.Allocator, file: auto, expressions: auto, laid: *LiteralNamesMap)! {
    const hir = file.hir;
    const bound = file.bound;
    let stores = std.array_list.Managed(LoopStoreTarget).init(allocator);
    defer stores.deinit();
    for (expression of expressions.of_assign()) {
        const assign = switch (hir.exprAt(expression).kind) { .Assign a => a, else => continue };
        if (assign.op != null) continue;
        const target = hir.skip_type_assertions(assign.target);
        const index_expr = switch (hir.exprAt(target).kind) { .Index idx => idx, else => continue };
        const idx_node = hir.skip_type_assertions(index_expr.index);
        const is_ident = switch (hir.exprAt(idx_node).kind) { .Ident => true, else => false };
        if (!is_ident) continue;
        const key_sym = switch (bound.binding(idx_node)) { .Symbol s => s, else => continue };
        if (literal := findLiteralHeldBy(file, index_expr.obj)) {
            const is_obj = switch (hir.exprAt(literal).kind) { .Object => true, else => false };
            if (is_obj) {
                stores.append(LoopStoreTarget{ key: key_sym, literal: literal })?;
            }
        }
    }
    if (stores.items.len == 0) return;
    let lists = collectIteratedLists(allocator, file, expressions.of_call())?;
    defer lists.deinit();
    for (store of stores.items) {
        if (list_expr := lookupIteratedList(lists.items, store.key)) {
            const texts_opt = textsOfWrittenList(allocator, file, list_expr)?;
            if (texts_val := texts_opt) {
                let texts = texts_val;
                defer texts.deinit();
                for (text of texts.items) { laid.addName(store.literal, text)?; }
            }
        }
    }
}
/// Scan all `Object.defineProperty` calls and loop assignments in `file` to collect added literal names.
pub fn computeLiteralNames(allocator: std.mem.Allocator, file: auto): LiteralNamesMap! {
    const hir = file.hir;
    const bound = file.bound;
    const expressions = file.queries.expressions_by_kind(file.file);
    let defined = LiteralNamesMap.init(allocator);
    errdefer defined.~init();
    let defined_otherwise = std.array_list.Managed(DefinedOtherwiseKey).init(allocator);
    defer defined_otherwise.deinit();
    for (call_expr of expressions.of_call()) {
        const def_opt = findDefinitionBy(file, call_expr);
        if (def_opt == null) continue;
        const def_site = def_opt.?;
        let object = hir.skip_type_assertions(def_site.object);
        const is_ident = switch (hir.exprAt(object).kind) { .Ident => true, else => false };
        if (is_ident) {
            switch (bound.binding(object)) {
                .Symbol sym => {
                    switch (bound.binding_initializer(hir, sym)) {
                        .Expression val => object = hir.skip_type_assertions(val),
                        else => {},
                    }
                },
                else => {},
            }
        }
        const is_obj = switch (hir.exprAt(object).kind) { .Object => true, else => false };
        if (!is_obj) continue;
        if (!def_site.writes_accessor) {
            defined_otherwise.append(DefinedOtherwiseKey{ literal: object, name: def_site.name })?;
            continue;
        }
        defined.addName(object, def_site.name)?;
    }
    defined.removeWhere(defined_otherwise.items);
    addNamesFromLoops(allocator, file, expressions, &defined)?;
    return move defined;
}
/// Find an untyped layout for `literal` when accessor definitions or loop writes add properties to it.
pub fn findLayoutOfAddedNames(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId?! {
    if (file.layouts.names_on_literals == null) {
        file.layouts.names_on_literals = computeLiteralNames(allocator, file)?;
    }
    const laid_map = &file.layouts.names_on_literals.?;
    const names_opt = laid_map.getNames(literal);
    if (names_opt == null) return null;
    let names_copy = std.array_list.Managed(Atom).init(allocator);
    defer names_copy.deinit();
    names_copy.appendSlice(names_opt.?)?;
    let members = collectLiteralMembers(allocator, file, literal)?;
    defer members.~init();
    let laid = MemberList.init(allocator);
    defer laid.~init();
    if (ty := file.queries.expression_type_opt(literal)) { collectNamesListedBy(allocator, file, ty, &laid)?; }
    for (atom of names_copy.items) {
        const key = file.name_key(atom);
        if (file.find_element_index(key) == null) { laid.push(key, .Field)?; }
    }
    for (entry of laid.items.items) {
        if (!members.containsKey(entry.key)) { members.push(entry.key, entry.kind)?; }
    }
    return untypedLayoutMadeAt(allocator, file, members.items.items, literal)?;
}
/// Find an untyped layout for an object literal with spread properties when the checker lists no members.
pub fn findLayoutOfCopiedNames(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId?! {
    const hir = file.hir;
    const properties = switch (hir.exprAt(literal).kind) { .Object props => props, else => return null };
    let copied = MemberList.init(allocator);
    defer copied.~init();
    let holds_spread = false;
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const prop = hir.propAt(properties.at(idx));
        if (prop.kind == .Spread) {
            holds_spread = true;
            collectNamesCopiedFromLiteral(allocator, file, prop.value, &copied)?;
        }
    }
    if (!holds_spread) return null;
    const ty_opt = file.queries.expression_type_opt(literal);
    if (ty_opt == null) return null;
    if (listed := file.queries.listed_members_opt(ty_opt.?)) { if (listed.len > 0) return null; }
    let members = collectLiteralMembers(allocator, file, literal)?;
    defer members.~init();
    if (members.isEmpty()) return null;
    if (copied.isEmpty()) { file.layouts.literals_opened_at_once.put(literal, undefined)?; }
    return untypedLayoutMadeAt(allocator, file, members.items.items, literal)?;
}
/// True when `literal` had an opaque spread and must be opened at creation time.
pub fn isOpenedAtOnce(file: auto, literal: ExprId): bool {
    return file.layouts.literals_opened_at_once.contains(literal);
}
/// Determine the `LayoutId` for object literal `literal`, chaining contextual, assigned, added, enclosing-list, copied, checked, and untyped strategies.
pub fn literalLayout(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId! {
    if (existing := file.layouts.literals.get(literal)) { return existing; }
    const first = file.find_first_namespace_literal(literal);
    const is_first_in_progress = first != literal
        && containsExprId(file.layouts.literals_in_progress.items, first);
    file.layouts.literals_in_progress.append(literal)?;
    if (first != literal && !is_first_in_progress) {
        const layout = literalLayout(allocator, file, first)?;
        file.layouts.literals_in_progress.items.len -= 1;
        file.layouts.literals.put(literal, layout)?;
        return layout;
    }
    let chosen: LayoutId? = findContextualLayout(allocator, file, literal)?;
    if (chosen == null) chosen = findLayoutOfAssignedNames(allocator, file, literal)?;
    if (chosen == null) chosen = findLayoutOfAddedNames(allocator, file, literal)?;
    if (chosen == null) chosen = findLayoutOfEnclosingList(allocator, file, literal)?;
    if (chosen == null) chosen = findLayoutOfCopiedNames(allocator, file, literal)?;
    if (chosen == null) chosen = findCheckedLayout(allocator, file, literal)?;
    let layout = LayoutId.fromRaw(0);
    if (found := chosen) layout = found; else {
        let members = collectLiteralMembers(allocator, file, literal)?;
        defer members.~init();
        layout = untypedLayout(allocator, file, members.items.items)?;
    }
    file.layouts.literals_in_progress.items.len -= 1;
    if (!is_first_in_progress) file.layouts.literals.put(literal, layout)?;
    return layout;
}
fn containsExprId(items: []const ExprId, target: ExprId): bool {
    for (item of items) { if (item == target) return true; }
    return false;
}
/// Assign a deterministic `LayoutId` number to an object type `ty`.
pub fn numberObjectType(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, literal: ExprId?, origin_opt: ObjectOrigin?): LayoutId?! {
    const members_opt = file.queries.listed_members_opt(ty);
    if (members_opt == null) return null;
    const summary = describeNames(allocator, file, ty, members_opt.?)?;
    const origin = origin_opt ?? file.queries.object_origin(ty);
    let home_of_functions: FileId? = null;
    if (expression := literal) {
        if (literalWritesFunctionsAlone(file.hir, expression)) { home_of_functions = file.file; }
    } else {
        switch (origin) {
            .ObjectLiteral lit => {
                if (literalWritesFunctionsAlone(file.queries.files().hir(lit.file), lit.expression)) {
                    home_of_functions = lit.file;
                }
            },
            else => {},
        }
    }
    let identity = summary.identity;
    if (home := home_of_functions) { if (!summary.is_empty) identity = mixIdentityWithFile(identity, home); }
    let final_origin = ObjectOrigin.Computed;
    if (!summary.is_empty) final_origin = ObjectOrigin.Computed; else if (expression := literal) {
        final_origin = ObjectOrigin{
            ObjectLiteral: .{ file: file.file, expression: expression },
        };
    } else {
        switch (origin) { .ObjectLiteral => final_origin = origin, else => final_origin = ObjectOrigin.Computed }
    }
    return file.fragment.number_layout(LayoutKey{
        ObjectType: ir_keys.ObjectTypeKey{ origin: final_origin, instantiation: identity },
    });
}
/// Task-memoized wrapper around `numberObjectType` when no literal override is passed.
pub fn numberObjectTypeOnceInTask(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, origin: ObjectOrigin?): LayoutId?! {
    if (known := file.find_number_of_object_type(ty)) { return known; }
    const unstable_answers = file.queries.count_unstable_answers();
    const layout = numberObjectType(allocator, file, ty, null, origin)?;
    if (file.queries.count_unstable_answers() == unstable_answers) { file.keep_number_of_object_type(ty, layout); }
    return layout;
}
/// Declare an object type layout, link its supertypes and library conversions, and register `ty` as a source type.
pub fn declareObjectType(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, literal: ExprId?, origin_opt: ObjectOrigin?): LayoutId?! {
    let layout_opt: LayoutId? = null;
    if (literal != null) layout_opt = numberObjectType(allocator, file, ty, literal, origin_opt)?; else {
        layout_opt = numberObjectTypeOnceInTask(allocator, file, ty, origin_opt)?;
    }
    if (layout_opt == null) return null;
    const layout = layout_opt.?;
    file.fragment.name_layout(layout);
    if (file.layouts.is_growing(layout) || !file.layouts.add_source_type(layout, ty)) { return layout; }
    if (growsWithoutEnd(allocator, file, ty)?) { file.layouts.mark_growing(layout); return layout; }
    if (listed := file.layouts.stored_listed_fields(layout)) {
        if (listed.is_known) {
            if (members := file.queries.listed_members_opt(ty)) {
                const sorted = sortListedFields(allocator, file, ty, members)?;
                listed.addType(ty, sorted)?;
            }
        }
    }
    const origin = origin_opt ?? file.queries.object_origin(ty);
    switch (origin) {
        .Symbol interface_sym => {
            if (bases := file.queries.declared_base_types_opt(interface_sym)) {
                for (base of bases) {
                    const ext_opt = objectTypeLayout(allocator, file, base)?;
                    if (ext_layout := ext_opt) {
                        if (!ext_layout.eql(layout)) { file.fragment.add_supertype(layout, ext_layout); }
                    }
                }
            }
        },
        else => {},
    }
    if (file.is_program_source()) {
        for (decl_id of file.queries.library_declarations_of_type(ty)) {
            const key = LayoutKey{ Library: decl_id };
            const made = file.fragment.declare_layout(key);
            file.add_conversion(made, layout);
        }
    }
    return layout;
}
/// Resolve the object type layout for `ty`, redirecting local object literals to `literalLayout`.
pub fn findObjectTypeLayout(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId): LayoutId?! {
    const shape_opt = file.queries.type_shape_opt(ty);
    if (shape_opt == null) return null;
    const is_obj = switch (shape_opt.?.kind) { .Object => true, else => false };
    if (!is_obj || file.is_dictionary_type(ty)) { return null; }
    const origin = file.queries.object_origin(ty);
    switch (origin) {
        .ObjectLiteral lit => {
            if (lit.file == file.file) {
                const is_obj_expr = switch (file.hir.exprAt(lit.expression).kind) { .Object => true, else => false };
                if (is_obj_expr && !containsExprId(file.layouts.literals_in_progress.items, lit.expression)) {
                    return literalLayout(allocator, file, lit.expression)?;
                }
            }
        },
        else => {},
    }
    return declareObjectType(allocator, file, ty, null, origin)?;
}
/// Locate the source file and byte offset declaring `ty`.
pub fn findDeclaration(file: auto, ty: CheckerTypeId, origin_opt: ObjectOrigin?): DeclarationSite? {
    const files = file.queries.files();
    const origin = origin_opt ?? file.queries.object_origin(ty);
    switch (origin) {
        .Symbol => return file.queries.type_name_site(ty),
        .TypeLiteral tl => return DeclarationSite{ home: tl.file, position: files.hir(tl.file).typeAt(tl.node).pos },
        .MappedType mt => return DeclarationSite{ home: mt.file, position: files.hir(mt.file).typeAt(mt.node).pos },
        .ObjectLiteral lit => return DeclarationSite{ home: lit.file, position: files.hir(lit.file).exprAt(lit.expression).pos },
        .Computed => return null,
    }
}
/// Unite a slice of `DeclaredType` positions into a single union type and combined `PositionFlags`.
pub fn uniteAllPositions(allocator: std.mem.Allocator, file: auto, said: []const DeclaredType): DeclaredType?! {
    if (said.len == 0) return null;
    const first = said[0];
    let all_equal = true;
    let idx: usize = 1;
    while (idx < said.len) : (idx += 1) {
        if (!declaredTypeEqual(said[idx], first)) { all_equal = false; break; }
    }
    if (all_equal) return first;
    let flags_raw: u32 = first.flags.raw;
    let in_any_raw: u32 = first.flags.raw;
    idx = 1;
    while (idx < said.len) : (idx += 1) {
        flags_raw = flags_raw & said[idx].flags.raw;
        in_any_raw = in_any_raw | said[idx].flags.raw;
    }
    if ((in_any_raw & PositionFlags.IS_EXPECTED.raw) != 0) {
        flags_raw = flags_raw | PositionFlags.IS_EXPECTED.raw;
    }
    let type_ids = std.array_list.Managed(TypeId).init(allocator);
    defer type_ids.deinit();
    type_ids.ensureTotalCapacity(said.len)?;
    let first_site: ir_ids.TypeSiteId? = null;
    for (entry of said) {
        type_ids.append(entry.ty)?;
        if (first_site == null && entry.site != null) first_site = entry.site;
    }
    return DeclaredType{
        ty: file.fragment.types.unionAll(type_ids.items),
        site: first_site,
        flags: PositionFlags.fromRaw(flags_raw),
    };
}
fn declaredTypeEqual(a: DeclaredType, b: DeclaredType): bool {
    if (!a.ty.eql(b.ty)) return false;
    if (a.flags.raw != b.flags.raw) return false;
    if (sa := a.site) { if (sb := b.site) return sa.eql(sb); return false; }
    return b.site == null;
}
/// When `literal` is an element of an array literal whose inferred element type is another literal in this file, reuse its layout.
pub fn findLayoutOfEnclosingList(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId?! {
    const list = switch (file.bound.parent_of_expr(literal)) { .Expr e => e, else => return null };
    const is_array = switch (file.hir.exprAt(list).kind) { .Array => true, else => false };
    if (!is_array) return null;
    const list_type_opt = file.queries.expression_type_opt(list);
    if (list_type_opt == null) return null;
    const element_opt = file.find_array_element_type(list_type_opt.?);
    if (element_opt == null) return null;
    const element = element_opt.?;
    switch (file.queries.object_origin(element)) {
        .ObjectLiteral lit => {
            if (lit.file != file.file || lit.expression == literal) return null;
            return objectTypeLayout(allocator, file, element)?;
        },
        else => return null,
    }
}
/// Fall back to the checker's expression type for `literal`.
pub fn findCheckedLayout(allocator: std.mem.Allocator, file: auto, literal: ExprId): LayoutId?! {
    const ty_opt = file.queries.expression_type_opt(literal);
    if (ty_opt == null) return null;
    const ty = ty_opt.?;
    const origin = ObjectOrigin{
        ObjectLiteral: .{ file: file.file, expression: literal },
    };
    let has_names = false;
    if (members := file.queries.listed_members_opt(ty)) { has_names = members.len > 0; }
    let found: ObjectOrigin? = null;
    if (has_names) found = file.queries.object_origin(ty);
    if (f := found) {
        if (!f.eql(origin)) {
            const layout_opt = objectTypeLayout(allocator, file, ty)?;
            if (layout := layout_opt) return layout;
        }
    }
    return declareObjectType(allocator, file, ty, literal, found)?;
}
/// True when `mention` is only used to read a member (without calling it), as RHS of `in`, or in a non-rest object destructuring.
pub fn reachesMemberAlone(hir: auto, bound: auto, mention: ExprId): bool {
    switch (bound.parent_of_expr(mention)) {
        .Expr user => {
            switch (hir.exprAt(user).kind) {
                .Dot dot => return dot.obj == mention && !isCalled(hir, bound, user),
                .Index idx => return idx.obj == mention && !isCalled(hir, bound, user),
                .Binary bin => return bin.is_in_op() && bin.right == mention,
                else => return false,
            }
        },
        .VarInit decl_id => {
            switch (hir.patAt(hir.varDeclAt(decl_id).pat).kind) {
                .Object members => {
                    let i: u32 = 0;
                    while (i < members.len) : (i += 1) {
                        if (hir.objPatPropAt(members.at(i)).is_rest) return false;
                    }
                    return true;
                },
                else => return false,
            }
        },
        else => return false,
    }
}
/// True when `callee_raw` (unwrapping type assertions) is directly invoked as a call or tagged template.
pub fn isCalled(hir: auto, bound: auto, callee_raw: ExprId): bool {
    let callee = callee_raw;
    while (true) {
        const user = switch (bound.parent_of_expr(callee)) { .Expr u => u, else => return false };
        if (hir.type_assertion_operand(user) == null) {
            switch (hir.exprAt(user).kind) {
                .Call call_id => return hir.callAt(call_id).callee == callee,
                .TaggedTemplate => return true,
                else => return false,
            }
        }
        callee = user;
    }
}
/// Compute the declared source order of `listed` fields for `ty` using `creation_places`.
pub fn findDeclaredOrder(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, listed: []const SortedMember): std.array_list.Managed(u32)! {
    const places = file.queries.creation_places(ty);
    let source_places = std.array_list.Managed(u32).init(allocator);
    defer source_places.deinit();
    source_places.ensureTotalCapacity(listed.len)?;
    for (entry of listed) {
        const number = entry.member.property_index;
        const idx: usize = @intCast(number);
        const place = if (idx < places.len) places[idx] else number;
        source_places.append(place)?;
    }
    return orderFieldsByPlaces(allocator, source_places.items);
}
/// Return field indices sorted by `source_places`, or an empty list if already in non-decreasing order.
pub fn orderFieldsByPlaces(allocator: std.mem.Allocator, source_places: []const u32): std.array_list.Managed(u32)! {
    let order = std.array_list.Managed(u32).init(allocator);
    errdefer order.deinit();
    let already_sorted = true;
    let i: usize = 1;
    while (i < source_places.len) : (i += 1) {
        if (source_places[i - 1] > source_places[i]) { already_sorted = false; break; }
    }
    if (already_sorted) return order;
    order.ensureTotalCapacity(source_places.len)?;
    let idx: u32 = 0;
    const total: u32 = @intCast(source_places.len);
    while (idx < total) : (idx += 1) { order.append(idx)?; }
    let gap: usize = order.items.len / 2;
    while (gap > 0) : (gap /= 2) {
        let k: usize = gap;
        while (k < order.items.len) : (k += 1) {
            const temp = order.items[k];
            const temp_place = source_places[usize(temp)];
            let j: usize = k;
            while (j >= gap && source_places[usize(order.items[j - gap])] > temp_place) : (j -= gap) {
                order.items[j] = order.items[j - gap];
            }
            order.items[j] = temp;
        }
    }
    return order;
}
/// Self-test mirroring Rust `tests::order_is_known_of_the_list_that_was_put_in_order`.
pub fn runObjectTypesSelfTests(allocator: std.mem.Allocator)! {
    const member = ListedMember{
        name: MemberName{ String: 1 },
        kind: .Field,
        is_optional: false,
        property_index: 0,
    };
    const list: [1]ListedMember = [member];
    const other_list: [1]ListedMember = [member];
    const sorted: [1]SortedMember = [SortedMember{
        name: FieldName{ Text: 1 },
        member: member,
    }];
    const ty: CheckerTypeId = 3;
    const other_type: CheckerTypeId = 4;
    let orders = KnownOrders.init(allocator);
    defer orders.~init();
    std.debug.assert(orders.find(ty, list[0..1]) == null);
    orders.keep(ty, list[0..1], sorted[0..1])?;
    std.debug.assert(orders.find(ty, list[0..1]) != null);
    std.debug.assert(orders.find(ty, other_list[0..1]) == null);
    std.debug.assert(orders.find(other_type, list[0..1]) == null);
}
