// Source: bun-v1.5.0 src/hash/fx.rs | Eco: standalone
// `rustc_hash`, except that hashing bytes is an out-of-line call to reduce code bloat.

const FX_SEED: u64 = ((0xf1357aea as u64) << 32) | @as(u64, 0x2e62a9c5);
const FX_K: u64 = @as(u64, 0x517cc1b727220a95);
const FX_ROTATE: u6 = 5;

pub struct FxBuildHasher {
    static fn init(): FxBuildHasher { return FxBuildHasher{}; }

    @inline fn buildHasher(): FxHasher {
        * = _;
        return FxHasher.init();
    }
}

fn addWord(hash: u64, word: u64): u64 {
    return (std.math.rotl(u64, hash, FX_ROTATE) ^ word) *% FX_K;
}

fn writeBytesOutOfLine(hasher: FxHasher, bytes: []const u8): FxHasher {
    let h = hasher.hash;
    let i: usize = 0;
    while (i + 8 <= bytes.len) : (i += 8) {
        const w = std.mem.readInt(u64, bytes[i..][0..8], .little);
        h = addWord(h, w);
    }
    if (i + 4 <= bytes.len) {
        const w = std.mem.readInt(u32, bytes[i..][0..4], .little);
        h = addWord(h, @as(u64, w));
        i += 4;
    }
    if (i + 2 <= bytes.len) {
        const w = std.mem.readInt(u16, bytes[i..][0..2], .little);
        h = addWord(h, @as(u64, w));
        i += 2;
    }
    if (i < bytes.len) {
        h = addWord(h, @as(u64, bytes[i]));
    }
    return FxHasher{ hash: h };
}

pub struct FxHasher {
    hash: u64 = 0,

    static fn init(): FxHasher { return FxHasher{ hash: 0 }; }
    static fn withSeed(seed: u64): FxHasher { return FxHasher{ hash: seed ^ FX_SEED }; }

    @inline fn write(*_, bytes: []const u8) {
        const next = writeBytesOutOfLine(FxHasher{ hash: _.hash }, bytes);
        _.hash = next.hash;
    }

    @inline fn writeU8(*_, i: u8) { _.hash = addWord(_.hash, @as(u64, i)); }
    @inline fn writeU16(*_, i: u16) { _.hash = addWord(_.hash, @as(u64, i)); }
    @inline fn writeU32(*_, i: u32) { _.hash = addWord(_.hash, @as(u64, i)); }
    @inline fn writeU64(*_, i: u64) { _.hash = addWord(_.hash, i); }

    @inline fn writeU128(*_, i: u128) {
        _.hash = addWord(_.hash, @as(u64, @truncate(i)));
        _.hash = addWord(_.hash, @as(u64, @truncate(i >> 64)));
    }

    @inline fn writeUsize(*_, i: usize) { _.hash = addWord(_.hash, @as(u64, i)); }
    @inline fn finish(): u64 { return _.hash; }
}

pub fn fxHashBytes(bytes: []const u8): u64 {
    let h = FxHasher.init();
    h.write(bytes);
    return h.finish();
}
