// Source: bun-v1.5.0 src/sema/bind/binder/runtime_hooks.rs | Eco: standalone
//! Binder runtime hooks: declaration-scope walking, runtime scopes, private environments, and final runtime binding pass.

pub type ClassId = u32;
pub type ScopeId = u32;
pub type SymbolId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type ExprId = u32;
pub type Atom = u32;

pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const EXPR_FLAG_PRIVATE_NAME: u32 = 1 << 0;

pub enum ScopeKindTag: u8 {
    With,
    FieldInitializer,
    ClassDecorators,
    ImplicitBlock,
    Other,
}

pub struct ScopeKind {
    tag: ScopeKindTag = .Other,
    target: u32 = 0,
}

pub struct ScopeEntry {
    kind: ScopeKindTag = .Other,
    parent: ScopeId = 0,
}

pub enum ClassOwnerTag: u8 {
    Stmt,
    Expr,
    Other,
}

pub struct PrivateReference {
    reference: ExprId,
    name: Atom,
    class_id: ClassId?,
}

pub struct ClassIdList {
    ptr: ([*]ClassId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, item: ClassId) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(ClassId, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = item;
            }
        }
        _.len_val += 1;
    }

    fn pop(*_): ClassId? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }

    fn slice(): []const ClassId {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]ClassId = undefined;
        return empty[0..0];
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct PrivateRefList {
    ptr: ([*]PrivateReference!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, item: PrivateReference) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(PrivateReference, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = item;
            }
        }
        _.len_val += 1;
    }

    fn take(*_): PrivateRefList {
        const out = PrivateRefList{
            ptr: _.ptr,
            len_val: _.len_val,
            cap_val: _.cap_val,
        };
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
        return out;
    }

    fn sliceMut(*_): []PrivateReference {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]PrivateReference = undefined;
        return empty[0..0];
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct RuntimeHooksState {
    private_environments: ClassIdList = ClassIdList{},
    private_references: PrivateRefList = PrivateRefList{},
}

pub const ScopeAtFn = *const fn (*!?, ScopeId) ScopeEntry;
pub const PushScopeFn = *const fn (*!?, ScopeKind, SymbolId);
pub const PopScopeFn = *const fn (*!?);
pub const ClassOwnerFn = *const fn (*!?, ClassId) ClassOwnerTag;
pub const HasImplicitBlockFn = *const fn (*!?, StmtId, FnId) bool;
pub const ExprFlagsFn = *const fn (*!?, ExprId) u32;
pub type OptAtom = Atom?;
pub const CheckedPrivateNameFn = *const fn (*!?, ExprId) OptAtom;
pub const ClassDeclaresPrivateFn = *const fn (*!?, ClassId, Atom) bool;
pub const ComputeRuntimeFn = *const fn (*!?, []PrivateReference);

pub struct RuntimeHooksHost {
    ctx: *!? = null,
    has_runtime_options: bool = false,
    has_typescript_semantics: bool = false,
    legacy_decorators: bool = false,
    scope_at: ScopeAtFn,
    push_scope: PushScopeFn,
    pop_scope: PopScopeFn,
    class_owner: ClassOwnerFn,
    has_implicit_block: HasImplicitBlockFn,
    expr_flags: ExprFlagsFn,
    checked_private_name: CheckedPrivateNameFn,
    class_declares_private: ClassDeclaresPrivateFn,
    compute_runtime: ComputeRuntimeFn,
}

pub struct RuntimeHooksBinder {
    host: RuntimeHooksHost,
    scope: ScopeId = 0,
    runtime_hooks: RuntimeHooksState = RuntimeHooksState{},

    fn declarationScope(): ScopeId {
        return _.declarationScopeAt(_.scope);
    }

    fn declarationScopeAt(start_scope: ScopeId): ScopeId {
        let cur = start_scope;
        if (!_.host.has_runtime_options) return cur;
        while (true) {
            const s = _.host.scope_at(_.host.ctx, cur);
            if (s.kind == .With
                || s.kind == .FieldInitializer
                || s.kind == .ClassDecorators
                || s.kind == .ImplicitBlock)
            {
                cur = s.parent;
            } else {
                return cur;
            }
        }
    }

    fn pushRuntimeScope(*_, kind: ScopeKind): bool {
        const is_pushed = _.host.has_runtime_options;
        if (is_pushed) {
            _.host.push_scope(_.host.ctx, kind, SYMBOL_NONE);
        }
        return is_pushed;
    }

    fn pushScopeOfCodeBehindClass(*_, class_id: ClassId): bool {
        return _.host.has_typescript_semantics
            && _.host.legacy_decorators
            && _.host.class_owner(_.host.ctx, class_id) == .Stmt
            && _.pushRuntimeScope(ScopeKind{ tag: .ClassDecorators, target: class_id });
    }

    fn pushImplicitBlockScope(*_, statement: StmtId, function: FnId): bool {
        return _.host.has_runtime_options
            && _.host.has_implicit_block(_.host.ctx, statement, function)
            && _.pushRuntimeScope(ScopeKind{ tag: .ImplicitBlock, target: function });
    }

    fn popRuntimeScope(*_, is_pushed: bool) {
        if (is_pushed) {
            _.host.pop_scope(_.host.ctx);
        }
    }

    fn enterPrivateEnvironment(*_, class_id: ClassId) {
        if (_.host.has_runtime_options) {
            _.runtime_hooks.private_environments.push(class_id);
        }
    }

    fn leavePrivateEnvironment(*_) {
        * = _.runtime_hooks.private_environments.pop();
    }

    fn notePrivateReference(*_, reference: ExprId) {
        if ((_.host.expr_flags(_.host.ctx, reference) & EXPR_FLAG_PRIVATE_NAME) != 0
            && _.host.has_runtime_options)
        {
            _.notePrivateReferenceForRuntime(reference);
        }
    }

    fn notePrivateReferenceForRuntime(*_, reference: ExprId) {
        const name = _.host.checked_private_name(_.host.ctx, reference) ?? return;
        const envs = _.runtime_hooks.private_environments.slice();
        let found_class: ClassId? = null;
        let i = envs.len;
        while (i > 0) {
            i -= 1;
            const cid = envs[i];
            if (_.host.class_declares_private(_.host.ctx, cid, name)) {
                found_class = cid;
                break;
            }
        }
        _.runtime_hooks.private_references.push(PrivateReference{
            reference: reference,
            name: name,
            class_id: found_class,
        });
    }

    fn finishRuntimeBindings(*_) {
        if (!_.host.has_runtime_options) return;
        let refs = _.runtime_hooks.private_references.take();
        _.host.compute_runtime(_.host.ctx, refs.sliceMut());
    }
}
