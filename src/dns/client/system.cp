// Source: bun-v1.5.0 src/dns/client/system.rs | Eco: standalone
//! What a `Client` asks of the machine it runs on.

/// Generic RAII growable list with deterministic `~init()` (mirrors Rust `Vec<T>` / `Box<[T]>`).
pub fn OwnedList(comptime T: type): type {
    return struct {
        ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
        static fn init(): @This() { return @This(){ ptr: null, len_val: 0, cap_val: 0 }; }
        static fn fromSlice(items: []const T): @This() { let o = @This().init(); o.extendFromSlice(items); return move o; }
        fn len(): usize { return _.len_val; }
        fn isEmpty(): bool { return _.len_val == 0; }
        fn asSlice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
        fn asMutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
        fn reserveExact(*_, additional: usize) {
            const needed = _.len_val + additional;
            if (needed <= _.cap_val) return;
            const mem = unsafe { std.heap.c_allocator.alloc(T, needed) } catch @panic("OOM");
            if (p := _.ptr) {
                if (_.len_val > 0) unsafe { @memcpy(mem[0.._.len_val], p[0.._.len_val]); }
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = mem.ptr; _.cap_val = needed;
        }
        fn reserve(*_, additional: usize) {
            const needed = _.len_val + additional;
            if (needed <= _.cap_val) return;
            _.reserveExact(@max(needed, if (_.cap_val == 0) @as(usize, 4) else _.cap_val * 2) - _.len_val);
        }
        fn push(*_, move item: T) { _.reserve(1); if (p := _.ptr) { let mp = p; unsafe { mp[_.len_val] = move item; } _.len_val += 1; } }
        fn extendFromSlice(*_, items: []const T) {
            if (items.len == 0) return;
            _.reserve(items.len);
            if (p := _.ptr) { unsafe { @memcpy(p[_.len_val .. _.len_val + items.len], items); } _.len_val += items.len; }
        }
        fn swapRemove(*_, idx: usize): T {
            const last = _.len_val - 1;
            const p = _.ptr.?;
            const out = unsafe { p[idx] };
            if (idx != last) unsafe { p[idx] = p[last]; }
            _.len_val = last;
            return out;
        }
        fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; if (p := _.ptr) return unsafe { p[_.len_val] }; return null; }
        fn clone(): @This() { return @This().fromSlice(_.asSlice()); }
        fn clear(*_) { _.len_val = 0; }
        fn clearAndFree(*_) { if (p := _.ptr) { if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
        ~init() { _.clearAndFree(); }
    };
}

pub type ByteBuf = OwnedList(u8);

pub enum IpAddr {
    v4: [4]u8,
    v6: [16]u8,
    fn eql(other: IpAddr): bool {
        switch (_) {
            .v4 a => switch (other) { .v4 b => return std.mem.eql(u8, a[0..4], b[0..4]), else => return false },
            .v6 a => switch (other) { .v6 b => return std.mem.eql(u8, a[0..16], b[0..16]), else => return false },
        }
    }
}

pub struct SocketAddr { ip: IpAddr, port: u16 }
pub enum Transport { udp, tcp }
/// Tells an open socket from the others. A closed one's can come back.
pub type SocketId = usize;
pub enum SocketFault { would_block, failed }
pub enum SendResult { ok: usize, fault: SocketFault }
pub enum RecvResult { ok: SocketAddr?, fault: SocketFault }
/// What the event loop says of a socket.
pub struct Events { readable: bool = false, writable: bool = false, failed: bool = false }
/// How this machine would reach an address.
pub enum Route { from: IpAddr, unreachable_route, unknown }

pub struct FileStamp {
    /// In the seconds of `System.wallClock`.
    modified: i64 = 0, size: u64 = 0, inode: u64 = 0, device: u64 = 0,
    fn eql(other: FileStamp): bool {
        return _.modified == other.modified && _.size == other.size && _.inode == other.inode && _.device == other.device;
    }
}

pub enum Variable { host_aliases, local_domain, res_options }
/// How many the receive buffer of a socket is sure to hold.
pub const DATAGRAMS_HELD: usize = 64;

/// Does not block, and closes when dropped.
pub struct SocketVTable {
    id: *const fn (*const void) SocketId,
    is_connecting: *const fn (*const void) bool,
    send: *const fn (*void, []const u8) SendResult,
    receive: *const fn (*void, *ByteBuf) RecvResult,
    watch: *const fn (*void, bool) void,
    close: *const fn (*void) void,
}

pub struct Socket {
    ptr: *void, vtable: *const SocketVTable,
    fn id(): SocketId { return _.vtable.id(_.ptr); }
    fn isConnecting(): bool { return _.vtable.is_connecting(_.ptr); }
    fn send(*_, data: []const u8): SendResult { return _.vtable.send(_.ptr, data); }
    fn receive(*_, buffer: *ByteBuf): RecvResult { return _.vtable.receive(_.ptr, buffer); }
    fn watch(*_, writable: bool) { _.vtable.watch(_.ptr, writable); }
    ~init() { _.vtable.close(_.ptr); }
}

pub struct SystemVTable {
    now_ns: *const fn (*const void) u64,
    wall_clock: *const fn (*const void) i64,
    random: *const fn (*void) u16?,
    connect: *const fn (*void, Transport, SocketAddr, IpAddr?) Socket?,
    route: *const fn (*void, IpAddr) Route,
    read_file: *const fn (*const void, []const u8) ByteBuf?,
    stamp: *const fn (*const void, [:0]const u8) FileStamp?,
    variable: *const fn (*const void, Variable) ([]const u8)?,
    hostname: *const fn (*const void) ByteBuf?,
    interface_index: *const fn (*const void, []const u8) u32?,
    service_name: *const fn (*const void, u16) ByteBuf?,
}

pub struct System {
    ptr: *void, vtable: *const SystemVTable,
    fn nowNs(): u64 { return _.vtable.now_ns(_.ptr); }
    fn wallClock(): i64 { return _.vtable.wall_clock(_.ptr); }
    fn random(*_): u16? { return _.vtable.random(_.ptr); }
    fn connect(*_, transport: Transport, server: SocketAddr, local: IpAddr?): Socket? { return _.vtable.connect(_.ptr, transport, server, local); }
    fn route(*_, destination: IpAddr): Route { return _.vtable.route(_.ptr, destination); }
    fn readFile(path: []const u8): ByteBuf? { return _.vtable.read_file(_.ptr, path); }
    fn stamp(path: [:0]const u8): FileStamp? { return _.vtable.stamp(_.ptr, path); }
    fn variable(v: Variable): ([]const u8)? { return _.vtable.variable(_.ptr, v); }
    fn hostname(): ByteBuf? { return _.vtable.hostname(_.ptr); }
    fn interfaceIndex(ifname: []const u8): u32? { return _.vtable.interface_index(_.ptr, ifname); }
    fn serviceName(port: u16): ByteBuf? { return _.vtable.service_name(_.ptr, port); }
}
