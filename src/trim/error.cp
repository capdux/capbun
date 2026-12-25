// Source: bun-v1.5.0 src/trim/error.rs | Eco: decouple
//! Structured trim error hierarchy, spell-check edit distance suggestions,
//! and deterministic human-readable diagnostic formatting.

import removable from "./removable_features/mod.cp";
import exe_error from "../exe_format/error.cp";

const Feature = removable.Feature;
const TrimFeature = removable.TrimFeature;
const ALL_FEATURES = removable.ALL_FEATURES;
const ALL_TRIM_FEATURES = removable.ALL_TRIM_FEATURES;
const ExeFormatError = exe_error.ExeFormatError;

/// RAII owned immutable byte slice (replaces Rust `Box<[u8]>`).
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{ ptr: null, len_val: 0 };
    }

    static fn fromSlice(bytes: []const u8): OwnedBytes {
        if (bytes.len == 0) return OwnedBytes.empty();
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, bytes.len) catch @panic("OOM");
            @memcpy(mem, bytes);
            return OwnedBytes{ ptr: mem.ptr, len_val: bytes.len };
        }
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const u8 {
        if (_.len_val == 0) { const z: [0]u8 = undefined; return z[0..0]; }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const z: [0]u8 = undefined;
        return z[0..0];
    }

    fn clone(): OwnedBytes {
        return OwnedBytes.fromSlice(_.slice());
    }

    fn eqlBytes(other: []const u8): bool {
        return std.mem.eql(u8, _.slice(), other);
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe { std.heap.c_allocator.free(p[0.._.len_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

/// RAII growable list of `OwnedBytes` with cascading element destruction (replaces `Vec<Box<[u8]>>`).
pub struct OwnedByteList {
    ptr: ([*]OwnedBytes!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedByteList {
        return OwnedByteList{ ptr: null, len_val: 0, cap_val: 0 };
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const OwnedBytes {
        if (_.len_val == 0) { const z: [0]OwnedBytes = undefined; return z[0..0]; }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const z: [0]OwnedBytes = undefined;
        return z[0..0];
    }

    fn push(*_, move item: OwnedBytes) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(OwnedBytes, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap_val]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }

    fn containsBytes(target: []const u8): bool {
        const items = _.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].eqlBytes(target)) return true;
        }
        return false;
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    unsafe { p[i].~init(); }
                }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// RAII growable byte output buffer (replaces `&mut Vec<u8>`).
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf {
        return ByteBuf{ ptr: null, len_val: 0, cap_val: 0 };
    }

    static fn fromSlice(bytes: []const u8): ByteBuf {
        let buf = ByteBuf.init();
        buf.extendFromSlice(bytes);
        return move buf;
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const u8 {
        if (_.len_val == 0) { const z: [0]u8 = undefined; return z[0..0]; }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const z: [0]u8 = undefined;
        return z[0..0];
    }

    fn ensureCapacity(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let new_mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old_ptr := _.ptr) {
                    @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                    std.heap.c_allocator.free(old_ptr[0.._.cap_val]);
                }
            }
            _.ptr = new_mem.ptr;
            _.cap_val = new_cap;
        }
    }

    fn push(*_, byte: u8) {
        _.ensureCapacity(_.len_val + 1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = byte; }
            _.len_val += 1;
        }
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        _.ensureCapacity(_.len_val + bytes.len);
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + bytes.len], bytes); }
            _.len_val += bytes.len;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// RAII temporary DP row for Levenshtein edit distance.
struct UsizeRow {
    ptr: ([*]usize!)? = null,
    len_val: usize = 0,

    static fn initSeq(count: usize): UsizeRow {
        if (count == 0) return UsizeRow{ ptr: null, len_val: 0 };
        unsafe {
            let mem = std.heap.c_allocator.alloc(usize, count) catch @panic("OOM");
            let i: usize = 0;
            while (i < count) : (i += 1) {
                mem[i] = i;
            }
            return UsizeRow{ ptr: mem.ptr, len_val: count };
        }
    }

    fn sliceMut(*_): []usize {
        if (_.len_val == 0) { let z: [0]usize = undefined; return z[0..0]; }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let z: [0]usize = undefined;
        return z[0..0];
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe { std.heap.c_allocator.free(p[0.._.len_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

/// Errors caused by invalid user trim configuration or incompatible template requests.
pub union(enum) TrimRequestError {
    UnknownName: OwnedBytes,
    UnknownNames: OwnedByteList,
    /// Names given to `--trim-without`, which takes the names of `Feature`.
    UnknownFeatures: OwnedByteList,
    AllowedAndRemoved: TrimFeature,
    UnknownLocale: OwnedBytes,
    MissingFromTemplate: Feature,
    TemplateWithoutProgramFeature: Feature,

    static fn forUnknownNames(names: []const []const u8): TrimRequestError? {
        let distinct = keepFirstOccurrences(names);
        if (distinct.len() == 0) return null;
        if (distinct.len() == 1) {
            const first = distinct.slice()[0].clone();
            return TrimRequestError{ UnknownName: move first };
        }
        return TrimRequestError{ UnknownNames: move distinct };
    }

    static fn forUnknownFeatures(names: []const []const u8): TrimRequestError? {
        let distinct = keepFirstOccurrences(names);
        if (distinct.isEmpty()) return null;
        return TrimRequestError{ UnknownFeatures: move distinct };
    }

    ~init() {
        switch (_) {
            .UnknownName => |*b| { b.~init(); },
            .UnknownNames => |*list| { list.~init(); },
            .UnknownFeatures => |*list| { list.~init(); },
            .UnknownLocale => |*tag| { tag.~init(); },
            else => {},
        }
    }
}

/// Reasons why a Bun executable cannot be trimmed.
pub enum UnsupportedReason: u8 {
    NoTrimTable = 0,
    FeatureListMismatch = 1,
    AlreadyTrimmed = 2,
    UnrecognizedExecutable = 3,

    fn label(): []const u8 {
        return switch (_) {
            .NoTrimTable => "NoTrimTable",
            .FeatureListMismatch => "FeatureListMismatch",
            .AlreadyTrimmed => "AlreadyTrimmed",
            .UnrecognizedExecutable => "UnrecognizedExecutable",
        };
    }
}

/// Internal invariant or executable format failures during trimming.
pub union(enum) TrimInternalError {
    MalformedTable,
    RangeOutsideImage,
    MalformedIcuData,
    Format: ExeFormatError,

    fn errName(): []const u8 {
        return switch (_) {
            .MalformedTable => "MalformedTable",
            .RangeOutsideImage => "RangeOutsideImage",
            .MalformedIcuData => "MalformedIcuData",
            .Format e => e.errName(),
        };
    }
}

/// Top-level error returned by trimming operations.
pub union(enum) TrimError {
    Request: TrimRequestError,
    Unsupported: UnsupportedReason,
    Internal: TrimInternalError,

    static fn fromRequest(move req: TrimRequestError): TrimError {
        return TrimError{ Request: move req };
    }

    static fn fromUnsupported(reason: UnsupportedReason): TrimError {
        return TrimError{ Unsupported: reason };
    }

    static fn fromInternal(internal: TrimInternalError): TrimError {
        return TrimError{ Internal: internal };
    }

    static fn fromFormat(fmt_err: ExeFormatError): TrimError {
        return TrimError{ Internal: TrimInternalError{ Format: fmt_err } };
    }

    fn writeMessage(out: *ByteBuf) {
        switch (_) {
            .Request req => writeRequestError(req, out),
            .Unsupported reason => {
                out.extendFromSlice("this build of Bun doesn't support --trim (");
                out.extendFromSlice(reason.label());
                out.push(')');
            },
            .Internal internal => {
                out.extendFromSlice("--trim failed (");
                out.extendFromSlice(internal.errName());
                out.extendFromSlice("). This is a bug in Bun, please report it");
            },
        }
    }

    ~init() {
        switch (_) {
            .Request => |*req| { req.~init(); },
            else => {},
        }
    }
}

fn writeRequestError(req: TrimRequestError, out: *ByteBuf) {
    switch (req) {
        .UnknownName item => {
            const bytes = item.slice();
            out.extendFromSlice("compile.trim: unknown name ");
            writeQuoted(out, bytes);
            if (closest := findClosestTrimFeatureName(bytes)) {
                writeSuggestion(out, closest);
            } else {
                writeValidNames(out);
            }
        },
        .UnknownFeatures list => {
            const items = list.slice();
            const noun: []const u8 = if (items.len == 1) "feature " else "features ";
            out.extendFromSlice("--trim-without: unknown ");
            out.extendFromSlice(noun);
            writeQuotedOwnedList(out, items);
            if (items.len == 1) {
                if (closest := findClosestFeatureName(items[0].slice())) {
                    writeSuggestion(out, closest);
                }
            }
        },
        .UnknownNames list => {
            out.extendFromSlice("compile.trim: unknown names ");
            writeQuotedOwnedList(out, list.slice());
            writeValidNames(out);
        },
        .AllowedAndRemoved tf => {
            out.extendFromSlice("compile.trim: ");
            writeQuoted(out, tf.label());
            out.extendFromSlice(" is listed in both allow and remove");
        },
        .UnknownLocale tag => {
            out.extendFromSlice("compile.trim: this build of Bun has no data for the locale ");
            writeQuoted(out, tag.slice());
        },
        .MissingFromTemplate feat => {
            out.extendFromSlice("the Bun executable that this build starts from doesn't have ");
            out.extendFromSlice(feat.text());
            out.extendFromSlice(", which this executable needs");
        },
        .TemplateWithoutProgramFeature feat => {
            out.extendFromSlice("a template keeps everything that a program can use, so it can't leave out ");
            out.extendFromSlice(feat.text());
        },
    }
}

fn keepFirstOccurrences(names: []const []const u8): OwnedByteList {
    let distinct = OwnedByteList.init();
    for (entry of names) {
        if (!distinct.containsBytes(entry)) {
            distinct.push(OwnedBytes.fromSlice(entry));
        }
    }
    return move distinct;
}

pub fn writeQuotedList(out: *ByteBuf, names: []const []const u8) {
    const count = names.len;
    let index: usize = 0;
    while (index < count) : (index += 1) {
        if (index > 0) {
            const separator: []const u8 = if (index + 1 == count) " and " else ", ";
            out.extendFromSlice(separator);
        }
        writeQuoted(out, names[index]);
    }
}

fn writeQuotedOwnedList(out: *ByteBuf, items: []const OwnedBytes) {
    const count = items.len;
    let index: usize = 0;
    while (index < count) : (index += 1) {
        if (index > 0) {
            const separator: []const u8 = if (index + 1 == count) " and " else ", ";
            out.extendFromSlice(separator);
        }
        writeQuoted(out, items[index].slice());
    }
}

fn writeQuoted(out: *ByteBuf, raw: []const u8) {
    out.push('"');
    out.extendFromSlice(raw);
    out.push('"');
}

fn eqIgnoreAsciiCase(a: u8, b: u8): bool {
    const la: u8 = if (a >= 'A' && a <= 'Z') a + 32 else a;
    const lb: u8 = if (b >= 'A' && b <= 'Z') b + 32 else b;
    return la == lb;
}

/// ASCII case-insensitive Levenshtein edit distance.
pub fn editDistance(a: []const u8, b: []const u8): usize {
    let row_buf = UsizeRow.initSeq(b.len + 1);
    let row = row_buf.sliceMut();
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const src_byte = a[i];
        let diagonal = row[0];
        row[0] = i + 1;
        let j: usize = 0;
        while (j < b.len) : (j += 1) {
            const subst_cost: usize = if (eqIgnoreAsciiCase(src_byte, b[j])) 0 else 1;
            const substituted = diagonal + subst_cost;
            diagonal = row[j + 1];
            const min_del_sub = if (substituted < diagonal + 1) substituted else diagonal + 1;
            row[j + 1] = if (min_del_sub < row[j] + 1) min_del_sub else row[j] + 1;
        }
    }
    return row[b.len];
}

fn maxAllowedDistance(len: usize): usize {
    const third = len / 3;
    return if (third > 1) third else 1;
}

pub fn findClosestTrimFeatureName(raw: []const u8): ([]const u8)? {
    let best_dist: usize = std.math.maxInt(usize);
    let best_name: ([]const u8)? = null;
    for (tf of ALL_TRIM_FEATURES) {
        const cand = tf.label();
        const dist = editDistance(raw, cand);
        if (dist < best_dist) {
            best_dist = dist;
            best_name = cand;
        }
    }
    if (best_dist <= maxAllowedDistance(raw.len)) return best_name;
    return null;
}

pub fn findClosestFeatureName(raw: []const u8): ([]const u8)? {
    let best_dist: usize = std.math.maxInt(usize);
    let best_name: ([]const u8)? = null;
    for (feat of ALL_FEATURES) {
        const cand = feat.label();
        const dist = editDistance(raw, cand);
        if (dist < best_dist) {
            best_dist = dist;
            best_name = cand;
        }
    }
    if (best_dist <= maxAllowedDistance(raw.len)) return best_name;
    return null;
}

fn writeSuggestion(out: *ByteBuf, closest: []const u8) {
    out.extendFromSlice(". Did you mean ");
    writeQuoted(out, closest);
    out.push('?');
}

fn writeValidNames(out: *ByteBuf) {
    out.extendFromSlice(". Valid names are ");
    let index: usize = 0;
    while (index < ALL_TRIM_FEATURES.len) : (index += 1) {
        if (index > 0) out.extendFromSlice(", ");
        writeQuoted(out, ALL_TRIM_FEATURES[index].label());
    }
}

/// Self-check mirroring `error.rs::tests`: edit distance, spelling suggestions,
/// first-occurrence deduplication, quoted lists, and formatted diagnostic messages.
pub fn verifyErrorSelfCheck(): bool {
    if (editDistance("", "") != 0) return false;
    if (editDistance("", "sql") != 3) return false;
    if (editDistance("SQLite", "sqlite") != 0) return false;
    if (editDistance("kitten", "sitting") != 3) return false;

    if (closest := findClosestTrimFeatureName("htmlrewriter")) {
        if (!std.mem.eql(u8, closest, "html-rewriter")) return false;
    } else return false;
    if (findClosestTrimFeatureName("no-such-feature") != null) return false;

    let q_out = ByteBuf.init();
    const q_names: [3][]const u8 = [ "ffi", "sqlite", "sql" ];
    writeQuotedList(*q_out, &q_names);
    if (!std.mem.eql(u8, q_out.slice(), "\"ffi\", \"sqlite\" and \"sql\"")) return false;

    let msg_out = ByteBuf.init();
    const fmt_err = TrimError.fromFormat(ExeFormatError.fromImage("CutNotAligned"));
    fmt_err.writeMessage(*msg_out);
    if (!std.mem.eql(u8, msg_out.slice(), "--trim failed (CutNotAligned). This is a bug in Bun, please report it")) {
        return false;
    }

    const dup_names: [4][]const u8 = [ "nothing", "nobody", "nowhere", "nothing" ];
    const dedup_err = TrimRequestError.forUnknownNames(&dup_names);
    if (dedup_err == null) return false;
    return true;
}
