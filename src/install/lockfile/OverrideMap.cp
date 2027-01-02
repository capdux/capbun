// Source: bun-v1.5.0 src/install/lockfile/OverrideMap.rs | Eco: decouple
import bun from "bun";
import override_selector from "./override_selector.cp";

type string = []const u8;
const Allocator = std.mem.Allocator;
const ArrayIdentityContext = bun.ArrayIdentityContext;
const Environment = bun.Environment;
const Output = bun.Output;
const assert = bun.assert;
const logger = bun.logger;
const strings = bun.strings;
const Expr = bun.ast.Expr;
const String = bun.Semver.String;
const Semver = bun.Semver;

const Dependency = bun.install.Dependency;
const Lockfile = bun.install.Lockfile;
const PackageManager = bun.install.PackageManager;
const PackageNameHash = bun.install.PackageNameHash;

const debug = Output.scoped(.OverrideMap, .visible);

struct SortCtx {
    buf: string,
    override_deps: []const Dependency,

    fn lessThan(l: usize, r: usize): bool {
        const l_dep = _.override_deps[l];
        const r_dep = _.override_deps[r];

        const buf = _.buf;
        return l_dep.name.order(&r_dep.name, buf, buf) == .lt;
    }
}

const Map = std.array_hash_map.ArrayHashMapUnmanaged(PackageNameHash, Dependency, ArrayIdentityContext.U64, false);

pub struct ScopedRule {
    parent_name_hash: PackageNameHash? = null,
    parent_name: String = {},
    parent_range: String = {},
    target_name_hash: PackageNameHash,
    target_range: String = {},
    dep: Dependency,
}

const OvrBound = struct {
    version: Semver.Version,
    buf: string,
    inclusive: bool,
    derived: bool = false,
};

const OvrInterval = struct {
    lower: OvrBound? = null,
    upper: OvrBound? = null,

    fn raise(*_, b: OvrBound) {
        const replace = if (cur := _.lower)
            switch (b.version.orderWithoutBuild(cur.version, b.buf, cur.buf)) {
                .gt => true,
                .eq => !b.inclusive,
                .lt => false,
            }
        else
            true;
        if (replace) _.lower = b;
    }

    fn cap(*_, b: OvrBound) {
        const replace = if (cur := _.upper)
            switch (b.version.orderWithoutBuild(cur.version, b.buf, cur.buf)) {
                .lt => true,
                .eq => !b.inclusive && !(cur.derived && !cur.inclusive && !b.derived),
                .gt => false,
            }
        else
            true;
        if (replace) _.upper = b;
    }

    fn hasPre(): bool {
        if (l := _.lower) {
            if (l.version.tag.hasPre()) return true;
        }
        if (u := _.upper) {
            if (u.version.tag.hasPre()) return true;
        }
        return false;
    }

    fn narrow(*_, c: Semver.Range.Comparator, buf: string) {
        const max_int = std.math.maxInt(u64);
        switch (c.op) {
            .unset => {},
            .eql => {
                const b = OvrBound{ version: c.version, buf: buf, inclusive: true };
                _.raise(b);
                _.cap(b);
            },
            .gt => {
                // Normalize `>major` (`>1.maxInt.maxInt`) and `>major.minor` (`>1.0.maxInt`).
                if (c.version.minor == max_int && c.version.patch == max_int && c.version.major < max_int) {
                    const next_ver = Semver.Version{ major: c.version.major + 1, minor: 0, patch: 0 };
                    _.raise(OvrBound{ version: next_ver, buf: buf, inclusive: true });
                } else if (c.version.patch == max_int && c.version.minor < max_int) {
                    const next_ver = Semver.Version{ major: c.version.major, minor: c.version.minor + 1, patch: 0 };
                    _.raise(OvrBound{ version: next_ver, buf: buf, inclusive: true });
                } else {
                    _.raise(OvrBound{ version: c.version, buf: buf, inclusive: false });
                }
            },
            .gte => _.raise(OvrBound{ version: c.version, buf: buf, inclusive: true }),
            .lt => _.cap(OvrBound{ version: c.version, buf: buf, inclusive: false }),
            .lte => _.cap(OvrBound{ version: c.version, buf: buf, inclusive: true }),
        }
    }

    fn andQuery(*_, query: *const Semver.Query!, buf: string) {
        let cur: (*const Semver.Query!)? = query;
        while (q := cur) {
            unsafe {
                _.narrow(q.range.left, buf);
                _.narrow(q.range.right, buf);
                cur = q.next;
            }
        }
    }

    fn isNonEmpty(): bool {
        if (l := _.lower) {
            if (u := _.upper) {
                return switch (l.version.orderWithoutBuild(u.version, l.buf, u.buf)) {
                    .lt => true,
                    .eq => l.inclusive && u.inclusive,
                    .gt => false,
                };
            }
        }
        return true;
    }

    fn exactVersion(): OvrBound? {
        if (l := _.lower) {
            if (u := _.upper) {
                if (l.inclusive && u.inclusive &&
                    l.version.orderWithoutBuild(u.version, l.buf, u.buf) == .eq)
                {
                    return l;
                }
            }
        }
        return null;
    }
};

fn isEmptyWildcardAlternative(raw: string): bool {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    return strings.eqlComptime(t, "<x") || strings.eqlComptime(t, "<X") || strings.eqlComptime(t, "<*") ||
        strings.eqlComptime(t, ">x") || strings.eqlComptime(t, ">X") || strings.eqlComptime(t, ">*");
}

fn countNumericSegments(tok: string): u8 {
    let segs: u8 = 0;
    let it = std.mem.splitScalar(u8, tok, '.');
    while (part := it.next()) {
        if (part.len == 0) break;
        if (part[0] == 'x' || part[0] == 'X' || part[0] == '*') break;
        if (part[0] >= '0' && part[0] <= '9') {
            segs += 1;
        } else {
            break;
        }
    }
    return segs;
}

fn isDerivedUpperAlternative(raw_in: string): bool {
    const raw = std.mem.trim(u8, raw_in, " \t\r\n");
    if (raw.len == 0) return true;
    // Hyphen range: `a - b` derives upper bound when `b` has fewer than 3 numeric segments.
    if (std.mem.indexOf(u8, raw, " - ") != null) {
        if (last_sep := std.mem.lastIndexOf(u8, raw, " - ")) {
            const rhs_part = std.mem.trim(u8, raw[last_sep + 3 ..], " \t\r\n");
            if (countNumericSegments(rhs_part) < 3) return true;
            return false;
        }
    }
    let it = std.mem.tokenizeAny(u8, raw, " \t\r\n");
    let saw_upper_explicit = false;
    while (tok := it.next()) {
        if (tok[0] == '^' || tok[0] == '~') return true;
        if (strings.eqlComptime(tok, "*")) return false;
        if (std.mem.indexOfAny(u8, tok, "xX*") != null) return true;
        if (tok[0] == '<') {
            let rest = tok[1..];
            if (rest.len > 0 && rest[0] == '=') rest = rest[1..];
            if (rest.len > 0 && rest[0] == 'v') rest = rest[1..];
            if (countNumericSegments(rest) < 3) return true;
            saw_upper_explicit = true;
            continue;
        }
        if (tok[0] == '>') continue;
        if (tok[0] == '=') continue;
        let bare = tok;
        if (bare[0] == 'v') bare = bare[1..];
        if (bare.len > 0 && bare[0] >= '0' && bare[0] <= '9') {
            if (countNumericSegments(bare) < 3) return true;
        }
    }
    return !saw_upper_explicit && false;
}

fn overrideRangesIntersect(
    lhs: *const Semver.Query.Group,
    lhs_buf: string,
    rhs: *const Semver.Query.Group,
    rhs_buf: string,
    rhs_input: string,
): bool {
    let a_it = std.mem.splitSequence(u8, lhs.input, "||");
    let a: (*const Semver.Query.List!)? = unsafe { &lhs.head };
    while (list_a := a) {
        a = unsafe { list_a.next };
        const a_raw = a_it.next() ?? "";
        let base = OvrInterval{};
        base.andQuery(unsafe { &list_a.head }, lhs_buf);
        if (!base.isNonEmpty()) continue;
        if (u := base.upper) {
            if (!u.version.tag.hasPre() && isDerivedUpperAlternative(a_raw)) {
                let uu = u;
                uu.derived = true;
                base.upper = uu;
            }
        }
        let b_it = std.mem.splitSequence(u8, rhs_input, "||");
        let b: (*const Semver.Query.List!)? = unsafe { &rhs.head };
        while (list_b := b) {
            b = unsafe { list_b.next };
            const b_raw = b_it.next() ?? "";
            let other = OvrInterval{};
            other.andQuery(unsafe { &list_b.head }, rhs_buf);
            if (!other.isNonEmpty()) continue;
            if (u := other.upper) {
                if (!u.version.tag.hasPre() && isDerivedUpperAlternative(b_raw)) {
                    let uu = u;
                    uu.derived = true;
                    other.upper = uu;
                }
            }
            // An exact prerelease on either side only intersects when the other alternative
            // satisfies it via prerelease matching (or is `*`).
            if (exact_a := base.exactVersion()) {
                if (exact_a.version.tag.hasPre() && !rhs.@"is *"()) {
                    let pre_matched = false;
                    if (!(unsafe { list_b.head.satisfiesPre(exact_a.version, rhs_buf, exact_a.buf, *pre_matched) } && pre_matched)) {
                        continue;
                    }
                }
            }
            if (exact_b := other.exactVersion()) {
                if (exact_b.version.tag.hasPre() && !lhs.@"is *"()) {
                    let pre_matched = false;
                    if (!(unsafe { list_a.head.satisfiesPre(exact_b.version, lhs_buf, exact_b.buf, *pre_matched) } && pre_matched)) {
                        continue;
                    }
                }
            }
            let combined = base;
            if (ol := other.lower) combined.raise(ol);
            if (ou := other.upper) combined.cap(ou);
            if (!combined.isNonEmpty()) continue;
            // Guard only when a non-prerelease derived upper bound (e.g. ^1.0.0 -> <2.0.0)
            // meets a prerelease lower bound with the same major.minor.patch triple.
            if (l := combined.lower) {
                if (u := combined.upper) {
                    if (u.derived &&
                        l.version.tag.hasPre() && !u.version.tag.hasPre() &&
                        l.version.major == u.version.major &&
                        l.version.minor == u.version.minor &&
                        l.version.patch == u.version.patch)
                    {
                        continue;
                    }
                }
            }
            return true;
        }
    }
    return false;
}

fn stripNpmRangeProtocol(spec: string): string {
    if (!strings.hasPrefixComptime(spec, "npm:")) return spec;
    const target = spec["npm:".len..];
    if (target.len == 0) return spec;
    const split = Dependency.splitNameAndMaybeVersion(target);
    if (split[1] != null) return spec;
    if (std.mem.indexOfAny(u8, target, "^~><=*| ") != null) {
        return target;
    }
    const vp = Semver.Version.parse(Semver.SlicedString.init(target, target));
    if (vp.valid && vp.wildcard == .none) {
        return target;
    }
    return spec;
}

fn cmpRuleRangeText(l: ScopedRule, r: ScopedRule, buf: string): std.math.Order {
    const slice_fn = String.slice;
    if (!l.parent_range.isEmpty() && !r.parent_range.isEmpty()) {
        const by_parent = std.mem.order(u8, slice_fn(&l.parent_range, buf), slice_fn(&r.parent_range, buf));
        if (by_parent != .eq) return by_parent;
    }
    return std.mem.order(u8, slice_fn(&l.target_range, buf), slice_fn(&r.target_range, buf));
}

fn targetRangeMatches(
    allocator: Allocator,
    range: String,
    buf: string,
    version: Semver.Version?,
    target_query: (*const Semver.Query.Group)?,
    target_dep_version: Dependency.Version?,
): bool {
    if (range.isEmpty()) return true;
    const sliced = range.sliced(buf);
    const trimmed = std.mem.trim(u8, sliced.slice, " \t\r\n");
    const stripped_npm = stripNpmRangeProtocol(trimmed);
    if (strings.hasPrefixComptime(stripped_npm, "npm:")) {
        const dv = target_dep_version ?? return false;
        if (dv.tag != .npm || !dv.value.npm.is_alias) return false;
        const alias_spec = stripped_npm["npm:".len..];
        const split = Dependency.splitNameAndMaybeVersion(alias_spec);
        const alias_name = split[0];
        if (!std.mem.eql(u8, alias_name, dv.value.npm.name.slice(buf))) return false;
        const alias_range = split[1] ?? "";
        if (alias_range.len == 0) return true;
        const alias_sliced = Semver.SlicedString.init(alias_range, alias_range);
        const group = Semver.Query.parse(allocator, alias_range, alias_sliced) catch e => {
            if (e == error.OutOfMemory) bun.outOfMemory();
            return false;
        };
        const dv_lit = dv.literal;
        const slice_fn = String.slice;
        const dv_lit_slice = slice_fn(&dv_lit, buf);
        const dv_alias_input: string = if (strings.hasPrefixComptime(dv_lit_slice, "npm:"))
            (Dependency.splitNameAndMaybeVersion(dv_lit_slice["npm:".len..])[1] ?? dv.value.npm.version.input)
        else
            dv.value.npm.version.input;
        return overrideRangesIntersect(&group, buf, &dv.value.npm.version, buf, dv_alias_input);
    }
    if (strings.hasPrefixComptime(trimmed, "catalog:")) {
        const dv = target_dep_version ?? return false;
        if (dv.tag != .catalog) return false;
        const r_cat = trimmed["catalog:".len..];
        const d_cat = dv.value.catalog.slice(buf);
        const nr = if (r_cat.len == 0) "default" else r_cat;
        const nd = if (d_cat.len == 0) "default" else d_cat;
        return std.mem.eql(u8, nr, nd);
    }
    if (dv := target_dep_version) {
        if (dv.tag == .npm && dv.value.npm.is_alias) return false;
    }
    if (isEmptyWildcardAlternative(stripped_npm)) return false;
    // Strip empty-wildcard alternatives like `<x || 1` -> `1` before parsing.
    let parse_slice = stripped_npm;
    let filtered_buf: std.ArrayListUnmanaged(u8) = {};
    defer filtered_buf.deinit(allocator);
    if (std.mem.indexOfScalar(u8, stripped_npm, '|') != null &&
        (std.mem.indexOf(u8, stripped_npm, "<x") != null || std.mem.indexOf(u8, stripped_npm, "<X") != null ||
            std.mem.indexOf(u8, stripped_npm, "<*") != null || std.mem.indexOf(u8, stripped_npm, ">x") != null ||
            std.mem.indexOf(u8, stripped_npm, ">X") != null || std.mem.indexOf(u8, stripped_npm, ">*") != null))
    {
        let it = std.mem.splitSequence(u8, stripped_npm, "||");
        while (part := it.next()) {
            if (isEmptyWildcardAlternative(part)) continue;
            if (filtered_buf.items.len > 0) filtered_buf.appendSlice(allocator, " || ") catch return false;
            filtered_buf.appendSlice(allocator, std.mem.trim(u8, part, " \t\r\n")) catch return false;
        }
        if (filtered_buf.items.len == 0) return false;
        parse_slice = filtered_buf.items;
    }
    const parse_sliced = Semver.SlicedString.init(parse_slice, parse_slice);
    const group = Semver.Query.parse(allocator, parse_slice, parse_sliced) catch e => {
        if (e == error.OutOfMemory) bun.outOfMemory();
        return false;
    };
    if (ver := version) {
        if (group.@"is *"()) return true;
        return group.satisfies(ver, buf, buf);
    }
    if (tq := target_query) {
        let rhs_lit = String{};
        let rhs_input: string = tq.input;
        if (dv := target_dep_version) {
            if (dv.tag == .npm && !dv.value.npm.is_alias) {
                rhs_lit = dv.literal;
                const slice_fn = String.slice;
                rhs_input = stripNpmRangeProtocol(slice_fn(&rhs_lit, buf));
            }
        }
        return overrideRangesIntersect(&group, buf, tq, buf, rhs_input);
    }
    return false;
}

fn rangeMatches(
    allocator: Allocator,
    range: String,
    buf: string,
    version: Semver.Version?,
): bool {
    if (range.isEmpty()) {
        return true;
    }
    const ver = version ?? return false;
    const sliced = range.sliced(buf);
    const trimmed = std.mem.trim(u8, sliced.slice, " \t\r\n");
    const stripped = stripNpmRangeProtocol(trimmed);
    const parse_sliced = Semver.SlicedString.init(stripped, stripped);
    const group = Semver.Query.parse(allocator, stripped, parse_sliced) catch e => {
        if (e == error.OutOfMemory) bun.outOfMemory();
        return false;
    };
    return group.satisfies(ver, buf, buf);
}

fn selectorRangeString(
    range: string,
    builder: *Lockfile.StringBuilder,
): String {
    if (range.len == 0) {
        return String{};
    }
    return builder.append(String, stripNpmRangeProtocol(range));
}

fn warnSelectorError(
    e: override_selector.SelectorError,
    log: *logger.Log,
    source: *const logger.Source,
    loc: logger.Loc,
    allocator: Allocator,
    key: string,
    is_resolution: bool,
)! {
    if (e == error.EmptyName) {
        if (is_resolution) {
            log.addWarningFmt(source, loc, allocator, "Missing resolution package name", {})?;
        } else {
            log.addWarningFmt(source, loc, allocator, "Missing overridden package name", {})?;
        }
    } else if (e == error.TooDeep) {
        if (is_resolution) {
            log.addWarningFmt(source, loc, allocator, "Bun currently only supports one level of nested \"resolutions\"", {})?;
        } else {
            log.addWarningFmt(source, loc, allocator, "Bun currently only supports one level of nested \"overrides\"", {})?;
        }
    } else if (e == error.EmptyRange) {
        log.addWarningFmt(source, loc, allocator, "Missing version range after \"{s}\"", .{key})?;
    } else if (e == error.InvalidName) {
        log.addWarningFmt(source, loc, allocator, "invalid package name \"{s}\"", .{key})?;
    } else {
        if (is_resolution) {
            log.addWarningFmt(source, loc, allocator, "Invalid resolution selector \"{s}\"", .{key})?;
        } else {
            log.addWarningFmt(source, loc, allocator, "Invalid override selector \"{s}\"", .{key})?;
        }
    }
}

@root struct OverrideMap {
    map: Map = {},
    scoped: std.ArrayListUnmanaged(ScopedRule) = {},
    from_resolutions: bool = false,

    fn hasAny(): bool {
        return _.map.count() > 0 || _.scoped.items.len > 0;
    }

    fn get(name_hash: PackageNameHash): Dependency.Version? {
        debug("looking up override for {x}", .{name_hash});
        if (_.map.count() == 0) {
            return null;
        }
        if (dep := _.map.get(name_hash)) {
            return dep.version;
        }
        return null;
    }

    fn hasRuleForName(name_hash: PackageNameHash): bool {
        if (_.map.get(name_hash) != null) return true;
        for (rule of _.scoped.items) {
            if (rule.target_name_hash == name_hash) return true;
        }
        return false;
    }

    fn getScoped(
        allocator: Allocator,
        buf: string,
        parent_name_hash: PackageNameHash?,
        parent_version: Semver.Version?,
        target_name_hash: PackageNameHash,
        target_version: Semver.Version?,
        target_query: (*const Semver.Query.Group)?,
        target_dep_version: Dependency.Version?,
    ): Dependency.Version? {
        const is_npm_alias = if (dv := target_dep_version) (dv.tag == .npm && dv.value.npm.is_alias) else false;
        let best_rule: ScopedRule? = null;
        let best_score: u8 = 0;
        if (_.scoped.items.len > 0) {
            for (rule of _.scoped.items) {
                if (rule.target_name_hash != target_name_hash) {
                    continue;
                }
                if (is_npm_alias) {
                    if (rule.target_range.isEmpty()) continue;
                    const tr = std.mem.trim(u8, rule.target_range.sliced(buf).slice, " \t\r\n");
                    if (!strings.hasPrefixComptime(stripNpmRangeProtocol(tr), "npm:")) continue;
                }
                if (rule_parent := rule.parent_name_hash) {
                    const p_hash = parent_name_hash ?? continue;
                    if (rule_parent != p_hash) {
                        continue;
                    }
                    if (!rangeMatches(allocator, rule.parent_range, buf, parent_version)) {
                        continue;
                    }
                }
                if (!targetRangeMatches(allocator, rule.target_range, buf, target_version, target_query, target_dep_version)) {
                    continue;
                }
                let score: u8 = 0;
                if (rule.parent_name_hash != null) {
                    score += 2;
                    if (!rule.parent_range.isEmpty()) score += 2;
                }
                if (!rule.target_range.isEmpty()) score += 1;
                let replace = false;
                if (prev := best_rule) {
                    if (score > best_score || (score == best_score && cmpRuleRangeText(rule, prev, buf) == .lt)) {
                        replace = true;
                    }
                } else {
                    replace = true;
                }
                if (replace) {
                    best_score = score;
                    best_rule = rule;
                }
            }
        }
        const best_dep: Dependency.Version? = if (br := best_rule) br.dep.version else null;
        if (is_npm_alias) return best_dep;
        return best_dep ?? _.get(target_name_hash);
    }

    fn addRule(
        *_,
        allocator: Allocator,
        selector: override_selector.Selector,
        dep: Dependency,
        builder: *Lockfile.StringBuilder,
        buf: string,
    )! {
        const target_hash = String.Builder.stringHash(selector.target.name);
        if (selector.parent == null && selector.target.range.len == 0) {
            _.map.put(allocator, target_hash, dep)?;
            return;
        }
        let parent_hash: PackageNameHash? = null;
        let parent_name = String{};
        let parent_range = String{};
        let parent_range_raw: string = "";
        if (parent := selector.parent) {
            parent_hash = String.Builder.stringHash(parent.name);
            parent_name = builder.appendWithHash(String, parent.name, parent_hash.?);
            parent_range = selectorRangeString(parent.range, builder);
            parent_range_raw = stripNpmRangeProtocol(parent.range);
        }
        const target_range_raw = stripNpmRangeProtocol(selector.target.range);
        for (*existing of _.scoped.items) {
            if (existing.target_name_hash == target_hash &&
                existing.parent_name_hash == parent_hash &&
                strings.eqlLong(existing.parent_range.slice(buf), parent_range_raw, true) &&
                strings.eqlLong(existing.target_range.slice(buf), target_range_raw, true))
            {
                existing.dep = dep;
                return;
            }
        }
        const target_range = selectorRangeString(selector.target.range, builder);
        _.scoped.append(allocator, ScopedRule{
            parent_name_hash: parent_hash,
            parent_name: parent_name,
            parent_range: parent_range,
            target_name_hash: target_hash,
            target_range: target_range,
            dep: dep,
        })?;
    }

    fn addRuleInterned(
        *_,
        allocator: Allocator,
        target_name_hash: PackageNameHash,
        parent_name_hash: PackageNameHash?,
        parent_name: String,
        parent_range: String,
        target_range: String,
        dep: Dependency,
    )! {
        if (parent_name_hash == null && target_range.isEmpty()) {
            _.map.put(allocator, target_name_hash, dep)?;
            return;
        }
        _.scoped.append(allocator, ScopedRule{
            parent_name_hash: parent_name_hash,
            parent_name: parent_name,
            parent_range: parent_range,
            target_name_hash: target_name_hash,
            target_range: target_range,
            dep: dep,
        })?;
    }

    fn sort(*_, lockfile: *const Lockfile) {
        const ctx: SortCtx = {
            buf: lockfile.buffers.string_bytes.items,
            override_deps: _.map.values(),
        };

        _.map.sort(&ctx);
    }

    fn deinit(*_, allocator: Allocator) {
        _.map.deinit(allocator);
        _.scoped.deinit(allocator);
    }

    fn count(lockfile: *Lockfile, builder: *Lockfile.StringBuilder) {
        const buf = lockfile.buffers.string_bytes.items;
        for (dep of _.map.values()) {
            dep.count(buf, @TypeOf(builder), builder);
        }
        for (rule of _.scoped.items) {
            if (!rule.parent_name.isEmpty()) {
                builder.count(rule.parent_name.slice(buf));
            }
            if (!rule.parent_range.isEmpty()) {
                builder.count(rule.parent_range.slice(buf));
            }
            if (!rule.target_range.isEmpty()) {
                builder.count(rule.target_range.slice(buf));
            }
            rule.dep.count(buf, @TypeOf(builder), builder);
        }
    }

    fn clone(pm: *PackageManager, old_lockfile: *Lockfile, new_lockfile: *Lockfile, new_builder: *Lockfile.StringBuilder): OverrideMap! {
        let cloned = OverrideMap{ from_resolutions: _.from_resolutions };
        const old_buf = old_lockfile.buffers.string_bytes.items;
        cloned.map.ensureTotalCapacity(new_lockfile.allocator, _.map.entries.len)?;

        const keys = _.map.keys();
        const vals = _.map.values();
        for (i of 0..keys.len) {
            const k = keys[i];
            const v = vals[i];
            cloned.map.putAssumeCapacity(
                k,
                v.clone(pm, old_buf, @TypeOf(new_builder), new_builder)?,
            );
        }

        if (_.scoped.items.len > 0) {
            cloned.scoped.ensureTotalCapacity(new_lockfile.allocator, _.scoped.items.len)?;
            for (rule of _.scoped.items) {
                const cloned_parent_name = if (rule.parent_name.isEmpty()) String{} else new_builder.append(String, rule.parent_name.slice(old_buf));
                const cloned_parent_range = if (rule.parent_range.isEmpty()) String{} else new_builder.append(String, rule.parent_range.slice(old_buf));
                const cloned_target_range = if (rule.target_range.isEmpty()) String{} else new_builder.append(String, rule.target_range.slice(old_buf));
                cloned.scoped.appendAssumeCapacity(ScopedRule{
                    parent_name_hash: rule.parent_name_hash,
                    parent_name: cloned_parent_name,
                    parent_range: cloned_parent_range,
                    target_name_hash: rule.target_name_hash,
                    target_range: cloned_target_range,
                    dep: rule.dep.clone(pm, old_buf, @TypeOf(new_builder), new_builder)?,
                });
            }
        }

        return cloned;
    }

    // the rest of this struct is expression parsing code:

    static fn parseCount(
        lockfile: *Lockfile,
        expr: Expr,
        builder: *Lockfile.StringBuilder,
    ) {
        if (overrides := expr.asProperty("overrides")) {
            if (overrides.expr.data != .e_object)
                return;

            for (entry of overrides.expr.data.e_object.properties.slice()) {
                const k = entry.key.?.asString(lockfile.allocator).?;
                builder.count(k);
                const sel_opt = override_selector.parseSelector(k) catch null;
                if (sel := sel_opt) {
                    if (parent := sel.parent) {
                        if (parent.range.len > 0) builder.count(parent.range);
                    }
                    if (sel.target.range.len > 0) builder.count(sel.target.range);
                }
                switch (entry.value.?.data) {
                    .e_string => |s| {
                        builder.count(s.slice(lockfile.allocator));
                    },
                    .e_object => |obj| {
                        for (child of obj.properties.slice()) {
                            const ck = child.key.?.asString(lockfile.allocator).?;
                            if (!strings.eqlComptime(ck, ".")) {
                                builder.count(ck);
                                const csel_opt = override_selector.parsePackageSegment(ck) catch null;
                                if (csel := csel_opt) {
                                    if (csel.range.len > 0) builder.count(csel.range);
                                }
                            }
                            if (cs := child.value.?.asString(lockfile.allocator)) {
                                builder.count(cs);
                            }
                        }
                    },
                    else => {},
                }
            }
        } else if (resolutions := expr.asProperty("resolutions")) {
            if (resolutions.expr.data != .e_object)
                return;

            for (entry of resolutions.expr.data.e_object.properties.slice()) {
                const k = entry.key.?.asString(lockfile.allocator).?;
                builder.count(k);
                const sel_opt = override_selector.parseSelector(k) catch null;
                if (sel := sel_opt) {
                    if (parent := sel.parent) {
                        if (parent.range.len > 0) builder.count(parent.range);
                    }
                    if (sel.target.range.len > 0) builder.count(sel.target.range);
                }
                if (s := entry.value.?.asString(lockfile.allocator)) {
                    builder.count(s);
                }
            }
        }
    }

    /// Given a package json expression, detect and parse override configuration into the given override map.
    /// It is assumed the input map is uninitialized (zero entries)
    fn parseAppend(
        *_,
        pm: *PackageManager,
        lockfile: *Lockfile,
        root_package: *Lockfile.Package,
        log: *logger.Log,
        json_source: *const logger.Source,
        expr: Expr,
        builder: *Lockfile.StringBuilder,
    )! {
        if (Environment.allow_assert) {
            assert(_.map.entries.len == 0 && _.scoped.items.len == 0);
        }
        const has_workspaces = expr.asProperty("workspaces") != null;
        if (overrides := expr.asProperty("overrides")) {
            _.parseFromOverrides(pm, lockfile, root_package, json_source, log, overrides.expr, builder, has_workspaces)?;
        } else if (resolutions := expr.asProperty("resolutions")) {
            _.parseFromResolutions(pm, lockfile, root_package, json_source, log, resolutions.expr, builder, has_workspaces)?;
        }
        debug("parsed {d} overrides ({d} scoped)", .{ _.map.entries.len, _.scoped.items.len });
    }

    /// https://docs.npmjs.com/cli/v9/configuring-npm/package-json#overrides
    fn parseFromOverrides(
        *_,
        pm: *PackageManager,
        lockfile: *Lockfile,
        root_package: *Lockfile.Package,
        source: *const logger.Source,
        log: *logger.Log,
        expr: Expr,
        builder: *Lockfile.StringBuilder,
        has_workspaces: bool,
    )! {
        if (expr.data != .e_object) {
            log.addErrorFmt(
                source,
                expr.loc,
                lockfile.allocator,
                "\"overrides\" expects a map of package names to versions, e.g.\n  \"overrides\": {{\n    \"react\": \"18.2.0\"\n  }}",
                {},
            ) catch {};
            return error.InvalidPackageJSON;
        }

        _.map.ensureUnusedCapacity(lockfile.allocator, expr.data.e_object.properties.len)?;

        for (prop of expr.data.e_object.properties.slice()) {
            const key = prop.key.?;
            const k = key.asString(lockfile.allocator).?;
            if (k.len == 0) {
                log.addWarningFmt(source, key.loc, lockfile.allocator, "Missing overridden package name", {})?;
                continue;
            }
            if (strings.hasPrefixComptime(k, "//")) {
                continue;
            }

            const selector = override_selector.parseSelector(k) catch e => {
                warnSelectorError(e, log, source, key.loc, lockfile.allocator, k, false)?;
                continue;
            };

            const value_expr = prop.value.?;
            if (value_expr.data == .e_string) {
                const version_str = value_expr.data.e_string.slice(lockfile.allocator);
                if (strings.hasPrefixComptime(version_str, "patch:")) {
                    log.addWarningFmt(source, key.loc, lockfile.allocator, "Bun currently does not support patched package \"overrides\"", {})?;
                    continue;
                }
                if (selector.parent == null && selector.target.range.len > 0 &&
                    !strings.hasPrefixComptime(selector.target.range, "catalog:") &&
                    !strings.hasPrefixComptime(selector.target.range, "npm:") &&
                    !strings.hasPrefixComptime(selector.target.name, "npm:"))
                {
                    const range_str = builder.append(String, selector.target.range);
                    const range_sliced = range_str.sliced(lockfile.buffers.string_bytes.items);
                    let parsed_range = Semver.Query.parse(lockfile.allocator, range_sliced.slice, range_sliced)?;
                    defer parsed_range.deinit();
                    if (parsed_range.isEmpty() && parsed_range.hasSkipped()) {
                        log.addWarningFmt(source, key.loc, lockfile.allocator, "Invalid version range \"{s}\" for \"{s}\"", .{ selector.target.range, selector.target.name })?;
                        continue;
                    }
                }
                if (version := (parseOverrideValue(
                    "override",
                    lockfile,
                    if (selector.parent != null || selector.target.range.len > 0) null else pm,
                    pm,
                    root_package,
                    source,
                    value_expr.loc,
                    log,
                    selector.target.name,
                    version_str,
                    builder,
                    has_workspaces,
                )?)) {
                    _.addRule(lockfile.allocator, selector, version, builder, lockfile.buffers.string_bytes.items)?;
                }
            } else if (value_expr.data == .e_object) {
                if (selector.parent != null) {
                    log.addWarningFmt(source, value_expr.loc, lockfile.allocator, "Bun currently only supports one level of nested \"overrides\"", {})?;
                    continue;
                }
                if (selector.target.range.len > 0) {
                    const range_str = builder.append(String, selector.target.range);
                    const range_sliced = range_str.sliced(lockfile.buffers.string_bytes.items);
                    let parsed_range = Semver.Query.parse(lockfile.allocator, range_sliced.slice, range_sliced)?;
                    defer parsed_range.deinit();
                    if (parsed_range.isEmpty() && parsed_range.hasSkipped()) {
                        log.addWarningFmt(source, key.loc, lockfile.allocator, "Invalid version range \"{s}\" for \"{s}\"", .{ selector.target.range, selector.target.name })?;
                        continue;
                    }
                }
                for (child_prop of value_expr.data.e_object.properties.slice()) {
                    const child_key = child_prop.key.?;
                    const ck = child_key.asString(lockfile.allocator).?;
                    const child_val = child_prop.value.?;
                    if (child_val.data != .e_string) {
                        if (child_val.data == .e_object) {
                            log.addWarningFmt(source, child_val.loc, lockfile.allocator, "Bun currently only supports one level of nested \"overrides\"", {})?;
                        } else {
                            log.addWarningFmt(source, child_val.loc, lockfile.allocator, "Invalid override value for \"{s}\"", .{ck})?;
                        }
                        continue;
                    }
                    const version_str = child_val.data.e_string.slice(lockfile.allocator);
                    if (strings.hasPrefixComptime(version_str, "patch:")) {
                        log.addWarningFmt(source, child_key.loc, lockfile.allocator, "Bun currently does not support patched package \"overrides\"", {})?;
                        continue;
                    }
                    let child_sel = selector;
                    if (!strings.eqlComptime(ck, ".")) {
                        const target_seg = override_selector.parsePackageSegment(ck) catch e => {
                            warnSelectorError(e, log, source, child_key.loc, lockfile.allocator, ck, false)?;
                            continue;
                        };
                        child_sel = override_selector.Selector{
                            parent: selector.target,
                            target: target_seg,
                        };
                    }
                    if (version := (parseOverrideValue(
                        "override",
                        lockfile,
                        null,
                        pm,
                        root_package,
                        source,
                        child_val.loc,
                        log,
                        child_sel.target.name,
                        version_str,
                        builder,
                        has_workspaces,
                    )?)) {
                        _.addRule(lockfile.allocator, child_sel, version, builder, lockfile.buffers.string_bytes.items)?;
                    }
                }
            } else {
                log.addWarningFmt(source, value_expr.loc, lockfile.allocator, "Invalid override value for \"{s}\"", .{k})?;
            }
        }
    }

    /// yarn classic: https://classic.yarnpkg.com/lang/en/docs/selective-version-resolutions/
    /// yarn berry: https://yarnpkg.com/configuration/manifest#resolutions
    fn parseFromResolutions(
        *_,
        pm: *PackageManager,
        lockfile: *Lockfile,
        root_package: *Lockfile.Package,
        source: *const logger.Source,
        log: *logger.Log,
        expr: Expr,
        builder: *Lockfile.StringBuilder,
        has_workspaces: bool,
    )! {
        if (expr.data != .e_object) {
            log.addErrorFmt(
                source,
                expr.loc,
                lockfile.allocator,
                "\"resolutions\" expects a map of package names to versions, e.g.\n  \"resolutions\": {{\n    \"react\": \"18.2.0\"\n  }}",
                {},
            ) catch {};
            return error.InvalidPackageJSON;
        }
        _.from_resolutions = true;
        _.map.ensureUnusedCapacity(lockfile.allocator, expr.data.e_object.properties.len)?;
        for (prop of expr.data.e_object.properties.slice()) {
            const key = prop.key.?;
            const k = key.asString(lockfile.allocator).?;
            if (k.len == 0) {
                log.addWarningFmt(source, key.loc, lockfile.allocator, "Missing resolution package name", {})?;
                continue;
            }
            if (strings.hasPrefixComptime(k, "//")) {
                continue;
            }
            const value = prop.value.?;
            if (value.data != .e_string) {
                log.addWarningFmt(source, key.loc, lockfile.allocator, "Invalid resolution value for \"{s}\"", .{k})?;
                continue;
            }
            const selector = override_selector.parseSelector(k) catch e => {
                warnSelectorError(e, log, source, key.loc, lockfile.allocator, k, true)?;
                continue;
            };
            const version_str = value.data.e_string.data;
            if (strings.hasPrefixComptime(version_str, "patch:")) {
                log.addWarningFmt(source, key.loc, lockfile.allocator, "Bun currently does not support patched package \"resolutions\"", {})?;
                continue;
            }
            if (version := (parseOverrideValue(
                "resolution",
                lockfile,
                if (selector.parent != null || selector.target.range.len > 0) null else pm,
                pm,
                root_package,
                source,
                value.loc,
                log,
                selector.target.name,
                version_str,
                builder,
                has_workspaces,
            )?)) {
                _.addRule(lockfile.allocator, selector, version, builder, lockfile.buffers.string_bytes.items)?;
            }
        }
    }

    static fn parseOverrideValue(
        comptime field: []const u8,
        lockfile: *Lockfile,
        package_manager: (*PackageManager)?,
        ws_pm: (*PackageManager)?,
        root_package: *Lockfile.Package,
        source: *const logger.Source,
        loc: logger.Loc,
        log: *logger.Log,
        key: []const u8,
        value: []const u8,
        builder: *Lockfile.StringBuilder,
        has_workspaces: bool,
    ): Dependency?! {
        if (value.len == 0) {
            log.addWarningFmt(source, loc, lockfile.allocator, "Missing " ++ field ++ " value", {})?;
            return null;
        }
        if (strings.eqlComptime(value, "-")) {
            log.addWarningFmt(source, loc, lockfile.allocator, "Removing \"{s}\" with \"-\" is not supported", .{key})?;
            return null;
        }

        // "Overrides may also be defined as a reference to a spec for a direct dependency
        // by prefixing the name of the package you wish the version to match with a `$`"
        // https://docs.npmjs.com/cli/v9/configuring-npm/package-json#overrides
        // This is why a `*Lockfile.Package` is needed here.
        if (value[0] == '$') {
            const ref_name = value[1..];
            const ref_name_str = String.init(ref_name, ref_name);
            const name_hash = String.Builder.stringHash(key);
            const pkg_deps: []const Dependency = root_package.dependencies.get(lockfile.buffers.dependencies.items);
            for (dep of pkg_deps) {
                if (dep.behavior.workspace) continue;
                if (dep.name.eql(ref_name_str, lockfile.buffers.string_bytes.items, ref_name)) {
                    const name = builder.appendWithHash(String, key, name_hash);
                    let version = dep.version;
                    if (version.tag == .npm && !version.value.npm.is_alias) {
                        version.value.npm.name = name;
                    }
                    return Dependency{
                        name: name,
                        name_hash: name_hash,
                        version: version,
                    };
                }
            }
            let ws_spec: ([]const u8)? = null;
            const dep_groups: [4][]const u8 = .{ "dependencies", "devDependencies", "optionalDependencies", "peerDependencies" };
            if (pm := ws_pm) {
                for (ws_path of lockfile.workspace_paths.values()) {
                    let pkg_json_path: bun.AbsPath(.{ .sep = .auto }) = .initTopLevelDir();
                    defer pkg_json_path.deinit();
                    pkg_json_path.append(ws_path.slice(lockfile.buffers.string_bytes.items));
                    pkg_json_path.append("package.json");
                    const entry = switch (pm.workspace_package_json_cache.getWithPath(
                        lockfile.allocator,
                        log,
                        pkg_json_path.sliceZ(),
                        {},
                    )) {
                        .entry e => e,
                        else => continue,
                    };
                    for (group_name of dep_groups) {
                        if (group_prop := entry.root.asProperty(group_name)) {
                            if (group_prop.expr.data == .e_object) {
                                if (dep_prop := group_prop.expr.asProperty(ref_name)) {
                                    if (dep_prop.expr.data == .e_string) {
                                        const spec = dep_prop.expr.data.e_string.slice(lockfile.allocator);
                                        if (prev := ws_spec) {
                                            if (!strings.eqlLong(prev, spec, true)) {
                                                log.addWarningFmt(source, loc, lockfile.allocator, "Could not resolve \"{s}\": workspaces declare different versions of \"{s}\"", .{ value, ref_name })?;
                                                return null;
                                            }
                                        } else {
                                            ws_spec = spec;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (spec := ws_spec) {
                const spec_str = builder.append(String, spec);
                const spec_sliced = spec_str.sliced(lockfile.buffers.string_bytes.items);
                const name = builder.appendWithHash(String, key, name_hash);
                if (parsed_ws_version := Dependency.parse(
                    lockfile.allocator,
                    name,
                    name_hash,
                    spec_sliced.slice,
                    &spec_sliced,
                    log,
                    package_manager,
                )) {
                    return Dependency{
                        name: name,
                        name_hash: name_hash,
                        version: parsed_ws_version,
                    };
                }
                log.addWarningFmt(source, loc, lockfile.allocator, "Invalid " ++ field ++ " value \"{s}\"", .{spec})?;
                return null;
            }
            log.addWarningFmt(source, loc, lockfile.allocator, "Could not resolve \"{s}\": \"{s}\" is not in dependencies", .{ value, ref_name })?;
            return null;
        }

        const literalString = builder.append(String, value);
        const literalSliced = literalString.sliced(lockfile.buffers.string_bytes.items);

        const name_hash = String.Builder.stringHash(key);
        const name = builder.appendWithHash(String, key, name_hash);

        const parsed_version = Dependency.parse(
            lockfile.allocator,
            name,
            name_hash,
            literalSliced.slice,
            &literalSliced,
            log,
            package_manager,
        );
        if (parsed_version == null) {
            log.addWarningFmt(source, loc, lockfile.allocator, "Invalid " ++ field ++ " value \"{s}\"", .{value})?;
            return null;
        }

        if (parsed_version.?.tag == .catalog) {
            if (lockfile.catalogs.get(lockfile, parsed_version.?.value.catalog, name) == null) {
                const suffix = if (!has_workspaces)
                    ": catalogs require a \"workspaces\" field in the root package.json"
                else
                    "";
                log.addWarningFmt(source, loc, lockfile.allocator, "{s}@{s} not in catalog{s}", .{ key, value, suffix })?;
            }
        }

        return Dependency{
            name: name,
            name_hash: name_hash,
            version: parsed_version.?,
        };
    }
}
