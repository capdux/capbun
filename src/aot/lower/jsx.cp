// Source: bun-v1.5.0 src/aot/lower/jsx.rs | Eco: decouple

pub import element from "./jsx/element.cp";
pub import props from "./jsx/props.cp";

pub const ExprId = u32;
pub const JsxId = u32;
pub const PropId = u32;

pub struct Element {
    expression: ExprId,
    jsx: JsxId,
    position: u32,
    key: PropId?,
}

pub fn find_key_argument(
    hir: auto,
    callee: auto,
    jsx: JsxId,
    sites_mod: auto,
): PropId? {
    return switch (callee) {
        .Factory => null,
        .Import imp => switch (imp) {
            .CreateElement => null,
            .Jsx, .Jsxs, .JsxDev, .Fragment => sites_mod.find_key_attribute(hir, jsx).key(),
        },
    };
}
