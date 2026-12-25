// Source: bun-v1.5.0 src/aot/load/compiler_declarations.rs | Eco: standalone

pub const PATH: []const u8 = "/$bun/types/bun-intrinsics.d.ts";

pub const TEXT: []const u8 =
    "declare module \"bun\" {\n" ++
    "  import * as BunModule from \"bun\";\n" ++
    "\n" ++
    "  type int32 = number & { readonly \"bun.int32\"?: true };\n" ++
    "\n" ++
    "  global {\n" ++
    "    export import Bun = BunModule;\n" ++
    "  }\n" ++
    "}\n" ++
    "\n" ++
    "declare module \"bun:bundle\" {\n" ++
    "  interface Registry {}\n" ++
    "\n" ++
    "  function feature(flag: Registry extends { features: infer Features extends string } ? Features : string): boolean;\n" ++
    "}\n";

pub struct SourcePair {
    path: []const u8,
    text: []const u8,
}

pub const PROGRAM_WITH_OTHER_DECLARATIONS: [3]SourcePair = [
    SourcePair{
        path: "main.ts",
        text: "/// <reference path=\"./other.d.ts\" />\n/// <reference path=\"./other-global.d.ts\" />\nexport {};",
    },
    SourcePair{
        path: "other.d.ts",
        text: "declare module \"bun\" {\n  type int32 = string;\n  function inspect(value: unknown): string;\n}\n",
    },
    SourcePair{
        path: "other-global.d.ts",
        text: "import * as BunModule from \"bun\";\ndeclare global {\n  export import Bun = BunModule;\n}\n",
    },
];

pub fn trim_ascii(slice: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = slice.len;
    while (start < end && std.ascii.isWhitespace(slice[start])) : (start += 1) {}
    while (end > start && std.ascii.isWhitespace(slice[end - 1])) : (end -= 1) {}
    return slice[start..end];
}

pub fn type_aliases(
    allocator: std.mem.Allocator,
    text: []const u8,
): std.array_list.Managed(std.array_list.Managed(u8))! {
    let aliases = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    errdefer {
        for (*item of aliases.items) item.deinit();
        aliases.deinit();
    }
    let is_open = false;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw_line := it.next()) {
        const line = trim_ascii(raw_line);
        if (is_open) {
            const last_idx = aliases.items.len - 1;
            aliases.items[last_idx].append(' ')?;
            aliases.items[last_idx].appendSlice(line)?;
        } else if (std.mem.startsWith(u8, line, "type ")) {
            let entry = std.array_list.Managed(u8).init(allocator);
            errdefer entry.deinit();
            entry.appendSlice(line)?;
            aliases.append(move entry)?;
        } else {
            continue;
        }
        is_open = std.mem.endsWith(u8, line, "{") || (is_open && !std.mem.eql(u8, line, "};"));
    }
    return aliases;
}

pub fn tagged_type_aliases(
    allocator: std.mem.Allocator,
    text: []const u8,
): std.array_list.Managed(std.array_list.Managed(u8))! {
    let all = type_aliases(allocator, text)?;
    let tagged = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    errdefer {
        for (*item of tagged.items) item.deinit();
        tagged.deinit();
    }
    for (*entry of all.items) {
        if (std.mem.indexOf(u8, entry.items, "\"bun.") != null) {
            let copy = std.array_list.Managed(u8).init(allocator);
            errdefer copy.deinit();
            copy.appendSlice(entry.items)?;
            tagged.append(move copy)?;
        }
        entry.deinit();
    }
    all.deinit();
    return tagged;
}

pub fn has_matching_alias(
    published: []const std.array_list.Managed(u8),
    needle: []const u8,
): bool {
    for (item of published) {
        if (std.mem.eql(u8, item.items, needle)) return true;
    }
    return false;
}

pub fn verify_tagged_aliases_in_published(
    allocator: std.mem.Allocator,
    published_text: []const u8,
): bool! {
    let tagged = tagged_type_aliases(allocator, TEXT)?;
    defer {
        for (*item of tagged.items) item.deinit();
        tagged.deinit();
    }
    if (tagged.items.len != 1) return false;
    let published = type_aliases(allocator, published_text)?;
    defer {
        for (*item of published.items) item.deinit();
        published.deinit();
    }
    for (alias of tagged.items) {
        if (!has_matching_alias(published.items, alias.items)) return false;
    }
    return true;
}
