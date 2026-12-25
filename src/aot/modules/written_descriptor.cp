// Source: bun-v1.5.0 src/aot/modules/written_descriptor.rs | Eco: decouple

pub const ExprId = u32;
pub const PropId = u32;
pub const Atom = u32;

pub const KNOWN_VALUE: Atom = 1;
pub const KNOWN_GET: Atom = 2;
pub const KNOWN_SET: Atom = 3;
pub const KNOWN_WRITABLE: Atom = 4;
pub const KNOWN_ENUMERABLE: Atom = 5;
pub const KNOWN_CONFIGURABLE: Atom = 6;

pub enum PropKind: u8 { Init = 0, Shorthand = 1, Method = 2, Spread = 3, Getter = 4, Setter = 5 }
pub union(enum) PropKey { Name: Atom, Computed: void }
pub struct PropertyNode { key: PropKey, kind: PropKind, value: ExprId }
pub union(enum) ExprKind { Object: []const PropId, Other: void }
pub struct ExprNode { kind: ExprKind }

pub struct HirFileView {
    ctx: *!?,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    expr_fn: *const fn (*!?, ExprId): ExprNode,
    prop_fn: *const fn (*!?, PropId): PropertyNode,

    fn skipTypeAssertions(expr: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, expr); }
    fn exprAt(expr: ExprId): ExprNode { return _.expr_fn(_.ctx, expr); }
    fn propAt(prop: PropId): PropertyNode { return _.prop_fn(_.ctx, prop); }
}

pub union(enum) ConstantValue { Boolean: bool, Undefined: void, Null: void, Number: f64, String: Atom, BigInt: Atom }
pub union(enum) FoldedValue { Constant: ConstantValue, ConstantOutsideDeadZone: ConstantValue, Unknown: void }

pub struct DecisionsView {
    ctx: *!?,
    constant_fn: *const fn (*!?, *const HirFileView, ExprId): FoldedValue,
    fn constant(hir: *const HirFileView, expr: ExprId): FoldedValue { return _.constant_fn(_.ctx, hir, expr); }
}

pub struct DataPart { value: ExprId?, is_writable: bool? }
pub struct AccessorPart { getter: ExprId?, setter: ExprId? }
pub union(enum) DescribedPart { Data: DataPart, Accessor: AccessorPart }

fn readFlag(hir: *const HirFileView, decisions: *const DecisionsView, value: ExprId): bool? {
    return switch (decisions.constant(hir, hir.skipTypeAssertions(value))) {
        .Constant c => switch (c) {
            .Boolean b => b,
            .Undefined, .Null => false,
            .Number, .String, .BigInt => null,
        },
        .ConstantOutsideDeadZone, .Unknown => null,
    };
}

pub struct WrittenDescriptor {
    part: DescribedPart,
    is_enumerable: bool?,
    is_configurable: bool?,

    static fn read(hir: *const HirFileView, decisions: *const DecisionsView, descriptor: ExprId): WrittenDescriptor? {
        const properties: []const PropId = switch (hir.exprAt(hir.skipTypeAssertions(descriptor)).kind) {
            .Object props => props,
            .Other => return null,
        };
        let value: ExprId? = null;
        let getter: ExprId? = null;
        let setter: ExprId? = null;
        let is_writable: bool? = null;
        let is_enumerable: bool? = null;
        let is_configurable: bool? = null;

        for (prop_id of properties) {
            const property = hir.propAt(prop_id);
            const name: Atom = switch (property.key) { .Name atom => atom, .Computed => return null };
            switch (property.kind) { .Init, .Shorthand, .Method => {}, .Spread, .Getter, .Setter => return null }
            if (name == KNOWN_VALUE) { if (value != null) return null; value = property.value; }
            else if (name == KNOWN_GET) { if (getter != null) return null; getter = property.value; }
            else if (name == KNOWN_SET) { if (setter != null) return null; setter = property.value; }
            else if (name == KNOWN_WRITABLE) { is_writable = readFlag(hir, decisions, property.value) ?? return null; }
            else if (name == KNOWN_ENUMERABLE) { is_enumerable = readFlag(hir, decisions, property.value) ?? return null; }
            else if (name == KNOWN_CONFIGURABLE) { is_configurable = readFlag(hir, decisions, property.value) ?? return null; }
            else return null;
        }
        const is_data = value != null || is_writable != null;
        const is_accessor = getter != null || setter != null;
        if (is_accessor && is_data) return null;
        const part: DescribedPart = if (is_accessor)
            DescribedPart{ Accessor: AccessorPart{ getter: getter, setter: setter } }
        else
            DescribedPart{ Data: DataPart{ value: value, is_writable: is_writable } };
        return WrittenDescriptor{ part: part, is_enumerable: is_enumerable, is_configurable: is_configurable };
    }
}
