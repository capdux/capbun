// Source: bun-v1.5.0 src/runtime/image/codec_webp.rs | Eco: bun-only
//! libwebp decode/encode for `Bun.Image`.
//! Dispatch lives in codecs.zig; this file is the codec body.

pub extern fn WebPGetInfo(data: [*]const u8, len: usize, w: *c_int, h: *c_int): c_int ;
type OptU8MultiPtr = ([*]u8)?;
// ABI versions pinned to vendored libwebp (v1.6.0): mux=0x0109, dec/enc=0x0210.
const WEBP_MUX_ABI_VERSION: c_int = 0x0109;
const WEBP_DECODER_ABI_VERSION: c_int = 0x0210;
const WEBP_ENCODER_ABI_VERSION: c_int = 0x0210;
const ICCP_FLAG: u8 = 0x20;
const WEBP_MUX_OK: c_int = 1;
const MODE_RGBA: c_int = 1;
const VP8_STATUS_OK: c_int = 0;
const VP8_STATUS_OUT_OF_MEMORY: c_int = 1;
const VP8_ENC_ERROR_OUT_OF_MEMORY: c_int = 1;
const VP8_ENC_ERROR_BITSTREAM_OUT_OF_MEMORY: c_int = 2;

@c struct WebPData { bytes: ([*]const u8)? = null, size: usize = 0 }
@opaque struct WebPMux {}
@c struct WebPBitstreamFeatures { width: c_int = 0, height: c_int = 0, has_alpha: c_int = 0, has_animation: c_int = 0, format: c_int = 0, pad: [5]u32 = [0, 0, 0, 0, 0] }
@c struct WebPDecBuffer { colorspace: c_int = 0, width: c_int = 0, height: c_int = 0, is_external_memory: c_int = 0, rgba: OptU8MultiPtr = null, stride: c_int = 0, size: usize = 0, _u_pad: [7]usize = [0, 0, 0, 0, 0, 0, 0], pad: [4]u32 = [0, 0, 0, 0], private_memory: OptU8MultiPtr = null }
@c struct WebPDecoderOptions { bypass_filtering: c_int = 0, no_fancy_upsampling: c_int = 0, use_cropping: c_int = 0, crop_left: c_int = 0, crop_top: c_int = 0, crop_width: c_int = 0, crop_height: c_int = 0, use_scaling: c_int = 0, scaled_width: c_int = 0, scaled_height: c_int = 0, use_threads: c_int = 0, dithering_strength: c_int = 0, flip: c_int = 0, alpha_dithering_strength: c_int = 0, pad: [5]u32 = [0, 0, 0, 0, 0] }
@c struct WebPDecoderConfig { input: WebPBitstreamFeatures = {}, output: WebPDecBuffer = {}, options: WebPDecoderOptions = {} }
@c struct WebPConfig { lossless: c_int = 0, quality: f32 = 0, method: c_int = 0, image_hint: c_int = 0, target_size: c_int = 0, target_PSNR: f32 = 0, rest: [23]c_int = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] }
@c struct WebPMemoryWriter { mem: OptU8MultiPtr = null, size: usize = 0, max_size: usize = 0, pad: [1]u32 = [0] }
pub const WebPWriterFn = *const fn (data: [*]const u8, data_size: usize, pic: *const WebPPicture) callconv(.c) c_int;
pub type OptWebPWriterFn = WebPWriterFn?;
@c struct WebPPicture { use_argb: c_int = 0, colorspace: c_int = 0, width: c_int = 0, height: c_int = 0, y: OptU8MultiPtr = null, u: OptU8MultiPtr = null, v: OptU8MultiPtr = null, y_stride: c_int = 0, uv_stride: c_int = 0, a: OptU8MultiPtr = null, a_stride: c_int = 0, pad1: [2]u32 = [0, 0], argb: *!? = null, argb_stride: c_int = 0, pad2: [3]u32 = [0, 0, 0], writer: OptWebPWriterFn = null, custom_ptr: *!? = null, extra_info_type: c_int = 0, extra_info: OptU8MultiPtr = null, stats: *!? = null, error_code: c_int = 0, progress_hook: *!? = null, user_data: *!? = null, pad3: [3]u32 = [0, 0, 0], pad4: OptU8MultiPtr = null, pad5: OptU8MultiPtr = null, pad6: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0], memory_: *!? = null, memory_argb_: *!? = null, pad7: [2]*!? = [null, null] }

extern fn WebPInitDecoderConfigInternal(config: *WebPDecoderConfig, version: c_int): c_int ;
extern fn WebPDecode(data: [*]const u8, len: usize, config: *WebPDecoderConfig): c_int ;
extern fn WebPFreeDecBuffer(buffer: *WebPDecBuffer) ;
extern fn WebPConfigInitInternal(config: *WebPConfig, preset: c_int, quality: f32, version: c_int): c_int ;
extern fn WebPPictureInitInternal(pic: *WebPPicture, version: c_int): c_int ;
extern fn WebPPictureImportRGBA(pic: *WebPPicture, rgba: [*]const u8, stride: c_int): c_int ;
extern fn WebPPictureFree(pic: *WebPPicture) ;
extern fn WebPEncode(config: *const WebPConfig, pic: *WebPPicture): c_int ;
extern fn WebPMemoryWriterInit(writer: *WebPMemoryWriter) ;
extern fn WebPMemoryWriterClear(writer: *WebPMemoryWriter) ;
extern fn WebPMemoryWrite(data: [*]const u8, data_size: usize, pic: *const WebPPicture): c_int ;
pub extern fn WebPFree(ptr: *!?) ;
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
        if (is_image) {
            if (tagEq(bytes[upos .. upos + 4], "VP8 ")) {
                const pstart = upos + 8;
                if (pstart + 11 <= bytes.len) {
                    const tag: u32 = @as(u32, bytes[pstart]) | (@as(u32, bytes[pstart + 1]) << 8) | (@as(u32, bytes[pstart + 2]) << 16);
                    const first_part_len: u64 = @as(u64, tag >> 5);
                    if (bytes[pstart + 10] == 0xff) return false;
                    const tok: u64 = @as(u64, pstart) + 10 + first_part_len;
                    if (tok < @as(u64, bytes.len) && bytes[tok] == 0xff) return false;
                }
            }
            return true;
        }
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

fn validateLossyAlpha(bytes: []const u8, w: u32, h: u32): bool {
    if (bytes.len < 30 || !tagEq(bytes[0..4], "RIFF") || !tagEq(bytes[8..12], "WEBP")) return true;
    if (!tagEq(bytes[12..16], "VP8X") || readU32LE(bytes[16..20]) != 10) return true;
    const riff_end: u64 = @min(@as(u64, bytes.len), 8 + @as(u64, readU32LE(bytes[4..8])));
    let pos: u64 = 30;
    let last_alph: ([]const u8)? = null;
    while (pos + 8 <= riff_end) {
        const upos: usize = @intCast(pos);
        const tag = bytes[upos .. upos + 4];
        const chunk_len: u64 = @as(u64, readU32LE(bytes[upos + 4 .. upos + 8]));
        const payload_start: u64 = pos + 8;
        const payload_end: u64 = payload_start + chunk_len;
        if (payload_end > riff_end) return false;
        if (tagEq(tag, "ALPH")) {
            const ps: usize = @intCast(payload_start);
            const pe: usize = @intCast(payload_end);
            last_alph = bytes[ps..pe];
        } else if (tagEq(tag, "VP8L")) {
            return true;
        } else if (tagEq(tag, "VP8 ")) {
            const alph = last_alph ?? return true;
            if (alph.len <= 1) return false;
            const hdr = alph[0];
            if ((hdr & 0x03) > 1 || ((hdr >> 4) & 0x03) > 1 || (hdr & 0xc0) != 0) return false;
            if ((hdr & 0x03) == 0 && @as(u64, alph.len - 1) < @as(u64, w) * @as(u64, h)) return false;
            return true;
        }
        pos = payload_end + (chunk_len & 1);
    }
    return true;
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
    if (!validateLossyAlpha(bytes, w, h)) return error.DecodeFailed;
    let cfg: WebPDecoderConfig = {};
    if (WebPInitDecoderConfigInternal(&cfg, WEBP_DECODER_ABI_VERSION) == 0) return error.DecodeFailed;
    cfg.output.colorspace = MODE_RGBA;
    const st = WebPDecode(bytes.ptr, bytes.len, &cfg);
    if (st == VP8_STATUS_OUT_OF_MEMORY) return error.OutOfMemory;
    if (st != VP8_STATUS_OK) return error.DecodeFailed;
    defer WebPFreeDecBuffer(&cfg.output);
    const ptr = cfg.output.rgba ?? return error.DecodeFailed;
    // `bytes` is a borrowed view of a JS ArrayBuffer the user can still WRITE
    // (the pin only blocks detach), so a hostile caller can swap in a smaller
    // WebP between WebPGetInfo and WebPDecode. libwebp re-parses on the
    // second call and writes the actual decoded dims back — reject
    // any mismatch instead of trusting the probe and over-reading the
    // smaller allocation. (Same race the CG shim guards at :298.)
    if (cfg.output.width != w || cfg.output.height != h) return error.DecodeFailed;
    const len: usize = @as(usize, w) * h * 4;
    let out_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, len)?;
    errdefer out_list.deinit();
    out_list.appendSliceAssumeCapacity(unsafe { ptr[0..len] });

    const icc = extractIccProfile(bytes)?;
    return { rgba: out_list.toOwnedSlice()?, width: w, height: h, icc_profile: icc };
}

pub fn encode(rgba: []const u8, w: u32, h: u32, quality: u8, lossless: bool, icc_profile: ([]const u8)?): codecs.Error!codecs.Encoded {
    let cfg: WebPConfig = {};
    let pic: WebPPicture = {};
    const q: f32 = if (lossless) 70.0 else @floatFromInt(quality);
    if (WebPConfigInitInternal(&cfg, 0, q, WEBP_ENCODER_ABI_VERSION) == 0 ||
        WebPPictureInitInternal(&pic, WEBP_ENCODER_ABI_VERSION) == 0) return error.EncodeFailed;
    cfg.lossless = if (lossless) 1 else 0;
    pic.use_argb = if (lossless) 1 else 0;
    pic.width = @intCast(w);
    pic.height = @intCast(h);
    let wrt: WebPMemoryWriter = {};
    WebPMemoryWriterInit(&wrt);
    pic.writer = &WebPMemoryWrite;
    pic.custom_ptr = &wrt;
    defer WebPPictureFree(&pic);
    if (WebPPictureImportRGBA(&pic, rgba.ptr, @intCast(w * 4)) == 0 || WebPEncode(&cfg, &pic) == 0) {
        WebPMemoryWriterClear(&wrt);
        if (pic.error_code == VP8_ENC_ERROR_OUT_OF_MEMORY || pic.error_code == VP8_ENC_ERROR_BITSTREAM_OUT_OF_MEMORY)
            return error.OutOfMemory;
        return error.EncodeFailed;
    }
    if (wrt.size == 0 || wrt.mem == null) return error.EncodeFailed;
    const bitstream = unsafe { wrt.mem.?[0..wrt.size] };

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
