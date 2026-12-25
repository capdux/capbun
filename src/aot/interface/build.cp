// Source: bun-v1.5.0 src/aot/interface/build.rs | Eco: standalone
pub const DEFAULT_CODEGEN_SUBPATH: string = "build/debug/codegen";
pub const SCHEMA_FILENAME: string = "aot_schema_interface.rs";

pub struct BuildPaths { codegen_dir: string, schema_path: string }

pub fn repoRootFromManifest(manifest_dir: string): string {
    const p1 = std.fs.path.dirname(manifest_dir) ?? @panic("repo root from CARGO_MANIFEST_DIR");
    const p2 = std.fs.path.dirname(p1) ?? @panic("repo root from CARGO_MANIFEST_DIR");
    return std.fs.path.dirname(p2) ?? @panic("repo root from CARGO_MANIFEST_DIR");
}

pub fn resolveBuildPaths(manifest_dir: string, codegen_env: string?, dir_buf: []u8, schema_buf: []u8): BuildPaths! {
    let codegen_dir: string = "";
    if (env_dir := codegen_env) {
        codegen_dir = env_dir;
    } else {
        codegen_dir = std.fmt.bufPrint(dir_buf, "{s}/{s}", .{ repoRootFromManifest(manifest_dir), DEFAULT_CODEGEN_SUBPATH })?;
    }
    const schema_path = std.fmt.bufPrint(schema_buf, "{s}/{s}", .{ codegen_dir, SCHEMA_FILENAME })?;
    return BuildPaths{ codegen_dir: codegen_dir, schema_path: schema_path };
}

pub fn main()! {
    const manifest = std.posix.getenv("CARGO_MANIFEST_DIR") ?? @panic("CARGO_MANIFEST_DIR not set");
    const codegen_env = std.posix.getenv("BUN_CODEGEN_DIR");
    let dir_buf: [2048]u8 = undefined;
    let schema_buf: [2048]u8 = undefined;
    const paths = resolveBuildPaths(manifest, codegen_env, dir_buf[0..], schema_buf[0..])?;
    std.fs.accessAbsolute(paths.schema_path, .{}) catch {
        std.debug.panic("aot_schema_interface.rs not found at {s} -- run `bun bd` first", .{ paths.schema_path });
    };
    const stdout = std.io.getStdOut().writer();
    stdout.print("cargo:rerun-if-changed={s}\n", .{ paths.schema_path })?;
    stdout.print("cargo:rustc-env=BUN_CODEGEN_DIR={s}\n", .{ paths.codegen_dir })?;
    stdout.print("cargo:rerun-if-env-changed=BUN_CODEGEN_DIR\n", .{})?;
}
