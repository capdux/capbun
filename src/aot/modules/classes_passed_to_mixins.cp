// Source: bun-v1.5.0 src/aot/modules/classes_passed_to_mixins.rs | Eco: decouple

import load_proj from "../load/project.cp";

pub const FileId = load_proj.FileId;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const PatId = u32;
pub const ParamId = u32;
pub const FN_ID_NONE: FnId = std.math.maxInt(u32);

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct ClassRef {
    file: FileId,
    class_id: ClassId,
}

pub union(enum) ClassDeclaration {
    Class: ClassRef,
    Function: FunctionRef,

    fn eql(other: ClassDeclaration): bool {
        return switch (_) {
            .Class a => switch (other) { .Class b => a.file.raw == b.file.raw && a.class_id == b.class_id, .Function => false },
            .Function a => switch (other) { .Function b => a.file.raw == b.file.raw && a.function == b.function, .Class => false },
        };
    }

    fn fileOf(): FileId {
        return switch (_) {
            .Class c => c.file,
            .Function f => f.file,
        };
    }
}

pub union(enum) NamedValue {
    Class: ClassRef,
    Function: FunctionRef,
    PrototypeOperation: void,
}

pub struct ParameterKey {
    file: FileId,
    function: FnId,
    index: u32,
}

pub struct PassedEntry {
    parameter: ParameterKey,
    decl: ClassDeclaration?,
}

pub struct CallInfo { callee: ExprId, args: []const ExprId }
pub union(enum) ExprKind { Ident: void, Dot: ExprId, Call: CallInfo, Class: ClassId, Fn: FnId, Spread: void, Other: void }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: void }
pub struct FnInfo { is_async_or_generator: bool, body: FnBody }
pub union(enum) StmtKind { Return: ExprId?, Other: void }

pub struct MixinProjectView {
    ctx: *!?,
    compiled_files: []const FileId,
    class_count_fn: *const fn (*!?, FileId): u32,
    class_extends_fn: *const fn (*!?, FileId, ClassId): ExprId?,
    expr_count_fn: *const fn (*!?, FileId): u32,
    expr_kind_fn: *const fn (*!?, FileId, ExprId): ExprKind,
    skip_type_assertions_fn: *const fn (*!?, FileId, ExprId): ExprId,
    is_dead_expr_fn: *const fn (*!?, FileId, ExprId): bool,
    param_symbol_fn: *const fn (*!?, FileId, ExprId): ParameterKey?,
    find_named_value_fn: *const fn (*!?, FileId, ExprId): NamedValue?,
    fn_info_fn: *const fn (*!?, FileId, FnId): FnInfo,
    fn_returns_fn: *const fn (*!?, FileId, FnId): []const StmtId,
    stmt_kind_fn: *const fn (*!?, FileId, StmtId): StmtKind,
}

pub struct FilesReferredMap {
    entries: std.AutoHashMap(u32, std.array_list.Managed(FileId)),

    ~init() {
        let it = _.entries.valueIterator();
        while (v := it.next()) v.deinit();
        _.entries.deinit();
    }
}

pub struct ClassesPassedToMixins {
    allocator: std.mem.Allocator,
    only_classes: std.AutoHashMap(ParameterKey, ClassDeclaration),
    files_referred_to: std.AutoHashMap(u32, std.array_list.Managed(FileId)),

    static fn init(allocator: std.mem.Allocator): ClassesPassedToMixins {
        return ClassesPassedToMixins{
            allocator: allocator,
            only_classes: std.AutoHashMap(ParameterKey, ClassDeclaration).init(allocator),
            files_referred_to: std.AutoHashMap(u32, std.array_list.Managed(FileId)).init(allocator),
        };
    }

    ~init() {
        _.only_classes.deinit();
        let it = _.files_referred_to.valueIterator();
        while (v := it.next()) v.deinit();
        _.files_referred_to.deinit();
    }

    static fn find(allocator: std.mem.Allocator, project: *const MixinProjectView): ClassesPassedToMixins! {
        let extended = std.AutoHashMap(ParameterKey, void).init(allocator);
        defer extended.deinit();
        for (file of project.compiled_files) {
            findParametersExtended(project, file, &extended)?;
        }
        if (extended.count() == 0) return ClassesPassedToMixins.init(allocator);

        let known = std.AutoHashMap(ParameterKey, ClassDeclaration?).init(allocator);
        defer known.deinit();
        let passed = std.array_list.Managed(PassedEntry).init(allocator);
        defer passed.deinit();
        for (file of project.compiled_files) {
            passed.clearRetainingCapacity();
            findClassesPassed(project, &extended, file, &passed)?;
            for (entry of passed.items) {
                const gop = known.getOrPut(entry.parameter)?;
                if (!gop.found_existing) {
                    gop.value_ptr.* = entry.decl;
                } else {
                    const same = if (a := gop.value_ptr.*) (if (b := entry.decl) a.eql(b) else false) else entry.decl == null;
                    if (!same) gop.value_ptr.* = null;
                }
            }
        }

        let found = ClassesPassedToMixins.init(allocator);
        errdefer found.~init();
        let it = known.iterator();
        while (entry := it.next()) {
            const decl = entry.value_ptr.* ?? continue;
            const param = entry.key_ptr.*;
            const file_of_decl = decl.fileOf();
            const gop = found.files_referred_to.getOrPut(param.file.raw)?;
            if (!gop.found_existing) {
                gop.value_ptr.* = std.array_list.Managed(FileId).init(allocator);
            }
            gop.value_ptr.append(file_of_decl)?;
            found.only_classes.put(param, decl)?;
        }
        return move found;
    }

    fn onlyClassPassed(function: FunctionRef, index: u32): ClassDeclaration? {
        return _.only_classes.get(ParameterKey{ file: function.file, function: function.function, index: index });
    }

    fn takeFilesReferredTo(*_): FilesReferredMap {
        const taken = _.files_referred_to;
        _.files_referred_to = std.AutoHashMap(u32, std.array_list.Managed(FileId)).init(_.allocator);
        return FilesReferredMap{ entries: taken };
    }
}

fn findParametersExtended(
    project: *const MixinProjectView,
    file: FileId,
    extended: *std.AutoHashMap(ParameterKey, void),
)! {
    const count = project.class_count_fn(project.ctx, file);
    let cid: u32 = 0;
    while (cid < count) : (cid += 1) {
        const heritage_opt = project.class_extends_fn(project.ctx, file, cid);
        const heritage_raw = heritage_opt ?? continue;
        const heritage = project.skip_type_assertions_fn(project.ctx, file, heritage_raw);
        const is_ident = switch (project.expr_kind_fn(project.ctx, file, heritage)) { .Ident => true, else => false };
        if (!is_ident) continue;
        if (param := project.param_symbol_fn(project.ctx, file, heritage)) {
            if (param.function != FN_ID_NONE) extended.put(param, {})?;
        }
    }
}

fn findClassesPassed(
    project: *const MixinProjectView,
    extended: *const std.AutoHashMap(ParameterKey, void),
    file: FileId,
    found: *std.array_list.Managed(PassedEntry),
)! {
    const count = project.expr_count_fn(project.ctx, file);
    let call: u32 = 0;
    while (call < count) : (call += 1) {
        const site = switch (project.expr_kind_fn(project.ctx, file, call)) { .Call c => c, else => continue };
        let arg_len: usize = 0;
        let has_candidate = false;
        while (arg_len < site.args.len) : (arg_len += 1) {
            const arg = site.args[arg_len];
            const is_spread = switch (project.expr_kind_fn(project.ctx, file, arg)) { .Spread => true, else => false };
            if (is_spread) break;
            if (mayBeClass(project, file, arg)) has_candidate = true;
        }
        if (!has_candidate || project.is_dead_expr_fn(project.ctx, file, call)) continue;
        const callee = project.skip_type_assertions_fn(project.ctx, file, site.callee);
        const function = findFunction(project, file, callee) ?? continue;
        const callee_is_call = switch (project.expr_kind_fn(project.ctx, file, callee)) { .Call => true, else => false };
        if (function.file.raw == file.raw && !callee_is_call) continue;
        let i: usize = 0;
        while (i < arg_len) : (i += 1) {
            const arg = site.args[i];
            const key = ParameterKey{ file: function.file, function: function.function, index: u32(i) };
            if (extended.contains(key) && mayBeClass(project, file, arg)) {
                found.append(PassedEntry{ parameter: key, decl: findClass(project, file, arg) })?;
            }
        }
    }
}

fn mayBeClass(project: *const MixinProjectView, file: FileId, raw_value: ExprId): bool {
    const value = project.skip_type_assertions_fn(project.ctx, file, raw_value);
    return switch (project.expr_kind_fn(project.ctx, file, value)) {
        .Class, .Call => true,
        else => isPathOfNames(project, file, value),
    };
}

fn isPathOfNames(project: *const MixinProjectView, file: FileId, start: ExprId): bool {
    let value = start;
    while (true) {
        value = project.skip_type_assertions_fn(project.ctx, file, value);
        switch (project.expr_kind_fn(project.ctx, file, value)) {
            .Ident => return true,
            .Dot obj => value = obj,
            else => return false,
        }
    }
}

fn findFunction(project: *const MixinProjectView, file: FileId, callee: ExprId): FunctionRef? {
    return switch (project.expr_kind_fn(project.ctx, file, callee)) {
        .Call site => {
            const maker_expr = project.skip_type_assertions_fn(project.ctx, file, site.callee);
            const maker = findNamedFunction(project, file, maker_expr) ?? return null;
            const returned = findValueReturned(project, maker) ?? return null;
            return findNamedFunction(project, maker.file, returned);
        },
        else => findNamedFunction(project, file, callee),
    };
}

fn findNamedFunction(project: *const MixinProjectView, file: FileId, value: ExprId): FunctionRef? {
    switch (project.expr_kind_fn(project.ctx, file, value)) {
        .Fn func => return FunctionRef{ file: file, function: func },
        else => {},
    }
    if (!isPathOfNames(project, file, value)) return null;
    const named = project.find_named_value_fn(project.ctx, file, value) ?? return null;
    return switch (named) {
        .Function func => func,
        .Class, .PrototypeOperation => null,
    };
}

fn findClass(project: *const MixinProjectView, file: FileId, raw_value: ExprId): ClassDeclaration? {
    const value = project.skip_type_assertions_fn(project.ctx, file, raw_value);
    return switch (project.expr_kind_fn(project.ctx, file, value)) {
        .Call site => {
            const callee = project.skip_type_assertions_fn(project.ctx, file, site.callee);
            const mixin = findFunction(project, file, callee) ?? return null;
            const returned = findValueReturned(project, mixin) ?? return null;
            return findNamedClass(project, mixin.file, returned);
        },
        else => findNamedClass(project, file, value),
    };
}

fn findNamedClass(project: *const MixinProjectView, file: FileId, value: ExprId): ClassDeclaration? {
    switch (project.expr_kind_fn(project.ctx, file, value)) {
        .Class cid => return ClassDeclaration{ Class: ClassRef{ file: file, class_id: cid } },
        else => {},
    }
    if (!isPathOfNames(project, file, value)) return null;
    const named = project.find_named_value_fn(project.ctx, file, value) ?? return null;
    return switch (named) {
        .Class c => ClassDeclaration{ Class: c },
        .Function f => ClassDeclaration{ Function: f },
        .PrototypeOperation => null,
    };
}

fn findValueReturned(project: *const MixinProjectView, called: FunctionRef): ExprId? {
    const info = project.fn_info_fn(project.ctx, called.file, called.function);
    if (info.is_async_or_generator) return null;
    const returned: ExprId = switch (info.body) {
        .Expr v => v,
        .Block => {
            const rets = project.fn_returns_fn(project.ctx, called.file, called.function);
            if (rets.len != 1) return null;
            switch (project.stmt_kind_fn(project.ctx, called.file, rets[0])) {
                .Return rv => rv ?? return null,
                .Other => return null,
            }
        },
        .None => return null,
    };
    return project.skip_type_assertions_fn(project.ctx, called.file, returned);
}
