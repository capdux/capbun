// Source: bun-v1.5.0 src/bun_core/string/immutable/icu_idna.rs
//! UTS #46 with ICU, which the URL parser of JavaScriptCore uses. `idna` is built on it.
import std from "std";

@opaque pub struct UIDNA {}
@opaque pub struct UNormalizer2 {}

type OptUIDNA = (*const UIDNA!)?;
type OptUNormalizer2 = (*const UNormalizer2!)?;

@c {
    fn Bun__UIDNA__open(options: u32): OptUIDNA;
    fn Bun__UIDNA__convert(
        idna: *const UIDNA!,
        to_ascii: bool,
        name: [*]const u16!,
        length: i32,
        out: [*]u16!,
        capacity: i32,
        errors: *u32!,
        status: *i32!,
    ): i32;
    fn Bun__UNormalizer2__uts46(): OptUNormalizer2;
    fn Bun__UNormalizer2__isNormalized(
        normalizer: *const UNormalizer2!,
        text: [*]const u16!,
        length: i32,
    ): i8;
}

const CHECK_BIDI: u32 = 4;
const CHECK_CONTEXTJ: u32 = 8;
const NONTRANSITIONAL_TO_ASCII: u32 = 0x10;
const NONTRANSITIONAL_TO_UNICODE: u32 = 0x20;

const U_MEMORY_ALLOCATION_ERROR: i32 = 7;
const U_BUFFER_OVERFLOW_ERROR: i32 = 15;

let to_ascii_handle = std.atomic.Value(OptUIDNA).init(null);
let to_unicode_handle = std.atomic.Value(OptUIDNA).init(null);
let normalizer_handle = std.atomic.Value(OptUNormalizer2).init(null);
let normalizer_inited = std.atomic.Value(bool).init(false);

fn getOrOpen(slot: *std.atomic.Value(OptUIDNA), options: u32): *const UIDNA! {
    if (existing := slot.load(.acquire)) {
        return existing;
    }
    const opened = unsafe { Bun__UIDNA__open(options) } ?? @panic("ICU has the data of UTS #46");
    slot.store(opened, .release);
    return opened;
}

fn getNormalizer(): OptUNormalizer2 {
    if (normalizer_inited.load(.acquire)) {
        return normalizer_handle.load(.acquire);
    }
    const norm = unsafe { Bun__UNormalizer2__uts46() };
    normalizer_handle.store(norm, .release);
    normalizer_inited.store(true, .release);
    return norm;
}

pub enum Form {
    ascii,
    unicode,
}

pub struct WrittenOutcome {
    length: usize,
    errors: u32,
}

pub union(enum) Outcome {
    /// `errors` are `UIDNA_ERROR_*` bits.
    written: WrittenOutcome,
    needs_room_for: usize,
    out_of_memory: void,
    failed: void,
}

/// `uidna_nameToASCII` or `uidna_nameToUnicode`
pub fn convertName(form: Form, name: []const u16, out: []u16): Outcome {
    const max_i32: usize = @as(usize, std.math.maxInt(i32));
    if (name.len > max_i32 || out.len > max_i32) {
        return Outcome.out_of_memory;
    }
    const length: i32 = @intCast(name.len);
    const capacity: i32 = @intCast(out.len);
    const idna = switch (form) {
        .ascii => getOrOpen(&to_ascii_handle, CHECK_BIDI | CHECK_CONTEXTJ | NONTRANSITIONAL_TO_ASCII),
        .unicode => getOrOpen(&to_unicode_handle, NONTRANSITIONAL_TO_UNICODE),
    };
    let errors: u32 = 0;
    let status: i32 = 0;
    // Safety: `name` is only read, `out` is written up to its length, and callee keeps neither pointer.
    const written_raw = unsafe {
        Bun__UIDNA__convert(idna, form == .ascii, name.ptr, length, out.ptr, capacity, &errors, &status)
    };
    const written_len: usize = if (written_raw > 0) @intCast(written_raw) else 0;
    if (status <= 0) {
        return Outcome{ written: WrittenOutcome{ length: written_len, errors: errors } };
    }
    if (status == U_BUFFER_OVERFLOW_ERROR) {
        return Outcome{ needs_room_for: written_len };
    }
    if (status == U_MEMORY_ALLOCATION_ERROR) {
        return Outcome.out_of_memory;
    }
    return Outcome.failed;
}

/// Whether the mapping of UTS #46 leaves `text` as it is. `null` if ICU cannot tell.
pub fn isMappedForIdna(text: []const u16): bool? {
    const normalizer = getNormalizer() ?? return null;
    if (text.len > @as(usize, std.math.maxInt(i32))) return null;
    const length: i32 = @intCast(text.len);
    // Safety: `text` is read and not kept.
    const result = unsafe { Bun__UNormalizer2__isNormalized(normalizer, text.ptr, length) };
    if (result < 0) return null;
    return result > 0;
}
