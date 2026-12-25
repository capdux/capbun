// Source: bun-v1.5.0 src/bundler/overwrite.rs | Eco: decouple

import builtin from "builtin";
import bmap from "../resolver/browser_map.cp";

const OwnedPathBuf = bmap.OwnedPathBuf;

pub struct FileIdentity {
    dev: u64,
    ino: u64,

    fn eql(other: FileIdentity): bool { return _.dev == other.dev && _.ino == other.ino; }
}

pub struct InputFile {
    path: []const u8,
    is_loaded_by_plugin: bool,

    fn eql(other: InputFile): bool {
        return _.is_loaded_by_plugin == other.is_loaded_by_plugin && std.mem.eql(u8, _.path, other.path);
    }
}

pub fn statIdentity(path: []const u8): FileIdentity? {
    if (builtin.os.tag == .windows || path.len == 0) return null;
    const st = std.posix.fstatat(std.posix.AT.FDCWD, path, 0) catch return null;
    return FileIdentity{ dev: @intCast(st.dev), ino: @intCast(st.ino) };
}

pub fn isSameFile(a: []const u8, b: []const u8): bool {
    const id_a = statIdentity(a) ?? return false;
    const id_b = statIdentity(b) ?? return false;
    return id_a.eql(id_b);
}

fn basenameOf(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path[i + 1..];
    }
    return path;
}

fn dirnameOf(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path[0..i];
    }
    return "";
}

pub fn hashOfName(path: []const u8): u64 {
    const base = basenameOf(path);
    let h = std.hash.Wyhash.init(0);
    for (b of base) {
        const lower: [1]u8 = [std.ascii.toLower(b)];
        h.update(&lower);
    }
    return h.final();
}

pub fn isInPackage(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "node_modules") != null;
}

pub struct OverwriteMatch {
    input: InputFile,
    is_warning_only: bool,
}

pub struct OverwriteReport {
    ptr: ([*]OverwriteMatch!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    build_failed: bool = false,

    static fn init(): OverwriteReport { return OverwriteReport{}; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const OverwriteMatch {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn containsInput(input: InputFile): bool {
        for (m of _.slice()) { if (m.input.eql(input)) return true; }
        return false;
    }
    fn push(*_, item: OverwriteMatch) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(OverwriteMatch, new_cap) catch @panic("OOM");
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
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Checks whether any relative output in `outputs` (under `output_dir`) would overwrite an input file.
pub fn checkOverwrite(
    allow_overwrite: bool,
    output_dir: []const u8,
    outputs: []const []const u8,
    inputs: []const InputFile,
): OverwriteReport {
    if (allow_overwrite || outputs.len == 0 || inputs.len == 0) return OverwriteReport.init();
    let report = OverwriteReport.init();
    const dir_in_pkg = isInPackage(output_dir);

    for (input of inputs) {
        if (report.containsInput(input)) continue;
        const in_hash = hashOfName(input.path);
        const input_in_pkg = isInPackage(dirnameOf(input.path));
        for (out_rel of outputs) {
            if (hashOfName(out_rel) != in_hash) continue;
            if (input_in_pkg && !(dir_in_pkg || isInPackage(out_rel))) continue;
            let full = OwnedPathBuf.init();
            full.appendSlice(output_dir);
            if (output_dir.len > 0 && output_dir[output_dir.len - 1] != '/') full.push('/');
            full.appendSlice(out_rel);
            if (isSameFile(full.slice(), input.path)) {
                report.push(OverwriteMatch{ input: input, is_warning_only: input.is_loaded_by_plugin });
                if (!input.is_loaded_by_plugin) report.build_failed = true;
                break;
            }
        }
    }
    return move report;
}
