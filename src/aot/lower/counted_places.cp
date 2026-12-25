// Source: bun-v1.5.0 src/aot/lower/counted_places.rs | Eco: decouple

import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import class_mod from "./class.cp";
import function_mod from "./function.cp";

pub const MethodKind = ir_gen.MethodKind;
pub const StringId = ir_ids.StringId;

pub const CaseId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const StmtId = u32;

const FILE_BODY: u32 = 0;
const NONE_U32: u32 = std.math.maxInt(u32);

pub struct CountedPlaces {
    description: std.array_list.Managed(u8),
    interned_description: StringId?,
    count: u32,
    statements: std.AutoHashMap(StmtId, u32),
    expressions: std.AutoHashMap(ExprId, u32),
    cases: std.AutoHashMap(CaseId, u32),
    functions: std.AutoHashMap(FnId, u32),
    made_constructors: std.AutoHashMap(ClassId, u32),
    made_getters: std.AutoHashMap(MemberId, u32),
    made_setters: std.AutoHashMap(MemberId, u32),
    generator_bodies: std.AutoHashMap(FnId, u32),
    rests_of_chains: std.AutoHashMap(ExprId, u32),

    static fn init_empty(allocator: std.mem.Allocator, path: []const u8): CountedPlaces {
        let desc = std.array_list.Managed(u8).init(allocator);
        desc.appendSlice(path) catch unreachable;
        desc.append('\n') catch unreachable;
        return CountedPlaces{
            description: move desc,
            interned_description: null,
            count: 0,
            statements: std.AutoHashMap(StmtId, u32).init(allocator),
            expressions: std.AutoHashMap(ExprId, u32).init(allocator),
            cases: std.AutoHashMap(CaseId, u32).init(allocator),
            functions: std.AutoHashMap(FnId, u32).init(allocator),
            made_constructors: std.AutoHashMap(ClassId, u32).init(allocator),
            made_getters: std.AutoHashMap(MemberId, u32).init(allocator),
            made_setters: std.AutoHashMap(MemberId, u32).init(allocator),
            generator_bodies: std.AutoHashMap(FnId, u32).init(allocator),
            rests_of_chains: std.AutoHashMap(ExprId, u32).init(allocator),
        };
    }

    ~init() {
        _.rests_of_chains.deinit();
        _.generator_bodies.deinit();
        _.made_setters.deinit();
        _.made_getters.deinit();
        _.made_constructors.deinit();
        _.functions.deinit();
        _.cases.deinit();
        _.expressions.deinit();
        _.statements.deinit();
        _.description.deinit();
    }
}

struct FunctionRange { start: u32, end: u32, counter: u32, parent: usize? }

union(enum) RangeOwner { Fn: FnId, InitExpr: ExprId }

struct RangeEntry { start: u32, end: u32, owner: RangeOwner }

struct PrintedSpan { stmt: StmtId, name_pos: u32 }

struct WordRange { start: u32, end: u32 }

struct ChainLink { base: ExprId, chain: u8 }

const CHAIN_NONE: u8 = 0;
const CHAIN_START: u8 = 1;
const CHAIN_CONT: u8 = 2;

struct Finder {
    allocator: std.mem.Allocator,
    places: CountedPlaces,
    functions: std.array_list.Managed(FunctionRange),
    suspensions: std.array_list.Managed(u32),
    getters_that_only_hold_keys: std.AutoHashMap(MemberId, u32),

    static fn init(allocator: std.mem.Allocator, path: []const u8): Finder {
        return Finder{
            allocator: allocator,
            places: CountedPlaces.init_empty(allocator, path),
            functions: std.array_list.Managed(FunctionRange).init(allocator),
            suspensions: std.array_list.Managed(u32).init(allocator),
            getters_that_only_hold_keys: std.AutoHashMap(MemberId, u32).init(allocator),
        };
    }

    ~init() {
        _.getters_that_only_hold_keys.deinit();
        _.suspensions.deinit();
        _.functions.deinit();
        _.places.~init();
    }

    fn append_u32(*_, val: u32) {
        let buf: [16]u8 = undefined;
        let len: usize = 0;
        let n = val;
        if (n == 0) {
            _.places.description.append('0') catch unreachable;
            return;
        }
        while (n > 0) {
            buf[len] = '0' + u8(n % 10);
            len += 1;
            n /= 10;
        }
        while (len > 0) {
            len -= 1;
            _.places.description.append(buf[len]) catch unreachable;
        }
    }

    fn add(*_, kind: u8, start: u32, end: u32, parent: u32?): u32 {
        _.places.description.append(kind) catch unreachable;
        _.places.description.append(' ') catch unreachable;
        _.append_u32(start);
        _.places.description.append(' ') catch unreachable;
        _.append_u32(end);
        if (p := parent) {
            _.places.description.append(' ') catch unreachable;
            _.append_u32(p);
        }
        _.places.description.append('\n') catch unreachable;
        const id = _.places.count;
        _.places.count += 1;
        return id;
    }

    fn add_function(*_, kind: u8, start: u32, end: u32, maker: u32, end_of_head: u32): u32 {
        const counter = _.add(kind, start, end, maker);
        if (_.places.description.items.len > 0) { _.places.description.items.len -= 1; }
        _.places.description.append(' ') catch unreachable;
        _.append_u32(end_of_head);
        _.places.description.append('\n') catch unreachable;
        return counter;
    }

    fn add_block(*_, start: u32, end: u32): u32? {
        if (start < end) { return _.add('b', start, end, null); }
        return null;
    }

    fn function_at(position: u32): u32 {
        const items = _.functions.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].start <= position) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let candidate: usize? = if (lo > 0) lo - 1 else null;
        while (idx := candidate) {
            const func_range = items[idx];
            if (position < func_range.end) { return func_range.counter; }
            candidate = func_range.parent;
        }
        return FILE_BODY;
    }

    fn has_extent_of_function(start: u32, end: u32): bool {
        const items = _.functions.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].start < start) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let idx = lo;
        while (idx < items.len && items[idx].start == start) : (idx += 1) {
            if (items[idx].end == end) { return true; }
        }
        return false;
    }

    fn count_statement(*_, statement: StmtId, start: u32, end: u32) {
        if (statement == NONE_U32 || _.places.statements.contains(statement)) { return; }
        if (counter := _.add_block(start, end)) { _.places.statements.put(statement, counter) catch unreachable; }
    }
}

fn find_start_of_field(hir: auto, member: auto, initializer: ExprId): u32 {
    if (member.is_computed_name()) { return hir.exprAt(initializer).pos - 1; }
    return member.name_pos;
}

fn sort_ranges(items: []RangeEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_after = prev.start > key.start
                || (prev.start == key.start && prev.end < key.end);
            if (!prev_after) { break; }
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

fn sort_u32_slice(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1] > key) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

pub fn find_counted_places(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    compiled: auto,
    fields_under_signed_members: []const MemberId,
    path: []const u8,
): CountedPlaces {
    let finder = Finder.init(allocator, path);
    const file_body = finder.add('b', 0, hir.source_len, null);
    std.debug.assert(file_body == FILE_BODY);

    finder_find_functions(*finder, hir, bound);
    finder_find_suspensions(*finder, hir);
    finder_find_statements(*finder, hir, bound);
    finder_find_expressions(*finder, hir);
    finder_find_rests_of_chains(*finder, hir);
    finder_find_printed_functions(*finder, hir);
    finder_find_text_printed_behind_classes(*finder, hir);
    finder_find_what_classes_print(*finder, hir, bound, compiled, fields_under_signed_members);
    finder_find_reads_of_constants(*finder, hir, bound, compiled);

    let result = move finder.places;
    finder.getters_that_only_hold_keys.deinit();
    finder.suspensions.deinit();
    finder.functions.deinit();
    return result;
}

fn finder_count_expression(finder: *Finder, hir: auto, expression: ExprId, start: u32, end: u32) {
    if (expression == NONE_U32
        || finder.places.expressions.contains(expression)
        || finder.has_extent_of_function(start, end))
    {
        return;
    }
    const counter_opt = finder.add_block(start, end);
    if (counter_opt == null) { return; }
    const counter = counter_opt.?;
    let inner = expression;
    while (true) {
        finder.places.expressions.put(inner, counter) catch unreachable;
        switch (hir.exprAt(inner).kind) {
            .As a => { inner = a.expr; },
            .Satisfies s => { inner = s.expr; },
            .Instantiation inst => { inner = inst.expr; },
            .AsConst e => { inner = e; },
            .NonNull e => { inner = e; },
            else => {
                return;
            },
        }
    }
}

fn finder_count_whole_expression(finder: *Finder, hir: auto, expression: ExprId) {
    if (expression != NONE_U32) {
        const node = hir.exprAt(expression);
        finder_count_expression(finder, hir, expression, node.pos, node.end);
    }
}

fn finder_count_part(finder: *Finder, hir: auto, whole: auto, part: ExprId) {
    if (part != NONE_U32) {
        const node = hir.exprAt(part);
        if (node.pos != whole.pos || node.end != whole.end) { finder_count_whole_expression(finder, hir, part); }
    }
}

fn finder_find_functions(finder: *Finder, hir: auto, bound: auto) {
    const has_legacy_decorators = hir.has_typescript_semantics() && hir.legacy_decorators;
    let ranges = std.array_list.Managed(RangeEntry).init(finder.allocator);
    defer ranges.deinit();

    for (member of hir.members) {
        if (member.kind == .Property && !member.is_static() && member.init != NONE_U32) {
            const initializer = member.init;
            const start = find_start_of_field(hir, member, initializer);
            ranges.append(RangeEntry{
                start: start,
                end: hir.exprAt(initializer).end,
                owner: RangeOwner{ InitExpr: initializer },
            }) catch unreachable;
        }
    }

    let fn_idx: usize = 0;
    while (fn_idx < hir.fns.len) : (fn_idx += 1) {
        const id: FnId = u32(fn_idx);
        const func = hir.fns[fn_idx];
        const is_counted = switch (func.kind) {
            .Decl, .Expr, .Arrow, .Method, .Getter, .Setter, .Constructor => func.has_body(),
            else => false,
        };
        let start = func.text_start;
        switch (bound.fns[fn_idx].owner) {
            .Member member_id => {
                const mem = hir.memberAt(member_id);
                if (!has_legacy_decorators
                    && class_mod.has_decorators(hir, mem.modifiers)
                    && !mem.is_private_key())
                {
                    start = func.start;
                }
            },
            else => {},
        }
        if (is_counted) {
            if (end := function_mod.end_of_function(hir, bound, id)) {
                if (start < end) {
                    ranges.append(RangeEntry{
                        start: start,
                        end: end,
                        owner: RangeOwner{ Fn: id },
                    }) catch unreachable;
                }
            }
        }
    }

    sort_ranges(ranges.items);
    let open = std.array_list.Managed(usize).init(finder.allocator);
    defer open.deinit();

    for (entry of ranges.items) {
        while (open.items.len > 0) {
            const outer = open.items[open.items.len - 1];
            if (finder.functions.items[outer].end <= entry.start) {
                open.items.len -= 1;
            } else {
                break;
            }
        }
        let parent: usize? = null;
        let parent_counter: u32 = FILE_BODY;
        if (open.items.len > 0) {
            const top = open.items[open.items.len - 1];
            parent = top;
            parent_counter = finder.functions.items[top].counter;
        }
        let counter: u32 = 0;
        switch (entry.owner) {
            .Fn func_id => {
                const end_of_head = hir.fnAt(func_id).anchor;
                counter = finder.add_function('f', entry.start, entry.end, parent_counter, end_of_head);
                finder.places.functions.put(func_id, counter) catch unreachable;
            },
            .InitExpr initializer => {
                finder_count_expression(finder, hir, initializer, entry.start, entry.end);
                const c_opt = finder.places.expressions.get(initializer);
                if (c_opt == null) { continue; }
                counter = c_opt.?;
            },
        }
        const next_idx = finder.functions.items.len;
        open.append(next_idx) catch unreachable;
        finder.functions.append(FunctionRange{
            start: entry.start,
            end: entry.end,
            counter: counter,
            parent: parent,
        }) catch unreachable;
    }
}

fn finder_find_suspensions(finder: *Finder, hir: auto) {
    for (expr of hir.exprs) {
        switch (expr.kind) {
            .Await, .Yield => { finder.suspensions.append(expr.pos) catch unreachable; },
            else => {},
        }
    }
    for (stmt of hir.stmts) {
        let suspends = false;
        switch (stmt.kind) {
            .ForOf fo => { suspends = fo.is_await; },
            .Var declarations => {
                let idx: usize = 0;
                while (idx < declarations.len) : (idx += 1) {
                    if (hir.varDeclAt(declarations.at(idx)).kind == .AwaitUsing) {
                        suspends = true;
                        break;
                    }
                }
            },
            else => {},
        }
        if (suspends) { finder.suspensions.append(stmt.start) catch unreachable; }
    }
    sort_u32_slice(finder.suspensions.items);
}

fn finder_suspends(finder: Finder, hir: auto, statement: StmtId): bool {
    const stmt = hir.stmtAt(statement);
    const items = finder.suspensions.items;
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] < stmt.start) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const func_counter = finder.function_at(stmt.start);
    let idx = lo;
    while (idx < items.len && items[idx] < stmt.loc.end) : (idx += 1) {
        if (finder.function_at(items[idx]) == func_counter) { return true; }
    }
    return false;
}

fn finder_can_be_left(finder: Finder, hir: auto, statement: StmtId): bool {
    return switch (hir.stmtAt(statement).kind) {
        .Block, .If, .For, .ForIn, .ForOf, .While, .DoWhile, .Switch, .Try, .Labeled, .With, .Return, .Throw, .Break, .Continue => true,
        else => finder_suspends(finder, hir, statement),
    };
}

fn finder_find_statements_behind_exits(finder: *Finder, hir: auto, statements: auto, end: u32) {
    let left_at: u32? = null;
    for (stmt_id of hir.ids(statements)) {
        switch (hir.stmtAt(stmt_id).kind) {
            .Fn => continue,
            else => {},
        }
        if (pos := left_at) {
            left_at = null;
            finder.count_statement(stmt_id, pos, end);
        }
        if (finder_can_be_left(finder.*, hir, stmt_id)) { left_at = hir.stmtAt(stmt_id).loc.end; }
    }
}

fn finder_find_statements(finder: *Finder, hir: auto, bound: auto) {
    let idx: usize = 0;
    while (idx < hir.stmts.len) : (idx += 1) {
        const stmt = hir.stmts[idx];
        switch (stmt.kind) {
            .If info => {
                const yes_node = hir.stmtAt(info.yes);
                finder.count_statement(info.yes, yes_node.start, yes_node.loc.end);
                if (info.no != NONE_U32) {
                    finder.count_statement(info.no, yes_node.loc.end, hir.stmtAt(info.no).loc.end);
                }
            },
            .For info => {
                const body_node = hir.stmtAt(info.body);
                finder.count_statement(info.body, body_node.start, body_node.loc.end);
            },
            .While info => {
                const body_node = hir.stmtAt(info.body);
                finder.count_statement(info.body, body_node.start, body_node.loc.end);
            },
            .DoWhile info => {
                const body_node = hir.stmtAt(info.body);
                finder.count_statement(info.body, body_node.start, body_node.loc.end);
            },
            .ForIn info => {
                const body_node = hir.stmtAt(info.body);
                finder.count_statement(info.body, body_node.start, body_node.loc.end);
                const left_node = hir.stmtAt(info.left);
                if (counter := finder.places.statements.get(info.body)) {
                    * = finder.add('s', left_node.start, left_node.loc.end, counter);
                }
            },
            .ForOf info => {
                const body_node = hir.stmtAt(info.body);
                finder.count_statement(info.body, body_node.start, body_node.loc.end);
                const left_node = hir.stmtAt(info.left);
                if (counter := finder.places.statements.get(info.body)) {
                    * = finder.add('s', left_node.start, left_node.loc.end, counter);
                }
            },
            .Try info => {
                let before = hir.stmtAt(info.block).loc.end;
                if (info.handler != NONE_U32) {
                    const h_end = hir.stmtAt(info.handler).loc.end;
                    finder.count_statement(info.handler, before, h_end);
                    before = h_end;
                }
                if (info.finalizer != NONE_U32) {
                    const f_end = hir.stmtAt(info.finalizer).loc.end;
                    finder.count_statement(info.finalizer, before, f_end);
                }
            },
            else => {},
        }
    }

    finder_find_statements_behind_exits(finder, hir, hir.body, hir.source_len);

    idx = 0;
    while (idx < hir.stmts.len) : (idx += 1) {
        const stmt = hir.stmts[idx];
        switch (stmt.kind) {
            .Block statements => { finder_find_statements_behind_exits(finder, hir, statements, stmt.loc.end); },
            else => {},
        }
    }

    idx = 0;
    while (idx < hir.fns.len) : (idx += 1) {
        const id: FnId = u32(idx);
        const func = hir.fns[idx];
        switch (func.body) {
            .Block statements => {
                if (end := function_mod.end_of_function(hir, bound, id)) {
                    finder_find_statements_behind_exits(finder, hir, statements, end);
                    if (func.is_generator() && !statements.is_empty()) {
                        const first_stmt = hir.id_at(statements, 0);
                        if (counter := finder.add_block(hir.stmtAt(first_stmt).start, end)) {
                            finder.places.generator_bodies.put(id, counter) catch unreachable;
                        }
                    }
                }
            },
            else => {},
        }
    }

    idx = 0;
    while (idx < hir.modules.len) : (idx += 1) {
        const mod_node = hir.modules[idx];
        if (mod_node.stmt != NONE_U32) {
            finder_find_statements_behind_exits(finder, hir, mod_node.body, hir.stmtAt(mod_node.stmt).loc.end);
        }
    }

    idx = 0;
    while (idx < hir.cases.len) : (idx += 1) {
        const case_node = hir.cases[idx];
        if (counter := finder.add_block(case_node.pos, case_node.end)) {
            finder.places.cases.put(u32(idx), counter) catch unreachable;
        }
        finder_find_statements_behind_exits(finder, hir, case_node.body, case_node.end);
    }
}

fn chain_link_of(hir: auto, expr: auto): ChainLink {
    return switch (expr.kind) {
        .Dot d => ChainLink{ base: d.obj, chain: d.chain_kind() },
        .Index i => ChainLink{ base: i.obj, chain: i.chain_kind() },
        .Call c => blk: {
            const call_node = hir.callAt(c);
            break :blk ChainLink{ base: call_node.callee, chain: call_node.chain_kind() };
        },
        else => ChainLink{ base: NONE_U32, chain: CHAIN_NONE },
    };
}

fn finder_find_rests_of_chains(finder: *Finder, hir: auto) {
    let next_links = std.AutoHashMap(ExprId, ExprId).init(finder.allocator);
    defer next_links.deinit();

    let idx: usize = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        const link = chain_link_of(hir, hir.exprs[idx]);
        if (link.chain == CHAIN_NONE) { continue; }
        let base = link.base;
        const cur_id: ExprId = u32(idx);
        next_links.put(base, cur_id) catch unreachable;
        while (true) {
            switch (hir.exprAt(base).kind) {
                .NonNull operand => {
                    base = operand;
                    next_links.put(base, cur_id) catch unreachable;
                },
                else => break,
            }
        }
    }

    idx = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        const link = chain_link_of(hir, hir.exprs[idx]);
        if (link.chain != CHAIN_START) { continue; }
        let last: ExprId = u32(idx);
        while (next := next_links.get(last)) {
            last = next;
        }
        if (counter := finder.add_block(hir.exprAt(link.base).end, hir.exprAt(last).end)) {
            finder.places.rests_of_chains.put(link.base, counter) catch unreachable;
        }
    }
}

fn finder_find_printed_functions(finder: *Finder, hir: auto) {
    let printed = std.array_list.Managed(PrintedSpan).init(finder.allocator);
    defer printed.deinit();

    for (en of hir.enums) {
        if (en.stmt != NONE_U32 && !en.is_ambient()) {
            printed.append(PrintedSpan{ stmt: en.stmt, name_pos: en.name_pos }) catch unreachable;
        }
    }
    for (ns of hir.modules) {
        const is_erased = ns.is_erased || !ns.has_body || ns.is_ambient();
        if (ns.stmt != NONE_U32 && !is_erased) {
            printed.append(PrintedSpan{ stmt: ns.stmt, name_pos: ns.name_pos }) catch unreachable;
        }
    }
    for (item of printed.items) {
        const stmt_node = hir.stmtAt(item.stmt);
        const around = finder.function_at(stmt_node.start);
        * = finder.add_function('e', stmt_node.start, stmt_node.loc.end, around, item.name_pos);
    }

    for (ns of hir.modules) {
        for (stmt_id of hir.ids(ns.body)) {
            switch (hir.stmtAt(stmt_id).kind) {
                .Fn func_id => {
                    const func = hir.fnAt(func_id);
                    if (func.is_export() && func.has_body()) {
                        const outside = hir.stmtAt(stmt_id).loc.pos;
                        * = finder.add('o', func.text_start, func.anchor, outside);
                    }
                },
                else => {},
            }
        }
    }

    for (member of hir.members) {
        if (member.kind != .Constructor || member.func == NONE_U32) { continue; }
        const params = hir.fnAt(member.func).params;
        let p_idx: usize = 0;
        while (p_idx < params.len) : (p_idx += 1) {
            const param = hir.paramAt(params.at(p_idx));
            if (param.is_parameter_property() && param.loc.end != 0) {
                * = finder.add('o', param.pos, param.loc.end, member.loc.pos);
            }
        }
    }
}

fn finder_find_text_printed_behind_classes(finder: *Finder, hir: auto) {
    if (hir.decorators.len == 0) { return; }
    for (member of hir.members) {
        const outside = member.loc.pos;
        const has_func = member.func != NONE_U32;
        let is_decorated = class_mod.has_decorators(hir, member.modifiers);
        if (has_func) {
            const params = hir.fnAt(member.func).params;
            let p_idx: usize = 0;
            while (p_idx < params.len) : (p_idx += 1) {
                const param_id = params.at(p_idx);
                for (decor of class_mod.decorators_of(hir, hir.param_modifiers(param_id))) {
                    is_decorated = true;
                    const d_node = hir.exprAt(decor);
                    * = finder.add('o', d_node.pos, d_node.end, outside);
                }
            }
        }
        if (!is_decorated || member.kind == .Constructor) { continue; }
        let start = member.name_pos;
        let end = member.name_pos + 1;
        if (has_func) {
            const func = hir.fnAt(member.func);
            start = func.text_start;
            end = func.anchor;
        }
        * = finder.add('o', start, end, outside);
    }
}

fn finder_find_reads_of_constants(finder: *Finder, hir: auto, bound: auto, compiled: auto) {
    const decisions = compiled.analysis.decisions;
    let idx: usize = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        const read_id: ExprId = u32(idx);
        let value = read_id;
        while (true) {
            let next_val = value;
            switch (hir.exprAt(value).kind) {
                .Ident => {
                    if (decisions.is_constant_under_minify_syntax(hir, value)) {
                        switch (bound.binding(value)) {
                            .Symbol sym => {
                                switch (bound.binding_initializer(hir, sym)) {
                                    .Expression initializer => { next_val = initializer; },
                                    else => {},
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
            if (next_val == value) { break; }
            value = next_val;
        }
        if (value != read_id) {
            const val_node = hir.exprAt(value);
            const read_node = hir.exprAt(read_id);
            * = finder.add('r', val_node.pos, val_node.end, read_node.pos);
        }
    }
}

fn finder_find_what_classes_print(
    finder: *Finder,
    hir: auto,
    bound: auto,
    compiled: auto,
    fields_under_signed_members: []const MemberId,
) {
    const has_legacy_decorators = hir.has_typescript_semantics() && hir.legacy_decorators;
    let idx: usize = 0;
    while (idx < hir.classes.len) : (idx += 1) {
        const class_id: ClassId = u32(idx);
        const node = hir.classes[idx];
        if (node.is_ambient()) { continue; }
        let start = node.text_start;
        if (kw_pos := hir.first_keyword_modifier_pos(node.modifiers)) { start = kw_pos; }
        const words = WordRange{ start: start, end: @max(node.name_pos, start + 1) };
        const printed = class_mod.find_what_is_printed_for_each_object(
            hir,
            bound,
            compiled,
            fields_under_signed_members,
            class_id,
        );
        finder_find_made_accessors(finder, hir, class_id, words, has_legacy_decorators);
        if (!has_legacy_decorators) { finder_find_keys_that_hold_decorators(finder, hir, class_id, words, printed); }
        finder_find_made_constructor(finder, hir, class_id, words, printed);
    }
}

fn finder_find_made_constructor(finder: *Finder, hir: auto, class_id: ClassId, words: WordRange, printed: auto) {
    const class_node = hir.classAt(class_id);
    if (class_node.members.len == 0 || !printed.stands_at_statement) { return; }
    const first_member = class_node.members.at(0);
    const first_pos = hir.memberAt(first_member).loc.pos;
    const brace = if (first_pos > 0) first_pos - 1 else 0;

    let counter: u32 = 0;
    let position: u32 = brace;
    let is_written = false;
    switch (printed.constructor) {
        .Written written => {
            is_written = true;
            const c_opt = finder.places.functions.get(written);
            if (c_opt == null) { return; }
            counter = c_opt.?;
            position = hir.fnAt(written).text_start;
        },
        .Made => {
            const around = finder.function_at(class_node.start);
            counter = finder.add_function('f', brace, brace + 1, around, brace);
            position = brace;
        },
        .None => {
            counter = finder.add('b', brace, brace + 1, null);
            position = brace;
        },
    }
    if (!is_written) { finder.places.made_constructors.put(class_id, counter) catch unreachable; }
    * = finder.add('o', words.start, words.end, position);
    for (field of printed.fields_given_a_value) {
        const name = hir.memberAt(field).name_pos;
        * = finder.add('s', name, name + 1, counter);
    }
}

fn finder_find_made_accessors(finder: *Finder, hir: auto, class_id: ClassId, words: WordRange, is_legacy: bool) {
    const around = finder.function_at(hir.classAt(class_id).start);
    for (member_id of class_mod.runtime_members(hir, class_id)) {
        const node = hir.memberAt(member_id);
        if (!class_mod.is_printed_as_getter_and_setter(hir, member_id)) { continue; }
        const name = node.name_pos;
        if (!is_legacy && class_mod.has_decorators(hir, node.modifiers)) {
            const getter = finder.add_function('f', node.start, name + 1, around, name);
            finder.getters_that_only_hold_keys.put(member_id, getter) catch unreachable;
            continue;
        }
        const keyword_opt = hir.first_accessor_keyword_pos(node.modifiers);
        if (keyword_opt == null) { continue; }
        const keyword = keyword_opt.?;
        const getter = finder.add_function('f', name, name + 1, around, name);
        const inside_keyword = keyword + 1;
        const setter = finder.add_function('f', inside_keyword, inside_keyword + 1, around, inside_keyword);
        * = finder.add('o', name, name + 1, inside_keyword);
        * = finder.add('o', words.start, words.end, inside_keyword);
        finder.places.made_getters.put(member_id, getter) catch unreachable;
        finder.places.made_setters.put(member_id, setter) catch unreachable;
    }
}

fn finder_find_keys_that_hold_decorators(
    finder: *Finder,
    hir: auto,
    class_id: ClassId,
    words: WordRange,
    printed: auto,
) {
    for (key of class_mod.find_keys_that_hold_decorators(hir, class_id, printed)) {
        const member_id = key.member;
        const member_node = hir.memberAt(member_id);
        let counter_opt: u32? = null;
        let position: u32 = member_node.name_pos;
        if (member_node.func != NONE_U32) {
            counter_opt = finder.places.functions.get(member_node.func);
            position = hir.fnAt(member_node.func).text_start;
        } else if (class_mod.is_printed_as_getter_and_setter(hir, member_id)) {
            counter_opt = finder.places.made_getters.get(member_id)
                ?? finder.getters_that_only_hold_keys.get(member_id);
            position = member_node.name_pos;
        } else {
            let first_decor_pos: u32? = null;
            for (it of key.members_without_a_key) {
                for (decor of class_mod.decorators_of(hir, hir.memberAt(it).modifiers)) {
                    first_decor_pos = hir.exprAt(decor).pos;
                    break;
                }
                if (first_decor_pos != null) { break; }
            }
            if (pos := first_decor_pos) {
                const name = member_node.name_pos;
                * = finder.add('o', name, name + 1, pos);
            }
            continue;
        }
        if (counter := counter_opt) {
            for (it of key.members_without_a_key) {
                for (decor of class_mod.decorators_of(hir, hir.memberAt(it).modifiers)) {
                    const d_node = hir.exprAt(decor);
                    * = finder.add('s', d_node.pos, d_node.end, counter);
                }
            }
            if (key.shows_place_of_class()) { * = finder.add('o', words.start, words.end, position); }
        }
    }
}

fn finder_find_expressions(finder: *Finder, hir: auto) {
    for (whole of hir.exprs) {
        switch (whole.kind) {
            .Binary b => {
                if (b.op == .And || b.op == .Or || b.op == .Nullish) {
                    finder_count_expression(
                        finder,
                        hir,
                        b.right,
                        hir.exprAt(b.left).end,
                        hir.exprAt(b.right).end,
                    );
                }
            },
            .Assign a => {
                if (op := a.op) {
                    if (op == .And || op == .Or || op == .Nullish) { finder_count_part(finder, hir, whole, a.value); }
                }
            },
            .Cond c => {
                const branches = hir.branches(c.branches);
                finder_count_part(finder, hir, whole, branches.yes);
                finder_count_expression(
                    finder,
                    hir,
                    branches.no,
                    hir.exprAt(branches.yes).end,
                    hir.exprAt(branches.no).end,
                );
            },
            else => {},
        }
    }

    for (stmt of hir.stmts) {
        switch (stmt.kind) {
            .For info => {
                finder_count_whole_expression(finder, hir, info.test_expr);
                finder_count_whole_expression(finder, hir, info.update);
            },
            .While info => { finder_count_whole_expression(finder, hir, info.test_expr); },
            .DoWhile info => {
                finder_count_expression(
                    finder,
                    hir,
                    info.test_expr,
                    hir.stmtAt(info.body).loc.end,
                    stmt.loc.end,
                );
            },
            else => {},
        }
    }

    for (param of hir.params) {
        finder_count_whole_expression(finder, hir, param.default);
    }
    for (pat_prop of hir.pat_props) {
        finder_count_whole_expression(finder, hir, pat_prop.default);
    }
    for (pat_elem of hir.pat_elems) {
        finder_count_whole_expression(finder, hir, pat_elem.default);
    }
    for (member of hir.members) {
        if (member.kind == .Property && member.init != NONE_U32) {
            const start = find_start_of_field(hir, member, member.init);
            finder_count_expression(finder, hir, member.init, start, hir.exprAt(member.init).end);
        }
    }
}

pub fn counts_executions(file: auto): bool {
    return file.counted_places != null;
}

fn emit_count(lowering: auto, counter: u32) {
    if (lowering.file.counted_places == null) { return; }
    const places = *lowering.file.counted_places.?;
    let desc: StringId = undefined;
    if (existing := places.interned_description) {
        desc = existing;
    } else {
        desc = lowering.file.fragment.strings.intern(places.description.items);
        places.interned_description = desc;
    }
    const mod_id = lowering.file.module_id();
    lowering.builder.count_execution(mod_id, desc, counter);
}

pub fn count_file_body(lowering: auto) {
    emit_count(lowering, FILE_BODY);
}

pub fn count_function(lowering: auto, function_id: FnId) {
    if (places := lowering.file.counted_places) {
        if (counter := places.functions.get(function_id)) { emit_count(lowering, counter); }
    }
}

pub fn count_made_constructor(lowering: auto, class_id: ClassId) {
    if (places := lowering.file.counted_places) {
        if (counter := places.made_constructors.get(class_id)) { emit_count(lowering, counter); }
    }
}

pub fn count_accessor_function(lowering: auto, member: MemberId, kind: MethodKind) {
    if (places := lowering.file.counted_places) {
        let counter_opt: u32? = null;
        if (kind == MethodKind.Getter) {
            counter_opt = places.made_getters.get(member);
        } else if (kind == MethodKind.Setter) {
            counter_opt = places.made_setters.get(member);
        }
        if (counter := counter_opt) { emit_count(lowering, counter); }
    }
}

pub fn count_generator_body(lowering: auto, function_id: FnId) {
    if (places := lowering.file.counted_places) {
        if (counter := places.generator_bodies.get(function_id)) { emit_count(lowering, counter); }
    }
}

pub fn count_statement(lowering: auto, statement: StmtId) {
    if (places := lowering.file.counted_places) {
        if (counter := places.statements.get(statement)) { emit_count(lowering, counter); }
    }
}

pub fn count_rest_of_chain(lowering: auto, base: ExprId) {
    if (places := lowering.file.counted_places) {
        if (counter := places.rests_of_chains.get(base)) { emit_count(lowering, counter); }
    }
}

pub fn count_case(lowering: auto, case_id: CaseId) {
    if (places := lowering.file.counted_places) {
        if (counter := places.cases.get(case_id)) { emit_count(lowering, counter); }
    }
}

pub fn enter_counted_expression(lowering: auto, expression: ExprId): u32? {
    const outer = lowering.counted_expression;
    if (places := lowering.file.counted_places) {
        if (counter := places.expressions.get(expression)) {
            if (outer == null || outer.? != counter) {
                lowering.counted_expression = counter;
                emit_count(lowering, counter);
            }
        }
    }
    return outer;
}

pub fn leave_counted_expression(lowering: auto, outer: u32?) {
    lowering.counted_expression = outer;
}
