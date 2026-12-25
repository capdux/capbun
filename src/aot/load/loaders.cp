// Source: bun-v1.5.0 src/aot/load/loaders.rs | Eco: decouple

pub enum Loader: u8 {
    Jsx,
    Js,
    Ts,
    Tsx,
    Css,
    File,
    Json,
    Jsonc,
    Toml,
    Wasm,
    Napi,
    Base64,
    Dataurl,
    Text,
    Bunsh,
    Sqlite,
    SqliteEmbedded,
    Html,
    Yaml,
    Json5,
    Md,
    Xml,
    Binary,
    Empty,
    Copy,
    LocalCss,
    GlobalCss,

    fn reads_raw_bytes(): bool {
        switch (_) {
            .Wasm, .Sqlite, .SqliteEmbedded, .Binary, .Napi => return true,
            else => return false,
        }
    }
}

pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx }

pub struct HostLoader {
    raw: u8 = 0,

    fn eql(other: HostLoader): bool {
        return _.raw == other.raw;
    }
}

pub enum HostLoaderKind {
    ByName,
    Loader: Loader,
}

pub struct LoaderMapping {
    ext: []const u8,
    loader: Loader,
}

pub const BY_NAME = HostLoader{ raw: 0 };

pub const ALL_LOADERS: [27]Loader = [
    .Jsx, .Js, .Ts, .Tsx, .Css, .File, .Json, .Jsonc, .Toml,
    .Wasm, .Napi, .Base64, .Dataurl, .Text, .Bunsh, .Sqlite,
    .SqliteEmbedded, .Html, .Yaml, .Json5, .Md, .Xml, .Binary,
    .Empty, .Copy, .LocalCss, .GlobalCss,
];

pub const DEFAULT_LOADERS: [22]LoaderMapping = [
    LoaderMapping{ ext: ".js", loader: .Jsx },
    LoaderMapping{ ext: ".jsx", loader: .Jsx },
    LoaderMapping{ ext: ".mjs", loader: .Js },
    LoaderMapping{ ext: ".cjs", loader: .Js },
    LoaderMapping{ ext: ".ts", loader: .Ts },
    LoaderMapping{ ext: ".mts", loader: .Ts },
    LoaderMapping{ ext: ".cts", loader: .Ts },
    LoaderMapping{ ext: ".tsx", loader: .Tsx },
    LoaderMapping{ ext: ".css", loader: .Css },
    LoaderMapping{ ext: ".json", loader: .Json },
    LoaderMapping{ ext: ".jsonc", loader: .Jsonc },
    LoaderMapping{ ext: ".json5", loader: .Json5 },
    LoaderMapping{ ext: ".toml", loader: .Toml },
    LoaderMapping{ ext: ".yaml", loader: .Yaml },
    LoaderMapping{ ext: ".yml", loader: .Yaml },
    LoaderMapping{ ext: ".wasm", loader: .Wasm },
    LoaderMapping{ ext: ".node", loader: .Napi },
    LoaderMapping{ ext: ".txt", loader: .Text },
    LoaderMapping{ ext: ".html", loader: .Html },
    LoaderMapping{ ext: ".md", loader: .Md },
    LoaderMapping{ ext: ".xml", loader: .Xml },
    LoaderMapping{ ext: ".sh", loader: .Bunsh },
];

pub fn host_number(loader: Loader): u8 {
    switch (loader) {
        .Jsx => return 1,
        .Js => return 2,
        .Ts => return 3,
        .Tsx => return 4,
        .Css => return 5,
        .File => return 6,
        .Json => return 7,
        .Jsonc => return 8,
        .Toml => return 9,
        .Wasm => return 10,
        .Napi => return 11,
        .Base64 => return 12,
        .Dataurl => return 13,
        .Text => return 14,
        .Bunsh => return 15,
        .Sqlite => return 16,
        .SqliteEmbedded => return 17,
        .Html => return 18,
        .Yaml => return 19,
        .Json5 => return 20,
        .Md => return 21,
        .Xml => return 22,
        .Binary => return 23,
        .Empty => return 24,
        .Copy => return 25,
        .LocalCss => return 26,
        .GlobalCss => return 27,
    }
}

pub fn loader_from_host_number(number: u8): Loader? {
    switch (number) {
        1 => return .Jsx,
        2 => return .Js,
        3 => return .Ts,
        4 => return .Tsx,
        5 => return .Css,
        6 => return .File,
        7 => return .Json,
        8 => return .Jsonc,
        9 => return .Toml,
        10 => return .Wasm,
        11 => return .Napi,
        12 => return .Base64,
        13 => return .Dataurl,
        14 => return .Text,
        15 => return .Bunsh,
        16 => return .Sqlite,
        17 => return .SqliteEmbedded,
        18 => return .Html,
        19 => return .Yaml,
        20 => return .Json5,
        21 => return .Md,
        22 => return .Xml,
        23 => return .Binary,
        24 => return .Empty,
        25 => return .Copy,
        26 => return .LocalCss,
        27 => return .GlobalCss,
        else => return null,
    }
}

pub fn loader_name(loader: Loader): []const u8 {
    switch (loader) {
        .Jsx => return "jsx",
        .Js => return "js",
        .Ts => return "ts",
        .Tsx => return "tsx",
        .Css => return "css",
        .File => return "file",
        .Json => return "json",
        .Jsonc => return "jsonc",
        .Toml => return "toml",
        .Wasm => return "wasm",
        .Napi => return "napi",
        .Base64 => return "base64",
        .Dataurl => return "dataurl",
        .Text => return "text",
        .Bunsh => return "bunsh",
        .Sqlite => return "sqlite",
        .SqliteEmbedded => return "sqlite_embedded",
        .Html => return "html",
        .Yaml => return "yaml",
        .Json5 => return "json5",
        .Md => return "md",
        .Xml => return "xml",
        .Binary => return "binary",
        .Empty => return "empty",
        .Copy => return "copy",
        .LocalCss => return "local_css",
        .GlobalCss => return "global_css",
    }
}

fn path_basename(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path[i + 1..];
    }
    return path;
}

fn path_extension(path: []const u8): []const u8 {
    const base = path_basename(path);
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (dot > 0) return base[dot..];
    }
    return "";
}

fn is_jsonc_config_name(base: []const u8): bool {
    if (std.mem.eql(u8, base, "package.json") || std.mem.eql(u8, base, "bun.lock") || std.mem.eql(u8, base, "jsconfig.json")) {
        return true;
    }
    if (std.mem.startsWith(u8, base, "tsconfig") && std.mem.endsWith(u8, base, ".json")) {
        return base.len == 13 || base[8] == '.';
    }
    return false;
}

pub fn loader_named_by_path(table: []const LoaderMapping, path: []const u8): Loader? {
    const base = path_basename(path);
    if (is_jsonc_config_name(base)) return .Jsonc;
    const ext = path_extension(path);
    if (ext.len == 0) return null;
    for (entry of table) {
        if (std.mem.eql(u8, entry.ext, ext)) return entry.loader;
    }
    if (std.mem.eql(u8, ext, ".sqlite") || std.mem.eql(u8, ext, ".db")) return .Sqlite;
    return null;
}

pub fn loader_by_path_or(table: []const LoaderMapping, path: []const u8, unnamed: Loader): Loader {
    if (found := loader_named_by_path(table, path)) return found;
    if (path_extension(path).len == 0) return .Tsx;
    return unnamed;
}

pub fn loader_by_name(path: []const u8): Loader {
    return loader_by_path_or(&DEFAULT_LOADERS, path, .File);
}

pub fn loader_by_path(table: []const LoaderMapping, path: []const u8, kind: CodeImportKind): Loader {
    const unnamed: Loader = switch (kind) {
        .EntryPoint => .Tsx,
        .Require => .Ts,
        .Import => .File,
    };
    return loader_by_path_or(table, path, unnamed);
}

pub fn parses_text_as_data(loader: Loader): bool {
    switch (loader) {
        .Json, .Jsonc, .Json5, .Toml, .Yaml, .Text => return true,
        else => return false,
    }
}

pub fn to_host_loader(loader: Loader, path: []const u8): HostLoader {
    if (loader == loader_by_name(path)) return BY_NAME;
    return HostLoader{ raw: host_number(loader) };
}

pub fn to_host_loader_of_attribute(loader: Loader): HostLoader {
    return HostLoader{ raw: host_number(loader) };
}

pub fn host_loader_kind(loader: HostLoader): HostLoaderKind? {
    if (loader.raw == BY_NAME.raw) return .ByName;
    if (found := loader_from_host_number(loader.raw)) {
        return HostLoaderKind{ Loader: found };
    }
    return null;
}

pub fn script_kind_of(loader: Loader): ScriptKind? {
    switch (loader) {
        .Js => return .Js,
        .Jsx => return .Jsx,
        .Ts => return .Ts,
        .Tsx => return .Tsx,
        else => return null,
    }
}

pub fn gives_data(loader: Loader): bool {
    switch (loader) {
        .Jsx, .Js, .Ts, .Tsx, .Wasm, .Napi => return false,
        .Bunsh, .Md, .Html, .Css, .LocalCss, .GlobalCss, .File, .Json, .Jsonc,
        .Toml, .Base64, .Dataurl, .Text, .Sqlite, .SqliteEmbedded, .Yaml,
        .Json5, .Binary, .Empty, .Copy, .Xml => return true,
    }
}

pub fn is_taken_by_written_type(own_loader: Loader, written: Loader): bool {
    switch (written) {
        .Json, .Jsonc, .Json5 => return own_loader == .Json || own_loader == .Jsonc || own_loader == .Json5,
        .Text => return own_loader == .Text || own_loader == .File,
        .Binary => return own_loader == .Binary || own_loader == .File,
        else => return own_loader == written,
    }
}
