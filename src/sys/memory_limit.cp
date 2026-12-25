// Source: bun-v1.5.0 src/sys/memory_limit.rs
//! How much memory this process may use.
import std from "std";
import bun from "bun";

/// Parsed components of one `/proc/self/cgroup` entry.
pub struct CgroupLine {
    group: []const u8,
    root: []const u8,
    file: []const u8,
}

/// RAII owner for heap bytes read from procfs/sysfs files.
struct OwnedBytes {
    bytes: []u8,
    ~init() { unsafe { bun.default_allocator.free(_.bytes); } }
}

/// Parses one line of `/proc/self/cgroup` into `(group, mount point, name of the limit file)`.
/// That file exists in the group's directory and in every directory above it.
/// A cgroup v2 line looks like `0::/a/b`, a v1 line like `9:memory:/a/b`.
pub fn parseCgroupLine(line: []const u8): CgroupLine? {
    const first_opt = std.mem.indexOfScalar(u8, line, ':');
    if (first_opt == null) return null;
    const rest = line[first_opt.? + 1..];
    const second_opt = std.mem.indexOfScalar(u8, rest, ':');
    if (second_opt == null) return null;
    const controllers = rest[0..second_opt.?];
    const group = rest[second_opt.? + 1..];
    if (controllers.len == 0) {
        return CgroupLine{ group: group, root: "/sys/fs/cgroup", file: "memory.max" };
    }
    let it = std.mem.splitScalar(u8, controllers, ',');
    while (ctrl := it.next()) {
        if (std.mem.eql(u8, ctrl, "memory")) {
            return CgroupLine{
                group: group,
                root: "/sys/fs/cgroup/memory",
                file: "memory.limit_in_bytes",
            };
        }
    }
    return null;
}

/// Parses a limit file. `max` means no limit.
pub fn parse(text: []const u8): usize? {
    const trimmed = std.mem.trim(u8, text, " \t\r\n\x0b\x0c");
    return std.fmt.parseInt(usize, trimmed, 10) catch null;
}

/// The lowest memory limit among this process's control groups. That's how a container limits it.
fn cgroupMemoryLimit(): usize? {
    if (comptime !bun.Environment.isLinux) return null;
    const groups_res = bun.sys.File.readFrom(bun.FD.cwd(), "/proc/self/cgroup", bun.default_allocator);
    const groups_raw = switch (groups_res) {
        .result b => b,
        .err => return null,
    };
    const groups = OwnedBytes{ bytes: groups_raw };
    let min_limit: usize? = null;
    let lines = std.mem.splitScalar(u8, groups.bytes, '\n');
    while (line := lines.next()) {
        const entry = parseCgroupLine(line) ?? continue;
        let cur: ([]const u8)? = entry.group;
        while (dir := cur) {
            let path_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
            const path = std.fmt.bufPrintZ(&path_buf, "{s}{s}/{s}", .{ entry.root, dir, entry.file }) catch null;
            if (p := path) {
                const lim_res = bun.sys.File.readFrom(bun.FD.cwd(), p, bun.default_allocator);
                if (lim_res == .result) {
                    const lim_buf = OwnedBytes{ bytes: lim_res.result };
                    if (val := parse(lim_buf.bytes)) {
                        min_limit = if (prev := min_limit) @min(prev, val) else val;
                    }
                }
            }
            cur = if (slash := std.mem.lastIndexOfScalar(u8, dir, '/')) dir[0..slash] else null;
        }
    }
    return min_limit;
}

/// Total memory of the machine or the container.
pub fn ofMachineOrContainer(): usize {
    const machine = bun.getTotalMemorySize();
    if (limit := cgroupMemoryLimit()) return @min(limit, machine);
    return machine;
}

/// What `ulimit` sets. What's reserved counts as well as what's used.
pub fn ofAddressSpace(): usize {
    return resourceLimit() ?? std.math.maxInt(usize);
}

fn resourceLimit(): usize? {
    if (comptime !bun.Environment.isPosix) return null;
    const resources: [2]std.posix.rlimit_resource = [ .AS, .DATA ];
    let min_val: usize? = null;
    for (res of resources) {
        const lim = std.posix.getrlimit(res) catch continue;
        if (lim.cur != std.posix.RLIM.INFINITY) {
            const val: usize = @intCast(lim.cur);
            min_val = if (prev := min_val) @min(prev, val) else val;
        }
    }
    return min_val;
}
