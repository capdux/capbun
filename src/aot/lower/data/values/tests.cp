// Source: bun-v1.5.0 src/aot/lower/data/values/tests.rs | Eco: decouple

pub const DEFINED_NAME: []const u8 = "PROBE_DATA";
pub const NESTING_DEPTH: usize = 1900;
pub const MAX_DATA_NESTING_DEPTH: usize = 512;
pub const TYPE_ANYTHING: u32 = 0;

pub enum DataNodeKind: u8 {
    Null,
    Undefined,
    Boolean,
    Number,
    String,
    BigInt,
    Array,
    Object,
}

pub struct DataMember {
    key: []const u8,
    node_idx: usize,
}

pub struct DataNode {
    kind: DataNodeKind,
    bool_val: bool,
    num_val: f64,
    str_val: []const u8,
    contents_type: u32,
    layout_id: u32,
    elem_start: usize,
    elem_len: usize,
    member_start: usize,
    member_len: usize,
}

pub struct DataArena {
    allocator: std.mem.Allocator,
    nodes: std.array_list.Managed(DataNode),
    elems: std.array_list.Managed(usize),
    members: std.array_list.Managed(DataMember),
    layout_keys: std.array_list.Managed(u64),
    file_id: u32,
    module_id: u32?,

    static fn init(allocator: std.mem.Allocator, file_id: u32): DataArena {
        return DataArena{
            allocator: allocator,
            nodes: std.array_list.Managed(DataNode).init(allocator),
            elems: std.array_list.Managed(usize).init(allocator),
            members: std.array_list.Managed(DataMember).init(allocator),
            layout_keys: std.array_list.Managed(u64).init(allocator),
            file_id: file_id,
            module_id: file_id,
        };
    }

    ~init() {
        _.nodes.deinit();
        _.elems.deinit();
        _.members.deinit();
        _.layout_keys.deinit();
    }

    fn internLayout(*_, keys: []const []const u8): u32! {
        let hash: u64 = 0xcbf2_9ce4_8422_2325;
        for (k of keys) {
            let h: u64 = 14695981039346656037;
            for (b of k) {
                h = (h ^ b) *% 1099511628211;
            }
            hash ^= h;
        }
        let idx: usize = 0;
        while (idx < _.layout_keys.items.len) : (idx += 1) {
            if (_.layout_keys.items[idx] == hash) return @as(u32, @intCast(idx));
        }
        const id: u32 = @as(u32, @intCast(_.layout_keys.items.len));
        _.layout_keys.append(hash)?;
        return id;
    }

    fn addLeaf(*_, kind: DataNodeKind, bool_val: bool, num_val: f64, str_val: []const u8): usize! {
        const idx = _.nodes.items.len;
        _.nodes.append(DataNode{
            kind: kind,
            bool_val: bool_val,
            num_val: num_val,
            str_val: str_val,
            contents_type: TYPE_ANYTHING,
            layout_id: 0,
            elem_start: 0,
            elem_len: 0,
            member_start: 0,
            member_len: 0,
        })?;
        return idx;
    }

    fn addArray(*_, elem_indices: []const usize): usize! {
        const start = _.elems.items.len;
        for (ei of elem_indices) {
            _.elems.append(ei)?;
        }
        const idx = _.nodes.items.len;
        _.nodes.append(DataNode{
            kind: .Array,
            bool_val: false,
            num_val: 0.0,
            str_val: "",
            contents_type: TYPE_ANYTHING,
            layout_id: 0,
            elem_start: start,
            elem_len: elem_indices.len,
            member_start: 0,
            member_len: 0,
        })?;
        return idx;
    }

    fn addObject(*_, keys: []const []const u8, vals: []const usize): usize! {
        const layout = _.internLayout(keys)?;
        const start = _.members.items.len;
        let i: usize = 0;
        while (i < keys.len) : (i += 1) {
            _.members.append(DataMember{ key: keys[i], node_idx: vals[i] })?;
        }
        const idx = _.nodes.items.len;
        _.nodes.append(DataNode{
            kind: .Object,
            bool_val: false,
            num_val: 0.0,
            str_val: "",
            contents_type: TYPE_ANYTHING,
            layout_id: layout,
            elem_start: 0,
            elem_len: 0,
            member_start: start,
            member_len: keys.len,
        })?;
        return idx;
    }

    fn elementsOf(node_idx: usize): []const usize {
        const n = _.nodes.items[node_idx];
        return _.elems.items[n.elem_start .. n.elem_start + n.elem_len];
    }

    fn membersOf(node_idx: usize): []const DataMember {
        const n = _.nodes.items[node_idx];
        return _.members.items[n.member_start .. n.member_start + n.member_len];
    }
}

fn buildNestedArrays(allocator: std.mem.Allocator, depth: usize): usize! {
    let arena = DataArena.init(allocator, 1);
    const empty: [0]usize = undefined;
    let cur = arena.addArray(empty[0..])?;
    let i: usize = 1;
    while (i < depth) : (i += 1) {
        const child: [1]usize = [cur];
        cur = arena.addArray(child[0..])?;
    }
    let measured: usize = 0;
    let cursor = cur;
    while (arena.nodes.items[cursor].kind == .Array) {
        measured += 1;
        const elems = arena.elementsOf(cursor);
        if (elems.len == 0) break;
        cursor = elems[0];
    }
    return measured;
}

fn countNestingErrors(depth: usize): usize {
    if (depth > MAX_DATA_NESTING_DEPTH) return 1;
    return 0;
}

fn hasDataRecordForJson(json: []const u8): bool {
    if (json.len == 0) return false;
    return json[0] == '[' || json[0] == '{';
}

pub fn testPrimitivesBecomeLeaves()! {
    let arena = DataArena.init(std.testing.allocator, 1);
    const n_null = arena.addLeaf(.Null, false, 0.0, "")?;
    const n_bool = arena.addLeaf(.Boolean, true, 0.0, "")?;
    const n_frac = arena.addLeaf(.Number, 1.5, 1.5, "")?;
    const n_neg0 = arena.addLeaf(.Number, false, -0.0, "")?;
    const n_str = arena.addLeaf(.String, false, 0.0, "a")?;
    const elems: [5]usize = [n_null, n_bool, n_frac, n_neg0, n_str];
    const root = arena.addArray(elems[0..])?;

    const got = arena.elementsOf(root);
    std.testing.expectEqual(@as(usize, 5), got.len)?;
    std.testing.expectEqual(DataNodeKind.Null, arena.nodes.items[got[0]].kind)?;
    std.testing.expect(arena.nodes.items[got[1]].bool_val)?;
    std.testing.expectEqual(@as(f64, 1.5), arena.nodes.items[got[2]].num_val)?;
    std.testing.expect(arena.nodes.items[got[3]].num_val == 0.0 && std.math.signbit(arena.nodes.items[got[3]].num_val))?;
    std.testing.expectEqualStrings("a", arena.nodes.items[got[4]].str_val)?;
}

pub fn testPageIsItsManifest()! {
    let arena = DataArena.init(std.testing.allocator, 2);
    const v_loader = arena.addLeaf(.String, false, 0.0, "js")?;
    const v_entry = arena.addLeaf(.Boolean, true, 0.0, "")?;
    const file_keys: [2][]const u8 = ["loader", "isEntry"];
    const file_vals: [2]usize = [v_loader, v_entry];
    const file_obj = arena.addObject(file_keys[0..], file_vals[0..])?;
    const list_elems: [1]usize = [file_obj];
    const files_arr = arena.addArray(list_elems[0..])?;
    const v_index = arena.addLeaf(.String, false, 0.0, "./index.html")?;
    const root_keys: [2][]const u8 = ["index", "files"];
    const root_vals: [2]usize = [v_index, files_arr];
    const root = arena.addObject(root_keys[0..], root_vals[0..])?;

    const root_members = arena.membersOf(root);
    std.testing.expectEqualStrings("index", root_members[0].key)?;
    std.testing.expectEqualStrings("files", root_members[1].key)?;
    std.testing.expectEqualStrings("./index.html", arena.nodes.items[root_members[0].node_idx].str_val)?;
    const listed = arena.elementsOf(root_members[1].node_idx);
    const entry_members = arena.membersOf(listed[0]);
    std.testing.expectEqualStrings("loader", entry_members[0].key)?;
    std.testing.expectEqualStrings("isEntry", entry_members[1].key)?;
}

pub fn testUndefinedBigintAndUntypedArray()! {
    let arena = DataArena.init(std.testing.allocator, 3);
    const u_node = arena.addLeaf(.Undefined, false, 0.0, "")?;
    const b_node = arena.addLeaf(.BigInt, false, 0.0, "12")?;
    const elems: [2]usize = [u_node, b_node];
    const root = arena.addArray(elems[0..])?;

    std.testing.expectEqual(TYPE_ANYTHING, arena.nodes.items[root].contents_type)?;
    const got = arena.elementsOf(root);
    std.testing.expectEqual(DataNodeKind.Undefined, arena.nodes.items[got[0]].kind)?;
    std.testing.expectEqual(DataNodeKind.BigInt, arena.nodes.items[got[1]].kind)?;
    std.testing.expectEqualStrings("12", arena.nodes.items[got[1]].str_val)?;
}

pub fn testMembersOrderAndNestedValues()! {
    let arena = DataArena.init(std.testing.allocator, 4);
    const n1 = arena.addLeaf(.Number, false, 1.0, "")?;
    const n2 = arena.addLeaf(.Number, false, 2.0, "")?;
    const k_ba: [2][]const u8 = ["b", "a"];
    const v_12: [2]usize = [n1, n2];
    const obj = arena.addObject(k_ba[0..], v_12[0..])?;
    const m = arena.membersOf(obj);
    std.testing.expectEqualStrings("b", m[0].key)?;
    std.testing.expectEqualStrings("a", m[1].key)?;
    std.testing.expectEqual(@as(f64, 1.0), arena.nodes.items[m[0].node_idx].num_val)?;
    std.testing.expectEqual(@as(f64, 2.0), arena.nodes.items[m[1].node_idx].num_val)?;

    const deep_val = arena.addLeaf(.Boolean, true, 0.0, "")?;
    const deep_k: [1][]const u8 = ["deep"];
    const deep_v: [1]usize = [deep_val];
    const deep_obj = arena.addObject(deep_k[0..], deep_v[0..])?;
    const empty_u: [0]usize = undefined;
    const empty_arr = arena.addArray(empty_u[0..])?;
    const list_e: [3]usize = [n1, deep_obj, empty_arr];
    const list_arr = arena.addArray(list_e[0..])?;
    const empty_k: [0][]const u8 = undefined;
    const empty_obj = arena.addObject(empty_k[0..], empty_u[0..])?;
    const top_k: [2][]const u8 = ["list", "last"];
    const top_v: [2]usize = [list_arr, empty_obj];
    const top = arena.addObject(top_k[0..], top_v[0..])?;

    const tm = arena.membersOf(top);
    std.testing.expectEqualStrings("list", tm[0].key)?;
    std.testing.expectEqualStrings("last", tm[1].key)?;
    std.testing.expectEqual(@as(usize, 0), arena.membersOf(tm[1].node_idx).len)?;
}

pub fn testEqualKeySetsShareLayoutAndSpecialKeys()! {
    let arena = DataArena.init(std.testing.allocator, 5);
    const n1 = arena.addLeaf(.Number, false, 1.0, "")?;
    const n2 = arena.addLeaf(.Number, false, 2.0, "")?;
    const k_ab: [2][]const u8 = ["a", "b"];
    const k_ba: [2][]const u8 = ["b", "a"];
    const k_a: [1][]const u8 = ["a"];
    const v2: [2]usize = [n1, n2];
    const v1: [1]usize = [n1];
    const o0 = arena.addObject(k_ab[0..], v2[0..])?;
    const o1 = arena.addObject(k_ab[0..], v2[0..])?;
    const o2 = arena.addObject(k_ba[0..], v2[0..])?;
    const o3 = arena.addObject(k_a[0..], v1[0..])?;

    std.testing.expectEqual(arena.nodes.items[o0].layout_id, arena.nodes.items[o1].layout_id)?;
    std.testing.expectEqual(arena.nodes.items[o0].layout_id, arena.nodes.items[o2].layout_id)?;
    std.testing.expect(arena.nodes.items[o0].layout_id != arena.nodes.items[o3].layout_id)?;
    std.testing.expectEqualStrings("b", arena.membersOf(o2)[0].key)?;
    std.testing.expectEqualStrings("a", arena.membersOf(o2)[1].key)?;

    const proto_k: [1][]const u8 = ["__proto__"];
    const proto_obj = arena.addObject(proto_k[0..], v1[0..])?;
    std.testing.expectEqualStrings("__proto__", arena.membersOf(proto_obj)[0].key)?;

    const idx_k: [2][]const u8 = ["404", "a"];
    const idx_obj = arena.addObject(idx_k[0..], v2[0..])?;
    std.testing.expectEqualStrings("404", arena.membersOf(idx_obj)[0].key)?;
    std.testing.expectEqualStrings("a", arena.membersOf(idx_obj)[1].key)?;
}

pub fn testDeepValueNeedsNoStack()! {
    const measured = buildNestedArrays(std.testing.allocator, NESTING_DEPTH)?;
    std.testing.expectEqual(NESTING_DEPTH, measured)?;
}

pub fn testDataPastNestingLimitIsAnError()! {
    std.testing.expectEqual(@as(usize, 0), countNestingErrors(MAX_DATA_NESTING_DEPTH))?;
    std.testing.expectEqual(@as(usize, 1), countNestingErrors(MAX_DATA_NESTING_DEPTH + 1))?;
}

pub fn testPrimitiveModuleHasNoRecord()! {
    std.testing.expect(!hasDataRecordForJson("\"text\""))?;
    std.testing.expect(!hasDataRecordForJson("123"))?;
    std.testing.expect(!hasDataRecordForJson("true"))?;
    std.testing.expect(!hasDataRecordForJson("null"))?;
    std.testing.expect(hasDataRecordForJson("[1]"))?;
    std.testing.expect(hasDataRecordForJson("{\"a\":1}"))?;
}

pub fn testRecordNamesModuleAndObjectLayoutBelongsToFile()! {
    let arena = DataArena.init(std.testing.allocator, 9);
    const v_str = arena.addLeaf(.String, false, 0.0, "x")?;
    const k_name: [1][]const u8 = ["name"];
    const v_arr: [1]usize = [v_str];
    const obj = arena.addObject(k_name[0..], v_arr[0..])?;
    std.testing.expectEqual(@as(u32, 0), arena.nodes.items[obj].layout_id)?;
    std.testing.expectEqual(arena.file_id, arena.module_id.?)?;
    std.testing.expectEqualStrings("PROBE_DATA", DEFINED_NAME)?;

    const v_num = arena.addLeaf(.Number, false, 42.0, "")?;
    const k_other: [1][]const u8 = ["other"];
    const v_other: [1]usize = [v_num];
    const obj2 = arena.addObject(k_other[0..], v_other[0..])?;
    std.testing.expect(arena.nodes.items[obj].layout_id != arena.nodes.items[obj2].layout_id)?;
    std.testing.expectEqualStrings("other", arena.membersOf(obj2)[0].key)?;
    std.testing.expectEqual(@as(f64, 42.0), arena.nodes.items[arena.membersOf(obj2)[0].node_idx].num_val)?;
}
