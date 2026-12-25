// Source: bun-v1.5.0 src/sys/windows_format/ipc_frame.rs | Eco: standalone

//! Framing that Node.js and Bun use on the IPC pipe between a process and its child.

/// Four `u32` fields: flags, reserved, data length, reserved.
const FIXED_HEADER_LEN: usize = 16;
/// `WSAPROTOCOL_INFOW`
pub const SOCKET_INFO_LEN: usize = 628;
/// The socket info, followed by a `u32` delayed `listen` error for the receiver to report.
const SOCKET_TRANSFER_LEN: usize = SOCKET_INFO_LEN + 4;

pub const MAX_HEADER_LEN: usize = FIXED_HEADER_LEN + SOCKET_TRANSFER_LEN;

const HAS_DATA: u32 = 1;
const HAS_SOCKET: u32 = 2;
const SOCKET_IS_CONNECTED: u32 = 4;

pub struct SocketTransfer {
    info: []const u8,
    is_connected: bool,
}

fn ipcWriteU32LE(out: []u8, offset: usize, value: u32) {
    out[offset] = u8(value & 0xFF);
    out[offset + 1] = u8((value >> 8) & 0xFF);
    out[offset + 2] = u8((value >> 16) & 0xFF);
    out[offset + 3] = u8((value >> 24) & 0xFF);
}

fn ipcReadU32LE(bytes: []const u8, offset: usize): u32 {
    return u32(bytes[offset])
        | (u32(bytes[offset + 1]) << 8)
        | (u32(bytes[offset + 2]) << 16)
        | (u32(bytes[offset + 3]) << 24);
}

/// Returns the length of the header for `data_len` bytes of data. Send it in a single write, as Node.js does.
pub fn writeHeader(out: *[MAX_HEADER_LEN]u8, data_len: u32, socket: SocketTransfer?): usize {
    let flags: u32 = if (data_len > 0) HAS_DATA else 0;
    if (sock := socket) {
        flags |= HAS_SOCKET;
        if (sock.is_connected) {
            flags |= SOCKET_IS_CONNECTED;
        }
    }
    const fields: [4]u32 = [flags, 0, data_len, 0];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        ipcWriteU32LE(out[0..MAX_HEADER_LEN], i * 4, fields[i]);
    }
    if (sock := socket) {
        @memcpy(out[FIXED_HEADER_LEN..FIXED_HEADER_LEN + SOCKET_INFO_LEN], sock.info[0..SOCKET_INFO_LEN]);
        @memset(out[FIXED_HEADER_LEN + SOCKET_INFO_LEN..MAX_HEADER_LEN], 0);
        return MAX_HEADER_LEN;
    }
    return FIXED_HEADER_LEN;
}

pub err IpcFrameError {
    InvalidFrame,
}

pub struct SocketInfo {
    bytes: [SOCKET_INFO_LEN]u8 = [0; SOCKET_INFO_LEN],
}

pub union(enum) Item {
    /// All or part of the data of a single frame.
    data: []const u8,
    socket: SocketInfo,
}

pub struct Decoder {
    /// The header bytes received so far.
    header: [MAX_HEADER_LEN]u8 = [0; MAX_HEADER_LEN],
    header_len: usize = 0,
    remaining_data_len: usize = 0,

    static fn init(): Decoder {
        return Decoder{};
    }

    /// Consumes the next item from the front of `chunk`. `null` once `chunk` is empty.
    fn decode(*_, chunk: *[]const u8): Item?!IpcFrameError {
        while (chunk.*.len > 0) {
            if (_.remaining_data_len > 0) {
                const take = if (_.remaining_data_len < chunk.*.len) _.remaining_data_len else chunk.*.len;
                const data = chunk.*[0..take];
                chunk.* = chunk.*[take..];
                _.remaining_data_len -= take;
                return Item{ data: data };
            }
            const expected_before = _.expectedHeaderLen()?;
            const missing_len = expected_before - _.header_len;
            const take = if (missing_len < chunk.*.len) missing_len else chunk.*.len;
            const header_bytes = chunk.*[0..take];
            chunk.* = chunk.*[take..];
            @memcpy(_.header[_.header_len.._.header_len + take], header_bytes);
            _.header_len += take;

            const expected_after = _.expectedHeaderLen()?;
            if (_.header_len == expected_after) {
                let has_socket = false;
                let info = SocketInfo{};
                if (_.header_len >= FIXED_HEADER_LEN + SOCKET_INFO_LEN) {
                    @memcpy(info.bytes[0..SOCKET_INFO_LEN], _.header[FIXED_HEADER_LEN..FIXED_HEADER_LEN + SOCKET_INFO_LEN]);
                    has_socket = true;
                }
                _.remaining_data_len = usize(_.headerField(2));
                _.header_len = 0;
                if (has_socket) {
                    return Item{ socket: info };
                }
            }
        }
        return null;
    }

    fn headerField(index: usize): u32 {
        return ipcReadU32LE(_.header[0..MAX_HEADER_LEN], index * 4);
    }

    /// `FIXED_HEADER_LEN` until the fixed header is complete.
    fn expectedHeaderLen(): usize!IpcFrameError {
        if (_.header_len < FIXED_HEADER_LEN) {
            return FIXED_HEADER_LEN;
        }
        const flags = _.headerField(0);
        if ((flags & ~(HAS_DATA | HAS_SOCKET | SOCKET_IS_CONNECTED)) != 0
            || (flags & (HAS_SOCKET | SOCKET_IS_CONNECTED)) == SOCKET_IS_CONNECTED
            || ((flags & HAS_DATA) == 0 && _.headerField(2) != 0)
            || _.headerField(3) != 0)
        {
            return error.InvalidFrame;
        }
        if ((flags & HAS_SOCKET) != 0) {
            return MAX_HEADER_LEN;
        }
        return FIXED_HEADER_LEN;
    }
}
