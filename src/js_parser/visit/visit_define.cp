// Source: bun-v1.5.0 src/js_parser/visit/visit_define.rs | Eco: decouple

import defines_mod from "../defines.cp";

const Define = defines_mod.Define;
const DefineData = defines_mod.DefineData;
const DefineExpr = defines_mod.DefineExpr;
const DotDefine = defines_mod.DotDefine;

pub enum UsedAs: u8 {
    Value,
    Object,
    CallTarget,
    DeleteTarget,
    AssignTarget,

    fn isAssigned(): bool { return _ == .AssignTarget; }
}

pub enum SubstitutedKind: u8 { None, PropertyAccess, Other }

pub enum OptionalChainKind: u8 { Start, Continuation }

pub enum ExprKind: u8 {
    Identifier,
    Dot,
    Index,
    This,
    ImportMeta,
    ImportIdentifier,
    CommonjsExportIdentifier,
    SpecialModuleExports,
    SpecialHotDisabled,
    Undefined,
    Null,
    Number,
    Binary,
    ArrowNoop,
    Other,
}

/// Substituting a constant into an assignment target (`"x = 1" => "0 = 1"`) is a syntax error.
pub fn defineValueCanBeUsedInAssignTarget(kind: ExprKind): bool {
    return switch (kind) {
        .Identifier, .Dot, .ImportIdentifier, .CommonjsExportIdentifier, .SpecialModuleExports => true,
        else => false,
    };
}

pub struct ChainSegment {
    kind: ExprKind,
    name: []const u8,
    is_optional: bool = false,
    is_unbound: bool = false,
    is_inside_with: bool = false,
}

pub struct MatchContext {
    is_this_nested: bool = false,
    is_strict_mode: bool = false,
    is_esm_bundle: bool = false,
    is_global_this_shadowed: bool = false,
    warns_about_weird_code: bool = false,
    minify_identifiers: bool = false,
    dead_code_elimination: bool = false,
}

/// Checks whether a dot/index expression chain (ordered outermost-last) matches `define`.
pub fn isDotOrIndexDefineMatch(
    segments: []const ChainSegment,
    define: DotDefine,
    used_as: UsedAs,
    ctx: MatchContext,
): bool {
    if (segments.len == 0) return false;
    const only_plain_dot = used_as == .DeleteTarget
        || (define.data.flags & defines_mod.FLAG_ONLY_MATCHES_PLAIN_DOT) != 0;
    const last_seg = segments[segments.len - 1];
    if (only_plain_dot && last_seg.kind != .Dot) return false;

    const parts = define.parts.slice();
    let seg_idx = segments.len;
    let part_idx = parts.len;

    while (seg_idx > 0 && part_idx > 0) {
        seg_idx -= 1;
        const seg = segments[seg_idx];
        if (only_plain_dot && seg.is_optional) return false;

        switch (seg.kind) {
            .Dot, .Index => {
                part_idx -= 1;
                if (!std.mem.eql(u8, seg.name, parts[part_idx].slice())) return false;
            },
            .This => {
                return seg_idx == 0
                    && part_idx == 1
                    && std.mem.eql(u8, parts[0].slice(), "this")
                    && !ctx.is_this_nested;
            },
            .ImportMeta => {
                return seg_idx == 0
                    && part_idx == 2
                    && std.mem.eql(u8, parts[0].slice(), "import")
                    && std.mem.eql(u8, parts[1].slice(), "meta");
            },
            .Identifier => {
                return seg_idx == 0
                    && part_idx == 1
                    && std.mem.eql(u8, seg.name, parts[0].slice())
                    && !seg.is_inside_with
                    && seg.is_unbound;
            },
            else => return false,
        }
    }
    return false;
}

/// Finds the first matching `DotDefine` index in `define` for `segments` ending in `tail_name`.
pub fn findDotDefineIndex(
    define: Define,
    segments: []const ChainSegment,
    tail_name: []const u8,
    used_as: UsedAs,
    ctx: MatchContext,
): usize? {
    if (!define.mayHaveDot(tail_name)) return null;
    const dots = define.dotSlice();
    let i: usize = 0;
    while (i < dots.len) : (i += 1) {
        if (std.mem.eql(u8, dots[i].tail.slice(), tail_name)) {
            if (isDotOrIndexDefineMatch(segments, dots[i], used_as, ctx)) return i;
        }
    }
    return null;
}

pub enum SubstituteOutcome: u8 {
    Replaced,
    ReplacedWithDeleteZero,
    ReplacedWithGlobalThisProp,
    RejectedAssignTarget,
    WarnAndRejectAssignTarget,
}

/// Determines how a matched define expression should substitute `e` under `used_as`.
pub fn planDefineSubstitution(
    value: DefineExpr,
    flags: u8,
    used_as: UsedAs,
    ctx: MatchContext,
): SubstituteOutcome {
    if (used_as == .DeleteTarget) {
        switch (value) {
            .Parts parts => {
                if (parts.len() > 1) return .Replaced;
                if (ctx.is_global_this_shadowed) {
                    const is_strict = ctx.is_strict_mode || ctx.is_esm_bundle;
                    return if (!is_strict) .Replaced else .ReplacedWithDeleteZero;
                }
                return .ReplacedWithGlobalThisProp;
            },
            else => return .ReplacedWithDeleteZero,
        }
    }

    const result_kind: ExprKind = switch (value) {
        .Constant => .Number,
        .Injected => .Other,
        .Parts parts => if (parts.len() > 1) .Dot else .Identifier,
    };
    if (used_as.isAssigned() && !defineValueCanBeUsedInAssignTarget(result_kind)) {
        if ((flags & defines_mod.FLAG_ONLY_MATCHES_PLAIN_DOT) == 0 && ctx.warns_about_weird_code) {
            return .WarnAndRejectAssignTarget;
        }
        return .RejectedAssignTarget;
    }
    return .Replaced;
}

/// `"console.log.bind(console)" => "(() => {}).bind(console)"`.
pub fn bindDroppedFunctionKind(used_as: UsedAs, current_kind: ExprKind): ExprKind {
    if (used_as == .CallTarget) return .ArrowNoop;
    return current_kind;
}

/// Determines the `UsedAs` context for the prefix segment of a define parts chain.
pub fn useBeforeRemaining(remaining_len: usize, outer_used_as: UsedAs): UsedAs {
    if (remaining_len == 0) return outer_used_as;
    if (remaining_len == 1 && outer_used_as == .DeleteTarget) return .Value;
    return .Object;
}

pub enum PartsHeadKind: u8 {
    EmptyUndefined,
    NaN,
    Infinity,
    Null,
    Undefined,
    This,
    ImportMeta,
    Identifier,
}

pub struct PartsHeadPlan {
    kind: PartsHeadKind,
    consumed: usize,
}

/// Classifies the head of a `DefineExpr.Parts` chain (`NaN`, `Infinity`, `null`, `undefined`,
/// `this`, `import.meta`, or a normal identifier).
pub fn classifyDefinePartsHead(parts: []const []const u8): PartsHeadPlan {
    if (parts.len == 0) return PartsHeadPlan{ kind: .EmptyUndefined, consumed: 0 };
    const first = parts[0];
    if (std.mem.eql(u8, first, "NaN")) return PartsHeadPlan{ kind: .NaN, consumed: 1 };
    if (std.mem.eql(u8, first, "Infinity")) return PartsHeadPlan{ kind: .Infinity, consumed: 1 };
    if (std.mem.eql(u8, first, "null")) return PartsHeadPlan{ kind: .Null, consumed: 1 };
    if (std.mem.eql(u8, first, "undefined")) return PartsHeadPlan{ kind: .Undefined, consumed: 1 };
    if (std.mem.eql(u8, first, "this")) return PartsHeadPlan{ kind: .This, consumed: 1 };
    if (parts.len >= 2 && std.mem.eql(u8, first, "import") && std.mem.eql(u8, parts[1], "meta")) {
        return PartsHeadPlan{ kind: .ImportMeta, consumed: 2 };
    }
    return PartsHeadPlan{ kind: .Identifier, consumed: 1 };
}

/// `".c"` in `"a?.b.c"` is not part of a chain once `"a?.b"` is substituted.
pub fn endSubstitutedOptionalChain(
    chain: *OptionalChainKind?,
    target_is_optional_chain: bool,
    target_kind: ExprKind,
    substituted: *SubstitutedKind,
) {
    const is_substituted = substituted.* == .PropertyAccess;
    substituted.* = .None;
    if (c := chain.*) {
        if (c == .Continuation
            && !target_is_optional_chain
            && (is_substituted || (target_kind != .Undefined && target_kind != .Binary)))
        {
            chain.* = null;
        }
    }
}
