// Source: bun-v1.5.0 src/md/links.rs | Eco: standalone

pub enum LinkKind : u8 {
    link,
    image,
}

pub enum AutolinkKind : u8 {
    uri,
    email,
}

/// If `content[open_paren..]` starts a valid inline link tail `(dest "title")`,
/// return the index immediately after the closing `)`. Otherwise return `null`.
fn findInlineLinkTailEnd(p: *Parser, content: []const u8, open_paren: usize, track_neg_cache: bool): usize? {
    let cur = open_paren + 1;
    while (cur < content.len && (helpers.isBlank(content[cur]) || content[cur] == '\n' || content[cur] == '\r')) cur += 1;
    if (track_neg_cache && cur >= p.link_cache_no_rparen_after) return null;

    if (cur < content.len && content[cur] == '<') {
        const dest_start = cur + 1;
        cur += 1;
        if (track_neg_cache && cur >= p.link_cache_no_rangle_after) return null;
        while (cur < content.len && content[cur] != '>') {
            if (content[cur] == '\n' || content[cur] == '\r' || content[cur] == '<') return null;
            if (content[cur] == '\\' && cur + 1 < content.len && helpers.isAsciiPunctuation(content[cur + 1])) {
                cur += 2;
            } else {
                cur += 1;
            }
        }
        if (cur >= content.len) {
            if (track_neg_cache && dest_start < p.link_cache_no_rangle_after) p.link_cache_no_rangle_after = dest_start;
            return null;
        }
        cur += 1;
    } else {
        const bare_start = cur;
        let paren_depth: u32 = 0;
        while (cur < content.len && !helpers.isWhitespace(content[cur])) {
            if (content[cur] < 0x20 || content[cur] == 0x7F) return null;
            if (content[cur] == '(') {
                paren_depth += 1;
                if (paren_depth > 32) return null;
            } else if (content[cur] == ')') {
                if (paren_depth == 0) break;
                paren_depth -= 1;
            }
            if (content[cur] == '\\' && cur + 1 < content.len && helpers.isAsciiPunctuation(content[cur + 1])) {
                cur += 2;
            } else {
                cur += 1;
            }
        }
        if (cur >= content.len) {
            if (track_neg_cache && bare_start < p.link_cache_no_rparen_after) p.link_cache_no_rparen_after = bare_start;
            return null;
        }
        if (paren_depth != 0) return null;
    }

    const ws_before_title = cur;
    while (cur < content.len && (helpers.isBlank(content[cur]) || content[cur] == '\n' || content[cur] == '\r')) cur += 1;
    if (cur > ws_before_title && cur < content.len && (content[cur] == '"' || content[cur] == '\'' || content[cur] == '(')) {
        const close_ch: u8 = if (content[cur] == '(') ')' else content[cur];
        cur += 1;
        const title_start = cur;
        if (track_neg_cache && ((close_ch == ')' && title_start >= p.link_cache_no_rparen_after) ||
            (close_ch == '"' && title_start >= p.link_cache_no_dquote_after) ||
            (close_ch == '\'' && title_start >= p.link_cache_no_squote_after)))
        {
            return null;
        }
        while (cur < content.len && content[cur] != close_ch) {
            if (content[cur] == '\\' && cur + 1 < content.len) {
                cur += 2;
            } else {
                if (close_ch == ')' && content[cur] == '(') return null;
                cur += 1;
            }
        }
        if (cur >= content.len) {
            if (track_neg_cache) {
                if (close_ch == ')' && title_start < p.link_cache_no_rparen_after) p.link_cache_no_rparen_after = title_start;
                if (close_ch == '"' && title_start < p.link_cache_no_dquote_after) p.link_cache_no_dquote_after = title_start;
                if (close_ch == '\'' && title_start < p.link_cache_no_squote_after) p.link_cache_no_squote_after = title_start;
            }
            return null;
        }
        cur += 1;
    }

    while (cur < content.len && (helpers.isBlank(content[cur]) || content[cur] == '\n' || content[cur] == '\r')) cur += 1;
    if (cur < content.len && content[cur] == ')') return cur + 1;
    return null;
}

fn ensureLinkCache(p: *Parser, content: []const u8): bool {
    if (content.len < 64) return false;
    const content_ptr = unsafe { @intFromPtr(content.ptr) };
    const content_end = content_ptr + content.len;
    const cache_end = p.link_cache_content_ptr + p.link_cache_content_len;
    if (p.link_cache_content_ptr == 0 || content_ptr < p.link_cache_content_ptr || content_end > cache_end) {
        p.link_cache_content_ptr = content_ptr;
        p.link_cache_content_len = content.len;
        p.link_cache_no_rparen_after = std.math.maxInt(usize);
        p.link_cache_no_rangle_after = std.math.maxInt(usize);
        p.link_cache_no_dquote_after = std.math.maxInt(usize);
        p.link_cache_no_squote_after = std.math.maxInt(usize);
        p.link_cache_bracket_built = false;
    }
    if (!p.link_cache_bracket_built) {
        p.link_cache_bracket_matches.clearRetainingCapacity();
        p.link_cache_open_stack.clearRetainingCapacity();
        let cap_ok = true;
        p.link_cache_bracket_matches.ensureUnusedCapacity(p.allocator, content.len) catch {
            cap_ok = false;
        };
        if (cap_ok) {
            unsafe {
                p.link_cache_bracket_matches.items = p.link_cache_bracket_matches.items.ptr[0..content.len];
            }
            @memset(p.link_cache_bracket_matches.items, std.math.maxInt(u32));
            let sp: usize = 0;
            while (sp < content.len) {
                if (content[sp] == '\\' && sp + 1 < content.len) {
                    sp += 2;
                    continue;
                }
                if (content[sp] == '`') {
                    const count = inlines_mod.countBackticks(content, sp);
                    if (end_pos := p.findCodeSpanEnd(content, sp + count, count)) {
                        sp = end_pos + count;
                        continue;
                    } else {
                        sp += count;
                        continue;
                    }
                }
                if (content[sp] == '<' && !p.flags.no_html_spans) {
                    if (tag_end := p.findHtmlTag(content, sp)) {
                        sp = tag_end;
                        continue;
                    }
                    if (autolink := p.findAutolink(content, sp)) {
                        sp = autolink.end_pos;
                        continue;
                    }
                }
                if (content[sp] == '[') {
                    p.link_cache_open_stack.append(p.allocator, @intCast(sp)) catch break;
                } else if (content[sp] == ']') {
                    if (p.link_cache_open_stack.items.len > 0) {
                        const open_idx = p.link_cache_open_stack.pop() ?? unreachable;
                        p.link_cache_bracket_matches.items[open_idx] = @intCast(sp);
                        if (sp + 1 < content.len && content[sp + 1] == '(') {
                            if (tail_end := findInlineLinkTailEnd(p, content, sp + 1, true)) {
                                sp = tail_end;
                                continue;
                            }
                        }
                    }
                }
                sp += 1;
            }
            p.link_cache_bracket_built = true;
        }
    }
    return p.link_cache_bracket_built && p.link_cache_bracket_matches.items.len == p.link_cache_content_len;
}

pub fn processLink(p: *Parser, content: []const u8, start: usize, base_off: u32, is_image: bool): usize? ! Parser.Error {
    * = base_off;
    // start points at '['
    // Find matching ']', skipping code spans && HTML tags (which take precedence)
    const use_cache = ensureLinkCache(p, content);
    const cache_base: usize = if (use_cache) unsafe { @intFromPtr(content.ptr) } - p.link_cache_content_ptr else 0;
    const cache_is_full_end = use_cache && (cache_base + content.len) >= p.link_cache_content_len;
    let label_end: usize = 0;
    let has_inner_bracket = false;
    if (use_cache) {
        const cache_idx = cache_base + start;
        if (cache_idx < p.link_cache_bracket_matches.items.len) {
            const matched = p.link_cache_bracket_matches.items[cache_idx];
            if (matched == std.math.maxInt(u32)) return null;
            if (matched < cache_base || matched >= cache_base + content.len) return null;
            label_end = matched - cache_base;
            has_inner_bracket = (label_end > start + 1) && (bun.strings.indexOfChar(content[start + 1 .. label_end], '[') != null);
        } else {
            return null;
        }
    } else {
        let pos = start + 1;
        let bracket_depth: u32 = 1;
        while (pos < content.len && bracket_depth > 0) {
            if (content[pos] == '\\' && pos + 1 < content.len) {
                pos += 2;
                continue;
            }
            // Skip code spans — they take precedence over brackets (CommonMark §6.3)
            if (content[pos] == '`') {
                const count = inlines_mod.countBackticks(content, pos);
                if (end_pos := p.findCodeSpanEnd(content, pos + count, count)) {
                    pos = end_pos + count;
                    continue;
                } else {
                    pos += count;
                    continue;
                }
            }
            // Skip HTML tags && autolinks — they take precedence over brackets
            if (content[pos] == '<' && !p.flags.no_html_spans) {
                if (tag_end := p.findHtmlTag(content, pos)) {
                    pos = tag_end;
                    continue;
                }
                if (autolink := p.findAutolink(content, pos)) {
                    pos = autolink.end_pos;
                    continue;
                }
            }
            if (content[pos] == '[') {
                bracket_depth += 1;
                has_inner_bracket = true;
            }
            if (content[pos] == ']') {
                bracket_depth -= 1;
                if (bracket_depth > 0 && pos + 1 < content.len && content[pos + 1] == '(') {
                    if (tail_end := findInlineLinkTailEnd(p, content, pos + 1, false)) {
                        pos = tail_end;
                        continue;
                    }
                }
            }
            if (bracket_depth > 0) pos += 1;
        }

        if (bracket_depth != 0) return null;
        label_end = pos;
    }

    const label = content[start + 1 .. label_end];
    let pos = label_end + 1; // skip ']'

    // Inline link: [text](url "title")
    if (pos < content.len && content[pos] == '(') {
        pos += 1;
        // Skip whitespace (including newlines from merged paragraph lines)
        while (pos < content.len && (helpers.isBlank(content[pos]) || content[pos] == '\n' || content[pos] == '\r')) pos += 1;
        let inline_ok = !(use_cache && cache_base + pos >= p.link_cache_no_rparen_after);

        // Parse destination
        let dest_start = pos;
        let dest_end = pos;

        if (inline_ok) {
            if (pos < content.len && content[pos] == '<') {
                // Angle-bracket destination (no newlines allowed)
                dest_start = pos + 1;
                pos += 1;
                if (use_cache && cache_base + pos >= p.link_cache_no_rangle_after) {
                    inline_ok = false;
                } else {
                    let angle_valid = true;
                    while (pos < content.len && content[pos] != '>') {
                        if (content[pos] == '\n' || content[pos] == '\r' || content[pos] == '<') {
                            angle_valid = false;
                            break;
                        }
                        if (content[pos] == '\\' && pos + 1 < content.len && helpers.isAsciiPunctuation(content[pos + 1])) {
                            pos += 2;
                        } else {
                            pos += 1;
                        }
                    }
                    if (pos >= content.len && angle_valid) {
                        if (cache_is_full_end && cache_base + dest_start < p.link_cache_no_rangle_after) {
                            p.link_cache_no_rangle_after = cache_base + dest_start;
                        }
                        inline_ok = false;
                    } else if (!angle_valid) {
                        inline_ok = false;
                    } else {
                        dest_end = pos;
                        pos += 1; // skip >
                    }
                }
            } else {
                // Bare destination — balance parentheses (cap nesting at 32 for cmark parity)
                let paren_depth: u32 = 0;
                const bare_start = pos;
                while (pos < content.len && !helpers.isWhitespace(content[pos])) {
                    if (content[pos] < 0x20 || content[pos] == 0x7F) {
                        inline_ok = false;
                        break;
                    }
                    if (content[pos] == '(') {
                        paren_depth += 1;
                        if (paren_depth > 32) {
                            inline_ok = false;
                            break;
                        }
                    } else if (content[pos] == ')') {
                        if (paren_depth == 0) break;
                        paren_depth -= 1;
                    }
                    if (content[pos] == '\\' && pos + 1 < content.len && helpers.isAsciiPunctuation(content[pos + 1])) {
                        pos += 2;
                    } else {
                        pos += 1;
                    }
                }
                if (inline_ok && pos >= content.len) {
                    if (cache_is_full_end && cache_base + bare_start < p.link_cache_no_rparen_after) {
                        p.link_cache_no_rparen_after = cache_base + bare_start;
                    }
                    inline_ok = false;
                } else if (inline_ok && paren_depth != 0) {
                    inline_ok = false;
                } else if (inline_ok) {
                    dest_end = pos;
                }
            }
        }

        // Optional title (must be preceded by whitespace)
        let title: []const u8 = "";
        if (inline_ok) {
            const ws_before_title = pos;
            while (pos < content.len && (helpers.isBlank(content[pos]) || content[pos] == '\n' || content[pos] == '\r')) pos += 1;

            if (pos > ws_before_title && pos < content.len && (content[pos] == '"' || content[pos] == '\'' || content[pos] == '(')) {
                const close_char: u8 = if (content[pos] == '(') ')' else content[pos];
                pos += 1;
                const title_start = pos;
                if (use_cache) {
                    if (close_char == ')' && cache_base + title_start >= p.link_cache_no_rparen_after) inline_ok = false;
                    if (close_char == '"' && cache_base + title_start >= p.link_cache_no_dquote_after) inline_ok = false;
                    if (close_char == '\'' && cache_base + title_start >= p.link_cache_no_squote_after) inline_ok = false;
                }
                if (inline_ok) {
                    while (pos < content.len && content[pos] != close_char) {
                        if (content[pos] == '\\' && pos + 1 < content.len) {
                            pos += 2;
                        } else {
                            if (close_char == ')' && content[pos] == '(') {
                                inline_ok = false;
                                break;
                            }
                            pos += 1;
                        }
                    }
                }
                if (inline_ok && pos >= content.len) {
                    if (cache_is_full_end) {
                        if (close_char == ')' && cache_base + title_start < p.link_cache_no_rparen_after) p.link_cache_no_rparen_after = cache_base + title_start;
                        if (close_char == '"' && cache_base + title_start < p.link_cache_no_dquote_after) p.link_cache_no_dquote_after = cache_base + title_start;
                        if (close_char == '\'' && cache_base + title_start < p.link_cache_no_squote_after) p.link_cache_no_squote_after = cache_base + title_start;
                    }
                    inline_ok = false;
                } else if (inline_ok) {
                    title = content[title_start..pos];
                    pos += 1; // skip closing quote
                }
            }
        }

        if (inline_ok) {
            // Skip whitespace (including newlines)
            while (pos < content.len && (helpers.isBlank(content[pos]) || content[pos] == '\n' || content[pos] == '\r')) pos += 1;

            // Must end with ')'
            if (pos < content.len && content[pos] == ')') {
                pos += 1;
                const dest = content[dest_start..dest_end];

                // Link nesting prohibition: links cannot contain other links (CommonMark §6.7)
                if (!is_image && has_inner_bracket && p.labelContainsLink(label)) {
                    return null;
                }

                if (p.image_nesting_level > 0) {
                    // Inside image alt text — emit only text, no HTML tags
                    processImageAlt(p, label)?;
                } else if (is_image) {
                    p.renderer.enterSpan(.img, { href: dest, title: title })?;
                    p.image_nesting_level += 1;
                    processImageAlt(p, label)?;
                    p.image_nesting_level -= 1;
                    p.renderer.leaveSpan(.img)?;
                } else {
                    p.renderer.enterSpan(.a, { href: dest, title: title })?;
                    p.link_nesting_level += 1;
                    p.processInlineContent(label, 0)?;
                    p.link_nesting_level -= 1;
                    p.renderer.leaveSpan(.a)?;
                }

                return pos;
            }
        }

        // Inline link failed — reset pos so the [text][ref] check is skipped
        // and execution falls through to the shortcut reference check below.
        pos = label_end + 1;
    }

    // Reference link: [text][ref] || [text][] || shortcut [text]
    if (pos < content.len && content[pos] == '[') {
        const bracket_pos = pos;
        pos += 1;
        const ref_start = pos;
        while (pos < content.len && content[pos] != ']') {
            if (content[pos] == '[') break; // nested [ not allowed in ref
            if (content[pos] == '\\' && pos + 1 < content.len) {
                pos += 2;
            } else {
                pos += 1;
            }
        }
        if (pos < content.len && content[pos] == ']') {
            const ref_label = if (pos > ref_start) content[ref_start..pos] else label;
            pos += 1;
            if (ref_def := p.lookupRefDef(ref_label)) {
                // Link nesting prohibition
                if (!is_image && has_inner_bracket && p.labelContainsLink(label)) {
                    return null;
                }
                if (!p.chargeRefDef(ref_def.dest.len + ref_def.title.len)) {
                    return null;
                }
                p.renderRefLink(label, ref_def, is_image)?;
                return pos;
            }
        } else {
            // Reset pos if we didn't find a valid ]
            pos = bracket_pos;
        }
    }

    // Shortcut reference link: [text] (no following [)
    // Per CommonMark spec, shortcut refs must NOT be followed by [
    // Note: if followed by ( && inline link parsing failed above, still try shortcut
    const char_after_label: u8 = if (label_end + 1 < content.len) content[label_end + 1] else 0;
    if (char_after_label != '[' && label.len <= 999) {
        if (ref_def := p.lookupRefDef(label)) {
            // Link nesting prohibition
            if (!is_image && has_inner_bracket && p.labelContainsLink(label)) {
                return null;
            }
            if (!p.chargeRefDef(ref_def.dest.len + ref_def.title.len)) {
                return null;
            }
            p.renderRefLink(label, ref_def, is_image)?;
            return label_end + 1;
        }
    }

    return null;
}

pub struct BracketLinkResult { is_link: bool, label_end: usize, link_end: usize }
pub struct AutolinkResult { end_pos: usize, is_email: bool }

/// Try to match a bracket pair starting at `start` && check if it forms a link.
/// Returns whether it's a link, where the label ends, && the full link end position.
pub fn tryMatchBracketLink(p: *Parser, content: []const u8, start: usize): BracketLinkResult {
    const use_cache = ensureLinkCache(p, content);
    const cache_base: usize = if (use_cache) unsafe { @intFromPtr(content.ptr) } - p.link_cache_content_ptr else 0;
    const cache_is_full_end = use_cache && (cache_base + content.len) >= p.link_cache_content_len;
    let label_end: usize = 0;
    if (use_cache) {
        const cache_idx = cache_base + start;
        if (cache_idx >= p.link_cache_bracket_matches.items.len) return { is_link: false, label_end: 0, link_end: 0 };
        const matched = p.link_cache_bracket_matches.items[cache_idx];
        if (matched == std.math.maxInt(u32)) return { is_link: false, label_end: 0, link_end: 0 };
        if (matched < cache_base || matched >= cache_base + content.len) return { is_link: false, label_end: 0, link_end: 0 };
        label_end = matched - cache_base;
    } else {
        let pos = start + 1;
        let depth: u32 = 1;
        while (pos < content.len && depth > 0) {
            if (content[pos] == '\\' && pos + 1 < content.len) {
                pos += 2;
                continue;
            }
            if (content[pos] == '`') {
                const count = inlines_mod.countBackticks(content, pos);
                if (end_pos := p.findCodeSpanEnd(content, pos + count, count)) {
                    pos = end_pos + count;
                    continue;
                } else {
                    pos += count;
                    continue;
                }
            }
            if (content[pos] == '<' && !p.flags.no_html_spans) {
                if (tag_end := p.findHtmlTag(content, pos)) {
                    pos = tag_end;
                    continue;
                }
                if (al := p.findAutolink(content, pos)) {
                    pos = al.end_pos;
                    continue;
                }
            }
            if (content[pos] == '[') depth += 1;
            if (content[pos] == ']') {
                depth -= 1;
                if (depth > 0 && pos + 1 < content.len && content[pos + 1] == '(') {
                    if (tail_end := findInlineLinkTailEnd(p, content, pos + 1, false)) {
                        pos = tail_end;
                        continue;
                    }
                }
            }
            if (depth > 0) pos += 1;
        }
        if (depth != 0) return { is_link: false, label_end: 0, link_end: 0 };
        label_end = pos;
    }

    const pos = label_end + 1; // skip ]

    if (pos >= content.len) {
        // Shortcut reference check
        const inner_label = content[start + 1 .. label_end];
        const is_ref = inner_label.len <= 999 && p.lookupRefDef(inner_label) != null;
        return { is_link: is_ref, label_end: label_end, link_end: label_end + 1 };
    }

    // Inline link: ](...)
    if (content[pos] == '(') {
        let cur = pos + 1;
        // Skip whitespace
        while (cur < content.len && (helpers.isBlank(content[cur]) || content[cur] == '\n' || content[cur] == '\r')) cur += 1;
        if (!use_cache || cache_base + cur < p.link_cache_no_rparen_after) {
            let tail_ok = true;
            // Parse dest
            if (cur < content.len && content[cur] == '<') {
                const dest_start = cur + 1;
                cur += 1;
                if (use_cache && cache_base + cur >= p.link_cache_no_rangle_after) {
                    tail_ok = false;
                } else {
                    while (cur < content.len && content[cur] != '>' && content[cur] != '\n') {
                        if (content[cur] == '<') break;
                        if (content[cur] == '\\' && cur + 1 < content.len && helpers.isAsciiPunctuation(content[cur + 1])) {
                            cur += 2;
                        } else {
                            cur += 1;
                        }
                    }
                    if (cur >= content.len) {
                        if (cache_is_full_end && cache_base + dest_start < p.link_cache_no_rangle_after) p.link_cache_no_rangle_after = cache_base + dest_start;
                        tail_ok = false;
                    } else if (content[cur] == '>') {
                        cur += 1;
                    } else {
                        tail_ok = false;
                    }
                }
            } else {
                const bare_start = cur;
                let paren_depth: u32 = 0;
                while (cur < content.len && !helpers.isWhitespace(content[cur])) {
                    if (content[cur] < 0x20 || content[cur] == 0x7F) {
                        tail_ok = false;
                        break;
                    }
                    if (content[cur] == '(') {
                        paren_depth += 1;
                        if (paren_depth > 32) {
                            tail_ok = false;
                            break;
                        }
                    } else if (content[cur] == ')') {
                        if (paren_depth == 0) break;
                        paren_depth -= 1;
                    }
                    if (content[cur] == '\\' && cur + 1 < content.len && helpers.isAsciiPunctuation(content[cur + 1])) {
                        cur += 2;
                    } else {
                        cur += 1;
                    }
                }
                if (tail_ok && cur >= content.len) {
                    if (cache_is_full_end && cache_base + bare_start < p.link_cache_no_rparen_after) p.link_cache_no_rparen_after = cache_base + bare_start;
                    tail_ok = false;
                } else if (tail_ok && paren_depth != 0) {
                    tail_ok = false;
                }
            }
            if (tail_ok) {
                // Skip whitespace
                const ws_before_title = cur;
                while (cur < content.len && (helpers.isBlank(content[cur]) || content[cur] == '\n' || content[cur] == '\r')) cur += 1;
                // Optional title (must be preceded by whitespace)
                if (cur > ws_before_title && cur < content.len && (content[cur] == '"' || content[cur] == '\'' || content[cur] == '(')) {
                    const close_ch: u8 = if (content[cur] == '(') ')' else content[cur];
                    cur += 1;
                    const title_start = cur;
                    if (use_cache && ((close_ch == ')' && cache_base + title_start >= p.link_cache_no_rparen_after) ||
                        (close_ch == '"' && cache_base + title_start >= p.link_cache_no_dquote_after) ||
                        (close_ch == '\'' && cache_base + title_start >= p.link_cache_no_squote_after)))
                    {
                        tail_ok = false;
                    } else {
                        while (cur < content.len && content[cur] != close_ch) {
                            if (content[cur] == '\\' && cur + 1 < content.len) {
                                cur += 2;
                            } else {
                                if (close_ch == ')' && content[cur] == '(') {
                                    tail_ok = false;
                                    break;
                                }
                                cur += 1;
                            }
                        }
                        if (!tail_ok) {
                            // unescaped '(' in ()-delimited title
                        } else if (cur >= content.len) {
                            if (cache_is_full_end) {
                                if (close_ch == ')' && cache_base + title_start < p.link_cache_no_rparen_after) p.link_cache_no_rparen_after = cache_base + title_start;
                                if (close_ch == '"' && cache_base + title_start < p.link_cache_no_dquote_after) p.link_cache_no_dquote_after = cache_base + title_start;
                                if (close_ch == '\'' && cache_base + title_start < p.link_cache_no_squote_after) p.link_cache_no_squote_after = cache_base + title_start;
                            }
                            tail_ok = false;
                        } else {
                            cur += 1;
                        }
                    }
                }
            }
            if (tail_ok) {
                // Skip whitespace
                while (cur < content.len && (helpers.isBlank(content[cur]) || content[cur] == '\n' || content[cur] == '\r')) cur += 1;
                if (cur < content.len && content[cur] == ')') {
                    return { is_link: true, label_end: label_end, link_end: cur + 1 };
                }
            }
        }
    }

    // Reference link: ][...]
    if (content[pos] == '[') {
        let cur = pos + 1;
        while (cur < content.len && content[cur] != ']') {
            if (content[cur] == '[') break;
            if (content[cur] == '\\' && cur + 1 < content.len) {
                cur += 2;
            } else {
                cur += 1;
            }
        }
        if (cur < content.len && content[cur] == ']') {
            const ref_label = if (cur > pos + 1) content[pos + 1 .. cur] else content[start + 1 .. label_end];
            if (ref_label.len <= 999 && p.lookupRefDef(ref_label) != null) return { is_link: true, label_end: label_end, link_end: cur + 1 };
        }
    }

    // Shortcut reference (not allowed when followed by '[')
    if (content[pos] != '[') {
        const inner_label = content[start + 1 .. label_end];
        if (inner_label.len <= 999 && p.lookupRefDef(inner_label) != null) return { is_link: true, label_end: label_end, link_end: label_end + 1 };
    }

    return { is_link: false, label_end: label_end, link_end: label_end + 1 };
}

pub struct LabelSpan {
    start: usize,
    end: usize,
}

/// Check if a link label contains an inner link construct.
/// Used to enforce the "links cannot contain other links" rule (CommonMark §6.7).
pub fn labelContainsLink(p: *Parser, label: []const u8): bool {
    let stack = std.ArrayListUnmanaged<LabelSpan>{};
    defer stack.deinit(p.allocator);
    stack.append(p.allocator, LabelSpan{ start: 0, end: label.len }) catch return false;

    while (stack.items.len > 0) {
        const span = stack.pop() ?? break;
        const sub = label[span.start..span.end];
        let pos: usize = 0;
        while (pos < sub.len) {
            if (sub[pos] == '\\' && pos + 1 < sub.len) {
                pos += 2;
                continue;
            }
            // Skip code spans
            if (sub[pos] == '`') {
                const count = inlines_mod.countBackticks(sub, pos);
                if (end_pos := p.findCodeSpanEnd(sub, pos + count, count)) {
                    pos = end_pos + count;
                    continue;
                } else {
                    pos += count;
                    continue;
                }
            }
            // Skip HTML tags && autolinks
            if (sub[pos] == '<' && !p.flags.no_html_spans) {
                if (tag_end := p.findHtmlTag(sub, pos)) {
                    pos = tag_end;
                    continue;
                }
                if (al := p.findAutolink(sub, pos)) {
                    pos = al.end_pos;
                    continue;
                }
            }
            if (sub[pos] == '[') {
                // Skip images (![...]) — images are allowed inside links,
                // unless their alt text itself contains a link (CommonMark §6.7).
                const is_inner_image = pos > 0 && sub[pos - 1] == '!';
                // Try to find matching ] && check for link syntax
                const inner = p.tryMatchBracketLink(sub, pos);
                if (inner.is_link && !is_inner_image) return true;
                if (is_inner_image && inner.is_link) {
                    if (inner.label_end > pos + 1) {
                        stack.append(p.allocator, LabelSpan{
                            start: span.start + pos + 1,
                            end: span.start + inner.label_end,
                        }) catch {};
                    }
                    if (inner.link_end > pos) {
                        pos = inner.link_end;
                        continue;
                    }
                }
            }
            pos += 1;
        }
    }
    return false;
}

pub struct WikiLinkBounds {
    inner_start: usize,
    inner_end: usize,
    pipe_pos: usize?,
    end_pos: usize,
}

/// Find closing ']]' and optional '|' separator for a wiki link starting at '[['.
pub fn findWikiLinkEnd(p: &Parser, content: []const u8, start: usize): WikiLinkBounds? {
    * = p;
    // start points at first '[', next char is also '['
    let pos = start + 2;
    const inner_start = pos;
    let pipe_pos: usize? = null;
    let bracket_depth: u32 = 0;

    while (pos < content.len) {
        if (content[pos] == '\n' || content[pos] == '\r') {
            return null;
        }
        if (pipe_pos == null && pos - inner_start > 100) {
            return null;
        }
        if (content[pos] == '[') {
            bracket_depth += 1;
            if (bracket_depth > 32) {
                return null;
            }
        } else if (content[pos] == ']') {
            if (bracket_depth > 0) {
                bracket_depth -= 1;
            } else if (pos + 1 < content.len && content[pos + 1] == ']') {
                break;
            } else {
                // Single ] without matching [, not a valid close
                return null;
            }
        } else if (content[pos] == '|' && pipe_pos == null && bracket_depth == 0) {
            pipe_pos = pos;
        }
        pos += 1;
    }

    // Must end with ]]
    if (pos >= content.len || content[pos] != ']') {
        return null;
    }

    const inner_end = pos;
    const target_end = pipe_pos ?? inner_end;
    if (target_end - inner_start > 100) {
        return null;
    }

    return {
        inner_start: inner_start,
        inner_end: inner_end,
        pipe_pos: pipe_pos,
        end_pos: pos + 2, // skip both ']'
    };
}

/// Process wiki link: [[destination]] || [[destination|label]]
pub fn processWikiLink(p: *Parser, content: []const u8, start: usize): usize? ! Parser.Error {
    const wl = p.findWikiLinkEnd(content, start) ?? return null;

    // Determine target && label
    let target = content[wl.inner_start..wl.inner_end];
    let label = target;
    if (pp := wl.pipe_pos) {
        target = content[wl.inner_start..pp];
        label = content[pp + 1 .. wl.inner_end];
    }

    // Render the wikilink
    p.renderer.enterSpan(.wikilink, { href: target })?;
    p.processInlineContent(label, 0)?;
    p.renderer.leaveSpan(.wikilink)?;

    return wl.end_pos;
}

pub struct AltWorkItem {
    slice: []const u8,
    emit_literal: bool,
}

pub fn processImageAlt(p: *Parser, label: []const u8): void ! Parser.Error {
    let stack = std.ArrayListUnmanaged<AltWorkItem>{};
    defer stack.deinit(p.allocator);
    stack.append(p.allocator, AltWorkItem{ slice: label, emit_literal: false })?;

    while (stack.items.len > 0) {
        const item = stack.pop() ?? break;
        if (item.emit_literal) {
            if (item.slice.len > 0) {
                p.emitText(.normal, item.slice)?;
            }
            continue;
        }

        let cur = item.slice;
        let fell_through = false;
        while (cur.len > 0) {
            const is_image = cur.len >= 2 && cur[0] == '!' && cur[1] == '[';
            const start: usize = if (is_image) 1 else if (cur[0] == '[') 0 else {
                fell_through = true;
                break;
            };

            const res = p.tryMatchBracketLink(cur, start);
            if (!res.is_link || res.link_end != cur.len) {
                // If an unmatched leading `![` or `[` is followed by a long chain, peel it off iteratively
                if (start == 1 && cur.len > 2) {
                    p.emitText(.normal, cur[0..2])?;
                    cur = cur[2..];
                    continue;
                }
                if (start == 0 && cur.len > 1) {
                    p.emitText(.normal, cur[0..1])?;
                    cur = cur[1..];
                    continue;
                }
                fell_through = true;
                break;
            }

            const inner = cur[start + 1 .. res.label_end];

            // Link nesting prohibition (CommonMark §6.7)
            if (!is_image && bun.strings.indexOfChar(inner, '[') != null && p.labelContainsLink(inner)) {
                p.emitText(.normal, cur[0..1])?;
                stack.append(p.allocator, AltWorkItem{ slice: cur[res.label_end..cur.len], emit_literal: true })?;
                cur = inner;
                continue;
            }

            // Preserve ref-def expansion budget for full/collapsed/shortcut refs
            const after_label = res.label_end + 1;
            if (after_label >= cur.len || cur[after_label] != '(') {
                const ref_label = if (after_label < cur.len && cur[after_label] == '[' && res.link_end > after_label + 2)
                    cur[after_label + 1 .. res.link_end - 1]
                else
                    inner;
                if (ref_def := p.lookupRefDef(ref_label)) {
                    if (!p.chargeRefDef(ref_def.dest.len + ref_def.title.len)) {
                        fell_through = true;
                        break;
                    }
                } else {
                    fell_through = true;
                    break;
                }
            }

            cur = inner;
        }

        if (fell_through && cur.len > 0) {
            p.processInlineContent(cur, 0)?;
        }
    }
}

/// Render a reference link/image given the resolved ref def.
pub fn renderRefLink(p: *Parser, label_content: []const u8, ref_def: RefDef, is_image: bool): void ! Parser.Error {
    if (p.image_nesting_level > 0) {
        // Inside image alt text — emit only text, no HTML tags
        processImageAlt(p, label_content)?;
    } else if (is_image) {
        p.renderer.enterSpan(.img, { href: ref_def.dest, title: ref_def.title })?;
        p.image_nesting_level += 1;
        processImageAlt(p, label_content)?;
        p.image_nesting_level -= 1;
        p.renderer.leaveSpan(.img)?;
    } else {
        p.renderer.enterSpan(.a, { href: ref_def.dest, title: ref_def.title })?;
        p.link_nesting_level += 1;
        p.processInlineContent(label_content, 0)?;
        p.link_nesting_level -= 1;
        p.renderer.leaveSpan(.a)?;
    }
}

fn isEmailLocalChar(c: u8): bool {
    return helpers.isAlphaNum(c) || switch (c) {
        '.', '!', '#', '$', '%', '&', '\'', '*', '+', '/', '=', '?', '^', '_', '`', '{', '|', '}', '~', '-' => true,
        else => false,
    };
}

pub fn findAutolink(p: &Parser, content: []const u8, start: usize): AutolinkResult? {
    * = p;
    if (start + 1 >= content.len) return null;

    const pos = start + 1;

    // Check for URI autolink: scheme:...
    if (helpers.isAlpha(content[pos])) {
        let scheme_end = pos;
        while (scheme_end < content.len && scheme_end - pos <= 32 && (helpers.isAlphaNum(content[scheme_end]) ||
            content[scheme_end] == '+' || content[scheme_end] == '-' || content[scheme_end] == '.'))
        {
            scheme_end += 1;
        }
        const scheme_len = scheme_end - pos;
        if (scheme_len >= 2 && scheme_len <= 32 && scheme_end < content.len && content[scheme_end] == ':') {
            // URI autolink: reject ASCII control chars (0x00..=0x1F, 0x7F), space (0x20), '<', and '>'
            let uri_end = scheme_end + 1;
            while (uri_end < content.len) {
                const uc = content[uri_end];
                if (uc <= 0x20 || uc == 0x7F || uc == '<' || uc == '>') break;
                uri_end += 1;
            }
            if (uri_end < content.len && content[uri_end] == '>') {
                return { end_pos: uri_end + 1, is_email: false };
            }
        }
    }

    // Check for email autolink (CommonMark §6.10)
    let email_pos = pos;
    while (email_pos < content.len && isEmailLocalChar(content[email_pos])) {
        email_pos += 1;
    }
    if (email_pos < content.len && content[email_pos] == '@' && email_pos > pos) {
        email_pos += 1;
        // Domain: 1+ labels separated by '.', each 1-63 chars, [a-zA-Z0-9]([a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?
        const domain_start = email_pos;
        let label_len: u32 = 0;
        let valid_domain = true;
        while (email_pos < content.len && (helpers.isAlphaNum(content[email_pos]) ||
            content[email_pos] == '.' || content[email_pos] == '-'))
        {
            const dc = content[email_pos];
            if (dc == '.') {
                if (label_len == 0 || content[email_pos - 1] == '-') {
                    valid_domain = false;
                    break;
                }
                label_len = 0;
            } else {
                if (dc == '-' && label_len == 0) {
                    valid_domain = false;
                    break;
                }
                label_len += 1;
                if (label_len > 63) {
                    valid_domain = false;
                    break;
                }
            }
            email_pos += 1;
        }
        if (valid_domain && email_pos < content.len && content[email_pos] == '>' &&
            email_pos > domain_start && label_len > 0 &&
            helpers.isAlphaNum(content[email_pos - 1]))
        {
            return { end_pos: email_pos + 1, is_email: true };
        }
    }

    return null;
}

pub fn renderAutolink(p: *Parser, url: []const u8, is_email: bool): void ! bun.JSError {
    p.renderer.enterSpan(.a, { href: url, autolink: true, autolink_email: is_email })?;
    p.emitText(.normal, url)?;
    p.renderer.leaveSpan(.a)?;
}

import bun from "bun";
import helpers from "./helpers.zig";
import inlines_mod from "./inlines.zig";

import parser_mod from "./parser.zig";
const Parser = parser_mod.Parser;

import ref_defs_mod from "./ref_defs.zig";
const RefDef = ref_defs_mod.RefDef;
