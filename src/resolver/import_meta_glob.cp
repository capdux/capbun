// Source: bun-v1.5.0 src/resolver/import_meta_glob.rs | Eco: decouple

import { OwnedPathBuf } from "./browser_map.cp";

/// (absolute directory, glob relative to it)
pub struct GlobInDir {
    dir: OwnedPathBuf,
    glob: OwnedPathBuf,
    ~init() { _.dir.~init(); _.glob.~init(); }
}

pub struct TsConfigPathEntry { key: []const u8, targets: []const []const u8 }
pub struct TsConfigWildcardMatch { prefix: []const u8, suffix: []const u8, original_paths: []const []const u8 }
pub struct TsConfigPaths {
    base_url: []const u8,
    abs_base_url_for_paths: []const u8,
    has_base_url_flag: bool,
    entries: []const TsConfigPathEntry,
    fn hasBaseUrl(): bool { return _.has_base_url_flag; }
    fn matchPathsWildcard(glob: []const u8): TsConfigWildcardMatch? {
        let best_prefix_len: usize = 0; let best: TsConfigWildcardMatch? = null;
        for (entry of _.entries) {
            if (idx := imgIndexOfByte(entry.key, '*')) {
                const prefix = entry.key[0..idx]; const suffix = entry.key[idx + 1..entry.key.len];
                if (glob.len >= prefix.len + suffix.len && std.mem.startsWith(u8, glob, prefix) && std.mem.endsWith(u8, glob, suffix)) {
                    if (best == null || prefix.len > best_prefix_len) {
                        best_prefix_len = prefix.len;
                        best = TsConfigWildcardMatch{ prefix: prefix, suffix: suffix, original_paths: entry.targets };
                    }
                }
            }
        }
        return best;
    }
}

pub enum GlobEsmStatus: u8 { Exact, ExactEndsWithStar, Inexact, Undefined, ModuleNotFound }
pub struct PackageImportsResolution { status: GlobEsmStatus, path: []const u8 }
pub const ResolveImportsFn = *const fn ([]const u8, []const []const u8) PackageImportsResolution;
pub struct PackageImportsInfo { package_dir: []const u8, resolve_imports: ResolveImportsFn? }
pub struct GlobDirInfo {
    abs_path: []const u8,
    real_dir_path: ([]const u8)?,
    tsconfig: (*const TsConfigPaths)?,
    package_imports: (*const PackageImportsInfo)?,
}

fn imgIsSep(b: u8): bool { return b == '/' || b == '\\'; }
fn imgIndexOfByte(s: []const u8, needle: u8): usize? { let i: usize = 0; while (i < s.len) : (i += 1) { if (s[i] == needle) return i; } return null; }
fn imgSwapBytes(bytes: []const u8, src: u8, dst: u8): OwnedPathBuf { let out = OwnedPathBuf.empty(); out.reserve(bytes.len); for (b of bytes) { out.appendByte(if (b == src) dst else b); } return move out; }
fn imgToPortable(bytes: []const u8): OwnedPathBuf { return imgSwapBytes(bytes, '\\', '/'); }
fn imgWithoutLeadingSep(s: []const u8): []const u8 { let start: usize = 0; while (start < s.len && imgIsSep(s[start])) { start += 1; } return s[start..s.len]; }
fn imgResolveDir(base: []const u8, rel: []const u8): OwnedPathBuf {
    let out = OwnedPathBuf.fromSlice(base);
    if (rel.len > 0) { if (out.len_val > 0 && !imgIsSep(out.slice()[out.len_val - 1]) && !imgIsSep(rel[0])) out.appendByte('/'); out.appendSlice(rel); }
    return move out;
}
fn imgPathThroughLink(dir_info: GlobDirInfo, dir: []const u8): OwnedPathBuf? {
    if (dir_info.real_dir_path == null) return null;
    const real = dir_info.real_dir_path.?;
    if (!std.mem.startsWith(u8, dir, real)) return null;
    let out = OwnedPathBuf.fromSlice(dir_info.abs_path);
    out.appendSlice(dir[real.len..dir.len]);
    return move out;
}

pub struct ImportMetaGlobResolver {
    import_conditions: []const []const u8,
    fn isTypeOnlyTsconfigPath(path: []const u8): bool {
        return std.mem.endsWith(u8, path, ".d.ts") || std.mem.endsWith(u8, path, ".d.mts") || std.mem.endsWith(u8, path, ".d.cts");
    }

    /// Resolves a pattern like `@/pages/*.tsx` or `#pages/*.tsx`, in the same order as an import path.
    fn importMetaGlobAlias(*_, dir_info: GlobDirInfo, real_dir_info: GlobDirInfo?, glob: []const u8): GlobInDir? {
        if (real_dir := real_dir_info) {
            if (found := _.importMetaGlobAliasIn(real_dir, glob)) {
                if (linked := imgPathThroughLink(dir_info, found.dir.slice())) {
                    return GlobInDir{ dir: move linked, glob: OwnedPathBuf.fromSlice(found.glob.slice()) };
                }
                return move found;
            }
        }
        return _.importMetaGlobAliasIn(dir_info, glob);
    }

    fn importMetaGlobAliasIn(*_, dir_info: GlobDirInfo, glob: []const u8): GlobInDir? {
        if (tsconfig := dir_info.tsconfig) { if (found := _.importMetaGlobInTsconfigPaths(tsconfig, glob)) return move found; }
        if (glob.len > 0 && glob[0] == '#') { if (found := _.importMetaGlobInPackageImports(dir_info, glob)) return move found; }
        if (dir_info.tsconfig == null) return null;
        const tsconfig = dir_info.tsconfig.?;
        if (!tsconfig.hasBaseUrl()) return null;
        return GlobInDir{ dir: OwnedPathBuf.fromSlice(tsconfig.base_url), glob: OwnedPathBuf.fromSlice(glob) };
    }

    /// Like Vite, only uses the first substitution.
    fn importMetaGlobInTsconfigPaths(*_, tsconfig: *const TsConfigPaths, glob: []const u8): GlobInDir? {
        let original_paths: []const []const u8 = []; let matched_text: []const u8 = ""; let found_exact = false;
        for (entry of tsconfig.entries) { if (std.mem.eql(u8, entry.key, glob)) { original_paths = entry.targets; found_exact = true; break; } }
        if (!found_exact) {
            const wc_opt = tsconfig.matchPathsWildcard(glob); if (wc_opt == null) return null;
            const wildcard = wc_opt.?; original_paths = wildcard.original_paths;
            matched_text = glob[wildcard.prefix.len..glob.len - wildcard.suffix.len];
        }
        let chosen: ([]const u8)? = null;
        for (candidate of original_paths) { if (!_.isTypeOnlyTsconfigPath(candidate)) { chosen = candidate; break; } }
        if (chosen == null) return null;
        const original_path = chosen.?;
        let before = original_path; let after: []const u8 = "";
        if (star := imgIndexOfByte(original_path, '*')) { before = original_path[0..star]; after = original_path[star + 1..original_path.len]; }
        let name_start: usize = 0; let i = before.len;
        while (i > 0) { i -= 1; if (imgIsSep(before[i])) { name_start = i + 1; break; } }
        let dir = imgResolveDir(tsconfig.abs_base_url_for_paths, before[0..name_start]);
        let out_glob = OwnedPathBuf.fromSlice(before[name_start..before.len]);
        out_glob.appendSlice(matched_text); out_glob.appendSlice(after);
        return GlobInDir{ dir: move dir, glob: move out_glob };
    }

    fn importMetaGlobInPackageImports(dir_info: GlobDirInfo, glob: []const u8): GlobInDir? {
        if (dir_info.package_imports == null) return null;
        const pkg = dir_info.package_imports.?;
        if (pkg.resolve_imports == null) return null;
        const resolve_fn = pkg.resolve_imports.?;
        const ESCAPE: u8 = 1;
        const specifier = imgSwapBytes(glob, '\\', ESCAPE);
        const resolution = resolve_fn(specifier.slice(), _.import_conditions);
        if (resolution.status != .Exact && resolution.status != .ExactEndsWithStar && resolution.status != .Inexact) return null;
        const portable = imgToPortable(resolution.path);
        const restored = imgSwapBytes(portable.slice(), ESCAPE, '\\');
        return GlobInDir{ dir: OwnedPathBuf.fromSlice(pkg.package_dir), glob: OwnedPathBuf.fromSlice(imgWithoutLeadingSep(restored.slice())) };
    }
}
