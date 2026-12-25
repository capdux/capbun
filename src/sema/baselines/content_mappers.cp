// Source: bun-v1.5.0 src/sema/baselines/content_mappers.rs | Eco: standalone
//! In-process test content mappers ported from `internal/testutil/contentmappertest`.

pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn fromSlice(data: []const u8): ByteBuf {
        let buf = ByteBuf{};
        buf.appendSlice(data);
        return buf;
    }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
            while (nc < needed) nc *= 2;
            unsafe {
                const mem = if (_.ptr != null)
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; @memcpy(p[_.len_val..needed], data); } }
        _.len_val = needed;
    }
    ~init() {
        unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
    }
}

pub enum JsonTag: u8 { Null, Number, String, Array, Object }
pub enum Method: u8 { Initialize, OpenProject, CloseProject, Transform }
pub enum CallErrorTag: u8 { NotStarted, Failed }

pub struct JsonEntry {
    name: ByteBuf = ByteBuf{},
    value: Json = Json{},
    ~init() { _.name.~init(); _.value.~init(); }
}

pub struct Json {
    tag: JsonTag = .Null,
    num: f64 = 0.0,
    str_val: ByteBuf = ByteBuf{},
    arr_ptr: ([*]Json!)? = null,
    arr_len: usize = 0,
    arr_cap: usize = 0,
    obj_ptr: ([*]JsonEntry!)? = null,
    obj_len: usize = 0,
    obj_cap: usize = 0,

    static fn makeNull(): Json { return Json{ tag: .Null }; }
    static fn makeNumber(v: f64): Json { return Json{ tag: .Number, num: v }; }
    static fn makeString(text: []const u8): Json { return Json{ tag: .String, str_val: ByteBuf.fromSlice(text) }; }
    static fn makeArray(): Json { return Json{ tag: .Array }; }
    static fn makeObject(): Json { return Json{ tag: .Object }; }
    fn asStr(): ([]const u8)? { if (_.tag != .String) return null; return _.str_val.slice(); }

    fn get(name: []const u8): (*const Json!)? {
        if (_.tag != .Object) return null;
        if (p := _.obj_ptr) {
            let i: usize = 0;
            while (i < _.obj_len) : (i += 1) {
                if (std.mem.eql(u8, unsafe { p[i].name.slice() }, name)) return unsafe { &p[i].value };
            }
        }
        return null;
    }

    fn pushArray(*_, move item: Json) {
        if (_.arr_len == _.arr_cap) {
            const nc: usize = if (_.arr_cap == 0) 8 else _.arr_cap * 2;
            unsafe {
                const mem = if (_.arr_ptr != null) std.heap.c_allocator.realloc(_.arr_ptr.?[0.._.arr_cap], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(Json, nc) catch @panic("OOM");
                _.arr_ptr = mem.ptr; _.arr_cap = mem.len;
            }
        }
        unsafe { if (_.arr_ptr != null) { let p = _.arr_ptr.?; p[_.arr_len] = move item; } }
        _.arr_len += 1;
    }
    fn pushField(*_, name: []const u8, move value: Json) {
        if (_.obj_len == _.obj_cap) {
            const nc: usize = if (_.obj_cap == 0) 8 else _.obj_cap * 2;
            unsafe {
                const mem = if (_.obj_ptr != null) std.heap.c_allocator.realloc(_.obj_ptr.?[0.._.obj_cap], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(JsonEntry, nc) catch @panic("OOM");
                _.obj_ptr = mem.ptr; _.obj_cap = mem.len;
            }
        }
        unsafe { if (_.obj_ptr != null) { let p = _.obj_ptr.?; p[_.obj_len] = JsonEntry{ name: ByteBuf.fromSlice(name), value: move value }; } }
        _.obj_len += 1;
    }
    fn clone(): Json {
        if (_.tag == .Null) return Json.makeNull();
        if (_.tag == .Number) return Json.makeNumber(_.num);
        if (_.tag == .String) return Json.makeString(_.str_val.slice());
        if (_.tag == .Array) {
            let out = Json.makeArray();
            if (p := _.arr_ptr) { let i: usize = 0; while (i < _.arr_len) : (i += 1) out.pushArray(unsafe { p[i].clone() }); }
            return out;
        }
        let out = Json.makeObject();
        if (p := _.obj_ptr) { let i: usize = 0; while (i < _.obj_len) : (i += 1) out.pushField(unsafe { p[i].name.slice() }, unsafe { p[i].value.clone() }); }
        return out;
    }
    fn writeJson(out: *ByteBuf) {
        if (_.tag == .Null) { out.appendSlice("null"); return; }
        if (_.tag == .Number) { let tmp: [64]u8 = undefined; out.appendSlice(std.fmt.bufPrint(&tmp, "{d}", .{_.num}) catch "0"); return; }
        if (_.tag == .String) { out.appendSlice("\""); out.appendSlice(_.str_val.slice()); out.appendSlice("\""); return; }
        if (_.tag == .Array) {
            out.appendSlice("[");
            if (p := _.arr_ptr) { let i: usize = 0; while (i < _.arr_len) : (i += 1) { if (i > 0) out.appendSlice(","); unsafe { p[i].writeJson(out); } } }
            out.appendSlice("]");
            return;
        }
        out.appendSlice("{");
        if (p := _.obj_ptr) {
            let i: usize = 0;
            while (i < _.obj_len) : (i += 1) {
                if (i > 0) out.appendSlice(",");
                out.appendSlice("\""); out.appendSlice(unsafe { p[i].name.slice() }); out.appendSlice("\":");
                unsafe { p[i].value.writeJson(out); }
            }
        }
        out.appendSlice("}");
    }
    ~init() {
        _.str_val.~init();
        unsafe {
            if (p := _.arr_ptr) { let i: usize = 0; while (i < _.arr_len) : (i += 1) p[i].~init(); std.heap.c_allocator.free(p[0.._.arr_cap]); _.arr_ptr = null; _.arr_len = 0; _.arr_cap = 0; }
            if (p := _.obj_ptr) { let i: usize = 0; while (i < _.obj_len) : (i += 1) p[i].~init(); std.heap.c_allocator.free(p[0.._.obj_cap]); _.obj_ptr = null; _.obj_len = 0; _.obj_cap = 0; }
        }
    }
}

pub struct CallError { tag: CallErrorTag = .Failed, detail: ByteBuf = ByteBuf{}, ~init() { _.detail.~init(); } }
pub struct CallOutcome {
    is_ok: bool = true,
    value: Json? = null,
    failure: CallError = CallError{},
    ~init() { if (_.value != null) { let v = move _.value.?; drop(v); _.value = null; } _.failure.~init(); }
}
pub struct Segment { virtual_start: usize = 0, virtual_length: usize = 0, original_start: usize = 0, original_length: usize = 0, kind: i64 = 0 }
struct SegmentBuf {
    ptr: ([*]Segment!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const Segment { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Segment = undefined; return e[0..0]; }
    fn push(*_, item: Segment) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(Segment, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

struct DirectiveRow { vals: [6]i64 = [0, 0, 0, 0, 0, 0], len_val: usize = 0 }
struct ProjectEntry { handle: ByteBuf = ByteBuf{}, options: Json = Json{}, ~init() { _.handle.~init(); _.options.~init(); } }

fn jsonNumbers(tuple: []const i64): Json {
    let arr = Json.makeArray();
    for (it of tuple) arr.pushArray(Json.makeNumber(@as(f64, @floatFromInt(it))));
    return arr;
}
fn failedError(detail: []const u8): CallError {
    let msg = ByteBuf.fromSlice("ipc: remote error [-32603]: ");
    msg.appendSlice(detail);
    return CallError{ tag: .Failed, detail: move msg };
}
fn mappingsJson(segments: []const Segment): Json {
    let arr = Json.makeArray();
    for (it of segments) {
        const vals: [5]i64 = [@as(i64, @intCast(it.virtual_start)), @as(i64, @intCast(it.virtual_length)), @as(i64, @intCast(it.original_start)), @as(i64, @intCast(it.original_length)), it.kind];
        arr.pushArray(jsonNumbers(vals[0..5]));
    }
    return arr;
}
fn identityMappedOutput(content: []const u8): Json {
    const whole: [1]Segment = [Segment{ virtual_length: content.len, original_length: content.len }];
    let obj = Json.makeObject();
    obj.pushField("text", Json.makeString(content)); obj.pushField("extension", Json.makeString(".ts")); obj.pushField("mappings", mappingsJson(whole[0..1]));
    return obj;
}
fn withSupplemental(text: []const u8, move supplemental: Json): Json {
    let sup_arr = Json.makeArray();
    sup_arr.pushArray(move supplemental);
    let obj = Json.makeObject();
    obj.pushField("text", Json.makeString(text)); obj.pushField("extension", Json.makeString(".ts")); obj.pushField("supplemental", move sup_arr);
    return obj;
}
fn makeSegment(v0: usize, v1: usize, o0: usize, o1: usize, kind: i64): Segment {
    return Segment{ virtual_start: v0, virtual_length: v1 - v0, original_start: o0, original_length: o1 - o0, kind: kind };
}
fn trimAscii(s: []const u8): []const u8 { return std.mem.trim(u8, s, " \t\r\n"); }
fn stripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? { if (std.mem.startsWith(u8, s, prefix)) return s[prefix.len..]; return null; }
fn lineEndFrom(content: []const u8, start_pos: usize): usize { if (rel := std.mem.indexOfScalar(u8, content[start_pos..], '\n')) return start_pos + rel; return content.len; }

pub struct TestMappers {
    projects_ptr: ([*]ProjectEntry!)? = null,
    projects_len: usize = 0,
    projects_cap: usize = 0,

    fn pushProject(*_, handle: []const u8, move options: Json) {
        if (_.projects_len == _.projects_cap) {
            const nc: usize = if (_.projects_cap == 0) 4 else _.projects_cap * 2;
            unsafe {
                const mem = if (_.projects_ptr != null) std.heap.c_allocator.realloc(_.projects_ptr.?[0.._.projects_cap], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(ProjectEntry, nc) catch @panic("OOM");
                _.projects_ptr = mem.ptr; _.projects_cap = mem.len;
            }
        }
        unsafe { if (_.projects_ptr != null) { let p = _.projects_ptr.?; p[_.projects_len] = ProjectEntry{ handle: ByteBuf.fromSlice(handle), options: move options }; } }
        _.projects_len += 1;
    }
    fn closeProject(*_, handle: []const u8) {
        if (_.projects_ptr != null) {
            let p = _.projects_ptr.?;
            let w: usize = 0;
            let r: usize = 0;
            while (r < _.projects_len) : (r += 1) {
                if (unsafe { std.mem.eql(u8, p[r].handle.slice(), handle) }) unsafe { p[r].~init(); }
                else { if (w != r) unsafe { p[w] = move p[r]; } w += 1; }
            }
            _.projects_len = w;
        }
    }
    fn findOptions(handle: []const u8): (*const Json!)? {
        if (p := _.projects_ptr) {
            let i: usize = 0;
            while (i < _.projects_len) : (i += 1) { if (unsafe { std.mem.eql(u8, p[i].handle.slice(), handle) }) return unsafe { &p[i].options }; }
        }
        return null;
    }
    fn call(*_, command: []const u8, method: Method, params: *const Json!): CallOutcome {
        let source: []const u8 = "";
        if (std.mem.eql(u8, command, "compiler-test-mapper")) { source = "box"; }
        else if (std.mem.eql(u8, command, "lisp-mapper")) { source = "lisp"; }
        else if (std.mem.eql(u8, command, "failing-mapper") || std.mem.eql(u8, command, "supplemental-mapper")
            || std.mem.eql(u8, command, "supplemental-diagnostics-mapper") || std.mem.eql(u8, command, "supplemental-globals-mapper")
            || std.mem.eql(u8, command, "supplemental-module-mapper")) { source = "mapper"; }
        else {
            let msg = ByteBuf.fromSlice("contentmappertest: unknown mapper command [");
            msg.appendSlice(command); msg.appendSlice("]");
            return CallOutcome{ is_ok: false, failure: CallError{ tag: .NotStarted, detail: move msg } };
        }
        let handle: []const u8 = "";
        if (hp := unsafe { params.get("projectHandle") }) { if (hs := unsafe { hp.asStr() }) handle = hs; }
        if (method == .Initialize) {
            let obj = Json.makeObject();
            obj.pushField("positionEncoding", Json.makeString("utf-8"));
            obj.pushField("diagnosticSource", Json.makeString(source));
            return CallOutcome{ is_ok: true, value: move obj };
        }
        if (method == .OpenProject) {
            let opts = Json.makeNull();
            if (op := unsafe { params.get("compilerOptions") }) opts = unsafe { op.clone() };
            _.pushProject(handle, move opts);
            return CallOutcome{ is_ok: true, value: Json.makeObject() };
        }
        if (method == .CloseProject) { _.closeProject(handle); return CallOutcome{ is_ok: true, value: Json.makeNull() }; }
        let content: []const u8 = "";
        if (cp := unsafe { params.get("content") }) { if (cs := unsafe { cp.asStr() }) content = cs; }
        let file_name: []const u8 = "";
        if (fp := unsafe { params.get("fileName") }) { if (fs := unsafe { fp.asStr() }) file_name = fs; }
        return _.transform(command, handle, file_name, content);
    }
    fn transform(command: []const u8, handle: []const u8, file_name: []const u8, content: []const u8): CallOutcome {
        if (std.mem.eql(u8, command, "compiler-test-mapper")) return CallOutcome{ is_ok: true, value: transformBox(content, _.findOptions(handle)) };
        if (std.mem.eql(u8, command, "lisp-mapper")) {
            const segs: [4]Segment = [makeSegment(0, 3, 1, 2, 2), makeSegment(4, 5, 3, 4, 0), makeSegment(7, 8, 5, 6, 0), makeSegment(10, 16, 7, 13, 0)];
            let obj = Json.makeObject();
            obj.pushField("text", Json.makeString("add(1, 2, \"oops\");"));
            obj.pushField("extension", Json.makeString(".ts"));
            obj.pushField("mappings", mappingsJson(segs[0..4]));
            return CallOutcome{ is_ok: true, value: move obj };
        }
        if (std.mem.eql(u8, command, "supplemental-mapper")) return CallOutcome{ is_ok: true, value: withSupplemental("export {};", identityMappedOutput(content)) };
        if (std.mem.eql(u8, command, "supplemental-diagnostics-mapper")) {
            const prefix = "missingSupplementalGlobal;\n";
            const mapped: [1]Segment = [Segment{ virtual_start: prefix.len, virtual_length: content.len, original_length: content.len }];
            let full = ByteBuf.fromSlice(prefix); full.appendSlice(content);
            let sup = Json.makeObject();
            sup.pushField("text", Json.makeString(full.slice())); sup.pushField("extension", Json.makeString(".ts")); sup.pushField("mappings", mappingsJson(mapped[0..1]));
            return CallOutcome{ is_ok: true, value: withSupplemental("export {};", move sup) };
        }
        if (std.mem.eql(u8, command, "supplemental-globals-mapper")) {
            let sup_text: []const u8 = "";
            if (std.mem.endsWith(u8, file_name, "/a.vue")) sup_text = "/// <reference path=\"./extra.d.ts\" />\ninterface Shared extends Extra { value: string }"
            else if (std.mem.endsWith(u8, file_name, "/b.vue")) sup_text = "declare const shared: Shared;"
            else return CallOutcome{ is_ok: false, failure: failedError("unexpected supplemental global input") };
            let sup = Json.makeObject();
            sup.pushField("text", Json.makeString(sup_text)); sup.pushField("extension", Json.makeString(".ts"));
            return CallOutcome{ is_ok: true, value: withSupplemental("export default shared.value;", move sup) };
        }
        if (std.mem.eql(u8, command, "supplemental-module-mapper")) {
            let sup = Json.makeObject();
            sup.pushField("text", Json.makeString("export const privateValue: number = \"wrong\";")); sup.pushField("extension", Json.makeString(".ts"));
            return CallOutcome{ is_ok: true, value: withSupplemental("export default 1;", move sup) };
        }
        return CallOutcome{ is_ok: false, failure: failedError("content mapper failed to transform the file") };
    }
    fn stop() {}
    fn close() {}
    ~init() {
        unsafe { if (p := _.projects_ptr) { let i: usize = 0; while (i < _.projects_len) : (i += 1) p[i].~init(); std.heap.c_allocator.free(p[0.._.projects_cap]); _.projects_ptr = null; _.projects_len = 0; _.projects_cap = 0; } }
    }
}

fn writeMapped(text: *ByteBuf, segments: *SegmentBuf, written: []const u8, src_start: usize, src_end: usize, kind: i64) {
    segments.push(Segment{ virtual_start: text.len_val, virtual_length: written.len, original_start: src_start, original_length: src_end - src_start, kind: kind });
    text.appendSlice(written);
}

pub fn transformBox(content: []const u8, options: (*const Json!)?): Json {
    let text = ByteBuf.fromSlice("const __VERSION = \"1.0.0\";\n");
    let segments = SegmentBuf{};
    let diagnostics = Json.makeArray();
    let pos: usize = 0;
    while (pos < content.len) {
        const rel = std.mem.indexOf(u8, content[pos..], "#{");
        const verbatim_end = if (rel != null) pos + rel.? else content.len;
        if (verbatim_end > pos) writeMapped(*text, *segments, content[pos..verbatim_end], pos, verbatim_end, 0);
        if (rel == null) break;
        const token_start = pos + rel.?;
        const line_end = lineEndFrom(content, token_start);
        const close_opt = std.mem.indexOfScalar(u8, content[token_start..line_end], '}');
        if (close_opt == null) {
            writeMapped(*text, *segments, "undefined", token_start, line_end, 1);
            let diag = Json.makeObject();
            diag.pushField("messageText", Json.makeString("Unclosed interpolation."));
            diag.pushField("start", Json.makeNumber(@as(f64, @floatFromInt(token_start))));
            diag.pushField("length", Json.makeNumber(@as(f64, @floatFromInt(line_end - token_start))));
            diag.pushField("code", Json.makeNumber(1000.0));
            diagnostics.pushArray(move diag);
            pos = line_end;
            continue;
        }
        const token_end = token_start + close_opt.? + 1;
        const name = content[token_start + 2..token_end - 1];
        let rendered = ByteBuf{};
        let found_val = false;
        if (opt_ptr := options) {
            if (val_ptr := unsafe { opt_ptr.get(name) }) { unsafe { val_ptr.writeJson(*rendered); } found_val = true; }
        }
        if (!found_val) rendered.appendSlice("undefined");
        writeMapped(*text, *segments, rendered.slice(), token_start, token_end, 1);
        pos = token_end;
    }
    const first_end = lineEndFrom(content, 0);
    let result = Json.makeObject();
    result.pushField("text", Json.makeString(text.slice()));
    if (raw_ext := stripPrefix(content[0..first_end], "// @box-extension:")) {
        result.pushField("extension", Json.makeString(trimAscii(raw_ext)));
    } else {
        result.pushField("extension", Json.makeString(".ts"));
    }
    result.pushField("mappings", mappingsJson(segments.slice()));
    result.pushField("diagnostics", move diagnostics);
    if (dd := diagnosticDirectives(content, segments.slice())) result.pushField("diagnosticDirectives", move dd);
    return result;
}

fn findContainingSegment(segments: []const Segment, position: usize): Segment? {
    for (it of segments) { if (position >= it.original_start && position < it.original_start + it.original_length) return it; }
    return null;
}
pub fn originalToVirtualSpan(segments: []const Segment, start: usize, end: usize): ([2]usize)? {
    const first_opt = findContainingSegment(segments, start);
    const last_opt = findContainingSegment(segments, end - 1);
    if (first_opt == null || last_opt == null) return null;
    const first = first_opt.?;
    const last = last_opt.?;
    const v_from = if (first.kind == 0) first.virtual_start + (start - first.original_start) else first.virtual_start;
    const v_to = if (last.kind == 0) last.virtual_start + (end - last.original_start) else last.virtual_start + last.virtual_length;
    const out: [2]usize = [v_from, v_to];
    return out;
}
fn wrapDirectives(move directives: Json, move unused: Json): Json {
    let obj = Json.makeObject();
    obj.pushField("unusedExpectDirectiveDiagnostics", move unused); obj.pushField("directives", move directives);
    return obj;
}
fn unusedDiagnostic(code: f64, text: []const u8): Json {
    let obj = Json.makeObject();
    obj.pushField("code", Json.makeNumber(code)); obj.pushField("messageText", Json.makeString(text));
    return obj;
}

pub fn diagnosticDirectives(content: []const u8, segments: []const Segment): Json? {
    if (rest := stripPrefix(content, "// @box-invalid-directive:")) {
        const nl = std.mem.indexOfScalar(u8, rest, '\n') ?? rest.len;
        const name = trimAscii(rest[0..nl]);
        const beyond: i64 = @as(i64, @intCast(content.len)) + 1;
        let dirs = Json.makeArray();
        let unused = Json.makeArray();
        if (std.mem.eql(u8, name, "invalid-range")) { const v: [5]i64 = [0, 0, -1, 0, 0]; dirs.pushArray(jsonNumbers(v[0..5])); }
        else if (std.mem.eql(u8, name, "original-range-out-of-bounds")) { const v: [5]i64 = [beyond, 0, 0, 0, 0]; dirs.pushArray(jsonNumbers(v[0..5])); }
        else if (std.mem.eql(u8, name, "virtual-range-out-of-bounds")) { const v: [5]i64 = [0, 0, 1 << 20, 1 << 20, 0]; dirs.pushArray(jsonNumbers(v[0..5])); }
        else if (std.mem.eql(u8, name, "invalid-policy")) { const v: [5]i64 = [0, 0, 0, 0, 2]; dirs.pushArray(jsonNumbers(v[0..5])); }
        else if (std.mem.eql(u8, name, "ignore-with-unused-diagnostic")) { const v: [5]i64 = [0, 0, 0, 0, 0]; dirs.pushArray(jsonNumbers(v[0..5])); unused.pushArray(unusedDiagnostic(0.0, "")); }
        else if (std.mem.eql(u8, name, "expect-without-unused-diagnostic")) { const v: [5]i64 = [0, 0, 0, 0, 1]; dirs.pushArray(jsonNumbers(v[0..5])); }
        else if (std.mem.eql(u8, name, "invalid-unused-diagnostic-index")) { const v: [6]i64 = [0, 0, 0, 0, 1, 1]; dirs.pushArray(jsonNumbers(v[0..6])); unused.pushArray(unusedDiagnostic(0.0, "")); }
        else if (std.mem.eql(u8, name, "overlap")) { const a: [5]i64 = [0, 0, 0, 2, 0]; const b: [5]i64 = [0, 0, 1, 3, 0]; dirs.pushArray(jsonNumbers(a[0..5])); dirs.pushArray(jsonNumbers(b[0..5])); }
        else return null;
        return wrapDirectives(move dirs, move unused);
    }
    let rows: [64]DirectiveRow = undefined;
    let row_count: usize = 0;
    let unused = Json.makeArray();
    let line_start: usize = 0;
    while (line_start < content.len) {
        const line_end = lineEndFrom(content, line_start);
        const trimmed = trimAscii(content[line_start..line_end]);
        const expected = stripPrefix(trimmed, "// @box-expect-error:");
        if (text := expected) unused.pushArray(unusedDiagnostic(2578.0, trimAscii(text)));
        if ((expected != null || std.mem.eql(u8, trimmed, "// @box-ignore")) && line_end < content.len) {
            const aff_start = line_end + 1;
            const aff_end = lineEndFrom(content, aff_start);
            if (aff_end > aff_start) {
                if (span := originalToVirtualSpan(segments, aff_start, aff_end)) {
                    if (row_count < 64) {
                        let row = DirectiveRow{
                            vals: [@as(i64, @intCast(line_start)), @as(i64, @intCast(line_end - line_start)), @as(i64, @intCast(span[0])), @as(i64, @intCast(span[1])), if (expected != null) 1 else 0, if (expected != null) @as(i64, @intCast(unused.arr_len)) - 1 else 0],
                            len_val: if (expected != null) 6 else 5,
                        };
                        rows[row_count] = row;
                        row_count += 1;
                    }
                }
            }
        }
        line_start = line_end + 1;
    }
    if (unused.arr_len == 1) { let i: usize = 0; while (i < row_count) : (i += 1) { if (rows[i].len_val > 5) rows[i].len_val = 5; } }
    if (row_count == 0 && unused.arr_len == 0) return null;
    let dirs = Json.makeArray();
    let i: usize = 0;
    while (i < row_count) : (i += 1) dirs.pushArray(jsonNumbers(rows[i].vals[0..rows[i].len_val]));
    return wrapDirectives(move dirs, move unused);
}
