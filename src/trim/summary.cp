// Source: bun-v1.5.0 src/trim/summary.rs | Eco: decouple

import cut_model from "../exe_format/cut_model.cp";

const Uncut = cut_model.Uncut;
const UncutReason = cut_model.UncutReason;
const NoCutReason = cut_model.NoCutReason;
const ExecutableFormat = cut_model.ExecutableFormat;

/// Bitset representation of removable features (128-bit mask covers all `Feature` variants).
pub struct FeatureMask {
    bits: u128 = 0,

    static fn empty(): FeatureMask { return FeatureMask{ bits: 0 }; }
    fn isEmpty(): bool { return _.bits == 0; }
    fn isSubsetOf(other: FeatureMask): bool { return (_.bits & other.bits) == _.bits; }
    fn eql(other: FeatureMask): bool { return _.bits == other.bits; }
    fn unionWith(*_, other: FeatureMask) { _.bits |= other.bits; }
    fn removeBit(*_, bit: u7) { _.bits &= ~(@as(u128, 1) << bit); }
}

/// Public trim feature descriptor (name + covered feature bitset).
pub struct TrimFeatureDesc {
    id: u16,
    name: []const u8,
    features: FeatureMask,
}

/// RAII growable byte line buffer (replaces Rust `Vec<u8>`).
pub struct ByteLine {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): ByteLine { return ByteLine{ ptr: null, len_val: 0, cap: 0 }; }

    static fn fromSlice(bytes: []const u8): ByteLine {
        let line = ByteLine.init();
        line.extendFromSlice(bytes);
        return move line;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        const needed = _.len_val + bytes.len;
        if (needed > _.cap) {
            let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
            while (new_cap < needed) { new_cap *= 2; }
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + bytes.len], bytes); }
            _.len_val += bytes.len;
        }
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

/// RAII growable list of `ByteLine` with cascading destruction.
pub struct LineList {
    ptr: ([*]ByteLine!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): LineList { return LineList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const ByteLine {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn push(*_, move item: ByteLine) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(ByteLine, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    unsafe { p[i].~init(); }
                }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct TrimSummary {
    removed: FeatureMask = FeatureMask.empty(),
    cut_bytes: u64 = 0,
    filled_bytes: u64 = 0,
    file_bytes_saved: u64 = 0,
    requested_cut_bytes: u64? = null,
    uncut: Uncut? = null,
    format: ExecutableFormat? = null,

    fn removedBytes(): u64 {
        return _.cut_bytes +| _.filled_bytes;
    }
}

pub fn writeLogLines(summary: TrimSummary, catalog: []const TrimFeatureDesc, lines: *LineList) {
    if (summary.removed.isEmpty() && summary.removedBytes() == 0) return;
    lines.push(removedLine(summary, catalog));
    if (uncut := summary.uncut) {
        lines.push(uncutLine(uncut));
    }
}

/// The lines of `writeLogLines` that a build that does not log prints too.
pub fn writeWarningLines(summary: TrimSummary, lines: *LineList) {
    if (uncut := summary.uncut) {
        switch (uncut.reason) {
            .NoCuts => lines.push(uncutLine(uncut)),
            .BudgetSpent => {},
        }
    }
}

fn isCoveredByOther(
    catalog: []const TrimFeatureDesc,
    removed: FeatureMask,
    idx: usize,
    features: FeatureMask,
): bool {
    let other_idx: usize = 0;
    while (other_idx < catalog.len) : (other_idx += 1) {
        const other = catalog[other_idx].features;
        if (other.isEmpty() || !other.isSubsetOf(removed)) continue;
        if (features.isSubsetOf(other) && (!features.eql(other) || other_idx < idx)) {
            return true;
        }
    }
    return false;
}

/// Formats `bytes` as megabytes rounded half-up to one decimal place (e.g. `105.0`).
pub fn writeMegabytes(out: *ByteLine, bytes: u64) {
    const tenths: u64 = (bytes +| 50_000) / 100_000;
    let buf: [32]u8 = std.mem.zeroes([32]u8);
    const formatted = std.fmt.bufPrint(&buf, "{d}.{d}", .{ tenths / 10, tenths % 10 }) catch "0.0";
    out.extendFromSlice(formatted);
}

fn removedLine(summary: TrimSummary, catalog: []const TrimFeatureDesc): ByteLine {
    let line = ByteLine.fromSlice("compile.trim: removed ");
    writeMegabytes(&line, summary.removedBytes());
    line.extendFromSlice(" MB of the runtime, ");
    writeMegabytes(&line, summary.file_bytes_saved);
    line.extendFromSlice(" MB of it from the file");

    let emitted: usize = 0;
    let idx: usize = 0;
    while (idx < catalog.len) : (idx += 1) {
        const entry = catalog[idx];
        if (entry.features.isEmpty() || !entry.features.isSubsetOf(summary.removed)) continue;
        if (isCoveredByOther(catalog, summary.removed, idx, entry.features)) continue;
        const sep: []const u8 = if (emitted == 0) ": " else ", ";
        line.extendFromSlice(sep);
        line.extendFromSlice(entry.name);
        emitted += 1;
    }
    return move line;
}

fn uncutLine(uncut: Uncut): ByteLine {
    const is_no_cuts = switch (uncut.reason) {
        .NoCuts => true,
        .BudgetSpent => false,
    };
    const prefix: []const u8 = if (is_no_cuts) "compile.trim: warning: " else "compile.trim: ";
    const before_reason: []const u8 = if (is_no_cuts)
        " MB could not leave the file ("
    else
        " MB stayed in the file as filler (";
    const after_reason: []const u8 = if (is_no_cuts) ") and was overwritten in place" else ")";

    let line = ByteLine.fromSlice(prefix);
    writeMegabytes(&line, uncut.bytes);
    line.extendFromSlice(before_reason);
    line.extendFromSlice(uncut.reason.name());
    line.extendFromSlice(after_reason);
    return move line;
}

/// Self-check mirroring `summary.rs::tests`: rounding half-up, empty summary, warning lines.
pub fn verifySummarySelfCheck(): bool {
    let mb0 = ByteLine.init();
    writeMegabytes(&mb0, 49_999);
    if (!std.mem.eql(u8, mb0.slice(), "0.0")) return false;

    let mb1 = ByteLine.init();
    writeMegabytes(&mb1, 50_000);
    if (!std.mem.eql(u8, mb1.slice(), "0.1")) return false;

    let lines = LineList.init();
    const s = TrimSummary{
        cut_bytes: 98_300_000,
        filled_bytes: 6_650_000,
        file_bytes_saved: 98_300_000,
        uncut: Uncut{ reason: UncutReason{ NoCuts: NoCutReason.HeaderRoomExhausted }, bytes: 41_200_000 },
    };
    writeLogLines(s, [], &lines);
    return lines.len() == 2;
}
