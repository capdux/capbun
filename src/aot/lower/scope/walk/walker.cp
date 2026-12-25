// Source: bun-v1.5.0 src/aot/lower/scope/walk/walker.rs | Eco: decouple

import ir_keys from "../../../ir/keys.cp";
import prepass_mod from "./prepass.cp";

pub const FunctionKey = ir_keys.FunctionKey;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const WalkedFunctionId = u32;

pub struct ReadFirstEntry {
    symbol: SymbolId,
    always: u32,
    conditionally: u32,
}

pub struct TakenByEntry {
    param: SymbolId,
    name: SymbolId,
}

pub struct U32Pair {
    first: u32,
    second: u32,
}

pub struct HoistedFnEntry {
    scope: ScopeId,
    symbol: SymbolId,
    function: FnId,
}

pub struct InnerBodyEntry {
    function: FnId,
    id: WalkedFunctionId,
}

pub struct WalkContext {
    function: WalkedFunctionId,
    lexical_scope: ScopeId,
    runs_in_loop: u32?,
    runs_always: bool,
    enclosing_try: u32?,
    is_in_closure: bool,
}

pub union(enum) WalkTask {
    Statement: StmtId,
    Expression: ExprId,
    EndTry: u32,
    MarkCreated: WalkedFunctionId,
    InitializeSymbol: SymbolId,
    InitializeParameter: SymbolId,
    InitializeSlot: u64,
    EndStores: u32,
    EndDecoratedClass: u32,
    EndLoop: u32,
}

pub struct QueuedWalkTask {
    item: WalkTask,
    context: WalkContext,
}

fn find_classes_read_conditionally_first(
    allocator: std.mem.Allocator,
    input: auto,
    reads: auto,
): std.array_list.Managed(SymbolId)! {
    let first_reads = std.array_list.Managed(ReadFirstEntry).init(allocator);
    defer first_reads.deinit();
    for (read of reads) {
        if (read.reader != read.owner) continue;
        const is_cond = !read.runs_always;
        let found_idx: usize? = null;
        let i: usize = 0;
        for (entry of first_reads.items) {
            if (entry.symbol == read.symbol) {
                found_idx = i;
                break;
            }
            i += 1;
        }
        if (idx := found_idx) {
            if (is_cond) {
                if (read.time < first_reads.items[idx].conditionally) first_reads.items[idx].conditionally = read.time;
            } else {
                if (read.time < first_reads.items[idx].always) first_reads.items[idx].always = read.time;
            }
        } else {
            first_reads.append(ReadFirstEntry{
                symbol: read.symbol,
                always: if (!is_cond) read.time else 0xFFFFFFFF,
                conditionally: if (is_cond) read.time else 0xFFFFFFFF,
            })?;
        }
    }
    let symbols = std.array_list.Managed(SymbolId).init(allocator);
    errdefer symbols.deinit();
    for (entry of first_reads.items) {
        if (entry.conditionally < entry.always && entry.always != 0xFFFFFFFF) {
            symbols.append(entry.symbol)?;
        }
    }
    sort_unique_u32(*symbols);
    if (symbols.items.len == 0) return symbols;

    const hir = input.hir;
    const bound = input.bound;
    let classes = std.array_list.Managed(SymbolId).init(allocator);
    defer classes.deinit();
    for (expression of hir.exprs) {
        switch (expression.kind) {
            .Dot d => {
                if (d.name == hir.known_prototype()) {
                    switch (hir.exprAt(d.obj).kind) {
                        .Ident => {
                            switch (bound.binding(d.obj)) {
                                .Symbol sym => classes.append(sym)?,
                                else => {}
                            }
                        }
                        else => {}
                    }
                }
            }
            else => {}
        }
    }
    sort_unique_u32(*classes);
    let w: usize = 0;
    let r: usize = 0;
    while (r < symbols.items.len) : (r += 1) {
        if (binary_search_u32(classes.items, symbols.items[r])) {
            symbols.items[w] = symbols.items[r];
            w += 1;
        }
    }
    symbols.items.len = w;
    return symbols;
}

pub fn walk_file(allocator: std.mem.Allocator, input: auto, lexical_owners: []const ScopeId): (@TypeOf(input.walk_result_type()))! {
    let walker = init_walker(allocator, input, lexical_owners)?;
    defer walker.deinit_scratch();
    walk_module(allocator, *walker)?;
    let walk = walker.take_walk();
    errdefer walk.~init();

    sort_unique_uses(allocator, *walk.uses, walk.use_counts.items.len, walk.functions.items.len)?;
    sort_unique_u32(*walk.calls_by_name);
    sort_unique_u32(*walk.declarations_read_by_every_run);
    let always_read = walk.take_declarations_read_by_every_run();
    defer always_read.deinit();
    sort_unique_u32(*walk.makers_of_closures_in_every_run);
    let makers = walk.take_makers_of_closures_in_every_run();
    defer makers.deinit();
    let reads = walk.take_declaration_reads();
    defer reads.deinit();

    let read_by_nested = std.array_list.Managed(SymbolId).init(allocator);
    defer read_by_nested.deinit();
    for (read of reads.items) {
        if (read.reader != read.owner) {
            read_by_nested.append(read.symbol)?;
        }
    }
    sort_unique_u32(*read_by_nested);
    let read_cond_first = find_classes_read_conditionally_first(allocator, input, reads.items)?;
    defer read_cond_first.deinit();
    spread_looks_to_what_is_handed_on(allocator, input, *walk)?;
    let is_looked_at = walk.take_is_looked_at();
    defer is_looked_at.deinit();

    for (read of reads.items) {
        const needs_shared = binary_search_u32(read_by_nested.items, read.symbol);
        const sees_itself = binary_search_u32(walk.functions_that_name_arguments.items, read.function);
        if (needs_shared
            && !is_looked_at.items[@as(usize, read.symbol)]
            && !sees_itself
            && !input.hir.fnAt(read.function).flags.is_generator()
            && !input.bound.is_visible_to_eval(read.symbol))
        {
            walk.created_at_each_read.append(read.symbol)?;
            walk.push_made_at_first_read(read.symbol, read.function)?;
            walk.push_function_reference(read.reader, read.function)?;
            walk.push_site_that_starts(read.function, read.reader, read.time)?;
            continue;
        }
        const is_made_at_entry = binary_search_u32(always_read.items, read.symbol)
            || binary_search_u32(makers.items, read.owner);
        const is_cond_first = binary_search_u32(read_cond_first.items, read.symbol);
        if ((needs_shared && is_made_at_entry) || is_cond_first) continue;

        walk.push_made_at_first_read(read.symbol, read.function)?;
        walk.push_function_reference(read.reader, read.function)?;
        const loop_behind = if (needs_shared)
            null
        else
            find_outermost_loop_sharing_binding(input, walk.loops.items, read);
        if (loop_idx := loop_behind) {
            const walked = walk.loops.items[loop_idx];
            walk.push_site_that_starts(read.function, read.reader, walked.entered_at)?;
            walk.push_fn_created_before_loop(walked.statement, read.symbol)?;
            continue;
        }
        walk.push_site_that_starts(read.function, read.reader, read.time)?;
        if (inner_idx := read.runs_in_loop) {
            const inner = *walk.loops.items[@as(usize, inner_idx)];
            inner.stored.append(input.encode_symbol_binding(read.symbol))?;
            const outer_idx = @as(usize, inner.outermost);
            walk.loops.items[outer_idx].symbols_stored_within.append(read.symbol)?;
        }
    }

    walk.sort_unique_made_at_first_read();
    sort_unique_u32(*walk.created_at_each_read);
    if (walk.created_at_each_read.items.len > 0) {
        let w: usize = 0;
        let r: usize = 0;
        while (r < walk.uses.items.len) : (r += 1) {
            const entry = walk.uses.items[r];
            let keep = true;
            if (sym := input.decode_symbol(entry.binding)) {
                if (binary_search_u32(walk.created_at_each_read.items, sym)) keep = false;
            }
            if (keep) {
                walk.uses.items[w] = entry;
                w += 1;
            }
        }
        walk.uses.items.len = w;
    }
    walk.finalize_sorted_tables();
    for (function of walk.functions_laid_in_literals.items) {
        if (walked := walk.function_of_fn.items[@as(usize, function)]) {
            walk.functions.items[@as(usize, walked)].is_laid_in_literal = true;
        }
    }
    walk.functions_laid_in_literals.clearRetainingCapacity();
    merge_redeclared_functions(*walk.hoisted_functions);
    find_starts_of_functions_made_late(allocator, input, *walk)?;
    return walk;
}

fn sort_unique_uses(
    allocator: std.mem.Allocator,
    uses: *auto,
    symbol_count: usize,
    function_count: usize,
)! {
    * = allocator;
    * = symbol_count;
    * = function_count;
    let i: usize = 1;
    while (i < uses.items.len) : (i += 1) {
        const key = uses.items[i];
        let j = i;
        while (j > 0 && (uses.items[j - 1].user > key.user || (uses.items[j - 1].user == key.user && uses.items[j - 1].binding > key.binding))) : (j -= 1) {
            uses.items[j] = uses.items[j - 1];
        }
        uses.items[j] = key;
    }
    if (uses.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < uses.items.len) : (r += 1) {
        const prev = uses.items[w - 1];
        const cur = uses.items[r];
        if (cur.user != prev.user || cur.binding != prev.binding) {
            uses.items[w] = cur;
            w += 1;
        }
    }
    uses.items.len = w;
}

fn spread_looks_to_what_is_handed_on(allocator: std.mem.Allocator, input: auto, walk: *auto)! {
    const hir = input.hir;
    const bound = input.bound;
    walk.sort_and_list_unrepeated_arguments_fns()?;
    let handed = walk.take_names_handed_to_declarations();
    defer handed.deinit();
    let is_looked_at = walk.is_looked_at.items;
    let taken_by = std.array_list.Managed(TakenByEntry).init(allocator);
    defer taken_by.deinit();
    taken_by.ensureTotalCapacity(handed.items.len)?;

    for (entry of handed.items) {
        const params = hir.fnAt(entry.callee).params;
        let takes_rest = false;
        let target_param: u32? = null;
        let idx: u32 = 0;
        for (p of params.iter()) {
            if (hir.paramAt(p).flags.is_rest()) takes_rest = true;
            if (idx == entry.index) target_param = p;
            idx += 1;
        }
        if (takes_rest || binary_search_u32(walk.functions_that_name_arguments.items, entry.callee)) {
            is_looked_at[@as(usize, entry.name)] = true;
            continue;
        }
        if (target_param == null) continue;
        const pattern = hir.paramAt(target_param.?).pat;
        let sym_opt: SymbolId? = null;
        switch (hir.patAt(pattern).kind) {
            .Ident => sym_opt = bound.declared_param_symbol(pattern).some(),
            else => {}
        }
        if (sym := sym_opt) {
            if (!bound.is_visible_to_eval(sym)) {
                taken_by.append(TakenByEntry{ param: sym, name: entry.name })?;
            } else {
                is_looked_at[@as(usize, entry.name)] = true;
            }
        } else {
            is_looked_at[@as(usize, entry.name)] = true;
        }
    }
    for (copy of bound.runtime.parameter_var_copies()) {
        if (copy.parameter.is_some()) {
            taken_by.append(TakenByEntry{ param: copy.variable, name: copy.parameter })?;
        }
    }
    sort_taken_by(taken_by.items);
    let looked_at = std.array_list.Managed(SymbolId).init(allocator);
    defer looked_at.deinit();
    for (entry of taken_by.items) {
        if (is_looked_at[@as(usize, entry.param)]) {
            if (looked_at.items.len == 0 || looked_at.items[looked_at.items.len - 1] != entry.param) {
                looked_at.append(entry.param)?;
            }
        }
    }
    while (looked_at.items.len > 0) {
        const parameter = looked_at.pop().?;
        let pos = partition_point_taken_by(taken_by.items, parameter);
        while (pos < taken_by.items.len && taken_by.items[pos].param == parameter) : (pos += 1) {
            const name = taken_by.items[pos].name;
            if (!is_looked_at[@as(usize, name)]) {
                is_looked_at[@as(usize, name)] = true;
                looked_at.append(name)?;
            }
        }
    }
}

fn find_outermost_loop_sharing_binding(input: auto, loops: auto, read: auto): usize? {
    const scopes = input.bound.scopes;
    const declared_in = input.bound.symbol_scope(read.symbol);
    let found: usize? = null;
    let current = read.runs_in_loop;
    while (index := current) {
        const walked = loops[@as(usize, index)];
        let encloses = false;
        let cur_scope = walked.boundary.some();
        while (sc := cur_scope) {
            if (sc == declared_in) {
                encloses = true;
                break;
            }
            cur_scope = scopes[@as(usize, sc)].parent.some();
        }
        if (!encloses) break;
        found = @as(usize, index);
        current = walked.parent;
    }
    return found;
}

fn find_starts_of_functions_made_late(allocator: std.mem.Allocator, input: auto, walk: *auto)! {
    let sites = walk.take_sites_that_start();
    defer sites.deinit();
    if (sites.items.len == 0) return;

    const bound = input.bound;
    const functions = walk.functions.items;
    const function_of_fn = walk.function_of_fn.items;
    const global_code = input.hir.global_code();
    for (entry of walk.hoisted_functions.items) {
        const is_prop = switch (bound.scopes[@as(usize, entry.scope)].kind) {
            .Fn script => input.hir.is_global_script(global_code, script),
            else => false,
        };
        if (is_prop) continue;
        const in_fn = switch (bound.code_unit(bound.symbol_scope(entry.symbol))) {
            .Function => true,
            else => false,
        };
        const is_never_made = in_fn
            && !bound.is_visible_to_eval(entry.symbol)
            && @as(usize, entry.symbol) < walk.use_counts.items.len
            && walk.use_counts.items[@as(usize, entry.symbol)] == 0;
        const is_first_read = walk.find_made_at_first_read(entry.symbol) != null;
        if (!is_never_made && !is_first_read) continue;
        if (walked := function_of_fn[@as(usize, entry.function)]) {
            functions[@as(usize, walked)].made = if (is_never_made) .Never else .AtFirstRead;
            functions[@as(usize, walked)].created_at = 0xFFFFFFFF;
        }
    }

    let read_by = std.array_list.Managed(U32Pair).init(allocator);
    defer read_by.deinit();
    let found = std.array_list.Managed(U32Pair).init(allocator);
    defer found.deinit();
    for (site of sites.items) {
        const fn_opt = function_of_fn[@as(usize, site.function)];
        if (fn_opt == null) continue;
        const fn_id = fn_opt.?;
        const started = functions[@as(usize, fn_id)];
        if (!started.made.is_late()) continue;
        let read: WalkedFunctionId? = null;
        let start = site.time;
        let below_owner = site.user;
        while (started.creator == null || below_owner != started.creator.?) {
            const around = functions[@as(usize, below_owner)];
            const is_hoisted = around.hoisted_to != null && !around.made.is_late();
            if (is_hoisted) {
                start = 0;
                read = null;
            } else {
                start = around.created_at;
                read = below_owner;
            }
            if (creator := around.creator) {
                below_owner = creator;
            } else {
                start = 0;
                read = null;
                break;
            }
        }
        if (r_id := read) {
            if (functions[@as(usize, r_id)].made.is_late()) {
                read_by.append(U32Pair{ first: r_id, second: fn_id })?;
                continue;
            }
        }
        found.append(U32Pair{ first: start, second: fn_id })?;
    }
    sort_u32_pairs(read_by.items);
    sort_u32_pairs(found.items);
    let pending = std.array_list.Managed(u32).init(allocator);
    defer pending.deinit();
    for (entry of found.items) {
        const start = entry.first;
        pending.append(entry.second)?;
        while (pending.items.len > 0) {
            const cur_fn = pending.pop().?;
            if (start < functions[@as(usize, cur_fn)].created_at) {
                functions[@as(usize, cur_fn)].created_at = start;
                let pos = partition_point_u32_pair(read_by.items, cur_fn);
                while (pos < read_by.items.len && read_by.items[pos].first == cur_fn) : (pos += 1) {
                    pending.append(read_by.items[pos].second)?;
                }
            }
        }
    }
}

fn merge_redeclared_functions(functions: *std.array_list.Managed(HoistedFnEntry)) {
    let i: usize = 1;
    while (i < functions.items.len) : (i += 1) {
        const key = functions.items[i];
        let j = i;
        while (j > 0 && functions.items[j - 1].scope > key.scope) : (j -= 1) {
            functions.items[j] = functions.items[j - 1];
        }
        functions.items[j] = key;
    }
    let length: usize = 0;
    let idx: usize = 0;
    while (idx < functions.items.len) : (idx += 1) {
        const entry = functions.items[idx];
        let found_pos: usize? = null;
        let k: usize = 0;
        while (k < length) : (k += 1) {
            if (functions.items[k].scope == entry.scope && functions.items[k].symbol == entry.symbol) {
                found_pos = k;
                break;
            }
        }
        if (pos := found_pos) {
            functions.items[pos] = entry;
        } else {
            functions.items[length] = entry;
            length += 1;
        }
    }
    functions.items.len = length;
}

fn init_walker(allocator: std.mem.Allocator, input: auto, lexical_owners: []const ScopeId): (@TypeOf(input.walker_state_type()))! {
    const hir = input.hir;
    const bound = input.bound;
    const decisions = input.compiled.analysis.decisions;
    const is_commonjs = input.modules.kind(input.file) == .CommonJs;
    const may_run_as_original = input.modules.may_run_as_original(input.file);
    const wrapper = input.compute_commonjs_wrapper(is_commonjs, may_run_as_original);
    let implicit = prepass_mod.collect_implicit_uses(allocator, bound)?;
    errdefer implicit.~init();
    let eval_scopes = prepass_mod.collect_eval_variable_scopes(allocator, hir, bound, decisions)?;
    errdefer eval_scopes.~init();
    let inner_params = prepass_mod.collect_inner_module_parameters(allocator, hir, bound, input.modules.inner_modules(input.file))?;
    errdefer inner_params.deinit();
    let cls_decs = prepass_mod.collect_class_decorators(allocator, hir, bound)?;
    errdefer cls_decs.deinit();
    return input.create_walker_state(
        allocator,
        lexical_owners,
        is_commonjs,
        may_run_as_original,
        wrapper,
        move implicit,
        move eval_scopes,
        move inner_params,
        move cls_decs,
    );
}

fn walk_module(allocator: std.mem.Allocator, walker: *auto)! {
    const body = add_function(walker, FunctionKey.module_body(walker.input.file), null)?;
    let inner_bodies = declare_inner_module_bodies(allocator, walker)?;
    defer inner_bodies.deinit();
    const root = enter_unit(walker, body, walker.file_scope);
    const hir = walker.hir;
    const moves = walker.input.modules.kind(walker.input.file) != .RuntimeSource;
    for (stmt of hir.ids(hir.body)) {
        if (moves && hir.is_moved_to_file_start(stmt)) {
            push_task(walker, WalkTask{ .Statement = stmt }, root)?;
        }
    }
    for (stmt of hir.ids(hir.body)) {
        if (!(moves && hir.is_moved_to_file_start(stmt))) {
            push_task(walker, WalkTask{ .Statement = stmt }, root)?;
        }
    }
    run_pushed_tasks(walker)?;
    for (entry of inner_bodies.items) {
        const ctx = enter_unit(walker, entry.id, walker.bound.fns[@as(usize, entry.function)].scope);
        walker.push_function_code(entry.function, ctx)?;
        run_pushed_tasks(walker)?;
    }
}

fn declare_inner_module_bodies(
    allocator: std.mem.Allocator,
    walker: *auto,
): std.array_list.Managed(InnerBodyEntry)! {
    const file = walker.input.file;
    const callbacks = walker.input.modules.inner_modules(file);
    let bodies = std.array_list.Managed(InnerBodyEntry).init(allocator);
    errdefer bodies.deinit();
    bodies.ensureTotalCapacity(callbacks.len)?;
    for (function of callbacks) {
        if (!walker.is_live_function(function)) continue;
        const id = add_function(walker, FunctionKey.source(file, function), null)?;
        walker.walk.function_of_fn.items[@as(usize, function)] = id;
        bodies.append(InnerBodyEntry{ function: function, id: id })?;
    }
    return bodies;
}

fn run_pushed_tasks(walker: *auto)! {
    reverse_stack(walker.stack.items, 0, walker.stack.items.len);
    while (walker.stack.items.len > 0) {
        const entry = walker.stack.pop().?;
        const low = walker.stack.items.len;
        run_task(walker, entry.item, entry.context)?;
        reverse_stack(walker.stack.items, low, walker.stack.items.len);
    }
}

fn reverse_stack(items: []QueuedWalkTask, start: usize, end_in: usize) {
    let low = start;
    let high = end_in;
    while (low + 1 < high) {
        high -= 1;
        const tmp = items[low];
        items[low] = items[high];
        items[high] = tmp;
        low += 1;
    }
}

fn run_task(walker: *auto, item: WalkTask, context: WalkContext)! {
    switch (item) {
        .Statement statement => {
            walker.number_walked += 1;
            walker.visit_statement(statement, context)?;
        }
        .Expression expression => {
            walker.number_walked += 1;
            walker.visit_expression(expression, context)?;
        }
        .EndTry index => {
            const prev = walker.walk.tries.items[@as(usize, index)].size;
            walker.walk.tries.items[@as(usize, index)].size = walker.number_walked - prev;
        }
        .MarkCreated function => {
            const time = tick(walker);
            walker.walk.functions.items[@as(usize, function)].created_at = time;
        }
        .InitializeSymbol symbol => initialize_symbol(walker, symbol, false, context),
        .InitializeParameter symbol => initialize_symbol(walker, symbol, true, context),
        .InitializeSlot encoded_slot => {
            const time = tick(walker);
            walker.walk.push_slot_initialization(encoded_slot, time)?;
        }
        .EndStores first_pending => {
            const time = tick(walker);
            const first = @as(usize, first_pending);
            let i = first;
            while (i < walker.pending_stores.items.len) : (i += 1) {
                const sym = walker.pending_stores.items[i];
                walker.walk.last_store_times.items[@as(usize, sym)] = time;
            }
            walker.pending_stores.items.len = first;
        }
        .EndDecoratedClass first_store => {
            const time = tick(walker);
            let i = @as(usize, first_store);
            while (i < walker.walk.symbol_stores.items.len) : (i += 1) {
                const st = walker.walk.symbol_stores.items[i];
                if (st.owner == context.function) {
                    const last = walker.walk.last_store_times.items[@as(usize, st.symbol)];
                    if (time > last) walker.walk.last_store_times.items[@as(usize, st.symbol)] = time;
                }
            }
        }
        .EndLoop index => {
            const time = tick(walker);
            const ended = *walker.walk.loops.items[@as(usize, index)];
            for (sym of ended.symbols_stored_within.items) {
                const last = walker.walk.last_store_times.items[@as(usize, sym)];
                if (time > last) walker.walk.last_store_times.items[@as(usize, sym)] = time;
            }
            ended.symbols_stored_within.clearRetainingCapacity();
        }
    }
}

pub fn tick(walker: *auto): u32 {
    walker.clock += 1;
    return walker.clock;
}

pub fn add_function(walker: *auto, key: FunctionKey, creator: WalkedFunctionId?): WalkedFunctionId! {
    walker.walk.push_walked_function(key, creator)?;
    return @as(WalkedFunctionId, @intCast(walker.walk.functions.items.len - 1));
}

pub fn push_task(walker: *auto, item: WalkTask, context: WalkContext)! {
    walker.stack.append(QueuedWalkTask{ item: item, context: context })?;
}

pub fn push_statements(walker: *auto, statements: []const StmtId, context: WalkContext)! {
    for (stmt of statements) {
        push_task(walker, WalkTask{ .Statement = stmt }, context)?;
    }
}

pub fn push_expressions(walker: *auto, expressions: []const ExprId, context: WalkContext)! {
    for (expr of expressions) {
        push_task(walker, WalkTask{ .Expression = expr }, context)?;
    }
}

pub fn push_present_expressions(walker: *auto, expressions: []const ExprId, context: WalkContext)! {
    for (expr of expressions) {
        if (expr.is_some()) {
            push_task(walker, WalkTask{ .Expression = expr }, context)?;
        }
    }
}

pub fn push_evaluated_children(walker: *auto, expression: ExprId, context: WalkContext)! {
    walker.children.clearRetainingCapacity();
    walker.hir.push_expr_children(expression, *walker.children)?;
    for (child of walker.children.items) {
        switch (child) {
            .Expr expr => push_task(walker, WalkTask{ .Expression = expr }, context)?,
            else => {}
        }
    }
}

pub fn enter_unit(walker: *auto, function: WalkedFunctionId, scope: ScopeId): WalkContext {
    const context = WalkContext{
        function: function,
        lexical_scope: walker.lexical_owners[@as(usize, scope)],
        runs_in_loop: null,
        runs_always: true,
        enclosing_try: null,
        is_in_closure: walker.walk.functions.items[@as(usize, function)].creator != null,
    };
    enter_scope(walker, scope, context);
    return context;
}

pub fn enter_scope(walker: *auto, scope: ScopeId, context: WalkContext) {
    const is_repeated = context.is_in_closure || context.runs_in_loop != null;
    if (scope.is_some() && is_repeated) {
        walker.walk.is_repeated_scope.items[@as(usize, scope)] = true;
    }
}

pub fn record_symbol_use(walker: *auto, context: WalkContext, symbol: SymbolId)! {
    const idx = @as(usize, symbol);
    const cur = walker.walk.use_counts.items[idx];
    if (cur < 0xFFFFFFFF) walker.walk.use_counts.items[idx] = cur + 1;
    if (last := walker.last_users.items[idx]) {
        if (last == context.function) return;
    }
    walker.last_users.items[idx] = context.function;
    walker.walk.push_use(context.function, walker.input.encode_symbol_binding(symbol))?;
}

pub fn record_slot_use(walker: *auto, function: WalkedFunctionId, scope: ScopeId, encoded_slot: u64)! {
    if (scope.is_some()) {
        walker.walk.push_use(function, encoded_slot)?;
    }
}

pub fn record_store(walker: *auto, context: WalkContext, binding: u64)! {
    if (try_idx := context.enclosing_try) {
        walker.walk.tries.items[@as(usize, try_idx)].stored.append(binding)?;
    }
    if (loop_idx := context.runs_in_loop) {
        const inner = *walker.walk.loops.items[@as(usize, loop_idx)];
        inner.stored.append(binding)?;
        if (sym := walker.input.decode_symbol(binding)) {
            const outer_idx = @as(usize, inner.outermost);
            walker.walk.loops.items[outer_idx].symbols_stored_within.append(sym)?;
        }
    }
}

pub fn record_slot_store(walker: *auto, context: WalkContext, scope: ScopeId, encoded_slot: u64)! {
    * = scope;
    walker.walk.stored_slots.append(encoded_slot)?;
    record_store(walker, context, encoded_slot)?;
}

pub fn record_scope_objects(walker: *auto, function: WalkedFunctionId, search: auto)! {
    walker.for_each_scope_object(search, function)?;
}

fn initialize_symbol(
    walker: *auto,
    symbol: SymbolId,
    precedes_hoisted_functions: bool,
    context: WalkContext,
) {
    if (symbol.is_none()) return;
    const scope = walker.bound.symbol_scope(symbol);
    if (scope.is_some() && walker.walk.is_switch_scope.items[@as(usize, scope)]) return;
    const idx = @as(usize, symbol);
    if (walker.walk.symbol_initializations.items[idx] == null) {
        const time = tick(walker);
        walker.walk.set_symbol_initialization(idx, time, precedes_hoisted_functions);
        walker.walk.is_initialized_conditionally.items[idx] = !context.runs_always;
    }
}

fn sort_unique_u32(list: *std.array_list.Managed(u32)) {
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const key = list.items[i];
        let j = i;
        while (j > 0 && list.items[j - 1] > key) : (j -= 1) list.items[j] = list.items[j - 1];
        list.items[j] = key;
    }
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}

fn binary_search_u32(items: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == needle) return true;
        if (items[mid] < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn sort_taken_by(items: []TakenByEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].param > key.param || (items[j - 1].param == key.param && items[j - 1].name > key.name))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn partition_point_taken_by(items: []const TakenByEntry, param: SymbolId): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].param < param) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

fn sort_u32_pairs(items: []U32Pair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].first > key.first || (items[j - 1].first == key.first && items[j - 1].second > key.second))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn partition_point_u32_pair(items: []const U32Pair, first: u32): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].first < first) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
