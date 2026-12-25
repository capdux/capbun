// Source: bun-v1.5.0 src/sema/check/aot/type_identity/lanes.rs | Eco: standalone
//! Two-lane 128-bit content hasher used for AOT type identity digests.

const MUL0: u64 = (@as(u64, 0x9e37_79b9) << 32) | @as(u64, 0x7f4a_7c15);
const MUL1: u64 = (@as(u64, 0xc2b2_ae3d) << 32) | @as(u64, 0x27d4_eb4f);
const INIT0: u64 = (@as(u64, 0x243f_6a88) << 32) | @as(u64, 0x85a3_08d3);
const INIT1: u64 = (@as(u64, 0x1319_8a2e) << 32) | @as(u64, 0x0370_7344);

inline fn fold(a: u64, b: u64): u64 {
    const product: u128 = @as(u128, a) * @as(u128, b);
    return @as(u64, @truncate(product)) ^ @as(u64, @truncate(product >> 64));
}

pub struct Lanes {
    lanes: [2]u64,

    static fn start(): Lanes { return Lanes{ lanes: [INIT0, INIT1] }; }

    fn add(*_, word: u64) {
        _.lanes[0] = fold(_.lanes[0] ^ word, MUL0);
        _.lanes[1] = fold(std.math.rotl(u64, _.lanes[1], 23) ^ word, MUL1);
    }

    fn write(*_, bytes: []const u8) {
        let off: usize = 0;
        while (off + 8 <= bytes.len) : (off += 8) {
            _.add(std.mem.readInt(u64, bytes[off..off + 8][0..8], .little));
        }
        let last: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (off + i < bytes.len) : (i += 1) { last[i] = bytes[off + i]; }
        _.add(std.mem.readInt(u64, &last, .little) ^ (@as(u64, bytes.len) << 56));
    }

    fn finish(): u64 { return _.lanes[0]; }
}
