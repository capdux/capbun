// Source: bun-v1.5.0 src/css/values/size.rs | Eco: standalone
import css from "../css_parser.zig";
const Result = css.Result;
const Printer = css.Printer;
const PrintErr = css.PrintErr;
const CSSNumberFns = css.css_values.number.CSSNumberFns;
const LengthPercentage = css.css_values.length.LengthPercentage;

/// A generic value that represents a value with two components, e.g. a border radius.
///
/// When serialized, only a single component will be written if both are equal.
pub fn Size2D(comptime T: type): type {
    return struct {
        a: T,
        b: T,

        static fn parseVal(input: *css.Parser): Result(T) {
            return switch (T) {
                f32 => return CSSNumberFns.parse(input),
                LengthPercentage => return LengthPercentage.parse(input),
                else => T.parse(input),
            };
        }

        const This = @This();

        pub static fn parse(input: *css.Parser): Result(Size2D(T)) {
            return This.parseWith(input, parseVal);
        }

        pub static fn parseWith(input: *css.Parser, comptime parse_fn: auto): Result(Size2D(T)) {
            const first = switch (parse_fn(input)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const second = input.tryParse(parse_fn, {}).unwrapOr(first);
            return { result: This{
                a: first,
                b: second,
            } };
        }

        pub fn toCss(dest: *css.Printer): css.PrintErr!void {
            valToCss(&_.a, dest)?;
            if (!valEql(&_.b, &_.a)) {
                dest.writeStr(" ")?;
                valToCss(&_.b, dest)?;
            }
        }

        pub static fn valToCss(val: *const T, dest: *css.Printer): css.PrintErr!void {
            return switch (T) {
                f32 => CSSNumberFns.toCss(val, dest),
                else => val.toCss(dest),
            };
        }

        pub fn isCompatible(browsers: bun.css.targets.Browsers): bool {
            return _.a.isCompatible(browsers) && _.b.isCompatible(browsers);
        }

        pub fn deepClone(allocator: std.mem.Allocator): @This() {
            return css.implementDeepClone(@This(), &_, allocator);
        }

        pub static inline fn valEql(lhs: *const T, rhs: *const T): bool {
            return switch (T) {
                f32 => lhs.* == rhs.*,
                else => lhs.eql(rhs),
            };
        }

        pub static inline fn eql(lhs: *const @This(), rhs: *const @This()): bool {
            return switch (T) {
                f32 => lhs.a == rhs.a && lhs.b == rhs.b,
                else => lhs.a.eql(&rhs.a) && lhs.b.eql(&rhs.b),
            };
        }
    };
}

import bun from "bun";
