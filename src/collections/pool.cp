// Source: bun-v1.5.0 src/collections/pool.rs | Eco: standalone
import bun from "bun";
import std from "std";
import env from "../bun_core/env.zig";

struct SinglyLinkedListNode<T, Parent> {
    const Self = @This();
    next: (*Self)? = null;
    allocator: std.mem.Allocator;
    data: T;

    const Node = Self;
    pub const Data = T;

    pub fn insertAfter(*_, new_node: *Node) {
        unsafe {
            let n = new_node;
            n.next = _.next;
            _.next = new_node;
        }
    }

    pub fn removeNext(*_): (*Node)? {
        if (next_node := _.next) {
            _.next = next_node.next;
            return next_node;
        }
        return null;
    }

    pub fn findLast(*_): *Node {
        let it: *Node = _;
        while (next_node := it.next) {
            it = next_node;
        }
        return it;
    }

    pub fn countChildren(): usize {
        let count: usize = 0;
        let it = _.next;
        while (n := it) {
            count += 1;
            it = n.next;
        }
        return count;
    }

    pub inline fn release(*_) {
        @call(.auto, @field(Parent, "release"), [_]);
    }
}

struct SinglyLinkedList<T, Parent> {
    const Self = @This();
    first: (*Node)? = null;

    pub const Node = SinglyLinkedListNode(T, Parent);

    pub fn prepend(*_, new_node: *Node) {
        unsafe {
            let n = new_node;
            n.next = _.first;
            _.first = new_node;
        }
    }

    pub fn remove(*_, node: *Node) {
        if (_.first == node) {
            _.first = node.next;
        } else {
            let current_elm = _.first.?;
            while (current_elm.next != node) {
                current_elm = current_elm.next.?;
            }
            current_elm.next = node.next;
        }
    }

    pub fn popFirst(*_): (*Node)? {
        if (first := _.first) {
            _.first = first.next;
            first.next = null;
            return first;
        }
        return null;
    }

    pub fn len(): usize {
        if (n := _.first) {
            return 1 + n.countChildren();
        } else {
            return 0;
        }
    }
}

const log_allocations = false;

struct PoolDataStruct<LinkedList, MaxCountInt> {
    list: LinkedList = LinkedList{},
    count: MaxCountInt = 0;
}

pub struct PoolGuard<Node, Pool> {
    node: *Node!;

    pub fn value(*_): *Node.Data {
        unsafe { return &_.node.data; }
    }

    ~init() {
        unsafe { Pool.release(_.node); }
    }
}

pub fn ObjectPool(
    comptime Type: type,
    comptime Init: (fn (allocator: std.mem.Allocator) anyerror!Type)?,
    comptime threadsafe: bool,
    comptime max_count: comptime_int,
): type {
    return struct {
        const Pool = @This();
        @tls let data_threadlocal: DataStructThreadLocal = DataStructThreadLocal{};
        static let data__: DataStructNonThreadLocal = DataStructNonThreadLocal{};

        const LinkedList = SinglyLinkedList(Type, Pool);
        pub const List = LinkedList;
        pub const Node = LinkedList.Node;
        pub const Guard = PoolGuard(Node, Pool);
        const MaxCountInt = std.math.IntFittingRange(0, max_count);
        const DataStruct = PoolDataStruct(LinkedList, MaxCountInt);
        const DataStructNonThreadLocal = if (threadsafe) void else DataStruct;
        const DataStructThreadLocal = if (!threadsafe) void else DataStruct;

        static inline fn data(): *DataStruct {
            unsafe {
                if (comptime threadsafe) {
                    return @ptrCast(&data_threadlocal);
                }
                if (comptime !threadsafe) {
                    return @ptrCast(&data__);
                }
                unreachable;
            }
        }

        pub static fn full(): bool {
            if (comptime max_count == 0) return false;
            return data().count >= max_count;
        }

        pub static fn has(): bool {
            return data().list.first != null;
        }

        pub static fn push(allocator: std.mem.Allocator, pooled: Type) {
            if (comptime env.allow_assert) {
                bun.assert(!full());
            }

            let new_node = unsafe { allocator.create(LinkedList.Node) catch unreachable };
            unsafe {
                new_node.* = LinkedList.Node{
                    allocator: allocator,
                    data: pooled,
                };
            }
            release(new_node);
        }

        pub static fn getIfExists(): (*LinkedList.Node)? {
            let dat = data();
            let node = dat.list.popFirst() ?? return null;
            if (comptime std.meta.hasFn(Type, "reset")) node.data.reset();
            if (comptime max_count > 0) dat.count = dat.count -| 1;

            return node;
        }

        pub static fn first(allocator: std.mem.Allocator): *Type {
            unsafe {
                const n = get(allocator);
                return @ptrCast(&n.data);
            }
        }

        pub static fn getGuard(allocator: std.mem.Allocator): Guard {
            return Guard{ node: get(allocator) };
        }

        pub static fn get(allocator: std.mem.Allocator): *LinkedList.Node {
            if (node := getIfExists()) {
                return node;
            }

            if (comptime log_allocations) {
                std.fs.File.stderr().writeAll(comptime std.fmt.comptimePrint("Allocate {s} - {d} bytes\n", [@typeName(Type), @sizeOf(Type)])) catch {};
            }

            let new_node = unsafe { allocator.create(LinkedList.Node) catch unreachable };
            unsafe {
                new_node.* = LinkedList.Node{
                    allocator: allocator,
                    data: if (comptime Init != null) (Init.?(allocator) catch unreachable) else undefined,
                };
            }

            return new_node;
        }

        pub static fn releaseValue(value: *Type) {
            const node: *LinkedList.Node = @fieldParentPtr("data", value);
            node.release();
        }

        pub static fn release(node: *LinkedList.Node) {
            let dat = data();
            if (comptime max_count > 0) {
                if (dat.count >= max_count) {
                    if (comptime log_allocations) {
                        std.fs.File.stderr().writeAll(comptime std.fmt.comptimePrint("Free {s} - {d} bytes\n", [@typeName(Type), @sizeOf(Type)])) catch {};
                    }
                    destroyNode(node);
                    return;
                }
                dat.count = dat.count +| 1;
            }
            dat.list.prepend(node);
        }

        pub static fn deleteAll() {
            let dat = data();
            dat.count = 0;
            while (node := dat.list.popFirst()) {
                destroyNode(node);
            }
        }

        static fn destroyNode(node: *LinkedList.Node) {
            if (comptime Type != bun.ByteList) {
                bun.memory.deinit(&node.data);
            }
            unsafe { node.allocator.destroy(node); }
        }
    };
}
