// Source: bun-v1.5.0 src/exe_format/cut_model.rs | Eco: standalone
import bun from "bun";
import cut_choice from "./cut_choice.cp";

/// Half-open virtual/file address range `[start, end)`.
pub struct AddressRange {
    start: u64 = 0,
    end: u64 = 0,

    fn len(): u64 { return if (_.end > _.start) _.end - _.start else 0; }
    fn isEmpty(): bool { return _.len() == 0; }
    fn contains(other: AddressRange): bool { return _.start <= other.start && other.end <= _.end; }
}

/// Supported executable container formats.
pub enum ExecutableFormat: u8 { Elf = 0, MachO = 1, Pe = 2 }

/// What a range of the executable holds.
pub enum Contents: u8 { Data = 0, Code = 1 }

pub struct RemovableBytes {
    range: AddressRange,
    contents: Contents,
    can_be_cut: bool,
    can_be_filled: bool,
}

pub struct Fill { range: AddressRange, contents: Contents }

pub enum NoCutReason: u8 {
    HeadersUnreadable = 0,
    HeaderRoomExhausted = 1,
    SectionHeadersMissing = 2,
    SegmentsNotCongruent = 3,

    fn name(): []const u8 {
        return switch (_) {
            .HeadersUnreadable => "HeadersUnreadable",
            .HeaderRoomExhausted => "HeaderRoomExhausted",
            .SectionHeadersMissing => "SectionHeadersMissing",
            .SegmentsNotCongruent => "SegmentsNotCongruent",
        };
    }
}

pub union(enum) CutCapacity {
    Cuts: usize,
    NoCuts: NoCutReason,

    static fn fromFreeSlots(free_slots: usize): CutCapacity {
        if (free_slots == 0) return CutCapacity{ NoCuts: .HeaderRoomExhausted };
        return CutCapacity{ Cuts: free_slots };
    }
}

/// RAII owned growable buffer for POD elements, isolating allocator calls in `unsafe {}`.
pub struct OwnedList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedList<T> { return OwnedList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn push(*_, item: T) { _.append(item); }
    fn append(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const buf = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, new_cap))
                    else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Pair of saved slot counts at span start and span end.
pub struct EndSavings { at_start: usize = 0, at_end: usize = 0 }

/// A table in which a cut takes more than one slot, and fewer where it touches the end of a piece or what is cut already.
pub struct SlotCosts {
    free_slots: usize = 0,
    slots_for_a_cut: usize = 1,
    /// For each of `cuttable_spans`: what every cut in it saves.
    saved_in_span: OwnedList<usize> = OwnedList<usize>.init(),
    /// For each of `cuttable_spans`: what a cut saves at span start and span end.
    saved_at_ends: OwnedList<EndSavings> = OwnedList<EndSavings>.init(),
}

pub struct CutModel {
    format: ExecutableFormat = .Elf,
    alignment: u64 = 4096,
    capacity: CutCapacity = CutCapacity{ NoCuts: .HeadersUnreadable },
    cuttable_spans: OwnedList<AddressRange> = OwnedList<AddressRange>.init(),
    /// What is left of each stays one piece: a cut inside it reaches its end.
    spans_cut_only_at_end: OwnedList<AddressRange> = OwnedList<AddressRange>.init(),
    /// `null`: every cut takes one of `capacity`.
    slot_costs: SlotCosts? = null,

    static fn withoutCuts(format: ExecutableFormat, alignment: u64, reason: NoCutReason): CutModel {
        return CutModel{
            format: format,
            alignment: alignment,
            capacity: CutCapacity{ NoCuts: reason },
            cuttable_spans: OwnedList<AddressRange>.init(),
            spans_cut_only_at_end: OwnedList<AddressRange>.init(),
            slot_costs: null,
        };
    }

    /// Leaves `count` slots free by reducing cut capacity in-place.
    fn keepSlots(*_, count: usize) {
        if (count == 0) return;
        let max_cuts: usize = 0;
        switch (_.capacity) {
            .Cuts c => { max_cuts = c; },
            .NoCuts => { return; },
        }
        if (_.slot_costs != null) {
            let costs = &_.slot_costs.?;
            costs.free_slots = if (costs.free_slots > count) costs.free_slots - count else 0;
            _.capacity = CutCapacity{ Cuts: costs.free_slots / costs.slots_for_a_cut };
        } else {
            const rem: usize = if (max_cuts > count) max_cuts - count else 0;
            _.capacity = CutCapacity.fromFreeSlots(rem);
        }
    }

    fn maxCuts(): usize {
        return switch (_.capacity) {
            .Cuts count => count,
            .NoCuts => 0,
        };
    }

    fn freeSlots(): isize {
        const slots: usize = if (costs := _.slot_costs) costs.free_slots else _.maxCuts();
        return @intCast(slots);
    }

    /// Below zero: the cut gives slots back.
    fn slotsFor(cut: AddressRange): isize {
        if (_.slot_costs == null) return 1;
        const costs = _.slot_costs.?;
        const spans = _.cuttable_spans.slice();
        let found: usize? = null;
        let i: usize = 0;
        while (i < spans.len) : (i += 1) {
            if (spans[i].contains(cut)) { found = i; break; }
        }
        let saved: usize = 0;
        if (index := found) {
            const span = spans[index];
            const ends = costs.saved_at_ends.slice()[index];
            const start_bonus: usize = if (cut.start == span.start) ends.at_start else 0;
            const end_bonus: usize = if (cut.end == span.end) ends.at_end else 0;
            saved = costs.saved_in_span.slice()[index] + start_bonus + end_bonus;
        }
        return @as(isize, @intCast(costs.slots_for_a_cut)) - @as(isize, @intCast(saved));
    }

    fn choose(removable: []const RemovableBytes): CutPlan {
        return cut_choice.chooseCuts(_, removable);
    }
}

pub union(enum) UncutReason {
    NoCuts: NoCutReason,
    BudgetSpent: void,

    fn name(): []const u8 {
        return switch (_) {
            .NoCuts reason => reason.name(),
            .BudgetSpent => "BudgetSpent",
        };
    }
}

pub struct Uncut { reason: UncutReason, bytes: u64 }

pub struct CutPlan {
    cuts: OwnedList<AddressRange> = OwnedList<AddressRange>.init(),
    fills: OwnedList<Fill> = OwnedList<Fill>.init(),
    uncut: Uncut? = null,

    static fn init(): CutPlan { return CutPlan{}; }
    fn cutBytes(): u64 {
        let total: u64 = 0;
        for (cut of _.cuts.slice()) { total += cut.len(); }
        return total;
    }
    fn filledBytes(): u64 {
        let total: u64 = 0;
        for (fill of _.fills.slice()) { total += fill.range.len(); }
        return total;
    }
}
