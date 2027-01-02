// Source: bun-v1.5.0 src/websocket/reader.rs | Eco: standalone
//! The frames that a server receives.

import frame from "./frame.cp";

const MAX_CONTROL_PAYLOAD = frame.MAX_CONTROL_PAYLOAD;
const Opcode = frame.Opcode;
const WebsocketHeader = frame.WebsocketHeader;
const isValidCloseCode = frame.isValidCloseCode;

const MAX_HEAD_LEN: usize = 14;
const PARTIAL_HEAD_LEN: usize = 13;
/// The peer chooses the length.
const MAX_RESERVED_LEN: usize = 16 * 1024 * 1024;

pub struct CloseInfo { code: u16, reason: []const u8 }
pub struct WsFailureInfo { key: i32, detail: u16? }

/// Why a connection is failed (RFC 6455 §7.1.7).
pub union(enum) Failure {
    Unmasked: void,
    Rsv1: void,
    Rsv2Or3: void,
    Opcode: Opcode,
    Continuation: void,
    Interleaved: Opcode,
    FragmentedControlFrame: void,
    ControlFrameTooBig: u8,
    ClosePayload: void,
    CloseCode: u16,
    Text: void,
    CompressedData: void,
    MessageTooBig: void,
    UnsupportedLength: void,
    OutOfMemory: void,

    /// The close code and the reason for the peer.
    fn close(): CloseInfo {
        return switch (_) {
            .Unmasked => CloseInfo{ code: 1002, reason: "Received an incorrectly masked frame" },
            .Rsv1 => CloseInfo{ code: 1002, reason: "Received unexpected RSV1 bit" },
            .Rsv2Or3 => CloseInfo{ code: 1002, reason: "Received unexpected RSV2 or RSV3 bit" },
            .Opcode => CloseInfo{ code: 1002, reason: "Received invalid opcode" },
            .Continuation => CloseInfo{ code: 1002, reason: "Received continuation frame outside a fragmented message" },
            .Interleaved => CloseInfo{ code: 1002, reason: "Received new message inside a fragmented message" },
            .FragmentedControlFrame => CloseInfo{ code: 1002, reason: "Received fragmented control frame" },
            .ControlFrameTooBig => CloseInfo{ code: 1002, reason: "Received too big control frame" },
            .ClosePayload => CloseInfo{ code: 1002, reason: "Received invalid close payload" },
            .CloseCode => CloseInfo{ code: 1002, reason: "Received invalid close code" },
            .Text => CloseInfo{ code: 1007, reason: "Received invalid UTF-8" },
            .CompressedData => CloseInfo{ code: 1007, reason: "Received invalid compressed data" },
            .MessageTooBig, .UnsupportedLength => CloseInfo{ code: 1009, reason: "Received too big message" },
            .OutOfMemory => CloseInfo{ code: 1011, reason: "Received message that does not fit in memory" },
        };
    }

    /// The key in `serverFailures` (src/js/thirdparty/ws.ts), and the number in its message.
    fn forWsPackage(): WsFailureInfo {
        return switch (_) {
            .Unmasked => WsFailureInfo{ key: 1, detail: null },
            .Rsv1 => WsFailureInfo{ key: 2, detail: null },
            .Rsv2Or3 => WsFailureInfo{ key: 3, detail: null },
            .Opcode => |op| WsFailureInfo{ key: 4, detail: u16(op.toU8()) },
            .Interleaved => |op| WsFailureInfo{ key: 4, detail: u16(op.toU8()) },
            .Continuation => WsFailureInfo{ key: 4, detail: 0 },
            .FragmentedControlFrame => WsFailureInfo{ key: 5, detail: null },
            .ControlFrameTooBig => |n| WsFailureInfo{ key: 6, detail: u16(n) },
            .ClosePayload => WsFailureInfo{ key: 6, detail: 1 },
            .CloseCode => |code| WsFailureInfo{ key: 7, detail: code },
            .Text => WsFailureInfo{ key: 8, detail: null },
            .MessageTooBig => WsFailureInfo{ key: 9, detail: null },
            .UnsupportedLength => WsFailureInfo{ key: 10, detail: null },
            .CompressedData => WsFailureInfo{ key: 11, detail: null },
            .OutOfMemory => WsFailureInfo{ key: 12, detail: null },
        };
    }
}

pub union(enum) ParseCloseResult { Ok: CloseInfo, Err: Failure }

/// The code and the reason of a Close frame.
pub fn parseClose(data: []const u8, validates_utf8: bool): ParseCloseResult {
    if (data.len == 0) return ParseCloseResult{ Ok: CloseInfo{ code: 1005, reason: data } };
    if (data.len < 2) return ParseCloseResult{ Err: Failure{ ClosePayload: undefined } };
    const code = std.mem.readInt(u16, data[0..2], .big);
    if (!isValidCloseCode(code)) return ParseCloseResult{ Err: Failure{ CloseCode: code } };
    const reason = data[2..];
    if (validates_utf8 && !std.unicode.utf8ValidateSlice(reason)) {
        return ParseCloseResult{ Err: Failure{ Text: undefined } };
    }
    return ParseCloseResult{ Ok: CloseInfo{ code: code, reason: reason } };
}

/// Owned dynamic byte buffer with deterministic RAII cleanup (`~init()`).
pub struct ByteBuf {
    allocator: std.mem.Allocator,
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(allocator: std.mem.Allocator): ByteBuf {
        return ByteBuf{ allocator: allocator, ptr: undefined, len_val: 0, cap_val: 0 };
    }

    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn tryReserveExact(*_, additional: usize): bool {
        const needed = std.math.add(usize, _.len_val, additional) catch return false;
        if (needed <= _.cap_val) return true;
        unsafe {
            const mem = if (_.cap_val == 0)
                _.allocator.alloc(u8, needed) catch return false
            else
                _.allocator.realloc(_.ptr[0.._.cap_val], needed) catch return false;
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
        return true;
    }

    fn tryReserve(*_, additional: usize): bool {
        const needed = std.math.add(usize, _.len_val, additional) catch return false;
        if (needed <= _.cap_val) return true;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val;
        while (new_cap < needed) {
            const doubled = std.math.mul(usize, new_cap, 2) catch needed;
            new_cap = if (doubled < needed) needed else doubled;
            if (new_cap == needed) break;
        }
        return _.tryReserveExact(new_cap - _.len_val);
    }

    fn extendFromSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        unsafe { @memcpy(_.ptr[_.len_val .. _.len_val + data.len], data); }
        _.len_val += data.len;
    }

    ~init() {
        if (_.cap_val != 0) {
            unsafe { _.allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Borrowed or owned payload bytes (`Cow<'a, [u8]>` equivalent).
pub union(enum) MessageData {
    Borrowed: []const u8,
    Owned: ByteBuf,

    fn slice(): []const u8 {
        return switch (_) {
            .Borrowed => |s| s,
            .Owned => |b| b.slice(),
        };
    }

    ~init() {
        if (_ == .Owned) {
            _.Owned.~init();
        }
    }
}

/// A whole message, or a control frame.
pub struct FrameMessage {
    opcode: Opcode,
    is_compressed: bool,
    /// An owned one goes back to `Reader.reuse`.
    data: MessageData,

    fn bytes(): []const u8 { return _.data.slice(); }
    ~init() { _.data.~init(); }
}

/// For a control frame that took several reads.
pub type ControlFrameRoom = [MAX_CONTROL_PAYLOAD]u8;

pub struct SliceCursor {
    bytes: []u8,
}

pub union(enum) ReadFrameResult { More: void, Ready: FrameMessage, Err: Failure }
union(enum) HeadOutcome { More: void, Ready: bool, Err: Failure }
union(enum) ParseHeadOutcome { More: void, Len: usize, Err: Failure }
union(enum) MessageOutcome { More: void, Ready: MessageData, Err: Failure }
union(enum) ControlOutcome { More: void, Ready: []const u8, Err: Failure }

enum Compression: u8 { Disabled, Enabled, InMessage }

pub struct Reader {
    allocator: std.mem.Allocator,
    /// The fragments of a message so far, then `control_len` bytes of a control frame.
    buffer: ByteBuf,
    control_len: u8 = 0,
    partial_head: [PARTIAL_HEAD_LEN]u8 = undefined,
    partial_head_len: u8 = 0,
    /// Of the frame whose head was read.
    opcode: Opcode = .Continue,
    mask: u32 = 0,
    remaining: u32 = 0,
    unfinished_message: Opcode? = null,
    compression: Compression = .Disabled,
    expect_masked: bool = true,

    static fn init(allocator: std.mem.Allocator, has_compression: bool, expect_masked: bool): Reader {
        let r = Reader{
            allocator: allocator,
            buffer: ByteBuf.init(allocator),
            compression: if (has_compression) .Enabled else .Disabled,
            expect_masked: expect_masked,
        };
        @memset(r.partial_head[0..PARTIAL_HEAD_LEN], 0);
        return r;
    }

    /// Not while a compressed message arrives.
    fn allowsCompression(): bool { return _.compression == .Enabled; }

    /// Takes what `input` has of one frame, and unmasks it in place.
    @inline
    fn readFrame(*_, input: *SliceCursor, max_len: u32, room: *ControlFrameRoom): ReadFrameResult {
        if (_.remaining == 0) {
            switch (_.readHead(input, max_len)) {
                .Err => |f| return ReadFrameResult{ Err: f },
                .More => return ReadFrameResult{ More: undefined },
                .Ready => |ok| { if (!ok) return ReadFrameResult{ More: undefined }; },
            }
        }
        const cur = input.bytes;
        const len = @min(cur.len, usize(_.remaining));
        const chunk = cur[0..len];
        input.bytes = cur[len..];
        unmask(chunk, _.mask);
        _.remaining -= u32(len);
        if (_.remaining != 0) _.mask = std.math.rotr(u32, _.mask, (u32(len) % 4) * 8);

        const opcode = _.opcode;
        if (opcode.isControl()) {
            return switch (_.addToControlFrame(chunk, room)) {
                .Err => |f| ReadFrameResult{ Err: f },
                .More => ReadFrameResult{ More: undefined },
                .Ready => |slice| ReadFrameResult{
                    Ready: FrameMessage{ opcode: opcode, is_compressed: false, data: MessageData{ Borrowed: slice } },
                },
            };
        }
        switch (_.addToMessage(chunk, max_len)) {
            .Err => |f| return ReadFrameResult{ Err: f },
            .More => return ReadFrameResult{ More: undefined },
            .Ready => |data| {
                const is_compressed = _.compression == .InMessage;
                if (is_compressed) _.compression = .Enabled;
                return ReadFrameResult{
                    Ready: FrameMessage{ opcode: opcode, is_compressed: is_compressed, data: move data },
                };
            },
        }
    }

    /// Keeps the allocation for the next message.
    fn reuse(*_, move buf: ByteBuf) {
        if (_.buffer.capacity() == 0) {
            let kept = move buf;
            kept.clear();
            _.buffer.~init();
            _.buffer = move kept;
        } else { drop(buf); }
    }

    /// For a connection that reads no more.
    fn release(*_) {
        _.buffer.~init();
        _.buffer = ByteBuf.init(_.allocator);
        _.control_len = 0;
    }

    /// False if `input` ends first.
    @inline
    fn readHead(*_, input: *SliceCursor, max_len: u32): HeadOutcome {
        const kept = usize(_.partial_head_len);
        let joined: [MAX_HEAD_LEN]u8 = undefined;
        let bytes: []const u8 = input.bytes;
        if (kept != 0) {
            const added = @min(input.bytes.len, MAX_HEAD_LEN - kept);
            @memcpy(joined[0..kept], _.partial_head[0..kept]);
            @memcpy(joined[kept .. kept + added], input.bytes[0..added]);
            bytes = joined[0 .. kept + added];
        }
        switch (_.parseHead(bytes, max_len)) {
            .Err => |f| return HeadOutcome{ Err: f },
            .More => {
                @memcpy(_.partial_head[0..bytes.len], bytes);
                _.partial_head_len = u8(bytes.len);
                let empty: [0]u8 = undefined;
                input.bytes = empty[0..0];
                return HeadOutcome{ Ready: false };
            },
            .Len => |len| {
                _.partial_head_len = 0;
                input.bytes = input.bytes[len - kept ..];
                return HeadOutcome{ Ready: true };
            },
        }
    }

    /// The length of the head. It runs again for a head that was not complete.
    @inline
    fn parseHead(*_, bytes: []const u8, max_len: u32): ParseHeadOutcome {
        if (bytes.len < 2) return ParseHeadOutcome{ More: undefined };
        const header = WebsocketHeader.fromSlice([ bytes[0], bytes[1] ]);
        const rest = bytes[2..];
        if (header.mask() != _.expect_masked) return ParseHeadOutcome{ Err: Failure{ Unmasked: undefined } };
        if (_.expect_masked && rest.len < 4) return ParseHeadOutcome{ More: undefined };

        const opcode = header.opcode();
        if (header.compressed()) {
            if ((opcode != .Text && opcode != .Binary) || _.compression == .Disabled) {
                return ParseHeadOutcome{ Err: Failure{ Rsv1: undefined } };
            }
            _.compression = .InMessage;
        }
        if (header.rsv() != 0) return ParseHeadOutcome{ Err: Failure{ Rsv2Or3: undefined } };
        switch (opcode) {
            .Continue, .Text, .Binary => {},
            .Close, .Ping, .Pong => {
                if (!header.isFinal()) return ParseHeadOutcome{ Err: Failure{ FragmentedControlFrame: undefined } };
                if (usize(header.len()) > MAX_CONTROL_PAYLOAD) {
                    return ParseHeadOutcome{ Err: Failure{ ControlFrameTooBig: header.len() } };
                }
            },
            else => return ParseHeadOutcome{ Err: Failure{ Opcode: opcode } },
        }

        let len: u64 = 0;
        let after_len: []const u8 = rest;
        const hlen = header.len();
        if (hlen < 126) {
            len = u64(hlen);
        } else if (hlen == 126) {
            if (rest.len < 2) return ParseHeadOutcome{ More: undefined };
            len = u64(std.mem.readInt(u16, rest[0..2], .big));
            after_len = rest[2..];
        } else {
            if (rest.len < 8) return ParseHeadOutcome{ More: undefined };
            len = std.mem.readInt(u64, rest[0..8], .big);
            after_len = rest[8..];
        }
        let mask_val: u32 = 0;
        let tail: []const u8 = after_len;
        if (_.expect_masked) {
            if (after_len.len < 4) return ParseHeadOutcome{ More: undefined };
            const mask_bytes = after_len[0..4];
            tail = after_len[4..];
            mask_val = std.mem.readInt(u32, mask_bytes, .little);
        }

        if (opcode == .Continue) {
            if (unfinished := _.unfinished_message) {
                _.opcode = unfinished;
            } else {
                return ParseHeadOutcome{ Err: Failure{ Continuation: undefined } };
            }
        } else if ((opcode == .Text || opcode == .Binary) && _.unfinished_message != null) {
            return ParseHeadOutcome{ Err: Failure{ Interleaved: opcode } };
        } else {
            _.opcode = opcode;
        }
        if (!opcode.isControl()) {
            if (len > u64(max_len)) {
                const fail = if ((len >> 53) == 0) Failure{ MessageTooBig: undefined } else Failure{ UnsupportedLength: undefined };
                return ParseHeadOutcome{ Err: fail };
            }
            _.unfinished_message = if (!header.isFinal()) _.opcode else null;
        }
        _.mask = mask_val;
        _.remaining = u32(len);
        return ParseHeadOutcome{ Len: bytes.len - tail.len };
    }

    @inline
    fn addToMessage(*_, data: []const u8, max_len: u32): MessageOutcome {
        const is_complete = _.remaining == 0 && _.unfinished_message == null;
        if (_.buffer.isEmpty()) {
            if (is_complete) return MessageOutcome{ Ready: MessageData{ Borrowed: data } };
            const len = @min(MAX_RESERVED_LEN, data.len + usize(_.remaining));
            if (len > _.buffer.capacity()) {
                // Growing it would copy the last message. If this fails, it grows as bytes arrive.
                _.buffer.~init();
                _.buffer = ByteBuf.init(_.allocator);
                * = _.buffer.tryReserveExact(len);
            }
        }
        if (_.buffer.len() + data.len > usize(max_len)) return MessageOutcome{ Err: Failure{ MessageTooBig: undefined } };
        if (!_.append(data)) return MessageOutcome{ Err: Failure{ OutOfMemory: undefined } };
        if (is_complete) {
            let owned = move _.buffer;
            _.buffer = ByteBuf.init(_.allocator);
            return MessageOutcome{ Ready: MessageData{ Owned: move owned } };
        }
        return MessageOutcome{ More: undefined };
    }

    @inline
    fn addToControlFrame(*_, data: []const u8, room: *ControlFrameRoom): ControlOutcome {
        if (_.remaining == 0 && _.control_len == 0) return ControlOutcome{ Ready: data };
        if (!_.append(data)) return ControlOutcome{ Err: Failure{ OutOfMemory: undefined } };
        _.control_len += u8(data.len);
        if (_.remaining != 0) return ControlOutcome{ More: undefined };
        const len = usize(_.control_len);
        _.control_len = 0;
        const start = _.buffer.len() - len;
        @memcpy(room.*[0..len], _.buffer.slice()[start .. start + len]);
        _.buffer.truncate(start);
        return ControlOutcome{ Ready: room.*[0..len] };
    }

    fn append(*_, data: []const u8): bool {
        if (!_.buffer.tryReserve(data.len) && !_.buffer.tryReserveExact(data.len)) return false;
        _.buffer.extendFromSlice(data);
        return true;
    }

    ~init() { _.buffer.~init(); }
}

@inline
fn unmaskWords(block: []u8, mask: u32) {
    let i: usize = 0;
    while (i + 4 <= block.len) : (i += 4) {
        const w = std.mem.readInt(u32, block[i..][0..4], .little);
        std.mem.writeInt(u32, block[i..][0..4], w ^ mask, .little);
    }
}

@inline
fn unmask(data: []u8, mask: u32) {
    if (mask == 0) return;
    let offset: usize = 0;
    while (offset + 64 <= data.len) : (offset += 64) unmaskWords(data[offset .. offset + 64], mask);
    const steps: [4]usize = [ 32, 16, 8, 4 ];
    for (step of steps) {
        if (offset + step <= data.len) {
            unmaskWords(data[offset .. offset + step], mask);
            offset += step;
        }
    }
    let mask_bytes: [4]u8 = undefined;
    std.mem.writeInt(u32, &mask_bytes, mask, .little);
    let idx: usize = 0;
    while (offset < data.len) : (offset += 1) {
        data[offset] ^= mask_bytes[idx];
        idx += 1;
    }
}
