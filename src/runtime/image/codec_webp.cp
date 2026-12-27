// Source: bun-v1.5.0 src/runtime/image/codec_webp.rs | Eco: bun-only
//! libwebp decode/encode for `Bun.Image`.
//! Dispatch lives in codecs.zig; this file is the codec body.

pub extern fn WebPGetInfo(data: [*]const u8, len: usize, w: *c_int, h: *c_int): c_int ;
type OptU8MultiPtr = ([*]u8)?;
extern fn WebPDecodeRGBA(data: [*]const u8, len: usize, w: *c_int, h: *c_int): OptU8MultiPtr ;
extern fn WebPEncodeRGBA(rgba: [*]const u8, w: c_int, h: c_int, stride: c_int, q: f32, out: *OptU8MultiPtr): usize ;
extern fn WebPEncodeLosslessRGBA(rgba: [*]const u8, w: c_int, h: c_int, stride: c_int, out: *OptU8MultiPtr): usize ;
pub extern fn WebPFree(ptr: *!?) ;

// ─── libwebpmux / libwebpdemux ──────────────────────────────────────────────
// WebP carries colour profiles (and EXIF/XMP) in a VP8X RIFF container that
// wraps the VP8/VP8L bitstream. `WebPEncodeRGBA` only emits the bare
// bitstream chunk, and `WebPDecodeRGBA` only reads it — neither touches
// the surrounding chunks. To pull an ICCP chunk out of an input (decode)
// or to attach one to an output (encode) we go through the separate
// demux/mux APIs, which operate on the whole RIFF file. Both are
// statically linked from the same libwebp checkout.
//
// ABI version constant below is pinned to the libwebp commit in
// `scripts/build/deps/libwebp.ts` (v1.6.0). If that commit is bumped, check
// `src/webp/mux.h` for `WEBP_MUX_ABI_VERSION` — the *Internal entry point
// rejects a caller with a different major byte.
const WEBP_MUX_ABI_VERSION: c_int = 0x0109;
/// `WebPFeatureFlags.ICCP_FLAG` — set when an ICCP chunk is present in the
/// VP8X container.
const ICCP_FLAG: u8 = 0x20;
/// `WebPMuxError.WEBP_MUX_OK` — the only non-error return from mux calls.
const WEBP_MUX_OK: c_int = 1;

/// `struct WebPData` — borrowed-bytes view used by mux.
/// Memory is `WebPMalloc`-owned when libwebp writes to it (e.g.
/// `WebPMuxAssemble` output) and caller-owned when libwebp reads it.
@c struct WebPData {
    bytes: ([*]const u8)? = null,
    size: usize = 0,
}

@opaque struct WebPMux {}

// `WebPMuxNew()` is `static inline` in the header and just forwards to this
// version-checked entry point with the ABI constant.
extern fn WebPNewInternal(version: c_int): (*WebPMux)? ;
extern fn WebPMuxDelete(mux: (*WebPMux)?) ;
extern fn WebPMuxSetImage(mux: *WebPMux, bitstream: *const WebPData, copy_data: c_int): c_int ;
extern fn WebPMuxSetChunk(mux: *WebPMux, fourcc: [*]const u8, chunk_data: *const WebPData, copy_data: c_int): c_int ;
extern fn WebPMuxAssemble(mux: *WebPMux, assembled_data: *WebPData): c_int ;

struct WebPFreeGuard { ptr: *!? = null, ~init() { if (p := _.ptr) WebPFree(p); } }
struct WebPMuxGuard { ptr: (*WebPMux)? = null, ~init() { if (p := _.ptr) WebPMuxDelete(p); } }

fn readU32LE(b: []const u8): u32 {
    return @as(u32, b[0]) | (@as(u32, b[1]) << 8) | (@as(u32, b[2]) << 16) | (@as(u32, b[3]) << 24);
}

fn tagEq(b: []const u8, tag: *const [4]u8): bool {
    return b[0] == tag[0] && b[1] == tag[1] && b[2] == tag[2] && b[3] == tag[3];
}

/// Validates RIFF container bounds for chunks up to the image chunk.
/// Allows a lone VP8X chunk whose header fits inside the RIFF chunk.
pub fn validateRiffChunks(bytes: []const u8): bool {
    if (bytes.len < 12) return true;
    if (!tagEq(bytes[0..4], "RIFF") || !tagEq(bytes[8..12], "WEBP")) return false;
    const riff_end: u64 = 8 + @as(u64, readU32LE(bytes[4..8]));
    let pos: u64 = 12;
    let saw_vp8x = false;
    while (pos + 8 <= @as(u64, bytes.len)) {
        const upos: usize = @intCast(pos);
        const is_vp8x = pos == 12 && tagEq(bytes[upos .. upos + 4], "VP8X");
        const chunk_len: u64 = @as(u64, readU32LE(bytes[upos + 4 .. upos + 8]));
        const next_pos: u64 = pos + 8 + chunk_len + (chunk_len & 1);
        if (is_vp8x && chunk_len == 10) {
            if (pos + 8 > riff_end) return false;
            saw_vp8x = true;
            pos = next_pos;
            continue;
        }
        const is_image = tagEq(bytes[upos .. upos + 4], "VP8 ") || tagEq(bytes[upos .. upos + 4], "VP8L");
        if (pos == 12 && !is_vp8x && !is_image) return true;
        if (next_pos > riff_end) return false;
        if (is_image) return true;
        if (!saw_vp8x) return false;
        pos = next_pos;
    }
    return true;
}

fn extractIccProfile(bytes: []const u8): codecs.Error!([]u8)? {
    if (bytes.len < 30 || !tagEq(bytes[0..4], "RIFF") || !tagEq(bytes[8..12], "WEBP")) return null;
    if (!tagEq(bytes[12..16], "VP8X") || readU32LE(bytes[16..20]) != 10) return null;
    if ((bytes[20] & ICCP_FLAG) == 0) return null;
    const riff_end: u64 = @min(@as(u64, bytes.len), 8 + @as(u64, readU32LE(bytes[4..8])));
    let pos: u64 = 30;
    while (pos + 8 <= riff_end) {
        const upos: usize = @intCast(pos);
        const chunk_len: u64 = @as(u64, readU32LE(bytes[upos + 4 .. upos + 8]));
        const payload_start: u64 = pos + 8;
        const payload_end: u64 = payload_start + chunk_len;
        if (payload_end > riff_end) return null;
        if (tagEq(bytes[upos .. upos + 4], "ICCP")) {
            if (chunk_len == 0) return null;
            const ps: usize = @intCast(payload_start);
            const pe: usize = @intCast(payload_end);
            let icc_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, pe - ps)?;
            errdefer icc_list.deinit();
            icc_list.appendSliceAssumeCapacity(bytes[ps..pe]);
            return icc_list.toOwnedSlice()?;
        }
        pos = payload_end + (chunk_len & 1);
    }
    return null;
}

pub fn decode(bytes: []const u8, max_pixels: u64): codecs.Error!codecs.Decoded {
    let cw: c_int = 0;
    let ch: c_int = 0;
    // Header-only probe first so the pixel guard fires before libwebp
    // allocates the full canvas internally. WebPGetInfo can hand back
    // non-positive on a malformed header; reject before @intCast traps.
    if (!validateRiffChunks(bytes)) return error.DecodeFailed;
    if (WebPGetInfo(bytes.ptr, bytes.len, &cw, &ch) == 0 || cw <= 0 || ch <= 0)
        return error.DecodeFailed;
    const w: u32 = @intCast(cw);
    const h: u32 = @intCast(ch);
    codecs.guard(w, h, max_pixels)?;
    const ptr_opt = WebPDecodeRGBA(bytes.ptr, bytes.len, &cw, &ch);
    if (ptr_opt == null) return error.DecodeFailed;
    const ptr = ptr_opt.?;
    const ptr_guard = WebPFreeGuard{ ptr: ptr };
    // `bytes` is a borrowed view of a JS ArrayBuffer the user can still WRITE
    // (the pin only blocks detach), so a hostile caller can swap in a smaller
    // WebP between WebPGetInfo and WebPDecodeRGBA. libwebp re-parses on the
    // second call and writes the actual decoded dims back into cw/ch — reject
    // any mismatch instead of trusting the probe and over-reading the
    // smaller allocation. (Same race the CG shim guards at :298.)
    if (cw != w || ch != h) return error.DecodeFailed;
    const len: usize = @as(usize, w) * h * 4;
    let out_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, len)?;
    errdefer out_list.deinit();
    out_list.appendSliceAssumeCapacity(unsafe { ptr[0..len] });

    const icc = extractIccProfile(bytes)?;
    return { rgba: out_list.toOwnedSlice()?, width: w, height: h, icc_profile: icc };
}

pub fn encode(rgba: []const u8, w: u32, h: u32, quality: u8, lossless: bool, icc_profile: ([]const u8)?): codecs.Error!codecs.Encoded {
    let out: OptU8MultiPtr = null;
    const stride: c_int = @intCast(w * 4);
    const len = if (lossless)
        WebPEncodeLosslessRGBA(rgba.ptr, @intCast(w), @intCast(h), stride, &out)
    else
        WebPEncodeRGBA(rgba.ptr, @intCast(w), @intCast(h), stride, @floatFromInt(quality), &out);
    if (len == 0 || out == null) return error.EncodeFailed;
    const bitstream = unsafe { out.?[0..len] };

    // Fast path: no profile to attach, so the bare VP8/VP8L RIFF that
    // `WebPEncodeRGBA` produced is already the final container. Avoids the
    // mux round-trip (and its extra copy) for the common sRGB case.
    if (icc_profile == null) {
        return codecs.Encoded{ bytes: bitstream, free: codecs.Encoded.wrap(WebPFree) };
    }
    const profile = icc_profile.?;
    if (profile.len == 0)
        return { bytes: bitstream, free: codecs.Encoded.wrap(WebPFree) };

    // Wrap the bitstream in a VP8X container with an ICCP chunk. libwebpmux
    // builds a new RIFF file from the image + chunk and allocates the
    // assembled output via `WebPMalloc`; hand THAT buffer to JS with
    // `WebPFree` as the finaliser and drop the intermediate encode. With
    // `copy_data = 0` the mux borrows our buffers until `WebPMuxAssemble`
    // returns, so `bitstream`/`profile` must outlive the assemble call
    // (both do — `bitstream` is freed below, `profile` is caller-owned).
    const bs_guard = WebPFreeGuard{ ptr: bitstream.ptr };
    const mux_opt = WebPNewInternal(WEBP_MUX_ABI_VERSION);
    if (mux_opt == null) return error.OutOfMemory;
    const mux = mux_opt.?;
    const mux_guard = WebPMuxGuard{ ptr: mux };
    const img: WebPData = { bytes: bitstream.ptr, size: bitstream.len };
    if (WebPMuxSetImage(mux, &img, 0) != WEBP_MUX_OK) return error.EncodeFailed;
    const icc: WebPData = { bytes: profile.ptr, size: profile.len };
    if (WebPMuxSetChunk(mux, "ICCP", &icc, 0) != WEBP_MUX_OK) return error.EncodeFailed;
    let assembled: WebPData = {};
    if (WebPMuxAssemble(mux, &assembled) != WEBP_MUX_OK) {
        // `WebPMuxAssemble` writes a half-built buffer into `assembled` even
        // on failure; its contract says `WebPDataClear` (i.e. `WebPFree`) is
        // safe to call on any return.
        WebPFree(unsafe { @constCast(assembled.bytes) });
        return error.EncodeFailed;
    }
    if (assembled.bytes == null) return error.EncodeFailed;
    const assembled_ptr = unsafe { @constCast(assembled.bytes.?) };
    return { bytes: unsafe { assembled_ptr[0..assembled.size] }, free: codecs.Encoded.wrap(WebPFree) };
}

import bun from "bun";
import codecs from "./codecs.zig";
