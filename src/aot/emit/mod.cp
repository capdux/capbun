// Source: bun-v1.5.0 src/aot/emit/mod.rs | Eco: decouple

import external_bodies from "./external_bodies.cp";
import functions_mod from "./functions.cp";
import layout from "./layout.cp";
import positions from "./positions.cp";
import tables from "./tables.cp";
import wire_records from "./wire_records.cp";

pub const ExternalBodies = external_bodies.ExternalBodies;
pub const ExternalFunctionBodies = external_bodies.ExternalFunctionBodies;
pub const sourcePositions = positions.sourcePositions;
pub const LinkedFunctions = tables.LinkedFunctions;
pub const ProgramTables = tables.ProgramTables;
pub const TypeRecord = wire_records.TypeRecord;
pub const ClassPartRecord = wire_records.ClassPartRecord;
pub const DeclaredTypeRecord = wire_records.DeclaredTypeRecord;
pub const ModuleRecord = wire_records.ModuleRecord;
pub const FunctionWireRecord = wire_records.FunctionWireRecord;
pub const EntryRecord = wire_records.EntryRecord;
pub const writeWellKnownTypes = wire_records.writeWellKnownTypes;
pub const WELL_KNOWN_TYPE_COUNT = wire_records.WELL_KNOWN_TYPE_COUNT;

pub err EmitErr {
    ProgramTooLarge,
}

pub struct ProgramBytes {
    storage: std.array_list.Managed(u64),
    external_bodies: ExternalBodies?,

    static fn init(move storage: std.array_list.Managed(u64)): ProgramBytes {
        return ProgramBytes{
            storage: move storage,
            external_bodies: null,
        };
    }

    ~init() {
        _.storage.deinit();
        if (*eb := _.external_bodies) {
            eb.~init();
        }
    }

    fn sizeWithExternalBodies(): usize {
        const eb_size = if (eb := _.external_bodies) eb.sizeInBytes() else 0;
        return _.asSlice().len + eb_size;
    }

    fn freeBytes(*_) {
        _.storage.clearAndFree();
    }

    fn asSlice(): []const u8 {
        return std.mem.sliceAsBytes(_.storage.items);
    }
}

pub struct FunctionsWithoutCode {
    count: usize,
    tasks: std.array_list.Managed(layout.EmitTask),
    bodies: ExternalBodies,

    static fn init(allocator: std.mem.Allocator, move functions: LinkedFunctions): FunctionsWithoutCode! {
        const count = functions.functionCount();
        let lists = functions.lists;
        functions.lists = std.array_list.Managed(tables.FunctionsOfUnit).init(allocator);
        const bodies = ExternalBodies.takeFrom(allocator, lists.items, move functions)?;
        let tasks = functions_mod.createTasksForSharedFunctions(allocator, lists.items)?;
        for (*l of lists.items) l.~init();
        lists.deinit();
        layout.measureTasks(tasks.items);
        return FunctionsWithoutCode{
            count: count,
            tasks: move tasks,
            bodies: move bodies,
        };
    }

    ~init() {
        for (*t of _.tasks.items) t.~init();
        _.tasks.deinit();
        _.bodies.~init();
    }

    fn functionCount(): usize {
        return _.count;
    }
}

pub fn emitWithExternalBodies(
    allocator: std.mem.Allocator,
    program: *const ProgramTables!,
    move functions: FunctionsWithoutCode,
): ProgramBytes! {
    std.debug.assert(unsafe { program.functions_empty });
    let bytes = layout.emitProgram(allocator, program, move functions.tasks)?;
    bytes.external_bodies = move functions.bodies;
    return move bytes;
}

pub fn emitWithBodiesInBytes(
    allocator: std.mem.Allocator,
    program: *const ProgramTables!,
    move functions: LinkedFunctions,
): ProgramBytes! {
    std.debug.assert(unsafe { program.functions_empty });
    std.debug.assert(functions.tables.items.len == 0);
    let tasks = functions_mod.createTasksForSharedFunctions(allocator, functions.lists.items)?;
    functions.~init();
    layout.measureTasks(tasks.items);
    return layout.emitProgram(allocator, program, move tasks);
}
