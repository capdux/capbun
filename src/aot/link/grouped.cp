// Source: bun-v1.5.0 src/aot/link/grouped.rs | Eco: standalone

fn startsOfGroups(
    allocator: std.mem.Allocator,
    groups: []const u32,
    group_count: usize,
): (std.array_list.Managed(u32))! {
    let starts = std.array_list.Managed(u32).init(allocator);
    errdefer starts.deinit();
    starts.resize(group_count + 1)?;
    @memset(starts.items, 0);
    for (group of groups) starts.items[@as(usize, group) + 1] += 1;
    let count: u32 = 0;
    for (*start of starts.items) {
        count += start.*;
        start.* = count;
    }
    return move starts;
}

pub fn Grouped(comptime T: type): type {
    return struct {
        items: std.array_list.Managed(T),
        starts: std.array_list.Managed(u32),

        static fn new(
            allocator: std.mem.Allocator,
            items: []const T,
            groups: []const u32,
            group_count: usize,
        ): (@This())! {
            std.debug.assert(items.len == groups.len);
            let starts = startsOfGroups(allocator, groups, group_count)?;
            errdefer starts.deinit();
            let next_places = std.array_list.Managed(u32).init(allocator);
            defer next_places.deinit();
            next_places.appendSlice(starts.items)?;

            let grouped = std.array_list.Managed(T).init(allocator);
            errdefer grouped.deinit();
            grouped.appendSlice(items)?;

            let idx: usize = 0;
            while (idx < items.len) : (idx += 1) {
                const group = @as(usize, groups[idx]);
                const place = next_places.items[group];
                grouped.items[@as(usize, place)] = items[idx];
                next_places.items[group] = place + 1;
            }
            return @This(){ items: move grouped, starts: move starts };
        }

        fn inGroup(group: usize): []const T {
            return _.items.items[@as(usize, _.starts.items[group])..@as(usize, _.starts.items[group + 1])];
        }

        ~init() {
            _.items.deinit();
            _.starts.deinit();
        }
    };
}
