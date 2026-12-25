// Source: bun-v1.5.0 src/aot/load/modules_with_queries.rs | Eco: decouple

pub const START_OF_QUERY: []const u8 = "%3f";

pub struct ModuleWithQuery {
    file: std.array_list.Managed(u8),
    query: std.array_list.Managed(u8),
    wrapper: std.array_list.Managed(u8)?,
    ~init() {
        _.file.deinit();
        _.query.deinit();
        if (w := _.wrapper) { let mut_w = w; mut_w.deinit(); }
    }
}

pub struct ModulesWithQueries {
    allocator: std.mem.Allocator,
    keys: std.array_list.Managed(std.array_list.Managed(u8)),
    modules: std.StringHashMap(ModuleWithQuery),
    phase_keys: std.array_list.Managed(std.array_list.Managed(u8)),
    targets_of_phases: std.StringHashMap(std.array_list.Managed(u8)?),

    static fn init(allocator: std.mem.Allocator): ModulesWithQueries {
        return ModulesWithQueries{
            allocator: allocator,
            keys: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            modules: std.StringHashMap(ModuleWithQuery).init(allocator),
            phase_keys: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            targets_of_phases: std.StringHashMap(std.array_list.Managed(u8)?).init(allocator),
        };
    }

    ~init() {
        let mod_it = _.modules.iterator();
        while (entry := mod_it.next()) {
            entry.value_ptr.*.~init();
        }
        _.modules.deinit();
        for (*k of _.keys.items) k.deinit();
        _.keys.deinit();
        let phase_it = _.targets_of_phases.iterator();
        while (entry := phase_it.next()) {
            if (target := entry.value_ptr.*) {
                let mut_t = target;
                mut_t.deinit();
            }
        }
        _.targets_of_phases.deinit();
        for (*k of _.phase_keys.items) k.deinit();
        _.phase_keys.deinit();
    }

    fn copy_bytes(bytes: []const u8): std.array_list.Managed(u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(bytes)?;
        return buf;
    }

    fn add(*_, file: []const u8, query: []const u8): std.array_list.Managed(u8)! {
        std.debug.assert(std.mem.startsWith(u8, query, "?"));
        let path = create_path(_.allocator, file, query)?;
        errdefer path.deinit();
        const constructor = find_worker_constructor(query);
        if (constructor != null) path.appendSlice(".mjs")?;
        if (_.modules.get(path.items) == null) {
            let key_buf = _.copy_bytes(path.items)?;
            const key_slice = key_buf.items;
            _.keys.append(key_buf)?;
            let file_buf = _.copy_bytes(file)?;
            errdefer file_buf.deinit();
            let query_buf = _.copy_bytes(query)?;
            errdefer query_buf.deinit();
            let wrapper: std.array_list.Managed(u8)? = null;
            if (ctor := constructor) wrapper = write_worker_wrapper(_.allocator, file, ctor)?;
            const module = ModuleWithQuery{ file: file_buf, query: query_buf, wrapper: wrapper };
            _.modules.put(key_slice, move module)?;
        }
        return path;
    }

    fn add_text(*_, file: []const u8, specifier: []const u8, text: []const u8)! {
        let pair = create_path_of_text(_.allocator, file, specifier)?;
        defer pair.query.deinit();
        defer pair.path.deinit();
        if (_.modules.get(pair.path.items) == null) {
            let key_buf = _.copy_bytes(pair.path.items)?;
            const key_slice = key_buf.items;
            _.keys.append(key_buf)?;
            let file_buf = _.copy_bytes(file)?;
            errdefer file_buf.deinit();
            let query_buf = _.copy_bytes(pair.query.items)?;
            errdefer query_buf.deinit();
            let text_buf = _.copy_bytes(text)?;
            errdefer text_buf.deinit();
            const module = ModuleWithQuery{ file: file_buf, query: query_buf, wrapper: text_buf };
            _.modules.put(key_slice, move module)?;
        }
    }

    fn add_module_of_phase(*_, file: []const u8, name: []const u8, text: []const u8, target: ([]const u8)?): std.array_list.Managed(u8)! {
        _.add_text(file, name, text)?;
        let pair = create_path_of_text(_.allocator, file, name)?;
        defer pair.query.deinit();
        errdefer pair.path.deinit();
        if (_.targets_of_phases.get(pair.path.items) == null) {
            let key_buf = _.copy_bytes(pair.path.items)?;
            const key_slice = key_buf.items;
            _.phase_keys.append(key_buf)?;
            let target_buf: std.array_list.Managed(u8)? = null;
            if (t := target) target_buf = _.copy_bytes(t)?;
            _.targets_of_phases.put(key_slice, target_buf)?;
        }
        return pair.path;
    }

    fn is_module_of_phase(path: []const u8): bool { return _.find(path) != null && _.targets_of_phases.get(path) != null; }

    fn target_of_phase(path: []const u8): ([]const u8)? {
        if (entry := _.targets_of_phases.get(path)) {
            if (target := entry) return target.items;
        }
        return null;
    }

    fn find_text(allocator: std.mem.Allocator, file: []const u8, specifier: []const u8): std.array_list.Managed(u8)? {
        let pair = create_path_of_text(allocator, file, specifier) catch return null;
        defer pair.query.deinit();
        if (_.modules.get(pair.path.items) != null) return pair.path;
        pair.path.deinit();
        return null;
    }

    fn find(path: []const u8): (*const ModuleWithQuery)? {
        return if (std.mem.indexOf(u8, path, START_OF_QUERY) != null) _.modules.getPtr(path) else null;
    }

    fn text_in_place_of_file(path: []const u8): ([]const u8)? {
        if (mod := _.find(path)) {
            if (w := mod.wrapper) return w.items;
        }
        return null;
    }

    fn file_behind(path: []const u8): []const u8 {
        return if (mod := _.find(path)) mod.file.items else path;
    }
}

pub struct PathOfText { query: std.array_list.Managed(u8), path: std.array_list.Managed(u8) }

pub fn basename_bytes(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path[i + 1..];
    }
    return path;
}

pub fn hex_byte_lower(byte: u8): [2]u8 {
    const digits = "0123456789abcdef";
    const out: [2]u8 = [ digits[byte >> 4], digits[byte & 0x0f] ];
    return out;
}

pub fn has_vite_suffix(query: []const u8): bool {
    const parameters = if (std.mem.startsWith(u8, query, "?")) query[1..] else query;
    let it = std.mem.splitScalar(u8, parameters, '&');
    while (part := it.next()) {
        if (std.mem.eql(u8, part, "raw") || std.mem.eql(u8, part, "url")
            || std.mem.eql(u8, part, "worker") || std.mem.eql(u8, part, "sharedworker"))
        {
            return true;
        }
    }
    return false;
}

pub fn find_worker_constructor(query: []const u8): ([]const u8)? {
    const parameters = if (std.mem.startsWith(u8, query, "?")) query[1..] else query;
    let first_ctor: ([]const u8)? = null;
    let asks_for_path = false;
    let it = std.mem.splitScalar(u8, parameters, '&');
    while (part := it.next()) {
        if (std.mem.eql(u8, part, "url")) {
            asks_for_path = true;
        } else if (first_ctor == null) {
            if (std.mem.eql(u8, part, "worker")) first_ctor = "Worker";
            else if (std.mem.eql(u8, part, "sharedworker")) first_ctor = "SharedWorker";
        }
    }
    if (asks_for_path) return null;
    return first_ctor;
}

fn append_json_quoted(out: *std.array_list.Managed(u8), text: []const u8)! {
    out.append('"')?;
    for (byte of text) {
        switch (byte) {
            '"' => out.appendSlice("\\\"")?,
            '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?,
            '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?,
            else => {
                if (byte < 0x20) {
                    const hex = hex_byte_lower(byte);
                    out.appendSlice("\\u00")?;
                    out.appendSlice(&hex)?;
                } else {
                    out.append(byte)?;
                }
            },
        }
    }
    out.append('"')?;
}

pub fn write_worker_wrapper(
    allocator: std.mem.Allocator,
    file: []const u8,
    constructor: []const u8,
): std.array_list.Managed(u8)! {
    const name = basename_bytes(file);
    let has_special = false;
    for (b of name) {
        if (b == '#' || b == '%' || b == '\\') { has_special = true; break; }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("export default function WorkerWrapper(options) {\n  return new ")?;
    out.appendSlice(constructor)?;
    out.append('(')?;
    let prefixed = std.array_list.Managed(u8).init(allocator);
    defer prefixed.deinit();
    if (has_special) {
        out.appendSlice("import.meta.dir + ")?;
        prefixed.append('/')?;
        prefixed.appendSlice(name)?;
        append_json_quoted(*out, prefixed.items)?;
    } else {
        out.appendSlice("new URL(")?;
        prefixed.appendSlice("./")?;
        prefixed.appendSlice(name)?;
        append_json_quoted(*out, prefixed.items)?;
        out.appendSlice(", import.meta.url)")?;
    }
    out.appendSlice(", { type: \"module\", name: options?.name });\n}\n")?;
    return out;
}

pub fn create_path_of_text(allocator: std.mem.Allocator, file: []const u8, specifier: []const u8): PathOfText! {
    let query = std.array_list.Managed(u8).init(allocator);
    errdefer query.deinit();
    query.append('?')?;
    query.appendSlice(specifier)?;
    let path = create_path(allocator, file, query.items)?;
    errdefer path.deinit();
    path.appendSlice(".mjs")?;
    return PathOfText{ query: query, path: path };
}

pub fn create_path(allocator: std.mem.Allocator, file: []const u8, query: []const u8): std.array_list.Managed(u8)! {
    const base = basename_bytes(file);
    const name_start = file.len - base.len;
    const name = file[name_start..];
    const dot_pos = std.mem.indexOfScalar(u8, name, '.') ?? name.len;
    const stem_end = name_start + dot_pos;
    let path = std.array_list.Managed(u8).init(allocator);
    errdefer path.deinit();
    path.ensureTotalCapacity(file.len + 3 * query.len)?;
    path.appendSlice(file[0..stem_end])?;
    for (byte of query) {
        if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_' || byte == '-') {
            path.append(byte)?;
        } else {
            const digits = hex_byte_lower(byte);
            path.append('%')?;
            path.append(digits[0])?;
            path.append(digits[1])?;
        }
    }
    path.appendSlice(file[stem_end..])?;
    return path;
}
