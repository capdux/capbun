// Source: bun-v1.5.0 src/aot/lower/module.rs | Eco: decouple

pub import body from "./module/body.cp";
pub import facades from "./module/facades.cp";
pub import imports from "./module/imports.cp";
pub import left_out from "./module/left_out.cp";
pub import library from "./module/library.cp";
pub import library_functions from "./module/library_functions.cp";
pub import runtime_value from "./module/runtime_value.cp";
pub import throwing from "./module/throwing.cp";

import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import commonjs_mod from "./commonjs.cp";
import data_mod from "./data.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeFunction = builtins_id.RuntimeFunction;
pub const DataId = ir_ids.DataId;
pub const FunctionId = ir_ids.FunctionId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;

pub const Atom = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub const finish_body = body.finish_body;
pub const LeftOutDeclarations = left_out.LeftOutDeclarations;
pub const collect_library_functions = library.collect_library_functions;
pub const LibraryFunctionForm = library.LibraryFunctionForm;
pub const library_function_form = library.library_function_form;
pub const lower_file_that_throws = throwing.lower_file_that_throws;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct AskedImport {
    file: FileId,
    name: Atom,
}

pub struct ModuleState {
    data: data_mod.DataState,
    commonjs: commonjs_mod.CommonJsState,
    path_comparisons: std.array_list.Managed(commonjs_mod.PathComparison),
    imports_replaceable_variable: bool?,
    names_of_file_by_text: std.AutoHashMap(Atom, SymbolId),
    has_names_by_text: bool,

    static fn init(allocator: std.mem.Allocator): ModuleState {
        return ModuleState{
            data: data_mod.DataState.init(allocator),
            commonjs: commonjs_mod.CommonJsState.init(allocator),
            path_comparisons: std.array_list.Managed(commonjs_mod.PathComparison).init(allocator),
            imports_replaceable_variable: null,
            names_of_file_by_text: std.AutoHashMap(Atom, SymbolId).init(allocator),
            has_names_by_text: false,
        };
    }

    ~init() {
        _.data.~init();
        _.commonjs.~init();
        _.path_comparisons.deinit();
        _.names_of_file_by_text.deinit();
    }
}

pub struct LibraryFunctions {
    linked_functions: std.AutoHashMap(RuntimeFunction, FunctionRef),
    left_out_functions: std.AutoHashMap(FunctionRef, void),
    left_out_declarations: LeftOutDeclarations,

    static fn init(allocator: std.mem.Allocator): LibraryFunctions {
        return LibraryFunctions{
            linked_functions: std.AutoHashMap(RuntimeFunction, FunctionRef).init(allocator),
            left_out_functions: std.AutoHashMap(FunctionRef, void).init(allocator),
            left_out_declarations: LeftOutDeclarations.init(allocator),
        };
    }

    ~init() {
        _.linked_functions.deinit();
        _.left_out_functions.deinit();
        _.left_out_declarations.~init();
    }

    static fn compute(
        allocator: std.mem.Allocator,
        files: auto,
        file_inputs: auto,
        sources: auto,
    ): LibraryFunctions! {
        let out = LibraryFunctions.init(allocator);
        errdefer out.~init();
        library_functions.collect_linked_functions(allocator, files, file_inputs, sources, *out.linked_functions)?;
        return out;
    }

    fn leave_out(*_, functions: []const FunctionRef)! {
        _.left_out_functions.clearRetainingCapacity();
        for (func_ref of functions) {
            _.left_out_functions.put(func_ref, undefined)?;
        }
    }

    fn is_left_out(function: FunctionRef): bool {
        return _.left_out_functions.contains(function);
    }

    fn leave_out_declarations(*_, move declarations: LeftOutDeclarations) {
        _.left_out_declarations.~init();
        _.left_out_declarations = move declarations;
    }

    fn find(function: RuntimeFunction): FunctionRef? {
        return _.linked_functions.get(function);
    }
}

pub struct ModuleRoots {
    body: FunctionId? = null,
    data: DataId? = null,
}

pub fn file_scope(file: auto): ScopeId {
    const scope = file.bound.scope_of_declaration(file.hir, .File);
    std.debug.assert(file.bound.scopeAt(scope).kind == .File);
    return scope;
}

pub fn is_moved_to_file_start(file: auto, statement: StmtId): bool {
    return file.source == .Program &&
        file.bound.parent_of_stmt(statement) == .File &&
        file.hir.is_moved_to_file_start(statement);
}

pub fn declare_module_roots(file: auto): ModuleRoots {
    return switch (file.source) {
        .Program, .RuntimeModule => body.declare_module_body(file),
        .RuntimeFunctions => {
            library.declare_library_functions(file);
            return ModuleRoots{};
        }
    };
}

pub fn emit_import_binding_asked(
    lowering: auto,
    binding: auto,
    name: StringId,
    asked: AskedImport?,
): ValueId {
    return imports.emit_import_binding_asked(lowering, binding, name, null, asked);
}

pub fn emit_binding_asked_by_call(
    lowering: auto,
    binding: auto,
    name: StringId,
    asked: AskedImport?,
): ValueId {
    return imports.emit_binding_asked_by_call(lowering, binding, name, asked);
}

pub fn emit_import_binding(
    lowering: auto,
    binding: auto,
    name: StringId,
): ValueId {
    return imports.emit_import_binding(lowering, binding, name, null);
}

pub fn lower_import_meta(lowering: auto): ValueId {
    return lowering.emit_module_builtin(BuiltinId.ImportMeta);
}
