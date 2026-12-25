// Source: bun-v1.5.0 src/format/js/settled/parser/tailwind.rs | Eco: standalone

pub const NodeId = u32;
pub const NONE_ID: NodeId = 0;

pub const FLAG_ESCAPE: u16 = 1 << 0;
pub const FLAG_MULTILINE: u16 = 1 << 1;
pub const FLAG_CHAIN: u16 = 1 << 2;

pub enum NodeKind: u8 {
    Ident, Call, Dot, Index, NonNull, Str, JsxStr, Template, TemplateType,
    Args, Spread, Unary, Cond, Logical, Binary, Array, Object, Prop, JsxContainer, Other,
}

pub struct NodeView {
    kind: NodeKind,
    flags: u16 = 0,
    start: u32 = 0,
    end: u32 = 0,
    parent: NodeId = 0,
    a: NodeId = 0,
    b: NodeId = 0,
    c: NodeId = 0,

    fn has(mask: u16): bool { return (_.flags & mask) != 0; }
}

pub struct TailwindConfig {
    follows_plugin: bool = false,
    is_class_fn: *const fn ([]const u8) bool,
    is_class_attr: *const fn ([]const u8) bool,
    is_sorted_classes: *const fn ([]const u8) bool,
}

pub fn hasWhitespace(bytes: []const u8): bool {
    for (b of bytes) { if (std.ascii.isWhitespace(b)) return true; }
    return false;
}

pub struct TailwindChecker {
    nodes: []const NodeView,
    source: []const u8,
    tailwind: TailwindConfig?,

    fn nodeAt(id: NodeId): NodeView { return _.nodes[id]; }
    fn sliceOf(start: u32, end: u32): []const u8 { return _.source[start..end]; }
    fn textOf(id: NodeId): []const u8 {
        const n = _.nodes[id];
        return _.source[n.start..n.end];
    }

    fn mayBeClassFunction(callee: NodeId): bool {
        const tw = _.tailwind ?? return false;
        let n = _.nodeAt(callee);
        while (n.kind == .Call || n.kind == .Dot || n.kind == .Index || n.kind == .NonNull) {
            n = _.nodeAt(n.a);
        }
        return n.kind == .Ident && tw.is_class_fn(_.sliceOf(n.start, n.end));
    }

    fn checkClassesInCall(call: NodeId): bool {
        const n = _.nodeAt(call);
        if (!_.mayBeClassFunction(n.a)) return true;
        if (_.nodeAt(n.a).kind != .Ident || n.has(FLAG_CHAIN)) return false;
        return _.checkClassesIn(n.c);
    }

    fn checkClassesInAttribute(attribute: NodeId): bool {
        const tw = _.tailwind ?? return false;
        const n = _.nodeAt(attribute);
        if (n.b != NONE_ID && tw.is_class_attr(_.textOf(n.a))) {
            return _.checkClassesIn(n.b);
        }
        return true;
    }

    fn isSortedIn(root: NodeId, leaf: NodeId): bool? {
        const tw = _.tailwind ?? return null;
        const is_template = _.nodeAt(leaf).kind == .Template;
        let current = leaf;
        let is_sorted: bool? = null;
        while (current != root) {
            current = _.nodeAt(current).parent;
            const n = _.nodeAt(current);
            switch (n.kind) {
                .Call => {
                    if (_.mayBeClassFunction(n.a)) return false;
                    if (!tw.follows_plugin && !is_template && is_sorted == null) is_sorted = false;
                },
                .Template => {
                    if (is_template) return null;
                    if (is_sorted == null) is_sorted = true;
                },
                .Binary => { if (is_template) return null; },
                .Args, .Dot, .Index, .NonNull, .Spread, .Unary, .Cond, .Logical, .Array, .Object, .Prop => {},
                .JsxContainer => { if (current != root) return null; },
                else => return null,
            }
        }
        return is_sorted ?? true;
    }

    fn checkClassesIn(root: NodeId): bool {
        const tw = _.tailwind ?? return false;
        const root_start = _.nodeAt(root).start;
        let id = root;
        while (id >= 1) : (id -= 1) {
            const n = _.nodeAt(id);
            if (n.start < root_start) break;
            const text = _.textOf(id);
            const is_str = n.kind == .Str || n.kind == .JsxStr || n.kind == .Template || n.kind == .TemplateType;
            if (!is_str || !hasWhitespace(text)) continue;
            const sorted_flag = _.isSortedIn(root, id) ?? return false;
            if (!sorted_flag) continue;
            if (n.has(FLAG_ESCAPE | FLAG_MULTILINE)) return false;
            if (n.kind != .Template) {
                if (text.len < 2) return false;
                const classes = text[1..text.len - 1];
                const trimmed = std.mem.trim(u8, classes, " \t\r\n");
                if (trimmed.len != classes.len) return false;
                if (std.mem.indexOfAny(u8, classes, "&\"'") != null) return false;
                if (!tw.is_sorted_classes(classes)) return false;
            }
        }
        return true;
    }
}
