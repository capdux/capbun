// Source: bun-v1.5.0 src/aot/compile/paths.rs | Eco: standalone

pub struct EntryPointPaths {
    public_path: std.array_list.Managed(u8),
    source_path: std.array_list.Managed(u8),
    ~init() { _.public_path.deinit(); _.source_path.deinit(); }
}

pub struct FolderPaths {
    public_path: std.array_list.Managed(u8),
    source_path: std.array_list.Managed(u8),
    ~init() { _.public_path.deinit(); _.source_path.deinit(); }
}

pub struct FollowedName {
    folder_and_name_as_written: std.array_list.Managed(u8),
    public_path_for_require: (std.array_list.Managed(u8))?,
    public_path_for_import: (std.array_list.Managed(u8))?,
    ~init() { _.folder_and_name_as_written.deinit(); if (*p := _.public_path_for_require) p.deinit(); if (*p := _.public_path_for_import) p.deinit(); }
}
