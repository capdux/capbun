// Source: bun-v1.5.0 src/aot/load/externals.rs | Eco: decouple

pub const MAX_PATH_BYTES: usize = 4096;
pub const PATH_SEP: u8 = '/';

pub enum CodeImportKind: u8 {
    EntryPoint,
    Import,
    Require,
}

pub struct PatternPair {
    prefix: []const u8,
    suffix: []const u8,
}

pub struct Externals {
    patterns: []const PatternPair = [],
    packages: []const []const u8 = [],
    paths: []const []const u8 = [],
    are_all_packages: bool = false,
}

pub type TsConfigPredicate = *const fn (*const void): bool;

pub fn is_absolute_path(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) {
        return true;
    }
    return false;
}

pub fn is_package_path(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    if (specifier[0] == '/' || specifier[0] == '\\') return false;
    if (specifier[0] == '.') {
        if (specifier.len == 1) return false;
        if (specifier[1] == '/' || specifier[1] == '\\') return false;
        if (specifier[1] == '.') {
            if (specifier.len == 2) return false;
            if (specifier[2] == '/' || specifier[2] == '\\') return false;
        }
    }
    if (is_absolute_path(specifier)) return false;
    return true;
}

pub fn resolve_joined_path(
    allocator: std.mem.Allocator,
    directory: []const u8,
    specifier: []const u8,
    trailing_sep: bool,
): std.array_list.Managed(u8)! {
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();

    let dir_it = std.mem.splitScalar(u8, directory, '/');
    while (seg := dir_it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0) * = parts.pop();
        } else {
            parts.append(seg)?;
        }
    }

    let spec_it = std.mem.splitScalar(u8, specifier, '/');
    while (seg := spec_it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0) * = parts.pop();
        } else {
            parts.append(seg)?;
        }
    }

    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (parts.items.len == 0) {
        out.append('/')?;
        return out;
    }
    for (seg of parts.items) {
        out.append('/')?;
        out.appendSlice(seg)?;
    }
    if (trailing_sep && out.items.len > 1) {
        out.append(PATH_SEP)?;
    }
    return out;
}

pub fn is_external(
    allocator: std.mem.Allocator,
    externals: *const Externals,
    specifier: []const u8,
    kind: CodeImportKind,
    directory: []const u8,
    is_named_by_tsconfig: TsConfigPredicate,
    predicate_ctx: *const void,
): bool {
    if (matches_pattern(externals.patterns, specifier)) {
        return true;
    }
    if (is_package_path(specifier)) {
        if (matches_package(externals.packages, specifier)) {
            return true;
        }
        return externals.are_all_packages && !is_named_by_tsconfig(predicate_ctx);
    }
    return matches_path(allocator, externals.paths, specifier, kind, directory);
}

pub fn matches_pattern(patterns: []const PatternPair, specifier: []const u8): bool {
    for (pair of patterns) {
        if (specifier.len >= pair.prefix.len + pair.suffix.len
            && std.mem.startsWith(u8, specifier, pair.prefix)
            && std.mem.endsWith(u8, specifier, pair.suffix))
        {
            return true;
        }
    }
    return false;
}

pub fn matches_package(packages: []const []const u8, specifier: []const u8): bool {
    if (packages.len == 0 || std.mem.endsWith(u8, specifier, "/")) {
        return false;
    }
    let query = specifier;
    while (true) {
        if (contains(packages, query)) {
            return true;
        }
        if (slash := std.mem.lastIndexOfScalar(u8, query, '/')) {
            query = query[0..slash];
        } else {
            return false;
        }
    }
}

pub fn matches_path(
    allocator: std.mem.Allocator,
    paths: []const []const u8,
    specifier: []const u8,
    kind: CodeImportKind,
    directory: []const u8,
): bool {
    if (paths.len == 0) {
        return false;
    }
    if (is_absolute_path(specifier)) {
        return contains(paths, specifier);
    }
    if (!is_absolute_path(directory)) {
        return false;
    }
    * = kind;
    const trailing = specifier.len > 0 && specifier[specifier.len - 1] == PATH_SEP;
    let resolved = resolve_joined_path(allocator, directory, specifier, trailing) catch return false;
    defer resolved.deinit();
    if (resolved.items.len > MAX_PATH_BYTES) {
        return false;
    }
    return contains(paths, resolved.items);
}

pub fn contains(sorted_list: []const []const u8, item: []const u8): bool {
    let low: usize = 0;
    let high: usize = sorted_list.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const order = std.mem.order(u8, sorted_list[mid], item);
        switch (order) {
            .eq => return true,
            .lt => low = mid + 1,
            .gt => high = mid,
        }
    }
    return false;
}

fn always_false_tsconfig(ctx: *const void): bool {
    * = ctx;
    return false;
}

pub fn check_external_cases(
    allocator: std.mem.Allocator,
    externals: *const Externals,
    directory: []const u8,
    specifiers: []const []const u8,
    expected: bool,
): bool {
    const dummy: u8 = 0;
    for (spec of specifiers) {
        const actual = is_external(
            allocator,
            externals,
            spec,
            .Import,
            directory,
            always_false_tsconfig,
            unsafe { @ptrCast(&dummy) },
        );
        if (actual != expected) return false;
    }
    return true;
}

pub fn verify_package_subpaths(allocator: std.mem.Allocator): bool {
    const pkgs = [ "@scope/pkg", "foo" ];
    const externals = Externals{ packages: &pkgs };
    const yes_specs = [ "foo", "foo/bar", "foo/bar/baz.js", "@scope/pkg", "@scope/pkg/sub" ];
    const no_specs = [ "foobar", "foo/", "fo", "@scope", "@scope/other", "./foo", "/foo", "" ];
    return check_external_cases(allocator, &externals, "/p", &yes_specs, true)
        && check_external_cases(allocator, &externals, "/p", &no_specs, false);
}

pub fn verify_relative_and_absolute_paths(allocator: std.mem.Allocator): bool {
    const listed = [ "/p/src/a.js", "/p/src/c.js" ];
    const externals = Externals{ paths: &listed };
    const rel_yes = [ "./a.js", "./x/../a.js" ];
    const rel_no = [ "./b.js", "a.js", ".", ".." ];
    const abs_yes = [ "/p/src/a.js", "/p/src/c.js" ];
    const abs_no = [ "/p/src/b.js", "/p/src", "/a.js" ];
    return check_external_cases(allocator, &externals, "/p/src", &rel_yes, true)
        && check_external_cases(allocator, &externals, "/p/src", &rel_no, false)
        && check_external_cases(allocator, &externals, "/q", &abs_yes, true)
        && check_external_cases(allocator, &externals, "/p/src", &abs_no, false);
}

pub fn verify_pattern_matching(allocator: std.mem.Allocator): bool {
    const pats = [
        PatternPair{ prefix: "", suffix: ".png" },
        PatternPair{ prefix: "@scope/", suffix: "" },
        PatternPair{ prefix: "ab", suffix: "bc" },
    ];
    const externals = Externals{ patterns: &pats };
    const yes_specs = [ "./logo.png", "logo.png", ".png", "@scope/pkg", "@scope/", "abbc", "ab-bc" ];
    const no_specs = [ "./logo.jpg", "logo.png.js", "png", "@scope", "@scoped/pkg", "abc" ];
    return check_external_cases(allocator, &externals, "/p", &yes_specs, true)
        && check_external_cases(allocator, &externals, "/p", &no_specs, false);
}
