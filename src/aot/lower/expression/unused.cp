// Source: bun-v1.5.0 src/aot/lower/expression/unused.rs | Eco: decouple

pub const ExprId = u32;
pub const PropId = u32;

fn lower_properties_for_effect(lowering: auto, properties: auto) {
    const hir = lowering.file.hir;
    for (property of properties.iter()) {
        switch (hir.propAt(property).key) {
            .Computed key => {
                const lowered_key = lowering.lower_expression(key);
                lowering.builder.to_property_key(lowered_key);
            }
            else => {}
        }
        switch (hir.propAt(property).kind) {
            .Init, .Shorthand => lowering.lower_expression_for_effect(hir.propAt(property).value),
            .Method, .Getter, .Setter => {}
            .Spread => unreachable,
        }
    }
}

pub fn lower_simplified_expression(lowering: auto, expression: ExprId) {
    const hir = lowering.file.hir;
    let parts = std.array_list.Managed(ExprId).init(lowering.file.allocator);
    defer parts.deinit();
    switch (hir.exprAt(expression).kind) {
        .Cond c => parts.append(c.test_expr) catch unreachable,
        .Unary u => parts.append(u.operand) catch unreachable,
        .As a => parts.append(a.expr) catch unreachable,
        .Binary b => switch (b.op) {
            .And, .Or, .Nullish => parts.append(b.left) catch unreachable,
            else => {
                parts.append(b.left) catch unreachable;
                parts.append(b.right) catch unreachable;
            }
        },
        .Call site => {
            for (arg of hir.ids(hir.callAt(site).args)) { parts.append(arg) catch unreachable; }
        }
        .New site => {
            for (arg of hir.ids(hir.callAt(site).args)) { parts.append(arg) catch unreachable; }
        }
        .Array items => {
            for (item of hir.ids(items)) { parts.append(item) catch unreachable; }
        }
        .Object properties => return lower_properties_for_effect(lowering, properties),
        .Jsx => return lowering.lower_element_parts_for_effect(expression),
        else => unreachable,
    }
    for (part of parts.items) {
        lowering.lower_expression_for_effect(part);
    }
}
