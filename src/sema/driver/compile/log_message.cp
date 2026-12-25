// Source: bun-v1.5.0 src/sema/driver/compile/log_message.rs | Eco: standalone
//! Converts `sema` diagnostics into `bun_ast` log messages with owned byte buffers.

pub const MAX_SHOWN_LINE: usize = 1024;
pub enum Category: u8 { error_cat, warning, suggestion, message }
pub enum MsgKind: u8 { err_kind, warn_kind }
pub union(enum) MsgMetadata { build, typescript: u32 }

pub struct OwnedBytes {
    ptr: ([*]u8)? = null, len: usize = 0, cap: usize = 0,

    static fn initCapacity(cap: usize): OwnedBytes {
        if (cap == 0) return OwnedBytes{};
        let out_ptr: ([*]u8)? = null;
        unsafe { out_ptr = (std.heap.c_allocator.alloc(u8, cap) catch @panic("OOM")).ptr; }
        return OwnedBytes{ ptr: out_ptr, len: 0, cap: cap };
    }

    static fn fromSlice(src: []const u8): OwnedBytes {
        let buf = OwnedBytes.initCapacity(src.len);
        buf.appendSlice(src);
        return buf;
    }

    fn appendSlice(*_, src: []const u8) {
        if (src.len == 0) return;
        const needed = _.len + src.len;
        if (needed > _.cap) {
            const nc = if (needed > _.cap * 2) needed else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        unsafe { @memcpy(_.ptr.?[_.len..needed], src); }
        _.len = needed;
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct Location {
    file: OwnedBytes,
    line_text: OwnedBytes? = null,
    length: usize = 0, offset: usize = 0, line: i32 = 0, column: i32 = 0,

    ~init() {
        _.file.~init();
        if (*lt := _.line_text) lt.~init();
    }
}

pub struct MsgData {
    text: OwnedBytes,
    location: Location? = null,

    ~init() {
        _.text.~init();
        if (*loc := _.location) loc.~init();
    }
}

pub struct NotesVec {
    ptr: ([*]MsgData)? = null, len: usize = 0, cap: usize = 0,

    fn push(*_, move item: MsgData) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 4 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(MsgData, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = move item; }
        _.len += 1;
    }

    ~init() {
        let i: usize = 0;
        while (i < _.len) : (i += 1) unsafe { _.ptr.?[i].~init(); }
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct Msg {
    kind: MsgKind, data: MsgData, metadata: MsgMetadata, notes: NotesVec,
    ~init() { _.data.~init(); _.notes.~init(); }
}

pub struct Diagnostic {
    path: []const u8 = "", start: u32 = 0, end: u32 = 0, line: u32 = 0, column: u32 = 0,
    code: u32 = 0, category: Category = .error_cat, text: []const u8 = "",
    source: []const []const u8 = [], source_line: u32 = 0, related: []const Diagnostic = [],
}

pub fn metadataOf(diagnostic: Diagnostic): MsgMetadata {
    return if (diagnostic.code != 0) MsgMetadata{ typescript: diagnostic.code } else .build;
}

pub fn logMessage(diagnostic: Diagnostic): Msg? {
    const kind: MsgKind = switch (diagnostic.category) {
        .error_cat => .err_kind,
        .warning => .warn_kind,
        .suggestion, .message => return null,
    };
    let notes = NotesVec{};
    for (rel of diagnostic.related) notes.push(logDataOf(rel));
    return Msg{
        kind: kind,
        data: logDataOf(diagnostic),
        metadata: metadataOf(diagnostic),
        notes: move notes,
    };
}

fn logDataOf(reported: Diagnostic): MsgData {
    let text = OwnedBytes.initCapacity(reported.text.len + 16);
    if (reported.code != 0) {
        let prefix_buf: [32]u8 = undefined;
        const prefix = std.fmt.bufPrint(&prefix_buf, "TS{d}: ", .{ reported.code }) catch "";
        text.appendSlice(prefix);
    }
    text.appendSlice(reported.text);
    let location: Location? = null;
    if (reported.path.len > 0) {
        let line_text: OwnedBytes? = null;
        if (reported.line >= reported.source_line) {
            const idx: usize = (reported.line - reported.source_line) as usize;
            if (idx < reported.source.len && reported.source[idx].len <= MAX_SHOWN_LINE) {
                line_text = OwnedBytes.fromSlice(reported.source[idx]);
            }
        }
        const span_len: usize = if (reported.end >= reported.start) (reported.end - reported.start) as usize else 0;
        location = Location{
            file: OwnedBytes.fromSlice(reported.path),
            line_text: move line_text,
            length: span_len,
            offset: reported.start as usize,
            line: reported.line as i32,
            column: reported.column as i32,
        };
    }
    return MsgData{ text: move text, location: move location };
}
