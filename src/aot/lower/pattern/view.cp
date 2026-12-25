// Source: bun-v1.5.0 src/aot/lower/pattern/view.rs | Eco: decouple

pub const ExprId = u32;
pub const PatId = u32;
pub const Atom = u32;
pub const PropKey = u64;
pub const NameKind = u8;
pub const Binding = u64;

pub const EXPR_NONE: ExprId = std.math.maxInt(ExprId);

pub enum DefaultHolder { ObjectPattern, ArrayPattern, Other }
pub union(enum) PatternNode { Binding: PatId, Assignment: ExprId }
pub enum NodeShape { Hole, Leaf, Object, Array }
pub struct SplitDefault { target: ExprId, default: ExprId }
pub struct IdentTarget { identifier: ExprId, name: Atom }
pub struct DefaultFnName { binding: Binding, name: Atom, position: u32 }

pub struct PatternProperty {
    key: PropKey,
    name_kind: NameKind,
    target: PatternNode,
    default: ExprId,
    is_rest: bool,
    position: u32,
}

pub struct PatternElement { target: PatternNode, default: ExprId, is_rest: bool }

pub fn node_shape(file: auto, node: PatternNode): NodeShape {
    return switch (node) {
        .Binding pattern => switch (file.hir.patAt(pattern).kind) {
            .Missing => .Hole,
            .Ident => .Leaf,
            .Object => .Object,
            .Array => .Array,
        },
        .Assignment target => switch (file.classify_assignment_target(target)) {
            .Elision => .Hole,
            .ObjectPattern => .Object,
            .ArrayPattern => .Array,
            .Identifier, .Expression => .Leaf,
        },
    };
}

pub fn has_annotated_root(file: auto, node: PatternNode): bool {
    let pattern = switch (node) {
        .Binding pat => pat,
        .Assignment => return false,
    };
    while (true) {
        switch (file.bound.pat_parent[pattern]) {
            .Prop info => { pattern = info.parent; }
            .Elem info => { pattern = info.parent; }
            .Var declaration => return file.hir.varDeclAt(declaration).ty.is_some(),
            .Param parameter => return file.hir.paramAt(parameter).ty.is_some(),
            .None => return false,
        }
    }
}

pub fn node_position(file: auto, node: PatternNode): u32 {
    return switch (node) {
        .Binding pattern => file.hir.patAt(pattern).pos,
        .Assignment target => file.hir.exprAt(target).pos,
    };
}

pub fn pattern_properties(
    allocator: std.mem.Allocator,
    file: auto,
    node: PatternNode,
): std.array_list.Managed(PatternProperty)! {
    const hir = file.hir;
    let properties = std.array_list.Managed(PatternProperty).init(allocator);
    errdefer properties.deinit();
    switch (node) {
        .Binding pattern => {
            const list = switch (hir.patAt(pattern).kind) {
                .Object l => l,
                else => return properties,
            };
            for (id of list.iter()) {
                const property = hir.bindingPropAt(id);
                properties.append(PatternProperty{
                    key: hir.runtime_binding_key(id),
                    name_kind: property.name_kind,
                    target: PatternNode{ Binding: property.value },
                    default: property.default,
                    is_rest: property.is_rest,
                    position: property.pos,
                })?;
            }
        }
        .Assignment literal => {
            const list = switch (file.classify_assignment_target(literal)) {
                .ObjectPattern l => l,
                else => return properties,
            };
            for (id of list.iter()) {
                const property = hir.propAt(id);
                let target_expr: ExprId = EXPR_NONE;
                let default_expr: ExprId = EXPR_NONE;
                let is_rest = false;
                switch (property.kind) {
                    .Spread => {
                        target_expr = skip_spread(file, property.value);
                        default_expr = EXPR_NONE;
                        is_rest = true;
                    }
                    .Init, .Shorthand => {
                        const split = split_assignment_default(file, property.value);
                        target_expr = split.target;
                        default_expr = split.default;
                        is_rest = false;
                    }
                    .Method, .Getter, .Setter => continue,
                }
                properties.append(PatternProperty{
                    key: hir.runtime_property_key(id),
                    name_kind: property.name_kind,
                    target: PatternNode{ Assignment: target_expr },
                    default: default_expr,
                    is_rest: is_rest,
                    position: property.pos,
                })?;
            }
        }
    }
    return properties;
}

pub fn pattern_elements(
    allocator: std.mem.Allocator,
    file: auto,
    node: PatternNode,
): std.array_list.Managed(PatternElement)! {
    const hir = file.hir;
    let elements = std.array_list.Managed(PatternElement).init(allocator);
    errdefer elements.deinit();
    switch (node) {
        .Binding pattern => {
            const list = switch (hir.patAt(pattern).kind) {
                .Array l => l,
                else => return elements,
            };
            for (id of list.iter()) {
                const element = hir.bindingElemAt(id);
                elements.append(PatternElement{
                    target: PatternNode{ Binding: element.pat },
                    default: element.default,
                    is_rest: element.is_rest,
                })?;
            }
        }
        .Assignment literal => {
            const list = switch (file.classify_assignment_target(literal)) {
                .ArrayPattern l => l,
                else => return elements,
            };
            for (item of hir.ids(list)) {
                const is_rest = switch (hir.exprAt(item).kind) {
                    .Spread => true,
                    else => false,
                };
                const split = if (is_rest)
                    SplitDefault{ target: skip_spread(file, item), default: EXPR_NONE }
                else
                    split_assignment_default(file, item);
                elements.append(PatternElement{
                    target: PatternNode{ Assignment: split.target },
                    default: split.default,
                    is_rest: is_rest,
                })?;
            }
        }
    }
    return elements;
}

pub fn written_leaf_name(file: auto, node: PatternNode): Atom? {
    return switch (node) {
        .Binding pattern => switch (file.hir.patAt(pattern).kind) {
            .Ident name => name,
            .Missing, .Object, .Array => null,
        },
        .Assignment target => {
            const ident_opt = identifier_target(file, target);
            if (ident_opt == null) return null;
            return switch (file.hir.exprAt(ident_opt.?.identifier).kind) {
                .Ident written => written,
                else => null,
            };
        }
    };
}

pub fn default_function_name(
    file: auto,
    node: PatternNode,
    default: ExprId,
    holder: DefaultHolder,
): DefaultFnName? {
    return switch (node) {
        .Binding pattern => {
            const name_opt = written_leaf_name(file, node);
            if (name_opt == null) return null;
            const binding = file.bound.initialized_binding(pattern);
            const is_container_member = switch (binding) {
                .Symbol symbol => switch (file.scopes.form(symbol)) {
                    .ContainerMember => true,
                    else => false,
                },
                .Arguments, .CommonJs, .Free => false,
            };
            if (!is_container_member || file.is_class_named_by_its_declaration(default)) {
                return DefaultFnName{
                    binding: binding.encode(),
                    name: name_opt.?,
                    position: file.hir.patAt(pattern).pos,
                };
            }
            return null;
        }
        .Assignment target => {
            const ident_opt = identifier_target(file, target);
            if (ident_opt == null) return null;
            const ident = ident_opt.?;
            const binding = file.bound.binding(ident.identifier);
            const position = file.hir.exprAt(ident.identifier).pos;
            const is_named = file.names_assigned_function(target)
                || (holder == .ArrayPattern
                    && !file.is_parenthesized_for_the_engine(target)
                    && file.is_class_named_by_its_declaration(default));
            if (is_named) {
                return DefaultFnName{
                    binding: binding.encode(),
                    name: ident.name,
                    position: position,
                };
            }
            return null;
        }
    };
}

pub fn property_name(file: auto, property: PatternProperty): Atom? {
    return switch (file.decode_prop_key(property.key)) {
        .Name name => name,
        .None => written_leaf_name(file, property.target),
        .Private, .Computed => null,
    };
}

pub fn nullish_error_name(file: auto, properties: []const PatternProperty): Atom? {
    if (properties.len == 0) return null;
    const first = properties[0];
    if (first.is_rest) return null;
    if (file.is_computed_name_kind(first.name_kind)) return null;
    return property_name(file, first);
}

fn split_assignment_default(file: auto, element: ExprId): SplitDefault {
    const erased = file.skip_type_syntax(element);
    return switch (file.hir.exprAt(erased).kind) {
        .Assign info => if (info.op == null)
            SplitDefault{ target: info.target, default: info.value }
        else
            SplitDefault{ target: element, default: EXPR_NONE },
        else => SplitDefault{ target: element, default: EXPR_NONE },
    };
}

fn identifier_target(file: auto, target: ExprId): IdentTarget? {
    return switch (file.classify_assignment_target(target)) {
        .Identifier info => IdentTarget{ identifier: info.identifier, name: info.name },
        else => null,
    };
}

fn skip_spread(file: auto, element: ExprId): ExprId {
    return switch (file.hir.exprAt(element).kind) {
        .Spread target => target,
        else => element,
    };
}
