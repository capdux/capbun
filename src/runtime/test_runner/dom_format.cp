// Source: bun-v1.5.0 src/runtime/test_runner/dom_format.rs | Eco: bun-only

//! Prints DOM nodes and collections like pretty-format's `DOMElement` and `DOMCollection` plugins.

import bun from "bun";
import pretty_format_mod from "../../test_runner/pretty_format.zig";

const jsc = bun.jsc;
const PrettyFormatter = pretty_format_mod.PrettyFormatter;

pub type JSGlobalObjectPtr = *!?;
pub type FormatterHandle = *!?;
pub type WriterHandle = *!?;
pub type BunStringHandle = *!?;
pub type JSObjectCellPtr = *!?;
pub type PropertyIteratorHandle = *!?;
pub type JSValue = i64;

pub const WriteAllFn = *const fn (ctx: *!?, ptr: ([*]const u8!)?, len: usize) callconv(.c) void;

pub struct WriterSink {
    ctx: *!?,
    write_all: WriteAllFn,

    static fn ioWriterWriteAll(ctx: *!?, ptr: ([*]const u8!)?, len: usize) callconv(.c) {
        if (len == 0) return;
        const p = ptr ?? return;
        const w: *std.Io.Writer = unsafe { @ptrCast(@alignCast(ctx.?)) };
        w.writeAll(unsafe { p[0..len] }) catch {};
    }

    pub static fn fromIoWriter(w: *std.Io.Writer): WriterSink {
        return WriterSink{
            ctx: unsafe { @ptrCast(w) },
            write_all: WriterSink.ioWriterWriteAll,
        };
    }
}

pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const MAX_MESSAGE_LENGTH: usize = 10_000;
pub const MAX_INDENT: u32 = 100;
pub const ELLIPSIS: string = "\xe2\x80\xa6";

pub err JsError {
    Thrown,
    Terminated,
    OutOfMemory,
}

pub enum SnapshotFormat: u8 {
    Jest = 0,
    Vitest = 1,
    PrettyFormat = 2,

    fn isPrettyFormat(): bool {
        return _ == SnapshotFormat.PrettyFormat;
    }
}

pub enum Layout: u8 {
    Indented = 0,
    /// pretty-format's `min` option.
    Min = 1,
    /// `min` too. See `pretty_format::Formatter::is_inline`.
    Inline = 2,
}

pub enum HostKind: u8 {
    Console = 0,
    PrettyFormat = 1,
}

pub enum JSType: u8 {
    FinalObject = 0,
    CompiledObject = 1,
    ProxyObject = 2,
    Array = 3,
    InternalFunction = 4,
    Other = 5,
}

pub enum DomKind: u8 {
    None = 0,
    Element = 1,
    Fragment = 2,
    Text = 3,
    Comment = 4,
    List = 5,
    NamedNodeMap = 6,
    Record = 7,
}

pub enum PrintedKind: u8 {
    String = 0,
    Other = 1,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
}

@c pub struct EntryRaw {
    key: BunStringHandle,
    val_kind: u8,
    str_val: BunStringHandle,
    bytes_val: RawBytes,
}

@c pub struct JsGetResult {
    status: u8, // 0 = none, 1 = some, 2 = thrown, 3 = terminated
    value: JSValue,
}

@c pub struct JsStringResult {
    status: u8, // 0 = ok, 1 = thrown, 2 = terminated
    value: BunStringHandle,
}

@c pub struct JsIterNextResult {
    status: u8, // 0 = done, 1 = entry, 2 = thrown, 3 = terminated
    key: BunStringHandle,
    value: JSValue,
}

pub const ItemCallback = *const fn (ctx: *!?, item: JSValue) callconv(.c) u8;

const DomPropsIter = jsc.JSPropertyIterator({
    skip_empty_name: false,
    include_value: true,
});

struct ForEachBridgeCtx {
    cb: ItemCallback,
    inner_ctx: *!?,
    status: u8 = 0,
}

fn forEachBridgeCallback(_: *jsc.VM, _: *jsc.JSGlobalObject, raw_ctx: *!?, next_val: jsc.JSValue) callconv(.c) {
    const bridge: *ForEachBridgeCtx = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    if (bridge.status != 0) return;
    bridge.status = bridge.cb(bridge.inner_ctx, @intFromEnum(next_val));
}

fn jsValueFromRaw(raw: JSValue): jsc.JSValue {
    return @enumFromInt(raw);
}

fn jsErrToStatus(e: bun.JSError): u8 {
    if (e == error.JSTerminated) return 2;
    if (e == error.OutOfMemory) return 3;
    return 1;
}

fn boxBunString(s: bun.String): BunStringHandle {
    const boxed = bun.default_allocator.create(bun.String) catch return null;
    boxed.* = s;
    return unsafe { @ptrCast(boxed) };
}

fn copyIntoRawBytes(out_ptr: *RawBytes!, slice: []const u8): u8 {
    if (slice.len == 0) {
        unsafe { out_ptr.* = RawBytes{ ptr: null, len: 0, cap: 0 }; }
        return 0;
    }
    const buf = bun.default_allocator.alloc(u8, slice.len) catch return 3;
    @memcpy(buf, slice);
    unsafe { out_ptr.* = RawBytes{ ptr: buf.ptr, len: buf.len, cap: buf.len }; }
    return 0;
}

fn Bun__DomFormat__allocBytes(cap: usize): ([*]u8!)? {
    if (cap == 0) return null;
    const s = bun.default_allocator.alloc(u8, cap) catch return null;
    return s.ptr;
}

fn Bun__DomFormat__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)? {
    if (p := ptr) {
        const old_slice = unsafe { p[0..old_cap] };
        const next = bun.default_allocator.realloc(old_slice, new_cap) catch return null;
        return next.ptr;
    }
    return Bun__DomFormat__allocBytes(new_cap);
}

fn Bun__DomFormat__freeBytes(ptr: ([*]u8!)?, cap: usize) {
    if (p := ptr) {
        if (cap > 0) {
            bun.default_allocator.free(unsafe { p[0..cap] });
        }
    }
}

fn Bun__DomFormat__allocEntries(cap: usize): ([*]EntryRaw!)? {
    if (cap == 0) return null;
    const s = bun.default_allocator.alloc(EntryRaw, cap) catch return null;
    return s.ptr;
}

fn Bun__DomFormat__reallocEntries(ptr: ([*]EntryRaw!)?, old_cap: usize, new_cap: usize): ([*]EntryRaw!)? {
    if (p := ptr) {
        const old_slice = unsafe { p[0..old_cap] };
        const next = bun.default_allocator.realloc(old_slice, new_cap) catch return null;
        return next.ptr;
    }
    return Bun__DomFormat__allocEntries(new_cap);
}

fn Bun__DomFormat__freeEntries(ptr: ([*]EntryRaw!)?, cap: usize) {
    if (p := ptr) {
        if (cap > 0) {
            bun.default_allocator.free(unsafe { p[0..cap] });
        }
    }
}

fn Bun__DomFormat__stackCheckSafe(): bool {
    return bun.StackCheck.init().isSafeToRecurse();
}

fn Bun__DomFormat__throwStackOverflow(global: JSGlobalObjectPtr): u8 {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    if (g.throwStackOverflow() == error.JSError) {}
    return 1;
}

fn Bun__DomFormat__clearExceptionExceptTermination(global: JSGlobalObjectPtr): bool {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    return g.clearExceptionExceptTermination();
}

fn Bun__DomFormat__elementLengthUtf8IntoUtf16(ptr: ([*]const u8!)?, len: usize): usize {
    if (len == 0) return 0;
    const p = ptr ?? return 0;
    return bun.strings.elementLengthUTF8IntoUTF16(unsafe { p[0..len] });
}

fn Bun__DomFormat__writerWriteAll(writer: WriterHandle, ptr: ([*]const u8!)?, len: usize) {
    if (len == 0) return;
    const sink: *WriterSink = unsafe { @ptrCast(@alignCast(writer.?)) };
    sink.write_all(sink.ctx, ptr, len);
}

fn Bun__DomFormat__consoleGlobal(fmt: FormatterHandle): JSGlobalObjectPtr {
    const f: *jsc.ConsoleObject.Formatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    return unsafe { @ptrCast(f.globalThis) };
}

fn Bun__DomFormat__consoleDepth(fmt: FormatterHandle): u32 {
    const f: *jsc.ConsoleObject.Formatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    return @as(u32, f.depth);
}

fn Bun__DomFormat__consoleAddForNewLine(fmt: FormatterHandle, len: usize) {
    const f: *jsc.ConsoleObject.Formatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    f.addForNewLine(len);
}

fn Bun__DomFormat__consolePrint(fmt: FormatterHandle, out_ptr: *RawBytes!, value: JSValue): u8 {
    const f: *jsc.ConsoleObject.Formatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    const global = f.globalThis;
    const js_val = jsValueFromRaw(value);
    const tag = jsc.ConsoleObject.Formatter.Tag.get(js_val, global) catch e => {
        return jsErrToStatus(e);
    };
    let alloc_w = std.Io.Writer.Allocating.init(bun.default_allocator);
    defer alloc_w.deinit();
    const prev_single_line = f.single_line;
    defer f.single_line = prev_single_line;
    f.single_line = true;
    f.format(tag, *std.Io.Writer, &alloc_w.writer, js_val, global, false) catch e => {
        return jsErrToStatus(e);
    };
    return copyIntoRawBytes(out_ptr, alloc_w.written());
}

fn Bun__DomFormat__prettyGlobal(fmt: FormatterHandle): JSGlobalObjectPtr {
    const f: *PrettyFormatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    return unsafe { @ptrCast(f.globalThis) };
}

fn Bun__DomFormat__prettyFormat(fmt: FormatterHandle): u8 {
    * = fmt;
    return @intFromEnum(SnapshotFormat.Jest);
}

fn Bun__DomFormat__prettyIndent(fmt: FormatterHandle): u32 {
    const f: *PrettyFormatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    return f.indent;
}

fn Bun__DomFormat__prettyDepth(fmt: FormatterHandle): u32 {
    const f: *PrettyFormatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    return f.indent;
}

fn Bun__DomFormat__prettyIsInline(fmt: FormatterHandle): bool {
    * = fmt;
    return false;
}

fn Bun__DomFormat__prettyMaxDepth(fmt: FormatterHandle): u32 {
    * = fmt;
    return std.math.maxInt(u32);
}

fn Bun__DomFormat__prettyMaxWidth(fmt: FormatterHandle): u32 {
    * = fmt;
    return std.math.maxInt(u32);
}

fn Bun__DomFormat__prettyCountCopied(fmt: FormatterHandle, len: usize): u8 {
    * = fmt;
    * = len;
    return 0;
}

fn Bun__DomFormat__prettyCheckLength(fmt: FormatterHandle, printed: usize, copied: usize): u8 {
    * = fmt;
    * = printed;
    * = copied;
    return 0;
}

fn Bun__DomFormat__prettyPrint(fmt: FormatterHandle, out_ptr: *RawBytes!, value: JSValue, indent: u32, depth: u32): u8 {
    * = depth;
    const f: *PrettyFormatter = unsafe { @ptrCast(@alignCast(fmt.?)) };
    const global = f.globalThis;
    const js_val = jsValueFromRaw(value);
    const tag = PrettyFormatter.Tag.get(js_val, global) catch e => {
        return jsErrToStatus(e);
    };
    let alloc_w = std.Io.Writer.Allocating.init(bun.default_allocator);
    defer alloc_w.deinit();
    const prev_indent = f.indent;
    const prev_quote_strings = f.quote_strings;
    defer {
        f.indent = prev_indent;
        f.quote_strings = prev_quote_strings;
    }
    f.indent = indent;
    f.quote_strings = true;
    f.format(tag, *std.Io.Writer, &alloc_w.writer, js_val, global, false) catch e => {
        return jsErrToStatus(e);
    };
    return copyIntoRawBytes(out_ptr, alloc_w.written());
}

fn Bun__DomFormat__isUnquotableKey(ptr: ([*]const u8!)?, len: usize): bool {
    if (len == 0) return false;
    const p = ptr ?? return false;
    const key = unsafe { p[0..len] };
    if (bytesEq(key, "__proto__")) return false;
    const first = key[0];
    if (first >= '0' && first <= '9') return false;
    let i: usize = 0;
    while (i < key.len) : (i += 1) {
        const c = key[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

fn Bun__DomFormat__valueJsType(value: JSValue): u8 {
    const jt = jsValueFromRaw(value).jsType();
    if (jt == .FinalObject) return @intFromEnum(JSType.FinalObject);
    if (jt == .ProxyObject) return @intFromEnum(JSType.ProxyObject);
    if (jt == .Array) return @intFromEnum(JSType.Array);
    if (jt == .InternalFunction) return @intFromEnum(JSType.InternalFunction);
    return @intFromEnum(JSType.Other);
}

fn Bun__DomFormat__valueIsString(value: JSValue): bool {
    return jsValueFromRaw(value).isString();
}

fn Bun__DomFormat__valueIsObject(value: JSValue): bool {
    return jsValueFromRaw(value).isObject();
}

fn Bun__DomFormat__valueIsUndefined(value: JSValue): bool {
    return jsValueFromRaw(value).isUndefined();
}

fn Bun__DomFormat__valueIsCallable(value: JSValue): bool {
    return jsValueFromRaw(value).isCallable();
}

fn Bun__DomFormat__valueGetNumber(value: JSValue, out_num: *f64!): bool {
    if (n := jsValueFromRaw(value).getNumber()) {
        unsafe { out_num.* = n; }
        return true;
    }
    return false;
}

fn Bun__DomFormat__valueToBoolean(value: JSValue): bool {
    return jsValueFromRaw(value).toBoolean();
}

fn Bun__DomFormat__valueGetObject(value: JSValue): JSObjectCellPtr {
    if (obj := jsValueFromRaw(value).getObject()) {
        return unsafe { @ptrCast(obj) };
    }
    return null;
}

fn Bun__DomFormat__valueGetProp(global: JSGlobalObjectPtr, value: JSValue, name_ptr: ([*]const u8!)?, name_len: usize, out: *JsGetResult!) {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    let name: []const u8 = "";
    if (name_len > 0) {
        if (p := name_ptr) {
            name = unsafe { p[0..name_len] };
        }
    }
    const opt = jsValueFromRaw(value).get(g, name) catch e => {
        unsafe {
            out.* = JsGetResult{
                status: if (e == error.JSTerminated) 3 else 2,
                value: JSVALUE_UNDEFINED,
            };
        }
        return;
    };
    if (v := opt) {
        unsafe { out.* = JsGetResult{ status: 1, value: @intFromEnum(v) }; }
    } else {
        unsafe { out.* = JsGetResult{ status: 0, value: JSVALUE_UNDEFINED }; }
    }
}

fn Bun__DomFormat__valueGetIndex(global: JSGlobalObjectPtr, value: JSValue, idx: u32, out: *JsGetResult!) {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    const v = jsValueFromRaw(value).getIndex(g, idx) catch e => {
        unsafe {
            out.* = JsGetResult{
                status: if (e == error.JSTerminated) 3 else 2,
                value: JSVALUE_UNDEFINED,
            };
        }
        return;
    };
    unsafe { out.* = JsGetResult{ status: 1, value: @intFromEnum(v) }; }
}

fn Bun__DomFormat__valueToBunString(global: JSGlobalObjectPtr, value: JSValue, out: *JsStringResult!) {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    const s = jsValueFromRaw(value).toBunString(g) catch e => {
        unsafe {
            out.* = JsStringResult{
                status: if (e == error.JSTerminated) 2 else 1,
                value: null,
            };
        }
        return;
    };
    const h = boxBunString(s);
    if (h == null) {
        s.deref();
        unsafe { out.* = JsStringResult{ status: 1, value: null }; }
        return;
    }
    unsafe { out.* = JsStringResult{ status: 0, value: h }; }
}

fn Bun__DomFormat__valueCallHasIs(global: JSGlobalObjectPtr, fn_val: JSValue, this_val: JSValue, out_bool: *bool!): u8 {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    const f = jsValueFromRaw(fn_val);
    const self_val = jsValueFromRaw(this_val);
    const arg = bun.String.static("is").toJS(g) catch e => {
        return jsErrToStatus(e);
    };
    let args: [1]jsc.JSValue = [arg];
    const res = f.call(g, self_val, args[0..1]) catch e => {
        return jsErrToStatus(e);
    };
    unsafe { out_bool.* = res.toBoolean(); }
    return 0;
}

fn Bun__DomFormat__valueIsIterable(global: JSGlobalObjectPtr, value: JSValue, out_bool: *bool!): u8 {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    const res = jsValueFromRaw(value).isIterable(g) catch e => {
        return jsErrToStatus(e);
    };
    unsafe { out_bool.* = res; }
    return 0;
}

fn Bun__DomFormat__valueTryForEach(global: JSGlobalObjectPtr, value: JSValue, cb: ItemCallback, ctx: *!?): u8 {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    let bridge = ForEachBridgeCtx{
        cb: cb,
        inner_ctx: ctx,
        status: 0,
    };
    jsValueFromRaw(value).forEach(g, unsafe { @ptrCast(&bridge) }, forEachBridgeCallback) catch e => {
        return jsErrToStatus(e);
    };
    return bridge.status;
}

fn Bun__DomFormat__stringEmpty(): BunStringHandle {
    return boxBunString(bun.String.empty);
}

fn Bun__DomFormat__stringClone(s: BunStringHandle): BunStringHandle {
    if (s == null) return boxBunString(bun.String.empty);
    const bs: *const bun.String = unsafe { @ptrCast(@alignCast(s.?)) };
    let copy = bs.*;
    copy.ref();
    return boxBunString(copy);
}

fn Bun__DomFormat__stringDrop(s: BunStringHandle) {
    if (s == null) return;
    const bs: *bun.String = unsafe { @ptrCast(@alignCast(s.?)) };
    bs.deref();
    bun.default_allocator.destroy(bs);
}

fn Bun__DomFormat__stringEqAscii(s: BunStringHandle, ascii_ptr: ([*]const u8!)?, ascii_len: usize): bool {
    if (s == null) return ascii_len == 0;
    const bs: *const bun.String = unsafe { @ptrCast(@alignCast(s.?)) };
    if (ascii_len == 0) return bs.isEmpty();
    const p = ascii_ptr ?? return false;
    const ascii = unsafe { p[0..ascii_len] };
    if (bs.length() != ascii_len) return false;
    if (bs.isUTF16()) {
        const u16s = bs.utf16();
        let i: usize = 0;
        while (i < ascii_len) : (i += 1) {
            const b: u8 = ascii[i];
            if (u16s[i] != @as(u16, b)) return false;
        }
        return true;
    }
    return bun.strings.eql(bs.latin1(), ascii);
}

fn Bun__DomFormat__stringEql(a: BunStringHandle, b: BunStringHandle): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    const sa: *const bun.String = unsafe { @ptrCast(@alignCast(a.?)) };
    const sb: *const bun.String = unsafe { @ptrCast(@alignCast(b.?)) };
    return sa.eql(sb.*);
}

fn Bun__DomFormat__stringIndexOfAsciiChar(s: BunStringHandle, ch: u8): bool {
    if (s == null) return false;
    const bs: *const bun.String = unsafe { @ptrCast(@alignCast(s.?)) };
    return bs.indexOfAsciiChar(ch) != null;
}

fn Bun__DomFormat__stringCompareCodeUnits(a: BunStringHandle, b: BunStringHandle): i32 {
    if (a == null && b == null) return 0;
    if (a == null) return -1;
    if (b == null) return 1;
    const sa: *const bun.String = unsafe { @ptrCast(@alignCast(a.?)) };
    const sb: *const bun.String = unsafe { @ptrCast(@alignCast(b.?)) };
    const la = sa.length();
    const lb = sb.length();
    const min_len = if (la < lb) la else lb;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca: u16 = if (sa.isUTF16()) sa.utf16()[i] else @as(u16, sa.latin1()[i]);
        const cb: u16 = if (sb.isUTF16()) sb.utf16()[i] else @as(u16, sb.latin1()[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (la < lb) return -1;
    if (la > lb) return 1;
    return 0;
}

fn Bun__DomFormat__stringToUtf8(s: BunStringHandle, out: *RawBytes!): bool {
    if (s == null) {
        unsafe { out.* = RawBytes{ ptr: null, len: 0, cap: 0 }; }
        return true;
    }
    const bs: *const bun.String = unsafe { @ptrCast(@alignCast(s.?)) };
    let slice_g = bs.toUTF8(bun.default_allocator);
    defer slice_g.deinit();
    return copyIntoRawBytes(out, slice_g.slice()) == 0;
}

extern fn icu_toLower(cp: u32): u32;

fn Bun__DomFormat__stringToLowerUtf8(s: BunStringHandle, out: *RawBytes!): bool {
    if (s == null) {
        unsafe { out.* = RawBytes{ ptr: null, len: 0, cap: 0 }; }
        return true;
    }
    const bs: *const bun.String = unsafe { @ptrCast(@alignCast(s.?)) };
    let slice_g = bs.toUTF8(bun.default_allocator);
    defer slice_g.deinit();
    const src = slice_g.slice();
    if (src.len == 0) {
        unsafe { out.* = RawBytes{ ptr: null, len: 0, cap: 0 }; }
        return true;
    }
    let list = ByteBuf{};
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c < 0x80) {
            list.push(if (c >= 'A' && c <= 'Z') c + 32 else c);
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(c) catch {
            list.push(c);
            i += 1;
            continue;
        };
        if (i + seq_len > src.len) {
            list.append(src[i..]);
            break;
        }
        const cp = std.unicode.utf8Decode(src[i .. i + seq_len]) catch {
            list.push(c);
            i += 1;
            continue;
        };
        const lower_cp: u21 = @intCast(icu_toLower(@as(u32, cp)));
        let enc_buf: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(lower_cp, &enc_buf) catch {
            list.append(src[i .. i + seq_len]);
            i += seq_len;
            continue;
        };
        list.append(enc_buf[0..enc_len]);
        i += seq_len;
    }
    unsafe { out.* = list.takeRaw(); }
    return true;
}

fn Bun__DomFormat__propIterInit(global: JSGlobalObjectPtr, cell: JSObjectCellPtr, out_iter: *PropertyIteratorHandle!): u8 {
    const g: *jsc.JSGlobalObject = unsafe { @ptrCast(@alignCast(global.?)) };
    const obj: *jsc.JSObject = unsafe { @ptrCast(@alignCast(cell.?)) };
    const iter_val = DomPropsIter.init(g, obj) catch e => {
        return jsErrToStatus(e);
    };
    const boxed = bun.default_allocator.create(DomPropsIter) catch {
        let tmp = iter_val;
        tmp.deinit();
        return 3;
    };
    boxed.* = iter_val;
    unsafe { out_iter.* = @ptrCast(boxed); }
    return 0;
}

fn Bun__DomFormat__propIterNext(iter: PropertyIteratorHandle, out: *JsIterNextResult!) {
    const it: *DomPropsIter = unsafe { @ptrCast(@alignCast(iter.?)) };
    const key_opt = it.next() catch e => {
        unsafe {
            out.* = JsIterNextResult{
                status: if (e == error.JSTerminated) 3 else 2,
                key: null,
                value: JSVALUE_UNDEFINED,
            };
        }
        return;
    };
    if (key := key_opt) {
        let owned_key = key;
        owned_key.ref();
        const key_handle = boxBunString(owned_key);
        if (key_handle == null) {
            owned_key.deref();
            unsafe { out.* = JsIterNextResult{ status: 2, key: null, value: JSVALUE_UNDEFINED }; }
            return;
        }
        unsafe {
            out.* = JsIterNextResult{
                status: 1,
                key: key_handle,
                value: @intFromEnum(it.value),
            };
        }
    } else {
        unsafe {
            out.* = JsIterNextResult{
                status: 0,
                key: null,
                value: JSVALUE_UNDEFINED,
            };
        }
    }
}

fn Bun__DomFormat__propIterDrop(iter: PropertyIteratorHandle) {
    if (iter == null) return;
    const it: *DomPropsIter = unsafe { @ptrCast(@alignCast(iter.?)) };
    it.deinit();
    bun.default_allocator.destroy(it);
}

fn rawBytesToSlice(raw: RawBytes): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) return unsafe { p[0..raw.len] };
    return "";
}

fn slicePtr(s: []const u8): ([*]const u8!)? {
    if (s.len == 0) return null;
    return s.ptr;
}

fn statusToErr(code: u8) ! {
    if (code == 0) return;
    if (code == 1) return error.Thrown;
    if (code == 2) return error.Terminated;
    return error.OutOfMemory;
}

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn containsByte(hay: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < hay.len) : (i += 1) {
        if (hay[i] == needle) return true;
    }
    return false;
}

fn indexOfAnyByte(hay: []const u8, needles: []const u8): usize? {
    if (needles.len == 0) return null;
    let i: usize = 0;
    while (i < hay.len) : (i += 1) {
        const c = hay[i];
        let j: usize = 0;
        while (j < needles.len) : (j += 1) {
            if (c == needles[j]) return i;
        }
    }
    return null;
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn fromRaw(raw: RawBytes): ByteBuf {
        return ByteBuf{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    fn reserve(*_, additional: usize): bool {
        const needed = _.len + additional;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (_.ptr == null)
            unsafe { Bun__DomFormat__allocBytes(new_cap) }
        else
            unsafe { Bun__DomFormat__reallocBytes(_.ptr, _.cap, new_cap) };
        if (next == null) return false;
        _.ptr = next;
        _.cap = new_cap;
        return true;
    }

    fn push(*_, b: u8) {
        if (!_.reserve(1)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = b; }
            _.len += 1;
        }
    }

    fn append(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.reserve(bytes.len)) return;
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len.._.len + bytes.len], bytes); }
            _.len += bytes.len;
        }
    }

    fn appendRepeat(*_, count: usize, b: u8) {
        if (count == 0) return;
        if (!_.reserve(count)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                unsafe { p[_.len + i] = b; }
            }
            _.len += count;
        }
    }

    fn appendU32(*_, val: u32) {
        let tmp: [16]u8 = undefined;
        let n = val;
        let pos: usize = 16;
        if (n == 0) {
            _.push('0');
            return;
        }
        while (n > 0) {
            pos -= 1;
            tmp[pos] = @intCast((n % 10) + '0');
            n /= 10;
        }
        _.append(tmp[pos..16]);
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
        }
    }

    fn splitOff(*_, at: usize): ByteBuf {
        let tail = ByteBuf{};
        if (at < _.len) {
            tail.append(_.slice()[at..]);
            _.len = at;
        }
        return tail;
    }

    fn takeRaw(*_): RawBytes {
        const raw = RawBytes{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return raw;
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe { Bun__DomFormat__freeBytes(_.ptr, _.cap); }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// RAII wrapper around an owned `BunStringHandle`.
pub struct OwnedBunString {
    handle: BunStringHandle = null,

    fn toUtf8(): ByteBuf {
        let raw = RawBytes{};
        if (_.handle != null && unsafe { Bun__DomFormat__stringToUtf8(_.handle, &raw) }) {
            return ByteBuf.fromRaw(raw);
        }
        return ByteBuf{};
    }

    fn toLowerUtf8(): ByteBuf {
        let raw = RawBytes{};
        if (_.handle != null && unsafe { Bun__DomFormat__stringToLowerUtf8(_.handle, &raw) }) {
            return ByteBuf.fromRaw(raw);
        }
        return ByteBuf{};
    }

    fn eqAscii(ascii: []const u8): bool {
        if (_.handle == null) return ascii.len == 0;
        return unsafe { Bun__DomFormat__stringEqAscii(_.handle, slicePtr(ascii), ascii.len) };
    }

    fn takeHandle(*_): BunStringHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__DomFormat__stringDrop(_.handle); }
        }
        _.handle = null;
    }
}

/// RAII wrapper around `DomKind` and its optional `BunStringHandle` payload.
pub struct DomNode {
    kind: DomKind = DomKind.None,
    text: OwnedBunString = OwnedBunString{},

    ~init() {
        const h = _.text.takeHandle();
        if (h != null) {
            unsafe { Bun__DomFormat__stringDrop(h); }
        }
    }
}

/// RAII wrapper around `PropertyIteratorHandle`.
pub struct PropIterGuard {
    handle: PropertyIteratorHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__DomFormat__propIterDrop(_.handle); }
        }
        _.handle = null;
    }
}

/// Owned list of `(key, Printed)` entries with RAII cleanup and UTF-16 code-unit sort.
pub struct Entries {
    ptr: ([*]EntryRaw!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn pushString(*_, move key: OwnedBunString, move val: OwnedBunString): bool {
        let k = move key;
        let v = move val;
        return _.pushRaw(EntryRaw{
            key: k.takeHandle(),
            val_kind: @intFromEnum(PrintedKind.String),
            str_val: v.takeHandle(),
            bytes_val: RawBytes{},
        });
    }

    fn pushOther(*_, move key: OwnedBunString, move val: ByteBuf): bool {
        let k = move key;
        let v = move val;
        return _.pushRaw(EntryRaw{
            key: k.takeHandle(),
            val_kind: @intFromEnum(PrintedKind.Other),
            str_val: null,
            bytes_val: v.takeRaw(),
        });
    }

    fn pushRaw(*_, entry: EntryRaw): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const next = if (_.ptr == null)
                unsafe { Bun__DomFormat__allocEntries(new_cap) }
            else
                unsafe { Bun__DomFormat__reallocEntries(_.ptr, _.cap, new_cap) };
            if (next == null) return false;
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = entry; }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn at(idx: usize): EntryRaw {
        const p = _.ptr.?;
        return unsafe { p[idx] };
    }

    /// Stable insertion sort matching `Array.prototype.sort()` UTF-16 code unit order.
    fn sortByCodeUnits(*_) {
        if (_.len <= 1) return;
        let p = _.ptr.?;
        let i: usize = 1;
        while (i < _.len) : (i += 1) {
            const cur = unsafe { p[i] };
            let j = i;
            while (j > 0) {
                const prev = unsafe { p[j - 1] };
                if (unsafe { Bun__DomFormat__stringCompareCodeUnits(prev.key, cur.key) } <= 0) {
                    break;
                }
                unsafe { p[j] = prev; }
                j -= 1;
            }
            unsafe { p[j] = cur; }
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const e = unsafe { p[i] };
                if (e.key != null) unsafe { Bun__DomFormat__stringDrop(e.key); }
                if (e.str_val != null) unsafe { Bun__DomFormat__stringDrop(e.str_val); }
                if (e.bytes_val.ptr != null && e.bytes_val.cap > 0) {
                    unsafe { Bun__DomFormat__freeBytes(e.bytes_val.ptr, e.bytes_val.cap); }
                }
            }
            if (_.cap > 0) {
                unsafe { Bun__DomFormat__freeEntries(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

fn getProp(global: JSGlobalObjectPtr, obj: JSValue, name: []const u8): (JSValue?) ! JsError {
    let res = JsGetResult{ status: 0, value: JSVALUE_UNDEFINED };
    unsafe { Bun__DomFormat__valueGetProp(global, obj, slicePtr(name), name.len, &res); }
    if (res.status == 0) return null;
    if (res.status == 1) return res.value;
    if (res.status == 2) return error.Thrown;
    return error.Terminated;
}

fn getIndex(global: JSGlobalObjectPtr, obj: JSValue, idx: u32): JSValue ! JsError {
    let res = JsGetResult{ status: 0, value: JSVALUE_UNDEFINED };
    unsafe { Bun__DomFormat__valueGetIndex(global, obj, idx, &res); }
    if (res.status == 1) return res.value;
    if (res.status == 2) return error.Thrown;
    if (res.status == 3) return error.Terminated;
    return JSVALUE_UNDEFINED;
}

fn toBunString(global: JSGlobalObjectPtr, val: JSValue): OwnedBunString ! JsError {
    let res = JsStringResult{ status: 0, value: null };
    unsafe { Bun__DomFormat__valueToBunString(global, val, &res); }
    if (res.status == 0) return OwnedBunString{ handle: res.value };
    if (res.status == 1) return error.Thrown;
    return error.Terminated;
}

fn stringProperty(global: JSGlobalObjectPtr, obj: JSValue, name: []const u8): BunStringHandle ! JsError {
    const opt = getProp(global, obj, name)?;
    if (val := opt) {
        if (unsafe { Bun__DomFormat__valueIsString(val) }) {
            let s = toBunString(global, val)?;
            return s.takeHandle();
        }
    }
    return null;
}

fn hasIsAttribute(global: JSGlobalObjectPtr, value: JSValue): bool ! JsError {
    const opt = getProp(global, value, "hasAttribute")?;
    if (has_attr := opt) {
        if (unsafe { Bun__DomFormat__valueIsCallable(has_attr) }) {
            let result = false;
            const st = unsafe { Bun__DomFormat__valueCallHasIs(global, has_attr, value, &result) };
            statusToErr(st)?;
            return result;
        }
    }
    return false;
}

fn isWord(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const b = bytes[i];
        const ok = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
        if (!ok) return false;
    }
    return true;
}

/// `/^((HTML|SVG)\w*)?Element$/`
pub fn isElementName(name: []const u8): bool {
    const suffix = "Element";
    if (name.len < suffix.len) return false;
    if (!bytesEq(name[name.len - suffix.len..], suffix)) return false;
    const prefix = name[0..name.len - suffix.len];
    if (prefix.len == 0) return true;
    const is_html = prefix.len >= 4 && bytesEq(prefix[0..4], "HTML");
    const is_svg = prefix.len >= 3 && bytesEq(prefix[0..3], "SVG");
    return (is_html || is_svg) && isWord(prefix);
}

/// `/^(HTML\w*Collection|NodeList)$/`
pub fn isListName(name: []const u8): bool {
    if (bytesEq(name, "NodeList")) return true;
    if (name.len < 14) return false; // "HTML" (4) + "Collection" (10)
    if (!bytesEq(name[0..4], "HTML")) return false;
    if (!bytesEq(name[name.len - 10..], "Collection")) return false;
    return isWord(name[4..name.len - 10]);
}

fn classify(global: JSGlobalObjectPtr, value: JSValue): DomNode ! JsError {
    const jt: JSType = @enumFromInt(unsafe { Bun__DomFormat__valueJsType(value) });
    if (jt != JSType.FinalObject && jt != JSType.CompiledObject && jt != JSType.ProxyObject && jt != JSType.Array) {
        return DomNode{};
    }
    const ctor_opt = getProp(global, value, "constructor")?;
    const ctor = ctor_opt ?? return DomNode{};
    const ctor_type: JSType = @enumFromInt(unsafe { Bun__DomFormat__valueJsType(ctor) });
    if (ctor_type == JSType.InternalFunction) return DomNode{};

    const name_h = stringProperty(global, ctor, "name")?;
    let name = OwnedBunString{ handle: if (name_h != null) name_h else unsafe { Bun__DomFormat__stringEmpty() } };

    let node_type: f64 = 0.0;
    const nt_opt = getProp(global, value, "nodeType")?;
    if (nt := nt_opt) {
        let num: f64 = 0.0;
        if (unsafe { Bun__DomFormat__valueGetNumber(nt, &num) }) {
            node_type = num;
        }
    }

    if (node_type == 1.0) {
        const tag_h = stringProperty(global, value, "tagName")?;
        if (tag_h != null) {
            let tag_name = OwnedBunString{ handle: tag_h };
            const name_utf8 = name.toUtf8();
            const is_elem = isElementName(name_utf8.slice())
                || unsafe { Bun__DomFormat__stringIndexOfAsciiChar(tag_name.handle, '-') }
                || hasIsAttribute(global, value)?;
            if (is_elem) {
                return DomNode{ kind: DomKind.Element, text: move tag_name };
            }
        }
        return DomNode{};
    }
    if (node_type == 3.0 && name.eqAscii("Text")) {
        const data_h = stringProperty(global, value, "data")?;
        if (data_h != null) {
            return DomNode{ kind: DomKind.Text, text: OwnedBunString{ handle: data_h } };
        }
        return DomNode{};
    }
    if (node_type == 8.0 && name.eqAscii("Comment")) {
        const data_h = stringProperty(global, value, "data")?;
        if (data_h != null) {
            return DomNode{ kind: DomKind.Comment, text: OwnedBunString{ handle: data_h } };
        }
        return DomNode{};
    }
    if (node_type == 11.0 && name.eqAscii("DocumentFragment")) {
        return DomNode{ kind: DomKind.Fragment };
    }
    if (name.eqAscii("NamedNodeMap")) {
        return DomNode{ kind: DomKind.NamedNodeMap, text: move name };
    } else if (name.eqAscii("DOMStringMap") || name.eqAscii("DOMTokenList")) {
        return DomNode{ kind: DomKind.Record, text: move name };
    } else {
        const name_utf8 = name.toUtf8();
        if (isListName(name_utf8.slice())) {
            return DomNode{ kind: DomKind.List, text: move name };
        }
    }
    return DomNode{};
}

/// A value whose getters throw counts as non-DOM instead of failing the print.
fn isDom(global: JSGlobalObjectPtr, value: JSValue): bool ! JsError {
    const dom = classify(global, value) catch e => {
        if (e == error.Thrown && unsafe { Bun__DomFormat__clearExceptionExceptTermination(global) }) {
            return false;
        }
        return e;
    };
    return dom.kind != DomKind.None;
}

fn lengthOf(global: JSGlobalObjectPtr, list: JSValue): u32 ! JsError {
    const opt = getProp(global, list, "length")?;
    if (len_val := opt) {
        let num: f64 = 0.0;
        if (unsafe { Bun__DomFormat__valueGetNumber(len_val, &num) }) {
            if (num > 0.0) {
                if (!std.math.isFinite(num) || num >= 4294967295.0) return 0xFFFF_FFFF;
                return @intFromFloat(num);
            }
        }
    }
    return 0;
}

struct PrintItemsCtx {
    printer: *Printer!,
    indent: u32,
    depth: u32,
    count: u32,
}

@callconv(.c) fn printItemsCallback(ctx_ptr: *!?, item: JSValue): u8 {
    if (ctx_ptr == null) return 1;
    let ctx = unsafe { ctx_ptr.? as *PrintItemsCtx! };
    let printer = unsafe { ctx.printer };
    if (ctx.count <= unsafe { printer.max_width }) {
        unsafe { printer.separate(ctx.count == 0, ctx.indent + 1); }
        if (ctx.count == unsafe { printer.max_width }) {
            unsafe { printer.out.append(ELLIPSIS); }
        } else {
            const res = unsafe { printer.printValue(item, ctx.indent + 1, ctx.depth) };
            res catch e => {
                if (e == error.Terminated) return 2;
                return 1;
            };
        }
    }
    if (ctx.count < 0xFFFF_FFFF) {
        ctx.count += 1;
    }
    return 0;
}

struct ReadAttrsCtx {
    printer: *Printer!,
    entries: *Entries!,
    indent: u32,
    depth: u32,
}

@callconv(.c) fn readAttrsCallback(ctx_ptr: *!?, attr: JSValue): u8 {
    if (ctx_ptr == null) return 1;
    let ctx = unsafe { ctx_ptr.? as *ReadAttrsCtx! };
    if (!unsafe { Bun__DomFormat__valueIsObject(attr) }) return 0;
    let printer = unsafe { ctx.printer };
    const global = unsafe { printer.global };
    const name_opt = getProp(global, attr, "name") catch e => {
        return if (e == error.Terminated) 2 else 1;
    };
    const name_val = name_opt ?? JSVALUE_UNDEFINED;
    let name_str = toBunString(global, name_val) catch e => {
        return if (e == error.Terminated) 2 else 1;
    };
    const val_opt = getProp(global, attr, "value") catch e => {
        return if (e == error.Terminated) 2 else 1;
    };
    const val_val = val_opt ?? JSVALUE_UNDEFINED;
    const cap_res = unsafe { printer.captureInto(ctx.entries, move name_str, val_val, ctx.indent, ctx.depth) };
    cap_res catch e => {
        return if (e == error.Terminated) 2 else 1;
    };
    return 0;
}

fn forEachItem(global: JSGlobalObjectPtr, list: JSValue, cb: ItemCallback, ctx: *!?) ! JsError {
    if (!unsafe { Bun__DomFormat__valueIsObject(list) }) return;
    let is_iter = false;
    const iter_st = unsafe { Bun__DomFormat__valueIsIterable(global, list, &is_iter) };
    statusToErr(iter_st)?;
    if (is_iter) {
        const st = unsafe { Bun__DomFormat__valueTryForEach(global, list, cb, ctx) };
        statusToErr(st)?;
        return;
    }
    const len = lengthOf(global, list)?;
    let i: u32 = 0;
    while (i < len) : (i += 1) {
        const item = getIndex(global, list, i)?;
        if (unsafe { Bun__DomFormat__valueIsUndefined(item) }) break;
        const st = cb(ctx, item);
        statusToErr(st)?;
    }
}

pub struct Printer {
    global: JSGlobalObjectPtr,
    host_kind: HostKind,
    host: FormatterHandle,
    out: ByteBuf = ByteBuf{},
    layout: Layout,
    format: SnapshotFormat,
    max_depth: u32,
    max_width: u32,
    give_up_at: usize,

    fn keepsCarriageReturns(): bool {
        return _.format.isPrettyFormat();
    }

    fn hostCheckLength(*_, printed: usize, copied: usize) ! JsError {
        if (_.host_kind == HostKind.PrettyFormat) {
            const st = unsafe { Bun__DomFormat__prettyCheckLength(_.host, printed, copied) };
            statusToErr(st)?;
        }
    }

    fn hostPrint(*_, value: JSValue, indent: u32, depth: u32) ! JsError {
        let raw = RawBytes{};
        const st = if (_.host_kind == HostKind.Console)
            unsafe { Bun__DomFormat__consolePrint(_.host, &raw, value) }
        else
            unsafe { Bun__DomFormat__prettyPrint(_.host, &raw, value, indent, depth) };
        const tmp = ByteBuf.fromRaw(raw);
        _.out.append(tmp.slice());
        statusToErr(st)?;
    }

    fn printDom(*_, value: JSValue, indent: u32, depth: u32): bool ! JsError {
        if (indent > MAX_INDENT || !unsafe { Bun__DomFormat__stackCheckSafe() }) {
            const st = unsafe { Bun__DomFormat__throwStackOverflow(_.global) };
            statusToErr(st)?;
            return error.Thrown;
        }
        if (_.out.len >= _.give_up_at) return true;
        _.hostCheckLength(_.out.len, 0)?;
        const dom = classify(_.global, value)?;
        if (dom.kind == DomKind.None) return false;

        if (dom.kind == DomKind.Text) {
            _.writeText(dom.text.handle);
        } else if (dom.kind == DomKind.Comment) {
            _.out.append("<!--");
            _.writeText(dom.text.handle);
            _.out.append("-->");
        } else if (dom.kind == DomKind.Element) {
            const tag = dom.text.toLowerUtf8();
            _.printElement(value, tag.slice(), true, indent, depth)?;
        } else if (dom.kind == DomKind.Fragment) {
            _.printElement(value, "DocumentFragment", false, indent, depth)?;
        } else if (dom.kind == DomKind.List) {
            if (_.openCollection(dom.text.handle, '[', depth, false)) {
                _.printItems(value, indent, depth + 1)?;
                _.out.push(']');
            }
        } else if (dom.kind == DomKind.NamedNodeMap) {
            if (_.openCollection(dom.text.handle, '{', depth, false)) {
                const attrs = _.readAttributes(value, indent + 1, depth + 1, _.layout != Layout.Inline)?;
                _.printEntries(attrs, indent);
                _.out.push('}');
            }
        } else if (dom.kind == DomKind.Record) {
            const keeps_name = _.layout == Layout.Inline && dom.text.eqAscii("DOMTokenList");
            if (_.openCollection(dom.text.handle, '{', depth, keeps_name)) {
                const props = _.readProperties(value, indent + 1, depth + 1)?;
                _.printEntries(props, indent);
                _.out.push('}');
            }
        }
        return true;
    }

    fn printValue(*_, value: JSValue, indent: u32, depth: u32) ! JsError {
        if (unsafe { Bun__DomFormat__valueIsString(value) }) {
            const s = toBunString(_.global, value)?;
            _.writeQuoted(s.handle);
        } else if (!_.printDom(value, indent, depth)?) {
            _.hostPrint(value, indent, depth)?;
        }
    }

    fn printElement(*_, node: JSValue, tag: []const u8, has_attributes: bool, indent: u32, depth: u32) ! JsError {
        _.out.push('<');
        _.out.append(tag);
        if (depth >= _.max_depth) {
            _.out.append(" \xe2\x80\xa6 />");
            return;
        }
        const next_depth = depth + 1;

        let attrs = Entries{};
        if (has_attributes) {
            const attr_opt = getProp(_.global, node, "attributes")?;
            if (attr_obj := attr_opt) {
                attrs = _.readAttributes(attr_obj, indent + 2, next_depth, true)?;
            }
        }

        // Chunk attributes by equal name; each occurrence uses the last value in the group.
        let gi: usize = 0;
        while (gi < attrs.len) {
            let gend = gi + 1;
            const first_key = attrs.at(gi).key;
            while (gend < attrs.len && unsafe { Bun__DomFormat__stringEql(first_key, attrs.at(gend).key) }) {
                gend += 1;
            }
            const last = attrs.at(gend - 1);
            let k = gi;
            while (k < gend) : (k += 1) {
                _.itemLine(indent + 1);
                let name_raw = RawBytes{};
                if (unsafe { Bun__DomFormat__stringToUtf8(attrs.at(k).key, &name_raw) }) {
                    const name_utf8 = ByteBuf.fromRaw(name_raw);
                    _.out.append(name_utf8.slice());
                }
                _.out.push('=');
                const pk: PrintedKind = @enumFromInt(last.val_kind);
                if (pk == PrintedKind.String) {
                    _.writeQuoted(last.str_val);
                } else {
                    const val_slice = rawBytesToSlice(last.bytes_val);
                    const multiline = containsByte(val_slice, '\n');
                    _.out.push('{');
                    if (multiline) _.line(indent + 2);
                    _.out.append(val_slice);
                    if (multiline) _.line(indent + 1);
                    _.out.push('}');
                }
            }
            gi = gend;
        }
        if (attrs.len > 0) {
            _.line(indent);
        }

        const end_of_open_tag = _.out.len;
        _.out.push('>');
        if (_.format == SnapshotFormat.Vitest && has_attributes) {
            _.printShadowRoot(node, indent + 1, next_depth)?;
        }

        let children_opt = getProp(_.global, node, "childNodes")?;
        if (c := children_opt) {
            if (!unsafe { Bun__DomFormat__valueIsObject(c) }) children_opt = null;
        }
        if (children_opt == null) {
            children_opt = getProp(_.global, node, "children")?;
            if (c := children_opt) {
                if (!unsafe { Bun__DomFormat__valueIsObject(c) }) children_opt = null;
            }
        }
        if (children := children_opt) {
            const count = lengthOf(_.global, children)?;
            let ci: u32 = 0;
            while (ci < count) : (ci += 1) {
                const child = getIndex(_.global, children, ci)?;
                if (unsafe { Bun__DomFormat__valueIsUndefined(child) } || _.out.len >= _.give_up_at) {
                    break;
                }
                _.line(indent + 1);
                if (unsafe { Bun__DomFormat__valueIsString(child) }) {
                    const s = toBunString(_.global, child)?;
                    _.writeText(s.handle);
                } else {
                    _.printValue(child, indent + 1, next_depth)?;
                }
            }
        }

        if (_.out.len == end_of_open_tag + 1) {
            _.out.truncate(end_of_open_tag);
            if (attrs.len == 0 || _.layout != Layout.Indented) {
                _.out.push(' ');
            }
            _.out.append("/>");
        } else {
            _.line(indent);
            _.out.append("</");
            _.out.append(tag);
            _.out.push('>');
        }
    }

    fn printShadowRoot(*_, host: JSValue, indent: u32, depth: u32) ! JsError {
        const sr_opt = getProp(_.global, host, "shadowRoot")?;
        const sr = sr_opt ?? return;
        if (!unsafe { Bun__DomFormat__valueIsObject(sr) }) return;
        const ch_opt = getProp(_.global, sr, "children")?;
        const ch = ch_opt ?? return;
        if (!unsafe { Bun__DomFormat__valueIsObject(ch) }) return;
        const count = lengthOf(_.global, ch)?;
        let i: u32 = 0;
        while (i < count) : (i += 1) {
            if (i == 0) {
                _.line(indent);
                _.out.append("#shadow-root");
            }
            _.line(indent + 1);
            const child = getIndex(_.global, ch, i)?;
            _.printValue(child, indent + 1, depth)?;
        }
    }

    fn openCollection(*_, name: BunStringHandle, bracket: u8, depth: u32, keeps_name: bool): bool {
        let name_raw = RawBytes{};
        * = unsafe { Bun__DomFormat__stringToUtf8(name, &name_raw) };
        const name_utf8 = ByteBuf.fromRaw(name_raw);
        if (depth >= _.max_depth) {
            _.out.push('[');
            _.out.append(name_utf8.slice());
            _.out.push(']');
            return false;
        }
        if (_.layout == Layout.Indented || keeps_name) {
            _.out.append(name_utf8.slice());
            _.out.push(' ');
        }
        _.out.push(bracket);
        return true;
    }

    fn printItems(*_, list: JSValue, indent: u32, depth: u32) ! JsError {
        let ctx = PrintItemsCtx{
            printer: unsafe { _ },
            indent: indent,
            depth: depth,
            count: 0,
        };
        forEachItem(_.global, list, printItemsCallback, unsafe { &ctx as *!? })?;
        if (_.layout == Layout.Inline && ctx.count > _.max_width) {
            _.writeCount(ctx.count - _.max_width);
        }
        if (ctx.count > 0) {
            _.close(indent);
        }
    }

    fn writeCount(*_, count: u32) {
        _.out.push('(');
        _.out.appendU32(count);
        _.out.push(')');
    }

    fn printEntries(*_, entries: Entries, indent: u32) {
        // Count total distinct key groups for inline overflow count.
        let total_groups: usize = 0;
        let scan: usize = 0;
        while (scan < entries.len) {
            const fk = entries.at(scan).key;
            scan += 1;
            while (scan < entries.len && unsafe { Bun__DomFormat__stringEql(fk, entries.at(scan).key) }) {
                scan += 1;
            }
            total_groups += 1;
        }

        let group_idx: usize = 0;
        let gi: usize = 0;
        while (gi < entries.len) {
            let gend = gi + 1;
            const first_key = entries.at(gi).key;
            while (gend < entries.len && unsafe { Bun__DomFormat__stringEql(first_key, entries.at(gend).key) }) {
                gend += 1;
            }
            _.separate(group_idx == 0, indent + 1);
            if (_.layout == Layout.Inline && group_idx == @as(usize, _.max_width)) {
                _.out.append(ELLIPSIS);
                _.writeCount(@intCast(total_groups - group_idx));
                break;
            }
            let key_raw = RawBytes{};
            * = unsafe { Bun__DomFormat__stringToUtf8(first_key, &key_raw) };
            const key_utf8 = ByteBuf.fromRaw(key_raw);
            if (_.layout == Layout.Inline && unsafe { Bun__DomFormat__isUnquotableKey(slicePtr(key_utf8.slice()), key_utf8.len) }) {
                _.out.append(key_utf8.slice());
            } else {
                _.writeQuoted(first_key);
            }
            _.out.append(": ");
            const last = entries.at(gend - 1);
            const pk: PrintedKind = @enumFromInt(last.val_kind);
            if (pk == PrintedKind.String) {
                _.writeQuoted(last.str_val);
            } else {
                const val_slice = rawBytesToSlice(last.bytes_val);
                _.out.append(val_slice);
            }
            gi = gend;
            group_idx += 1;
        }
        if (entries.len > 0) {
            _.close(indent);
        }
    }

    fn readAttributes(*_, attributes: JSValue, indent: u32, depth: u32, is_sorted: bool): Entries ! JsError {
        let entries = Entries{};
        let ctx = ReadAttrsCtx{
            printer: unsafe { _ },
            entries: unsafe { &entries },
            indent: indent,
            depth: depth,
        };
        forEachItem(_.global, attributes, readAttrsCallback, unsafe { &ctx as *!? })?;
        if (is_sorted) {
            entries.sortByCodeUnits();
        }
        return entries;
    }

    fn readProperties(*_, object: JSValue, indent: u32, depth: u32): Entries ! JsError {
        let entries = Entries{};
        const cell = unsafe { Bun__DomFormat__valueGetObject(object) };
        if (cell == null) return entries;
        let iter_handle: PropertyIteratorHandle = null;
        const init_st = unsafe { Bun__DomFormat__propIterInit(_.global, cell, &iter_handle) };
        statusToErr(init_st)?;
        const iter = PropIterGuard{ handle: iter_handle };

        while (true) {
            let next = JsIterNextResult{ status: 0, key: null, value: JSVALUE_UNDEFINED };
            unsafe { Bun__DomFormat__propIterNext(iter.handle, &next); }
            if (next.status == 0) break;
            if (next.status == 2) return error.Thrown;
            if (next.status == 3) return error.Terminated;
            const key_owned = OwnedBunString{ handle: next.key };
            _.captureInto(*entries, move key_owned, next.value, indent, depth)?;
        }
        if (_.layout != Layout.Inline) {
            entries.sortByCodeUnits();
        }
        return entries;
    }

    fn captureInto(*_, entries: *Entries, move key: OwnedBunString, value: JSValue, indent: u32, depth: u32) ! JsError {
        if (unsafe { Bun__DomFormat__valueIsString(value) }) {
            const s = toBunString(_.global, value)?;
            * = entries.pushString(move key, move s);
            return;
        } else {
            const start = _.out.len;
            _.printValue(value, indent, depth)?;
            _.hostCheckLength(start, _.out.len -| start)?;
            const captured = _.out.splitOff(start);
            * = entries.pushOther(move key, move captured);
        }
    }

    /// pretty-format's `spacingOuter + indentation`.
    fn line(*_, indent: u32) {
        if (_.layout == Layout.Inline) {
            _.out.push(' ');
        } else if (_.layout == Layout.Indented) {
            _.out.push('\n');
            _.out.appendRepeat(@as(usize, indent) * 2, ' ');
        }
    }

    /// pretty-format's `spacingInner + indentation`.
    fn itemLine(*_, indent: u32) {
        if (_.layout != Layout.Indented) {
            _.out.push(' ');
        } else {
            _.line(indent);
        }
    }

    fn separate(*_, is_first: bool, indent: u32) {
        if (is_first) {
            _.line(indent);
        } else {
            _.out.push(',');
            _.itemLine(indent);
        }
    }

    fn close(*_, indent: u32) {
        if (_.layout == Layout.Indented) {
            _.out.push(',');
        }
        _.line(indent);
    }

    fn writeText(*_, text: BunStringHandle) {
        const special: string = if (_.keepsCarriageReturns()) "<>" else "<>\r";
        _.writeReplacing(text, special);
    }

    /// pretty-format's `escapeString` is on in a message (`min`) and off in a snapshot.
    fn writeQuoted(*_, text: BunStringHandle) {
        if (_.layout == Layout.Inline) {
            _.out.push('\'');
            let raw = RawBytes{};
            if (unsafe { Bun__DomFormat__stringToUtf8(text, &raw) }) {
                const utf8 = ByteBuf.fromRaw(raw);
                _.out.append(utf8.slice());
            }
            _.out.push('\'');
            return;
        }
        _.out.push('"');
        let special: string = "";
        if (_.layout == Layout.Min) {
            special = "\"\\";
        } else if (!_.keepsCarriageReturns()) {
            special = "\r";
        }
        _.writeReplacing(text, special);
        _.out.push('"');
    }

    fn writeReplacing(*_, text: BunStringHandle, special: []const u8) {
        let raw = RawBytes{};
        if (!unsafe { Bun__DomFormat__stringToUtf8(text, &raw) }) return;
        const utf8 = ByteBuf.fromRaw(raw);
        let rest = utf8.slice();
        while (idx := indexOfAnyByte(rest, special)) {
            _.out.append(rest[0..idx]);
            const c = rest[idx];
            let replaced: usize = 1;
            if (c == '<') {
                _.out.append("&lt;");
            } else if (c == '>') {
                _.out.append("&gt;");
            } else if (c == '"') {
                _.out.append("\\\"");
            } else if (c == '\\') {
                _.out.append("\\\\");
            } else {
                // CRLF and CR become LF, like jest-snapshot's `normalizeNewlines`.
                _.out.append("\n");
                if (idx + 1 < rest.len && rest[idx + 1] == '\n') {
                    replaced = 2;
                }
            }
            rest = rest[idx + replaced..];
        }
        _.out.append(rest);
    }
}

/// Mirrors jest-matcher-utils' `stringify`.
pub fn printInMessage(formatter: FormatterHandle, writer: WriterHandle, value: JSValue): bool ! JsError {
    const global = unsafe { Bun__DomFormat__consoleGlobal(formatter) };
    if (!isDom(global, value)?) return false;
    const depth = unsafe { Bun__DomFormat__consoleDepth(formatter) };
    let max_depth: u32 = 10;
    let max_width: u32 = 10;
    while (true) {
        const give_up_at: usize = if (max_depth > 1 || max_width > 1) MAX_MESSAGE_LENGTH * 3 else 0xFFFF_FFFF_FFFF_FFFF;
        let printer = Printer{
            global: global,
            host_kind: HostKind.Console,
            host: formatter,
            layout: Layout.Min,
            format: SnapshotFormat.Jest,
            max_depth: max_depth,
            max_width: max_width,
            give_up_at: give_up_at,
        };
        if (!printer.printDom(value, 0, depth)?) return false;
        const out = printer.out.slice();
        if (out.len >= MAX_MESSAGE_LENGTH
            && unsafe { Bun__DomFormat__elementLengthUtf8IntoUtf16(slicePtr(out), out.len) } >= MAX_MESSAGE_LENGTH)
        {
            if (max_depth > 1) {
                max_depth /= 2;
                continue;
            }
            if (max_width > 1) {
                max_width /= 2;
                continue;
            }
        }
        unsafe {
            Bun__DomFormat__consoleAddForNewLine(formatter, out.len);
            Bun__DomFormat__writerWriteAll(writer, slicePtr(out), out.len);
        }
        return true;
    }
}

pub fn printInSnapshot(formatter: FormatterHandle, writer: WriterHandle, value: JSValue): bool ! JsError {
    const global = unsafe { Bun__DomFormat__prettyGlobal(formatter) };
    const format: SnapshotFormat = @enumFromInt(unsafe { Bun__DomFormat__prettyFormat(formatter) });
    // pretty-format lets an exception from a plugin's `test()` propagate. `isDom` swallows it.
    let matches_dom = false;
    if (format.isPrettyFormat()) {
        const d = classify(global, value)?;
        matches_dom = d.kind != DomKind.None;
    } else {
        matches_dom = isDom(global, value)?;
    }
    if (!matches_dom) return false;

    const indent = unsafe { Bun__DomFormat__prettyIndent(formatter) };
    const depth = unsafe { Bun__DomFormat__prettyDepth(formatter) };
    const is_inline = unsafe { Bun__DomFormat__prettyIsInline(formatter) };
    let printer = Printer{
        global: global,
        host_kind: HostKind.PrettyFormat,
        host: formatter,
        layout: if (is_inline) Layout.Inline else Layout.Indented,
        format: format,
        max_depth: unsafe { Bun__DomFormat__prettyMaxDepth(formatter) },
        max_width: unsafe { Bun__DomFormat__prettyMaxWidth(formatter) },
        give_up_at: 0xFFFF_FFFF_FFFF_FFFF,
    };
    if (!printer.printDom(value, indent, depth)?) return false;
    const out = printer.out.slice();
    const copy_st = unsafe { Bun__DomFormat__prettyCountCopied(formatter, out.len) };
    statusToErr(copy_st)?;
    const extra_line_breaks = indent == 0 && !format.isPrettyFormat() && containsByte(out, '\n');
    if (extra_line_breaks) {
        unsafe { Bun__DomFormat__writerWriteAll(writer, "\n".ptr, 1); }
    }
    unsafe { Bun__DomFormat__writerWriteAll(writer, slicePtr(out), out.len); }
    if (extra_line_breaks) {
        unsafe { Bun__DomFormat__writerWriteAll(writer, "\n".ptr, 1); }
    }
    return true;
}

pub fn jsErrFromDom(e: JsError): bun.JSError {
    if (e == error.Terminated) return error.JSTerminated;
    if (e == error.OutOfMemory) return error.OutOfMemory;
    return error.JSError;
}

pub fn printInMessageForConsole(
    formatter: *jsc.ConsoleObject.Formatter,
    sink: *WriterSink,
    value: jsc.JSValue,
): bun.JSError!bool {
    const res = printInMessage(
        unsafe { @ptrCast(formatter) },
        unsafe { @ptrCast(sink) },
        @intFromEnum(value),
    ) catch e => {
        return jsErrFromDom(e);
    };
    return res;
}

pub fn printInSnapshotForPretty(
    formatter: *PrettyFormatter,
    sink: *WriterSink,
    value: jsc.JSValue,
): bun.JSError!bool {
    const res = printInSnapshot(
        unsafe { @ptrCast(formatter) },
        unsafe { @ptrCast(sink) },
        @intFromEnum(value),
    ) catch e => {
        return jsErrFromDom(e);
    };
    return res;
}
