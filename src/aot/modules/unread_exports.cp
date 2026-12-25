// Source: bun-v1.5.0 src/aot/modules/unread_exports.rs | Eco: decouple

import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";

pub const FileId = load_proj.FileId;
pub const Atom = bindings_mod.Atom;
pub const SymbolId = bindings_mod.SymbolId;
pub const Sym = bindings_mod.Sym;
pub const ExportBinding = bindings_mod.ExportBinding;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const ModuleExport = bindings_mod.ModuleExport;
pub const RequiredName = bindings_mod.RequiredName;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ImportPhase = interop_mod.ImportPhase;
pub const Interop = interop_mod.Interop;
pub const ModuleKind = interop_mod.ModuleKind;
pub const RequireResult = interop_mod.RequireResult;

pub const KNOWN_DEFAULT: u32 = 1;
pub const KNOWN_THEN: u32 = 2;
pub const KNOWN_ES_MODULE: u32 = 3;

pub union(enum) NamedMember {
    Binding: ImportBinding,
    Fixed: u32,
}

pub union(enum) StoredSiteAnswer {
    Module: ModuleRef,
    AllModules: void,
    Candidates: u32,
    Failed: u32,
    Erased: void,
}

pub struct SiteAnswerEntry {
    site: ImportSiteKind,
    answer: StoredSiteAnswer,
}

pub struct FileRow {
    file: FileId,
    interop: Interop,
    is_library: bool,
    is_left_to_loader: bool,
    has_dynamic_names: bool,
    reaches_mock: bool,
    imports: []const ImportBinding,
    members: []const ImportBinding,
    named_members: []const NamedMember,
    jsx: []const ImportBinding,
    namespace_values: []const ModuleRef,
    required_names: []const RequiredName,
    names_searched_behind_stars: []const FileId,
    sites: []const SiteAnswerEntry,
    exports: std.array_list.Managed(ModuleExport),
    names_left_out: std.array_list.Managed(Atom),
    unread_exports: std.array_list.Managed(SymbolId),

    ~init() {
        _.exports.deinit();
        _.names_left_out.deinit();
        _.unread_exports.deinit();
    }
}

struct DataModule {
    row: usize,
    mark_start: usize,
    mark_end: usize,
    keeps_every_name: bool,
}

fn ownVariable(file: FileId, exp: ModuleExport): SymbolId? {
    return switch (exp.binding) {
        .Variable variable => if (variable.file.raw == file.raw) variable.id else null,
        else => null,
    };
}

fn answersRequireWithNamespace(interop: Interop): bool {
    return interop.require_result != .DefaultExport || interop.loader_returns_namespace;
}

struct ExportReads {
    place_by_file: std.array_list.Managed(u32?),
    modules: std.array_list.Managed(DataModule),
    is_read: std.array_list.Managed(bool),
    every_module_keeps_every_name: bool,

    ~init() {
        _.place_by_file.deinit();
        _.modules.deinit();
        _.is_read.deinit();
    }

    static fn new(allocator: std.mem.Allocator, rows: []const FileRow): ExportReads! {
        let file_count: usize = 0;
        for (row of rows) {
            const need = @as(usize, row.file.raw) + 1;
            if (need > file_count) file_count = need;
        }
        let reads = ExportReads{
            place_by_file: std.array_list.Managed(u32?).init(allocator),
            modules: std.array_list.Managed(DataModule).init(allocator),
            is_read: std.array_list.Managed(bool).init(allocator),
            every_module_keeps_every_name: false,
        };
        errdefer reads.~init();
        reads.place_by_file.resize(file_count)?;
        for (*slot of reads.place_by_file.items) slot.* = null;

        let index: usize = 0;
        while (index < rows.len) : (index += 1) {
            const row = rows[index];
            if (row.interop.kind != .Data || row.exports.items.len == 0) continue;
            let mark_count: usize = 0;
            for (exp of row.exports.items) {
                if (v := ownVariable(row.file, exp)) {
                    const need = @as(usize, v) + 1;
                    if (need > mark_count) mark_count = need;
                }
            }
            const first_mark = reads.is_read.items.len;
            reads.is_read.resize(first_mark + mark_count)?;
            for (*m of reads.is_read.items[first_mark .. first_mark + mark_count]) m.* = false;
            reads.place_by_file.items[@as(usize, row.file.raw)] = u32(reads.modules.items.len);
            reads.modules.append(DataModule{
                row: index,
                mark_start: first_mark,
                mark_end: first_mark + mark_count,
                keeps_every_name: row.is_library
                    || row.is_left_to_loader
                    || row.has_dynamic_names
                    || row.reaches_mock
                    || answersRequireWithNamespace(row.interop),
            })?;
        }
        return move reads;
    }

    fn find(file: FileId): usize? {
        const idx = @as(usize, file.raw);
        if (idx >= _.place_by_file.items.len) return null;
        if (place := _.place_by_file.items[idx]) return @as(usize, place);
        return null;
    }

    fn readVariable(*_, variable: Sym) {
        const place = _.find(variable.file) ?? return;
        const m = _.modules.items[place];
        const offset = @as(usize, variable.id);
        if (m.mark_start + offset < m.mark_end) {
            _.is_read.items[m.mark_start + offset] = true;
        }
    }

    fn keepEveryName(*_, file: FileId) {
        if (place := _.find(file)) _.modules.items[place].keeps_every_name = true;
    }

    fn askForEveryName(*_, module: ModuleRef) {
        switch (module) {
            .File file => _.keepEveryName(file),
            .Inner, .Facade, .Check, .Runtime, .External => {},
        }
    }

    fn addBinding(*_, binding: ImportBinding) {
        switch (binding) {
            .Variable variable => _.readVariable(variable),
            .Namespace ns => {
                if (ns.phase == .Defer) _.askForEveryName(ns.module);
            },
            .NamespaceRead nr => _.askForEveryName(nr.module),
            .Exports module => _.askForEveryName(module),
            .Local, .Unused, .Unbound, .Builtin, .CapturedBuiltin, .BuiltinMember, .Synthetic => {},
        }
    }

    fn addExport(*_, exporter: FileId, exp: ModuleExport) {
        switch (exp.binding) {
            .Variable variable => {
                if (variable.file.raw != exporter.raw) _.readVariable(variable);
            },
            .Synthetic => {},
            .Namespace ns => _.askForEveryName(ns.module),
            .Indirect ind => _.askForEveryName(ind.module),
        }
    }

    fn addSite(*_, site: ImportSiteKind, answer: StoredSiteAnswer) {
        switch (site) {
            .ExportStar => switch (answer) {
                .Module module => _.askForEveryName(module),
                else => {},
            },
            .ImportCall, .MockModule, .ImportByTestRunner, .RequireByTestRunner => switch (answer) {
                .Module module => _.askForEveryName(module),
                .AllModules, .Candidates => _.every_module_keeps_every_name = true,
                .Failed, .Erased => {},
            },
            .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ImportEquals,
            .Require, .RequireResolve, .ImportMetaRequire, .ImportMetaResolve,
            .GetBuiltinModule => {},
        }
    }

    fn addRow(*_, row: *const FileRow) {
        for (binding of row.imports) _.addBinding(binding);
        for (binding of row.members) _.addBinding(binding);
        for (member of row.named_members) {
            switch (member) { .Binding binding => _.addBinding(binding), .Fixed => {} }
        }
        for (binding of row.jsx) {
            _.addBinding(binding);
            switch (binding) { .Namespace ns => _.askForEveryName(ns.module), else => {} }
        }
        for (module of row.namespace_values) _.askForEveryName(module);
        for (req of row.required_names) _.askForEveryName(req.module);
        for (file of row.names_searched_behind_stars) _.keepEveryName(file);
        for (exp of row.exports.items) _.addExport(row.file, exp);
        for (entry of row.sites) _.addSite(entry.site, entry.answer);
    }
}

fn lessSymbol(_: void, a: SymbolId, b: SymbolId): bool { return a < b; }

pub fn removeUnreadDataExports(allocator: std.mem.Allocator, rows: []FileRow)! {
    let reads = ExportReads.new(allocator, rows)?;
    if (reads.modules.items.len == 0) return;
    for (row of rows) {
        reads.addRow(&row);
        if (reads.every_module_keeps_every_name) return;
    }
    for (module of reads.modules.items) {
        if (module.keeps_every_name) continue;
        const row = &rows[module.row];
        const file = row.file;
        let marks = reads.is_read.items[module.mark_start..module.mark_end];
        for (exp of row.exports.items) {
            if (exp.name == KNOWN_DEFAULT || exp.name == KNOWN_THEN || exp.name == KNOWN_ES_MODULE) {
                if (v := ownVariable(file, exp)) marks[@as(usize, v)] = true;
            }
        }
        row.unread_exports.clearRetainingCapacity();
        row.names_left_out.clearRetainingCapacity();
        let write_idx: usize = 0;
        for (exp of row.exports.items) {
            const keep = if (v := ownVariable(file, exp)) marks[@as(usize, v)] else true;
            if (keep) {
                row.exports.items[write_idx] = exp;
                write_idx += 1;
            } else {
                if (v := ownVariable(file, exp)) row.unread_exports.append(v)?;
                row.names_left_out.append(exp.name)?;
            }
        }
        row.exports.items.len = write_idx;
        std.mem.sort(SymbolId, row.unread_exports.items, {}, lessSymbol);
        let dedup_idx: usize = 0;
        for (sym of row.unread_exports.items) {
            if (dedup_idx == 0 || row.unread_exports.items[dedup_idx - 1] != sym) {
                row.unread_exports.items[dedup_idx] = sym;
                dedup_idx += 1;
            }
        }
        row.unread_exports.items.len = dedup_idx;
    }
}
