// Source: bun-v1.5.0 src/css/rules/supports.rs | Eco: standalone
import css from "../css_parser.zig";
const Result = css.Result;
const Printer = css.Printer;
const PrintErr = css.PrintErr;
const Location = css.css_rules.Location;

/// A [`<supports-condition>`](https://drafts.csswg.org/css-conditional-3/#typedef-supports-condition),
/// as used in the `@supports` and `@import` rules.
pub struct SupportsDeclaration {
    /// The property id for the declaration.
    property_id: css.PropertyId,
    /// The raw value of the declaration.
    ///
    /// What happens if the value is a URL? A URL in this context does nothing
    /// e.g. `@supports (background-image: url('example.png'))`
    value: []const u8,

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const self_val = _;
        return css.implementDeepClone(@This(), &self_val, allocator);
    }
}

pub type SeenDeclKey = [css.PropertyId, []const u8];

type SeenDeclMap = std.ArrayHashMap(
    SeenDeclKey,
    usize,
    SeenDeclContext,
    false,
);

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct AllocDeinitGuard<T> {
    val: T,
    allocator: std.mem.Allocator,
    ~init() {
        _.val.deinit(_.allocator);
    }
}

struct SeenDeclContext {
    fn hash(s: SeenDeclKey): u32 {
        const _ctx = _;
        * = _ctx;
        return std.array_hash_map.hashString(s[1]) +% @intFromEnum(s[0]);
    }
    fn eql(a: SeenDeclKey, b: SeenDeclKey, b_idx: usize): bool {
        const _ctx = _;
        * = _ctx;
        * = b_idx;
        return seenDeclKeyEql(a, b);
    }

    static inline fn seenDeclKeyEql(a: SeenDeclKey, that: SeenDeclKey): bool {
        return @intFromEnum(a[0]) == @intFromEnum(that[0]) && bun.strings.eql(a[1], that[1]);
    }
}

type OptI32 = i32?;

struct SupportsParseClosure {
    expected_type: *OptI32,
    static fn tryParseFn(i: *css.Parser, closure_self: *@This()): Result(SupportsCondition) {
        const location = i.currentSourceLocation();
        const s = switch (i.expectIdent()) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        const found_type: i32 = found_type: {
            // todo_stuff.match_ignore_ascii_case
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("and", s)) break :found_type 1;
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("or", s)) break :found_type 2;
            return { err: location.newUnexpectedTokenError({ ident: s }) };
        };

        if (expected := closure_self.expected_type.*) {
            if (found_type != expected) {
                return { err: location.newUnexpectedTokenError({ ident: s }) };
            }
        } else {
            closure_self.expected_type.* = found_type;
        }

        return SupportsCondition.parseInParens(i);
    }
}

struct SupportsNestedBlockParser {
    static fn parseFn(_: void, i: *css.Parser): Result(void) {
        return i.expectNoErrorToken();
    }
}

struct SupportsSelectorFn {
    static fn tryParseFn(i: *css.Parser): Result(SupportsCondition) {
        const vv: void = undefined;
        return i.parseNestedBlock(SupportsCondition, vv, SupportsSelectorFn.parseNestedBlockFn);
    }
    static fn parseNestedBlockFn(_: void, i: *css.Parser): Result(SupportsCondition) {
        const p = i.position();
        if (e := i.expectNoErrorToken().asErr()) return { err: e };
        return { result: SupportsCondition{ .selector = i.sliceFrom(p) } };
    }
}

pub union(enum) SupportsCondition {
    /// A `not` expression.
    not: *SupportsCondition,

    /// An `and` expression.
    @"and": ArrayList(SupportsCondition),

    /// An `or` expression.
    @"or": ArrayList(SupportsCondition),

    /// A declaration to evaluate.
    declaration: SupportsDeclaration,

    /// A selector to evaluate.
    selector: []const u8,

    /// An unknown condition.
    unknown: []const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .not => |not| {
                not.deinit(allocator);
                unsafe { allocator.destroy(not); }
            },
            inline .@"and", .@"or" => |*list| {
                css.deepDeinit(SupportsCondition, allocator, list);
            },
            .declaration => {},
            .selector => {},
            .unknown => {},
        }
    }

    pub static fn cloneWithImportRecords(
        this_ptr: *const @This(),
        allocator: std.mem.Allocator,
        _: *bun.BabyList(bun.ImportRecord),
    ): @This() {
        return this_ptr.deepClone(allocator);
    }

    pub fn hash(*_, hasher: auto) {
        return css.implementHash(@This(), _, hasher);
    }

    pub static fn eql(this_ptr: *const SupportsCondition, other: *const SupportsCondition): bool {
        return css.implementEql(SupportsCondition, this_ptr, other);
    }

    pub static fn deepClone(this_ptr: *const SupportsCondition, allocator: std.mem.Allocator): SupportsCondition {
        return css.implementDeepClone(SupportsCondition, this_ptr, allocator);
    }

    /// The color features that every browser in which the condition holds has.
    pub fn testedColorFeatures(allocator: std.mem.Allocator): css.targets.Features {
        const CssColor = css.css_values.color.CssColor;
        const color_res: Result(CssColor) = switch (_) {
            .@"and" => |conditions| {
                let features = css.targets.Features{};
                for (cond of conditions.items) {
                    bun.bits.insert(css.targets.Features, &features, cond.testedColorFeatures(allocator));
                }
                return features;
            },
            .declaration => |decl| brk: {
                // Any value is valid for a custom property, so that tests nothing.
                if (decl.property_id == .custom) return css.targets.Features{};
                break :brk css.parse_utility.parseString(allocator, CssColor, decl.value, CssColor.parse);
            },
            // `parseInParens` keeps `(property: value)` as raw text.
            .unknown => |group| css.parse_utility.parseString(allocator, CssColor, group, parseSupportsUnknownColorParen),
            .not, .@"or", .selector => return css.targets.Features{},
        };
        if (c := color_res.asValue()) {
            switch (c) {
                .lab => |lab_ptr| {
                    const lab = unsafe { lab_ptr.* };
                    return switch (lab) {
                        // No browser has `lab()` without P3.
                        .lab, .lch => css.targets.Features{ .lab_colors = true, .p3_colors = true },
                        .oklab, .oklch => css.targets.Features{ .oklab_colors = true },
                    };
                },
                .predefined => |pre_ptr| {
                    const pre = unsafe { pre_ptr.* };
                    return switch (pre) {
                        // Safari 10.1 to 14 has `color(display-p3 ..)` and no other space.
                        .display_p3 => css.targets.Features{ .p3_colors = true },
                        else => css.targets.Features{ .color_function = true },
                    };
                },
                else => return css.targets.Features{},
            }
        }
        return css.targets.Features{};
    }

    fn needsParens(parent: *const SupportsCondition): bool {
        return switch (_) {
            .not => true,
            .@"and" => parent.* != .@"and",
            .@"or" => parent.* != .@"or",
            else => false,
        };
    }

    static fn parse(input: *css.Parser): Result(SupportsCondition) {
        if (input.tryParse(css.Parser.expectIdentMatching, .{"not"}).isOk()) {
            const in_parens = switch (SupportsCondition.parseInParens(input)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            return {
                result: {
                    not: bun.create(
                        input.allocator(),
                        SupportsCondition,
                        in_parens,
                    ),
                },
            };
        }

        const in_parens: SupportsCondition = switch (SupportsCondition.parseInParens(input)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        let expected_type: i32? = null;
        let conditions: ArrayList(SupportsCondition) = .{};
        const mapalloc: std.mem.Allocator = input.allocator();
        let seen_guard = DeinitGuard<SeenDeclMap>{
            val: SeenDeclMap.init(mapalloc),
        };

        while (true) {
            let closure = SupportsParseClosure{
                expected_type: &expected_type,
            };
            const _condition = input.tryParse(SupportsParseClosure.tryParseFn, .{&closure});

            switch (_condition) {
                .result => |condition| {
                    if (conditions.items.len == 0) {
                        bun.handleOom(conditions.append(input.allocator(), in_parens.deepClone(input.allocator())));
                        if (in_parens == .declaration) {
                            const property_id = in_parens.declaration.property_id;
                            const value = in_parens.declaration.value;
                            seen_guard.val.put(
                                .{ property_id.withPrefix(css.VendorPrefix{ .none = true }), value },
                                0,
                            ) catch e => bun.handleOom(e);
                        }
                    }

                    if (condition == .declaration) {
                        // Merge multiple declarations with the same property id (minus prefix) and value together.
                        const property_id_ = condition.declaration.property_id;
                        const value = condition.declaration.value;

                        const property_id = property_id_.withPrefix(css.VendorPrefix{ .none = true });
                        const key: SeenDeclKey = .{ property_id, value };
                        if (index := seen_guard.val.get(key)) {
                            const cond = &conditions.items[index];
                            if (cond.* == .declaration) {
                                cond.declaration.property_id.addPrefix(property_id.prefix());
                            }
                        } else {
                            bun.handleOom(seen_guard.val.put(key, conditions.items.len));
                            conditions.append(input.allocator(), SupportsCondition{ .declaration = {
                                property_id: property_id,
                                value: value,
                            } }) catch e => bun.handleOom(e);
                        }
                    } else {
                        conditions.append(
                            input.allocator(),
                            condition,
                        ) catch e => bun.handleOom(e);
                    }
                },
                else => break,
            }
        }

        if (conditions.items.len == 1) {
            let cond_guard = AllocDeinitGuard<ArrayList(SupportsCondition)>{
                val: conditions,
                allocator: input.allocator(),
            };
            const ret = cond_guard.val.pop().?;
            return { result: ret };
        }

        if (expected_type == 1) return { result: .{ .@"and" = conditions } };
        if (expected_type == 2) return { result: .{ .@"or" = conditions } };
        return { result: in_parens };
    }

    static fn parseDeclaration(input: *css.Parser): Result(SupportsCondition) {
        const property_id = switch (css.PropertyId.parse(input)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        if (e := input.expectColon().asErr()) return { err: e };
        input.skipWhitespace();
        const pos = input.position();
        if (e := input.expectNoErrorToken().asErr()) return { err: e };
        return { result: SupportsCondition{
            declaration: {
                property_id: property_id,
                value: input.sliceFrom(pos),
            },
        } };
    }

    static fn parseInParens(input: *css.Parser): Result(SupportsCondition) {
        input.skipWhitespace();
        const location = input.currentSourceLocation();
        const pos = input.position();
        const tok = switch (input.next()) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        const void_val: void = undefined;
        switch (tok.*) {
            .function => |f| {
                if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("selector", f)) {
                    const res = input.tryParse(SupportsSelectorFn.tryParseFn, {});
                    if (res.isOk()) return res;
                }
            },
            .open_paren => {
                const res = input.tryParse(struct {
                    pub static fn parseFn(i: *css.Parser): Result(SupportsCondition) {
                        const vv: void = undefined;
                        return i.parseNestedBlock(SupportsCondition, vv, css.voidWrap(SupportsCondition, parse));
                    }
                }.parseFn, {});
                if (res.isOk()) return res;
            },
            else => return { err: location.newUnexpectedTokenError(tok.*) },
        }

        if (e := input.parseNestedBlock(void, void_val, SupportsNestedBlockParser.parseFn).asErr()) {
            return { err: e };
        }

        return { result: SupportsCondition{ .unknown = input.sliceFrom(pos) } };
    }

    pub static fn toCss(s: *const @This(), dest: *css.Printer): css.PrintErr!void {
        switch (s.*) {
            .not => |condition| {
                dest.writeStr("not ")?;
                condition.toCssWithParensIfNeeded(dest, condition.needsParens(s))?;
            },
            .@"and" => |conditions| {
                let first = true;
                for (cond of conditions.items) {
                    if (first) {
                        first = false;
                    } else {
                        dest.writeStr(" and ")?;
                    }
                    cond.toCssWithParensIfNeeded(dest, cond.needsParens(s))?;
                }
            },
            .@"or" => |conditions| {
                let first = true;
                for (cond of conditions.items) {
                    if (first) {
                        first = false;
                    } else {
                        dest.writeStr(" or ")?;
                    }
                    cond.toCssWithParensIfNeeded(dest, cond.needsParens(s))?;
                }
            },
            .declaration => |decl| {
                const property_id = decl.property_id;
                const value = decl.value;

                dest.writeChar('(')?;

                const prefix: css.VendorPrefix = property_id.prefix().orNone();
                if (prefix != css.VendorPrefix{ .none = true }) {
                    dest.writeChar('(')?;
                }

                const name = property_id.name();
                let first = true;
                inline for (field of css.VendorPrefix.FIELDS) {
                    if (@field(prefix, field)) {
                        if (first) {
                            first = false;
                        } else {
                            dest.writeStr(") or (")?;
                        }

                        let p = css.VendorPrefix{};
                        @field(p, field) = true;
                        p.toCss(dest)?;
                        css.serializer.serializeName(name, dest) catch return dest.addFmtError();
                        dest.delim(':', false)?;
                        dest.writeStrWithNewlines(value)?;
                    }
                }

                if (prefix != css.VendorPrefix{ .none = true }) {
                    dest.writeChar(')')?;
                }
                dest.writeChar(')')?;
            },
            .selector => |sel| {
                dest.writeStr("selector(")?;
                dest.writeStrWithNewlines(sel)?;
                dest.writeChar(')')?;
            },
            .unknown => |unk| {
                dest.writeStrWithNewlines(unk)?;
            },
        }
    }

    pub fn toCssWithParensIfNeeded(
        dest: *css.Printer,
        needs_parens: bool,
    ): css.PrintErr!void {
        if (needs_parens) dest.writeStr("(")?;
        _.toCss(dest)?;
        if (needs_parens) dest.writeStr(")")?;
    }
}

/// A [@supports](https://drafts.csswg.org/css-conditional-3/#at-supports) rule.
pub fn SupportsRule(comptime R: type): type {
    * = R;
    return struct {
        /// The supports condition.
        condition: SupportsCondition,
        /// The rules within the `@supports` rule.
        rules: css.CssRuleList(R),
        /// The location of the rule in the source file.
        loc: Location,

        const This = @This();

        pub fn toCss(dest: *Printer): PrintErr!void {
            // #[cfg(feature = "sourcemap")]
            // dest.add_mapping(self.loc);

            dest.writeStr("@supports ")?;
            _.condition.toCss(dest)?;
            dest.whitespace()?;
            dest.writeChar('{')?;
            dest.indent();
            dest.newline()?;
            _.rules.toCss(dest)?;
            dest.dedent();
            dest.newline()?;
            dest.writeChar('}')?;
        }

        pub fn minify(*_, context: *css.MinifyContext, parent_is_unused: bool): css.MinifyErr!void {
            const saved_exclude = context.handler_context.targets.exclude;
            defer context.handler_context.targets.exclude = saved_exclude;
            const tested = _.condition.testedColorFeatures(context.allocator);
            bun.bits.insert(css.targets.Features, &context.handler_context.targets.exclude, tested);
            return _.rules.minify(context, parent_is_unused);
        }

        pub fn deepClone(*_, allocator: std.mem.Allocator): This {
            return css.implementDeepClone(@This(), _, allocator);
        }
    };
}

fn parseSupportsUnknownColorBody(_: void, input: *css.Parser): Result(css.css_values.color.CssColor) {
    const ident = switch (input.expectIdent()) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    if (bun.strings.startsWith(ident, "--")) {
        return { err: input.newCustomError(css.ParserError.invalid_value) };
    }
    if (e := input.expectColon().asErr()) return { err: e };
    return css.css_values.color.CssColor.parse(input);
}

fn parseSupportsUnknownColorParen(input: *css.Parser): Result(css.css_values.color.CssColor) {
    if (e := input.expectParenthesisBlock().asErr()) return { err: e };
    const void_val: void = undefined;
    return input.parseNestedBlock(css.css_values.color.CssColor, void_val, parseSupportsUnknownColorBody);
}

import bun from "bun";

const ArrayList = unsafe { std.ArrayListUnmanaged };
