// Source: bun-v1.5.0 src/aot/build.rs | Eco: standalone

pub const CODEGEN_TABLES: [6][]const u8 = [
    "aot_builtin_ids.rs",
    "aot_builtin_syntax.rs",
    "aot_builtin_table.rs",
    "aot_schema.rs",
    "aot_schema_builtins.rs",
    "aot_schema_interface.rs",
];

pub fn resolveCodegenDir(allocator: std.mem.Allocator): std.array_list.Managed(u8)! {
    if (dir := std.posix.getenv("BUN_CODEGEN_DIR")) {
        let env_out = std.array_list.Managed(u8).init(allocator);
        env_out.appendSlice(dir)?;
        return move env_out;
    }
    const manifest = std.posix.getenv("CARGO_MANIFEST_DIR") ?? return error.MissingManifestDir;
    const parent1 = std.fs.path.dirname(manifest) ?? return error.InvalidManifestDir;
    const repo = std.fs.path.dirname(parent1) ?? return error.InvalidManifestDir;
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(repo)?;
    out.appendSlice("/build/debug/codegen")?;
    return move out;
}

pub fn verifyCodegenTables(allocator: std.mem.Allocator, codegen_dir: []const u8)! {
    const stdout = std.io.getStdOut().writer();
    for (name of CODEGEN_TABLES) {
        let table_path = std.array_list.Managed(u8).init(allocator);
        defer table_path.deinit();
        table_path.appendSlice(codegen_dir)?;
        table_path.append('/')?;
        table_path.appendSlice(name)?;
        std.fs.accessAbsolute(table_path.items, .{}) catch {
            std.debug.panic("{s} not found at {s} — run `bun bd` first", .{ name, table_path.items });
        };
        stdout.print("cargo:rerun-if-changed={s}\n", .{table_path.items})?;
    }
    stdout.print("cargo:rustc-env=BUN_CODEGEN_DIR={s}\n", .{codegen_dir})?;
    stdout.print("cargo:rerun-if-env-changed=BUN_CODEGEN_DIR\n", .{})?;
}

pub fn runBuildScript(allocator: std.mem.Allocator)! {
    let codegen_dir = resolveCodegenDir(allocator)?;
    defer codegen_dir.deinit();
    verifyCodegenTables(allocator, codegen_dir.items)?;
}
