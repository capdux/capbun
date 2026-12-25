// Source: bun-v1.5.0 src/js_parser/scan/scan_inlinable.rs | Eco: decouple

pub const SYM_FLAG_IS_EMPTY_FUNCTION: u32 = 1 << 0;
pub const SYM_FLAG_IS_IDENTITY_FUNCTION: u32 = 1 << 1;
pub const SYM_FLAG_CALLS_ARE_KEPT: u32 = 1 << 2;

pub enum SymKind: u8 { Constant, HoistedFunction, Import, Other }

pub struct InlinableSymbol {
    kind: SymKind = .Other,
    flags: u32 = 0,
    has_been_assigned_to: bool = false,
    must_not_be_renamed: bool = false,
    remove_overwritten_fn_decl: bool = false,
    link: u32? = null,
}

pub enum ConstExprKind: u8 { Null, Undefined, Boolean, Number, String, Other }

pub struct ConstExprView {
    kind: ConstExprKind,
    num_value: f64 = 0.0,
    str_len: usize = 0,
    str_has_next: bool = false,
}

/// A long value would make the output larger than a reference does.
pub fn isShortConstant(value: ConstExprView): bool {
    return switch (value.kind) {
        .Null, .Undefined, .Boolean => true,
        .Number => {
            const v = value.num_value;
            if (!std.math.isNan(v) && !std.math.isInf(v) && v >= -9007199254740992.0 && v <= 9007199254740992.0) {
                const as_i64: i64 = @intFromFloat(v);
                if (@as(f64, @floatFromInt(as_i64)) == v) return true;
            }
            let buf: [64]u8 = std.mem.zeroes([64]u8);
            const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return false;
            return s.len <= 8;
        },
        .String => !value.str_has_next && value.str_len <= 3,
        .Other => false,
    };
}

pub struct ExportedConstEntry {
    ref_index: u32,
    value: ConstExprView,
}

pub struct ImportRecordView {
    is_stmt_or_require: bool,
    is_unused_or_internal: bool,
}

pub fn inlinesAfterLinking(should_mangle: bool, bundle: bool, hmr: bool): bool {
    return should_mangle && bundle && !hmr;
}

/// Without imports, no other file can read a constant before it is initialized.
pub fn canExportConstValues(
    should_mangle: bool,
    bundle: bool,
    hmr: bool,
    has_const_values: bool,
    import_records: []const ImportRecordView,
): bool {
    if (!inlinesAfterLinking(should_mangle, bundle, hmr) || !has_const_values) return false;
    for (rec of import_records) {
        if (rec.is_stmt_or_require && !rec.is_unused_or_internal) return false;
    }
    return true;
}

pub struct FnShape {
    name_ref: u32?,
    has_async_gen_or_rest: bool,
    all_args_plain: bool,
    arg_count: usize,
    first_arg_ref: u32?,
    stmt_count: usize,
    returned_ident_ref: u32?,
}

/// Marks empty (`function f() {}`) or identity (`function f(x) { return x; }`) functions.
pub fn markEmptyOrIdentityFunction(symbols: []InlinableSymbol, shape: FnShape) {
    const name_ref = shape.name_ref ?? return;
    if (name_ref >= symbols.len) return;
    if (shape.has_async_gen_or_rest || !shape.all_args_plain) return;
    if (shape.stmt_count == 0) {
        symbols[name_ref].flags |= SYM_FLAG_IS_EMPTY_FUNCTION;
        return;
    }
    if (shape.arg_count == 1 && shape.stmt_count == 1) {
        if (arg_ref := shape.first_arg_ref) {
            if (ret_ref := shape.returned_ident_ref) {
                if (arg_ref == ret_ref) {
                    symbols[name_ref].flags |= SYM_FLAG_IS_IDENTITY_FUNCTION;
                }
            }
        }
    }
}

fn followInlinableSymbols(symbols: []const InlinableSymbol, start: u32): u32 {
    let cur = start;
    while (cur < symbols.len) {
        if (next := symbols[cur].link) {
            if (next == cur) break;
            cur = next;
        } else break;
    }
    return cur;
}

/// Takes the empty/identity marks off again where the name may come to hold something else.
pub fn unmarkMutatedFunctions(symbols: []InlinableSymbol) {
    const marks: u32 = SYM_FLAG_IS_EMPTY_FUNCTION | SYM_FLAG_IS_IDENTITY_FUNCTION;
    let i: usize = 0;
    while (i < symbols.len) : (i += 1) {
        if (symbols[i].has_been_assigned_to || symbols[i].must_not_be_renamed || symbols[i].link != null) {
            symbols[i].flags &= ~marks;
        }
        if (link_ref := symbols[i].link) {
            if (!symbols[i].remove_overwritten_fn_decl) {
                const merged = followInlinableSymbols(symbols, link_ref);
                if (merged < symbols.len) symbols[merged].flags &= ~marks;
            }
        }
    }
}

pub struct SymbolCallUse {
    ref_index: u32,
    is_single_non_spread_arg: bool,
    callee_may_move: bool,
}

/// RAII growable list of `SymbolCallUse` records.
pub struct CallUseList {
    ptr: ([*]SymbolCallUse!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): CallUseList { return CallUseList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const SymbolCallUse {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, item: SymbolCallUse) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(SymbolCallUse, new_cap) catch @panic("OOM");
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
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub fn isLastCall(sorted_last_calls: []const u32, close_paren_loc: u32): bool {
    let lo: usize = 0;
    let hi: usize = sorted_last_calls.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted_last_calls[mid] == close_paren_loc) return true;
        if (sorted_last_calls[mid] < close_paren_loc) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

pub fn recordSymbolCallUse(
    symbols: []InlinableSymbol,
    call_uses: *CallUseList,
    sorted_last_calls: []const u32,
    callee_ref: u32?,
    close_paren_loc: u32,
    is_optional_chain: bool,
    is_single_non_spread_arg: bool,
    is_control_flow_dead: bool,
    has_react_compiler: bool,
) {
    const ref_idx = callee_ref ?? return;
    if (ref_idx >= symbols.len) return;
    if (is_optional_chain || isLastCall(sorted_last_calls, close_paren_loc)) {
        if (!is_control_flow_dead) symbols[ref_idx].flags |= SYM_FLAG_CALLS_ARE_KEPT;
        return;
    }
    const may_be_inlined = symbols[ref_idx].kind == .HoistedFunction || symbols[ref_idx].kind == .Import;
    if (may_be_inlined && !is_control_flow_dead) {
        call_uses.push(SymbolCallUse{
            ref_index: ref_idx,
            is_single_non_spread_arg: is_single_non_spread_arg,
            callee_may_move: has_react_compiler,
        });
    }
}
