// Source: bun-v1.5.0 src/aot/module_keys.rs | Eco: standalone

pub enum Loader: u8 {
    Js,
    Jsx,
    Ts,
    Tsx,
    Css,
    LocalCss,
    GlobalCss,
    Json,
    Jsonc,
    Json5,
    Toml,
    Yaml,
    Xml,
    Text,
    File,
    Napi,
    Wasm,
    Html,
    Binary,
    Empty,
    Sqlite,
    SqliteEmbedded,
    Bunsh,

    static fn fromString(ext: []const u8): Loader? {
        const s = if (ext.len > 0 && ext[0] == '.') ext[1..] else ext;
        if (std.mem.eql(u8, s, "js") || std.mem.eql(u8, s, "mjs") || std.mem.eql(u8, s, "cjs")) return .Js;
        if (std.mem.eql(u8, s, "jsx")) return .Jsx;
        if (std.mem.eql(u8, s, "ts") || std.mem.eql(u8, s, "mts") || std.mem.eql(u8, s, "cts")) return .Ts;
        if (std.mem.eql(u8, s, "tsx")) return .Tsx;
        if (std.mem.eql(u8, s, "css")) return .Css;
        if (std.mem.eql(u8, s, "json")) return .Json;
        if (std.mem.eql(u8, s, "jsonc")) return .Jsonc;
        if (std.mem.eql(u8, s, "json5")) return .Json5;
        if (std.mem.eql(u8, s, "toml")) return .Toml;
        if (std.mem.eql(u8, s, "yaml") || std.mem.eql(u8, s, "yml")) return .Yaml;
        if (std.mem.eql(u8, s, "xml")) return .Xml;
        if (std.mem.eql(u8, s, "text") || std.mem.eql(u8, s, "txt")) return .Text;
        if (std.mem.eql(u8, s, "file")) return .File;
        if (std.mem.eql(u8, s, "node") || std.mem.eql(u8, s, "napi")) return .Napi;
        if (std.mem.eql(u8, s, "wasm")) return .Wasm;
        if (std.mem.eql(u8, s, "html")) return .Html;
        if (std.mem.eql(u8, s, "binary") || std.mem.eql(u8, s, "bytes")) return .Binary;
        if (std.mem.eql(u8, s, "empty")) return .Empty;
        if (std.mem.eql(u8, s, "sqlite")) return .Sqlite;
        if (std.mem.eql(u8, s, "sh") || std.mem.eql(u8, s, "bunsh")) return .Bunsh;
        return null;
    }

    static fn fromTypeAttribute(attr: []const u8): Loader? {
        return Loader.fromString(attr);
    }
}

pub struct LoaderMapping {
    extension: []const u8,
    loader: Loader,
}

pub fn stampOfFile(written_seconds: i64, written_nanoseconds: i64, size: u64): u64 {
    const sec: u64 = @bitCast(written_seconds);
    const nsec: u64 = @bitCast(written_nanoseconds);
    const written = (sec *% 1_000_000_000) +% nsec;
    return (written ^ std.math.rotl(u64, size, 44)) | 1;
}

pub const DEFAULT_LOADERS: [20]LoaderMapping = [
    LoaderMapping{ extension: ".cjs", loader: .Js },
    LoaderMapping{ extension: ".css", loader: .Css },
    LoaderMapping{ extension: ".cts", loader: .Ts },
    LoaderMapping{ extension: ".html", loader: .Html },
    LoaderMapping{ extension: ".js", loader: .Jsx },
    LoaderMapping{ extension: ".json", loader: .Json },
    LoaderMapping{ extension: ".json5", loader: .Json5 },
    LoaderMapping{ extension: ".jsonc", loader: .Jsonc },
    LoaderMapping{ extension: ".jsx", loader: .Jsx },
    LoaderMapping{ extension: ".mjs", loader: .Js },
    LoaderMapping{ extension: ".mts", loader: .Ts },
    LoaderMapping{ extension: ".node", loader: .Napi },
    LoaderMapping{ extension: ".text", loader: .Text },
    LoaderMapping{ extension: ".toml", loader: .Toml },
    LoaderMapping{ extension: ".ts", loader: .Ts },
    LoaderMapping{ extension: ".tsx", loader: .Tsx },
    LoaderMapping{ extension: ".txt", loader: .Text },
    LoaderMapping{ extension: ".wasm", loader: .Wasm },
    LoaderMapping{ extension: ".yaml", loader: .Yaml },
    LoaderMapping{ extension: ".yml", loader: .Yaml },
];

pub fn loaderByName(path: []const u8): Loader {
    return loaderByPathOr(&DEFAULT_LOADERS, path, .File);
}

/// Each ending that `table` reads with another loader than `DEFAULT_LOADERS` do, a zero byte, the type attribute of that loader, a zero byte.
pub fn encodeLoadersGivenToBuild(
    allocator: std.mem.Allocator,
    table: []const LoaderMapping,
): std.array_list.Managed(u8)! {
    let encoded = std.array_list.Managed(u8).init(allocator);
    for (entry of table) {
        const default_found = loaderNamedByPath(&DEFAULT_LOADERS, entry.extension);
        if (default_found != entry.loader) {
            encoded.appendSlice(entry.extension)?;
            encoded.append(0)?;
            encoded.appendSlice(typeAttributeOf(entry.loader))?;
            encoded.append(0)?;
        }
    }
    return move encoded;
}

pub const TYPE_PREFIX: []const u8 = "type=";

/// For a form whose path has `TYPE_PREFIX` in it: the path it would have without, a zero byte, its path, a zero byte.
pub fn encodePrefixedForm(
    allocator: std.mem.Allocator,
    public_path: []const u8,
    query: []const u8,
): (std.array_list.Managed(u8))?! {
    const file = pathWithoutForm(public_path) ?? return null;
    const suffix = public_path[file.len..];
    if (suffix.len <= 1 || !std.mem.startsWith(u8, suffix[1..], TYPE_PREFIX)) return null;
    let word = suffix[(1 + TYPE_PREFIX.len)..];
    while (std.mem.startsWith(u8, word, TYPE_PREFIX)) {
        word = word[TYPE_PREFIX.len..];
    }
    if (!std.mem.endsWith(u8, file, query)) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(file)?;
    out.append('?')?;
    out.appendSlice(word)?;
    out.append(0)?;
    out.appendSlice(public_path)?;
    out.append(0)?;
    return move out;
}

/// For code that a type attribute asked for, the same: `file_name` and `query` are those of the module.
pub fn encodeCodeForm(
    allocator: std.mem.Allocator,
    public_path: []const u8,
    file_name: []const u8,
    query: []const u8,
    loader: Loader,
): std.array_list.Managed(u8)! {
    const has_suffix = hasFormSuffix(public_path, file_name, query, loader);
    let base = public_path;
    if (has_suffix) {
        if (file := pathWithoutForm(public_path)) {
            base = file;
        }
    }
    let without_prefix = pathOfForm(allocator, base, loader)?;
    defer without_prefix.deinit();
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(without_prefix.items)?;
    out.append(0)?;
    out.appendSlice(public_path)?;
    out.append(0)?;
    return move out;
}

fn findFormInBuild(loaders_given_to_build: []const u8, without_prefix: []const u8): ([]const u8)? {
    let it = std.mem.splitScalar(u8, loaders_given_to_build, 0);
    while (true) {
        const given = it.next() ?? break;
        const public_path = it.next() ?? break;
        if (std.mem.eql(u8, given, without_prefix)) return public_path;
    }
    return null;
}

fn loaderByNameInBuild(loaders_given_to_build: []const u8, path: []const u8): Loader {
    const ext = extensionOf(path);
    if (ext.len > 0) {
        let it = std.mem.splitScalar(u8, loaders_given_to_build, 0);
        while (true) {
            const given = it.next() ?? break;
            const type_attr = it.next() ?? break;
            if (std.mem.eql(u8, given, ext)) {
                return Loader.fromTypeAttribute(type_attr) ?? .File;
            }
        }
    }
    return loaderByName(path);
}

pub fn loaderByPathOr(table: []const LoaderMapping, path: []const u8, unnamed: Loader): Loader {
    if (loader := loaderNamedByPath(table, path)) return loader;
    if (extensionOf(path).len == 0) return .Tsx;
    return unnamed;
}

pub fn filenameOf(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path[(i + 1)..];
    }
    return path;
}

pub fn extensionOf(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        const byte = path[i];
        if (byte == '.') return path[i..];
        if (byte == '/' || byte == '\\') break;
    }
    return "";
}

pub fn compareBytes(first: []const u8, second: []const u8): std.math.Order {
    return std.mem.order(u8, first, second);
}

pub fn loaderNamedByPath(table: []const LoaderMapping, path: []const u8): Loader? {
    const ext = extensionOf(path);
    let found: Loader? = null;
    if (ext.len > 0) {
        let lo: usize = 0;
        let hi: usize = table.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = compareBytes(table[mid].extension, ext);
            if (ord == .eq) {
                found = table[mid].loader;
                break;
            }
            if (ord == .lt) lo = mid + 1 else hi = mid;
        }
        if (found == null) {
            found = Loader.fromString(ext);
        }
    }
    const may_be_jsonc = found == null || found == .Json;
    if (may_be_jsonc && isJsoncFileName(filenameOf(path))) {
        return .Jsonc;
    }
    return found;
}

fn isJsoncFileName(file_name: []const u8): bool {
    const is_ts_cfg = std.mem.startsWith(u8, file_name, "tsconfig.")
        || std.mem.startsWith(u8, file_name, "jsconfig.");
    return std.mem.eql(u8, file_name, "package.json")
        || std.mem.eql(u8, file_name, "bun.lock")
        || std.mem.endsWith(u8, file_name, ".jsonc")
        || (is_ts_cfg && std.mem.endsWith(u8, file_name, ".json"));
}

pub fn loaderName(loader: Loader): []const u8 {
    return switch (loader) {
        .Js => "js",
        .Jsx => "jsx",
        .Ts => "ts",
        .Tsx => "tsx",
        .Css => "css",
        .LocalCss => "local_css",
        .GlobalCss => "global_css",
        .Json => "json",
        .Jsonc => "jsonc",
        .Json5 => "json5",
        .Toml => "toml",
        .Yaml => "yaml",
        .Xml => "xml",
        .Text => "text",
        .File => "file",
        .Napi => "napi",
        .Wasm => "wasm",
        .Html => "html",
        .Binary => "binary",
        .Empty => "empty",
        .Sqlite => "sqlite",
        .SqliteEmbedded => "sqlite_embedded",
        .Bunsh => "bunsh",
    };
}

pub fn typeAttributeOf(loader: Loader): []const u8 {
    return switch (loader) {
        .SqliteEmbedded => "sqlite",
        else => loaderName(loader),
    };
}

pub fn pathOfForm(allocator: std.mem.Allocator, path: []const u8, loader: Loader): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(path)?;
    out.append('?')?;
    out.appendSlice(loaderName(loader))?;
    return move out;
}

pub fn pathOfFormWithPrefixes(
    allocator: std.mem.Allocator,
    path: []const u8,
    loader: Loader,
    prefix_count: usize,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(path)?;
    out.append('?')?;
    let i: usize = 0;
    while (i < prefix_count) : (i += 1) {
        out.appendSlice(TYPE_PREFIX)?;
    }
    out.appendSlice(loaderName(loader))?;
    return move out;
}

pub fn pathWithoutForm(path: []const u8): ([]const u8)? {
    const mark = std.mem.lastIndexOfScalar(u8, path, '?') ?? return null;
    return path[0..mark];
}

pub fn hasFormSuffix(path: []const u8, file_name: []const u8, query: []const u8, loader: Loader): bool {
    const file = pathWithoutForm(path) ?? return false;
    const suffix = path[file.len..];
    if (suffix.len <= 1) return false;
    let word = suffix[1..];
    while (std.mem.startsWith(u8, word, TYPE_PREFIX)) {
        word = word[TYPE_PREFIX.len..];
    }
    return std.mem.eql(u8, word, loaderName(loader))
        && !std.mem.endsWith(u8, file_name, suffix)
        && std.mem.endsWith(u8, file, query);
}

pub fn isCode(loader: Loader): bool {
    return switch (loader) {
        .Js, .Jsx, .Ts, .Tsx => true,
        else => false,
    };
}

pub fn parsesTextAsData(loader: Loader): bool {
    return switch (loader) {
        .Json, .Jsonc, .Json5, .Toml, .Yaml, .Xml, .Text => true,
        else => false,
    };
}

pub fn makesValuesAtLoad(loader: Loader): bool {
    return switch (loader) {
        .Json, .Jsonc, .Json5, .Toml, .Yaml, .Xml,
        .Binary, .Empty, .File, .Wasm, .Css, .LocalCss, .GlobalCss, .Html => true,
        else => false,
    };
}

pub struct PlacesOfForm {
    path_of_form: std.array_list.Managed(u8),
    is_form_without_attributes: bool,

    ~init() { _.path_of_form.deinit(); }
}

pub const DATABASE_NAMESPACE: []const u8 = "database";

pub fn nameOfDatabase(allocator: std.mem.Allocator, specifier: []const u8): std.array_list.Managed(u8)! {
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    const is_abs = specifier.len > 0 && (specifier[0] == '/' || specifier[0] == '\\');
    let i: usize = 0;
    while (i < specifier.len) {
        while (i < specifier.len && (specifier[i] == '/' || specifier[i] == '\\')) : (i += 1) {}
        const start = i;
        while (i < specifier.len && specifier[i] != '/' && specifier[i] != '\\') : (i += 1) {}
        if (i == start) break;
        const seg = specifier[start..i];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0 && !std.mem.eql(u8, parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                parts.append(seg)?;
            }
        } else {
            parts.append(seg)?;
        }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    if (is_abs) {
        out.append('/')?;
    } else if (parts.items.len == 0 || !std.mem.eql(u8, parts.items[0], "..")) {
        out.appendSlice("./")?;
    }
    for (idx of 0..parts.items.len) {
        if (idx > 0) out.append('/')?;
        out.appendSlice(parts.items[idx])?;
    }
    return move out;
}

pub fn placesOfForm(
    allocator: std.mem.Allocator,
    path: []const u8,
    type_attribute: []const u8,
    loaders_given_to_build: []const u8,
): PlacesOfForm?! {
    const loader = Loader.fromTypeAttribute(type_attribute) ?? return null;
    if (isCode(loader)) {
        let p = pathOfForm(allocator, path, loader)?;
        defer p.deinit();
        const found = findFormInBuild(loaders_given_to_build, p.items) ?? return null;
        let out = std.array_list.Managed(u8).init(allocator);
        out.appendSlice(found)?;
        return PlacesOfForm{ path_of_form: move out, is_form_without_attributes: false };
    }
    const has_form = parsesTextAsData(loader) || loader == .Sqlite || loader == .File || loader == .Binary;
    if (!has_form) return null;
    if (std.mem.startsWith(u8, path, "./") || std.mem.startsWith(u8, path, "../")) {
        if (loader != .Sqlite) return null;
        let db_name = nameOfDatabase(allocator, path)?;
        defer db_name.deinit();
        let out = std.array_list.Managed(u8).init(allocator);
        out.appendSlice(DATABASE_NAMESPACE)?;
        out.append(':')?;
        out.appendSlice(db_name.items)?;
        return PlacesOfForm{ path_of_form: move out, is_form_without_attributes: false };
    }
    const has_query = std.mem.indexOfScalar(u8, path, '?') != null;
    const read_by_build_with = loaderByNameInBuild(loaders_given_to_build, path);
    let without_prefix = pathOfForm(allocator, path, loader)?;
    if (found := findFormInBuild(loaders_given_to_build, without_prefix.items)) {
        without_prefix.clearRetainingCapacity();
        without_prefix.appendSlice(found)?;
    }
    return PlacesOfForm{
        path_of_form: move without_prefix,
        is_form_without_attributes: !isUrlWithText(path) && !has_query && loader == read_by_build_with,
    };
}

pub fn pathOfDefaultForm(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8))?! {
    const loader = loaderByName(path);
    if (isUrlWithText(path) || !parsesTextAsData(loader)) return null;
    return pathOfForm(allocator, path, loader)?;
}

pub fn isUrlWithText(path: []const u8): bool {
    return std.mem.startsWith(u8, path, "data:");
}

pub fn isNameOfText(path: []const u8): bool {
    return std.mem.startsWith(u8, path, "data:") || std.mem.startsWith(u8, path, "blob:");
}

fn hashHalf(which: u8, loader: Loader, text: []const u8): u64 {
    let hasher = std.hash.Wyhash.init(0);
    const prefix: [2]u8 = [which, @intFromEnum(loader)];
    hasher.update(&prefix);
    hasher.update(text);
    return hasher.final();
}

pub fn nameOfText(allocator: std.mem.Allocator, loader: Loader, text: []const u8): std.array_list.Managed(u8)! {
    const first = hashHalf(0, loader, text);
    const second = hashHalf(1, loader, text);
    let out = std.array_list.Managed(u8).init(allocator);
    let buf: [64]u8 = undefined;
    const formatted = std.fmt.bufPrint(
        &buf,
        "blob:{x:0>8}-{x:0>4}-{x:0>4}-{x:0>4}-{x:0>12}",
        .{
            first >> 32,
            (first >> 16) & 0xffff,
            first & 0xffff,
            second >> 48,
            second & 0xffff_ffff_ffff,
        },
    ) catch "";
    out.appendSlice(formatted)?;
    return move out;
}
