// Source: bun-v1.5.0 src/aot/emit/output.rs | Eco: standalone

import builtin from "builtin";

pub struct OutputSlice {
    bytes: []u8,

    static fn init(bytes: []u8): OutputSlice {
        return OutputSlice{ bytes: bytes };
    }

    fn take(*_, count: usize): OutputSlice {
        const taken = _.bytes[0..count];
        _.bytes = _.bytes[count..];
        return OutputSlice{ bytes: taken };
    }

    fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    fn putWords(*_, words: []const u32) {
        if (comptime builtin.cpu.arch.endian() == .little) {
            _.putBytes(std.mem.sliceAsBytes(words));
        } else {
            let buf: [4]u8 = undefined;
            for (word of words) {
                std.mem.writeInt(u32, &buf, word, .little);
                _.putBytes(&buf);
            }
        }
    }

    fn putBytes(*_, src: []const u8) {
        const dst = _.take(src.len);
        @memcpy(dst.bytes, src);
    }

    fn fillWithZeros(*_) {
        @memset(_.bytes, 0);
        _.bytes = _.bytes[_.bytes.len..];
    }
}
