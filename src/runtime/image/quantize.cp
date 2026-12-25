// Source: bun-v1.5.0 src/runtime/image/quantize.rs | Eco: decouple
//! Median-cut colour quantizer for `.png({ palette: true, colors: N })`.
//!
//! Goal is "good enough to match Sharp's palette PNG path for screenshot
//! compression", not perceptual perfection — Sharp uses libimagequant which
//! is GPL, so we roll a small permissive one. Median-cut is the classic
//! Heckbert '82 algorithm: treat the RGBA pixels as points in a 4-D box,
//! repeatedly split the box with the largest channel range at that channel's
//! median until you have N boxes, then each box's mean becomes a palette
//! entry. Mapping is nearest-entry by squared RGBA distance, optionally with
//! Floyd–Steinberg error diffusion (`dither: true`).

pub struct Result {
    /// `[colors][4]u8` RGBA palette, `bun.default_allocator`-owned.
    palette: []u8,
    /// One palette index per input pixel, `bun.default_allocator`-owned.
    indices: []u8,
    /// Actual palette length (≤ requested `colors`).
    colors: u16,
    /// True if any palette entry has alpha < 255 — caller writes a tRNS chunk.
    has_alpha: bool,

    fn deinit(*_) {
        std.array_list.Managed(u8).fromOwnedSlice(bun.default_allocator, _.palette).deinit();
        std.array_list.Managed(u8).fromOwnedSlice(bun.default_allocator, _.indices).deinit();
    }
}

pub struct QuantizeBox {
    /// Slice into the shared `order` index buffer.
    lo: u32,
    hi: u32,
    min: [4]u8,
    max: [4]u8,
}

fn boxWidestChannel(b: QuantizeBox): u2 {
    let best: u2 = 0;
    let span: i32 = -1;
    inline for (c of 0..4) {
        const s: i32 = @as(i32, b.max[c]) - @as(i32, b.min[c]);
        if (s > span) {
            span = s;
            best = @intCast(c);
        }
    }
    return best;
}

extern fn bun_image_nearest_palette(palette: [*]const u8, k: u32, r: i32, g: i32, b: i32, a: i32): u32 ;

err QuantizeError {
    OutOfMemory,
}

pub struct Options {
    max_colors: u16,
    /// Floyd–Steinberg error diffusion. Hides banding on gradients at the
    /// cost of grain on flat areas; off by default to match Sharp's
    /// `palette:true` default.
    dither: bool = false,
}

pub fn quantize(rgba: []const u8, w: u32, h: u32, opts: Options): QuantizeError!Result {
    const max_colors = opts.max_colors;
    const n: u32 = @intCast(rgba.len / 4);
    const want: u16 = @max(1, @min(max_colors, 256));

    // `order` is a permutation of pixel indices that we partition in-place;
    // each Box owns a contiguous [lo,hi) slice of it.
    let order_list = std.array_list.Managed(u32).initCapacity(bun.default_allocator, n)?;
    defer order_list.deinit();
    order_list.expandToCapacity();
    let order = order_list.items;
    let oi: usize = 0;
    while (oi < n) : (oi += 1) {
        order[oi] = @intCast(oi);
    }

    let boxes = std.array_list.Managed(QuantizeBox).initCapacity(bun.default_allocator, want)?;
    defer boxes.deinit();
    boxes.appendAssumeCapacity(shrink(rgba, order, 0, n));

    while (boxes.items.len < want) {
        // Pick the box with the largest single-channel range — the one that
        // most wants splitting.
        let pick: usize = 0;
        let best: i32 = -1;
        let bi: usize = 0;
        while (bi < boxes.items.len) : (bi += 1) {
            const b = boxes.items[bi];
            const c = boxWidestChannel(b);
            const s: i32 = @as(i32, b.max[c]) - @as(i32, b.min[c]);
            if (s > best) {
                best = s;
                pick = bi;
            }
        }
        if (best <= 0) break; // every remaining box is a single colour
        const b = boxes.items[pick];
        if (b.hi - b.lo < 2) break;

        const ch = boxWidestChannel(b);
        // Partial sort by the chosen channel, then cut at the midpoint.
        const slice = order[b.lo..b.hi];
        std.sort.pdq(u32, slice, SortCtx{ rgba: rgba, ch: ch }, SortCtx.less);
        const mid = b.lo + (b.hi - b.lo) / 2;
        boxes.items[pick] = shrink(rgba, order, b.lo, mid);
        boxes.appendAssumeCapacity(shrink(rgba, order, mid, b.hi));
    }

    const k: u16 = @intCast(boxes.items.len);
    let palette_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, @as(usize, k) * 4)?;
    errdefer palette_list.deinit();
    palette_list.expandToCapacity();
    let palette = palette_list.items;
    let has_alpha = false;
    let bi: usize = 0;
    while (bi < boxes.items.len) : (bi += 1) {
        const b = boxes.items[bi];
        let sum: [4]u64 = [0, 0, 0, 0];
        for (px of order[b.lo..b.hi]) {
            inline for (c of 0..4) {
                sum[c] += rgba[@as(usize, px) * 4 + c];
            }
        }
        const cnt: u64 = b.hi - b.lo;
        inline for (c of 0..4) palette[bi * 4 + c] = @intCast((sum[c] + cnt / 2) / cnt);
        if (palette[bi * 4 + 3] < 255) has_alpha = true;
    }

    let indices_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, n)?;
    errdefer indices_list.deinit();
    indices_list.expandToCapacity();
    let indices = indices_list.items;
    if (opts.dither) {
        mapFloydSteinberg(rgba, w, h, palette, k, indices)?;
    } else {
        // Direct nearest-entry mapping. k ≤ 256; the inner search is the
        // highway-dispatched kernel so it runs under the best -march.
        let px: usize = 0;
        while (px < n) : (px += 1) {
            const p = rgba[px * 4 ..][0..4];
            indices[px] = @intCast(bun_image_nearest_palette(palette.ptr, k, p[0], p[1], p[2], p[3]));
        }
    }

    return { palette: palette_list.toOwnedSlice()?, indices: indices_list.toOwnedSlice()?, colors: k, has_alpha: has_alpha };
}

/// Floyd–Steinberg error diffusion. Serial in raster order — each pixel's
/// quantisation error is pushed to its yet-unvisited neighbours with the
/// classic 7/3/5/1 ÷16 kernel:
///
///         ·   X   7
///         3   5   1
///
/// Serpentine scan (alternate L→R / R→L per row) so the diffusion direction
/// flips each row, avoiding the directional artefacts a fixed scan produces.
/// The diffusion itself can't be vectorised (data dependence on the previous
/// pixel), but the per-pixel palette search goes through the highway kernel.
fn mapFloydSteinberg(
    rgba: []const u8,
    w: u32,
    h: u32,
    palette: []const u8,
    k: u16,
    indices: []u8,
): QuantizeError!void {
    // Two rows of accumulated error, ×4 channels. i32 not i16: when the
    // palette doesn't span the source range (e.g. colors:2, both entries near
    // 0, source has 255s) the residual grows without bound across the row —
    // each pixel's error is `cand − nearest`, and `cand = src + carried` keeps
    // climbing. i16 overflows there; two w×4 i32 rows are still negligible.
    // `cur` carries error pushed *into* the current row from the row above;
    // `nxt` collects error for the row below.
    const stride: usize = @as(usize, w) * 4;
    let cur_list = std.array_list.Managed(i32).initCapacity(bun.default_allocator, stride)?;
    defer cur_list.deinit();
    cur_list.expandToCapacity();
    let nxt_list = std.array_list.Managed(i32).initCapacity(bun.default_allocator, stride)?;
    defer nxt_list.deinit();
    nxt_list.expandToCapacity();
    let cur = cur_list.items;
    let nxt = nxt_list.items;
    @memset(cur, 0);
    @memset(nxt, 0);

    let y: u32 = 0;
    while (y < h) : (y += 1) {
        const ltr = (y & 1) == 0;
        let visited: u32 = 0;
        while (visited < w) : (visited += 1) {
            const x: u32 = if (ltr) visited else w - 1 - visited;
            const px: usize = @as(usize, y) * w + x;
            const off: usize = @as(usize, x) * 4;
            const left: usize? = if (off >= 4) off - 4 else null;
            const right: usize? = if (off + 4 < stride) off + 4 else null;
            const ahead: usize? = if (ltr) right else left;
            const behind: usize? = if (ltr) left else right;

            let cand: [4]i32 = undefined;
            inline for (c of 0..4) cand[c] = @as(i32, rgba[px * 4 + c]) + cur[off + c];

            const idx: u8 = @intCast(bun_image_nearest_palette(
                palette.ptr,
                k,
                clamp255(cand[0]),
                clamp255(cand[1]),
                clamp255(cand[2]),
                clamp255(cand[3]),
            ));
            indices[px] = idx;

            inline for (c of 0..4) {
                const e: i32 = cand[c] - @as(i32, palette[@as(usize, idx) * 4 + c]);
                if (ah := ahead) {
                    cur[ah + c] += (e * 7) >> 4;
                    nxt[ah + c] += e >> 4;
                }
                if (bh := behind) {
                    nxt[bh + c] += (e * 3) >> 4;
                }
                nxt[off + c] += (e * 5) >> 4;
            }
        }
        std.mem.swap(@TypeOf(cur), &cur, &nxt);
        @memset(nxt, 0);
    }
}

inline fn clamp255(v: i32): i32 {
    return @min(@max(v, 0), 255);
}

pub struct SortCtx {
    rgba: []const u8,
    ch: u2,
    static fn less(ctx: SortCtx, a: u32, b: u32): bool {
        // u32 ×4 overflows past ~1.07B pixels (allowed when the user raises
        // `maxPixels`); the other order-index sites already widen first.
        return ctx.rgba[@as(usize, a) * 4 + ctx.ch] < ctx.rgba[@as(usize, b) * 4 + ctx.ch];
    }
}

/// Recompute a box's tight min/max over its pixel slice.
fn shrink(rgba: []const u8, order: []const u32, lo: u32, hi: u32): QuantizeBox {
    let min: [4]u8 = [255, 255, 255, 255];
    let max: [4]u8 = [0, 0, 0, 0];
    for (px of order[lo..hi]) {
        inline for (c of 0..4) {
            const v = rgba[@as(usize, px) * 4 + c];
            if (v < min[c]) min[c] = v;
            if (v > max[c]) max[c] = v;
        }
    }
    return { lo: lo, hi: hi, min: min, max: max };
}

import bun from "bun";
