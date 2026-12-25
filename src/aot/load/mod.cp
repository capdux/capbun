// Source: bun-v1.5.0 src/aot/load/mod.rs | Eco: decouple

import builtin from "builtin";
import builtins_mod from "../builtins/mod.cp";

pub import builtin_uses from "./builtin_uses.cp";
pub import bun_run_parser from "./bun_run_parser.cp";
pub import bundled_commonjs from "./bundled_commonjs.cp";
pub import compiler_declarations from "./compiler_declarations.cp";
pub import defined_paths from "./defined_paths.cp";
pub import disk_delegation from "./disk_delegation.cp";
pub import globals_of_a_window from "./globals_of_a_window.cp";
pub import import_phases from "./import_phases.cp";
pub import loader_aliases from "./loader_aliases.cp";
pub import made_own_require from "./made_own_require.cp";
pub import manual_mocks from "./manual_mocks.cp";
pub import project from "./project.cp";
pub import runtime_types from "./runtime_types.cp";
pub import text_for_json_parse from "./text_for_json_parse.cp";

pub const PerProject = project.PerProject;
pub const ProgramFile = project.ProgramFile;
pub const ProjectId = project.ProjectId;
pub const Platforms = builtins_mod.Platforms;

pub const HOST_ROOT: []const u8 = "/$bun/";

pub fn host_platform(): Platforms {
    return switch (builtin.os.tag) {
        .macos => Platforms.DARWIN,
        .windows => Platforms.WINDOWS,
        .freebsd => Platforms.FREEBSD,
        else => Platforms.LINUX,
    };
}

pub fn is_host_path(path: []const u8): bool {
    return path.len >= HOST_ROOT.len && path[1] == HOST_ROOT[1] && std.mem.startsWith(u8, path, HOST_ROOT);
}

pub fn parent_directory(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[0..idx];
    }
    return "";
}

pub fn is_in_node_modules(path: []const u8): bool {
    return std.mem.indexOf(u8, parent_directory(path), "/node_modules/") != null;
}

pub fn contains_nul(path: []const u8): bool {
    return std.mem.indexOfScalar(u8, path, 0) != null;
}

pub fn read_file_bytes(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
    if (contains_nul(path)) return null;
    const file = std.fs.cwd().openFile(path, .{}) catch return null;
    defer file.close();
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = file.read(&chunk) catch return null;
        if (n == 0) break;
        out.appendSlice(chunk[0..n])?;
    }
    return out;
}

pub fn file_size(path: []const u8): u64? {
    if (contains_nul(path)) return null;
    const st = std.fs.cwd().statFile(path) catch return null;
    return st.size;
}
