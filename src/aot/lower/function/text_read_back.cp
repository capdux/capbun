// Source: bun-v1.5.0 src/aot/lower/function/text_read_back.rs | Eco: decouple

import ir_generated from "../../ir/generated.cp";
import text_jsx from "./text_of_jsx.cp";
import text_mod from "./text.cp";

pub const SourceRange = ir_generated.SourceRange;
pub const ReplacedText = text_jsx.ReplacedText;
pub const EndsOfTexts = text_mod.EndsOfTexts;
pub const RangePair = text_mod.RangePair;
pub const PrintedFunctionPair = text_mod.PrintedFunctionPair;

pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const StmtId = u32;

pub enum What: u8 {
    Directive,
    Call,
    Construction,
    TaggedTemplate,
    Import,
    Assignment,
    Step,
    Deletion,
    Await,
    Yield,
    Throw,
    Name,
    Type,
    Member,

    fn describe(): []const u8 {
        switch (_) {
            .Directive => return "the directive",
            .Call => return "a call of",
            .Construction => return "a construction of",
            .TaggedTemplate => return "a template tagged by",
            .Import => return "an import()",
            .Assignment => return "an assignment to",
            .Step => return "a step of",
            .Deletion => return "a deletion of",
            .Await => return "an await",
            .Yield => return "a yield",
            .Throw => return "a throw",
            .Name => return "the name",
            .Type => return "a type",
            .Member => return "the member",
        }
    }
}

pub struct Part {
    what: What,
    name: []const u8,
    start: u32,
    end: u32,
    depth: usize?,
}

pub struct OpenNode {
    node: u32,
    count_around: usize,
}

pub struct WrapperPair {
    open: []const u8,
    close: []const u8,
}

pub const WRAPPERS: [3]WrapperPair = [
    WrapperPair{ open: "(", close: "\n)" },
    WrapperPair{ open: "({", close: "\n})" },
    WrapperPair{ open: "(class {", close: "\n})" },
];

pub struct ChangesOfText {
    written_anew: std.array_list.Managed(RangePair),
    written_behind: std.array_list.Managed(u32),
    left_out: std.array_list.Managed(RangePair),
    dead: std.array_list.Managed(RangePair),
    decided: std.array_list.Managed(RangePair),
    renames_private_names: bool,

    static fn init(allocator: std.mem.Allocator): ChangesOfText {
        return ChangesOfText{
            written_anew: std.array_list.Managed(RangePair).init(allocator),
            written_behind: std.array_list.Managed(u32).init(allocator),
            left_out: std.array_list.Managed(RangePair).init(allocator),
            dead: std.array_list.Managed(RangePair).init(allocator),
            decided: std.array_list.Managed(RangePair).init(allocator),
            renames_private_names: false,
        };
    }

    ~init() {
        _.written_anew.deinit();
        _.written_behind.deinit();
        _.left_out.deinit();
        _.dead.deinit();
        _.decided.deinit();
    }

    static fn of_replaced(allocator: std.mem.Allocator, replaced: []const ReplacedText): ChangesOfText! {
        let changes = ChangesOfText.init(allocator);
        errdefer changes.~init();

        for (part of replaced) {
            const text = part.text.items;
            if (text.len > 0 && text[0] == '#') {
                changes.renames_private_names = true;
            }
            if (is_trivial_replacement(text)) {
                changes.left_out.append(RangePair{ start: part.start, end: part.end })?;
            } else if (part.start == part.end) {
                changes.written_behind.append(part.start)?;
            } else {
                changes.written_anew.append(RangePair{ start: part.start, end: part.end })?;
            }
        }
        return changes;
    }

    static fn from_hir(
        allocator: std.mem.Allocator,
        hir: auto,
        decisions: auto,
        replaced: []const ReplacedText,
    ): ChangesOfText! {
        let changes = ChangesOfText.of_replaced(allocator, replaced)?;
        errdefer changes.~init();

        for (stmt_id of decisions.dead_stmts()) {
            const st = hir.stmtAt(stmt_id);
            changes.dead.append(RangePair{ start: st.start, end: st.loc.end })?;
        }
        for (expr_id of decisions.dead_exprs()) {
            changes.dead.append(RangePair{
                start: hir.start_of(expr_id),
                end: hir.end_of_expr(expr_id),
            })?;
        }

        for (expr of hir.exprs) {
            switch (expr.kind) {
                .Cond cond => {
                    const branches = hir.branches(cond.branches);
                    if (decisions.is_dead_expr(branches.yes) || decisions.is_dead_expr(branches.no)) {
                        changes.decided.append(RangePair{
                            start: hir.start_of(cond.test_expr),
                            end: hir.end_of_expr(cond.test_expr),
                        })?;
                    }
                }
                else => {}
            }
        }
        for (entry of decisions.decided()) {
            changes.decided.append(RangePair{
                start: hir.start_of(entry.expr),
                end: hir.end_of_expr(entry.expr),
            })?;
        }
        for (expr_id of decisions.operators_that_go_on_to_the_right()) {
            switch (hir.exprAt(expr_id).kind) {
                .Binary bin => {
                    changes.decided.append(RangePair{
                        start: hir.start_of(bin.left),
                        end: hir.end_of_expr(bin.left),
                    })?;
                }
                else => {}
            }
        }
        return changes;
    }

    fn written_anew_at(*_, stretches: []const RangePair)! {
        _.written_anew.appendSlice(stretches)?;
    }

    fn not_evaluated_by_text_at(*_, stretches: []const RangePair)! {
        _.dead.appendSlice(stretches)?;
    }
}

fn is_trivial_replacement(text: []const u8): bool {
    return text.len == 0
        || std.mem.eql(u8, text, "(")
        || std.mem.eql(u8, text, ")")
        || std.mem.eql(u8, text, "0, ")
        || std.mem.eql(u8, text, ";")
        || std.mem.eql(u8, text, " ");
}

pub struct Difference {
    start: u32,
    end: u32,
    message: std.array_list.Managed(u8),

    ~init() {
        _.message.deinit();
    }
}

pub struct Stretches {
    items: std.array_list.Managed(RangePair),

    static fn init(allocator: std.mem.Allocator, all: []const RangePair): Stretches! {
        let sorted = std.array_list.Managed(RangePair).init(allocator);
        defer sorted.deinit();

        for (stretch of all) {
            if (stretch.start < stretch.end) {
                sorted.append(stretch)?;
            }
        }
        sort_range_pairs(sorted.items);

        let merged = std.array_list.Managed(RangePair).init(allocator);
        errdefer merged.deinit();
        merged.ensureTotalCapacity(sorted.items.len)?;

        for (stretch of sorted.items) {
            if (merged.items.len > 0) {
                const last_idx = merged.items.len - 1;
                if (stretch.start < merged.items[last_idx].end) {
                    if (stretch.end > merged.items[last_idx].end) {
                        merged.items[last_idx].end = stretch.end;
                    }
                    continue;
                }
            }
            merged.append(stretch)?;
        }
        return Stretches{ items: merged };
    }

    static fn initSingle(allocator: std.mem.Allocator, start: u32, end: u32): Stretches! {
        let list = std.array_list.Managed(RangePair).init(allocator);
        errdefer list.deinit();
        list.append(RangePair{ start: start, end: end })?;
        return Stretches{ items: list };
    }

    ~init() {
        _.items.deinit();
    }

    fn find(at: u32): RangePair? {
        const next = partition_point_end_le(_.items.items, at);
        if (next < _.items.items.len) {
            const stretch = _.items.items[next];
            if (stretch.start <= at) {
                return stretch;
            }
        }
        return null;
    }

    fn hold(at: u32): bool {
        return _.find(at) != null;
    }
}

fn sort_range_pairs(items: []RangePair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && (cur.start < items[j - 1].start
            || (cur.start == items[j - 1].start && cur.end < items[j - 1].end))) : (j -= 1)
        {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn sort_u32_slice(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && cur < items[j - 1]) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn sort_parts_by_start(items: []Part) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && cur.start < items[j - 1].start) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn partition_point_end_le(ranges: []const RangePair, at: u32): usize {
    let low: usize = 0;
    let high: usize = ranges.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (ranges[mid].end <= at) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn partition_point_u32_le(values: []const u32, target: u32): usize {
    let low: usize = 0;
    let high: usize = values.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (values[mid] <= target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn partition_point_part_start_lt(parts: []const Part, target: u32): usize {
    let low: usize = 0;
    let high: usize = parts.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (parts[mid].start < target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn binary_search_u32(sorted: []const u32, target: u32): bool {
    let low: usize = 0;
    let high: usize = sorted.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = sorted[mid];
        if (cur == target) return true;
        if (cur < target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return false;
}

pub fn name_as_written(name: []const u8): []const u8 {
    const mark = std.mem.indexOfScalar(u8, name, '#') ?? return name;
    const tail = name[mark..];
    if (at_pos := std.mem.indexOfScalar(u8, tail, '@')) {
        return tail[0..at_pos];
    }
    return tail;
}

fn find_operand_under_types(file: auto, initial: ExprId): ExprId {
    let expression = initial;
    while (true) {
        switch (file.exprAt(expression).kind) {
            .As a => expression = a.expr,
            .Satisfies s => expression = s.expr,
            .Instantiation inst => expression = inst.expr,
            .AsConst e => expression = e,
            .NonNull e => expression = e,
            else => return expression,
        }
    }
}

fn find_name(file: auto, atoms: auto, expression: ExprId): []const u8 {
    const inner = find_operand_under_types(file, expression);
    switch (file.exprAt(inner).kind) {
        .Ident name => return name_as_written(atoms.bytes(name)),
        .Dot d => return name_as_written(atoms.bytes(d.name)),
        else => return "",
    }
}

fn asks_for_type_of_name(file: auto, expression: ExprId): bool {
    switch (file.exprAt(expression).kind) {
        .Unary u => {
            if (u.op != .Typeof) return false;
            const operand = find_operand_under_types(file, u.operand);
            return file.exprAt(operand).kind == .Ident;
        }
        else => return false,
    }
}

fn describe_expression(file: auto, atoms: auto, expression: ExprId, load_mod: auto): Part? {
    const expr = file.exprAt(expression);
    if (load_mod.is_created_below(file, expression)) {
        return Part{
            what: .Call,
            name: "create",
            start: expr.pos,
            end: expr.end,
            depth: null,
        };
    }

    let what: What = .Name;
    let named: ExprId? = null;
    switch (expr.kind) {
        .Call call => {
            what = .Call;
            named = file.callAt(call).callee;
        }
        .New call => {
            what = .Construction;
            named = file.callAt(call).callee;
        }
        .TaggedTemplate call => {
            what = .TaggedTemplate;
            named = file.callAt(call).callee;
        }
        .ImportCall => {
            what = .Import;
        }
        .Assign assign => {
            what = .Assignment;
            named = assign.target;
        }
        .Unary u => {
            if (u.op == .PreInc || u.op == .PreDec || u.op == .PostInc || u.op == .PostDec) {
                what = .Step;
                named = u.operand;
            } else if (u.op == .Delete) {
                what = .Deletion;
                named = u.operand;
            } else {
                return null;
            }
        }
        .Await => {
            what = .Await;
        }
        .Ident => {
            what = .Name;
            named = expression;
        }
        .Yield => {
            what = .Yield;
        }
        else => return null,
    }

    const name = if (n := named) find_name(file, atoms, n) else "";
    return Part{
        what: what,
        name: name,
        start: expr.pos,
        end: expr.end,
        depth: null,
    };
}

fn describe_statement(file: auto, atoms: auto, statement: StmtId): Part? {
    const stmt = file.stmtAt(statement);
    let what: What = .Throw;
    let name: []const u8 = "";
    switch (stmt.kind) {
        .Directive dir => {
            what = .Directive;
            name = atoms.bytes(dir.raw);
        }
        .Throw => {
            what = .Throw;
        }
        else => return null,
    }
    return Part{
        what: what,
        name: name,
        start: stmt.start,
        end: stmt.loc.end,
        depth: null,
    };
}

fn describe_member(file: auto, atoms: auto, member: MemberId): Part {
    const m = file.memberAt(member);
    const name = if (n := m.key.name()) name_as_written(atoms.bytes(n)) else "";
    return Part{
        what: .Member,
        name: name,
        start: m.name_pos,
        end: m.loc.end,
        depth: null,
    };
}

fn find_parts(
    allocator: std.mem.Allocator,
    file: auto,
    atoms: auto,
    texts: *const Stretches,
    load_mod: auto,
): std.array_list.Managed(Part)! {
    let parts = std.array_list.Managed(Part).init(allocator);
    errdefer parts.deinit();

    let open = std.array_list.Managed(OpenNode).init(allocator);
    defer open.deinit();
    open.append(OpenNode{ node: file.NODE_FILE, count_around: 0 })?;

    let starts_around = std.array_list.Managed(u32).init(allocator);
    defer starts_around.deinit();

    let children_buf = std.array_list.Managed(u32).init(allocator);
    defer children_buf.deinit();

    while (open.items.len > 0) {
        const entry = open.pop().?;
        starts_around.shrinkRetainingCapacity(entry.count_around);

        let part_opt: Part? = null;
        let start_of_level: u32? = null;
        let is_created_below_expr = false;

        switch (file.data(entry.node)) {
            .Type written => {
                const t = file.typeAt(written);
                parts.append(Part{
                    what: .Type,
                    name: "",
                    start: t.pos,
                    end: t.end,
                    depth: null,
                })?;
                continue;
            }
            .Expr expression => {
                if (asks_for_type_of_name(file, expression)) {
                    continue;
                }
                if (file.exprAt(expression).kind == .Cond) {
                    const written = load_mod.skip_to_written_use(file, atoms, expression);
                    if (written != expression) {
                        open.append(OpenNode{
                            node: file.node(written),
                            count_around: starts_around.items.len,
                        })?;
                        continue;
                    }
                } else {
                    part_opt = describe_expression(file, atoms, expression, load_mod);
                    is_created_below_expr = load_mod.is_created_below(file, expression);
                }
            }
            .Stmt statement => {
                start_of_level = file.stmtAt(statement).start;
                part_opt = describe_statement(file, atoms, statement);
            }
            .Member member => {
                start_of_level = file.memberAt(member).start;
                part_opt = describe_member(file, atoms, member);
            }
            else => {}
        }

        if (part := part_opt) {
            if (text_span := texts.find(part.start)) {
                const outside = partition_point_u32_le(starts_around.items, text_span.start);
                let with_depth = part;
                with_depth.depth = starts_around.items.len - outside;
                parts.append(with_depth)?;
                if (is_created_below_expr) {
                    parts.append(Part{
                        what: .Name,
                        name: "Object",
                        start: part.start,
                        end: part.end,
                        depth: null,
                    })?;
                }
            }
        }

        if (lvl := start_of_level) {
            starts_around.append(lvl)?;
        }

        children_buf.clearRetainingCapacity();
        file.collect_children(entry.node, &children_buf)?;
        let c_idx = children_buf.items.len;
        while (c_idx > 0) {
            c_idx -= 1;
            open.append(OpenNode{
                node: children_buf.items[c_idx],
                count_around: starts_around.items.len,
            })?;
        }
    }

    sort_parts_by_start(parts.items);
    return parts;
}

fn parts_match(a: Part, b: Part): bool {
    if (a.what != b.what) return false;
    const named_alike = a.name.len == 0 || b.name.len == 0 || std.mem.eql(u8, a.name, b.name);
    if (!named_alike) return false;
    const as_deep = a.depth == null || b.depth == null || a.depth.? == b.depth.?;
    return as_deep;
}

fn find_part_that_lacks(wanted: []const Part, among: []const Part): Part? {
    for (part of wanted) {
        let found = false;
        for (other of among) {
            if (parts_match(part, other)) {
                found = true;
                break;
            }
        }
        if (!found) return part;
    }
    return null;
}

fn say(allocator: std.mem.Allocator, part: Part, rest: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(part.what.describe())?;
    if (part.name.len > 0) {
        out.append(' ')?;
        out.appendSlice(part.name)?;
    }
    out.appendSlice(rest)?;
    return out;
}

fn forget_private_names(parts: []Part) {
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (parts[i].name.len > 0 && parts[i].name[0] == '#') {
            parts[i].name = "";
        }
    }
}

fn is_ident_byte(b: u8): bool {
    return (b >= 'a' && b <= 'z')
        || (b >= 'A' && b <= 'Z')
        || (b >= '0' && b <= '9')
        || b == '_'
        || b == '$'
        || b >= 0x80;
}

fn find_parts_of_tree(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    texts: *const Stretches,
    load_mod: auto,
): std.array_list.Managed(Part)! {
    let raw = find_parts(allocator, hir, atoms, texts, load_mod)?;
    defer raw.deinit();

    let of_tree = std.array_list.Managed(Part).init(allocator);
    errdefer of_tree.deinit();

    for (item of raw.items) {
        if (item.what == .Type) continue;
        let part = item;
        part.name = load_mod.written_name_of_local(part.name);
        if (part.what == .Name && part.name.len > 0 && part.name[0] == '%') {
            const s: usize = @intCast(part.start);
            const e: usize = @intCast(part.end);
            if (s <= e && e <= hir.text.len) {
                const written = hir.text[s..e];
                let all_name = true;
                for (b of written) {
                    if (!is_ident_byte(b)) {
                        all_name = false;
                        break;
                    }
                }
                if (all_name) {
                    part.name = written;
                }
            }
        }
        of_tree.append(part)?;
    }
    return of_tree;
}

pub struct FunctionsToReadBack {
    printed_text: []const u8,
    printed_left_out: []const RangePair,
    printed_put_in_braces: []const RangePair,
    functions: []const PrintedFunctionPair,
    jsx: []const RangePair,
    text_replaced: []const u8,
}

pub struct PartCount {
    what: What,
    name: []const u8,
    depth: usize?,
    count: usize,
}

fn find_unmatched_part(
    allocator: std.mem.Allocator,
    wanted: []const Part,
    among: []const Part,
): (Part?)! {
    let counts = std.array_list.Managed(PartCount).init(allocator);
    defer counts.deinit();
    let names = std.StringHashMap(void).init(allocator);
    defer names.deinit();

    for (part of among) {
        if (part.what == .Name) {
            names.put(part.name, undefined)?;
        } else {
            let incremented = false;
            let idx: usize = 0;
            while (idx < counts.items.len) : (idx += 1) {
                const c = counts.items[idx];
                if (c.what == part.what && c.depth == part.depth && std.mem.eql(u8, c.name, part.name)) {
                    counts.items[idx].count += 1;
                    incremented = true;
                    break;
                }
            }
            if (!incremented) {
                counts.append(PartCount{
                    what: part.what,
                    name: part.name,
                    depth: part.depth,
                    count: 1,
                })?;
            }
        }
    }

    let left = std.array_list.Managed(Part).init(allocator);
    defer left.deinit();

    for (part of wanted) {
        if (part.what == .Name) {
            if (!names.contains(part.name)) {
                return part;
            }
            continue;
        }
        let matched = false;
        let idx: usize = 0;
        while (idx < counts.items.len) : (idx += 1) {
            const c = counts.items[idx];
            if (c.count > 0 && c.what == part.what && c.depth == part.depth && std.mem.eql(u8, c.name, part.name)) {
                counts.items[idx].count -= 1;
                matched = true;
                break;
            }
        }
        if (!matched) {
            left.append(part)?;
        }
    }

    for (part of left.items) {
        let matched = false;
        let idx: usize = 0;
        while (idx < counts.items.len) : (idx += 1) {
            const c = counts.items[idx];
            if (c.count == 0 || c.what != part.what) continue;
            const named_alike = part.name.len == 0 || c.name.len == 0 || std.mem.eql(u8, part.name, c.name);
            const as_deep = part.depth == null || c.depth == null || part.depth.? == c.depth.?;
            if (named_alike && as_deep) {
                counts.items[idx].count -= 1;
                matched = true;
                break;
            }
        }
        if (!matched) {
            return part;
        }
    }
    return null;
}

fn is_builtin_global_name(name: []const u8): bool {
    return std.mem.eql(u8, name, "undefined")
        || std.mem.eql(u8, name, "NaN")
        || std.mem.eql(u8, name, "Infinity")
        || name.len == 0;
}

fn make_parse_error_message(
    allocator: std.mem.Allocator,
    text: []const u8,
    at: usize,
): std.array_list.Managed(u8)! {
    const lo = if (at > 24) at - 24 else 0;
    const hi = if (at + 8 < text.len) at + 8 else text.len;
    let msg = std.array_list.Managed(u8).init(allocator);
    errdefer msg.deinit();
    msg.appendSlice("it does not parse: ")?;
    if (lo <= hi && hi <= text.len) {
        msg.appendSlice(text[lo..hi])?;
    }
    return msg;
}

pub fn find_difference_in_printed_functions(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    ranges: auto,
    beside: *const FunctionsToReadBack,
    changes: *ChangesOfText,
    reader_of_file: auto,
    reader: auto,
    atoms_of_text: auto,
    load_mod: auto,
    count_read_back: *u64,
): (Difference?)! {
    let all_dead = std.array_list.Managed(RangePair).init(allocator);
    defer all_dead.deinit();
    all_dead.appendSlice(changes.dead.items)?;
    all_dead.appendSlice(beside.printed_left_out)?;

    let dead = Stretches.init(allocator, all_dead.items)?;
    defer dead.~init();
    let written_anew = Stretches.init(allocator, changes.written_anew.items)?;
    defer written_anew.~init();
    let left_out = Stretches.init(allocator, changes.left_out.items)?;
    defer left_out.~init();
    let decided = Stretches.init(allocator, changes.decided.items)?;
    defer decided.~init();
    let put_in_braces = Stretches.init(allocator, beside.printed_put_in_braces)?;
    defer put_in_braces.~init();
    let jsx = Stretches.init(allocator, beside.jsx)?;
    defer jsx.~init();

    sort_u32_slice(changes.written_behind.items);

    let stored_as_properties = std.StringHashMap(void).init(allocator);
    defer stored_as_properties.deinit();
    const fn_count: u32 = @intCast(hir.fns.len);
    let fn_id: FnId = 0;
    while (fn_id < fn_count) : (fn_id += 1) {
        for (parameter of hir.parameter_properties(fn_id)) {
            switch (hir.patAt(hir.paramAt(parameter).pat).kind) {
                .Ident name => stored_as_properties.put(atoms.bytes(name), undefined)?,
                else => {}
            }
        }
    }

    let written_ranges = std.array_list.Managed(RangePair).init(allocator);
    defer written_ranges.deinit();
    let printed_at = std.AutoHashMap(u32, SourceRange).init(allocator);
    defer printed_at.deinit();
    for (pair of beside.functions) {
        written_ranges.append(RangePair{ start: pair.written.start, end: pair.written.end })?;
        printed_at.put(pair.written.start, pair.printed)?;
    }

    let texts = Stretches.init(allocator, written_ranges.items)?;
    defer texts.~init();

    let of_tree = find_parts_of_tree(allocator, hir, atoms, &texts, load_mod)?;
    defer of_tree.deinit();

    let t_idx: usize = 0;
    while (t_idx < of_tree.items.len) : (t_idx += 1) {
        if (put_in_braces.hold(of_tree.items[t_idx].start) || jsx.hold(of_tree.items[t_idx].start)) {
            of_tree.items[t_idx].depth = null;
        }
    }
    if (changes.renames_private_names) {
        forget_private_names(of_tree.items);
    }

    let slice_tree = std.array_list.Managed(Part).init(allocator);
    defer slice_tree.deinit();
    let alive = std.array_list.Managed(Part).init(allocator);
    defer alive.deinit();
    let made_list = std.array_list.Managed(Part).init(allocator);
    defer made_list.deinit();

    for (span of texts.items.items) {
        const start = span.start;
        const end = span.end;
        const at = printed_at.get(start) ?? continue;
        const text = beside.printed_text[at.start..at.end];
        const original = hir.text[start..end];

        const parsed_opt = reader.read(text);
        if (parsed_opt == null) {
            const orig_parsed = reader_of_file.read(original) ?? continue;
            const err_at = reader.read_in_error(text, orig_parsed.wrapper) ?? continue;
            const msg = make_parse_error_message(allocator, text, err_at)?;
            return Difference{ start: start, end: end, message: msg };
        }
        const parsed = parsed_opt.?;
        count_read_back.* += 1;

        let whole = Stretches.initSingle(allocator, @intCast(parsed.wrapper.open.len), std.math.maxInt(u32))?;
        defer whole.~init();
        let of_text = find_parts(allocator, &parsed.file, atoms_of_text, &whole, load_mod)?;
        defer of_text.deinit();
        if (changes.renames_private_names) {
            forget_private_names(of_text.items);
        }

        const first = partition_point_part_start_lt(of_tree.items, start);
        const tail = of_tree.items[first..];
        const limit = partition_point_part_start_lt(tail, end);

        slice_tree.clearRetainingCapacity();
        alive.clearRetainingCapacity();
        let names_await = false;

        for (part of tail[0..limit]) {
            if (part.end > end) continue;
            slice_tree.append(part)?;
            if (std.mem.eql(u8, part.name, "await")) {
                names_await = true;
                continue;
            }
            const has_other_name = (part.what == .Name
                && (written_anew.hold(part.start)
                    || decided.hold(part.start)
                    || binary_search_u32(changes.written_behind.items, part.end)
                    || is_builtin_global_name(part.name)));
            const is_kept = !ranges.removes(part.start) || left_out.hold(part.start);
            if (is_kept && !dead.hold(part.start) && !has_other_name) {
                alive.append(part)?;
            }
        }

        if (lost := find_unmatched_part(allocator, alive.items, of_text.items)?) {
            const msg = say(allocator, lost, " is not in the printed text")?;
            return Difference{ start: lost.start, end: lost.end, message: msg };
        }

        let has_jsx = false;
        for (j of jsx.items.items) {
            if (start <= j.start && j.end <= end) {
                has_jsx = true;
                break;
            }
        }

        made_list.clearRetainingCapacity();
        for (part of of_text.items) {
            const is_expected = switch (part.what) {
                .Type => false,
                .Name => std.mem.indexOf(u8, original, part.name) != null
                    || std.mem.indexOf(u8, beside.text_replaced, part.name) != null
                    || std.mem.eql(u8, part.name, "undefined")
                    || std.mem.eql(u8, part.name, "NaN")
                    || std.mem.eql(u8, part.name, "Infinity")
                    || has_jsx,
                .Await => names_await,
                .Call => has_jsx,
                .Assignment, .Member => stored_as_properties.contains(part.name),
                else => false,
            };
            if (!is_expected) {
                made_list.append(part)?;
            }
        }

        if (made := find_unmatched_part(allocator, made_list.items, slice_tree.items)?) {
            const msg = say(allocator, made, " stands in the printed text and not in the tree")?;
            return Difference{ start: start, end: end, message: msg };
        }
    }
    return null;
}

pub fn find_difference_in_kept_texts(
    allocator: std.mem.Allocator,
    hir: auto,
    atoms: auto,
    ranges: auto,
    raw_texts: []const RangePair,
    changes: *ChangesOfText,
    reader_of_file: auto,
    reader: auto,
    atoms_of_kept: auto,
    load_mod: auto,
    count_read_back: *u64,
): (Difference?)! {
    const packed_ranges = ranges.pack();
    const kept_len = packed_ranges.kept_len(hir.text.len);
    let kept = std.array_list.Managed(u8).init(allocator);
    defer kept.deinit();
    kept.resize(kept_len)?;
    packed_ranges.remove_from(hir.text, kept.items);

    let dead = Stretches.init(allocator, changes.dead.items)?;
    defer dead.~init();
    let written = Stretches.init(allocator, ranges.texts_written_over())?;
    defer written.~init();
    let written_anew = Stretches.init(allocator, changes.written_anew.items)?;
    defer written_anew.~init();
    let left_out = Stretches.init(allocator, changes.left_out.items)?;
    defer left_out.~init();
    let decided = Stretches.init(allocator, changes.decided.items)?;
    defer decided.~init();

    sort_u32_slice(changes.written_behind.items);

    let texts = Stretches.init(allocator, raw_texts)?;
    defer texts.~init();
    let ends = EndsOfTexts.init(allocator, hir)?;
    defer ends.~init();

    let rewritten = std.array_list.Managed(u32).init(allocator);
    defer rewritten.deinit();
    for (func of hir.fns) {
        if (func.flags.contains(.REPLACED_BODY)) {
            rewritten.append(func.anchor)?;
        }
    }

    let of_tree = find_parts_of_tree(allocator, hir, atoms, &texts, load_mod)?;
    defer of_tree.deinit();

    const renames_private_names = changes.renames_private_names;
    if (renames_private_names) {
        forget_private_names(of_tree.items);
    }
    let idx: usize = 0;
    while (idx < of_tree.items.len) : (idx += 1) {
        if (written_anew.hold(of_tree.items[idx].start)) {
            of_tree.items[idx].depth = null;
        }
    }

    let slice_tree = std.array_list.Managed(Part).init(allocator);
    defer slice_tree.deinit();
    let alive = std.array_list.Managed(Part).init(allocator);
    defer alive.deinit();
    let copied = std.array_list.Managed(Part).init(allocator);
    defer copied.deinit();

    for (span of texts.items.items) {
        const start = span.start;
        const end = span.end;
        const original = hir.text[start..end];
        const kept_start = ranges.map_start(start);
        const kept_end = ends.map(ranges, start, end);
        const text = kept.items[kept_start..kept_end];

        let has_rewritten = false;
        for (at of rewritten.items) {
            if (start <= at && at < end) {
                has_rewritten = true;
                break;
            }
        }
        if (has_rewritten) continue;

        const parsed_opt = reader.read(text);
        if (parsed_opt == null) {
            const orig_parsed = reader_of_file.read(original) ?? continue;
            const err_at = reader.read_in_error(text, orig_parsed.wrapper) ?? continue;
            const msg = make_parse_error_message(allocator, text, err_at)?;
            return Difference{ start: start, end: end, message: msg };
        }
        const parsed = parsed_opt.?;
        count_read_back.* += 1;

        const shift: u32 = @intCast(parsed.wrapper.open.len);
        let whole = Stretches.initSingle(allocator, shift, std.math.maxInt(u32))?;
        defer whole.~init();
        let of_text = find_parts(allocator, &parsed.file, atoms_of_kept, &whole, load_mod)?;
        defer of_text.deinit();
        if (renames_private_names) {
            forget_private_names(of_text.items);
        }

        const first = partition_point_part_start_lt(of_tree.items, start);
        const tail = of_tree.items[first..];
        const limit = partition_point_part_start_lt(tail, end);

        slice_tree.clearRetainingCapacity();
        alive.clearRetainingCapacity();
        let names_await = false;

        for (part of tail[0..limit]) {
            if (part.end > end) continue;
            slice_tree.append(part)?;
            if (std.mem.eql(u8, part.name, "await")) {
                names_await = true;
                continue;
            }
            const is_kept = !ranges.removes(part.start);
            const is_name_that_may_go = (part.what == .Name
                && (written_anew.hold(part.start)
                    || decided.hold(part.start)
                    || binary_search_u32(changes.written_behind.items, part.end)));
            if (!dead.hold(part.start) && !is_name_that_may_go && (is_kept || left_out.hold(part.start))) {
                alive.append(part)?;
            }
        }

        if (lost := find_part_that_lacks(alive.items, of_text.items)) {
            const msg = say(allocator, lost, " is not in the text")?;
            return Difference{ start: lost.start, end: lost.end, message: msg };
        }

        copied.clearRetainingCapacity();
        for (part of of_text.items) {
            const unmapped = part.start - shift + kept_start;
            const check_type = (part.what == .Type || !written.hold(unmapped));
            if (check_type && !(names_await && part.what == .Await)) {
                copied.append(part)?;
            }
        }

        if (made := find_part_that_lacks(copied.items, slice_tree.items)) {
            const msg = say(allocator, made, " stands in the text and not in the tree")?;
            return Difference{ start: start, end: end, message: msg };
        }
    }
    return null;
}
