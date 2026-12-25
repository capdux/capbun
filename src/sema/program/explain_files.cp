// Source: bun-v1.5.0 src/sema/program/explain_files.rs | Eco: standalone
//! `Program.ExplainFiles`: formats the lines printed by `--explainFiles`.

pub type FileId = u32;
pub struct Reference { from_file: FileId = 0, start: u32 = 0, end: u32 = 0, is_synthetic: bool = false }
pub union(enum) IncludeReason { Reference: Reference, Other }
pub struct Visit { order: u32 = 0, reason: IncludeReason = .Other }
pub struct ModuleInfo { file_name: []const u8 = "", has_retained_text: bool = false, is_lib: bool = false }
pub struct PackageCopy { name: []const u8 = "", target: FileId = 0 }

pub struct LineBuffer {
    ptr: ([*][]const u8)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): LineBuffer { return LineBuffer{}; }

    fn push(*_, line: []const u8) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc([]const u8, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = line; }
        _.len += 1;
    }

    fn items(): []const []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

pub type OptBytes = ([]const u8)?;
pub const ReasonsOfFn = *const fn (*!?, FileId, []const u8) []const Visit;
pub const HostReadFn = *const fn (*!?, []const u8) OptBytes;
pub const FormatReasonFn = *const fn (*!?, Visit, OptBytes) []const u8;
pub const ExplainRedirectFn = *const fn (*!?, FileId, []const u8, *LineBuffer) void;
pub const ToRelativeFn = *const fn (*!?, []const u8) []const u8;

pub struct ExplainFilesView {
    ctx: *!? = null,
    modules: []const ModuleInfo = [],
    order: []const FileId = [],
    package_copies: []const PackageCopy = [],
    reasons_of_fn: ReasonsOfFn,
    host_read_fn: HostReadFn,
    format_reason_fn: FormatReasonFn,
    explain_redirect_fn: ExplainRedirectFn,
    to_relative_fn: ToRelativeFn,

    fn textRead(r: Reference): ([]const u8)? {
        const idx: usize = @intCast(r.from_file);
        if (idx >= _.modules.len) return null;
        const src_mod = _.modules[idx];
        if (r.is_synthetic || src_mod.has_retained_text) return null;
        const text = _.host_read_fn(_.ctx, src_mod.file_name) ?? return null;
        const s: usize = @intCast(r.start);
        const e: usize = @intCast(r.end);
        return if (s <= e && e <= text.len) text[s..e] else null;
    }

    fn explainOne(lines: *LineBuffer, name: []const u8, file: FileId) {
        lines.push(_.to_relative_fn(_.ctx, name));
        for (visit of _.reasons_of_fn(_.ctx, file, name)) {
            let override_text: ([]const u8)? = null;
            switch (visit.reason) {
                .Reference r => override_text = _.textRead(r),
                .Other => {},
            }
            lines.push(_.format_reason_fn(_.ctx, visit, override_text));
        }
        _.explain_redirect_fn(_.ctx, file, name, lines);
    }

    fn explainFiles(): LineBuffer {
        let lines = LineBuffer.init();
        const mod_count = _.modules.len;
        let first_ptr: ([*]Visit?)? = null;
        if (mod_count > 0) {
            unsafe {
                let mem = std.heap.c_allocator.alloc(Visit?, mod_count) catch @panic("OOM");
                first_ptr = mem.ptr;
                let i: usize = 0;
                while (i < mod_count) : (i += 1) {
                    const vs = _.reasons_of_fn(_.ctx, @as(FileId, @intCast(i)), _.modules[i].file_name);
                    mem[i] = if (vs.len > 0) vs[0] else null;
                }
            }
        }
        defer { if (p := first_ptr) unsafe { std.heap.c_allocator.free(p[0..mod_count]); } }
        let libs: usize = 0;
        for (f of _.order) { if (_.modules[@as(usize, @intCast(f))].is_lib) libs += 1; }
        let src_idx: usize = 0;
        let files_explained: usize = 0;
        let unfin_ptr: ([*]FileId)? = null;
        let unfin_cap: usize = 0;
        defer { if (p := unfin_ptr) unsafe { std.heap.c_allocator.free(p[0..unfin_cap]); } }
        let redirects: usize = 0;
        while (redirects < _.package_copies.len) : (redirects += 1) {
            const copy = _.package_copies[redirects];
            const vs = _.reasons_of_fn(_.ctx, copy.target, copy.name);
            if (vs.len == 0) continue;
            const visit = vs[0];
            let unfin_len: usize = 0;
            let by: Visit? = visit;
            while (cur := by) {
                switch (cur.reason) {
                    .Reference r => {
                        if (unfin_len == unfin_cap) {
                            const nc: usize = if (unfin_cap == 0) 8 else unfin_cap * 2;
                            unsafe {
                                const mem = if (unfin_cap == 0) std.heap.c_allocator.alloc(FileId, nc) catch @panic("OOM")
                                    else std.heap.c_allocator.realloc(unfin_ptr.?[0..unfin_cap], nc) catch @panic("OOM");
                                unfin_ptr = mem.ptr;
                                unfin_cap = mem.len;
                            }
                        }
                        unsafe { unfin_ptr.?[unfin_len] = r.from_file; }
                        unfin_len += 1;
                        const fi: usize = @intCast(r.from_file);
                        by = if (fi < mod_count) unsafe { first_ptr.?[fi] } else null;
                    },
                    .Other => by = null,
                }
            }
            let added: usize = 0;
            let k = libs;
            while (k < _.order.len) : (k += 1) {
                const fid = _.order[k];
                const fv: Visit? = if (@as(usize, @intCast(fid)) < mod_count) unsafe { first_ptr.?[@as(usize, @intCast(fid))] } else null;
                if (it := fv) { if (it.order >= visit.order) break; } else break;
                let in_unfin = false;
                let u: usize = 0;
                while (u < unfin_len) : (u += 1) { if (unsafe { unfin_ptr.?[u] } == fid) { in_unfin = true; break; } }
                if (in_unfin) break;
                added += 1;
            }
            const target_index = libs + added + redirects;
            while (files_explained < target_index && src_idx < _.order.len) {
                const f = _.order[src_idx];
                src_idx += 1;
                _.explainOne(*lines, _.modules[@as(usize, @intCast(f))].file_name, f);
                files_explained += 1;
            }
            _.explainOne(*lines, copy.name, copy.target);
            files_explained += 1;
        }
        while (src_idx < _.order.len) : (src_idx += 1) {
            const f = _.order[src_idx];
            _.explainOne(*lines, _.modules[@as(usize, @intCast(f))].file_name, f);
        }
        return move lines;
    }
}
