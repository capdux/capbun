// Source: bun-v1.5.0 src/aot/emit/external_bodies.rs | Eco: decouple

import tables from "./tables.cp";

pub const FunctionsOfUnit = tables.FunctionsOfUnit;
pub const LinkedFunctions = tables.LinkedFunctions;
pub const TableIds = tables.TableIds;

pub const REMAPPED_ID_KIND_COUNT: usize = 12;

@c pub struct IdRemapTable {
    entries: [*]const u32!,
    size: usize,
}

@c pub struct UnitIdRemap {
    tables: [REMAPPED_ID_KIND_COUNT]IdRemapTable,
}

@c pub struct ExternalFunctionBody {
    code: ([*]const u32)?,
    word_count: u32,
    unit_index: u32,
}

@c pub struct ExternalFunctionBodies {
    bodies: ([*]const ExternalFunctionBody)?,
    body_count: usize,
    units: ([*]const UnitIdRemap)?,
    unit_count: usize,
}

@assertLayout(IdRemapTable, 16);
@assertLayout(UnitIdRemap, 192);
@assertLayout(ExternalFunctionBody, 16);
@assertLayout(ExternalFunctionBodies, 32);

fn tableOf(ids: []const u32): IdRemapTable {
    return IdRemapTable{
        entries: ids.ptr,
        size: ids.len,
    };
}

fn tablesOf(ids: TableIds): UnitIdRemap {
    return UnitIdRemap{
        tables: [
            tableOf(ids.strings.items),
            tableOf(ids.property_keys.items),
            tableOf(ids.types.items),
            tableOf(ids.type_sites.items),
            tableOf(ids.expected_results.items),
            tableOf(ids.layouts.items),
            tableOf(ids.variables.items),
            tableOf(ids.modules.items),
            tableOf(ids.module_failures.items),
            tableOf(ids.eval_scopes.items),
            tableOf(ids.functions.items),
            tableOf(ids.data.items),
        ],
    };
}

fn unitIndexOf(list: FunctionsOfUnit, unit_count: usize): u32 {
    if (unit_count == 0) return 0;
    std.debug.assert(@as(usize, list.tables) < unit_count);
    return list.tables;
}

pub struct ExternalBodies {
    code: std.array_list.Managed(u32),
    bodies: std.array_list.Managed(ExternalFunctionBody),
    units: std.array_list.Managed(UnitIdRemap),
    linked_functions: LinkedFunctions,

    ~init() {
        _.code.deinit();
        _.bodies.deinit();
        _.units.deinit();
        _.linked_functions.~init();
    }

    static fn takeFrom(
        allocator: std.mem.Allocator,
        lists: []FunctionsOfUnit,
        move functions: LinkedFunctions,
    ): ExternalBodies! {
        const unit_count = functions.tables.items.len;
        let count: usize = 0;
        let word_count: usize = 0;
        for (list of lists) {
            count += list.functions.items.len;
            for (func of list.functions.items) {
                word_count += func.bodyWordCount();
            }
        }

        let code = std.array_list.Managed(u32).init(allocator);
        code.resize(word_count)?;
        let bodies = std.array_list.Managed(ExternalFunctionBody).init(allocator);
        bodies.ensureTotalCapacity(count)?;

        let code_offset: usize = 0;
        for (*list of lists) {
            if (list.functions.items.len == 0) continue;
            const unit_index = unitIndexOf(list.*, unit_count);
            for (*func of list.functions.items) {
                const wlen = func.bodyWordCount();
                const dest = code.items[code_offset .. code_offset + wlen];
                func.unpackBodyInto(dest);
                const code_ptr: ([*]const u32)? = if (wlen > 0) dest.ptr else null;
                bodies.appendAssumeCapacity(ExternalFunctionBody{
                    code: code_ptr,
                    word_count: @as(u32, @intCast(wlen)),
                    unit_index: unit_index,
                });
                func.clearBodyCode();
                code_offset += wlen;
            }
        }

        let units = std.array_list.Managed(UnitIdRemap).init(allocator);
        units.ensureTotalCapacity(unit_count)?;
        for (tbl of functions.tables.items) {
            units.appendAssumeCapacity(tablesOf(tbl));
        }

        return ExternalBodies{
            code: move code,
            bodies: move bodies,
            units: move units,
            linked_functions: move functions,
        };
    }

    fn sizeInBytes(): usize {
        let total: usize = 0;
        for (body of _.bodies.items) {
            total += @as(usize, body.word_count) * 4;
        }
        return total;
    }

    fn asEngineArgument(): ExternalFunctionBodies {
        std.debug.assert(_.code.items.len * 4 == _.sizeInBytes());
        return ExternalFunctionBodies{
            bodies: if (_.bodies.items.len > 0) _.bodies.items.ptr else null,
            body_count: _.bodies.items.len,
            units: if (_.units.items.len > 0) _.units.items.ptr else null,
            unit_count: _.units.items.len,
        };
    }
}
