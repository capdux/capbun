// Source: bun-v1.5.0 src/aot/load/installed_packages.rs | Eco: decouple

pub const MAX_NAME_LENGTH: usize = 214;

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }

pub enum Place: u8 {
    NodeModules,
    CachedByName,
    CachedBySource,
}

pub struct Package {
    folder: []const u8,
    name_in_path: []const u8,
    place: Place,
}

pub struct PackageHost {
    case_mode: CaseSensitivity = .Sensitive,

    fn case_sensitivity(): CaseSensitivity { return _.case_mode; }
    fn realpath(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(path)?;
        return out;
    }
    fn is_file(path: []const u8): bool { * = path; return false; }
    fn read(path: []const u8): ([]const u8)? { * = path; return null; }
    fn parse_package_name(text: []const u8): ([]const u8)? {
        const needle = "\"name\"";
        const pos = std.mem.indexOf(u8, text, needle) ?? return null;
        const after = text[pos + needle.len..];
        const colon = std.mem.indexOfScalar(u8, after, ':') ?? return null;
        const val_part = std.mem.trimLeft(u8, after[colon + 1..], " \t\r\n");
        if (val_part.len < 2 || val_part[0] != '"') return null;
        const end = std.mem.indexOfScalarPos(u8, val_part, 1, '"') ?? return null;
        return val_part[1..end];
    }
}

pub fn basename_path(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return path[i + 1..end];
    }
    return path[0..end];
}

pub fn parent_directory(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            if (i == 0) return "/";
            return path[0..i];
        }
    }
    return "";
}

pub fn contains_path(outer: []const u8, inner: []const u8, case_mode: CaseSensitivity): bool {
    if (outer.len == 0 || inner.len < outer.len) return false;
    const prefix_matches = if (case_mode == .Sensitive)
        std.mem.eql(u8, inner[0..outer.len], outer)
    else
        std.ascii.eqlIgnoreCase(inner[0..outer.len], outer);
    if (!prefix_matches) return false;
    if (inner.len == outer.len) return true;
    if (outer.len == 1 && outer[0] == '/') return true;
    return inner[outer.len] == '/';
}

pub fn join_inside(allocator: std.mem.Allocator, folder: []const u8, child: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(folder)?;
    if (folder.len == 0 || folder[folder.len - 1] != '/') out.append('/')?;
    out.appendSlice(child)?;
    return out;
}

pub fn is_scope(folder_name: []const u8): bool {
    if (folder_name.len < 2 || folder_name[0] != '@') return false;
    return std.mem.indexOfScalar(u8, folder_name[1..], '@') == null;
}

pub fn is_node_modules(folder: []const u8): bool {
    return std.ascii.eqlIgnoreCase(basename_path(folder), "node_modules");
}

pub fn version_in_cache(folder_name: []const u8): ([]const u8)? {
    const at_pos = std.mem.indexOfScalar(u8, folder_name, '@') ?? return null;
    const pkg = folder_name[0..at_pos];
    const ver = folder_name[at_pos + 1..];
    const sep = std.mem.lastIndexOf(u8, ver, "@@@") ?? return null;
    const cache_ver = ver[sep + 3..];
    const ver_digit = ver.len > 0 && std.ascii.isDigit(ver[0]);
    const cache_digit = cache_ver.len > 0 && std.ascii.isDigit(cache_ver[0]);
    if (pkg.len > 0 && ver_digit && cache_digit) {
        return folder_name[pkg.len..];
    }
    return null;
}

pub fn package_at(folder: []const u8): Package? {
    const folder_name = basename_path(folder);
    const parent = parent_directory(folder);
    const parent_base = basename_path(parent);
    let holder = parent;
    let scoped_name = folder_name;
    if (is_scope(parent_base)) {
        const start = parent.len - parent_base.len;
        holder = parent_directory(parent);
        scoped_name = folder[start..];
    }
    if (std.mem.startsWith(u8, folder_name, "@G@")
        || std.mem.startsWith(u8, folder_name, "@GH@")
        || std.mem.startsWith(u8, folder_name, "@T@"))
    {
        return Package{ folder: folder, name_in_path: folder_name, place: .CachedBySource };
    }
    if (ver := version_in_cache(folder_name)) {
        const end = scoped_name.len - ver.len;
        return Package{ folder: folder, name_in_path: scoped_name[0..end], place: .CachedByName };
    }
    if (is_node_modules(holder) && !is_scope(folder_name)) {
        return Package{ folder: folder, name_in_path: scoped_name, place: .NodeModules };
    }
    return null;
}

pub type HasManifestFn = *const fn (*const void, []const u8): bool;

pub fn find_package(folders: []const []const u8, has_manifest: HasManifestFn, ctx: *const void): Package? {
    let found: Package? = null;
    let i = folders.len;
    while (i > 0) {
        i -= 1;
        if (inner := package_at(folders[i])) {
            let take = inner.place == .NodeModules;
            if (!take) {
                if (outer := found) {
                    take = has_manifest(ctx, inner.folder)
                        || (outer.place == .NodeModules && !has_manifest(ctx, outer.folder));
                } else {
                    take = true;
                }
            }
            if (take) found = inner;
        }
    }
    return found;
}

pub fn is_allowed_in_name(cp: u21): bool {
    if (cp == '-' || cp == '.' || cp == '~') return true;
    if (cp == 0x200C || cp == 0x200D) return false;
    if (cp < 0x80) {
        const b: u8 = @intCast(cp);
        return std.ascii.isAlphanumeric(b) || b == '_' || b == '$';
    }
    if (cp == 0x00AD || cp == 0xFEFF || (cp >= 0x200B && cp <= 0x200F)
        || (cp >= 0x2028 && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069)
        || (cp >= 0x0080 && cp <= 0x009F))
    {
        return false;
    }
    return true;
}

fn is_package_name_part(part: []const u8): bool {
    if (part.len == 0) return false;
    const view = std.unicode.Utf8View.init(part) catch return false;
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        if (!is_allowed_in_name(cp)) return false;
    }
    return true;
}

pub fn is_package_name(text: []const u8): bool {
    if (text.len > MAX_NAME_LENGTH) return false;
    if (text.len > 0 && text[0] == '@') {
        const slash = std.mem.indexOfScalar(u8, text[1..], '/') ?? return false;
        const scope = text[1..1 + slash];
        const rest = text[2 + slash..];
        return is_package_name_part(scope) && is_package_name_part(rest);
    }
    return is_package_name_part(text);
}

pub fn printable_name(allocator: std.mem.Allocator, name_in_path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(name_in_path.len)?;
    let i: usize = 0;
    while (i < name_in_path.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(name_in_path[i]) catch {
            out.appendSlice("\xef\xbf\xbd")?;
            i += 1;
            continue;
        };
        if (i + seq_len > name_in_path.len) {
            out.appendSlice("\xef\xbf\xbd")?;
            break;
        }
        const cp = std.unicode.utf8Decode(name_in_path[i..i + seq_len]) catch {
            out.appendSlice("\xef\xbf\xbd")?;
            i += 1;
            continue;
        };
        const is_quote = cp == '\'' || cp == '"' || cp == '`';
        const is_punct = cp < 0x80 && std.ascii.isPrint(@intCast(cp)) && !std.ascii.isAlphanumeric(@intCast(cp)) && cp != ' ' && !is_quote;
        if (is_punct || is_allowed_in_name(cp)) {
            out.appendSlice(name_in_path[i..i + seq_len])?;
        } else {
            out.appendSlice("\xef\xbf\xbd")?;
        }
        i += seq_len;
    }
    return out;
}

pub fn is_loose_in_node_modules(path: []const u8): bool {
    const folder = parent_directory(path);
    return is_node_modules(folder)
        || (is_scope(basename_path(folder)) && is_node_modules(parent_directory(folder)));
}

pub struct InstalledPackages {
    allocator: std.mem.Allocator,
    host: *const PackageHost,
    project_root: std.array_list.Managed(u8),
    cache_keys: std.array_list.Managed(std.array_list.Managed(u8)),
    names_in_manifests: std.StringHashMap(std.array_list.Managed(u8)?),

    static fn init(allocator: std.mem.Allocator, host: *const PackageHost, native_project_root: []const u8): InstalledPackages! {
        let root = host.realpath(allocator, native_project_root)?;
        return InstalledPackages{
            allocator: allocator,
            host: host,
            project_root: root,
            cache_keys: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            names_in_manifests: std.StringHashMap(std.array_list.Managed(u8)?).init(allocator),
        };
    }

    ~init() {
        _.project_root.deinit();
        let it = _.names_in_manifests.valueIterator();
        while (v := it.next()) {
            if (buf := v.*) { let m = buf; m.deinit(); }
        }
        _.names_in_manifests.deinit();
        for (*k of _.cache_keys.items) k.deinit();
        _.cache_keys.deinit();
    }

    fn holds_project(folder: []const u8): bool {
        return contains_path(folder, _.project_root.items, _.host.case_sensitivity());
    }

    fn has_manifest(folder: []const u8): bool {
        let manifest_path = join_inside(_.allocator, folder, "package.json") catch return false;
        defer manifest_path.deinit();
        return _.host.is_file(manifest_path.items);
    }

    fn folders_around(path: []const u8): std.array_list.Managed([]const u8)! {
        let folders = std.array_list.Managed([]const u8).init(_.allocator);
        errdefer folders.deinit();
        const is_in_project = contains_path(_.project_root.items, path, _.host.case_sensitivity());
        let cur = parent_directory(path);
        while (cur.len > 0) {
            if (is_in_project && _.holds_project(cur)) break;
            folders.append(cur)?;
            if (std.mem.eql(u8, cur, "/")) break;
            cur = parent_directory(cur);
        }
        return folders;
    }

    fn read_name(folder: []const u8): std.array_list.Managed(u8)? {
        let path = join_inside(_.allocator, folder, "package.json") catch return null;
        defer path.deinit();
        if (!_.host.is_file(path.items)) return null;
        const text = _.host.read(path.items) ?? return null;
        const name = _.host.parse_package_name(text) ?? return null;
        if (!is_package_name(name)) return null;
        let out = std.array_list.Managed(u8).init(_.allocator);
        out.appendSlice(name) catch { out.deinit(); return null; };
        return out;
    }

    fn name_in_manifest(*_, folder: []const u8): ([]const u8)? {
        if (existing := _.names_in_manifests.get(folder)) {
            if (b := existing) return b.items;
            return null;
        }
        let key_buf = std.array_list.Managed(u8).init(_.allocator);
        key_buf.appendSlice(folder) catch { key_buf.deinit(); return null; };
        const key = key_buf.items;
        _.cache_keys.append(key_buf) catch { key_buf.deinit(); return null; };
        let name = _.read_name(folder);
        _.names_in_manifests.put(key, name) catch {
            if (b := name) { let m = b; m.deinit(); }
            return null;
        };
        if (saved := _.names_in_manifests.get(key)) {
            if (b := saved) return b.items;
        }
        return null;
    }

    fn name_of_linked_package_with(*_, path: []const u8): ([]const u8)? {
        let folders = _.folders_around(path) catch return null;
        defer folders.deinit();
        for (folder of folders.items) {
            if (is_node_modules(folder)) break;
            if (name := _.name_in_manifest(folder)) return name;
        }
        return null;
    }

    fn name_of_package_with(*_, path: []const u8): std.array_list.Managed(u8)? {
        let folders = _.folders_around(path) catch return null;
        defer folders.deinit();
        const pkg = find_package(folders.items, check_manifest_cb, unsafe { @ptrCast(_) }) ?? return null;
        let below_end: usize = 0;
        while (below_end < folders.items.len && folders.items[below_end].len > pkg.folder.len) : (below_end += 1) {}
        let name_below: ([]const u8)? = null;
        let bi = below_end;
        while (bi > 0) {
            bi -= 1;
            if (n := _.name_in_manifest(folders.items[bi])) { name_below = n; break; }
        }
        if (_.holds_project(pkg.folder) && name_below != null) return null;
        let in_manifest: ([]const u8)? = null;
        switch (pkg.place) {
            .NodeModules => {
                if (std.mem.startsWith(u8, pkg.name_in_path, ".")) in_manifest = name_below;
            },
            .CachedByName => {
                if (std.mem.startsWith(u8, pkg.name_in_path, "@")) {
                    if (n := _.name_in_manifest(pkg.folder)) {
                        if (std.mem.eql(u8, n, basename_path(pkg.name_in_path))) in_manifest = n;
                    }
                }
            },
            .CachedBySource => in_manifest = _.name_in_manifest(pkg.folder),
        }
        if (found := in_manifest) {
            let out = std.array_list.Managed(u8).init(_.allocator);
            out.appendSlice(found) catch { out.deinit(); return null; };
            return out;
        }
        return printable_name(_.allocator, pkg.name_in_path) catch null;
    }

    fn is_installed_apart_from(path: []const u8, others: []const []const u8): bool {
        let folders = _.folders_around(path) catch return false;
        defer folders.deinit();
        const pkg = find_package(folders.items, check_manifest_cb, unsafe { @ptrCast(_) }) ?? return false;
        let inside_end: usize = 0;
        while (inside_end < folders.items.len && folders.items[inside_end].len >= pkg.folder.len) : (inside_end += 1) {}
        let has_any = false;
        let idx = inside_end;
        while (idx > 0) {
            idx -= 1;
            if (_.has_manifest(folders.items[idx])) { has_any = true; break; }
        }
        if (!has_any) return false;
        const mode = _.host.case_sensitivity();
        for (other of others) {
            if (contains_path(pkg.folder, other, mode)) return false;
        }
        return true;
    }
}

fn check_manifest_cb(ctx: *const void, folder: []const u8): bool {
    const inst: *const InstalledPackages = unsafe { @ptrCast(@alignCast(ctx)) };
    return inst.has_manifest(folder);
}
