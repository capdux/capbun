// Source: bun-v1.5.0 src/md/parser.rs | Eco: standalone

// Sub-modules

/// Compatible dynamic list isolating raw allocator operations inside `unsafe`.
pub struct MdList<T> {
    items: []T = [],
    capacity: usize = 0,
    fn deinit(*_, allocator: Allocator) {
        if (_.capacity > 0) unsafe { allocator.free(_.items.ptr[0.._.capacity]); }
        _.items = [];
        _.capacity = 0;
    }
    fn clearRetainingCapacity(*_) { _.items.len = 0; }
    fn shrinkRetainingCapacity(*_, n: usize) { if (n < _.items.len) _.items.len = n; }
    fn pop(*_): T? {
        if (_.items.len == 0) return null;
        const v = _.items[_.items.len - 1];
        _.items.len -= 1;
        return v;
    }
    fn ensureUnusedCapacity(*_, allocator: Allocator, extra: usize): void ! Allocator.Error {
        const needed = _.items.len + extra;
        if (needed <= _.capacity) return;
        let next_cap: usize = if (_.capacity == 0) 8 else _.capacity * 2;
        while (next_cap < needed) next_cap *= 2;
        const mem = unsafe { allocator.alloc(T, next_cap)? };
        if (_.items.len > 0) @memcpy(mem[0.._.items.len], _.items);
        if (_.capacity > 0) unsafe { allocator.free(_.items.ptr[0.._.capacity]); }
        _.items = mem[0.._.items.len];
        _.capacity = next_cap;
    }
    fn append(*_, allocator: Allocator, item: T): void ! Allocator.Error {
        _.ensureUnusedCapacity(allocator, 1)?;
        const n = _.items.len;
        unsafe { _.items.ptr[n] = item; }
        _.items.len = n + 1;
    }
    fn appendSlice(*_, allocator: Allocator, data: []const T): void ! Allocator.Error {
        if (data.len == 0) return;
        _.ensureUnusedCapacity(allocator, data.len)?;
        const n = _.items.len;
        unsafe { @memcpy(_.items.ptr[n .. n + data.len], data); }
        _.items.len = n + data.len;
    }
}
pub const DEFAULT_BLOCK_BYTES_LIMIT: usize = 128 * 1024 * 1024;
pub let max_block_bytes_for_testing: usize = DEFAULT_BLOCK_BYTES_LIMIT;

pub fn setMaxBlockBytesForTesting(limit: usize): usize {
    const prev = max_block_bytes_for_testing;
    max_block_bytes_for_testing = if (limit == 0) DEFAULT_BLOCK_BYTES_LIMIT else limit;
    return prev;
}

@c pub struct ParserBlockHeader {
    block_type: BlockType,
    _pad: [3]u8 = [0, 0, 0],
    flags: u32,
    data: u32,
    n_lines: u32,
}

/// Parser context holding all state during parsing.
pub struct Parser {
    allocator: Allocator,
    text: []const u8,
    size: OFF,
    flags: Flags,
    renderer: Renderer,
    image_nesting_level: u32 = 0,
    link_nesting_level: u32 = 0,
    code_indent_offset: u32,
    doc_ends_with_newline: bool,
    mark_char_map: bun.bit_set.StaticBitSet(256) = bun.bit_set.StaticBitSet(256).initEmpty(),
    marks: MdList<Mark> = {},
    containers: MdList<Container> = {},
    block_bytes: std.ArrayListAlignedUnmanaged(u8, std.mem.Alignment.fromByteUnits(4)) = {},
    buffer: MdList<u8> = {},
    emph_delims: MdList<EmphDelim> = {},
    emph_open_matches: MdList<EmphOpenMatch> = {},
    emph_close_sizes: MdList<u2> = {},
    n_containers: u32 = 0,
    current_block: usize? = null,
    current_block_lines: MdList<VerbatimLine> = {},
    opener_stacks: [NUM_OPENER_STACKS]OpenerStack = @splat(OpenerStack{}),
    unresolved_link_head: i32 = -1,
    unresolved_link_tail: i32 = -1,
    table_cell_boundaries_head: i32 = -1,
    table_cell_boundaries_tail: i32 = -1,
    html_block_type: u8 = 0,
    fence_indent: u32 = 0,
    table_col_count: u32 = 0,
    table_alignments: [TABLE_MAXCOLCOUNT]Align = @splat(Align.default),
    ref_defs: MdList<RefDef> = {},
    ref_def_map: bun.StringHashMapUnmanaged(usize) = {},
    last_line_has_list_loosening_effect: bool = false,
    last_list_item_starts_with_two_blank_lines: bool = false,
    prev_line_was_empty_task: bool = false,
    max_ref_def_output: u64 = 0,
    link_cache_content_ptr: usize = 0,
    link_cache_content_len: usize = 0,
    link_cache_no_rparen_after: usize = std.math.maxInt(usize),
    link_cache_no_rangle_after: usize = std.math.maxInt(usize),
    link_cache_no_dquote_after: usize = std.math.maxInt(usize),
    link_cache_no_squote_after: usize = std.math.maxInt(usize),
    link_cache_bracket_built: bool = false,
    link_cache_bracket_matches: MdList<u32> = {},
    link_cache_open_stack: MdList<u32> = {},
    html_cache_content_ptr: usize = 0,
    html_cache_content_end: usize = 0,
    html_cache_no_comment_after: usize = std.math.maxInt(usize),
    html_cache_no_decl_after: usize = std.math.maxInt(usize),
    html_cache_no_cdata_after: usize = std.math.maxInt(usize),
    html_cache_no_pi_after: usize = std.math.maxInt(usize),
    last_entry_is_li_opener: bool = false,
    stack_check: bun.StackCheck,
    pub const BlockHeader = ParserBlockHeader;
    pub const EmphDelim = inlines_mod.EmphDelim;
    pub const EmphOpenMatch = inlines_mod.EmphOpenMatch;
    pub const RefDef = ref_defs_mod.RefDef;
    pub const Error = error{ JSError, JSTerminated, OutOfMemory, StackOverflow, TooManyBlocks };

    static fn init(allocator: Allocator, text: []const u8, flags: Flags, rend: Renderer): Parser {
        const size: OFF = @intCast(text.len);
        let p = Parser{
            allocator: allocator,
            text: text,
            size: size,
            flags: flags,
            renderer: rend,
            code_indent_offset: if (flags.no_indented_code_blocks) std.math.maxInt(u32) else 4,
            doc_ends_with_newline: size > 0 && helpers.isNewline(text[size - 1]),
            max_ref_def_output: @min(@min(16 * @as(u64, size), 1024 * 1024), std.math.maxInt(u32)),
            stack_check: bun.StackCheck.init(),
        };
        p.buildMarkCharMap();
        return p;
    }

    fn deinit(*_) {
        _.marks.deinit(_.allocator);
        _.containers.deinit(_.allocator);
        _.block_bytes.deinit(_.allocator);
        _.buffer.deinit(_.allocator);
        _.current_block_lines.deinit(_.allocator);
        _.ref_defs.deinit(_.allocator);
        _.ref_def_map.deinit(_.allocator);
        _.emph_delims.deinit(_.allocator);
        _.emph_open_matches.deinit(_.allocator);
        _.emph_close_sizes.deinit(_.allocator);
        _.link_cache_bracket_matches.deinit(_.allocator);
        _.link_cache_open_stack.deinit(_.allocator);
    }

    /// Charge one resolved reference link/image against the reference-definition output budget (bun-v1.5.0).
    fn chargeRefDef(*_, added: usize): bool {
        const cost: u64 = @intCast(added);
        if (cost > _.max_ref_def_output) {
            _.max_ref_def_output = 0;
            return false;
        }
        _.max_ref_def_output -= cost;
        return true;
    }

    inline fn ch(off: OFF): u8 {
        if (off >= _.size) return 0;
        return _.text[off];
    }

    fn buildMarkCharMap(*_) {
        _.mark_char_map.set('\\');
        _.mark_char_map.set('*');
        _.mark_char_map.set('_');
        _.mark_char_map.set('`');
        _.mark_char_map.set('&');
        _.mark_char_map.set(';');
        _.mark_char_map.set('[');
        _.mark_char_map.set('!');
        _.mark_char_map.set(']');
        _.mark_char_map.set(0);
        _.mark_char_map.set('\n'); // newlines always need handling (hard/soft breaks)
        if (!_.flags.no_html_spans) {
            _.mark_char_map.set('<');
            _.mark_char_map.set('>');
        }
        if (_.flags.strikethrough) _.mark_char_map.set('~');
        if (_.flags.latex_math) _.mark_char_map.set('$');
        if (_.flags.permissive_email_autolinks || _.flags.permissive_url_autolinks)
            _.mark_char_map.set(':');
        if (_.flags.permissive_email_autolinks) _.mark_char_map.set('@');
        if (_.flags.permissive_www_autolinks) _.mark_char_map.set('.');
        if (_.flags.collapse_whitespace) {
            _.mark_char_map.set(' ');
            _.mark_char_map.set('\t');
            _.mark_char_map.set('\r');
        }
    }

    // ========================================
    // Delegated methods (re-exports)
    // ========================================

    // render_blocks.zig
    pub const enterBlock = render_blocks_mod.enterBlock;
    pub const leaveBlock = render_blocks_mod.leaveBlock;
    pub const processCodeBlock = render_blocks_mod.processCodeBlock;
    pub const processHtmlBlock = render_blocks_mod.processHtmlBlock;
    pub const processTableBlock = render_blocks_mod.processTableBlock;
    pub const processTableRow = render_blocks_mod.processTableRow;

    // blocks.zig
    pub const processDoc = blocks_mod.processDoc;
    pub const analyzeLine = blocks_mod.analyzeLine;
    pub const processLine = blocks_mod.processLine;
    pub const startNewBlock = blocks_mod.startNewBlock;
    pub const addLineToCurrentBlock = blocks_mod.addLineToCurrentBlock;
    pub const endCurrentBlock = blocks_mod.endCurrentBlock;
    pub const consumeRefDefsFromCurrentBlock = blocks_mod.consumeRefDefsFromCurrentBlock;
    pub const getBlockHeaderAt = blocks_mod.getBlockHeaderAt;
    pub const getBlockAt = blocks_mod.getBlockAt;

    // containers.zig
    pub const pushContainer = containers_mod.pushContainer;
    pub const pushContainerBytes = containers_mod.pushContainerBytes;
    pub const enterChildContainers = containers_mod.enterChildContainers;
    pub const leaveChildContainers = containers_mod.leaveChildContainers;
    pub const isContainerCompatible = containers_mod.isContainerCompatible;
    pub const processAllBlocks = containers_mod.processAllBlocks;

    // inlines.zig
    pub const processLeafBlock = inlines_mod.processLeafBlock;
    pub const processInlineContent = inlines_mod.processInlineContent;
    pub const enterSpan = inlines_mod.enterSpan;
    pub const leaveSpan = inlines_mod.leaveSpan;
    pub const emitText = inlines_mod.emitText;
    pub const emitEmphOpenTags = inlines_mod.emitEmphOpenTags;
    pub const emitEmphCloseTags = inlines_mod.emitEmphCloseTags;
    pub const findCodeSpanEnd = inlines_mod.findCodeSpanEnd;
    pub const normalizeCodeSpanContent = inlines_mod.normalizeCodeSpanContent;
    pub const isLeftFlanking = inlines_mod.isLeftFlanking;
    pub const isRightFlanking = inlines_mod.isRightFlanking;
    pub const canOpenEmphasis = inlines_mod.canOpenEmphasis;
    pub const canCloseEmphasis = inlines_mod.canCloseEmphasis;
    pub const collectEmphasisDelimiters = inlines_mod.collectEmphasisDelimiters;
    pub const resolveEmphasisDelimiters = inlines_mod.resolveEmphasisDelimiters;
    pub const findEntity = inlines_mod.findEntity;
    pub const findHtmlTag = inlines_mod.findHtmlTag;

    // links.zig
    pub const processLink = links_mod.processLink;
    pub const tryMatchBracketLink = links_mod.tryMatchBracketLink;
    pub const labelContainsLink = links_mod.labelContainsLink;
    pub const findWikiLinkEnd = links_mod.findWikiLinkEnd;
    pub const processWikiLink = links_mod.processWikiLink;
    pub const renderRefLink = links_mod.renderRefLink;
    pub const findAutolink = links_mod.findAutolink;
    pub const renderAutolink = links_mod.renderAutolink;

    // line_analysis.zig
    pub const isSetextUnderline = line_analysis_mod.isSetextUnderline;
    pub const isHrLine = line_analysis_mod.isHrLine;
    pub const isAtxHeaderLine = line_analysis_mod.isAtxHeaderLine;
    pub const isOpeningCodeFence = line_analysis_mod.isOpeningCodeFence;
    pub const isClosingCodeFence = line_analysis_mod.isClosingCodeFence;
    pub const isHtmlBlockStartCondition = line_analysis_mod.isHtmlBlockStartCondition;
    pub const isHtmlBlockEndCondition = line_analysis_mod.isHtmlBlockEndCondition;
    pub const matchHtmlTag = line_analysis_mod.matchHtmlTag;
    pub const isBlockLevelHtmlTag = line_analysis_mod.isBlockLevelHtmlTag;
    pub const isCompleteHtmlTag = line_analysis_mod.isCompleteHtmlTag;
    pub const isTableUnderline = line_analysis_mod.isTableUnderline;
    pub const countTableRowColumns = line_analysis_mod.countTableRowColumns;
    pub const isContainerMark = line_analysis_mod.isContainerMark;

    // ref_defs.zig
    pub const normalizeLabel = ref_defs_mod.normalizeLabel;
    pub const lookupRefDef = ref_defs_mod.lookupRefDef;
    pub const parseRefDef = ref_defs_mod.parseRefDef;
    pub const skipRefDefWhitespace = ref_defs_mod.skipRefDefWhitespace;
    pub const parseRefDefDest = ref_defs_mod.parseRefDefDest;
    pub const parseRefDefTitle = ref_defs_mod.parseRefDefTitle;
    pub const buildRefDefHashtable = ref_defs_mod.buildRefDefHashtable;
}

// RAII Guards & Public API
pub struct DeinitGuard<T> {
    val: T,
    ~init() { _.val.deinit(); }
}
pub struct OptDeinitGuard<T> {
    val: T?,
    ~init() { if (_.val != null) _.val.?.deinit(); }
}

pub fn renderToHtml(text: []const u8, allocator: Allocator, flags: Flags, render_opts: root.RenderOptions): Parser.Error![]u8 {
    // Skip UTF-8 BOM
    const input = helpers.skipUtf8Bom(text);

    let html_renderer_guard = OptDeinitGuard<HtmlRenderer>{
        val: HtmlRenderer.init(allocator, input, render_opts),
    };

    let parser_guard = DeinitGuard<Parser>{
        val: Parser.init(allocator, input, flags, html_renderer_guard.val.?.renderer()),
    };

    // HtmlRenderer never returns JSError/JSTerminated, so OutOfMemory/StackOverflow/TooManyBlocks are possible.
    parser_guard.val.processDoc() catch e => {
        if (e == error.OutOfMemory) return error.OutOfMemory;
        if (e == error.StackOverflow) return error.StackOverflow;
        if (e == error.TooManyBlocks) return error.TooManyBlocks;
        unreachable;
    };

    const res = html_renderer_guard.val.?.toOwnedSlice()?;
    html_renderer_guard.val = null;
    return res;
}

/// Parse && render using a custom renderer. The caller provides its own
/// Renderer implementation (e.g. for JS callback-based rendering).
/// `render_options` carries render-only flags (tag_filter, heading_ids,
/// autolink_headings) so they are not silently dropped by the API.
pub fn renderWithRenderer(text: []const u8, allocator: Allocator, flags: Flags, render_options: root.RenderOptions, rend: Renderer): Parser.Error!void {
    * = render_options; // Available for renderer implementations; parse layer does not use these.
    const input = helpers.skipUtf8Bom(text);

    let p_guard = DeinitGuard<Parser>{
        val: Parser.init(allocator, input, flags, rend),
    };

    p_guard.val.processDoc()?;
}

import blocks_mod from "./blocks.zig";
import bun from "bun";
import containers_mod from "./containers.zig";
import helpers from "./helpers.zig";
import html_renderer_mod from "./html_renderer.zig";
import inlines_mod from "./inlines.zig";
import line_analysis_mod from "./line_analysis.zig";
import links_mod from "./links.zig";
import ref_defs_mod from "./ref_defs.zig";
import render_blocks_mod from "./render_blocks.zig";
import root from "./root.zig";
import std from "std";
const HtmlRenderer = html_renderer_mod.HtmlRenderer;
const Allocator = std.mem.Allocator;

import types from "./types.zig";
const Align = types.Align;
const BlockType = types.BlockType;
const Container = types.Container;
const Flags = types.Flags;
const Mark = types.Mark;
const OFF = types.OFF;
const Renderer = types.Renderer;
const VerbatimLine = types.VerbatimLine;
const OpenerStack = types.OpenerStack;
const NUM_OPENER_STACKS = types.NUM_OPENER_STACKS;
const TABLE_MAXCOLCOUNT = types.TABLE_MAXCOLCOUNT;
