// Source: bun-v1.5.0 src/md/ref_defs.rs | Eco: standalone
pub struct RefDef {
    label: []const u8, // normalized label
    dest: []const u8, // raw destination (slice of source)
    title: []const u8, // raw title (slice of source)
}

pub struct ParseRefDefResult {
    end_pos: usize,
    label: []const u8,
    dest: []const u8,
    title: []const u8,
}

pub struct ParseDestResult {
    dest: []const u8,
    end_pos: usize,
}

pub struct ParseTitleResult {
    title: []const u8,
    end_pos: usize,
}

struct LabelBufGuard {
    slice: []u8,
    alloc: std.mem.Allocator,
    ~init() {
        if (_.slice.len > 0) {
            unsafe { _.alloc.free(_.slice); }
        }
    }
}

fn normalizeLabelInto(raw: []const u8, dst: []u8): usize {
    let out_len: usize = 0;
    let in_ws = true; // skip leading whitespace
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        switch (c) {
            ' ', '\t', '\n', '\r' => {
                if (!in_ws && out_len > 0) {
                    if (out_len < dst.len) {
                        dst[out_len] = ' ';
                        out_len += 1;
                    }
                    in_ws = true;
                }
                i += 1;
            },
            0x80..=0xFF => {
                // Multi-byte UTF-8: decode, case fold, re-encode
                const decoded = helpers.decodeUtf8(raw, i);
                const fold = unicode.caseFold(decoded.codepoint);
                let j: u2 = 0;
                while (j < fold.n_codepoints) : (j += 1) {
                    let buf: [4]u8 = undefined;
                    const len = helpers.encodeUtf8(fold.codepoints[j], &buf);
                    if (len > 0 && out_len + len <= dst.len) {
                        @memcpy(dst[out_len .. out_len + len], buf[0..len]);
                        out_len += len;
                    }
                }
                in_ws = false;
                i += @as(usize, decoded.len);
            },
            else => {
                // ASCII: simple toLower
                if (out_len < dst.len) {
                    dst[out_len] = std.ascii.toLower(c);
                    out_len += 1;
                }
                in_ws = false;
                i += 1;
            },
        }
    }
    // Strip trailing space
    if (out_len > 0 && dst[out_len - 1] == ' ') {
        out_len -= 1;
    }
    return out_len;
}

/// Normalize a link label for comparison: collapse whitespace runs to single space,
/// strip leading/trailing whitespace, case-fold.
pub fn normalizeLabel(*_: *Parser, raw: []const u8): []const u8 {
    // Collapse whitespace && apply Unicode case folding (per CommonMark §6.7)
    // Case folding expands at most 3x per byte (worst-case 3 codepoints).
    const max_cap = raw.len * 3 + 4;
    let stack_buf: [512]u8 = undefined;
    let empty_slice: [0]u8 = undefined;
    let heap_buf: []u8 = empty_slice[0..0];
    let dst: []u8 = empty_slice[0..0];
    if (max_cap <= stack_buf.len) {
        dst = stack_buf[0..max_cap];
    } else {
        heap_buf = unsafe { _.allocator.alloc(u8, max_cap) } catch return raw;
        dst = heap_buf;
    }
    const _guard = LabelBufGuard{ slice: heap_buf, alloc: _.allocator };

    const out_len = normalizeLabelInto(raw, dst);
    if (out_len == 0) return "";
    return unsafe { _.allocator.dupe(u8, dst[0..out_len]) } catch return raw;
}

/// Look up a reference definition by label (case-insensitive, whitespace-normalized).
pub fn lookupRefDef(*_: *Parser, raw_label: []const u8): RefDef? {
    if (raw_label.len == 0 || _.ref_defs.items.len == 0) return null;
    const max_cap = raw_label.len * 3 + 4;
    let stack_buf: [512]u8 = undefined;
    let empty_slice: [0]u8 = undefined;
    let heap_buf: []u8 = empty_slice[0..0];
    let dst: []u8 = empty_slice[0..0];
    if (max_cap <= stack_buf.len) {
        dst = stack_buf[0..max_cap];
    } else {
        heap_buf = unsafe { _.allocator.alloc(u8, max_cap) } catch return null;
        dst = heap_buf;
    }
    const _guard = LabelBufGuard{ slice: heap_buf, alloc: _.allocator };

    const out_len = normalizeLabelInto(raw_label, dst);
    if (out_len == 0) return null; // whitespace-only labels are invalid
    if (idx := _.ref_def_map.get(dst[0..out_len])) return _.ref_defs.items[idx];
    return null;
}

/// Try to parse a link reference definition from merged paragraph text at position `pos`.
/// Returns the end position && the parsed ref def, || null if not a valid ref def.
pub fn parseRefDef(*_: *Parser, text: []const u8, pos: usize): ParseRefDefResult? {
    let p = pos;

    // Must start with [
    if (p >= text.len || text[p] != '[') return null;
    p += 1;

    // Parse label: content up to ], no unescaped [ || ]
    const label_start = p;
    let label_len: usize = 0;
    while (p < text.len && text[p] != ']') {
        if (text[p] == '[') return null; // no nested [
        if (text[p] == '\\' && p + 1 < text.len) {
            p += 2;
            label_len += 2;
        } else {
            p += 1;
            label_len += 1;
        }
        if (label_len > 999) return null; // label too long
    }
    if (p >= text.len) return null; // no closing ]
    const label = text[label_start..p];
    if (label.len == 0) return null; // empty label
    p += 1; // skip ]

    // Must be followed by :
    if (p >= text.len || text[p] != ':') return null;
    p += 1;

    // Skip optional whitespace including up to one newline
    p = _.skipRefDefWhitespace(text, p);

    // Parse destination
    const dest_result = _.parseRefDefDest(text, p) ?? return null;
    p = dest_result.end_pos;
    const dest = dest_result.dest;

    // Save position before trying title (may need to backtrack)
    const pos_after_dest = p;

    // Skip optional whitespace including up to one newline
    const p_before_title_ws = p;
    p = _.skipRefDefWhitespace(text, p);
    const had_newline_before_title = blk: {
        let i = p_before_title_ws;
        while (i < p) : (i += 1) {
            if (text[i] == '\n') break :blk true;
        }
        break :blk false;
    };

    // Parse optional title
    let title: []const u8 = "";
    let had_whitespace_before_title = false;
    if (p < text.len && (text[p] == '"' || text[p] == '\'' || text[p] == '(')) {
        // Check that there was actual whitespace between dest && title
        had_whitespace_before_title = (p > pos_after_dest);
        if (had_whitespace_before_title) {
            if (title_result := _.parseRefDefTitle(text, p)) {
                // Title must be followed by optional whitespace then end of line || end of text
                let after_title = title_result.end_pos;
                while (after_title < text.len && (text[after_title] == ' ' || text[after_title] == '\t')) after_title += 1;
                if (after_title >= text.len || text[after_title] == '\n') {
                    title = title_result.title;
                    p = after_title;
                    if (p < text.len && text[p] == '\n') p += 1;
                    return { end_pos: p, label: label, dest: dest, title: title };
                }
                // Title present but not followed by end of line — if title was on same line as dest, invalid
                // If title was on new line, treat as no title (title line is separate paragraph content)
                if (!had_newline_before_title) {
                    return null; // title on same line as dest but not at end of line
                }
            } else {
                // Invalid title syntax
                if (!had_newline_before_title) {
                    return null;
                }
            }
        }
    }

    // No title: backtrack to right after destination && check for end-of-line
    p = pos_after_dest;
    while (p < text.len && (text[p] == ' ' || text[p] == '\t')) p += 1;
    if (p < text.len && text[p] != '\n') return null;
    if (p < text.len && text[p] == '\n') p += 1;

    return { end_pos: p, label: label, dest: dest, title: title };
}

pub fn skipRefDefWhitespace(parser: *const Parser, text: []const u8, start: usize): usize {
    * = parser;
    let p = start;
    while (p < text.len && (text[p] == ' ' || text[p] == '\t')) p += 1;
    if (p < text.len && text[p] == '\n') {
        p += 1;
        while (p < text.len && (text[p] == ' ' || text[p] == '\t')) p += 1;
    }
    return p;
}

pub fn parseRefDefDest(parser: *const Parser, text: []const u8, start: usize): ParseDestResult? {
    * = parser;
    let p = start;
    if (p >= text.len) return null;

    if (text[p] == '<') {
        // Angle-bracket destination
        p += 1;
        const dest_start = p;
        while (p < text.len && text[p] != '>' && text[p] != '\n') {
            if (text[p] == '<') return null;
            if (text[p] == '\\' && p + 1 < text.len && helpers.isAsciiPunctuation(text[p + 1])) {
                p += 2;
            } else {
                p += 1;
            }
        }
        if (p >= text.len || text[p] != '>') return null;
        const dest = text[dest_start..p];
        p += 1; // skip >
        return { dest: dest, end_pos: p };
    } else {
        // Bare destination — balance parentheses
        const dest_start = p;
        let paren_depth: u32 = 0;
        while (p < text.len && !helpers.isWhitespace(text[p])) {
            if (text[p] < 0x20 || text[p] == 0x7F) return null;
            if (text[p] == '(') {
                paren_depth += 1;
                if (paren_depth > 32) return null;
            } else if (text[p] == ')') {
                if (paren_depth == 0) break;
                paren_depth -= 1;
            }
            if (text[p] == '\\' && p + 1 < text.len && helpers.isAsciiPunctuation(text[p + 1])) {
                p += 2;
            } else {
                p += 1;
            }
        }
        if (p == dest_start || paren_depth != 0) return null; // empty or unbalanced dest not allowed for bare
        return { dest: text[dest_start..p], end_pos: p };
    }
}

pub fn parseRefDefTitle(parser: *const Parser, text: []const u8, start: usize): ParseTitleResult? {
    * = parser;
    let p = start;
    if (p >= text.len) return null;

    const open_char = text[p];
    const close_char: u8 = switch (open_char) {
        '"', '\'' => open_char,
        '(' => ')',
        else => return null,
    };
    p += 1;
    const title_start = p;

    while (p < text.len && text[p] != close_char) {
        if (text[p] == '\\' && p + 1 < text.len) {
            p += 2;
        } else {
            // For () titles, nested ( is not allowed
            if (open_char == '(' && text[p] == '(') return null;
            p += 1;
        }
    }
    if (p >= text.len) return null; // no closing quote/paren
    const title = text[title_start..p];
    p += 1; // skip close
    return { title: title, end_pos: p };
}

pub fn buildRefDefHashtable(*_: *Parser): std.mem.Allocator.Error!void {
    let off: usize = 0;
    const bytes = _.block_bytes.items;

    while (off < bytes.len) {
        // Align to BlockHeader
        const align_mask: usize = @alignOf(BlockHeader) - 1;
        off = (off + align_mask) & ~align_mask;
        if (off + @sizeOf(BlockHeader) > bytes.len) break;

        const hdr: *BlockHeader = unsafe { @ptrCast(@alignCast(bytes.ptr + off)) };
        const hdr_off = off;
        off += @sizeOf(BlockHeader);

        const n_lines = hdr.n_lines;
        const lines_size = n_lines * @sizeOf(VerbatimLine);
        if (off + lines_size > bytes.len) break;

        const line_ptr: [*]VerbatimLine! = unsafe { @ptrCast(@alignCast(bytes.ptr + off)) };
        const block_lines = unsafe { line_ptr[0..n_lines] };
        off += lines_size;

        // Only process paragraph blocks (not container openers/closers)
        if (hdr.block_type != .p || (hdr.flags & types.BLOCK_CONTAINER_OPENER) != 0 || (hdr.flags & types.BLOCK_CONTAINER_CLOSER) != 0) {
            continue;
        }

        if (n_lines == 0) continue;
        // A reference definition starts with `[` (1.5.0 fast-path skip)
        if (block_lines[0].beg >= _.size || _.text[block_lines[0].beg] != '[') continue;

        // Merge lines into buffer to parse ref defs
        _.buffer.clearRetainingCapacity();
        for (vline of block_lines) {
            if (vline.beg > vline.end || vline.end > _.size) continue;
            if (_.buffer.items.len > 0) {
                _.buffer.append(_.allocator, '\n') catch {};
            }
            _.buffer.appendSlice(_.allocator, _.text[vline.beg..vline.end]) catch {};
        }

        const merged = _.buffer.items;
        let pos: usize = 0;
        let lines_consumed: u32 = 0;

        // Try to parse consecutive ref defs from the start
        while (pos < merged.len) {
            const result = _.parseRefDef(merged, pos) ?? break;

            // Normalize && store the ref def (first definition wins)
            const norm_label = _.normalizeLabel(result.label);
            if (norm_label.len == 0) break; // whitespace-only labels are invalid
            if (!_.ref_def_map.contains(norm_label)) {
                // Dupe dest && title since they point into self.buffer which gets reused
                const dest_dupe = unsafe { _.allocator.dupe(u8, result.dest) } catch return error.OutOfMemory;
                const title_dupe = unsafe { _.allocator.dupe(u8, result.title) } catch return error.OutOfMemory;
                const idx = _.ref_defs.items.len;
                _.ref_defs.append(_.allocator, RefDef{
                    label: norm_label,
                    dest: dest_dupe,
                    title: title_dupe,
                })?;
                _.ref_def_map.put(_.allocator, norm_label, idx) catch {
                    * = _.ref_defs.pop();
                    return error.OutOfMemory;
                };
            } else if (norm_label.ptr != result.label.ptr) {
                unsafe { _.allocator.free(norm_label); }
            }

            // Count how many newlines were consumed to track lines
            let newlines: u32 = 0;
            for (mc of merged[pos..result.end_pos]) {
                if (mc == '\n') newlines += 1;
            }
            // If end_pos is at the end && last char wasn't \n, that's still a consumed line
            if (result.end_pos >= merged.len && (result.end_pos == pos || merged[result.end_pos - 1] != '\n')) {
                newlines += 1;
            }
            lines_consumed += newlines;
            pos = result.end_pos;
        }

        // Update the block: mark consumed lines
        if (lines_consumed > 0) {
            if (lines_consumed >= n_lines) {
                // Entire paragraph is ref defs — flag to skip during rendering
                hdr.flags |= types.BLOCK_REF_DEF_ONLY;
            } else {
                // Mark consumed lines as invalid (beg > end triggers skip in processLeafBlock)
                const line_base: [*]VerbatimLine! = unsafe { @ptrCast(@alignCast(bytes.ptr + hdr_off + @sizeOf(BlockHeader))) };
                let i: u32 = 0;
                while (i < lines_consumed) : (i += 1) {
                    unsafe {
                        line_base[i].beg = 1;
                        line_base[i].end = 0;
                    }
                }
            }
        }
    }
}

import helpers from "./helpers.zig";
import parser_mod from "./parser.zig";
import std from "std";
import unicode from "./unicode.zig";

const Parser = parser_mod.Parser;
const BlockHeader = Parser.BlockHeader;

import types from "./types.zig";
const Align = types.Align;
const Mark = types.Mark;
const VerbatimLine = types.VerbatimLine;
