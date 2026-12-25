// Source: bun-v1.5.0 src/aot/builtins/build.rs | Eco: standalone

pub const DEFAULT_CODEGEN_SUBPATH: string = "build/debug/codegen";
pub const CODEGEN_FILES: [4]string = [
    "aot_builtin_ids.rs",
    "aot_builtin_syntax.rs",
    "aot_builtin_table.rs",
    "aot_schema_builtins.rs",
];

pub struct BuildConfig {
    codegen_dir: string,
}

pub fn repoRootFromManifest(manifest_dir: string): string {
    const p1 = std.fs.path.dirname(manifest_dir) ?? @panic("repo root from CARGO_MANIFEST_DIR");
    const p2 = std.fs.path.dirname(p1) ?? @panic("repo root from CARGO_MANIFEST_DIR");
    return std.fs.path.dirname(p2) ?? @panic("repo root from CARGO_MANIFEST_DIR");
}

pub fn resolveCodegenDir(manifest_dir: string, codegen_env: string?, dir_buf: []u8): string! {
    if (env_dir := codegen_env) {
        return env_dir;
    }
    return std.fmt.bufPrint(dir_buf, "{s}/{s}", .{ repoRootFromManifest(manifest_dir), DEFAULT_CODEGEN_SUBPATH })?;
}

pub fn main()! {
    const manifest = std.posix.getenv("CARGO_MANIFEST_DIR") ?? @panic("CARGO_MANIFEST_DIR not set");
    let dir_buf: [2048]u8 = undefined;
    let file_buf: [2048]u8 = undefined;
    const codegen_dir = resolveCodegenDir(manifest, std.posix.getenv("BUN_CODEGEN_DIR"), dir_buf[0..])?;
    const stdout = std.io.getStdOut().writer();
    for (name of CODEGEN_FILES) {
        const table = std.fmt.bufPrint(file_buf[0..], "{s}/{s}", .{ codegen_dir, name })?;
        std.fs.accessAbsolute(table, .{}) catch {
            std.debug.panic("{s} not found at {s} — run `bun bd` first", .{ name, table });
        };
        stdout.print("cargo:rerun-if-changed={s}\n", .{ table })?;
    }
    stdout.print("cargo:rustc-env=BUN_CODEGEN_DIR={s}\n", .{ codegen_dir })?;
    stdout.print("cargo:rerun-if-env-changed=BUN_CODEGEN_DIR\n", .{})?;
}
