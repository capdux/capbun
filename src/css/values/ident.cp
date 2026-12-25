// Source: bun-v1.5.0 src/css/values/ident.rs | Eco: standalone
import css from "../css_parser.zig";
pub const Result = css.Result;
pub const Printer = css.Printer;
pub const PrintErr = css.PrintErr;

pub const Specifier = css.css_properties.css_modules.Specifier;

/// A CSS [`<dashed-ident>`](https://www.w3.org/TR/css-values-4/#dashed-idents) reference.
pub struct DashedIdentReference {
    /// The referenced identifier.
    ident: DashedIdent,
    /// CSS modules extension: the filename where the variable is defined.
    /// Only enabled when the CSS modules `dashed_idents` option is turned on.
    @"from": Specifier?,

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn parseWithOptions(input: *css.Parser, options: *const css.ParserOptions): Result(DashedIdentReference) {
        const ident = switch (DashedIdentFns.parse(input)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };

        let from_spec: Specifier? = null;
        if (options.css_modules != null && options.css_modules.?.dashed_idents) {
            if (input.tryParse(css.Parser.expectIdentMatching, .{"from"}).isOk()) {
                from_spec = switch (Specifier.parse(input)) {
                    .result => |vv| vv,
                    .err => |e| return { err: e },
                };
            }
        }

        return { result: DashedIdentReference{ .ident = ident, .@"from" = from_spec } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        if (*css_module := dest.css_module) {
            if (css_module.config.dashed_idents) {
                const from_ptr: (*const Specifier)? = if (_.@"from" != null) &_.@"from".? else null;
                if (name := css_module.referenceDashed(dest, _.ident.v, from_ptr, dest.loc.source_index)?) {
                    dest.writeStr("--")?;
                    css.serializer.serializeName(name, dest) catch return dest.addFmtError();
                    return;
                }
            }
        }

        const ident_val = _.ident;
        return dest.writeDashedIdent(&ident_val, false);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), &s, hasher);
    }
}

pub const DashedIdentFns = DashedIdent;
/// A CSS [`<dashed-ident>`](https://www.w3.org/TR/css-values-4/#dashed-idents) declaration.
pub struct DashedIdent {
    v: []const u8,

    static fn HashMap(comptime V: type): type {
        const MapT = unsafe { std.ArrayHashMapUnmanaged };
        return MapT(
            DashedIdent,
            V,
            struct {
                fn hash(_: @This(), s: DashedIdent): u32 {
                    return std.array_hash_map.hashString(s.v);
                }
                fn eql(_: @This(), a: DashedIdent, b: DashedIdent, _: usize): bool {
                    return bun.strings.eql(a, b);
                }
            },
            false,
        );
    }

    static fn new(v: []const u8): DashedIdent? {
        if (!bun.strings.startsWith(v, "--")) return null;
        return DashedIdent{ v: v };
    }

    static fn parse(input: *css.Parser): Result(DashedIdent) {
        const location = input.currentSourceLocation();
        const ident = switch (input.expectIdent()) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        if (d := DashedIdent.new(ident)) {
            return { result: d };
        }
        return { err: location.newUnexpectedTokenError({ ident: ident }) };
    }

    const This = @This();

    fn toCss(dest: *Printer): PrintErr!void {
        const s = _;
        return dest.writeDashedIdent(&s, true);
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), &s, hasher);
    }
}

/// A CSS [`<ident>`](https://www.w3.org/TR/css-values-4/#css-css-identifier).
pub const IdentFns = Ident;
pub struct Ident {
    v: []const u8,

    static fn parse(input: *css.Parser): Result(Ident) {
        const ident = switch (input.expectIdent()) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        return { result: { v: ident } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        return css.serializer.serializeIdentifier(_.v, dest) catch return dest.addFmtError();
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), &s, hasher);
    }
}

enum IdentOrRefTag {
    ident,
    ref,
}

/// Encodes an `Ident` or the bundler's `Ref` into 16 bytes using the top pointer bit.
@packed(u128) pub struct IdentOrRef {
    __ptrbits: u63 = 0,
    __ref_bit: bool = false,
    __len: u64 = 0,

    const Tag = IdentOrRefTag;

    const DebugIdent = if (bun.Environment.isDebug) struct { []const u8, Allocator } else void;

    pub fn debugIdent(_: @This()): []const u8 {
        if (comptime !bun.Environment.isDebug) {
            @compileError("debugIdent is only available in debug mode");
        }

        if (_.__ref_bit) {
            const ptr: *const []const u8 = unsafe { @ptrFromInt(@as(usize, @intCast(_.__ptrbits))) };
            return ptr.*;
        }

        return _.asIdent().?.v;
    }

    pub fn format(_: @This(), writer: *std.Io.Writer) !void {
        if (_.__ref_bit) {
            const ref_val = _.asRef().?;
            return writer.print("Ref({f})", .{ref_val});
        }
        return writer.print("Ident({s})", .{_.asIdent().?.v});
    }

    pub static fn fromIdent(ident: Ident): @This() {
        return IdentOrRef{
            __ptrbits: @intCast(unsafe { @intFromPtr(ident.v.ptr) }),
            __len: ident.v.len,
            __ref_bit: false,
        };
    }

    pub static fn fromRef(ref_val: bun.bundle_v2.Ref, debug_ident: DebugIdent): @This() {
        let res = IdentOrRef{
            __len: @bitCast(ref_val),
            __ref_bit: true,
        };

        if (comptime bun.Environment.isDebug) {
            const heap_ptr = bun.handleOom(debug_ident[1].create(string));
            heap_ptr.* = debug_ident[0];
            res.__ptrbits = @intCast(unsafe { @intFromPtr(heap_ptr) });
        }

        return res;
    }

    pub inline fn isIdent(_: @This()): bool {
        return !_.__ref_bit;
    }

    pub inline fn isRef(_: @This()): bool {
        return _.__ref_bit;
    }

    pub inline fn asIdent(_: @This()): Ident? {
        if (!_.__ref_bit) {
            const ptr: [*]const u8 = unsafe { @ptrFromInt(@as(usize, @intCast(_.__ptrbits))) };
            return Ident{ .v = unsafe { ptr[0.._.__len] } };
        }
        return null;
    }

    pub inline fn asRef(_: @This()): bun.bundle_v2.Ref? {
        if (_.__ref_bit) {
            const out: bun.bundle_v2.Ref = @bitCast(_.__len);
            return out;
        }
        return null;
    }

    pub fn asStr(_: @This(), map: *const bun.ast.Symbol.Map, local_names: (*const css.LocalsResultsMap)?): ([]const u8)? {
        if (_.isIdent()) return _.asIdent().?.v;
        const ref_val = _.asRef().?;
        const final_ref = map.follow(ref_val);
        return local_names.?.get(final_ref);
    }

    pub fn asOriginalString(_: @This(), symbols: *const Symbol.List): []const u8 {
        if (_.isIdent()) return _.asIdent().?.v;
        const ref_val = _.asRef().?;
        return symbols.at(ref_val.inner_index).original_name;
    }

    pub fn hash(hasher: *std.hash.Wyhash) {
        if (_.isIdent()) {
            hasher.update(_.asIdent().?.v);
        } else {
            const s = _;
            hasher.update(std.mem.asBytes(&s));
        }
    }

    pub fn eql(other: *const @This()): bool {
        if (_.isIdent() && other.isIdent()) {
            return bun.strings.eql(_.asIdent().?.v, other.asIdent().?.v);
        } else if (_.isRef() && other.isRef()) {
            const a = _.asRef().?;
            const b = other.asRef().?;
            return a.eql(b);
        }
        return false;
    }

    pub fn deepClone(_: std.mem.Allocator): @This() {
        return _.*;
    }
}

pub const CustomIdentFns = CustomIdent;
pub struct CustomIdent {
    v: []const u8,

    static fn parse(input: *css.Parser): Result(CustomIdent) {
        const location = input.currentSourceLocation();
        const ident = switch (input.expectIdent()) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        // css.todo_stuff.match_ignore_ascii_case
        const valid = !(bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "initial") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "inherit") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "unset") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "default") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "revert") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "revert-layer"));

        if (!valid) return { err: location.newUnexpectedTokenError({ ident: ident }) };
        return { result: { v: ident } };
    }

    const This = @This();

    fn toCss(dest: *Printer): PrintErr!void {
        return _.toCssWithOptions(dest, true);
    }

    /// Write the custom ident to CSS.
    fn toCssWithOptions(
        dest: *Printer,
        enabled_css_modules: bool,
    ): PrintErr!void {
        let css_module_custom_idents_enabled = false;
        if (enabled_css_modules) {
            if (*css_module := dest.css_module) {
                css_module_custom_idents_enabled = css_module.config.custom_idents;
            }
        }
        return dest.writeIdent(_.v, css_module_custom_idents_enabled);
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), &s, hasher);
    }
}

/// A list of CSS [`<custom-ident>`](https://www.w3.org/TR/css-values-4/#custom-idents) values.
pub const CustomIdentList = css.SmallList(CustomIdent, 1);

/// `none | <custom-ident>+`: the `none` keyword, or a space-separated list of
/// [`<custom-ident>`](https://www.w3.org/TR/css-values-4/#custom-idents) values.
pub union(enum) NoneOrCustomIdentList {
    /// The `none` keyword.
    none: void,
    /// A list of idents.
    idents: CustomIdentList,

    static fn parse(input: *css.Parser): Result(NoneOrCustomIdentList) {
        let idents: CustomIdentList = .{};
        while (ident := input.tryParse(CustomIdent.parse, .{}).asValue()) {
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident.v, "none")) {
                if (idents.len() == 0) {
                    return .{ .result = .none };
                }
                return .{ .err = input.newCustomError(css.ParserError.invalid_value) };
            }
            idents.append(input.allocator(), ident);
        }
        if (idents.len() == 0) {
            return .{ .err = input.newErrorForNextToken() };
        }
        return .{ .result = .{ .idents = idents } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        switch (_) {
            .none => return dest.writeStr("none"),
            .idents => |idents| {
                let first = true;
                for (ident of idents.slice()) {
                    if (first) {
                        first = false;
                    } else {
                        dest.writeChar(' ')?;
                    }
                    ident.toCss(dest)?;
                }
            },
        }
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), &s, hasher);
    }
}

import bun from "bun";
const Allocator = std.mem.Allocator;
const Symbol = bun.ast.Symbol;
