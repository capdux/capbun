// Source: bun-v1.5.0 src/aot/module_list.rs | Eco: standalone

pub enum ModuleFormat: u8 { Esm, Cjs, Json, Css }
pub struct InputTarget { input_index: u32, loader: u8 }
pub union(enum) ImportTarget {
    Input: InputTarget,
    External: std.array_list.Managed(u8),
    ~init() { switch (_) { .Input => {}, .External => |*ext| ext.deinit() } }
}
pub struct ImportAttribute {
    key: std.array_list.Managed(u8),
    value: std.array_list.Managed(u8),
    ~init() { _.key.deinit(); _.value.deinit(); }
}
pub struct ModuleImport {
    target: ImportTarget,
    kind: u8,
    original: std.array_list.Managed(u8),
    /// Only of the imports of a page: the trees of the program are freed before the list is made.
    attributes: std.array_list.Managed(ImportAttribute),
    ~init() { _.target.~init(); _.original.deinit(); for (*a of _.attributes.items) a.~init(); _.attributes.deinit(); }
}
pub struct ModuleInput {
    path: std.array_list.Managed(u8),
    byte_count: u64,
    format: ModuleFormat?,
    imports: std.array_list.Managed(ModuleImport),
    code_byte_count: u64,
    ~init() { _.path.deinit(); for (*imp of _.imports.items) imp.~init(); _.imports.deinit(); }
}
pub struct FileEntry {
    path: std.array_list.Managed(u8),
    byte_count: u64,
    ~init() { _.path.deinit(); }
}

fn fileEntryLessThan(ctx: void, lhs: FileEntry, rhs: FileEntry): bool {
    * = ctx;
    const ord = std.mem.order(u8, lhs.path.items, rhs.path.items);
    return if (ord != .eq) ord == .lt else lhs.byte_count < rhs.byte_count;
}

pub struct ModuleList {
    allocator: std.mem.Allocator,
    inputs: std.array_list.Managed(ModuleInput),
    entry_point: u32?,
    exports: std.array_list.Managed(std.array_list.Managed(u8)),
    /// The strings whose characters are in the machine code alone, as WTF-8.
    inlined_strings: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): ModuleList {
        return ModuleList{ allocator: allocator, inputs: std.array_list.Managed(ModuleInput).init(allocator), entry_point: null, exports: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator), inlined_strings: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }
    ~init() { for (*i of _.inputs.items) i.~init(); _.inputs.deinit(); for (*e of _.exports.items) e.deinit(); _.exports.deinit(); for (*s of _.inlined_strings.items) s.deinit(); _.inlined_strings.deinit(); }

    /// Files that are no modules, by their paths and sizes. One that is listed already stays as it is.
    fn addFiles(*_, files: *std.array_list.Managed(FileEntry))! {
        const empty_ctx: void = undefined;
        std.mem.sort(FileEntry, files.items, empty_ctx, fileEntryLessThan);
        let listed = std.StringHashMap(void).init(_.allocator);
        defer listed.deinit();
        for (inp of _.inputs.items) listed.put(inp.path.items, {})?;
        for (*entry of files.items) {
            const gop = listed.getOrPut(entry.path.items)?;
            if (gop.found_existing) continue;
            let path_copy = std.array_list.Managed(u8).init(_.allocator);
            path_copy.appendSlice(entry.path.items)?;
            _.inputs.append(ModuleInput{ path: move path_copy, byte_count: entry.byte_count, format: null, imports: std.array_list.Managed(ModuleImport).init(_.allocator), code_byte_count: 0 })?;
        }
    }
}
