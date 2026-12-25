// Source: bun-v1.5.0 src/aot/report/guards.rs | Eco: decouple

import aot_opts from "../../options_types/aot_options.cp";
import engine_records from "../engine/records.cp";
import fmt_mod from "./format.cp";

pub const ExplainSet = aot_opts.ExplainSet;
pub const Position = engine_records.Position;
pub const SourceLocation = engine_records.SourceLocation;
pub const ABSENT_WORD = engine_records.ABSENT_WORD;
pub const positionOf = engine_records.positionOf;

pub const MAX_SHOWN: usize = 200;

pub enum TypeTestFailure: u8 {
    TakesGenericPath,
    Throws,
    ExitsToSlowVersion,

    fn failureCode(): []const u8 {
        return switch (_) {
            .TakesGenericPath => "generic-path",
            .Throws => "throws",
            .ExitsToSlowVersion => "exits-to-slow-version",
        };
    }
}

pub struct TypeTestRecord {
    location: SourceLocation,
    function: u32,
    failure: TypeTestFailure,
    copies: u32,
    layout: u32,

    fn functionId(): u32? {
        if (_.function == ABSENT_WORD) return null;
        return _.function;
    }

    fn layoutId(): u32? {
        if (_.layout == ABSENT_WORD) return null;
        return _.layout;
    }
}

pub struct GuardEntry {
    kind: ExplainSet,
    text: std.array_list.Managed(u8),
    position: Position?,

    static fn line(kind: ExplainSet, move text: std.array_list.Managed(u8)): GuardEntry {
        return GuardEntry{ kind: kind, text: move text, position: null };
    }

    static fn at(kind: ExplainSet, move text: std.array_list.Managed(u8), pos: Position?): GuardEntry {
        return GuardEntry{ kind: kind, text: move text, position: pos };
    }

    ~init() {
        _.text.deinit();
    }
}

pub fn guardLessThan(lhs: TypeTestRecord, rhs: TypeTestRecord): bool {
    const lpos = positionOf(lhs.location);
    const rpos = positionOf(rhs.location);
    const l_none = lpos == null;
    const r_none = rpos == null;
    if (l_none != r_none) return !l_none;
    if (lp := lpos) {
        if (rp := rpos) {
            const ord = lp.order(rp);
            if (ord != .eq) return ord == .lt;
        }
    }
    return lhs.function < rhs.function;
}

pub fn sortGuards(guards: []TypeTestRecord) {
    let i: usize = 1;
    while (i < guards.len) : (i += 1) {
        const key = guards[i];
        let j: usize = i;
        while (j > 0 && guardLessThan(key, guards[j - 1])) : (j -= 1) {
            guards[j] = guards[j - 1];
        }
        guards[j] = key;
    }
}

pub fn lineEntry(move text: std.array_list.Managed(u8)): GuardEntry {
    return GuardEntry.line(ExplainSet.fromBits(ExplainSet.CHECKS), move text);
}

pub fn heading(allocator: std.mem.Allocator, count: usize): GuardEntry! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    if (count == 0) {
        text.appendSlice("No type guard can fail at run time. Nothing to fix.")?;
    } else {
        fmt_mod.writeCounted(*text, @as(u64, @intCast(count)), "type guard", "type guards")?;
        text.appendSlice(" can fail at run time. A guard checks the type of a value. If it fails, the result is the same, only slower.")?;
    }
    return lineEntry(move text);
}

pub fn closing(allocator: std.mem.Allocator, hidden: usize): GuardEntry! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    if (hidden > 0) {
        text.appendSlice("Not shown: ")?;
        fmt_mod.writeCounted(*text, @as(u64, @intCast(hidden)), "more guard", "more guards")?;
        text.appendSlice(". --explain=guards-json lists all of them.\n")?;
    }
    text.appendSlice("Only a guard that fails in code that runs a lot is worth a fix. --explain shows where a value loses its type, and what to change.")?;
    return lineEntry(move text);
}

/// Only a guard that leaves records the type that it asks for. Any other records the type of what it gets.
pub fn textEntry(
    allocator: std.mem.Allocator,
    record: TypeTestRecord,
    func_name: []const u8,
    type_name: []const u8,
): GuardEntry! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    if (record.failure == .ExitsToSlowVersion && type_name.len > 0) {
        const parts: [3][]const u8 = ["If this isn't of type '", type_name, "', "];
        fmt_mod.writeParts(*text, parts[0..3])?;
    } else {
        text.appendSlice("If this isn't of the expected type, ")?;
    }
    switch (record.failure) {
        .TakesGenericPath => text.appendSlice("only this one operation runs slower")?,
        .Throws => text.appendSlice("it throws, as in plain JavaScript. Nothing runs slower")?,
        .ExitsToSlowVersion => {
            if (func_name.len == 0) {
                text.appendSlice("the rest of this function runs slower")?;
            } else {
                const parts: [3][]const u8 = ["the rest of ", func_name, "() runs slower"];
                fmt_mod.writeParts(*text, parts[0..3])?;
            }
        },
    }
    return GuardEntry.at(ExplainSet.fromBits(ExplainSet.CHECKS), move text, positionOf(record.location));
}
