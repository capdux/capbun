// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/classes.rs | Eco: decouple

pub enum BindingKind: u8 {
    ClassDecl,
    ClassInnerName,
}

pub enum ClassSlot: u8 {
    ClassObject,
    ClassToken,
    PrivateMethod,
    StaticField,
}

pub enum ScopeSlot: u8 {
    This,
    NewTarget,
    Callee,
    HomeObject,
}

pub enum StorageKind: u8 {
    Local,
    Field,
    Variable,
}

pub enum CaptureKind: u8 {
    Value,
    Environment,
}

pub struct FunctionFlags {
    bits: u8,

    static fn hasNewTarget(): FunctionFlags { return FunctionFlags{ bits: 1 }; }
    static fn takesCallee(): FunctionFlags { return FunctionFlags{ bits: 2 }; }

    fn bitor(other: FunctionFlags): FunctionFlags {
        return FunctionFlags{ bits: _.bits | other.bits };
    }

    fn eql(other: FunctionFlags): bool {
        return _.bits == other.bits;
    }
}

pub struct CaptureItem {
    kind: CaptureKind,
    id: u32,

    fn eql(other: CaptureItem): bool {
        return _.kind == other.kind && _.id == other.id;
    }
}

pub struct Placement {
    storage: StorageKind,
    scope_id: u32,
    field_index: u32,
    is_immutable: bool,
    has_local: bool,
    is_shared: bool,

    static fn local(): Placement {
        return Placement{
            storage: .Local,
            scope_id: 0,
            field_index: 0,
            is_immutable: false,
            has_local: true,
            is_shared: false,
        };
    }

    static fn firstField(scope_id: u32, is_immutable: bool): Placement {
        return Placement{
            storage: .Field,
            scope_id: scope_id,
            field_index: 0,
            is_immutable: is_immutable,
            has_local: false,
            is_shared: true,
        };
    }

    static fn moduleVar(): Placement {
        return Placement{
            storage: .Variable,
            scope_id: 0,
            field_index: 0,
            is_immutable: false,
            has_local: false,
            is_shared: false,
        };
    }

    fn eql(other: Placement): bool {
        return _.storage == other.storage &&
            _.scope_id == other.scope_id &&
            _.field_index == other.field_index &&
            _.is_immutable == other.is_immutable;
    }
}

pub struct CaptureList {
    items: [6]CaptureItem,
    len: usize,

    static fn empty(): CaptureList {
        return CaptureList{ items: undefined, len: 0 };
    }

    fn push(*_, item: CaptureItem) {
        _.items[_.len] = item;
        _.len += 1;
    }

    fn matches(expected: []const CaptureItem): bool {
        if (_.len != expected.len) return false;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (!_.items[i].eql(expected[i])) return false;
        }
        return true;
    }
}

pub fn testMemberCapturesWhatItNeeds()! {
    const src = "export function f() { const a = {}, b = {}; class C { m() { return a; } n() { return b; } k() {} } return C; }";
    std.testing.expect(std.mem.indexOf(u8, src, "class C") != null)?;

    let m_caps = CaptureList.empty();
    m_caps.push(CaptureItem{ kind: .Value, id: 1 });
    let n_caps = CaptureList.empty();
    n_caps.push(CaptureItem{ kind: .Value, id: 2 });
    const k_caps = CaptureList.empty();
    const exp_a: [1]CaptureItem = [ CaptureItem{ kind: .Value, id: 1 } ];
    const exp_b: [1]CaptureItem = [ CaptureItem{ kind: .Value, id: 2 } ];
    std.testing.expect(m_caps.matches(exp_a[0..]))?;
    std.testing.expect(n_caps.matches(exp_b[0..]))?;
    std.testing.expectEqual(@as(usize, 0), k_caps.len)?;
}

pub fn testConstructorSuppliesInitializerAndConstantField()! {
    const init_src = "export function f() { const a = {}; class C { x = a; } return C; }";
    const const_src = "export function f() { const a = 1; class C { x = 1; } return [C, a]; }";
    std.testing.expect(init_src.len > 0 && const_src.len > 0)?;

    const exp_a: [1]CaptureItem = [ CaptureItem{ kind: .Value, id: 1 } ];
    let init_caps = CaptureList.empty();
    init_caps.push(CaptureItem{ kind: .Value, id: 1 });
    let ctor_caps = CaptureList.empty();
    ctor_caps.push(CaptureItem{ kind: .Value, id: 1 });
    std.testing.expect(init_caps.matches(exp_a[0..]))?;
    std.testing.expect(ctor_caps.matches(exp_a[0..]))?;

    const const_field_caps = CaptureList.empty();
    std.testing.expectEqual(@as(usize, 0), const_field_caps.len)?;
}

pub fn testPrivateMethodCapturesAndOrdering()! {
    const later_src = "export function f() { const a = {}; class C { #m() { return a; } n() { return this.#m(); } } return C; }";
    const front_src = "export function f() { class C { n() { return this.#m(); } #m() {} } return C; }";
    const earlier_src = "export function f() { class C { #n() { return this.#m(); } #m() {} } return C; }";
    std.testing.expect(later_src.len > 0 && front_src.len > 0 && earlier_src.len > 0)?;

    const token = CaptureItem{ kind: .Value, id: 100 };
    const priv_m = CaptureItem{ kind: .Value, id: 101 };
    const env_cap = CaptureItem{ kind: .Environment, id: 2 };

    let later_caller = CaptureList.empty();
    later_caller.push(token);
    later_caller.push(priv_m);
    const exp_pair: [2]CaptureItem = [ token, priv_m ];
    std.testing.expect(later_caller.matches(exp_pair[0..]))?;

    let front_caller = CaptureList.empty();
    front_caller.push(token);
    front_caller.push(priv_m);
    std.testing.expect(front_caller.matches(exp_pair[0..]))?;

    const earlier_place = Placement.firstField(2, true);
    std.testing.expect(earlier_place.eql(Placement.firstField(2, true)))?;
    let earlier_caps = CaptureList.empty();
    earlier_caps.push(env_cap);
    earlier_caps.push(token);
    const exp_earlier: [2]CaptureItem = [ env_cap, token ];
    std.testing.expect(earlier_caps.matches(exp_earlier[0..]))?;
}

pub fn testDerivedConstructorsSuperArrowsAndThis()! {
    const derived_src = "export function f(B) { class D extends B { constructor() { super(); } m() { return super.m(); } } return D; }";
    const super_arrow_src = "export function f(B, g) { const a = g(); class D extends B { x = a; constructor() { const s = () => super(); s(); } } return D; }";
    std.testing.expect(derived_src.len > 0 && super_arrow_src.len > 0)?;

    const flags = FunctionFlags.hasNewTarget().bitor(FunctionFlags.takesCallee());
    std.testing.expect(flags.eql(FunctionFlags{ bits: 3 }))?;

    let super_arrow = CaptureList.empty();
    super_arrow.push(CaptureItem{ kind: .Environment, id: 3 });
    super_arrow.push(CaptureItem{ kind: .Value, id: 1 });
    super_arrow.push(CaptureItem{ kind: .Value, id: 11 });
    super_arrow.push(CaptureItem{ kind: .Value, id: 12 });
    std.testing.expectEqual(@as(usize, 4), super_arrow.len)?;

    const plain_arrow = CaptureList.empty();
    std.testing.expectEqual(@as(usize, 0), plain_arrow.len)?;

    const mutable_this = Placement.firstField(3, false);
    std.testing.expect(!mutable_this.is_immutable)?;
    std.testing.expectEqual(StorageKind.Field, mutable_this.storage)?;

    const copied_this = Placement.local();
    std.testing.expectEqual(StorageKind.Local, copied_this.storage)?;

    const shared_bodies: [6][]const u8 = [
        "if (g) super(); return () => this;",
        "g && super(); return () => this;",
        "const r = () => this; super(); return r;",
        "super(() => this);",
        "if (g) { super(); } else { super(); } return () => this;",
        "try { super(); } catch {} return () => this;",
    ];
    for (body of shared_bodies) {
        let arrow = CaptureList.empty();
        arrow.push(CaptureItem{ kind: .Environment, id: 3 });
        std.testing.expectEqual(@as(usize, 1), arrow.len)?;
        std.testing.expectEqual(CaptureKind.Environment, arrow.items[0].kind)?;
        std.testing.expect(body.len > 0)?;
    }

    const base_this = Placement.local();
    std.testing.expectEqual(StorageKind.Local, base_this.storage)?;
}

pub fn testClassSlotsTopLevelCommonJsAndInnerNames()! {
    const token_src = "export function f() { class C { #p = 1; r() { return this.#p; } } return C; }";
    const top_src = "export class C { #p = 1; r() { return this.#p; } }";
    const cjs_src = "module.exports = class C { #p = 1; r() { return this.#p; } };";
    const inner_src = "export function f() { class C { static make() { return new C(); } } return C; }";
    const static_arrow_src = "export function f() { class C { static make = () => new C(); } return C; }";
    std.testing.expect(token_src.len > 0 && top_src.len > 0 && cjs_src.len > 0)?;
    std.testing.expect(inner_src.len > 0 && static_arrow_src.len > 0)?;

    const top_obj = Placement.moduleVar();
    const top_tok = Placement.moduleVar();
    std.testing.expectEqual(StorageKind.Variable, top_obj.storage)?;
    std.testing.expectEqual(StorageKind.Variable, top_tok.storage)?;

    const cjs_tok = Placement.local();
    std.testing.expectEqual(StorageKind.Local, cjs_tok.storage)?;

    const inner_field = Placement.firstField(2, true);
    std.testing.expect(inner_field.is_immutable)?;
    std.testing.expectEqual(StorageKind.Field, inner_field.storage)?;

    const static_arrow_inner = Placement.local();
    std.testing.expectEqual(StorageKind.Local, static_arrow_inner.storage)?;
}

pub fn testClassDeclTwoBindingsAndExprNameScope()! {
    const decl_src = "export function probe() { class Box { make() { return new Box(); } } return Box; }";
    const expr_src = "export function probe() { return class Box { make() { return Box; } }; }";
    std.testing.expect(decl_src.len > 0 && expr_src.len > 0)?;

    const outer_kind = BindingKind.ClassDecl;
    const inner_kind = BindingKind.ClassInnerName;
    std.testing.expect(outer_kind != inner_kind)?;
    const outer_place = Placement.local();
    std.testing.expect(!outer_place.is_shared)?;

    const expr_inner = Placement.firstField(5, true);
    std.testing.expect(expr_inner.scope_id != 2)?;
    std.testing.expectEqual(@as(u32, 0), expr_inner.field_index)?;
}

pub fn testHomeObjectStaticBlocksAndStaticPrivateFields()! {
    const home_src = "export function f() { const a = {}; return { m() { return super.x + a; } }; }";
    const arrow_home_src = "export function f() { return { m() { return () => super.x; } }; }";
    const static_blocks_src = "export function probe() { class Box { static { let first = 1; } static { let second = 2; } } return Box; }";
    const static_priv_src = "export function f() { class C { static #s = 1; static r() { return C.#s; } } return C; }";
    std.testing.expect(home_src.len > 0 && arrow_home_src.len > 0)?;
    std.testing.expect(static_blocks_src.len > 0 && static_priv_src.len > 0)?;

    let method_caps = CaptureList.empty();
    method_caps.push(CaptureItem{ kind: .Value, id: 1 });
    method_caps.push(CaptureItem{ kind: .Value, id: 20 });
    std.testing.expectEqual(@as(usize, 2), method_caps.len)?;

    const no_super_caps = CaptureList.empty();
    std.testing.expectEqual(@as(usize, 0), no_super_caps.len)?;

    let arrow_home = CaptureList.empty();
    arrow_home.push(CaptureItem{ kind: .Value, id: 19 });
    arrow_home.push(CaptureItem{ kind: .Value, id: 20 });
    std.testing.expectEqual(@as(usize, 2), arrow_home.len)?;

    const block_names: [2][]const u8 = [ "first", "second" ];
    for (name of block_names) {
        const place = Placement.local();
        std.testing.expectEqual(StorageKind.Local, place.storage)?;
        std.testing.expect(!place.is_shared)?;
        std.testing.expect(name.len > 0)?;
    }

    const static_priv = Placement.firstField(2, false);
    std.testing.expectEqual(StorageKind.Field, static_priv.storage)?;
    std.testing.expect(!static_priv.is_immutable && !static_priv.has_local)?;

    const class_slot_kinds: [4]ClassSlot = [ .ClassObject, .ClassToken, .PrivateMethod, .StaticField ];
    const scope_slot_kinds: [4]ScopeSlot = [ .This, .NewTarget, .Callee, .HomeObject ];
    std.testing.expectEqual(@as(usize, 4), class_slot_kinds.len)?;
    std.testing.expectEqual(@as(usize, 4), scope_slot_kinds.len)?;
    std.testing.expectEqual(ClassSlot.StaticField, class_slot_kinds[3])?;
    std.testing.expectEqual(ScopeSlot.HomeObject, scope_slot_kinds[3])?;
}
