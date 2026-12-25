// Source: bun-v1.5.0 src/bun_core/string/immutable/icu_properties.rs
//! Unicode properties from ICU, so of the version of Unicode that JavaScriptCore has.
import std from "std";

@c {
    fn Bun__isIDStart(code_point: u32): bool;
    fn Bun__isIDContinue(code_point: u32): bool;
    fn Bun__isMark(code_point: u32): bool;
    fn Bun__isRightToLeftOrArabicNumber(code_point: u32): bool;
}

/// `ID_Start`
@inline pub fn isIdStart(code_point: u32): bool {
    if (code_point < 128) {
        return std.ascii.isAlphabetic(@as(u8, @intCast(code_point)));
    }
    return unsafe { Bun__isIDStart(code_point) };
}

/// `General_Category=Mark`
pub fn isMark(code_point: u32): bool {
    return unsafe { Bun__isMark(code_point) };
}

/// `Bidi_Class` is `R`, `AL` or `AN`.
pub fn isRightToLeftOrArabicNumber(code_point: u32): bool {
    return unsafe { Bun__isRightToLeftOrArabicNumber(code_point) };
}

/// `ID_Continue`
@inline pub fn isIdContinue(code_point: u32): bool {
    if (code_point < 128) {
        const byte: u8 = @intCast(code_point);
        return std.ascii.isAlphanumeric(byte) || byte == '_';
    }
    return unsafe { Bun__isIDContinue(code_point) };
}
