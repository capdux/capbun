// Source: bun-v1.5.0 src/sema/check/aot/compiled_file.rs | Eco: standalone
//! Per-file AOT compilation queries, strictness overrides, and constant-folding hooks for Checker.

pub type Atom = u32;
pub type FileId = u32;
pub type ExprId = u32;
pub type PatId = u32;
pub type StmtId = u32;
pub type SigId = u32;
pub type TypeId = u32;

pub const TYPE_ANY: TypeId = 1;
pub const TYPE_SYMBOL: TypeId = 2;
pub const TYPE_MISSING: TypeId = 3;

pub enum Access: u8 { Read, Write }
pub enum Found: u8 { Direct, ByIndex }
pub enum FileRole: u8 { Checked, Inferred, Lib }
pub enum ModuleFormat: u8 { EsModule, CommonJs }
pub enum VarKind: u8 { Var, Let, Const }

pub struct FoundProperty {
    ty: TypeId,
    how: Found,
}

pub struct Sym {
    file: FileId,
    id: u32,
}

pub struct FilePat {
    file: FileId,
    pattern: PatId,
}

pub union(enum) PatParent {
    Var: u32,
    Other: void,
}

pub union(enum) AccessNode {
    IndexedAccessType: FileId,
    ElementAccess: FileId,
    PropertyName: FileId,
    BindingName: FileId,
    Name: FileId,
    None: void,
    Other: void,
}

pub union(enum) Constant {
    String: Atom,
    Other: void,
}

pub union(enum) FoldedValue {
    Constant: Constant,
    ConstantOutsideDeadZone: Constant,
    Unknown: void,
}

pub struct CompiledOptions {
    no_unchecked_indexed_access: bool = false,
    no_implicit_any: bool = false,
    strict_null_checks: bool = false,
    strict_function_types: bool = false,
    has_declarations_of_last_resort: bool = false,
    has_type_root_of_last_resort: bool = false,
}

pub struct CompiledHost {
    ctx: *!? = null,
    program_options: CompiledOptions = CompiledOptions{},
    is_compile_build: bool = false,
    has_compiled: *const fn (*!?, FileId) bool,
    is_compiled: *const fn (*!?, FileId) bool,
    module_options: *const fn (*!?, FileId) CompiledOptions,
    source_len: *const fn (*!?, FileId) u32,
    role: *const fn (*!?, FileId) FileRole,
    is_in_types_program: *const fn (*!?, FileId) bool,
    module_format: *const fn (*!?, FileId) ModuleFormat?,
    is_shorthand_ambient_module_symbol: *const fn (*!?, Sym) bool,
    is_of_last_resort: *const fn (*!?, FileId) bool,
    is_error_type: *const fn (*!?, TypeId) bool,
    property_type: *const fn (*!?, TypeId, TypeId, Atom, Access) FoundProperty?,
    with_missing: *const fn (*!?, TypeId) TypeId,
    filter_out_missing: *const fn (*!?, TypeId) TypeId,
    root_declaration: *const fn (*!?, FileId, PatId) PatParent,
    var_kind: *const fn (*!?, FileId, u32) VarKind,
    has_symbol_prop: *const fn (*!?, TypeId) bool,
    declared_sig_file: *const fn (*!?, SigId) FileId?,
    every_type_is_primitive: *const fn (*!?, TypeId) bool,
    is_dead_stmt: *const fn (*!?, FileId, StmtId) bool,
    is_dead_expr: *const fn (*!?, FileId, ExprId) bool,
    folded_constant: *const fn (*!?, FileId, ExprId) FoldedValue,
    constant_read: *const fn (*!?, FileId, ExprId) Constant?,
    constant_outside_dead_zone: *const fn (*!?, FileId, ExprId) Constant?,
}

pub fn host_in_compile_build(host: CompiledHost, file: FileId): bool {
    return host.has_compiled(host.ctx, file);
}

pub struct CompiledChecker {
    host: CompiledHost,

    fn property_type_in(*_, file: FileId, left_type: TypeId, apparent_type: TypeId, name: Atom, access: Access): FoundProperty? {
        const opt = _.host.property_type(_.host.ctx, left_type, apparent_type, name, access);
        if (opt == null) return null;
        let found = opt.?;
        const of_program = _.host.program_options.no_unchecked_indexed_access;
        const of_file = _.module_options(file).no_unchecked_indexed_access;
        if (found.how == .ByIndex && access == .Read && of_file != of_program) {
            found.ty = if (of_file) _.host.with_missing(_.host.ctx, found.ty) else _.host.filter_out_missing(_.host.ctx, found.ty);
        }
        return found;
    }

    fn keeps_unique_symbol(name: FilePat?): bool {
        if (fp := name) {
            return match (_.host.root_declaration(_.host.ctx, fp.file, fp.pattern)) {
                .Var decl => _.is_in_compile_build(fp.file) && _.host.var_kind(_.host.ctx, fp.file, decl) == .Const,
                .Other => false,
            };
        }
        return false;
    }

    fn may_have_symbol_index_signature(*_, object: TypeId, key: TypeId): bool {
        if (!_.host.is_compile_build || (key != TYPE_ANY && key != TYPE_SYMBOL)) return false;
        return _.host.has_symbol_prop(_.host.ctx, object);
    }

    fn module_options(file: FileId): CompiledOptions {
        return _.host.module_options(_.host.ctx, file);
    }

    fn is_in_compile_build(file: FileId): bool {
        return host_in_compile_build(_.host, file);
    }

    fn no_unchecked_indexed_access_at(node: AccessNode): bool {
        const file: FileId = match (node) {
            .IndexedAccessType f => f,
            .ElementAccess f => f,
            .PropertyName f => f,
            .BindingName f => f,
            .Name f => f,
            .None, .Other => return _.host.program_options.no_unchecked_indexed_access,
        };
        return _.module_options(file).no_unchecked_indexed_access;
    }

    fn is_compiled_file(file: FileId): bool {
        return _.host.is_compiled(_.host.ctx, file);
    }

    fn is_made_by_loader(file: FileId): bool {
        return _.is_compiled_file(file) && _.host.source_len(_.host.ctx, file) == 0;
    }

    fn is_declared_in_place_of_bun_types(module: Sym): bool {
        return _.host.is_shorthand_ambient_module_symbol(_.host.ctx, module) &&
            _.host.is_of_last_resort(_.host.ctx, module.file);
    }

    fn lacks_bun_types(): bool {
        return _.host.program_options.has_declarations_of_last_resort;
    }

    fn lacks_installed_bun_types(): bool {
        return _.lacks_bun_types() || _.host.program_options.has_type_root_of_last_resort;
    }

    fn base_of_interface_without_bun_types(base: TypeId): TypeId {
        return if (_.lacks_bun_types() && _.host.is_error_type(_.host.ctx, base)) TYPE_ANY else base;
    }

    fn is_inferred_file(file: FileId): bool {
        return _.is_in_compile_build(file) && _.host.role(_.host.ctx, file) == .Inferred;
    }

    fn is_out_of_sight_of_checked_files(file: FileId): bool {
        return _.is_inferred_file(file) && !_.host.is_in_types_program(_.host.ctx, file);
    }

    fn follows_untyped_variables(file: FileId): bool {
        return _.module_options(file).no_implicit_any || _.is_inferred_file(file);
    }

    fn reports_null_checks(file: FileId): bool {
        return _.host.program_options.strict_null_checks && _.module_options(file).strict_null_checks;
    }

    fn is_under_strict_function_types(*_, signature: SigId): bool {
        if (!_.host.program_options.strict_function_types || !_.host.is_compile_build) {
            return _.host.program_options.strict_function_types;
        }
        if (file := _.host.declared_sig_file(_.host.ctx, signature)) {
            return _.module_options(file).strict_function_types;
        }
        return true;
    }

    fn reports_implicit_any(file: FileId): bool {
        return _.module_options(file).no_implicit_any && !_.is_inferred_file(file);
    }

    fn is_non_strict_file_in_strict_program(file: FileId): bool {
        return _.is_in_compile_build(file) &&
            _.host.program_options.strict_null_checks &&
            !_.module_options(file).strict_null_checks;
    }

    fn follows_variables_that_start_empty(file: FileId): bool {
        return _.follows_untyped_variables(file) || _.is_non_strict_file_in_strict_program(file);
    }

    fn is_compiled_as_commonjs(file: FileId): bool {
        if (fmt := _.host.module_format(_.host.ctx, file)) return fmt == .CommonJs;
        return false;
    }

    fn has_only_default_at_run_time(importer: FileId, module_value: TypeId): bool {
        return _.is_in_compile_build(importer) && _.host.every_type_is_primitive(_.host.ctx, module_value);
    }

    fn is_dead_statement(file: FileId, statement: StmtId): bool {
        return _.is_in_compile_build(file) && _.host.is_dead_stmt(_.host.ctx, file, statement);
    }

    fn is_dead_expression(file: FileId, expression: ExprId): bool {
        return _.is_in_compile_build(file) && _.host.is_dead_expr(_.host.ctx, file, expression);
    }

    fn constant_string(file: FileId, key: ExprId): Atom? {
        if (!_.is_in_compile_build(file)) return null;
        let constant: Constant? = match (_.host.folded_constant(_.host.ctx, file, key)) {
            .Constant c => c,
            .ConstantOutsideDeadZone c => c,
            .Unknown => null,
        };
        if (constant == null) constant = _.host.constant_read(_.host.ctx, file, key);
        if (constant == null) constant = _.host.constant_outside_dead_zone(_.host.ctx, file, key);
        if (c := constant) {
            return match (c) {
                .String text => text,
                .Other => null,
            };
        }
        return null;
    }
}
