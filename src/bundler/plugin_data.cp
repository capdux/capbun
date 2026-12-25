// Source: bun-v1.5.0 src/bundler/plugin_data.rs | Eco: decouple

import bmap from "../resolver/browser_map.cp";

const OwnedPathBuf = bmap.OwnedPathBuf;

pub const PluginData = u64;

pub enum ResolveOwnerKind: u8 { Bundle, Waiter, Batch }
pub enum LoadOwnerKind: u8 { Bundle, Waiter }

pub struct SlotEntry {
    key: OwnedPathBuf,
    data: PluginData,

    ~init() { _.key.~init(); }
}

pub struct SlotMap {
    ptr: ([*]SlotEntry!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): SlotMap { return SlotMap{ ptr: null, len_val: 0, cap: 0 }; }

    fn get(key: []const u8): PluginData? {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                if (std.mem.eql(u8, unsafe { p[i].key.slice() }, key)) return unsafe { p[i].data };
            }
        }
        return null;
    }

    fn put(*_, key: []const u8, data: PluginData) {
        if (*p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                if (std.mem.eql(u8, unsafe { p[i].key.slice() }, key)) { unsafe { p[i].data = data; } return; }
            }
        }
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(SlotEntry, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            let k = OwnedPathBuf.init();
            k.appendSlice(key);
            unsafe { p[_.len_val] = SlotEntry{ key: move k, data: data }; }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub fn makeSlotKey(namespace: []const u8, path: []const u8): OwnedPathBuf {
    let out = OwnedPathBuf.init();
    out.appendSlice(if (namespace.len == 0) "file" else namespace);
    out.push(0);
    out.appendSlice(path);
    return move out;
}

/// Thread-safe `pluginData` slot registry bridging `onResolve` -> `onLoad` -> nested `onResolve`.
pub struct PluginDataSlots {
    mutex: std.Thread.Mutex = std.Thread.Mutex{},
    free: PluginData? = null,
    first_answers: SlotMap = SlotMap.init(),
    loaded: SlotMap = SlotMap.init(),

    static fn init(): PluginDataSlots { return PluginDataSlots{}; }

    fn takeFree(*_): PluginData? {
        _.mutex.lock();
        const prev = _.free;
        _.free = null;
        _.mutex.unlock();
        return prev;
    }

    fn addResolve(
        *_,
        owner: ResolveOwnerKind,
        returned_data: *PluginData?,
        namespace: []const u8,
        path: []const u8,
        with_pairs: []const [2][]const u8,
        original_target: u8,
        kind: u8,
        suffix: []const u8,
    ) {
        const data = returned_data.* ?? return;
        _.mutex.lock();
        if (owner != .Bundle) {
            _.free = data;
            _.mutex.unlock();
            return;
        }
        let k = makeSlotKey(namespace, path);
        for (pair of with_pairs) {
            k.push(0); k.appendSlice(pair[0]);
            k.push(0); k.appendSlice(pair[1]);
        }
        k.push(0); k.push(original_target); k.push(kind);
        k.appendSlice(suffix);
        if (first := _.first_answers.get(k.slice())) {
            _.free = data;
            returned_data.* = first;
        } else {
            _.first_answers.put(k.slice(), data);
        }
        _.mutex.unlock();
    }

    fn addLoad(*_, owner: LoadOwnerKind, returned_data: PluginData?, namespace: []const u8, path: []const u8) {
        if (owner != .Waiter) return;
        const data = returned_data ?? return;
        let k = makeSlotKey(namespace, path);
        _.mutex.lock();
        _.loaded.put(k.slice(), data);
        _.mutex.unlock();
    }

    fn lookupResolvePluginData(
        *_,
        owner: ResolveOwnerKind,
        record_plugin_data: PluginData?,
        importer_namespace: []const u8,
        source_file: []const u8,
    ): PluginData? {
        if (owner == .Bundle) return record_plugin_data;
        let k = makeSlotKey(importer_namespace, source_file);
        _.mutex.lock();
        const found = _.loaded.get(k.slice());
        _.mutex.unlock();
        return found;
    }

    ~init() { _.first_answers.~init(); _.loaded.~init(); }
}
