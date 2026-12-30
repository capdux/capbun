// Source: bun-v1.5.0 src/runtime/image/codec_png.rs | Eco: bun-only
//! libspng decode/encode for `Bun.Image`. Indexed-PNG encode quantises via
//! `quantize.zig`. Dispatch lives in codecs.zig; this file is the codec body.

@opaque struct spng_ctx {}
extern fn spng_ctx_new(flags: c_int): (*spng_ctx)? ;
extern fn spng_ctx_free(ctx: *spng_ctx) ;
extern fn spng_set_png_buffer(ctx: *spng_ctx, buf: [*]const u8, len: usize): c_int ;
extern fn spng_decoded_image_size(ctx: *spng_ctx, fmt: c_int, out: *usize): c_int ;
extern fn spng_decode_image(ctx: *spng_ctx, out: [*]u8, len: usize, fmt: c_int, flags: c_int): c_int ;
extern fn spng_get_ihdr(ctx: *spng_ctx, ihdr: *Ihdr): c_int ;
extern fn spng_set_ihdr(ctx: *spng_ctx, ihdr: *const Ihdr): c_int ;
extern fn spng_set_plte(ctx: *spng_ctx, plte: *const Plte): c_int ;
extern fn spng_set_trns(ctx: *spng_ctx, trns: *const Trns): c_int ;
extern fn spng_encode_image(ctx: *spng_ctx, img: [*]const u8, len: usize, fmt: c_int, flags: c_int): c_int ;
extern fn spng_get_png_buffer(ctx: *spng_ctx, len: *usize, e: *c_int): ([*]u8)? ;
extern fn spng_set_option(ctx: *spng_ctx, opt: c_int, value: c_int): c_int ;
extern fn spng_set_crc_action(ctx: *spng_ctx, critical: c_int, ancillary: c_int): c_int ;
extern fn spng_set_chunk_limits(ctx: *spng_ctx, chunk_size: usize, cache_size: usize): c_int ;
/// iCCP chunk read/write — PNG carries an optional ICC profile alongside
/// the pixels for every colour type (including indexed). `spng_get_iccp`
/// returns non-zero when the source has no iCCP (or the chunk was
/// malformed); we treat all non-zero returns the same way — drop the
/// profile — because the pixels are still valid and a PNG without iCCP
/// is still a valid PNG. The `profile` pointer it hands back is owned by
/// the context and freed with `spng_ctx_free`; dupe out before then.
extern fn spng_get_iccp(ctx: *spng_ctx, iccp: *Iccp): c_int ;
extern fn spng_set_iccp(ctx: *spng_ctx, iccp: *const Iccp): c_int ;

@c struct Iccp {
    /// PNG's Latin-1 iCCP keyword (1-79 chars + NUL). libspng requires it
    /// non-empty on encode; the PNG spec marks it purely informational
    /// (the profile bytes are what describe the colour space), so on
    /// encode we always write the literal `"ICC Profile"`. The source
    /// keyword is not threaded through `Decoded`.
    profile_name: [80]u8,
    profile_len: usize,
    profile: ([*]u8)?,
}

@c struct Ihdr {
    width: u32,
    height: u32,
    bit_depth: u8,
    color_type: u8,
    compression_method: u8 = 0,
    filter_method: u8 = 0,
    interlace_method: u8 = 0,
}

const SPNG_CTX_IGNORE_ADLER32 = 1;
const SPNG_CTX_ENCODER = 2;
const SPNG_CRC_USE = 2;
const SPNG_FMT_RGBA8 = 1;
const SPNG_FMT_PNG = 256;
const SPNG_DECODE_TRNS = 1; // apply tRNS chunk so paletted/grey get real alpha
const SPNG_ENCODE_FINALIZE = 2;
// spng_option enum
const SPNG_IMG_COMPRESSION_LEVEL = 2;
const SPNG_IMG_WINDOW_BITS = 3;
const SPNG_ENCODE_TO_BUFFER = 12;
const SPNG_COLOR_TYPE_INDEXED = 3;
const SPNG_COLOR_TYPE_TRUECOLOR_ALPHA = 6;
const SPNG_ECHUNK_LIMITS: c_int = 77;
/// Cap ancillary chunk inflation (e.g. iCCP / zTXt) so a hostile compressed
/// profile cannot inflate hundreds of MiB into RAM. IDAT is unaffected by
/// `spng_set_chunk_limits`.
const ANCILLARY_CHUNK_LIMIT: usize = 8 << 20;

@c struct Plte {
    n_entries: u32,
    entries: [256][4]u8, // r,g,b,alpha(reserved)
}
@c struct Trns {
    gray: u16 = 0,
    red: u16 = 0,
    green: u16 = 0,
    blue: u16 = 0,
    n_type3_entries: u32,
    type3_alpha: [256]u8,
}

struct SpngCtxGuard {
    ctx: *spng_ctx,
    ~init() {
        spng_ctx_free(_.ctx);
    }
}

struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

/// Copy a PNG byte stream with any `iCCP` chunks removed. Used only on the
/// fallback path when libspng hits `SPNG_ECHUNK_LIMITS` on an oversized
/// colour profile so the image pixels still decode cleanly without the profile.
fn stripIccpChunks(bytes: []const u8): ([]u8)?! {
    if (bytes.len < 8) return null;
    let out = std.array_list.Managed(u8).initCapacity(bun.default_allocator, bytes.len)?;
    errdefer out.deinit();
    out.appendSliceAssumeCapacity(bytes[0..8]);
    let pos: usize = 8;
    let stripped = false;
    while (pos + 12 <= bytes.len) {
        const chunk_len: usize = @as(usize, std.mem.readInt(u32, bytes[pos..][0..4], .big));
        const total = std.math.add(usize, chunk_len, 12) catch return null;
        if (pos + total > bytes.len) {
            out.appendSliceAssumeCapacity(bytes[pos..]);
            pos = bytes.len;
            break;
        }
        const chunk_type = bytes[pos + 4 .. pos + 8];
        if (std.mem.eql(u8, chunk_type, "iCCP")) {
            stripped = true;
        } else {
            out.appendSliceAssumeCapacity(bytes[pos .. pos + total]);
        }
        pos += total;
    }
    if (pos < bytes.len) {
        out.appendSliceAssumeCapacity(bytes[pos..]);
    }
    if (!stripped) {
        out.deinit();
        return null;
    }
    return out.toOwnedSlice()?;
}

fn decodeInner(bytes: []const u8, max_pixels: u64, allow_strip_iccp: bool): codecs.Error!codecs.Decoded {
    const ctx_opt = spng_ctx_new(SPNG_CTX_IGNORE_ADLER32);
    if (ctx_opt == null) return error.OutOfMemory;
    const ctx = ctx_opt.?;
    const ctx_guard = SpngCtxGuard{ ctx: ctx };
    * = spng_set_crc_action(ctx, SPNG_CRC_USE, SPNG_CRC_USE);
    * = spng_set_option(ctx, SPNG_IMG_WINDOW_BITS, 0);
    if (spng_set_png_buffer(ctx, bytes.ptr, bytes.len) != 0) return error.DecodeFailed;
    // Pre-check IHDR row-bytes overflow before spng_get_ihdr() fails with SPNG_EOVERFLOW -> DecodeFailed.
    if (bytes.len >= 29 && std.mem.eql(u8, bytes[0..8], "\x89PNG\r\n\x1a\n") && std.mem.eql(u8, bytes[12..16], "IHDR")) {
        const w = std.mem.readInt(u32, bytes[16..20], .big);
        const h = std.mem.readInt(u32, bytes[20..24], .big);
        const bd = bytes[24];
        const ct = bytes[25];
        if (w >= 1 && h >= 1 && w <= std.math.maxInt(i32) && h <= std.math.maxInt(i32)) {
            const pre_channels: u64 = switch (ct) {
                0, 3 => 1,
                2 => 3,
                4 => 2,
                6 => 4,
                else => 0,
            };
            if (pre_channels > 0 && (bd == 1 || bd == 2 || bd == 4 || bd == 8 || bd == 16)) {
                const pre_row_bytes: u64 = (@as(u64, w) * pre_channels * @as(u64, bd) + 7) / 8;
                if (@max(pre_row_bytes, @as(u64, w) * 4) >= std.math.maxInt(u32)) return error.TooManyPixels;
            }
        }
    }
    let ihdr: Ihdr = undefined;
    if (spng_get_ihdr(ctx, &ihdr) != 0) return error.DecodeFailed;
    codecs.guard(ihdr.width, ihdr.height, max_pixels)?;
    const channels: u64 = switch (ihdr.color_type) {
        0, 3 => 1,
        2 => 3,
        4 => 2,
        6 => 4,
        else => return error.DecodeFailed,
    };
    const row_bytes: u64 = (@as(u64, ihdr.width) * channels * @as(u64, ihdr.bit_depth) + 7) / 8;
    if (@max(row_bytes, @as(u64, ihdr.width) * 4) >= std.math.maxInt(u32)) return error.TooManyPixels;
    * = spng_set_chunk_limits(ctx, ANCILLARY_CHUNK_LIMIT, ANCILLARY_CHUNK_LIMIT);
    let iccp: Iccp = std.mem.zeroes(Iccp);
    const iccp_rc = spng_get_iccp(ctx, &iccp);
    if (allow_strip_iccp && iccp_rc == SPNG_ECHUNK_LIMITS) {
        if (stripped := stripIccpChunks(bytes)?) {
            defer unsafe { bun.default_allocator.free(stripped); }
            return decodeInner(stripped, max_pixels, false);
        }
    }
    const icc: ([]u8)? = icc_blk: {
        if (iccp_rc == 0 && iccp.profile_len > 0 && iccp.profile != null) {
            let icc_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, iccp.profile_len)?;
            errdefer icc_list.deinit();
            icc_list.appendSliceAssumeCapacity(unsafe { iccp.profile.?[0..iccp.profile_len] });
            break :icc_blk icc_list.toOwnedSlice()?;
        }
        break :icc_blk null;
    };
    errdefer {
        if (icc_slice := icc) {
            unsafe { bun.default_allocator.free(icc_slice); }
        }
    }
    let size: usize = 0;
    const size_rc = spng_decoded_image_size(ctx, SPNG_FMT_RGBA8, &size);
    if (size_rc != 0) {
        if (allow_strip_iccp && size_rc == SPNG_ECHUNK_LIMITS) {
            if (stripped := stripIccpChunks(bytes)?) {
                defer unsafe { bun.default_allocator.free(stripped); }
                if (icc_slice := icc) unsafe { bun.default_allocator.free(icc_slice); }
                return decodeInner(stripped, max_pixels, false);
            }
        }
        return error.DecodeFailed;
    }
    let out_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, size)?;
    errdefer out_list.deinit();
    out_list.expandToCapacity();
    const out = out_list.items;
    const decode_rc = spng_decode_image(ctx, out.ptr, out.len, SPNG_FMT_RGBA8, SPNG_DECODE_TRNS);
    if (decode_rc != 0) {
        if (allow_strip_iccp && decode_rc == SPNG_ECHUNK_LIMITS) {
            out_list.deinit();
            out_list = std.array_list.Managed(u8).init(bun.default_allocator);
            if (stripped := stripIccpChunks(bytes)?) {
                defer unsafe { bun.default_allocator.free(stripped); }
                if (icc_slice := icc) unsafe { bun.default_allocator.free(icc_slice); }
                return decodeInner(stripped, max_pixels, false);
            }
        }
        return error.DecodeFailed;
    }

    return { rgba: out_list.toOwnedSlice()?, width: ihdr.width, height: ihdr.height, icc_profile: icc };
}

pub fn decode(bytes: []const u8, max_pixels: u64): codecs.Error!codecs.Decoded {
    return decodeInner(bytes, max_pixels, true);
}

/// Attach `icc_profile` to the encoder as an iCCP chunk. libspng requires
/// `profile_name` non-empty (1-79 Latin-1 chars + NUL) and will deflate the
/// profile payload into the chunk itself. The PNG spec marks the keyword as
/// purely informational, so we write the literal `"ICC Profile"` always —
/// the colour-meaning payload is `p`. A malformed-profile return from
/// libspng drops the profile rather than failing the encode; a PNG without
/// an iCCP is still valid (implicitly sRGB). Called from both truecolour
/// `encode()` and indexed `encodeIndexed()` — the PNG spec applies iCCP to
/// every colour type (indexed-colour palettes live in the source space
/// too, so dropping the profile there would silently reinterpret them as
/// sRGB, same bug #30197 was filed for).
fn embedIccp(ctx: *spng_ctx, icc_profile: ([]const u8)?) {
    const p = icc_profile ?? return;
    if (p.len == 0) return;
    let iccp: Iccp = {
        profile_name: @splat(0),
        profile_len: p.len,
        // `profile` is `char*` in libspng; the library reads-only during
        // encode when `user.iccp = 1` (set by spng_set_iccp). Const-cast
        // to fit the extern-struct field type without duping.
        profile: unsafe { @constCast(p.ptr) },
    };
    const name = "ICC Profile";
    @memcpy(iccp.profile_name[0..name.len], name);
    * = spng_set_iccp(ctx, &iccp);
}

pub fn encode(rgba: []const u8, w: u32, h: u32, level: i8, icc_profile: ([]const u8)?): codecs.Error!codecs.Encoded {
    const ctx_opt = spng_ctx_new(SPNG_CTX_ENCODER);
    if (ctx_opt == null) return error.OutOfMemory;
    const ctx = ctx_opt.?;
    const ctx_guard = SpngCtxGuard{ ctx: ctx };
    * = spng_set_option(ctx, SPNG_ENCODE_TO_BUFFER, 1);
    if (level >= 0) * = spng_set_option(ctx, SPNG_IMG_COMPRESSION_LEVEL, @min(level, 9));
    let ihdr: Ihdr = {
        width: w,
        height: h,
        bit_depth: 8,
        color_type: SPNG_COLOR_TYPE_TRUECOLOR_ALPHA,
    };
    if (spng_set_ihdr(ctx, &ihdr) != 0) return error.EncodeFailed;
    embedIccp(ctx, icc_profile);
    if (spng_encode_image(ctx, rgba.ptr, rgba.len, SPNG_FMT_PNG, SPNG_ENCODE_FINALIZE) != 0)
        return error.EncodeFailed;
    let len: usize = 0;
    let e: c_int = 0;
    const buf_opt = spng_get_png_buffer(ctx, &len, &e);
    if (buf_opt == null) return error.EncodeFailed;
    const buf = buf_opt.?;
    // spng_get_png_buffer transfers ownership (libc malloc); hand to JS
    // with libc `free` as the finalizer instead of duping.
    return { bytes: unsafe { buf[0..len] }, free: codecs.Encoded.wrap(std.c.free) };
}

/// Quantize RGBA to ≤ `colors` and emit an indexed (colour-type 3) PNG
/// with PLTE + tRNS. The quantizer is a small median-cut — see
/// quantize.zig. `icc_profile` carries the source colour space; median
/// cut operates on the raw RGB numbers without converting colour spaces,
/// so the palette entries are still in that space and need the profile
/// to be interpreted correctly — same contract as truecolour encode.
pub fn encodeIndexed(rgba: []const u8, w: u32, h: u32, level: i8, colors: u16, dither: bool, icc_profile: ([]const u8)?): codecs.Error!codecs.Encoded {
    let q = quantize.quantize(rgba, w, h, { max_colors: colors, dither: dither })?;
    let q_guard = DeinitGuard<@TypeOf(q)>{ val: q };

    const ctx_opt = spng_ctx_new(SPNG_CTX_ENCODER);
    if (ctx_opt == null) return error.OutOfMemory;
    const ctx = ctx_opt.?;
    const ctx_guard = SpngCtxGuard{ ctx: ctx };
    * = spng_set_option(ctx, SPNG_ENCODE_TO_BUFFER, 1);
    if (level >= 0) * = spng_set_option(ctx, SPNG_IMG_COMPRESSION_LEVEL, @min(level, 9));

    let ihdr: Ihdr = {
        width: w,
        height: h,
        bit_depth: 8,
        color_type: SPNG_COLOR_TYPE_INDEXED,
    };
    if (spng_set_ihdr(ctx, &ihdr) != 0) return error.EncodeFailed;
    embedIccp(ctx, icc_profile);

    let plte: Plte = { n_entries: q_guard.val.colors, entries: undefined };
    let trns: Trns = { n_type3_entries: q_guard.val.colors, type3_alpha: undefined };
    const alpha255: u8 = 255;
    for (i of 0..q_guard.val.colors) {
        plte.entries[i] = [ q_guard.val.palette[i * 4], q_guard.val.palette[i * 4 + 1], q_guard.val.palette[i * 4 + 2], alpha255 ];
        trns.type3_alpha[i] = q_guard.val.palette[i * 4 + 3];
    }
    if (spng_set_plte(ctx, &plte) != 0) return error.EncodeFailed;
    if (q_guard.val.has_alpha && spng_set_trns(ctx, &trns) != 0) return error.EncodeFailed;

    if (spng_encode_image(ctx, q_guard.val.indices.ptr, q_guard.val.indices.len, SPNG_FMT_PNG, SPNG_ENCODE_FINALIZE) != 0)
        return error.EncodeFailed;

    let len: usize = 0;
    let e: c_int = 0;
    const buf_opt = spng_get_png_buffer(ctx, &len, &e);
    if (buf_opt == null) return error.EncodeFailed;
    const buf = buf_opt.?;
    return { bytes: unsafe { buf[0..len] }, free: codecs.Encoded.wrap(std.c.free) };
}

import bun from "bun";
import codecs from "./codecs.zig";
import quantize from "./quantize.zig";
