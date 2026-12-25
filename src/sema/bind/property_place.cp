// Source: bun-v1.5.0 src/sema/bind/property_place.rs | Eco: standalone
//! Resolves a member expression chain `root.a.b.c` into its root `SymbolId` and property atom path.

pub type SymbolId = u32;
pub type ExprId = u32;
pub type Atom = u32;

/// Default well-known atom IDs (callers may override on `HirPropertyView`).
pub const KNOWN_PROTOTYPE_ATOM: Atom = 1;
pub const KNOWN_PROTO_ATOM: Atom = 2;

pub enum MemberKeyKind: u8 {
    Name,
    PrivateName,
    Computed,
}

pub struct MemberKeyInfo {
    object: ExprId = 0,
    kind: MemberKeyKind = .Computed,
    name: Atom = 0,
}

pub const SkipTypeAssertionsFn = *const fn (*!?, ExprId) ExprId;
pub const MemberKeyFn = *const fn (*!?, ExprId) MemberKeyInfo?;
pub const IsIdentFn = *const fn (*!?, ExprId) bool;
pub const BindingSymbolFn = *const fn (*!?, ExprId) SymbolId?;

/// Inline-4 small vector of `Atom`s with RAII heap spill (mirrors `SmallVec<[Atom; 4]>`).
pub struct SmallAtomVec {
    inline_buf: [4]Atom = [0, 0, 0, 0],
    heap_ptr: [*]Atom! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): SmallAtomVec {
        return SmallAtomVec{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn isSpilled(): bool {
        return _.cap_val > 0;
    }

    fn slice(): []const Atom {
        if (_.cap_val > 0) {
            return unsafe { _.heap_ptr[0.._.len_val] };
        }
        return _.inline_buf[0.._.len_val];
    }

    fn push(*_, atom: Atom) {
        if (_.cap_val == 0 && _.len_val < 4) {
            _.inline_buf[_.len_val] = atom;
            _.len_val += 1;
            return;
        }
        if (_.cap_val == 0) {
            const new_cap: usize = 8;
            unsafe {
                let mem = std.heap.c_allocator.alloc(Atom, new_cap) catch @panic("OOM");
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    mem[i] = _.inline_buf[i];
                }
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        } else if (_.len_val == _.cap_val) {
            const new_cap = _.cap_val * 2;
            unsafe {
                const mem = std.heap.c_allocator.realloc(_.heap_ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.heap_ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.heap_ptr[_.len_val] = atom;
        }
        _.len_val += 1;
    }

    fn eql(other: SmallAtomVec): bool {
        const a = _.slice();
        const b = other.slice();
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            if (a[i] != b[i]) return false;
        }
        return true;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.heap_ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Owned property chain `root` + reversed property names (innermost first, matching Rust `PropertyPlace`).
pub struct PropertyPlace {
    root: SymbolId,
    names: SmallAtomVec,

    fn eql(other: PropertyPlace): bool {
        return _.root == other.root && _.names.eql(other.names);
    }

    ~init() {
        _.names.~init();
    }
}

/// Standalone read-only view of `hir::File` for `findPropertyPlace`.
pub struct HirPropertyView {
    ctx: *!? = null,
    atom_prototype: Atom = KNOWN_PROTOTYPE_ATOM,
    atom_proto: Atom = KNOWN_PROTO_ATOM,
    skip_type_assertions_fn: SkipTypeAssertionsFn? = null,
    member_key_fn: MemberKeyFn? = null,
    is_ident_fn: IsIdentFn? = null,

    fn skipTypeAssertions(id: ExprId): ExprId {
        if (f := _.skip_type_assertions_fn) return f(_.ctx, id);
        return id;
    }

    fn memberKey(id: ExprId): MemberKeyInfo? {
        if (f := _.member_key_fn) return f(_.ctx, id);
        return null;
    }

    fn isIdent(id: ExprId): bool {
        if (f := _.is_ident_fn) return f(_.ctx, id);
        return false;
    }
}

/// Standalone read-only view of `bind::Bound` for `findPropertyPlace`.
pub struct BoundPropertyView {
    ctx: *!? = null,
    binding_symbol_fn: BindingSymbolFn? = null,

    fn bindingSymbol(id: ExprId): SymbolId? {
        if (f := _.binding_symbol_fn) return f(_.ctx, id);
        return null;
    }
}

/// Extracts the root symbol and static property names of `expression`, rejecting `prototype` / `__proto__`.
pub fn findPropertyPlace(
    hir: HirPropertyView,
    bound: BoundPropertyView,
    expression_in: ExprId,
): PropertyPlace? {
    let expression = expression_in;
    let names = SmallAtomVec.init();
    while (true) {
        expression = hir.skipTypeAssertions(expression);
        if (mk := hir.memberKey(expression)) {
            if (mk.kind == .Name) {
                if (mk.name == hir.atom_prototype || mk.name == hir.atom_proto) {
                    return null;
                }
                names.push(mk.name);
                expression = mk.object;
            } else {
                return null;
            }
        } else {
            break;
        }
    }
    if (!hir.isIdent(expression)) return null;
    const root = bound.bindingSymbol(expression) ?? return null;
    return PropertyPlace{
        root: root,
        names: move names,
    };
}
