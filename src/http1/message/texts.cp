// Source: bun-v1.5.0 src/http1/message/texts.rs | Eco: standalone
import std from "std";
import bun from "bun";

/// How many fields are kept before they have to be taken.
pub const MAX_FIELDS: usize = 31;
const MAX_RANGES: usize = 2 * MAX_FIELDS;

pub struct SpanRange {
    start: usize = 0,
    end: usize = 0,

    fn isEmpty(): bool { return _.start >= _.end; }
}

pub struct FieldPair {
    name: []const u8,
    value: []const u8,
}

/// Owned byte buffer with RAII destructor isolating allocator calls in `unsafe {}`.
struct SavedBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): SavedBuf { return SavedBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
            while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
            unsafe {
                const buf = if (_.cap_val == 0)
                    bun.handleOom(bun.default_allocator.alloc(u8, new_cap))
                else
                    bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { @memcpy(_.ptr[_.len_val..needed], data); }
        _.len_val = needed;
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Texts {
    /// The URL or the status text.
    first_range: SpanRange = SpanRange{},
    names_and_values: [MAX_RANGES]SpanRange = undefined,
    nv_len: usize = 0,
    /// So many texts are in `saved`, in order. The others are in the current read.
    saved_count: usize = 0,
    saved: SavedBuf = SavedBuf.init(),

    static fn init(): Texts { return Texts{}; }
    @inline fn clear(*_) {
        _.clearFirst();
        _.nv_len = 0;
        if (_.saved_count > 0) { _.saved_count = 0; _.saved.~init(); }
    }
    @inline fn clearFirst(*_) { _.first_range = SpanRange{}; }
    @inline fn clearFields(*_) {
        _.nv_len = 0;
        if (_.saved_count > 1) { _.saved_count = 1; _.saved.truncate(_.first_range.end); }
    }
    @inline fn lastIsName(): bool { return (_.nv_len & 1) != 0; }
    @inline fn fieldCount(): usize { return _.nv_len / 2; }

    /// Adds a name or a value, if there is room.
    @inline fn push(*_, text: SpanRange): bool {
        if (_.nv_len >= MAX_RANGES) return false;
        _.names_and_values[_.nv_len] = text;
        _.nv_len += 1;
        return true;
    }

    /// Appends to the last text, which is empty or saved.
    @inline fn extend(*_, input: []const u8, text: SpanRange) {
        const is_saved = _.saved_count > _.nv_len;
        if (is_saved) {
            const bytes = sliceRange(input, text);
            _.saved.appendSlice(bytes);
            if (_.nv_len > 0) {
                _.names_and_values[_.nv_len - 1].end = _.saved.len();
            } else {
                _.first_range.end = _.saved.len();
            }
        } else {
            if (_.nv_len > 0) {
                _.names_and_values[_.nv_len - 1] = text;
            } else {
                _.first_range = text;
            }
        }
    }

    /// Copies what is still in `input`.
    @inline fn save(*_, input: []const u8) {
        const last_r = if (_.nv_len > 0) _.names_and_values[_.nv_len - 1] else _.first_range;
        const extra: usize = if (!last_r.isEmpty()) 1 else 0;
        const count = _.nv_len + extra;
        if (_.saved_count < count) {
            _.saveUntil(input, count);
        }
    }

    fn saveUntil(*_, input: []const u8, count: usize) {
        let idx = _.saved_count;
        while (idx < count) : (idx += 1) {
            if (idx == 0) {
                const bytes = sliceRange(input, _.first_range);
                _.first_range.start = _.saved.len();
                _.saved.appendSlice(bytes);
                _.first_range.end = _.saved.len();
            } else {
                const nv_i = idx - 1;
                const bytes = sliceRange(input, _.names_and_values[nv_i]);
                _.names_and_values[nv_i].start = _.saved.len();
                _.saved.appendSlice(bytes);
                _.names_and_values[nv_i].end = _.saved.len();
            }
        }
        _.saved_count = count;
    }

    @inline fn get(input: []const u8, index: usize, text: SpanRange): []const u8 {
        if (index < _.saved_count) return sliceRange(_.saved.slice(), text);
        return sliceRange(input, text);
    }

    @inline fn first(input: []const u8): []const u8 {
        return _.get(input, 0, _.first_range);
    }

    @inline fn last(input: []const u8): []const u8 {
        const last_r = if (_.nv_len > 0) _.names_and_values[_.nv_len - 1] else _.first_range;
        return _.get(input, _.nv_len, last_r);
    }

    @inline fn fieldAt(input: []const u8, i: usize): FieldPair {
        return FieldPair{
            name: _.get(input, 2 * i + 1, _.names_and_values[2 * i]),
            value: _.get(input, 2 * i + 2, _.names_and_values[2 * i + 1]),
        };
    }

    ~init() {
        _.saved.~init();
    }
}

fn sliceRange(src: []const u8, r: SpanRange): []const u8 {
    if (r.start <= r.end && r.end <= src.len) return src[r.start..r.end];
    return "";
}
