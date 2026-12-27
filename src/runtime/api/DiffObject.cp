// Source: bun-v1.5.0 src/runtime/api/DiffObject.rs | Eco: bun-only
import std from "std";
import bun from "bun";
import text_diff from "../../text_diff/mod.zig";

const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const JSGlobalObject = jsc.JSGlobalObject;
const ZigString = jsc.ZigString;
const MarkedArgumentBuffer = jsc.MarkedArgumentBuffer;

const DiffVec = text_diff.DiffVec;
const CodeUnits = text_diff.CodeUnits;
const Hunk = text_diff.Hunk;
const Edit = text_diff.Edit;
const Split = text_diff.Split;
const Ignore = text_diff.Ignore;
const patch = text_diff.patch;

const MAX_COPY_LENGTH: u32 = 1 << 28;
const MAX_STRING_LENGTH: usize = @as(usize, std.math.maxInt(i32));

struct DerefGuard {
    ptr: *bun.String!,
    ~init() {
        unsafe { _.ptr.deref(); }
    }
}

pub fn create(globalThis: *JSGlobalObject): JSValue {
    const object = JSValue.createEmptyObject(globalThis, 8);
    object.put(
        globalThis,
        ZigString.static("lines"),
        jsc.JSFunction.create(globalThis, "lines", linesFn, 3, {}),
    );
    object.put(
        globalThis,
        ZigString.static("words"),
        jsc.JSFunction.create(globalThis, "words", wordsFn, 3, {}),
    );
    object.put(
        globalThis,
        ZigString.static("chars"),
        jsc.JSFunction.create(globalThis, "chars", charsFn, 3, {}),
    );
    object.put(
        globalThis,
        ZigString.static("arrays"),
        jsc.JSFunction.create(globalThis, "arrays", arraysFn, 3, {}),
    );
    object.put(
        globalThis,
        ZigString.static("hunks"),
        jsc.JSFunction.create(globalThis, "hunks", hunksFn, 3, {}),
    );
    object.put(
        globalThis,
        ZigString.static("createPatch"),
        jsc.JSFunction.create(globalThis, "createPatch", createPatchFn, 3, {}),
    );
    object.put(
        globalThis,
        ZigString.static("parsePatch"),
        jsc.JSFunction.create(globalThis, "parsePatch", parsePatchFn, 1, {}),
    );
    object.put(
        globalThis,
        ZigString.static("applyPatch"),
        jsc.JSFunction.create(globalThis, "applyPatch", applyPatchFn, 3, {}),
    );
    return object;
}

// ───────────────────────────── JS helpers ─────────────────────────────

fn stringToUnits(s: bun.String): CodeUnits {
    if (s.isUTF16()) {
        return CodeUnits{ utf16: s.utf16() };
    }
    return CodeUnits{ latin1: s.latin1() };
}

fn cloneLatin1ToJS(global: *JSGlobalObject, bytes: []const u8): bun.JSError!JSValue {
    if (bytes.len == 0) return bun.String.empty.toJS(global);
    let s = bun.String.cloneLatin1(bytes);
    return s.transferToJS(global);
}

fn cloneUtf16ToJS(global: *JSGlobalObject, units: []const u16): bun.JSError!JSValue {
    if (units.len == 0) return bun.String.empty.toJS(global);
    let s = bun.String.cloneUTF16(units);
    return s.transferToJS(global);
}

fn sliceUnitsToJS(global: *JSGlobalObject, src: CodeUnits, lo: usize, hi: usize): bun.JSError!JSValue {
    switch (src) {
        .latin1 s => return cloneLatin1ToJS(global, s[lo..hi]),
        .utf16 s => return cloneUtf16ToJS(global, s[lo..hi]),
    }
}

fn makePrefixedLineJS(global: *JSGlobalObject, op: u8, src: CodeUnits, lo: usize, hi: usize): bun.JSError!JSValue {
    const seg_len = hi - lo;
    switch (src) {
        .latin1 s => {
            const pair = bun.String.createUninitializedLatin1(1 + seg_len);
            let str_out = pair[0];
            let dst = pair[1];
            if (dst.len > 0) {
                dst[0] = op;
                if (seg_len > 0) {
                    @memcpy(dst[1 .. 1 + seg_len], s[lo..hi]);
                }
            }
            return str_out.transferToJS(global);
        },
        .utf16 s => {
            const slice = s[lo..hi];
            let all_bits: u16 = 0;
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                all_bits |= slice[i];
            }
            if (all_bits < 0x80) {
                const pair = bun.String.createUninitializedLatin1(1 + seg_len);
                let str_out = pair[0];
                let dst = pair[1];
                if (dst.len > 0) {
                    dst[0] = op;
                    i = 0;
                    while (i < seg_len) : (i += 1) {
                        dst[1 + i] = @as(u8, @intCast(slice[i]));
                    }
                }
                return str_out.transferToJS(global);
            }
            const pair = bun.String.createUninitializedUTF16(1 + seg_len);
            let str_out = pair[0];
            let dst = pair[1];
            if (dst.len > 0) {
                dst[0] = @as(u16, op);
                if (seg_len > 0) {
                    @memcpy(dst[1 .. 1 + seg_len], slice);
                }
            }
            return str_out.transferToJS(global);
        },
    }
}

fn expectStringArg(global: *JSGlobalObject, val: JSValue, comptime name: []const u8): bun.JSError!bun.String {
    if (!val.isString()) {
        return global.ERR(.INVALID_ARG_TYPE, "The \"{s}\" argument must be of type string.", .{ name }).throw();
    }
    return val.toBunString(global);
}

fn expectOptionsObject(global: *JSGlobalObject, val: JSValue): bun.JSError!JSValue? {
    if (val.isUndefinedOrNull()) return null;
    if (!val.isObject() || val.isArray()) {
        return global.ERR(.INVALID_ARG_TYPE, "The \"options\" argument must be of type object.", .{}).throw();
    }
    return val;
}

fn refuseOption(global: *JSGlobalObject, obj: JSValue, comptime name: []const u8): bun.JSError!void {
    if (v := JSValue.get(obj, global, name)?) {
        if (!v.isUndefined() && v.toBoolean()) {
            return global.ERR(.INVALID_ARG_VALUE, "The property 'options.{s}' is not supported", .{ name }).throw();
        }
    }
}

fn getStrictBoolOption(global: *JSGlobalObject, obj: JSValue, comptime name: []const u8, default_val: bool): bun.JSError!bool {
    if (v := JSValue.get(obj, global, name)?) {
        if (!v.isUndefined()) {
            if (!v.isBoolean()) {
                return global.ERR(.INVALID_ARG_TYPE, "The \"options.{s}\" property must be of type boolean.", .{ name }).throw();
            }
            return v.toBoolean();
        }
    }
    return default_val;
}

fn getOptionalStringOption(global: *JSGlobalObject, obj: JSValue, comptime name: []const u8): bun.JSError!bun.String? {
    if (v := JSValue.get(obj, global, name)?) {
        if (!v.isUndefined()) {
            if (!v.isString()) {
                return global.ERR(.INVALID_ARG_TYPE, "The \"options.{s}\" property must be of type string.", .{ name }).throw();
            }
            return v.toBunString(global)?;
        }
    }
    return null;
}

fn checkLimit(global: *JSGlobalObject, comptime name: []const u8, value: f64): bun.JSError!usize {
    if (std.math.isInf(value) && value > 0.0) {
        return std.math.maxInt(usize);
    }
    if (value >= 0.0 && @trunc(value) == value) {
        const max_f = @as(f64, @floatFromInt(std.math.maxInt(usize)));
        if (value >= max_f) return std.math.maxInt(usize);
        return @as(usize, @intFromFloat(value));
    }
    if (std.math.isNan(value)) {
        return global.ERR(
            .OUT_OF_RANGE,
            "The value of \"options.{s}\" is out of range. It must be an integer >= 0 or Infinity. Received NaN",
            .{ name },
        ).throw();
    }
    if (std.math.isNegativeInf(value)) {
        return global.ERR(
            .OUT_OF_RANGE,
            "The value of \"options.{s}\" is out of range. It must be an integer >= 0 or Infinity. Received -Infinity",
            .{ name },
        ).throw();
    }
    return global.ERR(
        .OUT_OF_RANGE,
        "The value of \"options.{s}\" is out of range. It must be an integer >= 0 or Infinity. Received {d}",
        .{ name, value },
    ).throw();
}

fn getLimitOption(global: *JSGlobalObject, obj: JSValue, comptime name: []const u8, default_val: f64): bun.JSError!usize {
    if (v := JSValue.get(obj, global, name)?) {
        if (!v.isUndefined()) {
            if (!v.isNumber()) {
                return global.ERR(.INVALID_ARG_TYPE, "The \"options.{s}\" property must be of type number.", .{ name }).throw();
            }
            return checkLimit(global, name, v.asNumber());
        }
    }
    return checkLimit(global, name, default_val);
}

fn parseCommonOptions(global: *JSGlobalObject, obj: JSValue): bun.JSError!usize {
    refuseOption(global, obj, "timeout")?;
    refuseOption(global, obj, "callback")?;
    refuseOption(global, obj, "comparator")?;
    refuseOption(global, obj, "oneChangePerToken")?;
    return getLimitOption(global, obj, "maxEditLength", std.math.inf(f64));
}

struct LinesOpts {
    ignore: Ignore,
    max_edits: usize,
    strip_trailing_cr: bool,
    context: usize,
}

fn parseLinesOptions(global: *JSGlobalObject, options_val: JSValue, with_context: bool): bun.JSError!LinesOpts {
    let opts = LinesOpts{
        ignore: Ignore{ case: false, whitespace: false },
        max_edits: std.math.maxInt(usize),
        strip_trailing_cr: false,
        context: 3,
    };
    if (obj := expectOptionsObject(global, options_val)?) {
        opts.max_edits = parseCommonOptions(global, obj)?;
        refuseOption(global, obj, "newlineIsToken")?;
        refuseOption(global, obj, "ignoreNewlineAtEof")?;
        opts.ignore.case = getStrictBoolOption(global, obj, "ignoreCase", false)?;
        opts.ignore.whitespace = getStrictBoolOption(global, obj, "ignoreWhitespace", false)?;
        opts.strip_trailing_cr = getStrictBoolOption(global, obj, "stripTrailingCr", false)?;
        if (with_context) {
            opts.context = getLimitOption(global, obj, "context", 3.0)?;
        }
    }
    return opts;
}

fn stripCrIfNeeded(s: bun.String, do_strip: bool): bun.String {
    if (!do_strip) {
        s.ref();
        return s;
    }
    if (s.isUTF16()) {
        if (stripped := text_diff.stripTrailingCrUtf16(s.utf16())) {
            let st = stripped;
            const res = bun.String.cloneUTF16(st.slice());
            st.~init();
            return res;
        }
    } else {
        if (stripped := text_diff.stripTrailingCrLatin1(s.latin1())) {
            let st = stripped;
            const res = bun.String.cloneLatin1(st.slice());
            st.~init();
            return res;
        }
    }
    s.ref();
    return s;
}

// ───────────────────────────── runs / changes ─────────────────────────────

enum RunKind {
    kept,
    removed,
    added,
}

struct Run {
    kind: RunKind,
    start: usize,
    end: usize,
    count: usize,
}

fn buildRuns(edits: []const Edit, new_len: usize, kept_at_end: usize): DiffVec<Run> {
    let runs_out = DiffVec<Run>.init();
    let unit: usize = 0;
    let tok: usize = 0;
    let i: usize = 0;
    while (i < edits.len) : (i += 1) {
        const ed = edits[i];
        const kept_c = ed.tokens.b_lo - tok;
        if (kept_c > 0) {
            runs_out.push(Run{ kind: .kept, start: unit, end: ed.units.b_lo, count: kept_c });
        }
        const del_c = ed.tokens.a_hi - ed.tokens.a_lo;
        if (del_c > 0) {
            runs_out.push(Run{ kind: .removed, start: ed.units.a_lo, end: ed.units.a_hi, count: del_c });
        }
        const ins_c = ed.tokens.b_hi - ed.tokens.b_lo;
        if (ins_c > 0) {
            runs_out.push(Run{ kind: .added, start: ed.units.b_lo, end: ed.units.b_hi, count: ins_c });
        }
        unit = ed.units.b_hi;
        tok = ed.tokens.b_hi;
    }
    if (kept_at_end > 0) {
        runs_out.push(Run{ kind: .kept, start: unit, end: new_len, count: kept_at_end });
    }
    return move runs_out;
}

fn diffChangesJS(
    global: *JSGlobalObject,
    split: Split,
    old_str: bun.String,
    new_str: bun.String,
    ignore: Ignore,
    max_edits: usize,
): bun.JSError!JSValue {
    const a = stringToUnits(old_str);
    const b = stringToUnits(new_str);
    const edits_opt = text_diff.diffTextIgnoring(split, a, b, ignore, max_edits);
    if (edits_opt == null) return JSValue.js_undefined;
    let edits = edits_opt.?;
    const es = edits.slice();
    const tail_start: usize = if (es.len > 0) es[es.len - 1].units.b_hi else 0;
    const kept_end = split.count(b.sub(tail_start, b.len()));
    let runs = buildRuns(es, b.len(), kept_end);
    const rs = runs.slice();
    const arr = JSValue.createEmptyArray(global, rs.len)?;
    let i: usize = 0;
    while (i < rs.len) : (i += 1) {
        const r = rs[i];
        const src = if (r.kind == .removed) a else b;
        const val_js = sliceUnitsToJS(global, src, r.start, r.end)?;
        const obj = JSValue.createEmptyObject(global, 4);
        obj.put(global, ZigString.static("value"), val_js);
        obj.put(global, ZigString.static("added"), JSValue.jsBoolean(r.kind == .added));
        obj.put(global, ZigString.static("removed"), JSValue.jsBoolean(r.kind == .removed));
        obj.put(global, ZigString.static("count"), JSValue.jsNumber(r.count));
        JSValue.putIndex(arr, global, @as(u32, @intCast(i)), obj)?;
    }
    return arr;
}

// ───────────────────────────── lines / words / chars ─────────────────────────────

pub fn linesFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    let old_s = expectStringArg(global, callFrame.argument(0), "oldText")?;
    const old_g = DerefGuard{ ptr: unsafe { &old_s } };
    let new_s = expectStringArg(global, callFrame.argument(1), "newText")?;
    const new_g = DerefGuard{ ptr: unsafe { &new_s } };
    const opts = parseLinesOptions(global, callFrame.argument(2), false)?;
    let old_eff = stripCrIfNeeded(old_s, opts.strip_trailing_cr);
    const old_eg = DerefGuard{ ptr: unsafe { &old_eff } };
    let new_eff = stripCrIfNeeded(new_s, opts.strip_trailing_cr);
    const new_eg = DerefGuard{ ptr: unsafe { &new_eff } };
    return diffChangesJS(global, .lines, old_eff, new_eff, opts.ignore, opts.max_edits);
}

fn textSplitFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame, split: Split): bun.JSError!JSValue {
    let old_s = expectStringArg(global, callFrame.argument(0), "oldText")?;
    const old_g = DerefGuard{ ptr: unsafe { &old_s } };
    let new_s = expectStringArg(global, callFrame.argument(1), "newText")?;
    const new_g = DerefGuard{ ptr: unsafe { &new_s } };
    let ignore = Ignore{ case: false, whitespace: false };
    let max_edits: usize = std.math.maxInt(usize);
    if (obj := expectOptionsObject(global, callFrame.argument(2))?) {
        max_edits = parseCommonOptions(global, obj)?;
        refuseOption(global, obj, "intlSegmenter")?;
        ignore.case = getStrictBoolOption(global, obj, "ignoreCase", false)?;
    }
    return diffChangesJS(global, split, old_s, new_s, ignore, max_edits);
}

pub fn wordsFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    return textSplitFn(global, callFrame, .words);
}

pub fn charsFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    return textSplitFn(global, callFrame, .chars);
}

// ───────────────────────────── arrays ─────────────────────────────

fn readArrayIds(
    global: *JSGlobalObject,
    map: *jsc.JSMap,
    distinct: *u32,
    array_val: JSValue,
    marked: *MarkedArgumentBuffer,
    copy_vals: *DiffVec<JSValue>,
    ids_out: *DiffVec<u32>,
): bun.JSError!void {
    let iter = jsc.JSArrayIterator.init(array_val, global)?;
    if (iter.len > MAX_COPY_LENGTH) {
        return global.throwOutOfMemory();
    }
    while (elem := iter.next()?) {
        marked.append(elem);
        copy_vals.push(elem);
        const is_nan = elem.isNumber() && std.math.isNan(elem.asNumber());
        if (!is_nan) {
            const known = map.get(global, elem)?;
            if (known.isNumber()) {
                ids_out.push(@as(u32, @intFromFloat(known.asNumber())));
                continue;
            }
            map.set(global, elem, JSValue.jsNumber(distinct.*))?;
        }
        ids_out.push(distinct.*);
        distinct.* += 1;
    }
}

fn arraysImpl(global: *JSGlobalObject, callFrame: *jsc.CallFrame, marked: *MarkedArgumentBuffer): bun.JSError!JSValue {
    const old_arr = callFrame.argument(0);
    const new_arr = callFrame.argument(1);
    if (!old_arr.isArray()) {
        return global.ERR(.INVALID_ARG_TYPE, "The \"oldArray\" argument must be an instance of Array.", .{}).throw();
    }
    if (!new_arr.isArray()) {
        return global.ERR(.INVALID_ARG_TYPE, "The \"newArray\" argument must be an instance of Array.", .{}).throw();
    }
    let max_edits: usize = std.math.maxInt(usize);
    if (obj := expectOptionsObject(global, callFrame.argument(2))?) {
        max_edits = parseCommonOptions(global, obj)?;
        refuseOption(global, obj, "ignoreCase")?;
    }

    const map_val = jsc.JSMap.create(global);
    marked.append(map_val);
    const map_ptr_opt = jsc.JSMap.fromJS(map_val);
    if (map_ptr_opt == null) return global.throwOutOfMemory();
    const map_ptr = map_ptr_opt.?;

    let distinct: u32 = 0;
    let old_copy = DiffVec<JSValue>.init();
    let new_copy = DiffVec<JSValue>.init();
    let a_ids = DiffVec<u32>.init();
    let b_ids = DiffVec<u32>.init();
    readArrayIds(global, map_ptr, &distinct, old_arr, marked, &old_copy, &a_ids)?;
    readArrayIds(global, map_ptr, &distinct, new_arr, marked, &new_copy, &b_ids)?;
    map_val.ensureStillAlive();

    const hunks_opt = text_diff.diffIds(a_ids.slice(), b_ids.slice(), @as(usize, distinct), max_edits);
    if (hunks_opt == null) return JSValue.js_undefined;
    let hunks = hunks_opt.?;
    const hs = hunks.slice();
    let edits = DiffVec<Edit>.withCapacity(hs.len);
    let i: usize = 0;
    while (i < hs.len) : (i += 1) {
        edits.push(Edit{ units: hs[i], tokens: hs[i] });
    }
    const es = edits.slice();
    const tail_start: usize = if (es.len > 0) es[es.len - 1].units.b_hi else 0;
    let runs = buildRuns(es, b_ids.len(), b_ids.len() - tail_start);
    const rs = runs.slice();
    const out_arr = JSValue.createEmptyArray(global, rs.len)?;
    const old_slice = old_copy.slice();
    const new_slice = new_copy.slice();
    i = 0;
    while (i < rs.len) : (i += 1) {
        const r = rs[i];
        const src_slice = if (r.kind == .removed) old_slice else new_slice;
        const seg = src_slice[r.start..r.end];
        const val_arr = JSValue.createEmptyArray(global, seg.len)?;
        let j: usize = 0;
        while (j < seg.len) : (j += 1) {
            JSValue.putIndex(val_arr, global, @as(u32, @intCast(j)), seg[j])?;
        }
        const obj = JSValue.createEmptyObject(global, 4);
        obj.put(global, ZigString.static("value"), val_arr);
        obj.put(global, ZigString.static("added"), JSValue.jsBoolean(r.kind == .added));
        obj.put(global, ZigString.static("removed"), JSValue.jsBoolean(r.kind == .removed));
        obj.put(global, ZigString.static("count"), JSValue.jsNumber(r.count));
        JSValue.putIndex(out_arr, global, @as(u32, @intCast(i)), obj)?;
    }
    return out_arr;
}

pub const arraysFn = MarkedArgumentBuffer.wrap(arraysImpl);

// ───────────────────────────── hunks ─────────────────────────────

pub fn hunksFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    let old_s = expectStringArg(global, callFrame.argument(0), "oldText")?;
    const old_g = DerefGuard{ ptr: unsafe { &old_s } };
    let new_s = expectStringArg(global, callFrame.argument(1), "newText")?;
    const new_g = DerefGuard{ ptr: unsafe { &new_s } };
    const opts = parseLinesOptions(global, callFrame.argument(2), true)?;
    let old_eff = stripCrIfNeeded(old_s, opts.strip_trailing_cr);
    const old_eg = DerefGuard{ ptr: unsafe { &old_eff } };
    let new_eff = stripCrIfNeeded(new_s, opts.strip_trailing_cr);
    const new_eg = DerefGuard{ ptr: unsafe { &new_eff } };

    const a = stringToUnits(old_eff);
    const b = stringToUnits(new_eff);
    const edits_opt = text_diff.diffTextIgnoring(.lines, a, b, opts.ignore, opts.max_edits);
    if (edits_opt == null) return JSValue.js_undefined;
    let edits = edits_opt.?;
    let phs = patch.hunks(a, b, edits.slice(), opts.context);
    const hs = phs.slice();
    const out_arr = JSValue.createEmptyArray(global, hs.len)?;
    let i: usize = 0;
    while (i < hs.len) : (i += 1) {
        const h = hs[i];
        const ls = h.lines.slice();
        const lines_arr = JSValue.createEmptyArray(global, ls.len)?;
        let j: usize = 0;
        while (j < ls.len) : (j += 1) {
            const line_js = switch (ls[j]) {
                .context r => makePrefixedLineJS(global, ' ', b, r.start, r.end)?,
                .delete r => makePrefixedLineJS(global, '-', a, r.start, r.end)?,
                .insert r => makePrefixedLineJS(global, '+', b, r.start, r.end)?,
                .no_newline => cloneLatin1ToJS(global, patch.NO_NEWLINE)?,
            };
            JSValue.putIndex(lines_arr, global, @as(u32, @intCast(j)), line_js)?;
        }
        const obj = JSValue.createEmptyObject(global, 5);
        obj.put(global, ZigString.static("oldStart"), JSValue.jsNumber(h.old_start));
        obj.put(global, ZigString.static("oldLines"), JSValue.jsNumber(h.old_lines));
        obj.put(global, ZigString.static("newStart"), JSValue.jsNumber(h.new_start));
        obj.put(global, ZigString.static("newLines"), JSValue.jsNumber(h.new_lines));
        obj.put(global, ZigString.static("lines"), lines_arr);
        JSValue.putIndex(out_arr, global, @as(u32, @intCast(i)), obj)?;
    }
    patch.freePatchHunks(&phs);
    return out_arr;
}

// ───────────────────────────── createPatch ─────────────────────────────

fn hasLineBreak(s: bun.String): bool {
    const n = s.length();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const ch = s.charAt(i);
        if (ch == 0x0A || ch == 0x0D) return true;
    }
    return false;
}

pub fn createPatchFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    let old_s = expectStringArg(global, callFrame.argument(0), "oldText")?;
    const old_g = DerefGuard{ ptr: unsafe { &old_s } };
    let new_s = expectStringArg(global, callFrame.argument(1), "newText")?;
    const new_g = DerefGuard{ ptr: unsafe { &new_s } };
    const options_val = callFrame.argument(2);

    let has_old_name = false;
    let old_name_s = bun.String.empty;
    let has_new_name = false;
    let new_name_s = bun.String.empty;
    let has_old_hdr = false;
    let old_hdr_s = bun.String.empty;
    let has_new_hdr = false;
    let new_hdr_s = bun.String.empty;

    const old_name_g = DerefGuard{ ptr: unsafe { &old_name_s } };
    const new_name_g = DerefGuard{ ptr: unsafe { &new_name_s } };
    const old_hdr_g = DerefGuard{ ptr: unsafe { &old_hdr_s } };
    const new_hdr_g = DerefGuard{ ptr: unsafe { &new_hdr_s } };

    let opts = LinesOpts{
        ignore: Ignore{ case: false, whitespace: false },
        max_edits: std.math.maxInt(usize),
        strip_trailing_cr: false,
        context: 3,
    };
    if (obj := expectOptionsObject(global, options_val)?) {
        refuseOption(global, obj, "headerOptions")?;
        opts.context = getLimitOption(global, obj, "context", 3.0)?;
        opts.max_edits = parseCommonOptions(global, obj)?;
        refuseOption(global, obj, "newlineIsToken")?;
        refuseOption(global, obj, "ignoreNewlineAtEof")?;
        opts.ignore.case = getStrictBoolOption(global, obj, "ignoreCase", false)?;
        opts.ignore.whitespace = getStrictBoolOption(global, obj, "ignoreWhitespace", false)?;
        opts.strip_trailing_cr = getStrictBoolOption(global, obj, "stripTrailingCr", false)?;
        if (s := getOptionalStringOption(global, obj, "oldFileName")?) {
            old_name_s = s;
            has_old_name = true;
        }
        if (s := getOptionalStringOption(global, obj, "newFileName")?) {
            new_name_s = s;
            has_new_name = true;
        }
        if (s := getOptionalStringOption(global, obj, "oldHeader")?) {
            old_hdr_s = s;
            has_old_hdr = true;
        }
        if (s := getOptionalStringOption(global, obj, "newHeader")?) {
            new_hdr_s = s;
            has_new_hdr = true;
        }
    }

    if (has_old_hdr && hasLineBreak(old_hdr_s)) {
        return global.ERR(.INVALID_ARG_VALUE, "The property 'options.oldHeader' must not contain a line break", .{}).throw();
    }
    if (!has_old_name && !has_new_name && has_old_hdr) {
        return global.ERR(.INVALID_ARG_VALUE, "The property 'options.oldHeader' requires 'options.oldFileName' or 'options.newFileName'", .{}).throw();
    }
    if (has_new_hdr && hasLineBreak(new_hdr_s)) {
        return global.ERR(.INVALID_ARG_VALUE, "The property 'options.newHeader' must not contain a line break", .{}).throw();
    }
    if (!has_old_name && !has_new_name && has_new_hdr) {
        return global.ERR(.INVALID_ARG_VALUE, "The property 'options.newHeader' requires 'options.oldFileName' or 'options.newFileName'", .{}).throw();
    }

    let old_eff = stripCrIfNeeded(old_s, opts.strip_trailing_cr);
    const old_eg = DerefGuard{ ptr: unsafe { &old_eff } };
    let new_eff = stripCrIfNeeded(new_s, opts.strip_trailing_cr);
    const new_eg = DerefGuard{ ptr: unsafe { &new_eff } };

    const a = stringToUnits(old_eff);
    const b = stringToUnits(new_eff);
    const edits_opt = text_diff.diffTextIgnoring(.lines, a, b, opts.ignore, opts.max_edits);
    if (edits_opt == null) return JSValue.js_undefined;
    let edits = edits_opt.?;
    const es = edits.slice();
    if (es.len == 0) return bun.String.empty.toJS(global);

    const eff_old_name = if (has_old_name) old_name_s else new_name_s;
    const eff_new_name = if (has_new_name) new_name_s else old_name_s;
    const has_headers = has_old_name || has_new_name;
    const is_utf16 = old_eff.isUTF16() || new_eff.isUTF16() || (has_old_hdr && old_hdr_s.isUTF16()) || (has_new_hdr && new_hdr_s.isUTF16());

    let phs = patch.hunks(a, b, es, opts.context);
    const hs = phs.slice();

    if (!is_utf16) {
        let out_l1 = DiffVec<u8>.init();
        if (has_headers) {
            const old_utf8 = eff_old_name.toUTF8(bun.default_allocator);
            defer old_utf8.deinit();
            const new_utf8 = eff_new_name.toUTF8(bun.default_allocator);
            defer new_utf8.deinit();
            patch.writeFileHeaderLatin1(&out_l1, "--- ", old_utf8.slice(), old_hdr_s.latin1());
            patch.writeFileHeaderLatin1(&out_l1, "+++ ", new_utf8.slice(), new_hdr_s.latin1());
        }
        let i: usize = 0;
        while (i < hs.len) : (i += 1) {
            patch.writeHunkLatin1(&out_l1, &hs[i], old_eff.latin1(), new_eff.latin1());
        }
        patch.freePatchHunks(&phs);
        return cloneLatin1ToJS(global, out_l1.slice());
    } else {
        let out_u16 = DiffVec<u16>.init();
        if (has_headers) {
            const old_utf8 = eff_old_name.toUTF8(bun.default_allocator);
            defer old_utf8.deinit();
            const new_utf8 = eff_new_name.toUTF8(bun.default_allocator);
            defer new_utf8.deinit();
            let old_h_u16 = DiffVec<u16>.init();
            if (old_hdr_s.isUTF16()) {
                old_h_u16.appendSlice(old_hdr_s.utf16());
            } else {
                old_h_u16.appendAscii(old_hdr_s.latin1());
            }
            let new_h_u16 = DiffVec<u16>.init();
            if (new_hdr_s.isUTF16()) {
                new_h_u16.appendSlice(new_hdr_s.utf16());
            } else {
                new_h_u16.appendAscii(new_hdr_s.latin1());
            }
            patch.writeFileHeaderUtf16(&out_u16, "--- ", old_utf8.slice(), old_h_u16.slice());
            patch.writeFileHeaderUtf16(&out_u16, "+++ ", new_utf8.slice(), new_h_u16.slice());
        }
        let i: usize = 0;
        while (i < hs.len) : (i += 1) {
            patch.writeHunkUtf16(&out_u16, &hs[i], a, b);
        }
        patch.freePatchHunks(&phs);
        return cloneUtf16ToJS(global, out_u16.slice());
    }
}

// ───────────────────────────── parsePatch ─────────────────────────────

fn throwParseError(global: *JSGlobalObject, pe: *patch.ParseError): bun.JSError {
    let msg = DiffVec<u8>.init();
    patch.formatParseError(pe, &msg);
    pe.deinit();
    const err_val = global.createSyntaxErrorInstance("{s}", .{ msg.slice() });
    return global.throwValue(err_val);
}

pub fn parsePatchFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    let text_s = expectStringArg(global, callFrame.argument(0), "patch")?;
    const text_g = DerefGuard{ ptr: unsafe { &text_s } };

    const u = stringToUnits(text_s);
    const res = patch.parse(u);
    let files = DiffVec<patch.FilePatch>.init();
    switch (res) {
        .ok ok_files => files = move ok_files,
        .@"err" parse_err => {
            let pe_mut = move parse_err;
            return throwParseError(global, &pe_mut);
        },
    }

    const fs = files.slice();
    const has_lost_cr = fs.len > 0 && fs[fs.len - 1].lost_cr;
    let restored_l1 = DiffVec<u8>.init();
    let restored_u16 = DiffVec<u16>.init();
    let eff_units = u;
    if (has_lost_cr) {
        if (u.len() + 1 > MAX_STRING_LENGTH) {
            patch.freeFilePatches(&files);
            return global.throwOutOfMemory();
        }
        switch (u) {
            .latin1 s => {
                restored_l1.ensureCapacity(s.len + 1);
                restored_l1.appendSlice(s);
                restored_l1.push('\r');
                eff_units = CodeUnits{ latin1: restored_l1.slice() };
            },
            .utf16 s => {
                restored_u16.ensureCapacity(s.len + 1);
                restored_u16.appendSlice(s);
                restored_u16.push('\r');
                eff_units = CodeUnits{ utf16: restored_u16.slice() };
            },
        }
    }

    const out_arr = JSValue.createEmptyArray(global, fs.len)?;
    let fi: usize = 0;
    while (fi < fs.len) : (fi += 1) {
        const f = fs[fi];
        const obj = JSValue.createEmptyObject(global, 14);
        if (f.has_index) obj.put(global, ZigString.static("index"), cloneUtf16ToJS(global, f.index.slice())?);
        if (f.has_old_file_name) obj.put(global, ZigString.static("oldFileName"), cloneUtf16ToJS(global, f.old_file_name.slice())?);
        if (f.has_old_header) obj.put(global, ZigString.static("oldHeader"), cloneUtf16ToJS(global, f.old_header.slice())?);
        if (f.has_new_file_name) obj.put(global, ZigString.static("newFileName"), cloneUtf16ToJS(global, f.new_file_name.slice())?);
        if (f.has_new_header) obj.put(global, ZigString.static("newHeader"), cloneUtf16ToJS(global, f.new_header.slice())?);
        if (f.has_git) {
            if (f.git.has_old_mode) obj.put(global, ZigString.static("oldMode"), cloneUtf16ToJS(global, f.git.old_mode.slice())?);
            if (f.git.has_new_mode) obj.put(global, ZigString.static("newMode"), cloneUtf16ToJS(global, f.git.new_mode.slice())?);
            obj.put(global, ZigString.static("isGit"), JSValue.jsBoolean(true));
            if (f.git.is_rename) obj.put(global, ZigString.static("isRename"), JSValue.jsBoolean(true));
            if (f.git.is_copy) obj.put(global, ZigString.static("isCopy"), JSValue.jsBoolean(true));
            if (f.git.is_create) obj.put(global, ZigString.static("isCreate"), JSValue.jsBoolean(true));
            if (f.git.is_delete) obj.put(global, ZigString.static("isDelete"), JSValue.jsBoolean(true));
            if (f.git.is_binary) obj.put(global, ZigString.static("isBinary"), JSValue.jsBoolean(true));
        }
        const hs = f.hunks.slice();
        const hunks_arr = JSValue.createEmptyArray(global, hs.len)?;
        let hi: usize = 0;
        while (hi < hs.len) : (hi += 1) {
            const h = hs[hi];
            const ls = h.lines.slice();
            const lines_arr = JSValue.createEmptyArray(global, ls.len)?;
            let li: usize = 0;
            while (li < ls.len) : (li += 1) {
                const r = ls[li];
                const line_js = sliceUnitsToJS(global, eff_units, r.start, r.end)?;
                JSValue.putIndex(lines_arr, global, @as(u32, @intCast(li)), line_js)?;
            }
            const hobj = JSValue.createEmptyObject(global, 5);
            hobj.put(global, ZigString.static("oldStart"), JSValue.jsNumber(h.old_start));
            hobj.put(global, ZigString.static("oldLines"), JSValue.jsNumber(h.old_lines));
            hobj.put(global, ZigString.static("newStart"), JSValue.jsNumber(h.new_start));
            hobj.put(global, ZigString.static("newLines"), JSValue.jsNumber(h.new_lines));
            hobj.put(global, ZigString.static("lines"), lines_arr);
            JSValue.putIndex(hunks_arr, global, @as(u32, @intCast(hi)), hobj)?;
        }
        obj.put(global, ZigString.static("hunks"), hunks_arr);
        JSValue.putIndex(out_arr, global, @as(u32, @intCast(fi)), obj)?;
    }
    patch.freeFilePatches(&files);
    return out_arr;
}

// ───────────────────────────── applyPatch ─────────────────────────────

fn throwApplyError(global: *JSGlobalObject, ae: *patch.ApplyError): bun.JSError {
    switch (ae.*) {
        .invalid_operation inv => {
            return global.ERR(
                .INVALID_ARG_VALUE,
                "The property 'patch[{d}].lines[{d}]' must start with \" \", \"-\", \"+\" or \"\\\"",
                .{ inv.hunk, inv.line },
            ).throw();
        },
        .mismatch *m => {
            let reason_buf = DiffVec<u8>.init();
            patch.formatMismatch(&m.reason, &reason_buf);
            const h_num = m.hunk + 1;
            ae.deinit();
            return global.ERR(
                .PATCH_DOES_NOT_APPLY,
                "Hunk {d} does not apply: {s}",
                .{ h_num, reason_buf.slice() },
            ).throw();
        },
    }
}

fn runApply(global: *JSGlobalObject, source_s: bun.String, hunks_to_apply: []const patch.HunkToApply, use_utf16: bool): bun.JSError!JSValue {
    const src_u = stringToUnits(source_s);
    const max_str_len: usize = @as(usize, std.math.maxInt(i32));
    let est_len: usize = src_u.len();
    let hi: usize = 0;
    while (hi < hunks_to_apply.len) : (hi += 1) {
        const lines = hunks_to_apply[hi].lines;
        let li: usize = 0;
        while (li < lines.len) : (li += 1) {
            const line = lines[li];
            if (line.len() > 0 && line.at(0) == '+') {
                est_len = est_len +| line.len();
                if (est_len > max_str_len) {
                    return global.ERR(.STRING_TOO_LONG, "Cannot create a string longer than 0x7fffffff characters", .{}).throw();
                }
            }
        }
    }
    if (!use_utf16) {
        const res = patch.applyLatin1(src_u, hunks_to_apply);
        switch (res) {
            .ok ok_l1 => {
                let bytes = move ok_l1;
                return cloneLatin1ToJS(global, bytes.slice());
            },
            .@"err" ae1 => {
                let ae_mut = move ae1;
                return throwApplyError(global, &ae_mut);
            },
        }
    } else {
        const res = patch.applyUtf16(src_u, hunks_to_apply);
        switch (res) {
            .ok ok_u16 => {
                let units = move ok_u16;
                return cloneUtf16ToJS(global, units.slice());
            },
            .@"err" ae2 => {
                let ae_mut = move ae2;
                return throwApplyError(global, &ae_mut);
            },
        }
    }
}

struct OwnedLinesVec {
    items: DiffVec<CodeUnits>,

    fn deinit(*_) {
        _.items.~init();
    }
}

fn freeOwnedLinesVecs(vecs: *DiffVec<OwnedLinesVec>) {
    const s = vecs.sliceMut();
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i].deinit();
    }
    vecs.~init();
}

fn derefBunStringVec(strs: *DiffVec<bun.String>) {
    const s = strs.slice();
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i].deref();
    }
    strs.~init();
}

fn applyPatchText(global: *JSGlobalObject, source_s: bun.String, patch_s: bun.String): bun.JSError!JSValue {
    const u = stringToUnits(patch_s);
    const res = patch.parse(u);
    let files = DiffVec<patch.FilePatch>.init();
    switch (res) {
        .ok ok_f => files = move ok_f,
        .@"err" pe => {
            let pe_mut = move pe;
            return throwParseError(global, &pe_mut);
        },
    }

    const fs = files.slice();
    if (fs.len > 1) {
        const count = fs.len;
        patch.freeFilePatches(&files);
        return global.ERR(
            .INVALID_ARG_VALUE,
            "The argument 'patch' must change one file. Received a patch for {d} files",
            .{ count },
        ).throw();
    }
    if (fs.len == 1 && fs[0].isBinary()) {
        patch.freeFilePatches(&files);
        return global.ERR(
            .INVALID_ARG_VALUE,
            "The argument 'patch' must change a text file. Received a binary patch",
            .{},
        ).throw();
    }

    let restored_l1 = DiffVec<u8>.init();
    let restored_u16 = DiffVec<u16>.init();
    let eff_units = u;
    if (fs.len == 1 && fs[0].lost_cr) {
        switch (u) {
            .latin1 s => {
                restored_l1.ensureCapacity(s.len + 1);
                restored_l1.appendSlice(s);
                restored_l1.push('\r');
                eff_units = CodeUnits{ latin1: restored_l1.slice() };
            },
            .utf16 s => {
                restored_u16.ensureCapacity(s.len + 1);
                restored_u16.appendSlice(s);
                restored_u16.push('\r');
                eff_units = CodeUnits{ utf16: restored_u16.slice() };
            },
        }
    }

    const file_ptr: (*const patch.FilePatch)? = if (fs.len == 1) &fs[0] else null;
    const has_hunks = fs.len == 1 && !fs[0].hunks.isEmpty();
    if (!has_hunks && !patch.canLackHunks(eff_units, file_ptr)) {
        patch.freeFilePatches(&files);
        const err_val = global.createSyntaxErrorInstance(
            "The patch has no line that starts with \"@@ -start,lines +start,lines @@\"",
            .{},
        );
        return global.throwValue(err_val);
    }

    let line_vecs = DiffVec<OwnedLinesVec>.init();
    let hunks_to_apply = DiffVec<patch.HunkToApply>.init();
    if (has_hunks) {
        const hs = fs[0].hunks.slice();
        line_vecs.ensureCapacity(hs.len);
        hunks_to_apply.ensureCapacity(hs.len);
        let hi: usize = 0;
        while (hi < hs.len) : (hi += 1) {
            const ls = hs[hi].lines.slice();
            let lv = DiffVec<CodeUnits>.withCapacity(ls.len);
            let li: usize = 0;
            while (li < ls.len) : (li += 1) {
                lv.push(eff_units.sub(ls[li].start, ls[li].end));
            }
            line_vecs.push(OwnedLinesVec{ items: move lv });
        }
        const lv_slice = line_vecs.slice();
        hi = 0;
        while (hi < hs.len) : (hi += 1) {
            hunks_to_apply.push(patch.HunkToApply{
                old_start: @as(u32, @intCast(hs[hi].old_start)),
                lines: lv_slice[hi].items.slice(),
            });
        }
    }
    const use_utf16 = source_s.isUTF16() || patch_s.isUTF16();
    const out = runApply(global, source_s, hunks_to_apply.slice(), use_utf16);
    freeOwnedLinesVecs(&line_vecs);
    patch.freeFilePatches(&files);
    return out;
}

fn applyPatchHunksArray(global: *JSGlobalObject, source_s: bun.String, hunks_val: JSValue): bun.JSError!JSValue {
    let iter = jsc.JSArrayIterator.init(hunks_val, global)?;
    let owned_strings = DiffVec<bun.String>.init();
    let line_vecs = DiffVec<OwnedLinesVec>.init();
    let old_starts = DiffVec<u32>.init();
    let total_len: usize = 0;
    let any_utf16 = source_s.isUTF16();

    while (hunk_js := iter.next()?) {
        if (!hunk_js.isObject() || hunk_js.isArray()) {
            freeOwnedLinesVecs(&line_vecs);
            derefBunStringVec(&owned_strings);
            return global.ERR(.INVALID_ARG_TYPE, "The \"hunk\" argument must be of type object.", .{}).throw();
        }
        const os_opt = JSValue.get(hunk_js, global, "oldStart")?;
        if (os_opt == null || !os_opt.?.isNumber()) {
            freeOwnedLinesVecs(&line_vecs);
            derefBunStringVec(&owned_strings);
            return global.ERR(.INVALID_ARG_TYPE, "The \"hunk.oldStart\" property must be of type number.", .{}).throw();
        }
        const os_num = os_opt.?.asNumber();
        if (!(os_num >= 0.0) || os_num > 4294967295.0 || @trunc(os_num) != os_num) {
            freeOwnedLinesVecs(&line_vecs);
            derefBunStringVec(&owned_strings);
            return global.ERR(.OUT_OF_RANGE, "The value of \"hunk.oldStart\" is out of range.", .{}).throw();
        }
        old_starts.push(@as(u32, @intFromFloat(os_num)));

        const lines_opt = JSValue.get(hunk_js, global, "lines")?;
        if (lines_opt == null || !lines_opt.?.isArray()) {
            freeOwnedLinesVecs(&line_vecs);
            derefBunStringVec(&owned_strings);
            return global.ERR(.INVALID_ARG_TYPE, "The \"hunk.lines\" property must be an instance of Array.", .{}).throw();
        }
        let l_iter = jsc.JSArrayIterator.init(lines_opt.?, global)?;
        let lv = DiffVec<CodeUnits>.withCapacity(@as(usize, l_iter.len));
        while (line_js := l_iter.next()?) {
            if (!line_js.isString()) {
                lv.~init();
                freeOwnedLinesVecs(&line_vecs);
                derefBunStringVec(&owned_strings);
                return global.ERR(.INVALID_ARG_TYPE, "The \"hunk.lines\" elements must be of type string.", .{}).throw();
            }
            const ls = line_js.toBunString(global)?;
            total_len += ls.length();
            if (total_len > MAX_STRING_LENGTH) {
                ls.deref();
                lv.~init();
                freeOwnedLinesVecs(&line_vecs);
                derefBunStringVec(&owned_strings);
                return global.ERR(.STRING_TOO_LONG, "Cannot create a string longer than 0x7fffffff characters", .{}).throw();
            }
            if (ls.isUTF16()) any_utf16 = true;
            owned_strings.push(ls);
            lv.push(stringToUnits(ls));
        }
        line_vecs.push(OwnedLinesVec{ items: move lv });
    }

    let hunks_to_apply = DiffVec<patch.HunkToApply>.withCapacity(old_starts.len());
    const os_slice = old_starts.slice();
    const lv_slice = line_vecs.slice();
    let i: usize = 0;
    while (i < os_slice.len) : (i += 1) {
        hunks_to_apply.push(patch.HunkToApply{
            old_start: os_slice[i],
            lines: lv_slice[i].items.slice(),
        });
    }
    const out = runApply(global, source_s, hunks_to_apply.slice(), any_utf16);
    freeOwnedLinesVecs(&line_vecs);
    derefBunStringVec(&owned_strings);
    return out;
}

pub fn applyPatchFn(global: *JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!JSValue {
    let source_s = expectStringArg(global, callFrame.argument(0), "source")?;
    const source_g = DerefGuard{ ptr: unsafe { &source_s } };

    const patch_val = callFrame.argument(1);
    const options_val = callFrame.argument(2);

    // ApplyOptions: nonObjectAsEmpty: true, allowArray: true
    if (options_val.isObject()) {
        refuseOption(global, options_val, "fuzzFactor")?;
        refuseOption(global, options_val, "compareLine")?;
        if (ac := JSValue.get(options_val, global, "autoConvertLineEndings")?) {
            if (!ac.isUndefinedOrNull() && !ac.toBoolean()) {
                return global.ERR(.INVALID_ARG_VALUE, "The property 'options.autoConvertLineEndings' is not supported", .{}).throw();
            }
        }
    }

    if (patch_val.isString()) {
        let patch_s = patch_val.toBunString(global)?;
        const patch_g = DerefGuard{ ptr: unsafe { &patch_s } };
        return applyPatchText(global, source_s, patch_s);
    }

    if (patch_val.isArray()) {
        return applyPatchHunksArray(global, source_s, patch_val);
    }

    if (patch_val.isObject()) {
        if (bin_val := JSValue.get(patch_val, global, "isBinary")?) {
            if (!bin_val.isUndefined()) {
                if (!bin_val.isBoolean()) {
                    return global.ERR(.INVALID_ARG_TYPE, "The \"patch.isBinary\" property must be of type boolean.", .{}).throw();
                }
                if (bin_val.toBoolean()) {
                    return global.ERR(
                        .INVALID_ARG_VALUE,
                        "The argument 'patch' must change a text file. Received a binary patch",
                        .{},
                    ).throw();
                }
            }
        }
        const hunks_opt = JSValue.get(patch_val, global, "hunks")?;
        if (hunks_opt == null || !hunks_opt.?.isArray()) {
            return global.ERR(
                .INVALID_ARG_TYPE,
                "The \"patch\" argument must be a string, a file from parsePatch() or an array of hunks.",
                .{},
            ).throw();
        }
        return applyPatchHunksArray(global, source_s, hunks_opt.?);
    }

    return global.ERR(
        .INVALID_ARG_TYPE,
        "The \"patch\" argument must be a string, a file from parsePatch() or an array of hunks.",
        .{},
    ).throw();
}
