// Source: bun-v1.5.0 src/aot/lower/layouts/own_fields.rs | Eco: decouple

pub const MemberId = u32;
pub const PropertyKeyId = u32;

pub struct FieldFlags {
    bits: u32,
    static fn empty(): FieldFlags { return FieldFlags{ bits: 0 }; }
    static fn is_brand_bit(): u32 { return 1 << 0; }
    static fn is_private_bit(): u32 { return 1 << 1; }
    static fn is_hidden_bit(): u32 { return 1 << 2; }
    static fn is_required_bit(): u32 { return 1 << 3; }
    fn contains(mask: u32): bool { return (_.bits & mask) == mask; }
}

pub struct Field {
    key: PropertyKeyId?,
    flags: FieldFlags,
    static fn empty(): Field { return Field{ key: null, flags: FieldFlags.empty() }; }
}

pub struct AccessorStorage { member: MemberId, field_index: u32 }

fn sort_key_indices(fields: []const Field, indices: []u32) {
    let i: usize = 1;
    while (i < indices.len) : (i += 1) {
        const cur = indices[i];
        const cur_key: u64 = if (k := fields[cur].key) @as(u64, k) + 1 else 0;
        let j: usize = i;
        while (j > 0) {
            const prev = indices[j - 1];
            const prev_key: u64 = if (k := fields[prev].key) @as(u64, k) + 1 else 0;
            if (prev_key <= cur_key) break;
            indices[j] = prev;
            j -= 1;
        }
        indices[j] = cur;
    }
}

fn sort_accessor_storages(storages: []AccessorStorage) {
    let i: usize = 1;
    while (i < storages.len) : (i += 1) {
        const cur = storages[i];
        let j: usize = i;
        while (j > 0) {
            if (storages[j - 1].member <= cur.member) break;
            storages[j] = storages[j - 1];
            j -= 1;
        }
        storages[j] = cur;
    }
}

pub struct OwnFields {
    allocator: std.mem.Allocator,
    fields: std.array_list.Managed(Field),
    fields_by_key: std.array_list.Managed(u32),
    first_by_key: std.AutoHashMap(PropertyKeyId, u32),
    accessor_storages: std.array_list.Managed(AccessorStorage),
    brand_field: u32?,

    static fn init(allocator: std.mem.Allocator): OwnFields {
        return OwnFields{
            allocator: allocator,
            fields: std.array_list.Managed(Field).init(allocator),
            fields_by_key: std.array_list.Managed(u32).init(allocator),
            first_by_key: std.AutoHashMap(PropertyKeyId, u32).init(allocator),
            accessor_storages: std.array_list.Managed(AccessorStorage).init(allocator),
            brand_field: null,
        };
    }

    ~init() {
        _.fields.deinit();
        _.fields_by_key.deinit();
        _.first_by_key.deinit();
        _.accessor_storages.deinit();
    }

    fn add(*_, field: Field): u32! {
        std.debug.assert(_.fields_by_key.items.len == 0);
        const index: u32 = @intCast(_.fields.items.len);
        if (field.flags.contains(FieldFlags.is_brand_bit())) {
            std.debug.assert(_.brand_field == null);
            _.brand_field = index;
        }
        if (key := field.key) {
            if (_.first_by_key.count() > 0 && !_.first_by_key.contains(key)) {
                _.first_by_key.put(key, index)?;
            }
        }
        _.fields.append(field)?;
        return index;
    }

    fn add_accessor_storage(*_, member: MemberId, field: Field)! {
        std.debug.assert(field.flags.contains(FieldFlags.is_private_bit()));
        const index = _.add(field)?;
        _.accessor_storages.append(AccessorStorage{ member: member, field_index: index })?;
    }

    fn replace(*_, index: u32, field: Field) {
        std.debug.assert(_.fields.items[index].key == field.key);
        _.fields.items[index] = field;
    }

    fn find_unindexed(*_, key: PropertyKeyId): (u32?)! {
        const FEW: usize = 16;
        if (_.fields.items.len <= FEW) {
            let idx: usize = 0;
            while (idx < _.fields.items.len) : (idx += 1) {
                if (_.fields.items[idx].key == key) return @intCast(idx);
            }
            return null;
        }
        if (_.first_by_key.count() == 0) {
            let idx: usize = 0;
            while (idx < _.fields.items.len) : (idx += 1) {
                if (field_key := _.fields.items[idx].key) {
                    if (!_.first_by_key.contains(field_key)) _.first_by_key.put(field_key, @intCast(idx))?;
                }
            }
        }
        return _.first_by_key.get(key);
    }

    fn finish(*_)! {
        _.first_by_key.clearAndFree();
        _.fields_by_key.clearRetainingCapacity();
        let idx: u32 = 0;
        const count: u32 = @intCast(_.fields.items.len);
        while (idx < count) : (idx += 1) {
            if (_.fields.items[idx].key != null) _.fields_by_key.append(idx)?;
        }
        sort_key_indices(_.fields.items, _.fields_by_key.items);
        if (_.fields_by_key.items.len > 1) {
            let i: usize = 1;
            while (i < _.fields_by_key.items.len) : (i += 1) {
                const left = _.fields_by_key.items[i - 1];
                const right = _.fields_by_key.items[i];
                std.debug.assert(_.fields.items[left].key != _.fields.items[right].key);
            }
        }
        sort_accessor_storages(_.accessor_storages.items);
    }

    fn find(key: PropertyKeyId): u32? {
        const by_key = _.fields_by_key.items;
        let low: usize = 0;
        let high: usize = by_key.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const field_idx = by_key[mid];
            const mid_key = _.fields.items[field_idx].key.?;
            if (mid_key == key) return field_idx;
            if (mid_key < key) low = mid + 1 else high = mid;
        }
        return null;
    }

    fn find_accessor_storage(member: MemberId): u32? {
        const storages = _.accessor_storages.items;
        let low: usize = 0;
        let high: usize = storages.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const cur = storages[mid].member;
            if (cur == member) return storages[mid].field_index;
            if (cur < member) low = mid + 1 else high = mid;
        }
        return null;
    }

    fn brand(): u32? { return _.brand_field; }
    fn get(*_, field_idx: u32): *const Field { return &_.fields.items[field_idx]; }
    fn as_slice(): []const Field { return _.fields.items; }
}
