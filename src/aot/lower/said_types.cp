// Source: bun-v1.5.0 src/aot/lower/said_types.rs | Eco: decouple

pub const CheckerTypeId = u32;
pub const FileId = u32;
pub const TypeIdentity = [2]u64;
pub const ObjectTypeKey = u64;

const SHARDS: usize = 64;

pub struct TypeCheckKey { ty: CheckerTypeId, is_checked: bool }
pub struct SaidKey { names: TypeIdentity, object_key: ObjectTypeKey }

const LeastFiles = std.AutoHashMap(TypeCheckKey, FileId);
const LeastFilesOfKeys = std.AutoHashMap(SaidKey, FileId);

pub struct TypeShard { mutex: std.Thread.Mutex, map: LeastFiles }
pub struct KeyShard { mutex: std.Thread.Mutex, map: LeastFilesOfKeys }

pub struct SaidTypes {
    shards: [SHARDS]TypeShard,
    keys: [SHARDS]KeyShard,

    static fn init(allocator: std.mem.Allocator): SaidTypes {
        let out: SaidTypes = undefined;
        let i: usize = 0;
        while (i < SHARDS) : (i += 1) {
            out.shards[i] = TypeShard{ mutex: std.Thread.Mutex{}, map: LeastFiles.init(allocator) };
            out.keys[i] = KeyShard{ mutex: std.Thread.Mutex{}, map: LeastFilesOfKeys.init(allocator) };
        }
        return out;
    }

    ~init() {
        let i: usize = 0;
        while (i < SHARDS) : (i += 1) {
            _.shards[i].map.deinit();
            _.keys[i].map.deinit();
        }
    }

    fn shardIndex(ty: CheckerTypeId): usize { return @as(usize, @intCast(ty)) % SHARDS; }
    fn keyShardIndex(key: SaidKey): usize { return @as(usize, @intCast(key.names[0] % SHARDS)); }

    fn find(*_, ty: CheckerTypeId, is_checked: bool): FileId? {
        const idx = _.shardIndex(ty);
        _.shards[idx].mutex.lock();
        defer _.shards[idx].mutex.unlock();
        return _.shards[idx].map.get(TypeCheckKey{ ty: ty, is_checked: is_checked });
    }

    fn find_key(*_, key: SaidKey): FileId? {
        const idx = _.keyShardIndex(key);
        _.keys[idx].mutex.lock();
        defer _.keys[idx].mutex.unlock();
        return _.keys[idx].map.get(key);
    }

    fn forget(*_) {
        let i: usize = 0;
        while (i < SHARDS) : (i += 1) {
            _.shards[i].mutex.lock();
            _.shards[i].map.clearRetainingCapacity();
            _.shards[i].mutex.unlock();
            _.keys[i].mutex.lock();
            _.keys[i].map.clearRetainingCapacity();
            _.keys[i].mutex.unlock();
        }
    }

    fn note_commit(*_, file: FileId, is_checked: bool, said: []const CheckerTypeId, said_keys: []const SaidKey)! {
        for (key of said_keys) {
            const idx = _.keyShardIndex(key);
            _.keys[idx].mutex.lock();
            defer _.keys[idx].mutex.unlock();
            const gop = _.keys[idx].map.getOrPut(key)?;
            if (!gop.found_existing || file < gop.value_ptr.*) {
                gop.value_ptr.* = file;
            }
        }
        for (ty of said) {
            const idx = _.shardIndex(ty);
            _.shards[idx].mutex.lock();
            defer _.shards[idx].mutex.unlock();
            const gop = _.shards[idx].map.getOrPut(TypeCheckKey{ ty: ty, is_checked: is_checked })?;
            if (!gop.found_existing || file < gop.value_ptr.*) {
                gop.value_ptr.* = file;
            }
        }
    }
}
