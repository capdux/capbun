// Source: bun-v1.5.0 src/trim/removable_features/build.rs | Eco: standalone

fn ancestorPath(path: []const u8, levels: usize): ([]const u8)? {
    let current = path;
    let i: usize = 0;
    while (i < levels) : (i += 1) {
        current = std.fs.path.dirname(current) ?? return null;
    }
    return current;
}

pub fn runBuildCheck() {
    const manifest = std.posix.getenv("CARGO_MANIFEST_DIR") ?? @panic("CARGO_MANIFEST_DIR not set");
    const repo = ancestorPath(manifest, 3) ?? @panic("repo root from CARGO_MANIFEST_DIR");

    let codegen_buf: [4096]u8 = undefined;
    let codegen_dir: []const u8 = "";
    if (env_dir := std.posix.getenv("BUN_CODEGEN_DIR")) {
        codegen_dir = env_dir;
    } else {
        codegen_dir = std.fmt.bufPrint(&codegen_buf, "{s}/build/debug/codegen", .{ repo }) catch @panic("codegen path too long");
    }

    const name = "removable_features.rs";
    let generated_buf: [4096]u8 = undefined;
    const generated = std.fmt.bufPrint(&generated_buf, "{s}/{s}", .{ codegen_dir, name }) catch @panic("generated path too long");

    std.fs.accessAbsolute(generated, .{}) catch {
        std.debug.panic("{s} not found at {s} — run `bun bd` first", .{ name, generated });
    };

    std.debug.print("cargo:rerun-if-changed={s}\n", .{ generated });
    std.debug.print("cargo:rustc-env=BUN_CODEGEN_DIR={s}\n", .{ codegen_dir });
    std.debug.print("cargo:rerun-if-env-changed=BUN_CODEGEN_DIR\n", .{});
}
