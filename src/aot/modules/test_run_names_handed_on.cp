// Source: bun-v1.5.0 src/aot/modules/test_run_names_handed_on.rs | Eco: decouple

pub struct FileId { raw: u32 }
pub struct AtomId { raw: u32 }
pub union(enum) ModuleTarget { File: FileId, External: u32 }
pub union(enum) ScannedSiteKind { Module: ModuleTarget, Other: void }
pub struct IndirectName { site: u32, asked: AtomId }
pub struct HandedOnEntry { name: AtomId, target: ModuleTarget, asked: AtomId }
pub struct StarNameEntry { name: AtomId, star_file: FileId }
pub enum MocksKind: u8 { None, LedToBy, OfAnyModule }

pub struct FileExportInfo {
    file: FileId,
    own_names: []const AtomId,
    star_names: []const AtomId,
    star_files: []const FileId,
    indirect_names: []const IndirectName?,
    sites: []const ScannedSiteKind,
}

fn cmpHandedOn(ctx: void, lhs: HandedOnEntry, rhs: HandedOnEntry): bool { * = ctx; return lhs.name.raw < rhs.name.raw; }
fn cmpStarByName(ctx: void, lhs: StarNameEntry, rhs: StarNameEntry): bool { * = ctx; return lhs.name.raw < rhs.name.raw; }
fn cmpAtom(ctx: void, lhs: AtomId, rhs: AtomId): bool { * = ctx; return lhs.raw < rhs.raw; }
fn cmpStarName(ctx: void, lhs: StarNameEntry, rhs: StarNameEntry): bool {
    * = ctx;
    if (lhs.name.raw != rhs.name.raw) return lhs.name.raw < rhs.name.raw;
    return lhs.star_file.raw < rhs.star_file.raw;
}

pub struct NamesHandedOn {
    allocator: std.mem.Allocator,
    files: []const FileExportInfo,
    mocks_kind: MocksKind,
    leading: std.AutoHashMap(u32, void),

    static fn init(
        allocator: std.mem.Allocator,
        files: []const FileExportInfo,
        mocked_empty: bool,
        named_by_mocks: []const ModuleTarget,
        mocks_any_module: bool,
    ): NamesHandedOn! {
        let leading = std.AutoHashMap(u32, void).init(allocator);
        errdefer leading.deinit();
        let kind: MocksKind = .None;
        if (mocked_empty && named_by_mocks.len == 0) {
            kind = .None;
        } else if (mocks_any_module) {
            kind = .OfAnyModule;
        } else {
            kind = .LedToBy;
            populateLeadingFiles(allocator, files, named_by_mocks, &leading)?;
        }
        return NamesHandedOn{
            allocator: allocator,
            files: files,
            mocks_kind: kind,
            leading: move leading,
        };
    }

    ~init() {
        _.leading.deinit();
    }

    fn findFile(file: FileId): FileExportInfo? {
        for (info of _.files) {
            if (info.file.raw == file.raw) return info;
        }
        return null;
    }

    fn namesOf(allocator: std.mem.Allocator, file: FileId, is_compiled: bool): std.array_list.Managed(HandedOnEntry)! {
        let out = std.array_list.Managed(HandedOnEntry).init(allocator);
        errdefer out.deinit();
        if (!is_compiled || _.mocks_kind == .None) return out;
        const opt_info = _.findFile(file);
        if (opt_info == null) return out;
        const info = opt_info.?;
        let pos: usize = 0;
        while (pos < info.own_names.len) : (pos += 1) {
            if (pos < info.indirect_names.len) {
                if (ind := info.indirect_names[pos]) {
                    const site_idx = @as(usize, ind.site);
                    if (site_idx < info.sites.len) {
                        switch (info.sites[site_idx]) {
                            .Module target => {
                                out.append(HandedOnEntry{
                                    name: info.own_names[pos],
                                    target: target,
                                    asked: ind.asked,
                                })?;
                            },
                            .Other => {},
                        }
                    }
                }
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(HandedOnEntry, out.items, empty_ctx, cmpHandedOn);
        return out;
    }

    fn filesNamedByStars(allocator: std.mem.Allocator, file: FileId, is_compiled: bool): std.array_list.Managed(FileId)! {
        let out = std.array_list.Managed(FileId).init(allocator);
        errdefer out.deinit();
        if (!is_compiled || _.mocks_kind == .None) return out;
        const opt_info = _.findFile(file);
        if (opt_info == null) return out;
        const info = opt_info.?;
        for (star of info.star_files) {
            if (_.mocks_kind == .OfAnyModule || _.leading.contains(star.raw)) {
                out.append(star)?;
            }
        }
        return out;
    }

    fn namesOfUnlistedStars(allocator: std.mem.Allocator, file: FileId, is_compiled: bool): std.array_list.Managed(StarNameEntry)! {
        let out = std.array_list.Managed(StarNameEntry).init(allocator);
        errdefer out.deinit();
        if (_.mocks_kind != .LedToBy || !is_compiled || !_.leading.contains(file.raw)) return out;
        const opt_info = _.findFile(file);
        if (opt_info == null) return out;
        const info = opt_info.?;
        let from_stars = std.AutoHashMap(u32, void).init(allocator);
        defer from_stars.deinit();
        for (nm of info.star_names) {
            from_stars.put(nm.raw, {})?;
        }
        for (star of info.star_files) {
            if (_.leading.contains(star.raw)) continue;
            if (star_info := _.findFile(star)) {
                for (nm of star_info.own_names) {
                    if (from_stars.contains(nm.raw)) {
                        out.append(StarNameEntry{ name: nm, star_file: star })?;
                    }
                }
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(StarNameEntry, out.items, empty_ctx, cmpStarName);
        return out;
    }

    fn nameStars(allocator: std.mem.Allocator, file: FileId): std.array_list.Managed(StarNameEntry)! {
        let out = std.array_list.Managed(StarNameEntry).init(allocator);
        errdefer out.deinit();
        const opt_info = _.findFile(file);
        if (opt_info == null) return out;
        const info = opt_info.?;
        if (info.star_names.len == 0) return out;
        let from_stars = std.AutoHashMap(u32, void).init(allocator);
        defer from_stars.deinit();
        for (nm of info.star_names) {
            from_stars.put(nm.raw, {})?;
        }
        for (star of info.star_files) {
            if (star_info := _.findFile(star)) {
                for (nm of star_info.own_names) {
                    if (from_stars.contains(nm.raw)) {
                        out.append(StarNameEntry{ name: nm, star_file: star })?;
                    }
                }
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(StarNameEntry, out.items, empty_ctx, cmpStarByName);
        return out;
    }

    fn namesFromStars(allocator: std.mem.Allocator, file: FileId, is_compiled: bool): std.array_list.Managed(AtomId)! {
        let out = std.array_list.Managed(AtomId).init(allocator);
        errdefer out.deinit();
        let stars = _.filesNamedByStars(allocator, file, is_compiled)?;
        defer stars.deinit();
        if (stars.items.len == 0) return out;
        const opt_info = _.findFile(file);
        if (opt_info == null) return out;
        const info = opt_info.?;
        for (nm of info.star_names) {
            out.append(nm)?;
        }
        const empty_ctx: void = undefined;
        std.mem.sort(AtomId, out.items, empty_ctx, cmpAtom);
        return out;
    }
}

fn populateLeadingFiles(
    allocator: std.mem.Allocator,
    files: []const FileExportInfo,
    named_by_mocks: []const ModuleTarget,
    leading: *std.AutoHashMap(u32, void),
)! {
    let pending = std.array_list.Managed(u32).init(allocator);
    defer pending.deinit();
    for (target of named_by_mocks) {
        switch (target) {
            .File f => {
                if (!leading.contains(f.raw)) {
                    leading.put(f.raw, {})?;
                    pending.append(f.raw)?;
                }
            },
            .External => {},
        }
    }
    while (pending.items.len > 0) {
        const cur = pending.pop().?;
        for (info of files) {
            for (star of info.star_files) {
                if (star.raw == cur && !leading.contains(info.file.raw)) {
                    leading.put(info.file.raw, {})?;
                    pending.append(info.file.raw)?;
                }
            }
        }
    }
}
