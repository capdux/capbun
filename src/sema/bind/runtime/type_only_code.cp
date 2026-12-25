// Source: bun-v1.5.0 src/sema/bind/runtime/type_only_code.rs | Eco: standalone
//! Tracks type-only scopes and expressions belonging to dropped class/interface members.

pub const ScopeId = u32;
pub const ExprId = u32;
pub const MemberId = u32;
pub const FnId = u32;
pub const ParamId = u32;
pub const ModuleId = u32;
pub const ClassId = u32;
pub const EnumId = u32;

pub const NO_SCOPE: ScopeId = 0xFFFF_FFFF;
pub const FLAG_AMBIENT: u32 = 1 << 0;

pub struct BitWords {
    ptr: ([*]u64)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): BitWords {
        return BitWords{};
    }

    fn has(index: usize): bool {
        const word_idx = index / 64;
        if (word_idx >= _.len_val) return false;
        const shift: u6 = @intCast(index % 64);
        return unsafe { ((_.ptr.?[word_idx] >> shift) & 1) != 0 };
    }

    fn insert(*_, index: usize): bool {
        const word_idx = index / 64;
        if (word_idx >= _.len_val) {
            const needed = word_idx + 1;
            if (needed > _.cap_val) {
                let new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
                while (new_cap < needed) {
                    new_cap *= 2;
                }
                unsafe {
                    const mem = if (_.cap_val == 0)
                        std.heap.c_allocator.alloc(u64, new_cap) catch @panic("OOM")
                    else
                        std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
            let i = _.len_val;
            while (i < needed) : (i += 1) {
                unsafe {
                    _.ptr.?[i] = 0;
                }
            }
            _.len_val = needed;
        }
        const shift: u6 = @intCast(index % 64);
        const mask: u64 = @as(u64, 1) << shift;
        unsafe {
            let p = _.ptr.?;
            const is_new = (p[word_idx] & mask) == 0;
            p[word_idx] |= mask;
            return is_new;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub union(enum) TreeNode {
    expr: ExprId,
    other: u32,
}

pub struct NodeStack {
    ptr: ([*]TreeNode)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): NodeStack {
        return NodeStack{};
    }

    fn push(*_, node: TreeNode) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(TreeNode, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = node;
        }
        _.len_val += 1;
    }

    fn pop(*_): TreeNode? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub union(enum) ScopeKind {
    fn_scope: FnId,
    module_scope: ModuleId,
    class_scope: ClassId,
    enum_scope: EnumId,
    type_only,
    other,
}

pub struct ScopeInfo {
    kind: ScopeKind,
    parent: ScopeId,
}

pub enum MemberOwnerKind: u8 {
    none,
    interface_owner,
    type_literal,
    class_owner,
}

pub union(enum) FnOwner {
    member: MemberId,
    other,
}

pub struct BoundFn {
    owner: FnOwner,
}

pub union(enum) PropKey {
    computed: ExprId,
    other,
}

pub struct MemberNode {
    key: PropKey,
    has_runtime: bool,
}

pub union(enum) DecoratorOwner {
    class_owner: ClassId,
    member: MemberId,
    param: ParamId,
}

pub struct DecoratorEntry {
    owner: DecoratorOwner,
    decorator: ExprId,
}

pub const PushChildrenFn = *const fn (*const void!, TreeNode, *NodeStack) void;

pub struct HirFile {
    ctx: *const void!,
    fn_has_body: []const bool,
    module_flags: []const u32,
    class_flags: []const u32,
    enum_flags: []const u32,
    members: []const MemberNode,
    decorators: []const DecoratorEntry,
    push_children_fn: PushChildrenFn,

    fn hasRuntimeMember(member: MemberId): bool {
        return _.members[member].has_runtime;
    }
}

pub struct BoundBuilder {
    scopes: []const ScopeInfo,
    member_owner: []const MemberOwnerKind,
    fns: []const BoundFn,
    param_fn: []const FnId,
}

pub struct TypeOnlyCode {
    scopes: BitWords,
    code_of_dropped_members: BitWords,

    static fn init(hir: HirFile, bound: BoundBuilder): TypeOnlyCode {
        let s = computeTypeScopes(hir, bound);
        let c = computeCodeOfDroppedMembers(hir, bound);
        return TypeOnlyCode{
            scopes: move s,
            code_of_dropped_members: move c,
        };
    }

    @inline fn hasScope(scope: ScopeId): bool {
        return _.scopes.has(scope);
    }

    @inline fn hasExpr(expr: ExprId, scope: ScopeId): bool {
        return _.hasScope(scope) || _.code_of_dropped_members.has(expr);
    }

    ~init() {
        _.scopes.~init();
        _.code_of_dropped_members.~init();
    }
}

fn computeTypeScopes(hir: HirFile, bound: BoundBuilder): BitWords {
    let type_scopes = BitWords.init();
    let index: usize = 0;
    while (index < bound.scopes.len) : (index += 1) {
        const scope = bound.scopes[index];
        let is_type_scope = false;
        switch (scope.kind) {
            .fn_scope f => {
                is_type_scope = !hir.fn_has_body[f];
            },
            .module_scope m => {
                is_type_scope = (hir.module_flags[m] & FLAG_AMBIENT) != 0;
            },
            .class_scope c => {
                is_type_scope = (hir.class_flags[c] & FLAG_AMBIENT) != 0;
            },
            .enum_scope e => {
                is_type_scope = (hir.enum_flags[e] & FLAG_AMBIENT) != 0;
            },
            .type_only => {
                is_type_scope = true;
            },
            .other => {
                is_type_scope = false;
            },
        }
        if (is_type_scope || (scope.parent != NO_SCOPE && type_scopes.has(scope.parent))) {
            * = type_scopes.insert(index);
        }
    }
    return move type_scopes;
}

fn computeCodeOfDroppedMembers(hir: HirFile, bound: BoundBuilder): BitWords {
    let stack = NodeStack.init();
    let index: usize = 0;
    while (index < hir.members.len) : (index += 1) {
        switch (hir.members[index].key) {
            .computed key => {
                const mid: MemberId = @intCast(index);
                if (!hasEvaluatedKey(hir, bound.member_owner[index], mid)) {
                    stack.push(TreeNode{ expr: key });
                }
            },
            .other => {},
        }
    }
    for (entry of hir.decorators) {
        let member: MemberId = 0;
        switch (entry.owner) {
            .class_owner => continue,
            .member m => {
                member = m;
            },
            .param parameter => {
                const fn_idx: usize = bound.param_fn[parameter];
                if (fn_idx >= bound.fns.len) continue;
                switch (bound.fns[fn_idx].owner) {
                    .member m => {
                        member = m;
                    },
                    .other => continue,
                }
            },
        }
        if (!hir.hasRuntimeMember(member)) {
            stack.push(TreeNode{ expr: entry.decorator });
        }
    }
    let code = BitWords.init();
    while (node := stack.pop()) {
        let is_new = true;
        switch (node) {
            .expr e => {
                is_new = code.insert(e);
            },
            .other => {
                is_new = true;
            },
        }
        if (is_new) {
            hir.push_children_fn(hir.ctx, node, &stack);
        }
    }
    return move code;
}

fn hasEvaluatedKey(hir: HirFile, owner: MemberOwnerKind, member: MemberId): bool {
    switch (owner) {
        .none => return true,
        .interface_owner, .type_literal => return false,
        .class_owner => return hir.hasRuntimeMember(member),
    }
}
