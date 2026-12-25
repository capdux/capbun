// Source: bun-v1.5.0 src/sema/check/aot/left_out_bodies.rs | Eco: standalone
//! Tracks AOT functions and loader-owned files left out of full body type checking.

pub type FileId = u32;
pub type FnId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
    fn less_than(other: FunctionRef): bool { return if (_.file != other.file) _.file < other.file else _.function < other.function; }
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
}

pub struct RangeU32 {
    start: u32,
    end: u32,
    fn less_than(other: RangeU32): bool { return if (_.start != other.start) _.start < other.start else _.end < other.end; }
}

pub struct RangeVec {
    ptr: ([*]RangeU32!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const RangeU32 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]RangeU32 = undefined;
        return empty[0..0];
    }
    fn clear(*_) { _.len_val = 0; }
    fn push(*_, item: RangeU32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr)
                    std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(RangeU32, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn extend_from_slice(*_, items: []const RangeU32) { for (it of items) _.push(it); }
    fn sort_and_retain_outermost(*_) {
        if (_.len_val <= 1) return;
        unsafe {
            if (_.ptr != null) {
                let s = _.ptr.?[0.._.len_val];
                let i: usize = 1;
                while (i < s.len) : (i += 1) {
                    const key = s[i];
                    let j = i;
                    while (j > 0 && key.less_than(s[j - 1])) : (j -= 1) s[j] = s[j - 1];
                    s[j] = key;
                }
                let end_of_outermost: u32 = 0;
                let w: usize = 0;
                for (r of s) {
                    if (r.end > end_of_outermost) { end_of_outermost = r.end; s[w] = r; w += 1; }
                }
                _.len_val = w;
            }
        }
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct LeftOutBodies {
    fn_ptr: ([*]FunctionRef!)? = null,
    fn_len: usize = 0,
    file_ptr: ([*]FileId!)? = null,
    file_len: usize = 0,

    static fn create(functions: []const FunctionRef): LeftOutBodies {
        if (functions.len == 0) return LeftOutBodies{};
        let buf: ([*]FunctionRef!)? = null;
        let len_val: usize = 0;
        unsafe {
            let mem = std.heap.c_allocator.alloc(FunctionRef, functions.len) catch @panic("OOM");
            @memcpy(mem, functions);
            let i: usize = 1;
            while (i < mem.len) : (i += 1) {
                const key = mem[i];
                let j = i;
                while (j > 0 && key.less_than(mem[j - 1])) : (j -= 1) mem[j] = mem[j - 1];
                mem[j] = key;
            }
            let w: usize = 0;
            for (item of mem) if (w == 0 || !mem[w - 1].eql(item)) { mem[w] = item; w += 1; }
            buf = mem.ptr;
            len_val = w;
        }
        return LeftOutBodies{ fn_ptr: buf, fn_len: len_val };
    }
    fn with_files(*_, files: []const FileId): LeftOutBodies {
        let out = LeftOutBodies{ fn_ptr: _.fn_ptr, fn_len: _.fn_len };
        _.fn_ptr = null;
        _.fn_len = 0;
        if (files.len == 0) return out;
        unsafe {
            let mem = std.heap.c_allocator.alloc(FileId, files.len) catch @panic("OOM");
            @memcpy(mem, files);
            let i: usize = 1;
            while (i < mem.len) : (i += 1) {
                const key = mem[i];
                let j = i;
                while (j > 0 && key < mem[j - 1]) : (j -= 1) mem[j] = mem[j - 1];
                mem[j] = key;
            }
            let w: usize = 0;
            for (item of mem) if (w == 0 || mem[w - 1] != item) { mem[w] = item; w += 1; }
            out.file_ptr = mem.ptr;
            out.file_len = w;
        }
        return out;
    }
    fn functions_slice(): []const FunctionRef {
        if (p := _.fn_ptr) return unsafe { p[0.._.fn_len] };
        let empty: [0]FunctionRef = undefined;
        return empty[0..0];
    }
    fn files_slice(): []const FileId {
        if (p := _.file_ptr) return unsafe { p[0.._.file_len] };
        let empty: [0]FileId = undefined;
        return empty[0..0];
    }
    fn is_empty(): bool { return _.fn_len == 0 && _.file_len == 0; }
    fn contains_file(file: FileId): bool {
        const s = _.files_slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid] < file) lo = mid + 1 else if (s[mid] > file) hi = mid else return true;
        }
        return false;
    }
    fn contains(function: FunctionRef): bool {
        const s = _.functions_slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid].less_than(function)) lo = mid + 1 else if (function.less_than(s[mid])) hi = mid else return true;
        }
        return false;
    }
    fn of_file(file: FileId): []const FunctionRef {
        const s = _.functions_slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (s[mid].file < file) lo = mid + 1 else hi = mid; }
        const first = lo;
        hi = s.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (s[mid].file == file) lo = mid + 1 else hi = mid; }
        return s[first..lo];
    }
    ~init() {
        unsafe {
            if (p := _.fn_ptr) std.heap.c_allocator.free(p[0.._.fn_len]);
            if (p := _.file_ptr) std.heap.c_allocator.free(p[0.._.file_len]);
        }
        _.fn_ptr = null;
        _.fn_len = 0;
        _.file_ptr = null;
        _.file_len = 0;
    }
}

pub struct LeftOutOfCheck {
    bodies: (*const LeftOutBodies!)? = null,
    ranges: RangeVec = RangeVec{},
    files_of_loader: []const FileId = [],
    ~init() { _.ranges.~init(); }
}

pub struct LeftOutHost {
    ctx: *!? = null,
    has_decorators: *const fn (*!?, FileId) bool,
    is_member_owner: *const fn (*!?, FileId, FnId) bool,
    fn_range: *const fn (*!?, FileId, FnId) RangeU32,
}

pub struct LeftOutChecker {
    left_out: LeftOutOfCheck = LeftOutOfCheck{},
    host: LeftOutHost,

    fn set_left_out_bodies(*_, bodies: (*const LeftOutBodies!)?) {
        if (b := bodies) _.left_out.bodies = if (!b.is_empty()) b else null else _.left_out.bodies = null;
    }
    fn copy_left_out_from(*_, other: LeftOutChecker) {
        _.left_out.bodies = other.left_out.bodies;
        _.left_out.files_of_loader = other.left_out.files_of_loader;
    }
    fn set_files_left_to_loader(*_, files: []const FileId) { _.left_out.files_of_loader = files; }
    fn is_left_to_loader(file: FileId): bool {
        const s = _.left_out.files_of_loader;
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid] < file) lo = mid + 1 else if (s[mid] > file) hi = mid else return true;
        }
        return false;
    }
    fn may_have_parameters_evaluated_with_class(file: FileId, function: FnId): bool {
        return _.host.has_decorators(_.host.ctx, file) && _.host.is_member_owner(_.host.ctx, file, function);
    }
    fn is_left_out(file: FileId, function: FnId): bool {
        if (b := _.left_out.bodies) {
            return b.contains(FunctionRef{ file: file, function: function }) &&
                !_.may_have_parameters_evaluated_with_class(file, function);
        }
        return false;
    }
    fn push_left_out_functions_of(file: FileId, ranges: *RangeVec) {
        if (b := _.left_out.bodies) {
            for (it of b.of_file(file)) {
                if (!_.may_have_parameters_evaluated_with_class(file, it.function)) {
                    ranges.push(_.host.fn_range(_.host.ctx, file, it.function));
                }
            }
        }
    }
    fn find_left_out_ranges(*_, file: FileId) {
        _.left_out.ranges.clear();
        _.push_left_out_functions_of(file, &_.left_out.ranges);
        _.left_out.ranges.sort_and_retain_outermost();
    }
    fn has_left_out_functions(): bool { return _.left_out.ranges.len_val != 0; }
    fn is_in_left_out_function(position: u32): bool {
        const s = _.left_out.ranges.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (s[mid].start <= position) lo = mid + 1 else hi = mid; }
        return lo != 0 && position < s[lo - 1].end;
    }
    fn push_left_out_functions(ranges: *RangeVec) { ranges.extend_from_slice(_.left_out.ranges.slice()); }
    ~init() { _.left_out.~init(); }
}
