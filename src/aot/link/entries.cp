// Source: bun-v1.5.0 src/aot/link/entries.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import ir_ids from "../ir/ids.cp";
import ir_strings from "../ir/strings.cp";
import load_proj from "../load/project.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const HostReadContext = builtins_table.HostReadContext;
pub const ModuleId = ir_ids.ModuleId;
pub const StringId = ir_ids.StringId;
pub const StringTable = ir_strings.StringTable;
pub const FileId = load_proj.FileId;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProgramModule = pkeys.ProgramModule;
pub const Atom = pkeys.Atom;
pub const AtomInterner = pkeys.AtomInterner;
pub const ModuleRef = pkeys.ModuleRef;
pub const ModuleTable = state.ModuleTable;

pub enum EntryPointKind: u8 { Main = 0, Additional = 1, LoadedByTestRunner = 2, Other = 3 }
pub struct EntryPointInfo { file: FileId, kind: EntryPointKind }
pub struct ModuleExportInfo { name: Atom }

pub struct HostReadRecord {
    export_name: StringId,
    builtin: BuiltinId?,
    parameter: u32,
    names_looked_for: std.array_list.Managed(StringId),
    ~init() { _.names_looked_for.deinit(); }
}

pub struct EntryRecord {
    module: ModuleId,
    host_reads: std.array_list.Managed(HostReadRecord),
    ~init() { for (*hr of _.host_reads.items) hr.~init(); _.host_reads.deinit(); }
}

pub struct EntryBuildInput {
    entry_points: []const EntryPointInfo,
    module_table: *const ModuleTable,
    numbered_modules: []const ModuleId?,
    atoms: AtomInterner,
    ctx: *!?,
    is_left_out_fn: *const fn (*!?, ModuleRef): bool,
    exports_of_fn: *const fn (*!?, FileId): []const ModuleExportInfo,
}

pub fn hostReadContextsOf(kind: EntryPointKind): []const HostReadContext {
    const main_ctx: [1]HostReadContext = [ .EntryPoint ];
    const add_ctx: [2]HostReadContext = [ .EntryPoint, .Worker ];
    const empty_ctx: [0]HostReadContext = [];
    return switch (kind) { .Main => main_ctx[0..1], .Additional => add_ctx[0..2], else => empty_ctx[0..0] };
}

fn buildHostRead(allocator: std.mem.Allocator, read: builtins_table.HostRead, strings: *StringTable): HostReadRecord! {
    let builtin: BuiltinId? = null;
    let parameter: u32 = 0;
    switch (read.read_use) {
        .PassedTo info => { builtin = info.builtin; parameter = @as(u32, info.argument); },
        .Inspected, .Called => {},
    }
    let names = std.array_list.Managed(StringId).init(allocator);
    errdefer names.deinit();
    for (name of read.names_looked_for) names.append(strings.intern(builtins_table.textOfName(name))?)?;
    return HostReadRecord{
        export_name: strings.intern(builtins_table.textOfName(read.export_name))?,
        builtin: builtin, parameter: parameter, names_looked_for: move names,
    };
}

fn lessThanBytes(_: void, a: []const u8, b: []const u8): bool { return std.mem.order(u8, a, b) == .lt; }

fn readEverything(allocator: std.mem.Allocator, input: EntryBuildInput, exports: []const ModuleExportInfo, strings: *StringTable, out: *std.array_list.Managed(HostReadRecord))! {
    let names = std.array_list.Managed([]const u8).init(allocator);
    defer names.deinit();
    names.ensureTotalCapacity(exports.len + 1)?;
    for (exp of exports) names.appendAssumeCapacity(input.atoms.bytes(exp.name));
    names.appendAssumeCapacity("default");
    const empty_ctx: void = undefined;
    std.mem.sort([]const u8, names.items, empty_ctx, lessThanBytes);
    let prev: ([]const u8)? = null;
    for (name of names.items) {
        if (p := prev) { if (std.mem.eql(u8, p, name)) continue; }
        prev = name;
        out.append(HostReadRecord{ export_name: strings.intern(name)?, builtin: null, parameter: 0, names_looked_for: std.array_list.Managed(StringId).init(allocator) })?;
    }
}

pub fn buildEntries(allocator: std.mem.Allocator, input: EntryBuildInput, strings: *StringTable): (std.array_list.Managed(EntryRecord))! {
    let entries = std.array_list.Managed(EntryRecord).init(allocator);
    errdefer { for (*e of entries.items) e.~init(); entries.deinit(); }
    for (ep of input.entry_points) {
        if (ep.kind == .Other || input.is_left_out_fn(input.ctx, ModuleRef{ File: ep.file })) continue;
        const idx = input.module_table.indexOf(ProgramModule{ File: ProgramFile{ project: .Application, file: ep.file } });
        const mod_id = input.numbered_modules[@as(usize, idx)] ?? @panic("every entry point has a record");
        let host_reads = std.array_list.Managed(HostReadRecord).init(allocator);
        errdefer { for (*hr of host_reads.items) hr.~init(); host_reads.deinit(); }
        for (ctx of hostReadContextsOf(ep.kind)) {
            for (read of builtins_table.hostReads(ctx)) host_reads.append(buildHostRead(allocator, read, strings)?)?;
        }
        if (ep.kind == .LoadedByTestRunner) readEverything(allocator, input, input.exports_of_fn(input.ctx, ep.file), strings, &host_reads)?;
        entries.append(EntryRecord{ module: mod_id, host_reads: move host_reads })?;
    }
    return move entries;
}
