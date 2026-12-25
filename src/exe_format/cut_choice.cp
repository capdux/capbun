// Source: bun-v1.5.0 src/exe_format/cut_choice.rs | Eco: standalone
//! Optimal cut selection and fill computation for executable trimming.
import * as cut_model from "./cut_model.cp";

pub const AddressRange = cut_model.AddressRange;
pub const Contents = cut_model.Contents;
pub const CutCapacity = cut_model.CutCapacity;
pub const CutModel = cut_model.CutModel;
pub const CutPlan = cut_model.CutPlan;
pub const EndSavings = cut_model.EndSavings;
pub const ExecutableFormat = cut_model.ExecutableFormat;
pub const Fill = cut_model.Fill;
pub const NoCutReason = cut_model.NoCutReason;
pub const OwnedList = cut_model.OwnedList;
pub const RemovableBytes = cut_model.RemovableBytes;
pub const SlotCosts = cut_model.SlotCosts;
pub const Uncut = cut_model.Uncut;
pub const UncutReason = cut_model.UncutReason;

struct PricedCut {
    range: AddressRange,
    slots: isize,
}

fn isPowerOfTwo(v: u64): bool {
    return v != 0 && (v & (v - 1)) == 0;
}

fn sortRangesByStart(list: *OwnedList<AddressRange>) {
    if (list.len_val <= 1) return;
    let items = unsafe { list.ptr[0..list.len_val] };
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].start > key.start) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn sortCandidatesByLenDescStartAsc(list: *OwnedList<AddressRange>) {
    if (list.len_val <= 1) return;
    let items = unsafe { list.ptr[0..list.len_val] };
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const key_len = key.len();
        let j = i;
        while (j > 0) : (j -= 1) {
            const prev = items[j - 1];
            const prev_len = prev.len();
            const should_swap = (prev_len < key_len) || (prev_len == key_len && prev.start > key.start);
            if (!should_swap) break;
            items[j] = prev;
        }
        items[j] = key;
    }
}

fn pricedComesAfter(a: PricedCut, b: PricedCut): bool {
    const a_slots_u: u128 = @intCast(a.slots);
    const b_slots_u: u128 = @intCast(b.slots);
    const lhs: u128 = @as(u128, b.range.len()) * a_slots_u;
    const rhs: u128 = @as(u128, a.range.len()) * b_slots_u;
    if (lhs != rhs) return lhs > rhs;
    return a.range.start > b.range.start;
}

fn sortPricedByBytesPerSlotDesc(list: *OwnedList<PricedCut>) {
    if (list.len_val <= 1) return;
    let items = unsafe { list.ptr[0..list.len_val] };
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && pricedComesAfter(items[j - 1], key)) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

pub fn chooseCuts(model: CutModel, removable: []const RemovableBytes): CutPlan {
    const runs = findRuns(removable);
    const alignment = model.alignment;
    if (!isPowerOfTwo(alignment)) {
        let bytes: u64 = 0;
        for (run of runs.slice()) { bytes += run.len(); }
        return planWithoutCuts(removable, .HeadersUnreadable, bytes);
    }
    let max_cuts: usize = 0;
    switch (model.capacity) {
        .Cuts count => { max_cuts = count; },
        .NoCuts reason => {
            let bytes: u64 = 0;
            for (run of runs.slice()) {
                if (cand := alignInward(run, alignment)) {
                    bytes += cand.len();
                }
            }
            return planWithoutCuts(removable, reason, bytes);
        },
    }

    const pieces = clipToSpans(runs.slice(), model.cuttable_spans.slice());
    let cuts = OwnedList<AddressRange>.init();
    for (piece of pieces.slice()) {
        if (cand := alignInward(piece, alignment)) {
            if (leavesOnePiece(cand, model.spans_cut_only_at_end.slice())) {
                cuts.append(cand);
            }
        }
    }

    let over_budget = OwnedList<AddressRange>.init();
    if (model.slot_costs == null) {
        sortCandidatesByLenDescStartAsc(&cuts);
        const keep = @min(max_cuts, cuts.len());
        let idx = keep;
        while (idx < cuts.len()) : (idx += 1) {
            over_budget.append(cuts.slice()[idx]);
        }
        cuts.len_val = keep;
    } else {
        over_budget = takeWhatSlotsPayFor(model, &cuts);
    }

    let uncut: Uncut? = null;
    if (over_budget.len() > 0) {
        let uncut_bytes: u64 = 0;
        for (cand of over_budget.slice()) { uncut_bytes += cand.len(); }
        uncut = Uncut{ reason: UncutReason{ BudgetSpent: undefined }, bytes: uncut_bytes };
    }

    sortRangesByStart(&cuts);
    const fills = computeFills(removable, cuts.slice());
    return CutPlan{ cuts: move cuts, fills: move fills, uncut: uncut };
}

/// Leaves in `cuts` what the free slots pay for, the most bytes for a slot first, and returns the rest.
fn takeWhatSlotsPayFor(model: CutModel, cuts: *OwnedList<AddressRange>): OwnedList<AddressRange> {
    let priced = OwnedList<PricedCut>.init();
    let free_slots = model.freeSlots();
    let kept = OwnedList<AddressRange>.init();
    for (cut of cuts.slice()) {
        const slots = model.slotsFor(cut);
        if (slots <= 0) {
            free_slots -= slots;
            kept.append(cut);
        } else {
            priced.append(PricedCut{ range: cut, slots: slots });
        }
    }
    sortPricedByBytesPerSlotDesc(&priced);

    let over_budget = OwnedList<AddressRange>.init();
    for (entry of priced.slice()) {
        if (entry.slots <= free_slots) {
            free_slots -= entry.slots;
            kept.append(entry.range);
        } else {
            over_budget.append(entry.range);
        }
    }
    cuts.len_val = 0;
    for (k of kept.slice()) { cuts.append(k); }
    return move over_budget;
}

fn planWithoutCuts(removable: []const RemovableBytes, reason: NoCutReason, bytes: u64): CutPlan {
    let empty_cuts: [0]AddressRange = undefined;
    const fills = computeFills(removable, empty_cuts[0..0]);
    const uncut: Uncut? = if (bytes > 0)
        Uncut{ reason: UncutReason{ NoCuts: reason }, bytes: bytes }
    else
        null;
    return CutPlan{
        cuts: OwnedList<AddressRange>.init(),
        fills: move fills,
        uncut: uncut,
    };
}

fn findRuns(removable: []const RemovableBytes): OwnedList<AddressRange> {
    let runs = OwnedList<AddressRange>.init();
    let open_run: AddressRange? = null;
    for (element of removable) {
        if (!element.can_be_cut) {
            if (r := open_run) {
                runs.append(r);
                open_run = null;
            }
            continue;
        }
        const rng = element.range;
        if (r := open_run) {
            if (r.end == rng.start) {
                open_run = AddressRange{ start: r.start, end: rng.end };
            } else {
                runs.append(r);
                open_run = rng;
            }
        } else {
            open_run = rng;
        }
    }
    if (r := open_run) { runs.append(r); }
    return move runs;
}

fn clipToSpans(runs: []const AddressRange, spans: []const AddressRange): OwnedList<AddressRange> {
    let pieces = OwnedList<AddressRange>.init();
    let next_span: usize = 0;
    for (run of runs) {
        while (next_span < spans.len) {
            const span = spans[next_span];
            if (span.start >= run.end) break;
            const start = @max(run.start, span.start);
            const end = @min(run.end, span.end);
            if (start < end) {
                pieces.append(AddressRange{ start: start, end: end });
            }
            if (span.end > run.end) break;
            next_span += 1;
        }
    }
    return move pieces;
}

fn leavesOnePiece(candidate: AddressRange, spans_cut_only_at_end: []const AddressRange): bool {
    for (span of spans_cut_only_at_end) {
        if (span.contains(candidate) && candidate.end != span.end) return false;
    }
    return true;
}

fn alignInward(run: AddressRange, alignment: u64): AddressRange? {
    const mask = alignment - 1;
    const sum = @addWithOverflow(run.start, mask);
    if (sum[1] != 0) return null;
    const start = sum[0] & ~mask;
    const end = run.end & ~mask;
    return if (start < end) AddressRange{ start: start, end: end } else null;
}

fn computeFills(removable: []const RemovableBytes, cuts: []const AddressRange): OwnedList<Fill> {
    let fills = OwnedList<Fill>.init();
    let next_cut: usize = 0;
    for (element of removable) {
        const end = element.range.end;
        let start = element.range.start;
        while (next_cut < cuts.len) {
            const cut = cuts[next_cut];
            if (cut.start >= end) break;
            if (element.can_be_filled && start < cut.start) {
                fills.append(Fill{ range: AddressRange{ start: start, end: cut.start }, contents: element.contents });
            }
            start = @max(start, cut.end);
            if (cut.end > end) break;
            next_cut += 1;
        }
        if (element.can_be_filled && start < end) {
            fills.append(Fill{ range: AddressRange{ start: start, end: end }, contents: element.contents });
        }
    }
    return move fills;
}

// ── Self-Test & Property Verification Suite ───────────────────────────────

const TEST_PAGE: u64 = 4096;

struct TestLimits {
    alignment: u64,
    max_cuts: usize,
}

const TEST_LIMITS: TestLimits = TestLimits{ alignment: TEST_PAGE, max_cuts: 16 };

fn makeRange(start: u64, end: u64): AddressRange {
    return AddressRange{ start: start, end: end };
}

fn cuttable(start: u64, end: u64, contents: Contents): RemovableBytes {
    return RemovableBytes{ range: makeRange(start, end), contents: contents, can_be_cut: true, can_be_filled: true };
}

fn fillOnly(start: u64, end: u64): RemovableBytes {
    return RemovableBytes{ range: makeRange(start, end), contents: .Data, can_be_cut: false, can_be_filled: true };
}

fn cutOnly(start: u64, end: u64): RemovableBytes {
    return RemovableBytes{ range: makeRange(start, end), contents: .Data, can_be_cut: true, can_be_filled: false };
}

fn makeFill(start: u64, end: u64, contents: Contents): Fill {
    return Fill{ range: makeRange(start, end), contents: contents };
}

fn rangeEql(a: AddressRange, b: AddressRange): bool {
    return a.start == b.start && a.end == b.end;
}

fn rangesEql(a: []const AddressRange, b: []const AddressRange): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!rangeEql(a[i], b[i])) return false;
    }
    return true;
}

fn fillEql(a: Fill, b: Fill): bool {
    return rangeEql(a.range, b.range) && a.contents == b.contents;
}

fn fillsEql(a: []const Fill, b: []const Fill): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!fillEql(a[i], b[i])) return false;
    }
    return true;
}

fn uncutReasonEql(a: UncutReason, b: UncutReason): bool {
    return switch (a) {
        .BudgetSpent => switch (b) { .BudgetSpent => true, .NoCuts => false },
        .NoCuts ra => switch (b) { .BudgetSpent => false, .NoCuts rb => ra == rb },
    };
}

fn uncutOptEql(a: Uncut?, b: Uncut?): bool {
    if (va := a) {
        if (vb := b) return va.bytes == vb.bytes && uncutReasonEql(va.reason, vb.reason);
        return false;
    }
    return b == null;
}

fn planEql(a: CutPlan, b: CutPlan): bool {
    return rangesEql(a.cuts.slice(), b.cuts.slice()) &&
        fillsEql(a.fills.slice(), b.fills.slice()) &&
        uncutOptEql(a.uncut, b.uncut);
}

fn chooseInSpans(removable: []const RemovableBytes, limits: TestLimits, spans: []const AddressRange): CutPlan {
    let span_list = OwnedList<AddressRange>.init();
    for (s of spans) { span_list.append(s); }
    const model = CutModel{
        format: .Elf,
        alignment: limits.alignment,
        capacity: CutCapacity.fromFreeSlots(limits.max_cuts),
        cuttable_spans: move span_list,
        spans_cut_only_at_end: OwnedList<AddressRange>.init(),
        slot_costs: null,
    };
    return chooseCuts(model, removable);
}

fn chooseDefault(removable: []const RemovableBytes, limits: TestLimits): CutPlan {
    let all_span: [1]AddressRange = [makeRange(0, std.math.maxInt(u64))];
    return chooseInSpans(removable, limits, all_span[0..1]);
}

fn countCutBytes(rng: AddressRange, cuts: []const AddressRange): u64 {
    let total: u64 = 0;
    for (cut of cuts) {
        const hi = @min(cut.end, rng.end);
        const lo = @max(cut.start, rng.start);
        if (hi > lo) total += hi - lo;
    }
    return total;
}

fn verifyTilesInput(removable: []const RemovableBytes, plan: CutPlan): bool {
    let pieces = OwnedList<AddressRange>.init();
    for (c of plan.cuts.slice()) { pieces.append(c); }
    for (f of plan.fills.slice()) { pieces.append(f.range); }
    sortRangesByStart(&pieces);
    const p_slice = pieces.slice();
    let i: usize = 0;
    while (i + 1 < p_slice.len) : (i += 1) {
        if (p_slice[i].end > p_slice[i + 1].start) return false;
    }
    const c_slice = plan.cuts.slice();
    i = 0;
    while (i + 1 < c_slice.len) : (i += 1) {
        if (c_slice[i].start > c_slice[i + 1].start) return false;
    }
    const f_slice = plan.fills.slice();
    i = 0;
    while (i + 1 < f_slice.len) : (i += 1) {
        if (f_slice[i].range.start > f_slice[i + 1].range.start) return false;
    }

    let cut_input_bytes: u64 = 0;
    let uncut_fillable_bytes: u64 = 0;
    for (el of removable) {
        const cb = countCutBytes(el.range, c_slice);
        cut_input_bytes += cb;
        if (el.can_be_filled) uncut_fillable_bytes += el.range.len() - cb;
    }
    if (plan.cutBytes() + plan.filledBytes() != cut_input_bytes + uncut_fillable_bytes) return false;
    if (plan.cutBytes() != cut_input_bytes) return false;

    for (f of f_slice) {
        let ok = false;
        for (el of removable) {
            if (el.can_be_filled && el.contents == f.contents && el.range.contains(f.range)) {
                ok = true;
                break;
            }
        }
        if (!ok) return false;
    }
    return true;
}

fn verifyBasicRunsAndAlignment(): bool {
    // Adjacent ranges form one cut rounded inward.
    let r1: [3]RemovableBytes = [
        cuttable(100, 5000, .Code),
        cuttable(5000, 20000, .Data),
        cuttable(20000, 30000, .Code),
    ];
    const p1 = chooseDefault(r1[0..3], TEST_LIMITS);
    let e1_cuts: [1]AddressRange = [makeRange(4096, 28672)];
    let e1_fills: [2]Fill = [makeFill(100, 4096, .Code), makeFill(28672, 30000, .Code)];
    if (!rangesEql(p1.cuts.slice(), e1_cuts[0..1])) return false;
    if (!fillsEql(p1.fills.slice(), e1_fills[0..2])) return false;
    if (p1.uncut != null) return false;

    // Ragged ends keep element kind.
    let r2: [2]RemovableBytes = [cuttable(100, 5000, .Data), cuttable(5000, 30000, .Code)];
    const p2 = chooseDefault(r2[0..2], TEST_LIMITS);
    let e2_fills: [2]Fill = [makeFill(100, 4096, .Data), makeFill(28672, 30000, .Code)];
    if (!rangesEql(p2.cuts.slice(), e1_cuts[0..1])) return false;
    if (!fillsEql(p2.fills.slice(), e2_fills[0..2])) return false;

    // Gap of one byte makes two runs.
    let r3: [2]RemovableBytes = [cuttable(0, 16384, .Code), cuttable(16385, 32769, .Code)];
    const p3 = chooseDefault(r3[0..2], TEST_LIMITS);
    let e3_cuts: [2]AddressRange = [makeRange(0, 16384), makeRange(20480, 32768)];
    let e3_fills: [2]Fill = [makeFill(16385, 20480, .Code), makeFill(32768, 32769, .Code)];
    if (!rangesEql(p3.cuts.slice(), e3_cuts[0..2])) return false;
    if (!fillsEql(p3.fills.slice(), e3_fills[0..2])) return false;

    // Range without cut splits runs and is filled.
    let r4: [3]RemovableBytes = [cuttable(0, 16384, .Code), fillOnly(16384, 20480), cuttable(20480, 36864, .Code)];
    const p4 = chooseDefault(r4[0..3], TEST_LIMITS);
    let e4_cuts: [2]AddressRange = [makeRange(0, 16384), makeRange(20480, 36864)];
    let e4_fills: [1]Fill = [makeFill(16384, 20480, .Data)];
    if (!rangesEql(p4.cuts.slice(), e4_cuts[0..2])) return false;
    if (!fillsEql(p4.fills.slice(), e4_fills[0..1])) return false;

    // Longest candidates are cut in address order; lower candidate wins tie.
    let r5: [5]RemovableBytes = [
        cuttable(0, 3 * TEST_PAGE, .Code),
        cuttable(10 * TEST_PAGE, 16 * TEST_PAGE, .Code),
        cuttable(20 * TEST_PAGE, 24 * TEST_PAGE, .Code),
        cuttable(30 * TEST_PAGE, 35 * TEST_PAGE, .Code),
        cuttable(40 * TEST_PAGE, 42 * TEST_PAGE, .Code),
    ];
    const p5 = chooseDefault(r5[0..5], TestLimits{ alignment: TEST_PAGE, max_cuts: 2 });
    let e5_cuts: [2]AddressRange = [makeRange(10 * TEST_PAGE, 16 * TEST_PAGE), makeRange(30 * TEST_PAGE, 35 * TEST_PAGE)];
    if (!rangesEql(p5.cuts.slice(), e5_cuts[0..2])) return false;
    if (p5.fills.len() != 3 || !verifyTilesInput(r5[0..5], p5)) return false;

    let r6: [2]RemovableBytes = [cuttable(0, 4 * TEST_PAGE, .Code), cuttable(10 * TEST_PAGE, 14 * TEST_PAGE, .Code)];
    const p6 = chooseDefault(r6[0..2], TestLimits{ alignment: TEST_PAGE, max_cuts: 1 });
    let e6_cuts: [1]AddressRange = [makeRange(0, 4 * TEST_PAGE)];
    if (!rangesEql(p6.cuts.slice(), e6_cuts[0..1])) return false;
    return true;
}

fn verifyBudgetsAndUnfillable(): bool {
    let r1: [3]RemovableBytes = [
        cuttable(100, 3 * TEST_PAGE, .Code),
        cuttable(10 * TEST_PAGE, 16 * TEST_PAGE, .Code),
        cuttable(20 * TEST_PAGE, 24 * TEST_PAGE, .Code),
    ];
    const b1 = chooseDefault(r1[0..3], TestLimits{ alignment: TEST_PAGE, max_cuts: 1 }).uncut;
    const b2 = chooseDefault(r1[0..3], TestLimits{ alignment: TEST_PAGE, max_cuts: 2 }).uncut;
    const b3 = chooseDefault(r1[0..3], TestLimits{ alignment: TEST_PAGE, max_cuts: 3 }).uncut;
    if (!uncutOptEql(b1, Uncut{ reason: UncutReason{ BudgetSpent: undefined }, bytes: 6 * TEST_PAGE })) return false;
    if (!uncutOptEql(b2, Uncut{ reason: UncutReason{ BudgetSpent: undefined }, bytes: 2 * TEST_PAGE })) return false;
    if (b3 != null) return false;

    // Invalid alignment fills every element.
    let r2: [1]RemovableBytes = [cuttable(100, 16 * TEST_PAGE, .Code)];
    const bad_aligns: [2]u64 = [0, 3000];
    for (al of bad_aligns) {
        const p = chooseDefault(r2[0..1], TestLimits{ alignment: al, max_cuts: 16 });
        if (p.cuts.len() != 0) return false;
        if (!uncutOptEql(p.uncut, Uncut{ reason: UncutReason{ NoCuts: .HeadersUnreadable }, bytes: 16 * TEST_PAGE - 100 })) return false;
    }

    // Unfillable elements are cut without fills.
    let r3: [2]RemovableBytes = [cutOnly(100, 20000), cuttable(20000, 30000, .Code)];
    const p3 = chooseDefault(r3[0..2], TEST_LIMITS);
    if (p3.cutBytes() + p3.filledBytes() != 30000 - 4096) return false;

    let r4: [2]RemovableBytes = [cutOnly(100, 5000), cuttable(5000, 8000, .Data)];
    const p4 = chooseDefault(r4[0..2], TEST_LIMITS);
    if (p4.cuts.len() != 0 || p4.cutBytes() + p4.filledBytes() != 3000) return false;
    return true;
}

fn verifySpansAndSlotCosts(): bool {
    // Span cut only at end stays one piece.
    let r1: [4]RemovableBytes = [
        cuttable(2 * TEST_PAGE, 4 * TEST_PAGE, .Code),
        cuttable(9 * TEST_PAGE, 12 * TEST_PAGE, .Data),
        cuttable(14 * TEST_PAGE, 16 * TEST_PAGE, .Data),
        cuttable(16 * TEST_PAGE, 18 * TEST_PAGE, .Data),
    ];
    let c_spans = OwnedList<AddressRange>.init();
    c_spans.append(makeRange(0, 8 * TEST_PAGE));
    c_spans.append(makeRange(8 * TEST_PAGE, 16 * TEST_PAGE));
    c_spans.append(makeRange(16 * TEST_PAGE, 20 * TEST_PAGE));
    let end_only = OwnedList<AddressRange>.init();
    end_only.append(makeRange(8 * TEST_PAGE, 16 * TEST_PAGE));
    const m1 = CutModel{
        format: .MachO,
        alignment: TEST_PAGE,
        capacity: CutCapacity.fromFreeSlots(TEST_LIMITS.max_cuts),
        cuttable_spans: move c_spans,
        spans_cut_only_at_end: move end_only,
        slot_costs: null,
    };
    const p1 = chooseCuts(m1, r1[0..4]);
    let e1_cuts: [3]AddressRange = [
        makeRange(2 * TEST_PAGE, 4 * TEST_PAGE),
        makeRange(14 * TEST_PAGE, 16 * TEST_PAGE),
        makeRange(16 * TEST_PAGE, 18 * TEST_PAGE),
    ];
    if (!rangesEql(p1.cuts.slice(), e1_cuts[0..3])) return false;
    if (!verifyTilesInput(r1[0..4], p1)) return false;

    // Cut beside what is cut takes fewer slots (negative slots pay for others).
    let spans2 = OwnedList<AddressRange>.init();
    spans2.append(makeRange(0, 4 * TEST_PAGE));
    spans2.append(makeRange(8 * TEST_PAGE, 12 * TEST_PAGE));
    spans2.append(makeRange(16 * TEST_PAGE, 32 * TEST_PAGE));
    let saved_in = OwnedList<usize>.init();
    saved_in.append(0);
    saved_in.append(0);
    saved_in.append(0);
    let saved_ends = OwnedList<EndSavings>.init();
    saved_ends.append(EndSavings{ at_start: 1, at_end: 2 });
    saved_ends.append(EndSavings{ at_start: 2, at_end: 2 });
    saved_ends.append(EndSavings{ at_start: 0, at_end: 0 });
    const m2 = CutModel{
        format: .Pe,
        alignment: TEST_PAGE,
        capacity: CutCapacity{ Cuts: 0 },
        cuttable_spans: move spans2,
        spans_cut_only_at_end: OwnedList<AddressRange>.init(),
        slot_costs: SlotCosts{
            free_slots: 0,
            slots_for_a_cut: 2,
            saved_in_span: move saved_in,
            saved_at_ends: move saved_ends,
        },
    };
    let r2: [4]RemovableBytes = [
        cuttable(3 * TEST_PAGE, 4 * TEST_PAGE, .Code),
        cuttable(8 * TEST_PAGE, 12 * TEST_PAGE, .Code),
        cuttable(17 * TEST_PAGE, 20 * TEST_PAGE, .Code),
        cuttable(21 * TEST_PAGE, 23 * TEST_PAGE, .Code),
    ];
    if (m2.slotsFor(makeRange(3 * TEST_PAGE, 4 * TEST_PAGE)) != 0) return false;
    if (m2.slotsFor(makeRange(8 * TEST_PAGE, 12 * TEST_PAGE)) != -2) return false;
    if (m2.slotsFor(makeRange(17 * TEST_PAGE, 20 * TEST_PAGE)) != 2) return false;
    const p2 = chooseCuts(m2, r2[0..4]);
    let e2_cuts: [3]AddressRange = [
        makeRange(3 * TEST_PAGE, 4 * TEST_PAGE),
        makeRange(8 * TEST_PAGE, 12 * TEST_PAGE),
        makeRange(17 * TEST_PAGE, 20 * TEST_PAGE),
    ];
    if (!rangesEql(p2.cuts.slice(), e2_cuts[0..3])) return false;
    if (!uncutOptEql(p2.uncut, Uncut{ reason: UncutReason{ BudgetSpent: undefined }, bytes: 2 * TEST_PAGE })) return false;
    if (!verifyTilesInput(r2[0..4], p2)) return false;
    return true;
}

fn lcgNext(state: *u64, bound: u64): u64 {
    state.* = state.* *% 6_364_136_223_846_793_005 +% 1_442_695_040_888_963_407;
    return (state.* >> 33) % bound;
}

fn verifyGeneratedTiling(): bool {
    let state: u64 = 0x2545_f491_4f6c_dd1d;
    let iter: usize = 0;
    while (iter < 200) : (iter += 1) {
        let removable = OwnedList<RemovableBytes>.init();
        let addr = lcgNext(&state, TEST_PAGE);
        const count = lcgNext(&state, 40);
        let k: u64 = 0;
        while (k < count) : (k += 1) {
            const end = addr + 1 + lcgNext(&state, 6 * TEST_PAGE);
            removable.append(RemovableBytes{
                range: makeRange(addr, end),
                contents: if (lcgNext(&state, 2) == 0) .Code else .Data,
                can_be_cut: lcgNext(&state, 5) != 0,
                can_be_filled: lcgNext(&state, 4) != 0,
            });
            addr = end + if (lcgNext(&state, 3) == 0) lcgNext(&state, TEST_PAGE) else 0;
        }
        const limits = TestLimits{ alignment: TEST_PAGE, max_cuts: @intCast(lcgNext(&state, 5)) };
        const plan = chooseDefault(removable.slice(), limits);
        if (plan.cuts.len() > limits.max_cuts) return false;
        for (c of plan.cuts.slice()) {
            if (c.len() < TEST_PAGE) return false;
        }
        if (!verifyTilesInput(removable.slice(), plan)) return false;
        const plan2 = chooseDefault(removable.slice(), limits);
        if (!planEql(plan, plan2)) return false;
    }
    return true;
}

/// Runs all self-tests covering run merging, alignment, span clipping, slot budgets, and randomized tiling.
pub fn verifyAllSelfTests(): bool {
    if (!verifyBasicRunsAndAlignment()) return false;
    if (!verifyBudgetsAndUnfillable()) return false;
    if (!verifySpansAndSlotCosts()) return false;
    if (!verifyGeneratedTiling()) return false;
    let empty_rem: [0]RemovableBytes = undefined;
    const empty_plan = chooseDefault(empty_rem[0..0], TEST_LIMITS);
    if (empty_plan.cuts.len() != 0 || empty_plan.fills.len() != 0 || empty_plan.uncut != null) return false;
    return true;
}
