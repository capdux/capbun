// Source: bun-v1.5.0 src/aot/ir/strings.rs | Eco: standalone

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";
import name_class from "./name_class.cp";
import parallel from "./parallel.cp";
import wtf8 from "./wtf8.cp";

pub const BuiltinName = builtins_id.BuiltinName;
pub const NameClass = gen.NameClass;
pub const StringId = ids.StringId;
pub const InParallel = parallel.InParallel;

const CLASS_BITS: u32 = 4;

fn findBuiltinName(hash: u64, bytes: []const u8): BuiltinName? {
    * = hash;
    return builtins_table.findName(bytes);
}

struct NameFacts {
    bits: u32,

    static fn zero(): NameFacts {
        return NameFacts{ bits: 0 };
    }

    static fn new(cls: NameClass, builtin_opt: BuiltinName?): NameFacts {
        const builtin_val: u32 = if (name := builtin_opt) name.index + 1 else 0;
        return NameFacts{
            bits: (builtin_val << @intCast(CLASS_BITS)) | cls.toWire(),
        };
    }

    fn nameClass(): NameClass {
        const mask: u32 = (@as(u32, 1) << @intCast(CLASS_BITS)) - 1;
        return NameClass.ALL[@as(usize, _.bits & mask)];
    }

    fn builtin(): BuiltinName? {
        const shifted = _.bits >> @intCast(CLASS_BITS);
        if (shifted == 0) return null;
        return BuiltinName{ index: shifted - 1 };
    }
}

fn endOf(bytes: []const u8): u32 {
    std.debug.assert(bytes.len <= std.math.maxInt(u32));
    return @intCast(bytes.len);
}

fn isAllAsciiBytes(bytes: []const u8): bool {
    for (b of bytes) {
        if ((b & 0x80) != 0) return false;
    }
    return true;
}

pub struct StringIdIter {
    index: usize,
    count: usize,

    fn len(): usize {
        return _.count - _.index;
    }

    fn next(*_): StringId? {
        if (_.index >= _.count) return null;
        const id = StringId.new(_.index);
        _.index += 1;
        return id;
    }
}

pub struct StringRange {
    start: usize,
    end: usize,
}

pub struct StringSourceRef {
    table: *const StringTable,
    id: StringId,
}

pub struct StringTable {
    allocator: std.mem.Allocator,
    bytes: std.array_list.Managed(u8),
    ends: std.array_list.Managed(u32),
    hashes: std.array_list.Managed(u64),
    name_facts: std.array_list.Managed(NameFacts),
    buckets: std.AutoHashMap(u64, std.array_list.Managed(StringId)),

    static fn init(allocator: std.mem.Allocator): StringTable {
        return StringTable{
            allocator: allocator,
            bytes: std.array_list.Managed(u8).init(allocator),
            ends: std.array_list.Managed(u32).init(allocator),
            hashes: std.array_list.Managed(u64).init(allocator),
            name_facts: std.array_list.Managed(NameFacts).init(allocator),
            buckets: std.AutoHashMap(u64, std.array_list.Managed(StringId)).init(allocator),
        };
    }

    ~init() {
        let it = _.buckets.valueIterator();
        while (bucket := it.next()) {
            bucket.deinit();
        }
        _.buckets.deinit();
        _.name_facts.deinit();
        _.hashes.deinit();
        _.ends.deinit();
        _.bytes.deinit();
    }

    static fn hashOf(bytes: []const u8): u64 {
        return std.hash.Wyhash.hash(0, bytes);
    }

    fn insertHashEntry(*_, hash_val: u64, id: StringId)! {
        const gop = _.buckets.getOrPut(hash_val)?;
        if (!gop.found_existing) {
            gop.value_ptr.* = std.array_list.Managed(StringId).init(_.allocator);
        }
        gop.value_ptr.append(id)?;
    }

    fn removeHashEntry(*_, hash_val: u64, id: StringId) {
        if (bucket := _.buckets.getPtr(hash_val)) {
            let i: usize = 0;
            while (i < bucket.items.len) : (i += 1) {
                if (bucket.items[i].toWord() == id.toWord()) {
                    * = bucket.swapRemove(i);
                    break;
                }
            }
        }
    }

    static fn ofDistinctStrings(
        allocator: std.mem.Allocator,
        count: usize,
        ctx: auto,
        comptime string_at: fn (@TypeOf(ctx), usize): StringSourceRef,
        in_parallel: InParallel,
    ): (StringTable)! {
        const STRINGS_IN_A_TASK: usize = 2048;
        let table = StringTable.init(allocator);
        errdefer table.~init();
        table.ends.resize(count)?;
        table.hashes.resize(count)?;
        table.name_facts.resize(count)?;

        const MetaTask = struct {
            first: usize,
            ends: []u32,
            hashes: []u64,
            name_facts: []NameFacts,
        };
        let meta_tasks = std.array_list.Managed(MetaTask).init(allocator);
        defer meta_tasks.deinit();
        let pos: usize = 0;
        while (pos < count) : (pos += STRINGS_IN_A_TASK) {
            const end_idx = @min(pos + STRINGS_IN_A_TASK, count);
            meta_tasks.append(MetaTask{
                first: pos,
                ends: table.ends.items[pos..end_idx],
                hashes: table.hashes.items[pos..end_idx],
                name_facts: table.name_facts.items[pos..end_idx],
            })?;
        }
        const MetaWorker = struct {
            ctx: @TypeOf(ctx),
            fn run(w: @This(), task: *MetaTask) {
                let offset: usize = 0;
                while (offset < task.ends.len) : (offset += 1) {
                    const src = string_at(w.ctx, task.first + offset);
                    task.ends[offset] = endOf(src.table.get(src.id));
                    task.hashes[offset] = src.table.hash(src.id);
                    task.name_facts[offset] = src.table.name_facts.items[src.id.index()];
                }
            }
        };
        parallel.forEachMut(MetaTask, meta_tasks.items, in_parallel, MetaWorker{ ctx: ctx }, MetaWorker.run);

        let running_end: u32 = 0;
        for (*length of table.ends.items) {
            const sum = @addWithOverflow(running_end, length.*);
            if (sum[1] != 0) @panic("the strings of a program fit 32 bits");
            running_end = sum[0];
            length.* = running_end;
        }
        table.bytes.resize(@as(usize, running_end))?;

        const CopyTask = struct {
            first: usize,
            ends: []const u32,
            first_byte: u32,
            bytes: []u8,
        };
        let copy_tasks = std.array_list.Managed(CopyTask).init(allocator);
        defer copy_tasks.deinit();
        let start_byte: u32 = 0;
        let rest_bytes: []u8 = table.bytes.items;
        pos = 0;
        while (pos < count) : (pos += STRINGS_IN_A_TASK) {
            const end_idx = @min(pos + STRINGS_IN_A_TASK, count);
            const ends_slice = table.ends.items[pos..end_idx];
            const chunk_end = ends_slice[ends_slice.len - 1];
            const byte_len: usize = @as(usize, chunk_end - start_byte);
            const dest = rest_bytes[0..byte_len];
            rest_bytes = rest_bytes[byte_len..];
            copy_tasks.append(CopyTask{
                first: pos,
                ends: ends_slice,
                first_byte: start_byte,
                bytes: dest,
            })?;
            start_byte = chunk_end;
        }
        const CopyWorker = struct {
            ctx: @TypeOf(ctx),
            fn run(w: @This(), task: *CopyTask) {
                let start: usize = 0;
                let offset: usize = 0;
                while (offset < task.ends.len) : (offset += 1) {
                    const end_pos: usize = @as(usize, task.ends[offset] - task.first_byte);
                    const src = string_at(w.ctx, task.first + offset);
                    @memcpy(task.bytes[start..end_pos], src.table.get(src.id));
                    start = end_pos;
                }
            }
        };
        parallel.forEachMut(CopyTask, copy_tasks.items, in_parallel, CopyWorker{ ctx: ctx }, CopyWorker.run);

        let idx: usize = 0;
        while (idx < table.hashes.items.len) : (idx += 1) {
            const id = StringId.new(idx);
            const h = table.hashes.items[idx];
            std.debug.assert(table.findHashed(h, table.get(id)) == null);
            table.insertHashEntry(h, id)?;
        }
        return move table;
    }

    fn intern(*_, bytes: []const u8): (StringId)! {
        const h = StringTable.hashOf(bytes);
        if (id := _.findHashed(h, bytes)) return id;
        if (isAllAsciiBytes(bytes)) return _.addHashed(h, bytes)?;
        const joined_opt = wtf8.joinSurrogatePairs(_.allocator, bytes)?;
        if (joined := joined_opt) {
            let owned = move joined;
            defer owned.deinit();
            const jh = StringTable.hashOf(owned.items);
            if (id := _.findHashed(jh, owned.items)) return id;
            return _.addHashed(jh, owned.items)?;
        }
        return _.addHashed(h, bytes)?;
    }

    fn addHashed(*_, hash_val: u64, bytes: []const u8): (StringId)! {
        const id = StringId.new(_.len());
        _.bytes.appendSlice(bytes)?;
        _.ends.append(endOf(_.bytes.items))?;
        _.hashes.append(hash_val)?;
        const facts = NameFacts.new(name_class.classifyName(bytes), findBuiltinName(hash_val, bytes));
        _.name_facts.append(facts)?;
        _.insertHashEntry(hash_val, id)?;
        return id;
    }

    fn internStringOf(*_, other: *const StringTable, str_id: StringId): (StringId)! {
        const h = other.hash(str_id);
        const bytes = other.get(str_id);
        if (id := _.findHashed(h, bytes)) return id;
        const id = StringId.new(_.len());
        _.bytes.appendSlice(bytes)?;
        _.ends.append(endOf(_.bytes.items))?;
        _.hashes.append(h)?;
        _.name_facts.append(other.name_facts.items[str_id.index()])?;
        _.insertHashEntry(h, id)?;
        return id;
    }

    fn findStringOf(other: *const StringTable, str_id: StringId): StringId? {
        return _.findHashed(other.hash(str_id), other.get(str_id));
    }

    fn truncate(*_, length: usize) {
        if (_.len() <= length) return;
        let index = length;
        while (index < _.hashes.items.len) : (index += 1) {
            _.removeHashEntry(_.hashes.items[index], StringId.new(index));
        }
        _.bytes.shrinkRetainingCapacity(_.startOf(length));
        _.ends.shrinkRetainingCapacity(length);
        _.hashes.shrinkRetainingCapacity(length);
        _.name_facts.shrinkRetainingCapacity(length);
    }

    fn find(bytes: []const u8): StringId? {
        return _.findHashed(StringTable.hashOf(bytes), bytes);
    }

    fn get(id: StringId): []const u8 {
        const index = id.index();
        return _.bytes.items[_.startOf(index)..@as(usize, _.ends.items[index])];
    }

    fn startOf(index: usize): usize {
        if (index == 0) return 0;
        return @as(usize, _.ends.items[index - 1]);
    }

    fn hash(id: StringId): u64 {
        return _.hashes.items[id.index()];
    }

    fn nameClass(id: StringId): NameClass {
        return _.name_facts.items[id.index()].nameClass();
    }

    fn builtinName(id: StringId): BuiltinName? {
        return _.name_facts.items[id.index()].builtin();
    }

    fn len(): usize {
        return _.ends.items.len;
    }

    fn isEmpty(): bool {
        return _.len() == 0;
    }

    fn byteLen(): usize {
        return _.bytes.items.len;
    }

    fn allBytes(): []const u8 {
        return _.bytes.items;
    }

    fn bytesOf(range: StringRange): []const u8 {
        return _.bytes.items[_.startOf(range.start).._.startOf(range.end)];
    }

    fn idsIter(): StringIdIter {
        return StringIdIter{ index: 0, count: _.len() };
    }

    fn findHashed(hash_val: u64, bytes: []const u8): StringId? {
        if (bucket := _.buckets.get(hash_val)) {
            for (id of bucket.items) {
                if (std.mem.eql(u8, _.get(id), bytes)) return id;
            }
        }
        return null;
    }
}

pub fn runStringTableSelfTests(allocator: std.mem.Allocator)! {
    const written: [5]string = [ "length", "", "a name", "12", "then" ];
    let length: usize = 0;
    while (length <= written.len + 1) : (length += 1) {
        const kept_len = @min(length, written.len);
        let table = StringTable.init(allocator);
        defer table.~init();
        for (bytes of written) {
            * = table.intern(bytes)?;
        }
        table.truncate(length);
        std.debug.assert(table.len() == kept_len);
        let cut_idx = kept_len;
        while (cut_idx < written.len) : (cut_idx += 1) {
            std.debug.assert(table.find(written[cut_idx]) == null);
        }
    }
}
