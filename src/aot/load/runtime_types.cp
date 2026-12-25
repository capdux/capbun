// Source: bun-v1.5.0 src/aot/load/runtime_types.rs | Eco: decouple

import builtins_mod from "../builtins/mod.cp";
import table from "../builtins/table.cp";

pub const BuiltinName = builtins_mod.BuiltinName;

pub const TYPE_ROOT: []const u8 = "/$bun/packages/node_modules/@types";
pub const GLOBALS_OF_TEST_RUNNER: []const u8 = "/$bun/packages/node_modules/bun-types/test-globals.d.ts";

pub const OTHER_NAMES_OF_TEST_RUNNER_PATH: []const u8 = "/$bun/types/test-runner.d.ts";
pub const OTHER_NAMES_OF_TEST_RUNNER: []const u8 =
    "declare module \"@jest/globals\" {\n" ++
    "  export * from \"bun:test\";\n" ++
    "}\n" ++
    "declare module \"vitest\" {\n" ++
    "  export * from \"bun:test\";\n" ++
    "}\n";

pub const GLOBALS_THAT_NOTHING_DECLARES_PATH: []const u8 = "/$bun/types/globals.d.ts";

/// The module "bun" of a project that has not installed Bun's types.
pub const PROMISED_TYPES_PATH: []const u8 = "/$bun/types/promised.d.ts";
pub const PROMISED_TYPES: []const u8 =
    "declare module \"bun\" {\n" ++
    "  export type int32 = number;\n" ++
    "}\n";

pub const PACKAGES: []const u8 = "/$bun/packages/node_modules/";
const IN_ARCHIVE: []const u8 = "types/";

fn is_ident_start(byte: u8): bool {
    return std.ascii.isAlphabetic(byte) || byte == '_' || byte == '$';
}

fn is_valid_js_identifier(written: []const u8): bool {
    if (written.len == 0 || !is_ident_start(written[0])) return false;
    for (byte of written) {
        if (!is_ident_start(byte) && !std.ascii.isDigit(byte)) return false;
    }
    return true;
}

/// Each global of the run time, of type `any`.
pub fn globals_that_nothing_declares(allocator: std.mem.Allocator): std.array_list.Managed(u8)! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    let idx: usize = 0;
    while (idx < BuiltinName.COUNT) : (idx += 1) {
        const name = BuiltinName{ raw: u32(idx) };
        const written = table.text_of_name(name);
        const is_known_by_itself = std.mem.eql(u8, written, "undefined") || std.mem.eql(u8, written, "globalThis");
        if (is_valid_js_identifier(written) && !is_known_by_itself && !table.is_symbol_name(name) && table.global(name) != null) {
            text.appendSlice("declare var ")?;
            text.appendSlice(written)?;
            text.appendSlice(": any;\n")?;
        }
    }
    return text;
}

pub struct ArchiveFileEntry {
    path: std.array_list.Managed(u8), contents: std.array_list.Managed(u8),
    ~init() { _.path.deinit(); _.contents.deinit(); }
}

pub struct DirectoryEntries {
    files: std.array_list.Managed(std.array_list.Managed(u8)),
    directories: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() {
        for (*f of _.files.items) f.deinit(); _.files.deinit();
        for (*d of _.directories.items) d.deinit(); _.directories.deinit();
    }
}

pub struct ArchiveEntry { name: []const u8, data: []const u8 }

pub struct ArchiveView {
    entries: []const ArchiveEntry,
    fn has(name: []const u8): bool {
        for (e of _.entries) { if (std.mem.eql(u8, e.name, name)) return true; }
        return false;
    }
    fn read_slice(name: []const u8): ([]const u8)? {
        for (e of _.entries) { if (std.mem.eql(u8, e.name, name)) return e.data; }
        return null;
    }
    fn has_prefix(prefix: []const u8): bool {
        for (e of _.entries) { if (std.mem.startsWith(u8, e.name, prefix)) return true; }
        return false;
    }
}

fn name_in_archive(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
    if (!std.mem.startsWith(u8, path, PACKAGES)) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(IN_ARCHIVE)?;
    out.appendSlice(path[PACKAGES.len..])?;
    return out;
}

fn name_of_directory(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
    if (!std.mem.startsWith(u8, path, PACKAGES)) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(IN_ARCHIVE)?;
    out.appendSlice(path[PACKAGES.len..])?;
    out.append('/')?;
    return out;
}

pub fn is_file(allocator: std.mem.Allocator, archive: *const ArchiveView, path: []const u8): bool! {
    if (name := name_in_archive(allocator, path)?) {
        defer name.deinit();
        return archive.has(name.items);
    }
    return false;
}

pub fn is_dir(allocator: std.mem.Allocator, archive: *const ArchiveView, path: []const u8): bool! {
    if (name := name_of_directory(allocator, path)?) {
        defer name.deinit();
        return archive.has_prefix(name.items);
    }
    return false;
}

pub fn read(allocator: std.mem.Allocator, archive: *const ArchiveView, path: []const u8): (std.array_list.Managed(u8)?)! {
    if (name := name_in_archive(allocator, path)?) {
        defer name.deinit();
        if (bytes := archive.read_slice(name.items)) {
            let copy = std.array_list.Managed(u8).init(allocator);
            errdefer copy.deinit();
            copy.appendSlice(bytes)?;
            return copy;
        }
    }
    return null;
}

/// Every file of the packages, with its path.
pub fn read_all(allocator: std.mem.Allocator, archive: *const ArchiveView): std.array_list.Managed(ArchiveFileEntry)! {
    let out = std.array_list.Managed(ArchiveFileEntry).init(allocator);
    errdefer {
        for (*item of out.items) item.~init();
        out.deinit();
    }
    for (entry of archive.entries) {
        if (!std.mem.startsWith(u8, entry.name, IN_ARCHIVE)) continue;
        let p = std.array_list.Managed(u8).init(allocator);
        errdefer p.deinit();
        p.appendSlice(PACKAGES)?;
        p.appendSlice(entry.name[IN_ARCHIVE.len..])?;
        let c = std.array_list.Managed(u8).init(allocator);
        errdefer c.deinit();
        c.appendSlice(entry.data)?;
        out.append(ArchiveFileEntry{ path: move p, contents: move c })?;
    }
    return out;
}

pub fn entries(allocator: std.mem.Allocator, archive: *const ArchiveView, path: []const u8): DirectoryEntries! {
    let result = DirectoryEntries{
        files: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        directories: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
    };
    errdefer result.~init();
    const dir_opt = name_of_directory(allocator, path)?;
    if (directory := dir_opt) {
        defer directory.deinit();
        for (entry of archive.entries) {
            if (!std.mem.startsWith(u8, entry.name, directory.items)) continue;
            const rest = entry.name[directory.items.len..];
            if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
                const dir_name = rest[0..slash];
                const is_dup = result.directories.items.len > 0 &&
                    std.mem.eql(u8, result.directories.items[result.directories.items.len - 1].items, dir_name);
                if (!is_dup) {
                    let d = std.array_list.Managed(u8).init(allocator);
                    errdefer d.deinit();
                    d.appendSlice(dir_name)?;
                    result.directories.append(move d)?;
                }
            } else {
                let f = std.array_list.Managed(u8).init(allocator);
                errdefer f.deinit();
                f.appendSlice(rest)?;
                result.files.append(move f)?;
            }
        }
    }
    return result;
}
