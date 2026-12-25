// Source: bun-v1.5.0 src/aot/ir/print.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import prog from "./program.cp";

pub const ProgramList = gen.ProgramList;
pub const FunctionId = ids.FunctionId;
pub const NameTables = prog.NameTables;
pub const Program = prog.Program;

pub const REWRITTEN_TYPE: u21 = 0x2026;

pub struct Printer {
    out: *std.array_list.Managed(u8)!,
    names: NameTables,
    hides_rewritten_types: bool,

    static fn new(names: NameTables, out: *std.array_list.Managed(u8)!): Printer {
        return Printer{
            out: out,
            names: names,
            hides_rewritten_types: false,
        };
    }

    fn writeStr(*_, s: string)! {
        unsafe { _.out.appendSlice(s)?; }
    }

    fn writeByte(*_, b: u8)! {
        unsafe { _.out.append(b)?; }
    }

    fn writeFmt(*_, comptime fmt: string, args: auto)! {
        unsafe { _.out.writer().print(fmt, args)?; }
    }

    fn printSeparated(*_, items: auto, printer_fn: auto)! {
        let i: usize = 0;
        for (item of items) {
            if (i > 0) _.writeStr(", ")?;
            printer_fn(_, item)?;
            i += 1;
        }
    }

    fn printLines(*_, comptime R: type, list: ProgramList, records: []const R)! {
        const keyword = list.keyword() ?? @panic("the list prints on its own");
        let idx: usize = 0;
        for (record of records) {
            _.writeStr(keyword)?;
            if (prefix := list.prefix()) {
                _.writeFmt(" {s}{d}", .{ prefix, idx })?;
            }
            record.printFields(_)?;
            _.writeByte('\n')?;
            idx += 1;
        }
    }

    fn printList(*_, program: Program, list: ProgramList)! {
        switch (list) {
            .TypeSites => _.printLines(gen.TypeSite, list, program.type_sites.items)?,
            .ExpectedResults => _.printLines(gen.ExpectedResult, list, program.expected_results.items)?,
            .Layouts => _.printLines(gen.Layout, list, program.layouts.items)?,
            .Variables => _.printLines(gen.Variable, list, program.variables.items)?,
            .Modules => _.printLines(gen.Module, list, program.modules.items)?,
            .ModuleFailures => _.printLines(gen.ModuleFailure, list, program.module_failures.items)?,
            .AmbiguousExports => _.printLines(gen.AmbiguousExport, list, program.ambiguous_exports.items)?,
            .SourceStamps => _.printLines(gen.SourceStamp, list, program.source_stamps.items)?,
            .DeclaredRecords => _.printLines(gen.DeclaredRecord, list, program.declared_records.items)?,
            .ModuleInstances => _.printLines(gen.ModuleInstance, list, program.module_instances.items)?,
            .ModuleLinks => _.printLines(gen.ModuleLink, list, program.module_links.items)?,
            .EvalScopes => _.printLines(gen.EvalScope, list, program.eval_scopes.items)?,
            .Functions => _.printLines(gen.Function, list, program.functions.items)?,
            .Data => _.printLines(gen.Data, list, program.data.items)?,
            .Entries => _.printLines(gen.Entry, list, program.entries.items)?,
            .RuntimeFunctions => _.printLines(gen.RuntimeFunctionEntry, list, program.runtime_functions.items)?,
            .WebAssemblyModules => _.printLines(gen.WebAssemblyModule, list, program.web_assembly_modules.items)?,
            .ReplaceableBuiltins => _.printLines(gen.ReplaceableBuiltin, list, program.replaceable_builtins.items)?,
            .OpenedNames => _.printLines(gen.OpenedName, list, program.opened_names.items)?,
            .BuiltinsUsedAtStart => _.printLines(gen.BuiltinUsedAtStart, list, program.builtins_used_at_start.items)?,
            else => std.debug.assert(list.keyword() == null),
        }
    }
}

pub fn printProgram(allocator: std.mem.Allocator, program: Program): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let printer = Printer.new(program.nameTables(), &out);
    for (list of ProgramList.ALL) {
        printer.printList(program, list)?;
    }
    return move out;
}

pub fn printProgramHeldToEngine(allocator: std.mem.Allocator, program: Program): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let printer = Printer{
        out: &out,
        names: program.nameTables(),
        hides_rewritten_types: true,
    };
    for (list of ProgramList.ALL) {
        printer.printList(program, list)?;
    }
    return move out;
}

pub fn printFunction(
    names: NameTables,
    id: FunctionId,
    function: gen.Function,
    out: *std.array_list.Managed(u8)!,
)! {
    const keyword = ProgramList.Functions.keyword() ?? @panic("functions print on their own");
    let printer = Printer.new(names, out);
    printer.writeFmt("{s} {s}{d}", .{ keyword, FunctionId.PREFIX, id.toWord() })?;
    function.printFields(&printer)?;
    printer.writeByte('\n')?;
}
