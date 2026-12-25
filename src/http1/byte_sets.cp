// Source: bun-v1.5.0 src/http1/byte_sets.rs | Eco: standalone

pub struct ByteRange { lo: u8, hi: u8 }

/// 256-bit byte membership lookup table for RFC 9110 / RFC 9112 / RFC 3986 character classes.
pub struct ByteSet {
    bits: [4]u64,

    static fn fromRanges(comptime ranges: []const ByteRange): ByteSet {
        comptime {
            @setEvalBranchQuota(20000);
            let bits: [4]u64 = [ 0, 0, 0, 0 ];
            for (r of ranges) {
                let b: u16 = r.lo;
                while (b <= r.hi) : (b += 1) {
                    const byte: u8 = @intCast(b);
                    bits[byte >> 6] |= (@as(u64, 1) << @as(u6, @truncate(byte)));
                }
            }
            return ByteSet{ bits: bits };
        }
    }

    @inline fn contains(byte: u8): bool { return (_.bits[byte >> 6] & (@as(u64, 1) << @as(u6, @truncate(byte)))) != 0; }
    @inline fn containsAll(bytes: []const u8): bool {
        for (b of bytes) { if (!_.contains(b)) return false; }
        return true;
    }
    @inline fn prefixLen(bytes: []const u8): usize {
        let i: usize = 0;
        while (i < bytes.len && _.contains(bytes[i])) : (i += 1) {}
        return i;
    }
}

/// RFC 9110 §5.6.2 `tchar`, header content, and Fetch relaxed content.
pub const TOKEN: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '!', hi: '!' }, ByteRange{ lo: '#', hi: '\'' }, ByteRange{ lo: '*', hi: '+' }, ByteRange{ lo: '-', hi: '.' }, ByteRange{ lo: '0', hi: '9' }, ByteRange{ lo: 'A', hi: 'Z' }, ByteRange{ lo: '^', hi: 'z' }, ByteRange{ lo: '|', hi: '|' }, ByteRange{ lo: '~', hi: '~' } ]);
pub const CONTENT: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '\t', hi: '\t' }, ByteRange{ lo: ' ', hi: '~' }, ByteRange{ lo: 0x80, hi: 0xff } ]);
pub const RELAXED_CONTENT: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: 1, hi: 9 }, ByteRange{ lo: 11, hi: 12 }, ByteRange{ lo: 14, hi: 0xff } ]);
/// RFC 9110 §5.6.4 `qdtext`, RFC 5234 `VCHAR`, RFC 3986 §3.2 `authority` (except `@`).
pub const QUOTED_TEXT: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '\t', hi: '\t' }, ByteRange{ lo: ' ', hi: '!' }, ByteRange{ lo: '#', hi: '[' }, ByteRange{ lo: ']', hi: '~' }, ByteRange{ lo: 0x80, hi: 0xff } ]);
pub const VISIBLE: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '!', hi: '~' } ]);
pub const AUTHORITY: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '!', hi: '!' }, ByteRange{ lo: '$', hi: '.' }, ByteRange{ lo: '0', hi: ';' }, ByteRange{ lo: '=', hi: '=' }, ByteRange{ lo: 'A', hi: '[' }, ByteRange{ lo: ']', hi: ']' }, ByteRange{ lo: '_', hi: '_' }, ByteRange{ lo: 'a', hi: 'z' }, ByteRange{ lo: '~', hi: '~' } ]);
/// `CONTENT` without comma, line (non-CR/LF), `CONTENT` + DEL, and delimiter-exclusion sets.
pub const LIST_ELEMENT: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '\t', hi: '\t' }, ByteRange{ lo: ' ', hi: '+' }, ByteRange{ lo: '-', hi: '~' }, ByteRange{ lo: 0x80, hi: 0xff } ]);
pub const LINE: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: 0, hi: 9 }, ByteRange{ lo: 11, hi: 12 }, ByteRange{ lo: 14, hi: 0xff } ]);
pub const CONTENT_OR_DELETE: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '\t', hi: '\t' }, ByteRange{ lo: ' ', hi: 0xff } ]);
pub const ABOVE_SPACE: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '!', hi: 0xff } ]);
pub const NOT_COMMA: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: 0, hi: '+' }, ByteRange{ lo: '-', hi: 0xff } ]);
pub const NOT_QUESTION_MARK: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: 0, hi: '>' }, ByteRange{ lo: '@', hi: 0xff } ]);
pub const NOT_SLASH: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: 0, hi: '.' }, ByteRange{ lo: '0', hi: 0xff } ]);
pub const METHOD: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '-', hi: '-' }, ByteRange{ lo: 'A', hi: 'Z' }, ByteRange{ lo: 'a', hi: 'z' } ]);
pub const UPPERCASE_METHOD: ByteSet = ByteSet.fromRanges(&[ ByteRange{ lo: '-', hi: '-' }, ByteRange{ lo: 'A', hi: 'Z' } ]);
