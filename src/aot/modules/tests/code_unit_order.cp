// Source: bun-v1.5.0 src/aot/modules/tests/code_unit_order.rs | Eco: standalone

pub const Ordering = enum(u8) {
    less,
    equal,
    greater,

    fn reverse(): Ordering {
        return switch (_) {
            .less => .greater,
            .equal => .equal,
            .greater => .less,
        };
    }
};

const GRINNING_FACE: []const u8 = "\xF0\x9F\x98\x80";
const LEAD_SURROGATE_OF_GRINNING_FACE: []const u8 = "\xED\xA0\xBD";
const FIRST_TRAIL_SURROGATE: []const u8 = "\xED\xB0\x80";

pub struct CodeUnitIter {
    bytes: []const u8,
    pos: usize,
    pending_trail: u16?,

    static fn init(bytes: []const u8): CodeUnitIter {
        return CodeUnitIter{ bytes: bytes, pos: 0, pending_trail: null };
    }

    fn next(*_): u16? {
        if (trail := _.pending_trail) {
            _.pending_trail = null;
            return trail;
        }
        if (_.pos >= _.bytes.len) return null;
        const b0 = _.bytes[_.pos];
        if (b0 < 0x80) {
            _.pos += 1;
            return @as(u16, b0);
        }
        if ((b0 & 0xE0) == 0xC0 && _.pos + 1 < _.bytes.len) {
            const cp = ((@as(u32, b0 & 0x1F) << 6) | @as(u32, _.bytes[_.pos + 1] & 0x3F));
            _.pos += 2;
            return @as(u16, @intCast(cp));
        }
        if ((b0 & 0xF0) == 0xE0 && _.pos + 2 < _.bytes.len) {
            const cp = ((@as(u32, b0 & 0x0F) << 12) | (@as(u32, _.bytes[_.pos + 1] & 0x3F) << 6) | @as(u32, _.bytes[_.pos + 2] & 0x3F));
            _.pos += 3;
            return @as(u16, @intCast(cp));
        }
        if ((b0 & 0xF8) == 0xF0 && _.pos + 3 < _.bytes.len) {
            const cp = ((@as(u32, b0 & 0x07) << 18) | (@as(u32, _.bytes[_.pos + 1] & 0x3F) << 12) | (@as(u32, _.bytes[_.pos + 2] & 0x3F) << 6) | @as(u32, _.bytes[_.pos + 3] & 0x3F));
            _.pos += 4;
            const adj = cp - 0x10000;
            _.pending_trail = @as(u16, @intCast(0xDC00 + (adj & 0x3FF)));
            return @as(u16, @intCast(0xD800 + (adj >> 10)));
        }
        _.pos += 1;
        return @as(u16, b0);
    }
}

pub fn compareCodeUnits(a: []const u8, b: []const u8): Ordering {
    let ia = CodeUnitIter.init(a);
    let ib = CodeUnitIter.init(b);
    while (true) {
        const ua = ia.next();
        const ub = ib.next();
        if (va := ua) {
            if (vb := ub) {
                if (va < vb) return .less;
                if (va > vb) return .greater;
            } else {
                return .greater;
            }
        } else {
            if (ub != null) return .less;
            return .equal;
        }
    }
}

fn assertOrder(a: []const u8, b: []const u8, expected: Ordering)! {
    std.testing.expectEqual(expected, compareCodeUnits(a, b))?;
    std.testing.expectEqual(expected.reverse(), compareCodeUnits(b, a))?;
}

pub fn testAsciiAndPrefixOrders()! {
    assertOrder("a", "b", .less)?;
    assertOrder("Z", "a", .less)?;
    assertOrder("ab", "ac", .less)?;
    assertOrder("$", "_", .less)?;
    assertOrder("", "a", .less)?;
    assertOrder("a", "ab", .less)?;
    assertOrder("\xC3\xA9", "\xC3\xA9a", .less)?;
    assertOrder(GRINNING_FACE, "\xF0\x9F\x98\x80a", .less)?;
}

pub fn testEqualTextsAndSupplementaryPlane()! {
    const texts: [5][]const u8 = ["", "ab", "\xEF\xBD\x9E", GRINNING_FACE, FIRST_TRAIL_SURROGATE];
    for (text of texts) assertOrder(text, text, .equal)?;
    const bmp_high: [3][]const u8 = ["\xEE\x80\x80", "\xEF\xBD\x9E", "\xEF\xBF\xBF"];
    for (ch of bmp_high) assertOrder(ch, GRINNING_FACE, .greater)?;
    assertOrder("\xED\x9F\xBF", GRINNING_FACE, .less)?;
    assertOrder("\xF0\x90\x80\x80", "\xF0\x90\x80\x81", .less)?;
    assertOrder("\xF0\x90\x8F\xBF", "\xF0\x90\x90\x80", .less)?;
    assertOrder(GRINNING_FACE, "\xF4\x8F\xBF\xBF", .less)?;
}

pub fn testLoneSurrogatesOrderAsCodeUnits()! {
    assertOrder(LEAD_SURROGATE_OF_GRINNING_FACE, GRINNING_FACE, .less)?;
    assertOrder(FIRST_TRAIL_SURROGATE, GRINNING_FACE, .greater)?;
    assertOrder(LEAD_SURROGATE_OF_GRINNING_FACE, FIRST_TRAIL_SURROGATE, .less)?;
    assertOrder(FIRST_TRAIL_SURROGATE, "\xEE\x80\x80", .less)?;
    assertOrder("\xED\x9F\xBF", LEAD_SURROGATE_OF_GRINNING_FACE, .less)?;
}
