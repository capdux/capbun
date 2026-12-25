// Source: bun-v1.5.0 src/runtime/node/buffer.rs | Eco: bun-only

type MemsetFn = @c fn (b: [*]u8!, p: [*]u8!, l: usize): void;

pub struct BufferVectorized {
    @callconv("c")
    static fn fill(
        str: *jsc.ZigString,
        buf_ptr: [*]u8!,
        fill_length: usize,
        encoding: jsc.Node.Encoding,
    ): bool {
        if (str.len == 0) return true;

        const buf_len = fill_length;
        let buf = unsafe { buf_ptr[0..buf_len] };

        const written = switch (encoding) {
            .utf8 => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .utf8, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .utf8, true),
            // Per Node docs, `'ascii'` on encode is equivalent to `'latin1'` (verbatim
            // byte copy, no 7-bit masking). The shared writeU8(.ascii) helper masks
            // because the ascii decode path reuses it; fold ascii -> latin1 here so
            // Buffer.fill(str, 'ascii') / Buffer.alloc(n, str, 'ascii') match Node.
            .ascii, .latin1 => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .latin1, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .latin1, true),
            .buffer => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .buffer, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .buffer, true),
            .utf16le, .ucs2 => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .utf16le, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .utf16le, true),
            .base64 => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .base64, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .base64, true),
            .base64url => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .base64url, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .base64url, true),
            .hex => if (str.is16Bit())
                Encoder.writeU16(str.utf16SliceAligned().ptr, str.utf16SliceAligned().len, buf.ptr, buf.len, .hex, true)
            else
                Encoder.writeU8(str.slice().ptr, str.slice().len, buf.ptr, buf.len, .hex, true),
        } catch return false;

        if (written == 0 && str.length() > 0) return false;

        switch (written) {
            0 => return true,
            1 => {
                @memset(buf, buf[0]);
                return true;
            },
            inline 4, 8, 16 => |n| if (comptime Environment.isMac) {
                const pattern = buf[0..n];
                buf = buf[pattern.len..];
                const fn_name = std.fmt.comptimePrint("memset_pattern{d}", [n]);
                const memset_fn: MemsetFn = @field(bun.c, fn_name);
                memset_fn(buf.ptr, pattern.ptr, buf.len);
                return true;
            } else @as(void, undefined),
            else => {},
        }

        let contents = buf[0..written];
        buf = buf[written..];

        while (buf.len >= contents.len) {
            bun.copy(u8, buf, contents);
            buf = buf[contents.len..];
            contents.len *= 2;
        }

        if (buf.len > 0) {
            bun.copy(u8, buf, contents[0..buf.len]);
        }

        return true;
    }
}

comptime {
    @export(&BufferVectorized.fill, { name: "Bun__Buffer_fill" });
}


import bun from "bun";
const Environment = bun.Environment;
const jsc = bun.jsc;
const Encoder = jsc.WebCore.encoding;
