// Source: bun-v1.5.0 src/aot/link/rings_of_bases.rs | Eco: decouple

import ids from "../ir/ids.cp";

pub const LayoutId = ids.LayoutId;
const NOT_SEEN: usize = std.math.maxInt(usize);

pub struct BaseLayoutRef {
    base: LayoutId? = null,
}

pub fn cutRingsOfBases(allocator: std.mem.Allocator, layouts: []BaseLayoutRef)! {
    let seen_from = std.array_list.Managed(usize).init(allocator);
    defer seen_from.deinit();
    seen_from.resize(layouts.len)?;
    @memset(seen_from.items, NOT_SEEN);

    let start: usize = 0;
    while (start < layouts.len) : (start += 1) {
        let current = start;
        while (seen_from.items[current] == NOT_SEEN) {
            seen_from.items[current] = start;
            const base = layouts[current].base ?? break;
            current = base.index();
        }
        if (seen_from.items[current] != start) continue;
        while (base := layouts[current].base) {
            layouts[current].base = null;
            current = base.index();
        }
    }
}

pub fn runRingsOfBasesSelfTest(allocator: std.mem.Allocator)! {
    const raw_bases: [7]usize? = [ 1, 2, 1, null, 3, 0, 6 ];
    let layouts: [7]BaseLayoutRef = undefined;
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        layouts[i] = BaseLayoutRef{ base: if (b := raw_bases[i]) LayoutId.new(b) else null };
    }
    cutRingsOfBases(allocator, layouts[0..])?;
    const expected: [7]usize? = [ 1, null, null, null, 3, 0, null ];
    let j: usize = 0;
    while (j < 7) : (j += 1) {
        const got: usize? = if (b := layouts[j].base) b.index() else null;
        std.debug.assert(got == expected[j]);
    }
}
