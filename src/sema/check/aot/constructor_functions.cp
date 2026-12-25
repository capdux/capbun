// Source: bun-v1.5.0 src/sema/check/aot/constructor_functions.rs | Eco: standalone
//! AOT inference of constructor-function instance types, mapped-type optionality checks, and `new` construction resolution.

pub type Atom = u32;
pub type FileId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type VarId = u32;
pub type SigId = u32;
pub type SymbolId = u32;
pub type TypeId = u32;
pub type MapperId = u32;

pub const TYPE_ANY: TypeId = 1;
pub const TYPE_UNRESOLVED: TypeId = 0;
pub const MAPPER_IDENTITY: MapperId = 0;
pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const PROP_EMPTY: u16 = 0;
pub const PROP_OPTIONAL: u16 = 1 << 0;
pub const PROP_METHOD: u16 = 1 << 1;

pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum SignatureKind: u8 { Call, Construct }
pub enum MappedModifier: u8 { None, Add, Remove }
pub enum ObjectMemberKind: u8 { Method, Field, Getter, Setter, GetterAndSetter }

pub struct Sym { file: FileId, id: u32 }
pub struct FileFn { file: FileId, function: FnId }
pub struct FuncInfo { kind: FnKind, has_body: bool, flags: u32, has_this_ty: bool }
pub union(enum) FnOwner { Expr: ExprId, Other: void }
pub union(enum) Parent { VarInit: VarId, Other: void }
pub union(enum) Binding { None: void, Symbol: SymbolId }
pub union(enum) BindingInitializer { Function: FnId, Expression: ExprId, Other: void }
pub union(enum) BindingStoreKind { Static: void, Prototype: ObjectMemberKind }
pub struct BindingStore { kind: BindingStoreKind, name: Atom, value: ExprId }
pub struct ThisStore { site: ExprId, name: Atom }
pub union(enum) ExprKind { This: void, New: ExprId, Ident: Atom, Fn: FnId, Other: void }
pub union(enum) StmtKind { Return: ExprId?, Other: void }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub union(enum) Decl { Fn: FnId, Var: PatId, TypeOnly: void, Other: void }
pub struct DeclSite { file: FileId, decl: Decl }
pub union(enum) TypeData { Ref: Sym, TypeLiteral: FileId, Mapped: void, Intersection: []const TypeId, Other: void }

pub struct Prop {
    name: Atom,
    flags: u16,
    source_type: TypeId = TYPE_ANY,
    mapper: MapperId = MAPPER_IDENTITY,
    name_type: TypeId = TYPE_UNRESOLVED,
}

pub struct SmallSym2 {
    items: [2]SymbolId = [0, 0],
    len: usize = 0,

    fn push(*_, sym: SymbolId) {
        if (_.len < 2) {
            _.items[_.len] = sym;
            _.len += 1;
        }
    }

    fn contains(sym: SymbolId): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.items[i] == sym) return true;
        }
        return false;
    }
}

pub struct CtorHost {
    ctx: *!? = null,
    is_stack_low: *const fn (*!?) bool,
    is_in_compile_build: *const fn (*!?, FileId) bool,
    is_compiled_file: *const fn (*!?, FileId) bool,
    is_out_of_sight_of_checked_files: *const fn (*!?, FileId) bool,
    func_info: *const fn (*!?, FileId, FnId) FuncInfo,
    fn_owner: *const fn (*!?, FileId, FnId) FnOwner,
    parent_of_expr: *const fn (*!?, FileId, ExprId) Parent,
    var_pat: *const fn (*!?, FileId, VarId) PatId,
    pat_kind: *const fn (*!?, FileId, PatId) PatKind,
    declared_symbol: *const fn (*!?, FileId, Decl) SymbolId?,
    fn_returns: *const fn (*!?, FileId, FnId) []const StmtId,
    stmt_kind: *const fn (*!?, FileId, StmtId) StmtKind,
    is_dead_statement: *const fn (*!?, FileId, StmtId) bool,
    skip_type_assertions: *const fn (*!?, FileId, ExprId) ExprId,
    skip_outer_expressions: *const fn (*!?, FileId, ExprId) ExprId,
    expr_kind: *const fn (*!?, FileId, ExprId) ExprKind,
    binding: *const fn (*!?, FileId, ExprId) Binding,
    runtime_is_computed: *const fn (*!?, FileId) bool,
    is_stable_beside_evals: *const fn (*!?, FileId, SymbolId) bool,
    binding_stores_of: *const fn (*!?, FileId, SymbolId) []const BindingStore,
    names_stored_into_this_of: *const fn (*!?, FileId, FnId) []const ThisStore,
    synth_shape: *const fn (*!?, FileId, FnId, []const Prop) TypeId,
    sig_decl: *const fn (*!?, SigId) FileFn?,
    sig_this_type: *const fn (*!?, SigId) TypeId?,
    signatures: *const fn (*!?, TypeId, SignatureKind) []const SigId,
    symbol_of_identifier: *const fn (*!?, FileId, ExprId, Atom) Sym?,
    resolve_alias: *const fn (*!?, Sym) Sym?,
    decls_of: *const fn (*!?, Sym) []const DeclSite,
    binding_initializer: *const fn (*!?, FileId, SymbolId) BindingInitializer,
    type_data: *const fn (*!?, TypeId) TypeData,
    mapped_modifiers_type: *const fn (*!?, TypeId) TypeId?,
    has_mapped_origin: *const fn (*!?, TypeId) bool,
    combined_mapped_optionality: *const fn (*!?, TypeId) MappedModifier,
    member_props: *const fn (*!?, TypeId) ([]const Prop)?,
    get_property_flags: *const fn (*!?, TypeId, Atom) u16?,
    memo_get: *const fn (*!?, FileId, FnId) (TypeId?)?,
    memo_insert: *const fn (*!?, FileId, FnId, TypeId?),
}

pub fn isConstructibleFunction(function: FuncInfo): bool {
    return (function.kind == .Decl || function.kind == .Expr)
        && function.has_body
        && (function.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
}

pub fn declaresTypeAlone(decl: Decl): bool { return decl == .TypeOnly; }

pub fn findBindingsOfFunction(host: CtorHost, file: FileId, function: FnId): SmallSym2 {
    const ctx = host.ctx;
    let bindings = SmallSym2{};
    if (sym := host.declared_symbol(ctx, file, Decl{ Fn: function })) bindings.push(sym);
    switch (host.fn_owner(ctx, file, function)) {
        .Expr expr => switch (host.parent_of_expr(ctx, file, expr)) {
            .VarInit v => {
                const pat = host.var_pat(ctx, file, v);
                if (host.pat_kind(ctx, file, pat) == .Ident) {
                    if (vsym := host.declared_symbol(ctx, file, Decl{ Var: pat })) bindings.push(vsym);
                }
            }
            .Other => {}
        },
        .Other => {}
    }
    return bindings;
}

pub struct CtorChecker {
    host: CtorHost,

    fn returnsThisOrOwnConstructions(file: FileId, function: FnId): bool {
        const ctx = _.host.ctx;
        const bindings = findBindingsOfFunction(_.host, file, function);
        for (stmt of _.host.fn_returns(ctx, file, function)) {
            const val_opt = switch (_.host.stmt_kind(ctx, file, stmt)) { .Return v => v, .Other => continue };
            const value = val_opt ?? continue;
            if (_.host.is_dead_statement(ctx, file, stmt)) continue;
            switch (_.host.expr_kind(ctx, file, _.host.skip_type_assertions(ctx, file, value))) {
                .This => {}
                .New callee_raw => {
                    const callee = _.host.skip_type_assertions(ctx, file, callee_raw);
                    if (_.host.expr_kind(ctx, file, callee) != .Ident) return false;
                    const ok = switch (_.host.binding(ctx, file, callee)) {
                        .Symbol sym => bindings.contains(sym),
                        .None => false,
                    };
                    if (!ok) return false;
                }
                else => return false,
            }
        }
        return true;
    }

    fn computeInstanceTypeOfConstructorFunction(*_, file: FileId, function: FnId): TypeId? {
        const ctx = _.host.ctx;
        if (!_.host.runtime_is_computed(ctx, file)) return null;
        const bindings = findBindingsOfFunction(_.host, file, function);
        let prop_cap: usize = 16;
        let props = unsafe { std.heap.page_allocator.alloc(Prop, prop_cap) catch return null };
        defer unsafe { std.heap.page_allocator.free(props); }
        let prop_len: usize = 0;
        let fn_cap: usize = 16;
        let given_this = unsafe { std.heap.page_allocator.alloc(FnId, fn_cap) catch return null };
        defer unsafe { std.heap.page_allocator.free(given_this); }
        given_this[0] = function;
        let fn_len: usize = 1;

        let bi: usize = 0;
        while (bi < bindings.len) : (bi += 1) {
            const binding = bindings.items[bi];
            if (!_.host.is_stable_beside_evals(ctx, file, binding)) continue;
            for (store of _.host.binding_stores_of(ctx, file, binding)) {
                const pflags = switch (store.kind) {
                    .Static => continue,
                    .Prototype mkind => if (mkind == .Method) PROP_METHOD else PROP_EMPTY,
                };
                if (!containsPropName(props[0..prop_len], store.name)) {
                    if (prop_len == prop_cap) {
                        props = growProps(props, prop_cap * 2) ?? return null;
                        prop_cap *= 2;
                    }
                    props[prop_len] = Prop{ name: store.name, flags: pflags };
                    prop_len += 1;
                }
                switch (_.host.expr_kind(ctx, file, store.value)) {
                    .Fn method => {
                        if (fn_len == fn_cap) {
                            given_this = growFns(given_this, fn_cap * 2) ?? return null;
                            fn_cap *= 2;
                        }
                        given_this[fn_len] = method;
                        fn_len += 1;
                    }
                    else => {}
                }
            }
        }
        let fi: usize = 0;
        while (fi < fn_len) : (fi += 1) {
            for (entry of _.host.names_stored_into_this_of(ctx, file, given_this[fi])) {
                if (!containsPropName(props[0..prop_len], entry.name)) {
                    if (prop_len == prop_cap) {
                        props = growProps(props, prop_cap * 2) ?? return null;
                        prop_cap *= 2;
                    }
                    props[prop_len] = Prop{ name: entry.name, flags: PROP_EMPTY };
                    prop_len += 1;
                }
            }
        }
        if (prop_len == 0) return null;
        return _.host.synth_shape(ctx, file, function, props[0..prop_len]);
    }

    fn instanceTypeBySignature(*_, site: FileId, signature: SigId): TypeId? {
        const ctx = _.host.ctx;
        const decl = _.host.sig_decl(ctx, signature) ?? return null;
        if (!_.host.is_out_of_sight_of_checked_files(ctx, site)) return null;
        return _.instanceTypeOfFunction(decl.file, decl.function);
    }

    fn instanceTypeOfFunction(*_, file: FileId, function: FnId): TypeId? {
        const ctx = _.host.ctx;
        if (!_.host.is_out_of_sight_of_checked_files(ctx, file)) return null;
        const declared = _.host.func_info(ctx, file, function);
        if (!isConstructibleFunction(declared) || declared.has_this_ty) return null;
        if (known := _.host.memo_get(ctx, file, function)) return known;
        const instance = _.computeInstanceTypeOfConstructorFunction(file, function);
        _.host.memo_insert(ctx, file, function, instance);
        return instance;
    }

    fn instanceTypeOfConstructorFunction(*_, site: FileId, constructor: TypeId): TypeId? {
        const ctx = _.host.ctx;
        if (!_.host.is_out_of_sight_of_checked_files(ctx, site)) return null;
        const sigs = _.host.signatures(ctx, constructor, .Call);
        if (sigs.len != 1) return null;
        return _.instanceTypeBySignature(site, sigs[0]);
    }

    fn returnsOwnConstructionsOnly(*_, file: FileId, function: FnId, binding: Sym): bool {
        const ctx = _.host.ctx;
        for (stmt of _.host.fn_returns(ctx, file, function)) {
            const val_opt = switch (_.host.stmt_kind(ctx, file, stmt)) { .Return v => v, .Other => continue };
            const value = val_opt ?? continue;
            const callee_raw = switch (_.host.expr_kind(ctx, file, _.host.skip_outer_expressions(ctx, file, value))) {
                .New c => c,
                else => return false,
            };
            const found = _.findCalleeBinding(file, _.host.skip_outer_expressions(ctx, file, callee_raw)) ?? return false;
            if (found.file != binding.file || found.id != binding.id) return false;
        }
        return true;
    }

    fn findCalleeBinding(*_, file: FileId, callee: ExprId): Sym? {
        const ctx = _.host.ctx;
        const name = switch (_.host.expr_kind(ctx, file, callee)) { .Ident n => n, else => return null };
        const sym = _.host.symbol_of_identifier(ctx, file, callee, name) ?? return null;
        return _.host.resolve_alias(ctx, sym);
    }

    fn findFunctionOfBinding(symbol: Sym): FileFn? {
        const ctx = _.host.ctx;
        let found: DeclSite? = null;
        for (site of _.host.decls_of(ctx, symbol)) {
            if (declaresTypeAlone(site.decl)) continue;
            if (found != null) return null;
            found = site;
        }
        const target = found ?? return null;
        if (!_.host.runtime_is_computed(ctx, target.file)) return null;
        const binding = _.host.declared_symbol(ctx, target.file, target.decl) ?? return null;
        if (!_.host.is_stable_beside_evals(ctx, target.file, binding)) return null;
        return switch (_.host.binding_initializer(ctx, target.file, binding)) {
            .Function f => FileFn{ file: target.file, function: f },
            .Expression val => switch (_.host.expr_kind(ctx, target.file, val)) {
                .Fn f => FileFn{ file: target.file, function: f },
                else => null,
            },
            .Other => null,
        };
    }

    fn isDeclaredInCompiledFiles(*_, object_type: TypeId): bool {
        const ctx = _.host.ctx;
        if (_.host.is_stack_low(ctx)) return false;
        return switch (_.host.type_data(ctx, object_type)) {
            .Ref target => {
                const decls = _.host.decls_of(ctx, target);
                if (decls.len == 0) return false;
                for (d of decls) {
                    if (!_.host.is_compiled_file(ctx, d.file)) return false;
                }
                return true;
            }
            .TypeLiteral file => _.host.is_compiled_file(ctx, file),
            .Mapped => if (modified := _.host.mapped_modifiers_type(ctx, object_type)) _.isDeclaredInCompiledFiles(modified) else false,
            .Intersection parts => {
                for (part of parts) {
                    if (!_.isDeclaredInCompiledFiles(part)) return false;
                }
                return true;
            }
            .Other => false,
        };
    }

    fn typeBehindMappedTypes(*_, mapped: TypeId): TypeId {
        const ctx = _.host.ctx;
        if (_.host.is_stack_low(ctx) || !_.host.has_mapped_origin(ctx, mapped)) return mapped;
        if (source := _.host.mapped_modifiers_type(ctx, mapped)) {
            if (source != mapped) return _.typeBehindMappedTypes(source);
        }
        return mapped;
    }

    fn hasOtherOptionalMembersThanMappedType(*_, object_type: TypeId): bool {
        const ctx = _.host.ctx;
        if (_.host.is_stack_low(ctx)) return false;
        switch (_.host.type_data(ctx, object_type)) {
            .Intersection parts => {
                for (part of parts) {
                    if (_.hasOtherOptionalMembersThanMappedType(part)) return true;
                }
                return false;
            }
            else => {}
        }
        if (_.host.combined_mapped_optionality(ctx, object_type) == .None) return false;
        const source = _.typeBehindMappedTypes(object_type);
        const props = _.host.member_props(ctx, object_type) ?? return false;
        for (member of props) {
            const is_opt = (member.flags & PROP_OPTIONAL) != 0;
            if (mflags := _.host.get_property_flags(ctx, source, member.name)) {
                if (((mflags & PROP_OPTIONAL) != 0) != is_opt) return true;
            }
        }
        return false;
    }

    fn typeConstructedByFunction(*_, file: FileId, callee: ExprId, sig_opt: SigId?): TypeId? {
        const ctx = _.host.ctx;
        if (!_.host.is_in_compile_build(ctx, file)) return null;
        const sig = sig_opt ?? return null;
        const decl = _.host.sig_decl(ctx, sig) ?? return null;
        const declared = _.host.func_info(ctx, decl.file, decl.function);
        if (!isConstructibleFunction(declared)) return null;
        if (!declared.has_this_ty) {
            const instance = _.instanceTypeBySignature(file, sig) ?? return null;
            return if (_.returnsThisOrOwnConstructions(decl.file, decl.function)) instance else null;
        }
        const binding = _.findCalleeBinding(file, callee) ?? return null;
        const fn_of = _.findFunctionOfBinding(binding) ?? return null;
        if (fn_of.file != decl.file || fn_of.function != decl.function) return null;
        if (!_.returnsOwnConstructionsOnly(decl.file, decl.function, binding)) return null;
        const constructed = _.host.sig_this_type(ctx, sig) ?? return null;
        const is_ordinary = _.isDeclaredInCompiledFiles(constructed)
            && _.host.signatures(ctx, constructed, .Call).len == 0
            && _.host.signatures(ctx, constructed, .Construct).len == 0;
        return if (is_ordinary) constructed else null;
    }
}

fn containsPropName(props: []const Prop, name: Atom): bool {
    for (p of props) { if (p.name == name) return true; }
    return false;
}

fn growProps(old: []Prop, new_cap: usize): ([]Prop)? {
    return unsafe {
        const next = std.heap.page_allocator.alloc(Prop, new_cap) catch return null;
        @memcpy(next[0..old.len], old);
        std.heap.page_allocator.free(old);
        next
    };
}

fn growFns(old: []FnId, new_cap: usize): ([]FnId)? {
    return unsafe {
        const next = std.heap.page_allocator.alloc(FnId, new_cap) catch return null;
        @memcpy(next[0..old.len], old);
        std.heap.page_allocator.free(old);
        next
    };
}
