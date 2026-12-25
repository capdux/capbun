// Source: bun-v1.5.0 src/sema/check/creation_order.rs | Eco: standalone
//! The order of two type ids in tsgo, where it doesn't depend on the rest of the program.

pub type FileId = u32;
pub type TypeId = u32;
pub type SigId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type MapperId = u32;

pub const FLAG_HAS_FUNCTION_OR_LITERAL: u32 = 1 << 0;
pub const TYPE_LOCAL_BIT: u32 = 1 << 31;

pub enum Requested: u8 { Errors, Types }

/// How a walk comes back to a declaration that it has been in.
pub enum Recurrence: u8 {
    Descends = 0,
    Repeats = 1,
    Grows = 2,

    static fn max(a: Recurrence, b: Recurrence): Recurrence {
        return if (@intFromEnum(a) >= @intFromEnum(b)) a else b;
    }
}

pub struct StackEntry { ty: TypeId, depth: u32 }
pub struct CallQuery { file: FileId, expr: ExprId }
pub union(enum) Query { Call: CallQuery, Other }
pub struct InferenceInfo { is_of_call: bool = false, sig: SigId? = null, source_stack: []const StackEntry = [], target_stack: []const StackEntry = [] }
pub struct CreationRecord { number: u32, call: CallSite }
pub struct SigParamInfo { ty: TypeId, optional: bool, rest: bool }
pub struct SigDeclInfo { file: FileId, func: FnId }
pub struct MappingPair { src: TypeId, dst: TypeId }
pub struct FileMapper { file: FileId, mapper: MapperId }
pub enum TypeKind: u8 { Ref, Fns, Intersection, AnonObjectLiteral, AnonTypeLiteral, Synth, Cond, Other }

pub struct CallSite {
    file: FileId, start: u32, end: u32,
    fn contains(target_file: FileId, pos: u32): bool { return _.file == target_file && pos >= _.start && pos <= _.end; }
}

pub struct TypeSummary {
    kind: TypeKind = .Other, is_ref_or_literal: bool = false, intersection_members: []const TypeId = [],
    first_fn_file: FileId = 0, first_fn_id: FnId = 0, has_first_fn: bool = false,
    origin_file: FileId = 0, origin_expr: ExprId = 0,
    synth_file: FileId = 0, synth_pos: u32 = 0, has_synth_decl: bool = false, mapper: MapperId = 0,
}

pub struct FilesView {
    ctx: *!? = null, first_root: ([]const u8)? = null, order: []const FileId = [], is_compile_build_flag: bool = false,
    file_name_fn: *const fn (*!?, FileId) []const u8,
    skips_type_checking_fn: *const fn (*!?, FileId) bool,
    is_leaf_fn: *const fn (*!?, FileId) bool,
}

/// True if `file` is the first root file, and no other file is checked before it.
pub fn is_checked_first(files: FilesView, file: FileId): bool {
    if (files.first_root == null) return false;
    const root = files.first_root.?;
    if (!std.mem.eql(u8, root, files.file_name_fn(files.ctx, file))) return false;
    for (it of files.order) {
        if (!files.skips_type_checking_fn(files.ctx, it)) return it == file;
    }
    return false;
}

pub struct TypeIdVec {
    ptr: ([*]TypeId)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn push(*_, item: TypeId) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(TypeId, new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn slice(): []const TypeId { return if (_.len_val == 0) [] else unsafe { _.ptr.?[0.._.len_val] }; }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub struct CreationOrderChecker {
    expected: Requested = .Errors, knows_order: bool = false, reads_type_errors: bool = true,
    visited_file_without_exports: FileId? = null, stack: []const Query = [], files: FilesView, ctx: *!? = null,
    data_fn: *const fn (*!?, TypeId) TypeSummary,
    recursion_identity_fn: *const fn (*!?, TypeId) u64,
    recursion_identity_target_fn: *const fn (*!?, TypeId) TypeSummary,
    recursion_identity_family_fn: *const fn (*!?, TypeId) u64,
    has_matching_identity_fn: *const fn (*!?, TypeId, u64) bool,
    is_built_from_fn: *const fn (*!?, TypeId, TypeId) bool,
    nesting_ge_fn: *const fn (*!?, TypeId, TypeId) bool,
    object_flags_fn: *const fn (*!?, TypeId) u32,
    creation_fn: *const fn (*!?, TypeId) CreationRecord?,
    mentions_file_fn: *const fn (*!?, TypeId, FileId) bool,
    reports_semantic_errors_fn: *const fn (*!?, FileId) bool,
    note_encounter_fn: *const fn (*!?, FileId, u32, u32, u64) void,
    call_span_fn: *const fn (*!?, FileId, ExprId) CallSite,
    fn_start_fn: *const fn (*!?, FileId, FnId) u32,
    expr_pos_fn: *const fn (*!?, FileId, ExprId) u32,
    type_parts_fn: *const fn (*!?, TypeId) []const TypeId,
    sig_decl_fn: *const fn (*!?, SigId) SigDeclInfo?,
    sig_params_fn: *const fn (*!?, SigId, usize) []const SigParamInfo,
    sig_this_fn: *const fn (*!?, SigId) TypeId?,
    fn_has_ret_fn: *const fn (*!?, FileId, FnId) bool,
    sig_return_fn: *const fn (*!?, SigId) TypeId,
    constraint_fn: *const fn (*!?, TypeId) TypeId?,
    default_param_fn: *const fn (*!?, TypeId) TypeId?,
    deferred_fn: *const fn (*!?, TypeId) FileMapper?,
    mapping_fn: *const fn (*!?, MapperId) []const MappingPair,

    fn is_asked_in_any_order(): bool { return _.expected == .Types || _.files.is_compile_build_flag; }

    fn recurrence(*_, stk: []const StackEntry): Recurrence {
        let best: Recurrence = .Descends;
        let at: usize = 1;
        while (at < stk.len) : (at += 1) best = Recurrence.max(best, _.recurrence_of(stk[at].ty, stk[0..at + 1]));
        return best;
    }

    fn recurrence_of(*_, part: TypeId, path: []const StackEntry): Recurrence {
        const target = _.recursion_identity_target_fn(_.ctx, part);
        if (target.kind == .Intersection) {
            let best: Recurrence = .Descends;
            for (member of target.intersection_members) best = Recurrence.max(best, _.recurrence_of(member, path));
            return best;
        }
        const last = path.len - 1;
        const prev_opt = _.previous_occurrence(part, path[0..last]);
        if (prev_opt == null) return .Descends;
        const previous = prev_opt.?;
        if (previous == path[last].ty) return .Repeats;
        let i: usize = path.len;
        while (i > 0) {
            i -= 1;
            if (path[i].ty == previous) break;
            if (_.is_built_from_fn(_.ctx, previous, path[i].ty)) return .Descends;
        }
        return .Grows;
    }

    fn trusts_estimate(*_, inf: InferenceInfo): bool {
        let last_call: CallQuery? = null;
        let i: usize = _.stack.len;
        while (i > 0) {
            i -= 1;
            switch (_.stack[i]) { .Call cq => { last_call = cq; break; }, .Other => {} }
        }
        let is_in_first_file = false;
        if (cq := last_call) is_in_first_file = _.reads_type_errors && is_checked_first(_.files, cq.file);
        if (_.knows_order || (inf.is_of_call && is_in_first_file)) {
            if (cq := last_call) {
                if (!_.knows_order) {
                    const span = _.call_span_fn(_.ctx, cq.file, cq.expr);
                    _.note_encounter_fn(_.ctx, cq.file, span.start, span.end, @intCast(inf.source_stack.len));
                }
            }
            return true;
        }
        if (inf.sig == null) return false;
        let at: usize = 2;
        while (at < inf.source_stack.len && at < inf.target_stack.len) : (at += 1) {
            const inner = inf.source_stack[at].ty;
            const summary = _.data_fn(_.ctx, inner);
            if (!summary.is_ref_or_literal) continue;
            if (_.recursion_identity_fn(_.ctx, inner) != _.recursion_identity_family_fn(_.ctx, inf.target_stack[at].ty)) continue;
            if (outer := _.previous_occurrence(inner, inf.source_stack[0..at])) {
                if (_.has_function_or_literal(outer) && summary.kind == .Ref && _.nesting_ge_fn(_.ctx, inner, outer)) return true;
            }
        }
        return false;
    }

    fn previous_occurrence(*_, t: TypeId, stk: []const StackEntry): TypeId? {
        const identity = _.recursion_identity_fn(_.ctx, t);
        let i: usize = stk.len;
        while (i > 0) {
            i -= 1;
            if (_.has_matching_identity_fn(_.ctx, stk[i].ty, identity)) return stk[i].ty;
        }
        return null;
    }

    fn is_last_newer_for_certain(*_, stk: []const StackEntry): bool? {
        if (stk.len == 0) return null;
        const t = stk[stk.len - 1].ty;
        const below = stk[0..stk.len - 1];
        if ((_.visited_file_without_exports == null && !_.has_creation(t)) || _.knows_order || _.is_asked_in_any_order()) return null;
        return _.is_newer_by_part(t, t, below);
    }

    fn is_newer_by_part(*_, t: TypeId, part: TypeId, below: []const StackEntry): bool? {
        const target = _.recursion_identity_target_fn(_.ctx, part);
        if (target.kind == .Fns) return null;
        if (target.kind == .Intersection) {
            let is_newer: bool? = false;
            for (member of target.intersection_members) {
                if (res := _.is_newer_by_part(t, member, below)) { if (res) return true; } else is_newer = null;
            }
            return is_newer;
        }
        if (last := _.previous_occurrence(part, below)) {
            if (in_file := _.is_created_after_in_file(t, last)) return in_file;
            return _.is_created_after_in_call(t, last);
        }
        return false;
    }

    fn is_created_after_in_file(t: TypeId, last: TypeId): bool? {
        if (_.visited_file_without_exports == null) return null;
        const file = _.visited_file_without_exports.?;
        let num_t: u32 = 0;
        let num_last: u32 = 0;
        if (_.files.is_leaf_fn(_.files.ctx, file)) {
            if ((t & TYPE_LOCAL_BIT) == 0 || (last & TYPE_LOCAL_BIT) == 0) return null;
            num_t = t; num_last = last;
        } else {
            const ct = _.creation_fn(_.ctx, t);
            const cl = _.creation_fn(_.ctx, last);
            if (ct == null || cl == null) return null;
            num_t = ct.?.number; num_last = cl.?.number;
        }
        if (_.mentions_file_fn(_.ctx, t, file) && _.mentions_file_fn(_.ctx, last, file)) return num_t >= num_last;
        return null;
    }

    fn has_creation(t: TypeId): bool { return _.has_function_or_literal(t) && _.data_fn(_.ctx, t).is_ref_or_literal; }
    fn has_function_or_literal(t: TypeId): bool { return (_.object_flags_fn(_.ctx, t) & FLAG_HAS_FUNCTION_OR_LITERAL) != 0; }

    fn is_written_in_call(part: TypeId, call: CallSite): bool {
        const d = _.data_fn(_.ctx, part);
        return switch (d.kind) {
            .Fns => d.has_first_fn && d.first_fn_file == call.file && call.contains(d.first_fn_file, _.fn_start_fn(_.ctx, d.first_fn_file, d.first_fn_id)),
            .AnonObjectLiteral => d.origin_file == call.file && call.contains(d.origin_file, _.expr_pos_fn(_.ctx, d.origin_file, d.origin_expr)),
            .Synth => d.has_synth_decl && call.contains(d.synth_file, d.synth_pos),
            else => false,
        };
    }

    fn is_part_of_call(whole: TypeId, call: CallSite): bool {
        if (_.is_written_in_call(whole, call)) return true;
        if (!_.has_function_or_literal(whole)) return false;
        for (part of _.type_parts_fn(_.ctx, whole)) if (_.is_part_of_call(part, call)) return true;
        return false;
    }

    fn is_created_after_in_call(t: TypeId, last: TypeId): bool? {
        if (!_.has_creation(t) || !_.has_creation(last)) return null;
        const last_opt = _.creation_fn(_.ctx, last);
        const t_opt = _.creation_fn(_.ctx, t);
        if (last_opt == null || t_opt == null) return null;
        if (_.is_part_of_call(t, last_opt.?.call) && _.is_part_of_call(last, last_opt.?.call)) return t_opt.?.number >= last_opt.?.number;
        return null;
    }

    fn is_or_is_built_from(*_, whole: TypeId, part: TypeId): bool { return whole == part || _.is_built_from_fn(_.ctx, whole, part); }

    fn is_left_to_inference(*_, path: []const StackEntry, target: TypeId, type_params: []const TypeId, signature: SigId?): bool {
        if (path.len == 0) return false;
        const t = path[path.len - 1].ty;
        let mentioned = TypeIdVec{};
        for (param of type_params) {
            if (_.is_built_from_fn(_.ctx, t, param)) mentioned.push(param);
        }
        if (mentioned.len_val == 0 || _.has_checked_type_node(target, mentioned.slice())) return false;
        if (signature == null) return true;
        const sig_id = signature.?;
        const decl_opt = _.sig_decl_fn(_.ctx, sig_id);
        if (decl_opt == null) return false;
        const decl = decl_opt.?;
        const all_params = _.sig_params_fn(_.ctx, sig_id, 0);
        let required: usize = 0;
        while (required < all_params.len && !all_params[required].optional) : (required += 1) {}
        const params = _.sig_params_fn(_.ctx, sig_id, required);
        let i: usize = 0;
        while (i < params.len) : (i += 1) {
            if ((i < required || params[i].rest) && _.is_or_is_built_from(params[i].ty, t)) return false;
        }
        let target_at: usize? = null;
        i = 0;
        while (i < params.len) : (i += 1) {
            if (_.is_or_is_built_from(params[i].ty, target)) { target_at = i; break; }
        }
        if (target_at == null) return false;
        const at = target_at.?;
        let earlier = TypeIdVec{};
        i = 0;
        while (i < at) : (i += 1) { earlier.push(params[i].ty); }
        if (this_ty := _.sig_this_fn(_.ctx, sig_id)) earlier.push(this_ty);
        const returned: TypeId? = if (_.fn_has_ret_fn(_.ctx, decl.file, decl.func)) _.sig_return_fn(_.ctx, sig_id) else null;
        if (at + 1 != required) {
            if (ret_ty := returned) { earlier.push(ret_ty); } else return false;
        }
        for (param of type_params) {
            if (c := _.constraint_fn(_.ctx, param)) earlier.push(c);
            if (d := _.default_param_fn(_.ctx, param)) earlier.push(d);
        }
        const m_slice = mentioned.slice();
        for (ty of earlier.slice()) {
            let all_built = true;
            for (m of m_slice) {
                if (!_.is_built_from_fn(_.ctx, ty, m)) { all_built = false; break; }
            }
            if (all_built) return false;
        }
        if (ret_ty := returned) {
            for (entry of path) {
                if (_.is_or_is_built_from(ret_ty, entry.ty)) return false;
            }
        }
        return true;
    }

    fn is_checked_node(part: TypeId, type_params: []const TypeId): bool {
        const d = _.data_fn(_.ctx, part);
        let fm: FileMapper? = null;
        switch (d.kind) {
            .Fns => { if (d.has_first_fn) fm = FileMapper{ file: d.first_fn_file, mapper: d.mapper }; },
            .AnonTypeLiteral, .Cond => { fm = FileMapper{ file: d.origin_file, mapper: d.mapper }; },
            else => { fm = _.deferred_fn(_.ctx, part); },
        }
        if (fm == null) return false;
        const info = fm.?;
        if (!_.reports_semantic_errors_fn(_.ctx, info.file)) return false;
        for (pair of _.mapping_fn(_.ctx, info.mapper)) {
            if (pair.src == pair.dst) {
                for (tp of type_params) { if (tp == pair.src) return true; }
            }
        }
        return false;
    }

    fn has_checked_type_node(target: TypeId, type_params: []const TypeId): bool {
        if (_.is_checked_node(target, type_params)) return true;
        for (part of _.type_parts_fn(_.ctx, target)) {
            if (_.has_checked_type_node(part, type_params)) return true;
        }
        return false;
    }
}
