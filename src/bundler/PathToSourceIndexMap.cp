// Source: bun-v1.5.0 src/bundler/PathToSourceIndexMap.rs | Eco: standalone
import bun from "bun";
import options from "./options.zig";

const Fs = bun.fs;
const Index = bun.ast.Index;
const Loader = options.Loader;
const Map = bun.StringHashMapUnmanaged(Index.Int);
const LoaderMap = std.EnumArray(Loader, Map);
const NamespaceTableMap = bun.StringHashMapUnmanaged(NamespaceTable);

pub fn isFileNamespace(namespace: []const u8): bool {
    return namespace.len == 0 || bun.strings.eqlComptime(namespace, "file");
}

/// Per-namespace table keyed by path text and optional `with { type }` key loader.
pub struct NamespaceTable {
    by_path: Map = {},
    by_loader: (*LoaderMap!)? = null,

    pub fn get(text: []const u8, key_loader: Loader?): Index.Int? {
        if (loader := key_loader) {
            if (bl := _.by_loader) {
                return bl.get(loader).get(text);
            }
            return null;
        }
        return _.by_path.get(text);
    }

    pub fn getOrPut(*_, allocator: std.mem.Allocator, text: []const u8, key_loader: Loader?): Map.GetOrPutResult!bun.OOM {
        if (loader := key_loader) {
            if (existing := _.by_loader) {
                return existing.getPtr(loader).getOrPut(allocator, text)?;
            }
            const created = unsafe { allocator.create(LoaderMap)? };
            created.* = LoaderMap.initFill({});
            _.by_loader = created;
            return created.getPtr(loader).getOrPut(allocator, text)?;
        }
        return _.by_path.getOrPut(allocator, text)?;
    }

    pub fn remove(*_, text: []const u8): bool {
        let removed = _.by_path.remove(text);
        if (bl := _.by_loader) {
            for (*m of bl.values) {
                if (m.remove(text)) removed = true;
            }
        }
        return removed;
    }

    pub fn clear(*_) {
        _.by_path.clearRetainingCapacity();
        if (bl := _.by_loader) {
            for (*m of bl.values) {
                m.clearRetainingCapacity();
            }
        }
    }
}

@root struct PathToSourceIndexMap {
    /// The lifetime of the keys are not owned by this map.
    ///
    /// We assume it's arena allocated.
    map: Map = {},
    /// Per-loader overrides for `file` namespace (`import ... with { type: ... }`).
    by_loader: (*LoaderMap!)? = null,
    /// Non-`file` namespaces (plugins and virtual modules).
    namespaces: NamespaceTableMap = {},

    pub fn getPath(path: *const Fs.Path): Index.Int? {
        return _.getKeyed(path, null);
    }

    pub fn get(text: []const u8): Index.Int? {
        return _.map.get(text);
    }

    pub fn getKeyed(path: *const Fs.Path, key_loader: Loader?): Index.Int? {
        if (isFileNamespace(path.namespace)) {
            if (loader := key_loader) {
                if (bl := _.by_loader) {
                    return bl.get(loader).get(path.text);
                }
                return null;
            }
            return _.map.get(path.text);
        }
        if (tbl := _.namespaces.get(path.namespace)) {
            return tbl.get(path.text, key_loader);
        }
        return null;
    }

    pub fn putPath(*_, allocator: std.mem.Allocator, path: *const Fs.Path, value: Index.Int): void!bun.OOM {
        _.putKeyed(allocator, path, null, value)?;
    }

    pub fn put(*_, allocator: std.mem.Allocator, text: []const u8, value: Index.Int): void!bun.OOM {
        _.map.put(allocator, text, value)?;
    }

    pub fn putKeyed(*_, allocator: std.mem.Allocator, path: *const Fs.Path, key_loader: Loader?, value: Index.Int): void!bun.OOM {
        const entry = _.getOrPutKeyed(allocator, path, key_loader)?;
        entry.value_ptr.* = value;
    }

    pub fn getOrPutPath(*_, allocator: std.mem.Allocator, path: *const Fs.Path): Map.GetOrPutResult!bun.OOM {
        return _.getOrPutKeyed(allocator, path, null);
    }

    pub fn getOrPut(*_, allocator: std.mem.Allocator, text: []const u8): Map.GetOrPutResult!bun.OOM {
        return _.map.getOrPut(allocator, text)?;
    }

    pub fn getOrPutKeyed(*_, allocator: std.mem.Allocator, path: *const Fs.Path, key_loader: Loader?): Map.GetOrPutResult!bun.OOM {
        return _.getOrPutKey(allocator, path.namespace, path.text, key_loader);
    }

    pub fn getOrPutKey(*_, allocator: std.mem.Allocator, namespace: []const u8, text: []const u8, key_loader: Loader?): Map.GetOrPutResult!bun.OOM {
        if (isFileNamespace(namespace)) {
            if (loader := key_loader) {
                if (existing := _.by_loader) {
                    return existing.getPtr(loader).getOrPut(allocator, text)?;
                }
                const created = unsafe { allocator.create(LoaderMap)? };
                created.* = LoaderMap.initFill({});
                _.by_loader = created;
                return created.getPtr(loader).getOrPut(allocator, text)?;
            }
            return _.map.getOrPut(allocator, text)?;
        }
        const ns_entry = _.namespaces.getOrPut(allocator, namespace)?;
        if (!ns_entry.found_existing) {
            ns_entry.value_ptr.* = {};
        }
        return ns_entry.value_ptr.getOrPut(allocator, text, key_loader);
    }

    pub fn reserve(*_, allocator: std.mem.Allocator, additional: u32): void!bun.OOM {
        _.map.ensureUnusedCapacity(allocator, additional)?;
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
        if (bl := _.by_loader) {
            for (*m of bl.values) {
                m.clearRetainingCapacity();
            }
        }
        _.namespaces.clearRetainingCapacity();
    }

    pub fn remove(*_, text: []const u8): bool {
        let removed = _.map.remove(text);
        if (bl := _.by_loader) {
            for (*m of bl.values) {
                if (m.remove(text)) removed = true;
            }
        }
        return removed;
    }

    pub fn removePath(*_, path: *const Fs.Path): bool {
        if (isFileNamespace(path.namespace)) {
            return _.remove(path.text);
        }
        if (tbl := _.namespaces.getPtr(path.namespace)) {
            return tbl.remove(path.text);
        }
        return false;
    }
}
