// Source: bun-v1.5.0 src/bundler/resolve_for_plugin.rs | Eco: decouple

import bmap from "../resolver/browser_map.cp";

const OwnedPathBuf = bmap.OwnedPathBuf;

pub const DISABLED_URL = "data:application/javascript,";

pub enum ExternalKind: u8 { None, External, ExternalRewritePath }

pub struct ResolvedPathView {
    text: []const u8,
    namespace: []const u8,
    is_file: bool,
}

pub struct ResolverResultView {
    path: ResolvedPathView? = null,
    external_kind: ExternalKind = .None,
    has_side_effects: bool = true,

    fn isExternal(): bool { return _.external_kind != .None; }
}

pub struct ResolveSuccess {
    path: OwnedPathBuf,
    namespace: OwnedPathBuf,
    suffix: OwnedPathBuf,
    external: bool,
    is_side_effect_free: bool,

    ~init() { _.path.~init(); _.namespace.~init(); _.suffix.~init(); }
}

/// Normalizes a plugin `resolveDir`: virtual modules from Rollup plugins begin with NUL.
pub fn sanitizeResolveDir(resolve_dir: []const u8): []const u8 {
    if (std.mem.indexOfScalar(u8, resolve_dir, 0) != null) return "";
    return resolve_dir;
}

pub struct SplitSuffixResult {
    path: []const u8,
    suffix: []const u8,
}

/// Splits a query/hash suffix (`?query` or `#hash`) from a module specifier.
pub fn splitSuffix(specifier: []const u8): SplitSuffixResult? {
    const idx = std.mem.indexOfAny(u8, specifier, "?#") ?? return null;
    if (idx == 0) return null;
    return SplitSuffixResult{ path: specifier[0..idx], suffix: specifier[idx..] };
}

/// Returns `true` for bare package specifiers (not relative, not absolute, not URL scheme).
pub fn isPackagePath(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    if (specifier[0] == '/' || specifier[0] == '\\' || specifier[0] == '.') return false;
    return std.mem.indexOf(u8, specifier, "://") == null;
}

/// Converts a `ResolverResultView` into the `ResolveSuccess` returned by `build.resolve()`.
pub fn toAnswer(result: ResolverResultView, specifier: []const u8): ResolveSuccess {
    let path_slice: []const u8 = DISABLED_URL;
    let ns_slice: []const u8 = "dataurl";
    if (p := result.path) {
        if (result.external_kind == .ExternalRewritePath) {
            path_slice = p.text;
            ns_slice = "";
        } else if (result.isExternal()) {
            path_slice = specifier;
            ns_slice = "";
        } else if (p.is_file) {
            path_slice = p.text;
            ns_slice = "file";
        } else {
            path_slice = p.text;
            ns_slice = p.namespace;
        }
    }
    let path_buf = OwnedPathBuf.init();
    path_buf.appendSlice(path_slice);
    let ns_buf = OwnedPathBuf.init();
    ns_buf.appendSlice(ns_slice);
    return ResolveSuccess{
        path: move path_buf,
        namespace: move ns_buf,
        suffix: OwnedPathBuf.init(),
        external: result.isExternal(),
        is_side_effect_free: !result.has_side_effects,
    };
}

/// Attaches a query/hash `suffix` onto a file-namespace `ResolveSuccess` by move.
pub fn withSuffix(move answer: ResolveSuccess, suffix: []const u8): ResolveSuccess {
    let out = move answer;
    out.suffix.appendSlice(suffix);
    return move out;
}
