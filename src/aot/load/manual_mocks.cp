// Source: bun-v1.5.0 src/aot/load/manual_mocks.rs | Eco: decouple

import resolve_mod from "../builtins/resolve.cp";

pub const Atom = resolve_mod.Atom; pub const ExprId = resolve_mod.ExprId;
pub const ImportSiteKind = resolve_mod.ImportSiteKind;

const EXTENSIONS: [9][]const u8 = [".tsx", ".ts", ".jsx", ".cts", ".cjs", ".js", ".mjs", ".mts", ".json"];

pub type IsFileFn = *const fn (*void, []const u8): bool;
pub struct IsFilePredicate { ctx: *void, check: IsFileFn, fn call(path: []const u8): bool { return _.check(_.ctx, path); } }
pub struct MockModuleInfo { path: []const u8, has_host_module: bool }
pub union(enum) MockCodeResolution { File: MockModuleInfo, ExternalUncompiled: []const u8, Other: void }
pub union(enum) MockImportSpecifier { Constant: Atom, Dynamic: void }
pub struct MockImportSite { kind: ImportSiteKind, specifier: MockImportSpecifier }
pub struct MockCallSite { callee: ExprId, arg_count: usize }
pub struct MockFinishedFile {
    path: []const u8, sites: []const MockImportSite, resolutions: []const MockCodeResolution,
    known_import_mock: Atom, known_require_mock: Atom,
    fn atom_bytes(a: Atom): []const u8 { * = a; return ""; }
    fn call_of_kind(kind: ImportSiteKind): MockCallSite? { * = kind; return null; }
    fn is_module_call_of_plugin(kind: ImportSiteKind): bool { * = kind; return false; }
    fn member_key_name(expr: ExprId): Atom? { * = expr; return null; }
}

fn concat3(allocator: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(a.len + b.len + c.len)?;
    out.appendSliceAssumeCapacity(a); out.appendSliceAssumeCapacity(b); out.appendSliceAssumeCapacity(c);
    return out;
}

fn parent_directory(path: []const u8): []const u8 { if (i := std.mem.lastIndexOfScalar(u8, path, '/')) return path[0..i]; return ""; }
fn basename(path: []const u8): []const u8 { if (i := std.mem.lastIndexOfScalar(u8, path, '/')) return path[i + 1 ..]; return path; }
fn is_in_node_modules_path(path: []const u8): bool { return std.mem.indexOf(u8, parent_directory(path), "/node_modules/") != null; }

fn find_file_at(allocator: std.mem.Allocator, move path: std.array_list.Managed(u8), is_file: IsFilePredicate): (std.array_list.Managed(u8)?)! {
    if (is_file.call(path.items)) return path;
    defer path.deinit();
    for (ext of EXTENSIONS) {
        let cand = concat3(allocator, path.items, "", ext)?;
        if (is_file.call(cand.items)) return cand; cand.deinit();
    }
    for (ext of EXTENSIONS) {
        let cand = concat3(allocator, path.items, "/index", ext)?;
        if (is_file.call(cand.items)) return cand; cand.deinit();
    }
    return null;
}

fn loads_manual_mock(file: *const MockFinishedFile, kind: ImportSiteKind): bool {
    const call = file.call_of_kind(kind) ?? return false;
    switch (kind) {
        .MockModule => return call.arg_count == 1 && !file.is_module_call_of_plugin(kind),
        .ImportByTestRunner, .RequireByTestRunner => {
            if (name := file.member_key_name(call.callee)) return name.raw == file.known_import_mock.raw || name.raw == file.known_require_mock.raw;
            return false;
        },
        else => return false,
    }
}

pub fn find_manual_mocks(allocator: std.mem.Allocator, file: *const MockFinishedFile, working_directory: []const u8, is_file: IsFilePredicate): std.array_list.Managed(std.array_list.Managed(u8))! {
    let found = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    errdefer { for (*item of found.items) item.deinit(); found.deinit(); }
    let idx: usize = 0;
    while (idx < file.sites.len && idx < file.resolutions.len) : (idx += 1) {
        const site = file.sites[idx];
        const written_atom = switch (site.specifier) { .Constant a => a, .Dynamic => continue };
        if (!loads_manual_mock(file, site.kind)) continue;
        const written = file.atom_bytes(written_atom);
        let candidate: std.array_list.Managed(u8)? = null;
        switch (file.resolutions[idx]) {
            .File m => {
                if (!m.has_host_module && !is_in_node_modules_path(m.path)) {
                    candidate = concat3(allocator, parent_directory(m.path), "/__mocks__/", basename(m.path))?;
                }
            },
            .ExternalUncompiled spec => {
                if (spec.len > 0 && (spec[0] == '.' || spec[0] == '/')) {
                    let joined = concat3(allocator, parent_directory(file.path), "/", written)?;
                    defer joined.deinit();
                    candidate = concat3(allocator, parent_directory(joined.items), "/__mocks__/", basename(joined.items))?;
                }
            },
            .Other => {},
        }
        if (candidate == null && !std.mem.startsWith(u8, written, ".") && !std.mem.startsWith(u8, written, "/")) {
            const name = if (std.mem.startsWith(u8, written, "node:")) written[5..] else written;
            candidate = concat3(allocator, working_directory, "/__mocks__/", name)?;
        }
        if (cand := candidate) {
            if (resolved := find_file_at(allocator, move cand, is_file)?) found.append(move resolved)?;
        }
    }
    return found;
}
