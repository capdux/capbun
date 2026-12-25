// Source: bun-v1.5.0 src/js_parser/parse/reassignments.rs | Eco: decouple

pub enum SymbolKind: u8 { Constant, Hoisted, Other }

pub struct SymbolEntry {
    original_name: []const u8,
    kind: SymbolKind = .Other,
    call_can_be_unwrapped_if_unused: bool = false,
    link: u32? = null,
}

pub struct NameList {
    ptr: ([*][]const u8!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): NameList { return NameList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn contains(target: []const u8): bool {
        for (name of _.slice()) { if (std.mem.eql(u8, name, target)) return true; }
        return false;
    }
    fn push(*_, name: []const u8) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc([]const u8, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = name; } _.len_val += 1; }
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Tracks variable reassignments during the parse pass so `@__NO_SIDE_EFFECTS__`
/// and CommonJS parameter-overwrite checks stay sound even after visit-pass pruning.
pub struct Reassignments {
    has_annotated_function: bool = false,
    calls_eval: bool = false,
    gives_var_require_value: bool = false,
    names: NameList = NameList.init(),
    unique_names: NameList = NameList.init(),

    static fn init(): Reassignments { return Reassignments{}; }

    /// Whether a variable named `require` gets a value, in whichever scope it is.
    fn assignsRequire(): bool {
        return _.gives_var_require_value || _.names.contains("require") || _.unique_names.contains("require");
    }

    fn noteIdentifierAssignment(*_, name: []const u8) {
        _.names.push(name);
    }

    fn noteVarInitializer(*_, name: []const u8) {
        if (std.mem.eql(u8, name, "require")) _.gives_var_require_value = true;
    }

    fn noteCallOf(*_, callee_name: []const u8) {
        if (std.mem.eql(u8, callee_name, "eval")) _.calls_eval = true;
    }

    /// Whether anything in the file can assign to a variable of this name.
    fn mayAssign(*_, name: []const u8, aliased_defines: []const []const u8): bool {
        for (n of _.names.slice()) {
            if (!_.unique_names.contains(n)) _.unique_names.push(n);
        }
        _.names.clear();
        if (_.calls_eval || _.unique_names.contains(name)) return true;
        for (alias of aliased_defines) {
            if (std.mem.eql(u8, alias, name)) return true;
        }
        return false;
    }

    /// Unmarks `@__NO_SIDE_EFFECTS__` on hoisted symbols that may be reassigned or merged.
    fn unmarkAnnotatedFunctions(symbols: []SymbolEntry, aliased_defines: []const []const u8) {
        if (!_.has_annotated_function) return;
        let may_call_eval = _.calls_eval || _.names.contains("eval") || _.unique_names.contains("eval");
        if (!may_call_eval) {
            for (alias of aliased_defines) {
                if (std.mem.eql(u8, alias, "eval")) { may_call_eval = true; break; }
            }
        }
        let i: usize = 0;
        while (i < symbols.len) : (i += 1) {
            if (symbols[i].call_can_be_unwrapped_if_unused && symbols[i].kind != .Constant) {
                let assigned = may_call_eval
                    || _.names.contains(symbols[i].original_name)
                    || _.unique_names.contains(symbols[i].original_name);
                if (!assigned) {
                    for (alias of aliased_defines) {
                        if (std.mem.eql(u8, alias, symbols[i].original_name)) { assigned = true; break; }
                    }
                }
                if (assigned) symbols[i].call_can_be_unwrapped_if_unused = false;
            }
            if (link_idx := symbols[i].link) {
                let cur = link_idx;
                while (cur < symbols.len) {
                    if (next := symbols[cur].link) {
                        if (next == cur) break;
                        cur = next;
                    } else break;
                }
                if (cur < symbols.len) symbols[cur].call_can_be_unwrapped_if_unused = false;
            }
        }
    }

    ~init() {
        _.names.~init();
        _.unique_names.~init();
    }
}

pub enum TopStmtKind: u8 { Function, Local, AssignIdent, Other }

pub struct LocalDeclView {
    loc_start: usize,
    is_target_ident: bool,
    has_value: bool,
    value_is_primitive_literal: bool,
}

pub struct TopStmtView {
    kind: TopStmtKind,
    loc_start: usize,
    decls: []const LocalDeclView = [],
    assign_is_target: bool = false,
    assign_rhs_is_primitive: bool = false,
}

fn countOccurrences(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0) return 0;
    let total: usize = 0;
    let pos: usize = 0;
    while (pos + needle.len <= haystack.len) {
        if (idx := std.mem.indexOfPos(u8, haystack, pos, needle)) {
            total += 1;
            pos = idx + needle.len;
        } else break;
    }
    return total;
}

/// Whether a CommonJS module overwrites `name` before reading it. A name in a comment counts as a read.
pub fn overwritesParameter(
    reassignments: Reassignments,
    contents: []const u8,
    name: []const u8,
    stmts: []const TopStmtView,
): bool {
    let is_read_by_fn = reassignments.calls_eval;
    if (!is_read_by_fn) {
        let i: usize = 0;
        while (i < stmts.len) : (i += 1) {
            if (stmts[i].kind != .Function) continue;
            const end_idx = if (i + 1 < stmts.len) stmts[i + 1].loc_start else contents.len;
            const s = @min(stmts[i].loc_start, contents.len);
            const e = @min(end_idx, contents.len);
            if (e >= s && countOccurrences(contents[s..e], name) > 0) { is_read_by_fn = true; break; }
        }
    }
    let has_run_code = false;
    let i: usize = 0;
    while (i < stmts.len) : (i += 1) {
        const stmt = stmts[i];
        const stmt_end = if (i + 1 < stmts.len) stmts[i + 1].loc_start else contents.len;
        if (stmt.kind == .Function) continue;
        if (stmt.kind == .Local) {
            let d: usize = 0;
            while (d < stmt.decls.len) : (d += 1) {
                const decl = stmt.decls[d];
                const d_end = if (d + 1 < stmt.decls.len) stmt.decls[d + 1].loc_start else stmt_end;
                const s = @min(decl.loc_start, contents.len);
                const e = @min(d_end, contents.len);
                const cnt = if (e >= s) countOccurrences(contents[s..e], name) else std.math.maxInt(usize);
                if (cnt == 0) {
                    if (decl.has_value && !decl.value_is_primitive_literal) has_run_code = true;
                } else if (cnt == 1 && decl.is_target_ident && !decl.has_value) {
                    // Bare declaration without initializer; continue scanning.
                } else if (cnt == 1 && decl.is_target_ident && decl.has_value) {
                    return !is_read_by_fn || (decl.value_is_primitive_literal && !has_run_code);
                } else return false;
            }
            continue;
        }
        const s = @min(stmt.loc_start, contents.len);
        const e = @min(stmt_end, contents.len);
        const cnt = if (e >= s) countOccurrences(contents[s..e], name) else std.math.maxInt(usize);
        if (cnt == 0) {
            has_run_code = true;
        } else if (cnt == 1) {
            return stmt.kind == .AssignIdent
                && stmt.assign_is_target
                && (!is_read_by_fn || (stmt.assign_rhs_is_primitive && !has_run_code));
        } else return false;
    }
    return false;
}
