// Source: bun-v1.5.0 src/sema/bind/runtime/namespace_exports.rs | Eco: standalone
//! Namespace container parameters and exported block bindings for runtime lowering.

pub const Atom = u32;
pub const SymbolId = u32;
pub const ScopeId = u32;
pub const ModuleId = u32;
pub const EnumId = u32;

pub const SYM_FLAG_FUNCTION_SCOPED_VARIABLE: u32 = 1 << 0;

pub enum BindingKind: u8 {
    no_binding = 0,
    parameter = 1,
    function_kind = 2,
    class_kind = 3,
    typescript_container = 4,

    fn maxKind(other: BindingKind): BindingKind {
        return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other;
    }
}

pub enum DeclarationKind: u8 {
    no_binding,
    value,
}

pub union(enum) Decl {
    var_decl: u32,
    req_decl: u32,
    fn_decl: u32,
    class_decl: u32,
    enum_decl: EnumId,
    module_decl: ModuleId,
    other: u32,
}

pub union(enum) ScopeKind {
    module_scope: ModuleId,
    enum_scope: EnumId,
    other,
}

pub union(enum) ModuleName {
    ident: Atom,
    str_lit: Atom,
    global,
}

pub struct DeclSymbolPair {
    decl: Decl,
    symbol: SymbolId,
}

pub struct SymbolKindPair {
    symbol: SymbolId,
    kind: BindingKind,
}

pub struct ScopeSymbolPair {
    scope: ScopeId,
    symbol: SymbolId,
}

pub struct DeclSymbolVec {
    ptr: ([*]DeclSymbolPair)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): DeclSymbolVec {
        return DeclSymbolVec{};
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const DeclSymbolPair {
        if (_.len_val == 0) {
            let empty: [0]DeclSymbolPair = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]DeclSymbolPair = undefined;
        return empty[0..0];
    }

    fn push(*_, item: DeclSymbolPair) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(DeclSymbolPair, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = item;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct SymbolKindVec {
    ptr: ([*]SymbolKindPair)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): SymbolKindVec {
        return SymbolKindVec{};
    }

    fn slice(): []const SymbolKindPair {
        if (_.len_val == 0) {
            let empty: [0]SymbolKindPair = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]SymbolKindPair = undefined;
        return empty[0..0];
    }

    fn push(*_, item: SymbolKindPair) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(SymbolKindPair, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = item;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct ScopeSymbolVec {
    ptr: ([*]ScopeSymbolPair)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ScopeSymbolVec {
        return ScopeSymbolVec{};
    }

    fn push(*_, item: ScopeSymbolPair) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(ScopeSymbolPair, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = item;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct SymbolInfo {
    decls: []const Decl,
    exported_value: SymbolId,
}

pub struct ScopeEntry {
    kind: ScopeKind,
    locals: []const SymbolId,
}

pub struct HirFile {
    modules: []const ModuleName,
    enums: []const Atom,
}

pub const MakesContainerFn = *const fn (*const void!, Decl) bool;
pub const AppendSymbolFn = *const fn (*!, Atom, u32, BindingKind, Decl, ScopeId) SymbolId;
pub const IsScopeBindingFn = *const fn (*const void!, SymbolId) bool;
pub const DeclKindFn = *const fn (*const void!, Decl) DeclarationKind;
pub const SortDeclsFn = *const fn (*DeclSymbolVec) void;

pub struct BoundBuilder {
    ctx: *const void!,
    mut_ctx: *!,
    scopes: []const ScopeEntry,
    symbols: []const SymbolInfo,
    makes_container_fn: MakesContainerFn,
    append_symbol_fn: AppendSymbolFn,
    decl_kind_fn: DeclKindFn,
}

pub struct RuntimeScopes {
    ctx: *const void!,
    is_scope_binding_fn: IsScopeBindingFn,

    fn isScopeBinding(local: SymbolId): bool {
        return _.is_scope_binding_fn(_.ctx, local);
    }
}

pub struct RuntimeDeclarations {
    container_parameters: ScopeSymbolVec,
    declared_symbols: DeclSymbolVec,
    binding_kinds: []BindingKind,
    sort_fn: SortDeclsFn?,

    ~init() {
        _.container_parameters.~init();
        _.declared_symbols.~init();
    }
}

@inline pub fn isBlockBinding(bound: BoundBuilder, kind: ScopeKind, local: SymbolId): bool {
    switch (kind) {
        .module_scope => return hasNoVariableDeclaration(bound, local),
        else => return false,
    }
}

fn hasNoVariableDeclaration(bound: BoundBuilder, local: SymbolId): bool {
    for (decl of bound.symbols[local].decls) {
        switch (decl) {
            .var_decl, .req_decl => return false,
            else => {},
        }
    }
    return true;
}

pub fn createContainerParameters(
    hir: HirFile,
    bound: BoundBuilder,
    declarations: *RuntimeDeclarations,
) {
    if (hir.modules.len == 0 && hir.enums.len == 0) return;
    let index: usize = 0;
    while (index < bound.scopes.len) : (index += 1) {
        let decl = Decl{ other: 0 };
        let name: Atom = 0;
        switch (bound.scopes[index].kind) {
            .module_scope it => {
                switch (hir.modules[it]) {
                    .ident ident_name => {
                        decl = Decl{ module_decl: it };
                        name = ident_name;
                    },
                    .str_lit, .global => continue,
                }
            },
            .enum_scope it => {
                decl = Decl{ enum_decl: it };
                name = hir.enums[it];
            },
            .other => continue,
        }
        if (!bound.makes_container_fn(bound.ctx, decl)) continue;
        const scope: ScopeId = @intCast(index);
        const parameter = bound.append_symbol_fn(
            bound.mut_ctx,
            name,
            SYM_FLAG_FUNCTION_SCOPED_VARIABLE,
            .parameter,
            decl,
            scope,
        );
        declarations.container_parameters.push(ScopeSymbolPair{ scope: scope, symbol: parameter });
    }
}

pub struct ExportedBlockBindings {
    symbols: DeclSymbolVec,
    kinds: SymbolKindVec,

    static fn init(): ExportedBlockBindings {
        return ExportedBlockBindings{
            symbols: DeclSymbolVec.init(),
            kinds: SymbolKindVec.init(),
        };
    }

    static fn collect(
        hir: HirFile,
        bound: BoundBuilder,
        scopes: RuntimeScopes,
    ): ExportedBlockBindings {
        if (hir.modules.len == 0) return ExportedBlockBindings.init();
        let bindings = ExportedBlockBindings.init();
        for (scope of bound.scopes) {
            switch (scope.kind) {
                .module_scope => {},
                else => continue,
            }
            for (local of scope.locals) {
                if (bound.symbols[local].exported_value != local &&
                    scopes.isScopeBinding(local) &&
                    isBlockBinding(bound, scope.kind, local))
                {
                    bindings.add(bound, local);
                }
            }
        }
        return move bindings;
    }

    fn add(*_, bound: BoundBuilder, local: SymbolId) {
        let kind: BindingKind = .no_binding;
        for (decl of bound.symbols[local].decls) {
            let declared: BindingKind = .no_binding;
            switch (decl) {
                .fn_decl => {
                    declared = .function_kind;
                },
                .class_decl => {
                    declared = .class_kind;
                },
                .enum_decl, .module_decl => {
                    declared = .typescript_container;
                },
                else => continue,
            }
            _.symbols.push(DeclSymbolPair{ decl: decl, symbol: local });
            if (bound.decl_kind_fn(bound.ctx, decl) != .no_binding) {
                kind = kind.maxKind(declared);
            }
        }
        _.kinds.push(SymbolKindPair{ symbol: local, kind: kind });
    }

    fn record(move _, declarations: *RuntimeDeclarations) {
        if (!_.symbols.isEmpty()) {
            for (pair of _.symbols.slice()) {
                declarations.declared_symbols.push(pair);
            }
            if (sort_fn := declarations.sort_fn) {
                sort_fn(&declarations.declared_symbols);
            }
        }
        for (entry of _.kinds.slice()) {
            const cur = declarations.binding_kinds[entry.symbol];
            declarations.binding_kinds[entry.symbol] = cur.maxKind(entry.kind);
        }
    }

    ~init() {
        _.symbols.~init();
        _.kinds.~init();
    }
}
