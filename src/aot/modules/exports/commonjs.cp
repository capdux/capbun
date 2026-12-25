// Source: bun-v1.5.0 src/aot/modules/exports/commonjs.rs | Eco: decouple

import load_proj from "../../load/project.cp";
import mod_interop from "../interop.cp";

pub const FileId = load_proj.FileId;
pub const ModuleKind = mod_interop.ModuleKind;
pub const Atom = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const U32_MAX: u32 = 0xFFFF_FFFF;
pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_ES_MODULE: Atom = 2;

pub struct Sym {
    file: FileId,
    id: SymbolId,

    fn eql(other: Sym): bool {
        return _.file == other.file && _.id == other.id;
    }
}

pub enum KnownMarker: u8 { Present = 0, Absent = 1, }
pub struct InnerRef { file: FileId, callback: FnId, }
pub union(enum) ModuleRef { File: FileId, Inner: InnerRef, Other: void, }
pub struct SyntheticRes { module: ModuleRef, name: Atom, }
pub union(enum) Resolution {
    Variable: Sym,
    Synthetic: SyntheticRes,
    NotFound: void,
    Other: void,

    fn isNotFound(): bool {
        return switch (_) {
            .NotFound => true,
            .Variable, .Synthetic, .Other => false,
        };
    }

    fn isSynthetic(): bool {
        return switch (_) {
            .Synthetic => true,
            .Variable, .NotFound, .Other => false,
        };
    }
}

pub struct BindingAlias { symbol: Sym, is_seen_unfilled: bool, }
pub struct MemberAlias { module: ModuleRef, name: Atom, needs_marker: bool, is_defined_in_front_of_load: bool, }
pub union(enum) AliasTarget {
    Binding: BindingAlias,
    Member: MemberAlias,

    fn isSeenUnfilled(): bool {
        return switch (_) {
            .Binding b => b.is_seen_unfilled,
            .Member m => m.is_defined_in_front_of_load,
        };
    }
}

pub struct NameEntry { name: Atom, getter: AliasTarget?, created_at: u32, is_enumerable: bool, }
pub struct ModuleEntries {
    module: ModuleRef,
    has_names: bool,
    knows_all_names: bool,
    lists_only_enumerable_names: bool,
    runs_in_place: bool,
    is_half: bool,
    is_replaced_late: bool,
    exports_ordinary_object: bool,
    exports_function: bool,
    exports_ignore_this: bool,
    marker: KnownMarker?,
    names: std.array_list.Managed(NameEntry),

    static fn init(allocator: std.mem.Allocator, module: ModuleRef): ModuleEntries {
        return ModuleEntries{
            module: module,
            has_names: true,
            knows_all_names: true,
            lists_only_enumerable_names: false,
            runs_in_place: false,
            is_half: false,
            is_replaced_late: false,
            exports_ordinary_object: true,
            exports_function: false,
            exports_ignore_this: false,
            marker: .Absent,
            names: std.array_list.Managed(NameEntry).init(allocator),
        };
    }

    ~init() {
        _.names.deinit();
    }
}

pub fn isListedForImporters(is_enumerable: bool, is_getter: bool, lists_only_enumerable_names: bool): bool {
    if (lists_only_enumerable_names) return is_enumerable;
    return is_enumerable || !is_getter;
}

pub enum ImporterCopy: u8 { None = 0, OfAnswer = 1, OfName = 2, }
pub struct NameRow {
    module: u32,
    name: Atom,
    is_always_created: bool,
    is_hidden: bool,
    copy: ImporterCopy,
    target: Resolution?,

    static fn new(number: u32, module: *const ModuleEntries, entry: NameEntry): NameRow {
        const listed = isListedForImporters(
            entry.is_enumerable,
            entry.getter != null,
            module.lists_only_enumerable_names && module.runs_in_place,
        );
        return NameRow{
            module: number,
            name: entry.name,
            is_always_created: entry.created_at != U32_MAX,
            is_hidden: !listed,
            copy: .None,
            target: null,
        };
    }
}

fn lessThanNameRow(ctx: void, a: NameRow, b: NameRow): bool {
    * = ctx;
    if (a.module != b.module) return a.module < b.module;
    return a.name < b.name;
}

pub struct InnerIndexEntry { file: FileId, callback: FnId, number: u32, }

fn lessThanInnerIndex(ctx: void, a: InnerIndexEntry, b: InnerIndexEntry): bool {
    * = ctx;
    if (a.file != b.file) return a.file < b.file;
    return a.callback < b.callback;
}

pub struct CommonJsNames {
    index: std.array_list.Managed(u32),
    inner_modules: std.array_list.Managed(InnerIndexEntry),
    entries: std.array_list.Managed(ModuleEntries),
    rows: std.array_list.Managed(NameRow),
    is_refused: std.array_list.Managed(bool),

    static fn init(allocator: std.mem.Allocator, file_count: usize, move entries_in: std.array_list.Managed(ModuleEntries)): CommonJsNames! {
        let entries = move entries_in;
        errdefer {
            for (*e of entries.items) { e.~init(); }
            entries.deinit();
        }
        let name_count: usize = 0;
        for (m of entries.items) {
            name_count += m.names.items.len;
        }
        let index = std.array_list.Managed(u32).init(allocator);
        errdefer index.deinit();
        index.appendNTimes(U32_MAX, file_count)?;

        let rows = std.array_list.Managed(NameRow).init(allocator);
        errdefer rows.deinit();
        rows.ensureTotalCapacity(name_count)?;

        let inner_modules = std.array_list.Managed(InnerIndexEntry).init(allocator);
        errdefer inner_modules.deinit();

        let number: u32 = 0;
        while ((number as usize) < entries.items.len) : (number += 1) {
            const m = &entries.items[number as usize];
            switch (m.module) {
                .File f => {
                    if ((f as usize) < index.items.len) {
                        index.items[f as usize] = number;
                    }
                },
                .Inner ir => {
                    inner_modules.append(InnerIndexEntry{ file: ir.file, callback: ir.callback, number: number })?;
                },
                .Other => {},
            }
            for (entry of m.names.items) {
                rows.append(NameRow.new(number, m, entry))?;
            }
        }
        const empty_ctx: void = undefined;
        std.sort.pdq(NameRow, rows.items, empty_ctx, lessThanNameRow);
        std.sort.pdq(InnerIndexEntry, inner_modules.items, empty_ctx, lessThanInnerIndex);

        let is_refused = std.array_list.Managed(bool).init(allocator);
        errdefer is_refused.deinit();
        is_refused.appendNTimes(false, entries.items.len)?;

        return CommonJsNames{
            index: move index,
            inner_modules: move inner_modules,
            entries: move entries,
            rows: move rows,
            is_refused: move is_refused,
        };
    }

    ~init() {
        _.index.deinit();
        _.inner_modules.deinit();
        for (*e of _.entries.items) {
            e.~init();
        }
        _.entries.deinit();
        _.rows.deinit();
        _.is_refused.deinit();
    }

    fn numberOf(module: ModuleRef): usize? {
        return switch (module) {
            .File f => {
                if ((f as usize) >= _.index.items.len) return null;
                const num = _.index.items[f as usize];
                if (num == U32_MAX) return null;
                return num as usize;
            },
            .Inner ir => {
                let lo: usize = 0;
                let hi: usize = _.inner_modules.items.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const cur = _.inner_modules.items[mid];
                    if (cur.file < ir.file || (cur.file == ir.file && cur.callback < ir.callback)) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                if (lo < _.inner_modules.items.len) {
                    const found = _.inner_modules.items[lo];
                    if (found.file == ir.file && found.callback == ir.callback) {
                        return found.number as usize;
                    }
                }
                return null;
            },
            .Other => null,
        };
    }

    fn findRow(number: usize, name: Atom): usize? {
        const mod_u32: u32 = number as u32;
        let lo: usize = 0;
        let hi: usize = _.rows.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.rows.items[mid];
            if (cur.module < mod_u32 || (cur.module == mod_u32 && cur.name < name)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo < _.rows.items.len) {
            const row = _.rows.items[lo];
            if (row.module == mod_u32 && row.name == name) return lo;
        }
        return null;
    }

    fn rowAt(module: ModuleRef, name: Atom): NameRow? {
        const number = (_.numberOf(module)) ?? return null;
        const place = (_.findRow(number, name)) ?? return null;
        return _.rows.items[place];
    }

    fn find(module: ModuleRef, name: Atom): Resolution? {
        const row = (_.rowAt(module, name)) ?? return null;
        return row.target;
    }

    fn copyOf(module: ModuleRef, name: Atom): ImporterCopy {
        if (row := _.rowAt(module, name)) return row.copy;
        return .None;
    }

    fn isCopied(module: ModuleRef, name: Atom): bool {
        return _.copyOf(module, name) != .None;
    }

    fn isCopyOfName(module: ModuleRef, name: Atom): bool {
        return _.copyOf(module, name) == .OfName;
    }

    fn isHidden(module: ModuleRef, name: Atom): bool {
        if (row := _.rowAt(module, name)) return row.is_hidden;
        return false;
    }

    fn mayLack(module: ModuleRef, name: Atom): bool {
        const number = (_.numberOf(module)) ?? return false;
        const ent = &_.entries.items[number];
        const always_listed = if (row := _.rowAt(module, name)) (row.is_always_created && !row.is_hidden) else false;
        return ent.is_half || !ent.has_names || !always_listed;
    }

    fn hasNameOnceRun(module: ModuleRef, name: Atom): bool {
        const number = (_.numberOf(module)) ?? return false;
        const ent = &_.entries.items[number];
        if (ent.is_half || ent.is_replaced_late || !ent.has_names) return false;
        if (row := _.rowAt(module, name)) return row.is_always_created;
        return false;
    }

    fn exportsOrdinaryObject(module: ModuleRef): bool {
        const number = (_.numberOf(module)) ?? return false;
        return _.entries.items[number].exports_ordinary_object;
    }

    fn exportsIgnoreThis(module: ModuleRef): bool {
        const number = (_.numberOf(module)) ?? return false;
        return _.entries.items[number].exports_ignore_this;
    }

    fn exportsFunction(module: ModuleRef): bool {
        const number = (_.numberOf(module)) ?? return false;
        return _.entries.items[number].exports_function;
    }

    fn isHalf(module: ModuleRef): bool {
        const number = (_.numberOf(module)) ?? return false;
        return _.entries.items[number].is_half;
    }

    fn isReplacedLate(module: ModuleRef): bool {
        const number = (_.numberOf(module)) ?? return false;
        return _.entries.items[number].is_replaced_late;
    }

    fn showsMember(module: ModuleRef, name: Atom): bool {
        if (name != KNOWN_DEFAULT) return true;
        const number = (_.numberOf(module)) ?? return false;
        if (m := _.entries.items[number].marker) {
            return m == .Present;
        }
        return false;
    }

    fn namesOf(allocator: std.mem.Allocator, module: ModuleRef): ((std.array_list.Managed(Atom))?)! {
        const number = (_.numberOf(module)) ?? return null;
        const ent = &_.entries.items[number];
        if (_.is_refused.items[number] || !ent.has_names || !ent.knows_all_names) return null;
        let out = std.array_list.Managed(Atom).init(allocator);
        errdefer out.deinit();
        let has_default = false;
        for (entry of ent.names.items) {
            if (entry.name == KNOWN_ES_MODULE) continue;
            if (!isListedForImporters(entry.is_enumerable, entry.getter != null, ent.lists_only_enumerable_names)) continue;
            if (entry.name == KNOWN_DEFAULT) has_default = true;
            out.append(entry.name)?;
        }
        if (!has_default) {
            out.append(KNOWN_DEFAULT)?;
        }
        return move out;
    }

    fn refuse(*_, number: usize) {
        _.is_refused.items[number] = true;
        const mod_u32: u32 = number as u32;
        let lo: usize = 0;
        let hi: usize = _.rows.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.rows.items[mid].module < mod_u32) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let i = lo;
        while (i < _.rows.items.len && _.rows.items[i].module == mod_u32) : (i += 1) {
            _.rows.items[i].target = null;
            _.rows.items[i].copy = .None;
        }
    }
}

pub struct SourceName { number: usize, module: ModuleRef, name: Atom, is_handed_on_by_es_module: bool, }
pub union(enum) NameSource { Binding: Sym, Name: SourceName, Unknown: void, }
pub struct ExportResolveResult { resolution: Resolution, has_required_name: bool, }
pub struct CommonJsResolveView {
    ctx: *!?,
    file_count: usize,
    is_stable_binding_fn: *const fn (*!?, FileId, SymbolId): bool,
    table_file_fn: *const fn (*!?, ModuleRef): FileId?,
    module_kind_fn: *const fn (*!?, ModuleRef): ModuleKind,
    has_dynamic_names_fn: *const fn (*!?, ModuleRef): bool,
    resolve_export_fn: *const fn (*!?, FileId, Atom): ExportResolveResult,
}

pub struct Resolver {
    allocator: std.mem.Allocator,
    view: *const CommonJsResolveView,
    names: CommonJsNames,

    ~init() {
        _.names.~init();
    }

    fn esModuleFile(module: ModuleRef): FileId? {
        const file = (_.view.table_file_fn(_.view.ctx, module)) ?? return null;
        if (_.view.module_kind_fn(_.view.ctx, module) == .SourceText) return file;
        return null;
    }

    fn findSource(written: AliasTarget): NameSource {
        const mem: MemberAlias = switch (written) {
            .Binding b => return NameSource{ Binding: b.symbol },
            .Member m => m,
        };
        if (number := _.names.numberOf(mem.module)) {
            return NameSource{
                Name: SourceName{
                    number: number,
                    module: mem.module,
                    name: mem.name,
                    is_handed_on_by_es_module: false,
                },
            };
        }
        const file = (_.esModuleFile(mem.module)) ?? return NameSource{ Unknown: {} };
        if (_.view.has_dynamic_names_fn(_.view.ctx, mem.module)) return NameSource{ Unknown: {} };
        const resolved = _.view.resolve_export_fn(_.view.ctx, file, mem.name);
        if (resolved.has_required_name) return NameSource{ Unknown: {} };
        return switch (resolved.resolution) {
            .Variable sym => NameSource{ Binding: sym },
            .Synthetic syn => {
                if (number := _.names.numberOf(syn.module)) {
                    return NameSource{
                        Name: SourceName{
                            number: number,
                            module: syn.module,
                            name: syn.name,
                            is_handed_on_by_es_module: true,
                        },
                    };
                }
                return NameSource{ Unknown: {} };
            },
            .NotFound, .Other => NameSource{ Unknown: {} },
        };
    }

    fn modulesAskedBy(allocator: std.mem.Allocator, number: usize): (std.array_list.Managed(u32))! {
        const ent = &_.names.entries.items[number];
        if (!ent.has_names) return std.array_list.Managed(u32).init(allocator);
        let out = std.array_list.Managed(u32).init(allocator);
        errdefer out.deinit();
        for (entry of ent.names.items) {
            const getter = entry.getter ?? continue;
            switch (_.findSource(getter)) {
                .Name sn => out.append(sn.number as u32)?,
                .Binding, .Unknown => {},
            }
        }
        return move out;
    }

    fn resolveSource(source: NameSource): Resolution {
        return switch (source) {
            .Binding sym => Resolution{ Variable: sym },
            .Unknown => Resolution{ NotFound: {} },
            .Name sn => {
                if (_.names.is_refused.items[sn.number] || !_.names.entries.items[sn.number].has_names) {
                    return Resolution{ NotFound: {} };
                }
                if (sn.is_handed_on_by_es_module) {
                    if (_.names.copyOf(sn.module, sn.name) == .OfAnswer || !_.names.showsMember(sn.module, sn.name)) {
                        return Resolution{ NotFound: {} };
                    }
                }
                if (found := _.names.find(sn.module, sn.name)) return found;
                return Resolution{ Synthetic: SyntheticRes{ module: sn.module, name: sn.name } };
            },
        };
    }

    fn isFoundByImport(target: Resolution): bool {
        return switch (target) {
            .Synthetic syn => _.names.showsMember(syn.module, syn.name),
            .Variable, .NotFound, .Other => true,
        };
    }

    fn canBeToldFromCopy(target: Resolution): bool {
        return switch (target) {
            .Variable sym => !_.view.is_stable_binding_fn(_.view.ctx, sym.file, sym.id),
            .Synthetic syn => _.names.mayLack(syn.module, syn.name),
            .NotFound, .Other => false,
        };
    }

    fn bindGetters(*_, number: usize): bool {
        const ent_has_names = _.names.entries.items[number].has_names;
        if (!ent_has_names) return true;
        const module = _.names.entries.items[number].module;
        const name_count = _.names.entries.items[number].names.items.len;
        let pos: usize = 0;
        while (pos < name_count) : (pos += 1) {
            const entry = _.names.entries.items[number].names.items[pos];
            const getter = entry.getter ?? continue;
            const target = _.resolveSource(_.findSource(getter));
            if (target.isNotFound()) return false;
            const found_by_import = _.names.showsMember(module, entry.name) && _.isFoundByImport(target);
            if (!entry.is_enumerable && (!found_by_import || entry.name == KNOWN_DEFAULT)) {
                return false;
            }
            const told_from_copy = !found_by_import || getter.isSeenUnfilled() || _.canBeToldFromCopy(target);
            const copy_of_name = !told_from_copy && target.isSynthetic();
            const row_idx = (_.names.findRow(number, entry.name)) ?? return false;
            _.names.rows.items[row_idx].target = target;
            if (copy_of_name) {
                _.names.rows.items[row_idx].copy = .OfName;
            } else if (entry.is_enumerable && told_from_copy) {
                _.names.rows.items[row_idx].copy = .OfAnswer;
            } else {
                _.names.rows.items[row_idx].copy = .None;
            }
        }
        return true;
    }
}

struct SccFrame { node: usize, edge_idx: usize, }

fn computeSccs(allocator: std.mem.Allocator, edges: []const std.array_list.Managed(u32)): (std.array_list.Managed(std.array_list.Managed(usize)))! {
    const n = edges.len;
    let index = std.array_list.Managed(u32).init(allocator);
    defer index.deinit();
    index.appendNTimes(U32_MAX, n)?;

    let lowlink = std.array_list.Managed(u32).init(allocator);
    defer lowlink.deinit();
    lowlink.appendNTimes(0, n)?;

    let on_stack = std.array_list.Managed(bool).init(allocator);
    defer on_stack.deinit();
    on_stack.appendNTimes(false, n)?;

    let stack = std.array_list.Managed(usize).init(allocator);
    defer stack.deinit();

    let call_stack = std.array_list.Managed(SccFrame).init(allocator);
    defer call_stack.deinit();

    let components = std.array_list.Managed(std.array_list.Managed(usize)).init(allocator);
    errdefer {
        for (*c of components.items) { c.deinit(); }
        components.deinit();
    }

    let next_index: u32 = 0;
    let start: usize = 0;
    while (start < n) : (start += 1) {
        if (index.items[start] != U32_MAX) continue;
        index.items[start] = next_index;
        lowlink.items[start] = next_index;
        next_index += 1;
        stack.append(start)?;
        on_stack.items[start] = true;
        call_stack.append(SccFrame{ node: start, edge_idx: 0 })?;

        while (call_stack.items.len > 0) {
            const top_idx = call_stack.items.len - 1;
            const v = call_stack.items[top_idx].node;
            const ei = call_stack.items[top_idx].edge_idx;
            if (ei < edges[v].items.len) {
                call_stack.items[top_idx].edge_idx = ei + 1;
                const w: usize = edges[v].items[ei] as usize;
                if (w >= n) continue;
                if (index.items[w] == U32_MAX) {
                    index.items[w] = next_index;
                    lowlink.items[w] = next_index;
                    next_index += 1;
                    stack.append(w)?;
                    on_stack.items[w] = true;
                    call_stack.append(SccFrame{ node: w, edge_idx: 0 })?;
                } else if (on_stack.items[w]) {
                    if (index.items[w] < lowlink.items[v]) {
                        lowlink.items[v] = index.items[w];
                    }
                }
            } else {
                * = call_stack.pop();
                if (call_stack.items.len > 0) {
                    const parent = call_stack.items[call_stack.items.len - 1].node;
                    if (lowlink.items[v] < lowlink.items[parent]) {
                        lowlink.items[parent] = lowlink.items[v];
                    }
                }
                if (lowlink.items[v] == index.items[v]) {
                    let comp = std.array_list.Managed(usize).init(allocator);
                    errdefer comp.deinit();
                    while (true) {
                        const w = stack.pop().?;
                        on_stack.items[w] = false;
                        comp.append(w)?;
                        if (w == v) break;
                    }
                    components.append(move comp)?;
                }
            }
        }
    }
    return move components;
}

pub fn resolveCommonJsNames(
    allocator: std.mem.Allocator,
    view: *const CommonJsResolveView,
    move entries: std.array_list.Managed(ModuleEntries),
): CommonJsNames! {
    let names = CommonJsNames.init(allocator, view.file_count, move entries)?;
    let resolver = Resolver{
        allocator: allocator,
        view: view,
        names: move names,
    };
    const count = resolver.names.entries.items.len;
    let asked = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer {
        for (*a of asked.items) { a.deinit(); }
        asked.deinit();
    }
    let num: usize = 0;
    while (num < count) : (num += 1) {
        let deps = resolver.modulesAskedBy(allocator, num)?;
        asked.append(move deps)?;
    }
    let components = computeSccs(allocator, asked.items)?;
    defer {
        for (*c of components.items) { c.deinit(); }
        components.deinit();
    }
    for (members of components.items) {
        let is_cycle = members.items.len > 1;
        if (members.items.len == 1) {
            const m = members.items[0];
            for (dep of asked.items[m].items) {
                if ((dep as usize) == m) {
                    is_cycle = true;
                    break;
                }
            }
        }
        for (member of members.items) {
            if (is_cycle || !resolver.bindGetters(member)) {
                resolver.names.refuse(member);
            }
        }
    }
    return move resolver.names;
}
