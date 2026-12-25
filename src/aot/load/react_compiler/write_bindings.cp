// Source: bun-v1.5.0 src/aot/load/react_compiler/write_bindings.rs | Eco: decouple

pub const Atom = u32; pub const ExprId = u32; pub const ParamId = u32;
pub const PatId = u32; pub const PatElemId = u32; pub const PatPropId = u32; pub const TypeNodeId = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF; pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;

pub const FLAG_OPTIONAL: u32 = 1 << 0; pub const FLAG_REST: u32 = 1 << 1; pub const FLAG_REPARSED: u32 = 1 << 2;
pub const FLAG_PUBLIC: u32 = 1 << 3; pub const FLAG_PRIVATE: u32 = 1 << 4; pub const FLAG_PROTECTED: u32 = 1 << 5;
pub const FLAG_READONLY: u32 = 1 << 6; pub const FLAG_OVERRIDE: u32 = 1 << 7; pub const FLAG_PARAMETER_PROPERTY: u32 = 1 << 8;
const PRESERVED_PARAMETER_FLAGS: u32 =
    FLAG_OPTIONAL | FLAG_REPARSED | FLAG_PUBLIC | FLAG_PRIVATE | FLAG_PROTECTED | FLAG_READONLY | FLAG_OVERRIDE | FLAG_PARAMETER_PROPERTY;
pub const FN_FLAG_HAS_REST_ARG: u32 = 1 << 0; pub const PROP_FLAG_IS_SPREAD: u32 = 1 << 0;

pub struct Loc { start: i32 = -1 }
pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct Span { start: u32 = 0, len: u32 = 0, fn at(index: usize): u32 { return _.start + @as(u32, @intCast(index)); } }
pub enum NameKind: u8 { Identifier, StringLiteral, NumericLiteral, ComputedString, ComputedNumber }
pub union(enum) PropKey { None: void, Name: Atom, Computed: ExprId }
pub struct PropKeyResult { key: PropKey, name_kind: NameKind }
pub union(enum) PatKind { Ident: Atom, Array: Span, Object: Span, Missing: void }
pub struct PatNode { kind: PatKind, start: u32, end: u32 }
pub struct PatElem { pat: PatId, default_expr: ExprId, is_rest: bool, start: u32, end: u32 }
pub struct PatProp { key: PropKey, name_kind: NameKind, value: PatId, default_expr: ExprId, is_rest: bool, pos: u32, key_pos: u32, end: u32 }
pub struct Param { pat: PatId, ty: TypeNodeId, default_expr: ExprId, flags: u32, pos: u32, loc: TextRange }
pub struct ExprLoc { pos: u32 = 0, end: u32 = 0 }
pub struct TypeLoc { end: u32 = 0 }
pub struct BindingArrayItem { binding_idx: u32, default_expr_idx: u32? }
pub struct BindingArray { items: []const BindingArrayItem, has_spread: bool }
pub struct BindingProperty { key_expr_idx: u32, key_loc: Loc, value_binding_idx: u32, default_expr_idx: u32?, flags: u32 }
pub struct BindingObject { properties: []const BindingProperty }
pub union(enum) BindingData { BIdentifier: u32, BArray: BindingArray, BObject: BindingObject, BMissing: void }
pub struct AstBinding { data: BindingData, loc: Loc }
pub struct AstArg { binding_idx: u32, default_expr_idx: u32?, has_ts_decorators: bool, is_typescript_ctor_field: bool }
pub struct ReplacedParam { param: Param, is_before_required: bool }
pub struct AnnotatedParam { ty: TypeNodeId, flags: u32 }
pub err WriteBindingError { UnsupportedNode, OutOfMemory }

pub struct BindingWriter {
    allocator: std.mem.Allocator, is_js: bool, depth: u32 = 0, max_depth: u32 = 256,
    bindings: []const AstBinding, params: std.array_list.Managed(Param), pats: std.array_list.Managed(PatNode),
    pat_elems: std.array_list.Managed(PatElem), pat_props: std.array_list.Managed(PatProp),
    expr_locs: std.array_list.Managed(ExprLoc), type_locs: std.array_list.Managed(TypeLoc),
    last_error_node: []const u8 = "",

    ~init() {
        _.params.deinit(); _.pats.deinit(); _.pat_elems.deinit();
        _.pat_props.deinit(); _.expr_locs.deinit(); _.type_locs.deinit();
    }

    fn fail(*_, reason: []const u8): WriteBindingError { _.last_error_node = reason; return error.UnsupportedNode; }

    fn range_of(loc: Loc): TextRange {
        const p: u32 = if (loc.start >= 0) @as(u32, @intCast(loc.start)) else 0;
        return TextRange{ pos: p, end: p };
    }

    fn any_type(*_, position: u32): TypeNodeId! {
        const id = @as(TypeNodeId, @intCast(_.type_locs.items.len));
        _.type_locs.append(TypeLoc{ end: position })?;
        return id;
    }

    fn write_expr_or_none(*_, expr_idx: u32?): ExprId! {
        if (idx := expr_idx) {
            const id = @as(ExprId, @intCast(_.expr_locs.items.len));
            _.expr_locs.append(ExprLoc{ pos: idx, end: idx })?;
            return id;
        }
        return EXPR_NONE;
    }

    fn write_parameters(*_, parameters: []const AstArg, function_flags: u32, original: Span): Span!WriteBindingError {
        const has_rest = (function_flags & FN_FLAG_HAS_REST_ARG) != 0;
        let last_required: usize? = null;
        let oi: usize = original.len;
        while (oi > 0) {
            oi -= 1;
            const p = _.params.items[original.at(oi)];
            if (p.default_expr == EXPR_NONE && (p.flags & (FLAG_OPTIONAL | FLAG_REST)) == 0) { last_required = oi; break; }
        }
        let written = std.array_list.Managed(Param).init(_.allocator);
        defer written.deinit();
        written.ensureTotalCapacity(parameters.len)?;
        let idx: usize = 0;
        while (idx < parameters.len) : (idx += 1) {
            let is_before_required = false;
            if (last := last_required) { is_before_required = idx < last; }
            let replaced: ReplacedParam? = null;
            if (idx < original.len) {
                replaced = ReplacedParam{ param: _.params.items[original.at(idx)], is_before_required: is_before_required };
            }
            const is_rest = has_rest && (idx + 1 == parameters.len);
            written.append(_.write_parameter(&parameters[idx], is_rest, replaced)?)?;
        }
        const start = @as(u32, @intCast(_.params.items.len));
        _.params.appendSlice(written.items)?;
        return Span{ start: start, len: @as(u32, @intCast(written.items.len)) };
    }

    fn write_binding(*_, binding_idx: u32): PatId!WriteBindingError {
        if (_.depth >= _.max_depth) return _.fail("nesting");
        _.depth += 1;
        defer _.depth -= 1;
        const binding = _.bindings[binding_idx];
        const kind: PatKind = switch (binding.data) {
            .BIdentifier ref_id => PatKind{ Ident: ref_id },
            .BArray arr => PatKind{ Array: _.write_binding_elements(&arr)? },
            .BObject obj => PatKind{ Object: _.write_binding_properties(&obj)? },
            .BMissing => PatKind{ Missing: {} },
        };
        const r = _.range_of(binding.loc);
        const id = @as(PatId, @intCast(_.pats.items.len));
        _.pats.append(PatNode{ kind: kind, start: r.pos, end: r.end })?;
        return id;
    }

    fn write_parameter(*_, parameter: *const AstArg, is_rest: bool, replaced: ReplacedParam?): Param!WriteBindingError {
        if (parameter.has_ts_decorators || parameter.is_typescript_ctor_field) return _.fail("TypeScript parameter");
        const pat = _.write_binding(parameter.binding_idx)?;
        const default_expr = _.write_expr_or_none(parameter.default_expr_idx)?;
        const binding = _.bindings[parameter.binding_idx];
        const r = _.range_of(binding.loc);
        const is_identifier = switch (binding.data) { .BIdentifier => true, else => false };
        const can_be_optional = is_identifier && !is_rest && default_expr == EXPR_NONE;
        const ann = _.annotate_parameter(replaced, default_expr, can_be_optional, r.end)?;
        let flags = ann.flags;
        if (is_rest) flags |= FLAG_REST else flags &= ~FLAG_REST;
        const type_end: u32 = if (ann.ty != TYPE_NONE) _.type_locs.items[ann.ty].end else r.end;
        return Param{
            pat: pat, ty: ann.ty, default_expr: default_expr, flags: flags, pos: r.pos,
            loc: TextRange{ pos: r.pos, end: _.end_with_default(@max(r.end, type_end), default_expr) },
        };
    }

    fn annotate_parameter(*_, replaced: ReplacedParam?, default_expr: ExprId, can_be_optional: bool, position: u32): AnnotatedParam! {
        const is_typescript = !_.is_js;
        if (rep := replaced) {
            const flags = rep.param.flags & PRESERVED_PARAMETER_FLAGS;
            const has_default_in_body = rep.param.default_expr != EXPR_NONE && default_expr == EXPR_NONE;
            if (!has_default_in_body) return AnnotatedParam{ ty: rep.param.ty, flags: flags };
            const is_optional = can_be_optional && !rep.is_before_required;
            const reuses_annotation = !is_typescript || (is_optional && rep.param.ty != TYPE_NONE);
            const ty = if (reuses_annotation) rep.param.ty else _.any_type(position)?;
            return AnnotatedParam{ ty: ty, flags: if (is_optional) flags | FLAG_OPTIONAL else flags };
        }
        if (is_typescript && can_be_optional) return AnnotatedParam{ ty: _.any_type(position)?, flags: FLAG_OPTIONAL };
        if (is_typescript) return AnnotatedParam{ ty: _.any_type(position)?, flags: 0 };
        return AnnotatedParam{ ty: TYPE_NONE, flags: 0 };
    }

    fn write_binding_elements(*_, array: *const BindingArray): Span!WriteBindingError {
        let written = std.array_list.Managed(PatElem).init(_.allocator);
        defer written.deinit();
        written.ensureTotalCapacity(array.items.len)?;
        let idx: usize = 0;
        while (idx < array.items.len) : (idx += 1) {
            const item = array.items[idx];
            const pat = _.write_binding(item.binding_idx)?;
            const default_expr = _.write_expr_or_none(item.default_expr_idx)?;
            const r = _.range_of(_.bindings[item.binding_idx].loc);
            written.append(PatElem{
                pat: pat, default_expr: default_expr, is_rest: array.has_spread && (idx + 1 == array.items.len),
                start: r.pos, end: _.end_with_default(r.end, default_expr),
            })?;
        }
        const start = @as(u32, @intCast(_.pat_elems.items.len));
        _.pat_elems.appendSlice(written.items)?;
        return Span{ start: start, len: @as(u32, @intCast(written.items.len)) };
    }

    fn write_binding_properties(*_, object: *const BindingObject): Span!WriteBindingError {
        let written = std.array_list.Managed(PatProp).init(_.allocator);
        defer written.deinit();
        written.ensureTotalCapacity(object.properties.len)?;
        for (prop of object.properties) written.append(_.write_binding_property(&prop)?)?;
        const start = @as(u32, @intCast(_.pat_props.items.len));
        _.pat_props.appendSlice(written.items)?;
        return Span{ start: start, len: @as(u32, @intCast(written.items.len)) };
    }

    fn write_binding_property(*_, property: *const BindingProperty): PatProp!WriteBindingError {
        const is_rest = (property.flags & PROP_FLAG_IS_SPREAD) != 0;
        const kr = if (is_rest) PropKeyResult{ key: PropKey{ None: {} }, name_kind: .Identifier }
            else PropKeyResult{ key: PropKey{ Name: property.key_expr_idx }, name_kind: .Identifier };
        const value = _.write_binding(property.value_binding_idx)?;
        const default_expr = _.write_expr_or_none(property.default_expr_idx)?;
        const vr = _.range_of(_.bindings[property.value_binding_idx].loc);
        const key_pos = if (is_rest) vr.pos else _.range_of(property.key_loc).pos;
        return PatProp{
            key: kr.key, name_kind: kr.name_kind, value: value, default_expr: default_expr,
            is_rest: is_rest, pos: key_pos, key_pos: key_pos, end: _.end_with_default(vr.end, default_expr),
        };
    }

    fn end_with_default(end: u32, default_expr: ExprId): u32 {
        return if (default_expr == EXPR_NONE) end else @max(end, _.expr_locs.items[default_expr].end);
    }
}
