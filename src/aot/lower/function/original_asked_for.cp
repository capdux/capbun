// Source: bun-v1.5.0 src/aot/lower/function/original_asked_for.rs | Eco: decouple
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";

pub const SourceRange = ir_generated.SourceRange;
pub const StringId = ir_ids.StringId;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const ClassId = u32;

pub struct SpanRange { start: u32, end: u32, }

pub union(enum) FoldedConstant {
    Undefined,
    Null,
    Boolean: bool,
    Number: f64,
    String: Atom,
    BigInt: Atom,
}

pub struct ValuesThatConstsWereFollowedTo {
    number_of_consts: usize,
    values: std.AutoHashMap(ExprId, FoldedConstant?),
    static fn init(allocator: std.mem.Allocator): ValuesThatConstsWereFollowedTo {
        return ValuesThatConstsWereFollowedTo{
            number_of_consts: 0,
            values: std.AutoHashMap(ExprId, FoldedConstant?).init(allocator),
        };
    }
    ~init() {
        _.values.deinit();
    }
}

pub struct StatementsThatNest {
    ranges: std.array_list.Managed(SpanRange),
    parents: std.array_list.Managed(u32?),
    static fn init(allocator: std.mem.Allocator, initial_ranges: []const SpanRange): StatementsThatNest! {
        let ranges = std.array_list.Managed(SpanRange).init(allocator);
        errdefer ranges.deinit();
        ranges.appendSlice(initial_ranges)?;
        sort_nested_ranges(ranges.items);
        let parents = std.array_list.Managed(u32?).init(allocator);
        errdefer parents.deinit();
        parents.ensureTotalCapacity(ranges.items.len)?;
        let open = std.array_list.Managed(u32).init(allocator);
        defer open.deinit();
        let idx: usize = 0;
        while (idx < ranges.items.len) : (idx += 1) {
            const range = ranges.items[idx];
            while (open.items.len > 0) {
                const top = open.items[open.items.len - 1];
                if (ranges.items[top].end <= range.start) { * = open.pop(); } else { break; }
            }
            const parent_idx: u32? = if (open.items.len > 0)
                open.items[open.items.len - 1]
            else
                null;
            parents.append(parent_idx)?;
            open.append(@intCast(idx))?;
        }
        return StatementsThatNest{ ranges: ranges, parents: parents };
    }
    ~init() {
        _.ranges.deinit();
        _.parents.deinit();
    }
    fn find_smallest_around(place: u32): SpanRange? {
        const behind = partition_point_start_le(_.ranges.items, place);
        if (behind == 0) return null;
        let at: u32? = @intCast(behind - 1);
        while (index := at) {
            const range = _.ranges.items[index];
            if (place < range.end) return range;
            at = _.parents.items[index];
        }
        return null;
    }
}

fn nested_range_less(a: SpanRange, b: SpanRange): bool {
    if (a.start != b.start) return a.start < b.start;
    return a.end > b.end;
}

fn sort_nested_ranges(items: []SpanRange) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && nested_range_less(cur, items[j - 1])) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn sort_ranges_asc(items: []SpanRange) {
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

fn partition_point_start_le(ranges: []const SpanRange, place: u32): usize {
    let low: usize = 0;
    let high: usize = ranges.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (ranges[mid].start <= place) { low = mid + 1; } else { high = mid; }
    }
    return low;
}

fn find_whether_true(decided: auto): bool? {
    switch (decided) {
        .Boolean value => return value,
        .Undefined, .Null => return false,
        .Number value => return value != 0.0 && !std.math.isNan(value),
        .String, .BigInt => return null,
    }
}

pub fn merge_ranges(allocator: std.mem.Allocator, list_a: []const SpanRange, list_b: []const SpanRange): std.array_list.Managed(SpanRange)! {
    let sorted = std.array_list.Managed(SpanRange).init(allocator);
    defer sorted.deinit();
    for (r of list_a) if (r.start < r.end) sorted.append(r)?;
    for (r of list_b) if (r.start < r.end) sorted.append(r)?;
    sort_ranges_asc(sorted.items);
    let merged = std.array_list.Managed(SpanRange).init(allocator);
    errdefer merged.deinit();
    merged.ensureTotalCapacity(sorted.items.len)?;
    for (range of sorted.items) {
        if (merged.items.len > 0) {
            const last_idx = merged.items.len - 1;
            if (range.start <= merged.items[last_idx].end) {
                if (range.end > merged.items[last_idx].end) merged.items[last_idx].end = range.end;
                continue;
            }
        }
        merged.append(range)?;
    }
    return merged;
}

fn stands_outside(written: []const u8, start: u32, sought: []const u8, merged_ranges: []const SpanRange, types: auto): bool {
    let offset: usize = 0;
    while (offset < written.len) {
        const found = std.mem.indexOf(u8, written[offset..], sought) ?? return false;
        const place: u32 = start + @as(u32, @intCast(offset + found));
        const behind = partition_point_start_le(merged_ranges, place);
        const is_inside = behind > 0 && place < merged_ranges[behind - 1].end;
        if (!is_inside && !types.removes(place)) return true;
        offset += found + 1;
    }
    return false;
}

pub struct ConstOfPrefix { value: ExprId, is_dropped: bool, prefix: u32, }

pub struct Prefix { last_search_that_noted_it: u32, number_of_consts: usize, }

pub struct ConstsOfPrefixes {
    consts: std.AutoHashMap(PatId, ConstOfPrefix),
    prefixes_of_lists: std.AutoHashMap(u64, u32),
    prefixes: std.array_list.Managed(Prefix),
    search: u32,
    number_in_sight: usize,
    static fn init(allocator: std.mem.Allocator): ConstsOfPrefixes {
        return ConstsOfPrefixes{
            consts: std.AutoHashMap(PatId, ConstOfPrefix).init(allocator),
            prefixes_of_lists: std.AutoHashMap(u64, u32).init(allocator),
            prefixes: std.array_list.Managed(Prefix).init(allocator),
            search: 0,
            number_in_sight: 0,
        };
    }
    ~init() {
        _.consts.deinit();
        _.prefixes_of_lists.deinit();
        _.prefixes.deinit();
    }
    fn find(name: PatId): ConstOfPrefix? {
        const found = _.consts.get(name) ?? return null;
        const prefix = _.prefixes.items[found.prefix];
        if (prefix.last_search_that_noted_it == _.search) return found;
        return null;
    }
}

pub struct OriginalsAskedFor {
    may_be_own: bool,
    names: std.array_list.Managed(StringId),
    static fn init(allocator: std.mem.Allocator): OriginalsAskedFor {
        return OriginalsAskedFor{ may_be_own: false, names: std.array_list.Managed(StringId).init(allocator) };
    }
    static fn initOwn(allocator: std.mem.Allocator): OriginalsAskedFor {
        return OriginalsAskedFor{ may_be_own: true, names: std.array_list.Managed(StringId).init(allocator) };
    }
    ~init() { _.names.deinit(); }
    fn setOwn(*_) { _.names.clearRetainingCapacity(); _.may_be_own = true; }
}

pub fn is_dropped_whole(allocator: std.mem.Allocator, file: auto, dead: StmtId): bool! {
    const hir = file.hir;
    let stack = std.array_list.Managed(StmtId).init(allocator);
    defer stack.deinit();
    stack.append(dead)?;
    while (stack.items.len > 0) {
        const statement = stack.pop().?;
        if (statement == hir.STMT_NONE) continue;
        switch (hir.stmtAt(statement).kind) {
            .Empty,
            .Expr,
            .Throw,
            .Return,
            .Break,
            .Continue,
            .Class,
            .Debugger,
            .Interface,
            .TypeAlias => {}
            .Fn => { if (statement == dead) return false; }
            .Var declarations => {
                let idx: u32 = 0;
                while (idx < declarations.len) : (idx += 1) {
                    if (hir.varDeclAt(declarations.at(idx)).kind == .Var) return false;
                }
            }
            .Block statements => { for (s of hir.ids(statements)) stack.append(s)?; }
            .Try t => {
                stack.append(t.block)?;
                stack.append(t.handler)?;
                stack.append(t.finalizer)?;
            }
            .If info => { stack.append(info.yes)?; stack.append(info.no)?; }
            .While info => stack.append(info.body)?,
            .DoWhile info => stack.append(info.body)?,
            .Labeled info => stack.append(info.body)?,
            .For info => { stack.append(info.init)?; stack.append(info.body)?; }
            .ForIn info => { stack.append(info.left)?; stack.append(info.body)?; }
            .ForOf info => { stack.append(info.left)?; stack.append(info.body)?; }
            else => return false,
        }
    }
    const loc = hir.stmtAt(dead).loc;
    const first = partition_point_comment_pos_lt(hir.comments, loc.pos);
    let idx = first;
    while (idx < hir.comments.len && hir.comments[idx].pos < loc.end) : (idx += 1) {
        if (has_mark(hir, hir.comments[idx].pos)) return false;
    }
    return true;
}

fn has_mark(hir: auto, comment: u32): bool {
    const idx: usize = @as(usize, comment) + 2;
    return idx < hir.text.len && hir.text[idx] == '!';
}

fn partition_point_comment_pos_lt(comments: auto, pos: u32): usize {
    let low: usize = 0;
    let high: usize = comments.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (comments[mid].pos < pos) { low = mid + 1; } else { high = mid; }
    }
    return low;
}

fn partition_point_comment_pos_le(comments: auto, pos: u32): usize {
    let low: usize = 0;
    let high: usize = comments.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (comments[mid].pos <= pos) { low = mid + 1; } else { high = mid; }
    }
    return low;
}

fn partition_point_comment_end_le(comments: auto, pos: u32): usize {
    let low: usize = 0;
    let high: usize = comments.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (comments[mid].end <= pos) { low = mid + 1; } else { high = mid; }
    }
    return low;
}

fn find_constant_of(file: auto, expr: ExprId): FoldedConstant? {
    switch (file.decisions().constant(file.hir, expr)) {
        .Constant known => return known,
        .ConstantOutsideDeadZone known => return known,
        .Unknown => return null,
    }
}

fn find_truth_of(file: auto, expr: ExprId): bool? {
    const c = find_constant_of(file, expr) ?? return null;
    switch (c) {
        .String text => return file.queries.atom_bytes(text).len > 0,
        else => return find_whether_true(c),
    }
}

pub fn is_sum_behind_what_is_decided(file: auto, value: ExprId): bool {
    const hir = file.hir;
    let left_over = hir.skip_type_assertions(value);
    while (true) {
        let next: ExprId = 0;
        switch (hir.exprAt(left_over).kind) {
            .Binary bin => {
                if (bin.op == .Add) return true;
                if (bin.op == .And || bin.op == .Or) {
                    const truth = find_truth_of(file, bin.left) ?? return true;
                    if ((truth && bin.op == .Or) || (!truth && bin.op == .And)) { next = bin.left; } else { next = bin.right; }
                } else if (bin.op == .Nullish) {
                    const c = find_constant_of(file, bin.left) ?? return true;
                    switch (c) {
                        .Undefined, .Null => next = bin.right,
                        else => next = bin.left,
                    }
                } else { return false; }
            }
            .Cond cond => {
                const branches = hir.branches(cond.branches);
                const truth = find_truth_of(file, cond.test_expr) ?? return true;
                next = if (truth) branches.yes else branches.no;
            }
            else => return false,
        }
        left_over = hir.skip_type_assertions(next);
    }
}

pub fn note_consts_in_front_of_all_else(file: auto, list: auto, is_block: bool, consts: *ConstsOfPrefixes)! {
    const list_key: u64 = list.toKey();
    if (read := consts.prefixes_of_lists.get(list_key)) {
        if (consts.prefixes.items[read].last_search_that_noted_it != consts.search) {
            consts.prefixes.items[read].last_search_that_noted_it = consts.search;
            consts.number_in_sight += consts.prefixes.items[read].number_of_consts;
        }
        return;
    }
    const prefix: u32 = @intCast(consts.prefixes.items.len);
    const number_known = consts.consts.count();
    const hir = file.hir;
    let has_plain_fn = false;
    if (is_block) {
        for (stmt of hir.ids(list)) {
            switch (hir.stmtAt(stmt).kind) {
                .Fn func_id => {
                    const fn_info = hir.fnAt(func_id);
                    const is_block_body = switch (fn_info.body) {
                        .Block => true,
                        else => false,
                    };
                    if (is_block_body
                        && !fn_info.flags.contains(.ASYNC)
                        && !fn_info.flags.contains(.GENERATOR)
                        && !fn_info.flags.contains(.AMBIENT))
                    {
                        has_plain_fn = true;
                        break;
                    }
                }
                else => {}
            }
        }
    }
    let are_declarations_dropped = !is_block || !has_plain_fn;
    for (statement of hir.ids(list)) {
        switch (hir.stmtAt(statement).kind) {
            .Var declarations => {
                let all_const = true;
                let idx: u32 = 0;
                while (idx < declarations.len) : (idx += 1) {
                    if (hir.varDeclAt(declarations.at(idx)).kind != .Const) { all_const = false; break; }
                }
                if (!all_const) break;
                idx = 0;
                while (idx < declarations.len) : (idx += 1) {
                    const decl = hir.varDeclAt(declarations.at(idx));
                    if (decl.init == hir.EXPR_NONE) continue;
                    let is_sum_text = false;
                    if (folded := find_constant_of(file, decl.init)) {
                        switch (folded) {
                            .String => is_sum_text = is_sum_behind_what_is_decided(file, decl.init),
                            else => {}
                        }
                    }
                    if (is_sum_text) continue;
                    consts.consts.put(decl.pat, ConstOfPrefix{
                        value: decl.init,
                        is_dropped: are_declarations_dropped,
                        prefix: prefix,
                    })?;
                }
            }
            .Directive, .Empty, .Debugger, .Interface, .TypeAlias => continue,
            .Enum enum_id => { if (!hir.enumAt(enum_id).flags.contains(.AMBIENT)) are_declarations_dropped = false; continue; }
            else => break,
        }
    }
    const number_of_consts = consts.consts.count() - number_known;
    consts.prefixes_of_lists.put(list_key, prefix)?;
    consts.prefixes.append(Prefix{ last_search_that_noted_it: consts.search, number_of_consts: number_of_consts })?;
    consts.number_in_sight += number_of_consts;
}

pub fn begin_search_among_consts(file: auto, function: FnId, consts: *ConstsOfPrefixes)! {
    const hir = file.hir;
    const bound = file.bound;
    consts.search += 1;
    consts.number_in_sight = 0;
    let around = function;
    while (around != hir.FN_NONE) {
        switch (hir.fnAt(around).body) {
            .Block list => note_consts_in_front_of_all_else(file, list, false, consts)?,
            else => {}
        }
        around = bound.fns[around].enclosing;
    }
    note_consts_in_front_of_all_else(file, hir.body, false, consts)?;
}

pub fn may_word_come_from_outside_function(file: auto, import_sites_mod: auto): bool {
    if (known := file.names_word_that_mock_looks_for) return known;
    const queries = file.queries;
    const names = import_sites_mod.names_word_that_mock_looks_for(file.hir.text)
        || file.decisions().folds_text_that(queries, import_sites_mod);
    file.names_word_that_mock_looks_for = names;
    return names;
}

pub fn find_value_that_printer_prints(
    allocator: std.mem.Allocator,
    file: auto,
    written: ExprId,
    consts: *const ConstsOfPrefixes,
    known_hot: Atom,
): FoldedConstant? {
    const hir = file.hir;
    const decisions = file.decisions();
    const folded = decisions.constant(hir, written);
    if (folded != .Unknown && !decisions.is_constant_under_minify_syntax(hir, written)) return null;
    switch (folded) {
        .Constant printed => return printed,
        .ConstantOutsideDeadZone printed => {
            let stack = std.array_list.Managed(hir.TreeNode).init(allocator);
            defer stack.deinit();
            stack.append(.{ .Expr = written }) catch return null;
            while (stack.items.len > 0) {
                const node = stack.pop().?;
                switch (node) {
                    .Expr part => {
                        if (hir.exprAt(part).kind == .Ident) {
                            const symbol = file.symbol_named_by(part) ?? return null;
                            for (decl of file.bound.symbol(symbol).decls) {
                                switch (decl) {
                                    .Var name => {
                                        const found = consts.find(name) ?? return null;
                                        if (hir.exprAt(found.value).end > hir.exprAt(part).pos) return null;
                                    }
                                    else => return null,
                                }
                            }
                        }
                    }
                    else => {}
                }
                hir.push_children(node, &stack) catch return null;
            }
            return printed;
        }
        .Unknown => {
            switch (hir.exprAt(written).kind) {
                .Dot, .Index => return file.find_read_of_enum_member_of_this_file(written),
                else => {
                    if (file.values_that_consts_were_followed_to.number_of_consts != consts.number_in_sight) {
                        file.values_that_consts_were_followed_to.number_of_consts = consts.number_in_sight;
                        file.values_that_consts_were_followed_to.values.clearRetainingCapacity();
                    }
                    if (known := file.values_that_consts_were_followed_to.values.get(written)) return known;
                    const left_over = find_what_is_left_over(allocator, file, written, consts, known_hot);
                    const found = if (lo := left_over)
                        find_value_that_printer_prints(allocator, file, lo, consts, known_hot)
                    else
                        null;
                    file.values_that_consts_were_followed_to.values.put(written, found) catch {};
                    return found;
                }
            }
        }
    }
}

fn find_what_is_left_over(allocator: std.mem.Allocator, file: auto, written: ExprId, consts: *const ConstsOfPrefixes, known_hot: Atom): ExprId? {
    const hir = file.hir;
    switch (hir.exprAt(written).kind) {
        .Ident => {
            const symbol = file.symbol_named_by(written) ?? return null;
            const decls = file.bound.symbol(symbol).decls;
            if (decls.len != 1) return null;
            const read = switch (decls[0]) {
                .Var pat => pat,
                else => return null,
            };
            const found = consts.find(read) ?? return null;
            if (hir.exprAt(found.value).end <= hir.exprAt(written).pos) return hir.skip_type_assertions(found.value);
            return null;
        }
        .Cond cond => {
            const branches = hir.branches(cond.branches);
            const is_true = find_side_that_printer_keeps(allocator, file, cond.test_expr, consts, known_hot) ?? return null;
            return hir.skip_type_assertions(if (is_true) branches.yes else branches.no);
        }
        else => return null,
    }
}

fn find_member_that_printer_names(allocator: std.mem.Allocator, file: auto, printed: ExprId, consts: *const ConstsOfPrefixes, known_hot: Atom): Atom? {
    let left_over = printed;
    while (true) {
        switch (file.hir.exprAt(left_over).kind) {
            .Dot d => { if (file.find_read_of_enum_member_of_this_file(left_over) != null) return d.name; return null; }
            else => {}
        }
        left_over = find_what_is_left_over(allocator, file, left_over, consts, known_hot) ?? return null;
    }
}

fn find_side_that_printer_keeps(allocator: std.mem.Allocator, file: auto, test_expr: ExprId, consts: *const ConstsOfPrefixes, known_hot: Atom): bool? {
    const hir = file.hir;
    const skipped = hir.skip_type_assertions(test_expr);
    switch (hir.exprAt(skipped).kind) {
        .Dot d => {
            if (d.name == known_hot && d.chain == .No) if (hir.exprAt(hir.skip_type_assertions(d.obj)).kind == .ImportMeta) return false;
        }
        else => {}
    }
    const decided = find_value_that_printer_prints(allocator, file, test_expr, consts, known_hot) ?? return null;
    return find_whether_true(decided);
}

fn find_name_that_search_reads(allocator: std.mem.Allocator, file: auto, argument: ExprId, consts: *const ConstsOfPrefixes, known_hot: Atom): Atom? {
    const hir = file.hir;
    let first = hir.skip_type_assertions(argument);
    while (true) {
        if (printed := find_value_that_printer_prints(allocator, file, first, consts, known_hot)) {
            switch (printed) {
                .String name => return name,
                else => return null,
            }
        }
        switch (hir.exprAt(first).kind) {
            .Binary bin => { if (bin.op != .Add) return null; first = bin.left; }
            else => return null,
        }
    }
}

fn note_statements_behind_a_jump(hir: auto, list: auto, in_dead_flow: *std.AutoHashMap(StmtId, void))! {
    let is_behind = false;
    for (statement of hir.ids(list)) {
        if (is_behind) in_dead_flow.put(statement, undefined)?;
        switch (hir.stmtAt(statement).kind) {
            .Return, .Throw, .Break, .Continue => is_behind = true,
            else => {}
        }
    }
}

fn smallest_around(ranges: []const SpanRange, place: u32): SpanRange? {
    let best: SpanRange? = null;
    let best_len: u32 = std.math.maxInt(u32);
    for (r of ranges) {
        if (r.start <= place && place < r.end) {
            const len = r.end - r.start;
            if (best == null || len < best_len) { best = r; best_len = len; }
        }
    }
    return best;
}

pub fn find_originals_asked_for(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    text: SourceRange,
    import_sites_mod: auto,
    known_hot: Atom,
    known_eval: Atom,
): OriginalsAskedFor! {
    if (!file.inputs.modules.is_any_module_named_by_mock()) return OriginalsAskedFor.init(allocator);
    return search_text_for_originals_asked_for(
        allocator,
        file,
        function,
        text,
        &file.consts_of_prefixes,
        import_sites_mod,
        known_hot,
        known_eval,
    );
}

fn search_text_for_originals_asked_for(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    text: SourceRange,
    consts: *ConstsOfPrefixes,
    import_sites_mod: auto,
    known_hot: Atom,
    known_eval: Atom,
): OriginalsAskedFor! {
    let asked = OriginalsAskedFor.init(allocator);
    errdefer asked.~init();
    file.values_that_consts_were_followed_to.values.clearRetainingCapacity();
    const hir = file.hir;
    const t_start: usize = @intCast(text.start);
    const t_end: usize = @intCast(text.end);
    if (t_start > t_end || t_end > hir.text.len) { asked.may_be_own = true; return asked; }
    const written = hir.text[t_start..t_end];
    if (!may_word_come_from_outside_function(file, import_sites_mod)
        && !import_sites_mod.may_spell_word_that_mock_looks_for(written))
    {
        return asked;
    }
    let not_printed = std.array_list.Managed(SpanRange).init(allocator);
    defer not_printed.deinit();
    let lists_of_statements = std.array_list.Managed(SpanRange).init(allocator);
    defer lists_of_statements.deinit();
    let statements = std.array_list.Managed(SpanRange).init(allocator);
    defer statements.deinit();
    let imports = std.array_list.Managed(u32).init(allocator);
    defer imports.deinit();
    let dropped = std.AutoHashMap(StmtId, void).init(allocator);
    defer dropped.deinit();
    let read_by_their_values = std.array_list.Managed(SpanRange).init(allocator);
    defer read_by_their_values.deinit();
    let declarations_written_out = std.array_list.Managed(SpanRange).init(allocator);
    defer declarations_written_out.deinit();
    let printed_as_written = std.AutoHashMap(ExprId, void).init(allocator);
    defer printed_as_written.deinit();
    let in_dead_flow = std.AutoHashMap(StmtId, void).init(allocator);
    defer in_dead_flow.deinit();
    const first_c = partition_point_comment_end_le(hir.comments, text.start);
    let c_idx = first_c;
    while (c_idx < hir.comments.len && hir.comments[c_idx].pos < text.end) : (c_idx += 1) {
        const cm = hir.comments[c_idx];
        if (!has_mark(hir, cm.pos)) {
            not_printed.append(SpanRange{ start: cm.pos, end: cm.end })?;
        }
    }
    begin_search_among_consts(file, function, consts)?;
    let has_direct_eval = false;
    not_printed.append(SpanRange{ start: text.start, end: file.parameters_position(function) })?;
    let stack = std.array_list.Managed(hir.TreeNode).init(allocator);
    defer stack.deinit();
    stack.append(.{ .Function = function })?;
    const words = import_sites_mod.WORDS_THAT_MOCK_LOOKS_FOR_IN_FACTORY;
    while (stack.items.len > 0) {
        const node = stack.pop().?;
        switch (node) {
            .Stmt statement => {
                const stmt_node = hir.stmtAt(statement);
                const whole = SpanRange{ start: stmt_node.start, end: stmt_node.loc.end };
                if (stmt_node.kind == .Block) { lists_of_statements.append(whole)?; } else { statements.append(whole)?; }
                if (in_dead_flow.contains(statement)) {
                    if (is_dropped_whole(allocator, file, statement)?) {
                        not_printed.append(SpanRange{ start: stmt_node.loc.pos, end: stmt_node.loc.end })?;
                        continue;
                    }
                    switch (stmt_node.kind) {
                        .Var declarations => {
                            let idx: u32 = 0;
                            while (idx < declarations.len) : (idx += 1) {
                                const decl = hir.varDeclAt(declarations.at(idx));
                                if (decl.init != hir.EXPR_NONE) {
                                    const init_e = hir.exprAt(decl.init);
                                    not_printed.append(SpanRange{ start: init_e.pos, end: init_e.end })?;
                                }
                                stack.append(.{ .Pattern = decl.pat })?;
                            }
                            continue;
                        }
                        else => {}
                    }
                    const below = stack.items.len;
                    hir.push_children(node, &stack)?;
                    let k = below;
                    while (k < stack.items.len) : (k += 1) {
                        switch (stack.items[k]) {
                            .Stmt child_stmt => in_dead_flow.put(child_stmt, undefined)?,
                            else => {}
                        }
                    }
                    continue;
                }
                switch (stmt_node.kind) {
                    .Block list => {
                        note_statements_behind_a_jump(hir, list, &in_dead_flow)?;
                        note_consts_in_front_of_all_else(file, list, true, consts)?;
                    }
                    .Expr alone => { if (find_value_that_printer_prints(allocator, file, alone, consts, known_hot) != null) dropped.put(statement, undefined)?; }
                    else => {}
                }
                if (!dropped.contains(statement)) {
                    switch (stmt_node.kind) {
                        .Var declarations => {
                            let idx: u32 = 0;
                            while (idx < declarations.len) : (idx += 1) {
                                const decl = hir.varDeclAt(declarations.at(idx));
                                let is_const_dropped = false;
                                if (found := consts.find(decl.pat)) is_const_dropped = found.is_dropped;
                                if (is_const_dropped
                                    && find_value_that_printer_prints(allocator, file, decl.init, consts, known_hot) != null)
                                {
                                    declarations_written_out.append(SpanRange{ start: decl.loc.pos, end: decl.loc.end })?;
                                    continue;
                                }
                                stack.append(.{ .Pattern = decl.pat })?;
                                if (decl.init != hir.EXPR_NONE) {
                                    stack.append(.{ .Expr = decl.init })?;
                                }
                            }
                            continue;
                        }
                        else => {}
                    }
                }
                if (dropped.contains(statement)) {
                    not_printed.append(SpanRange{ start: stmt_node.loc.pos, end: stmt_node.loc.end })?;
                    continue;
                }
                switch (stmt_node.kind) {
                    .If info => {
                        if (is_true := find_side_that_printer_keeps(allocator, file, info.test_expr, consts, known_hot)) {
                            const live = if (is_true) info.yes else info.no;
                            const dead = if (is_true) info.no else info.yes;
                            const test_e = hir.exprAt(info.test_expr);
                            not_printed.append(SpanRange{ start: test_e.pos, end: test_e.end })?;
                            if (dead != hir.STMT_NONE) {
                                in_dead_flow.put(dead, undefined)?;
                                stack.append(.{ .Stmt = dead })?;
                            }
                            if (live != hir.STMT_NONE) {
                                stack.append(.{ .Stmt = live })?;
                            }
                            continue;
                        }
                    }
                    else => {}
                }
            }
            .Expr expr => {
                const expr_node = hir.exprAt(expr);
                const is_read_by_its_value = !printed_as_written.contains(expr);
                if (expr_node.kind != .String && is_read_by_its_value) {
                    if (printed := find_value_that_printer_prints(allocator, file, expr, consts, known_hot)) {
                        switch (printed) {
                            .String text_atom => {
                                if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(text_atom))) { asked.setOwn(); return asked; }
                            }
                            else => {}
                        }
                        const is_member_of_enum = (file.decisions().constant(hir, expr) == .Unknown);
                        switch (expr_node.kind) {
                            .Dot => {
                                if (is_member_of_enum) {
                                    not_printed.append(SpanRange{ start: expr_node.pos, end: hir.name_pos(expr) })?;
                                    continue;
                                }
                            }
                            .Index => { if (is_member_of_enum) continue; }
                            else => {}
                        }
                        if (named := find_member_that_printer_names(allocator, file, expr, consts, known_hot)) {
                            if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(named))) { asked.setOwn(); return asked; }
                        }
                        not_printed.append(SpanRange{ start: expr_node.pos, end: expr_node.end })?;
                        continue;
                    }
                }
                switch (expr_node.kind) {
                    .String value => {
                        if (is_read_by_its_value
                            && import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(value)))
                        {
                            asked.setOwn(); return asked;
                        }
                        read_by_their_values.append(SpanRange{ start: expr_node.pos, end: expr_node.end })?;
                    }
                    .Template tmpl => {
                        if (is_read_by_its_value) {
                            for (it of hir.ids(hir.template_texts(tmpl.exprs))) if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(it))) { asked.setOwn(); return asked; }
                        }
                        let start = expr_node.pos;
                        for (hole of hir.ids(tmpl.exprs)) {
                            const hole_e = hir.exprAt(hole);
                            read_by_their_values.append(SpanRange{ start: start, end: hole_e.pos })?;
                            start = hole_e.end;
                        }
                        read_by_their_values.append(SpanRange{ start: start, end: expr_node.end })?;
                    }
                    .ImportCall => imports.append(expr_node.pos)?,
                    .JsxText value => {
                        if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(value))) { asked.setOwn(); return asked; }
                        read_by_their_values.append(SpanRange{ start: expr_node.pos, end: expr_node.end })?;
                    }
                    .Jsx jsx_id => {
                        const jsx = hir.jsxAt(jsx_id);
                        let a_idx: u32 = 0;
                        while (a_idx < jsx.attrs.len) : (a_idx += 1) {
                            const val = hir.propAt(jsx.attrs.at(a_idx)).value;
                            if (val != hir.EXPR_NONE && has_html_entity(file, val)) { asked.setOwn(); return asked; }
                        }
                        for (child_expr of hir.ids(jsx.children)) if (child_expr != hir.EXPR_NONE && has_html_entity(file, child_expr)) { asked.setOwn(); return asked; }
                    }
                    .TaggedTemplate call => printed_as_written.put(hir.template_of(call), undefined)?,
                    .Regex => {
                        read_by_their_values.append(SpanRange{ start: expr_node.pos, end: expr_node.end })?;
                    }
                    .Object properties => {
                        let p_idx: u32 = 0;
                        while (p_idx < properties.len) : (p_idx += 1) {
                            const prop = hir.propAt(properties.at(p_idx));
                            switch (prop.key) {
                                .Name name => {
                                    if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(name))) { asked.setOwn(); return asked; }
                                    if (prop.value != hir.EXPR_NONE) {
                                        read_by_their_values.append(SpanRange{
                                            start: prop.pos,
                                            end: hir.exprAt(prop.value).pos,
                                        })?;
                                    }
                                }
                                else => {}
                            }
                        }
                    }
                    .Cond cond => {
                        if (is_true := find_side_that_printer_keeps(allocator, file, cond.test_expr, consts, known_hot)) {
                            const branches = hir.branches(cond.branches);
                            const live = if (is_true) branches.yes else branches.no;
                            const dead = if (is_true) branches.no else branches.yes;
                            const test_e = hir.exprAt(cond.test_expr);
                            const dead_e = hir.exprAt(dead);
                            not_printed.append(SpanRange{ start: test_e.pos, end: test_e.end })?;
                            not_printed.append(SpanRange{ start: dead_e.pos, end: dead_e.end })?;
                            stack.append(.{ .Expr = live })?;
                            continue;
                        }
                    }
                    else => {}
                }
                switch (expr_node.kind) {
                    .Call call_id => {
                        const call = hir.callAt(call_id);
                        const callee = hir.skip_type_assertions(call.callee);
                        const callee_node = hir.exprAt(callee);
                        switch (callee_node.kind) {
                            .Ident n => { if (n == known_eval) has_direct_eval = true; }
                            else => {}
                        }
                        const args = hir.ids(call.args);
                        if (args.len > 0 && call.chain == .No) {
                            const name_opt: Atom? = switch (callee_node.kind) {
                                .Ident n => n,
                                .Dot d => d.name,
                                else => null,
                            };
                            if (name := name_opt) {
                                const called = file.queries.atom_bytes(name);
                                let matches_word = false;
                                for (word of words[1..]) {
                                    if (std.mem.endsWith(u8, called, word)) { matches_word = true; break; }
                                }
                                if (matches_word) {
                                    if (module := find_name_that_search_reads(allocator, file, args[0], consts, known_hot)) {
                                        const c_start: usize = @intCast(callee_node.pos);
                                        const c_end: usize = @intCast(callee_node.end);
                                        if (c_start > c_end || c_end > hir.text.len) { asked.setOwn(); return asked; }
                                        const whole = hir.text[c_start..c_end];
                                        const rel_place = std.mem.lastIndexOf(u8, whole, called);
                                        if (rel_place == null) { asked.setOwn(); return asked; }
                                        const place: u32 = callee_node.pos + @as(u32, @intCast(rel_place.?));
                                        const mod_bytes = file.queries.atom_bytes(module);
                                        if (std.mem.indexOfScalar(u8, mod_bytes, '"') != null) { asked.setOwn(); return asked; }
                                        let all_printable = true;
                                        for (b of mod_bytes) {
                                            if (b < ' ' || b > '~' || b == '\\') { all_printable = false; break; }
                                        }
                                        if (all_printable) asked.names.append(file.intern_atom(module))?;
                                        not_printed.append(SpanRange{
                                            start: place,
                                            end: place + @as(u32, @intCast(called.len)),
                                        })?;
                                    }
                                }
                            }
                        }
                    }
                    else => {}
                }
            }
            .Function inner => {
                switch (hir.fnAt(inner).body) {
                    .Block list => {
                        const whole = file.compute_text_range(inner);
                        lists_of_statements.append(SpanRange{ start: whole.start, end: whole.end })?;
                        note_statements_behind_a_jump(hir, list, &in_dead_flow)?;
                        if (inner != function) note_consts_in_front_of_all_else(file, list, false, consts)?;
                    }
                    else => {}
                }
            }
            .Class cls_id => {
                const cls = hir.classAt(cls_id);
                let m_idx: u32 = 0;
                while (m_idx < cls.members.len) : (m_idx += 1) {
                    const member = hir.memberAt(cls.members.at(m_idx));
                    const name: Atom = switch (member.key) {
                        .Name n => n,
                        .Private n => n,
                        else => continue,
                    };
                    if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(name))) { asked.setOwn(); return asked; }
                    const end: u32 = if (member.func != hir.FN_NONE)
                        file.parameters_position(member.func)
                    else if (member.init != hir.EXPR_NONE)
                        hir.exprAt(member.init).pos
                    else
                        member.loc.end;
                    read_by_their_values.append(SpanRange{ start: member.name_pos, end: end })?;
                }
            }
            .Pattern pattern => {
                switch (hir.patAt(pattern).kind) {
                    .Object properties => {
                        let p_idx: u32 = 0;
                        while (p_idx < properties.len) : (p_idx += 1) {
                            const prop = hir.bindingPropAt(properties.at(p_idx));
                            switch (prop.key) {
                                .Name name => {
                                    if (import_sites_mod.names_word_that_mock_looks_for(file.queries.atom_bytes(name))) { asked.setOwn(); return asked; }
                                    if (prop.value != hir.PAT_NONE) {
                                        read_by_their_values.append(SpanRange{
                                            start: prop.key_pos,
                                            end: hir.patAt(prop.value).pos,
                                        })?;
                                    }
                                }
                                else => {}
                            }
                        }
                    }
                    else => {}
                }
            }
        }
        hir.push_children(node, &stack)?;
    }
    if (file.statements_that_nest == null) {
        let non_block = std.array_list.Managed(SpanRange).init(allocator);
        defer non_block.deinit();
        for (st of hir.stmts) {
            if (st.kind != .Block) {
                non_block.append(SpanRange{ start: st.start, end: st.loc.end })?;
            }
        }
        file.statements_that_nest = StatementsThatNest.init(allocator, non_block.items)?;
    }
    const statement_of_function = file.statements_that_nest.?.find_smallest_around(text.start);
    const first_mark = if (st := statement_of_function)
        partition_point_comment_pos_le(hir.comments, st.start)
    else
        partition_point_comment_pos_lt(hir.comments, text.start);
    let m_idx = first_mark;
    while (m_idx < hir.comments.len && hir.comments[m_idx].pos < text.end) : (m_idx += 1) {
        const comment = hir.comments[m_idx];
        if (!has_mark(hir, comment.pos)) continue;
        if (text.start <= comment.pos) {
            not_printed.append(SpanRange{ start: comment.pos, end: comment.end })?;
        }
        const cs: usize = @intCast(comment.pos);
        const ce: usize = @intCast(comment.end);
        if (cs > ce || ce > hir.text.len) { asked.setOwn(); return asked; }
        const said = hir.text[cs..ce];
        let any_list_after = false;
        for (r of lists_of_statements.items) {
            if (comment.pos < r.end) { any_list_after = true; break; }
        }
        if (!import_sites_mod.names_word_that_mock_looks_for(said) || !any_list_after) continue;
        const list_r = smallest_around(lists_of_statements.items, comment.pos);
        const stmt_r = smallest_around(statements.items, comment.pos);
        let stands_between = false;
        if (lr := list_r) {
            if (sr := stmt_r) { stands_between = (lr.end - lr.start) < (sr.end - sr.start); } else { stands_between = true; }
        }
        if (!stands_between) {
            let next_list: u32? = null;
            for (r of lists_of_statements.items) if (r.start > comment.pos) if (next_list == null || r.start < next_list.?) next_list = r.start;
            let end_lim = text.end;
            if (sr := stmt_r) end_lim = sr.end;
            let printed_at = end_lim;
            if (nl := next_list) if (nl < printed_at) printed_at = nl;
            let has_import_before = false;
            for (imp of imports.items) {
                if (comment.end <= imp && imp < printed_at) { has_import_before = true; break; }
            }
            if (has_import_before) continue;
        }
        if (std.mem.indexOf(u8, said, words[0]) != null) { asked.setOwn(); return asked; }
        for (word of words[1..]) {
            let off: usize = 0;
            while (off < said.len) {
                const found = std.mem.indexOf(u8, said[off..], word) ?? break;
                off += found + word.len;
                if (off + 2 > said.len || said[off] != '(' || said[off + 1] != '"') { asked.setOwn(); return asked; }
                const rest = said[off + 2..];
                const quote_pos = std.mem.indexOfScalar(u8, rest, '"');
                if (quote_pos == null) { asked.setOwn(); return asked; }
                asked.names.append(file.intern_bytes(rest[0..quote_pos.?]))?;
            }
        }
    }
    if (!has_direct_eval) not_printed.appendSlice(declarations_written_out.items)?;
    const types = file.get_or_init_type_ranges();
    let empty_ranges: [0]SpanRange = undefined;
    let not_printed_alone = merge_ranges(allocator, not_printed.items, empty_ranges[0..0])?;
    defer not_printed_alone.deinit();
    let texts = merge_ranges(allocator, not_printed_alone.items, read_by_their_values.items)?;
    defer texts.deinit();
    for (word of words) if (stands_outside(written, text.start, word, not_printed_alone.items, types)) { asked.setOwn(); return asked; }
    if (stands_outside(written, text.start, "\\", texts.items, types)) { asked.setOwn(); return asked; }
    return asked;
}

fn has_html_entity(file: auto, expr: ExprId): bool {
    switch (file.hir.exprAt(expr).kind) {
        .String text_atom => return std.mem.indexOf(u8, file.queries.atom_bytes(text_atom), "&#") != null,
        .JsxText text_atom => return std.mem.indexOf(u8, file.queries.atom_bytes(text_atom), "&#") != null,
        else => return false,
    }
}
