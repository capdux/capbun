// Source: bun-v1.5.0 src/aot/ir/print_names.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import print from "./print.cp";
import property_keys from "./property_keys.cp";
import types from "./types.cp";
import wtf8 from "./wtf8.cp";

pub const MAX_TRACKED_INTEGER = gen.MAX_TRACKED_INTEGER;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const Printer = print.Printer;
pub const REWRITTEN_TYPE = print.REWRITTEN_TYPE;
pub const PropertyKeyKind = property_keys.PropertyKeyKind;
pub const WellKnownSymbol = property_keys.WellKnownSymbol;
pub const ClassPart = types.ClassPart;
pub const Primitives = types.Primitives;
pub const TypeFlags = types.TypeFlags;
pub const TypeRef = types.TypeRef;
pub const TypeTable = types.TypeTable;

pub fn printQuoted(out: *std.array_list.Managed(u8), bytes: []const u8)! {
    out.append('"')?;
    let rest: []const u8 = bytes;
    while (rest.len > 0) {
        const first_byte = rest[0];
        const decoded_opt = wtf8.decodeWtf8CodePoint(rest);
        if (decoded := decoded_opt) {
            rest = rest[decoded.length..];
            const cp = decoded.code_point;
            if (cp == '"') {
                out.appendSlice("\\\"")?;
            } else if (cp == '\\') {
                out.appendSlice("\\\\")?;
            } else if (cp == '\n') {
                out.appendSlice("\\n")?;
            } else if (cp >= 0x20 && cp <= 0x7E) {
                out.append(@intCast(cp))?;
            } else {
                const writer = out.writer();
                writer.print("\\u{{{x}}}", .{ cp })?;
            }
        } else {
            const writer = out.writer();
            writer.print("\\x{x:0>2}", .{ first_byte })?;
            rest = rest[1..];
        }
    }
    out.append('"')?;
}

fn printInvalid(out: *std.array_list.Managed(u8), kind: string, number: usize)! {
    out.writer().print("<invalid {s} {d}>", .{ kind, number })?;
}

fn printOptionalU32(out: *std.array_list.Managed(u8), value: u32?)! {
    if (v := value) { out.writer().print("{d}", .{ v })?; } else { out.append('-')?; }
}

fn printOptionalId(comptime I: type, out: *std.array_list.Managed(u8), value: I?)! {
    if (v := value) { out.writer().print("{s}{d}", .{ I.PREFIX, v.toWord() })?; } else { out.append('-')?; }
}

fn namesLayoutOrFunction(type_table: *const TypeTable, ty: TypeRef): bool {
    if (ty.layouts.len > 0 || ty.functions.len > 0) return true;
    for (part of ty.classes) {
        for (content of part.contents.items) {
            if (namesLayoutOrFunction(type_table, type_table.get(content))) {
                return true;
            }
        }
    }
    return false;
}

fn printSymbolName(out: *std.array_list.Managed(u8), symbol: WellKnownSymbol)! {
    const name = symbol.name();
    if (name.len == 0) return;
    out.append(std.ascii.toLower(name[0]))?;
    out.appendSlice(name[1..])?;
}

fn printLowercaseAscii(out: *std.array_list.Managed(u8), text: string)! {
    for (ch of text) {
        out.append(std.ascii.toLower(ch))?;
    }
}

pub fn printBytes(printer: *Printer, bytes: []const u8)! {
    printer.out.append('"')?;
    for (byte of bytes) {
        if (byte < 0x20 || byte > 0x7E || byte == '"' || byte == '\\') {
            const writer = printer.out.writer();
            writer.print("\\x{x:0>2}", .{ byte })?;
        } else {
            printer.out.append(byte)?;
        }
    }
    printer.out.append('"')?;
}

pub fn printDouble(printer: *Printer, value: f64)! {
    if (std.math.isNan(value)) {
        printer.out.appendSlice("NaN")?;
    } else if (std.math.isPositiveInf(value)) {
        printer.out.appendSlice("Infinity")?;
    } else if (std.math.isNegativeInf(value)) {
        printer.out.appendSlice("-Infinity")?;
    } else if (value == 0.0 && std.math.signbit(value)) {
        printer.out.appendSlice("-0")?;
    } else {
        const writer = printer.out.writer();
        writer.print("{d}", .{ value })?;
    }
}

pub fn printString(printer: *Printer, id: StringId)! {
    const strings = printer.names.strings;
    if (id.index() >= strings.len()) {
        printInvalid(printer.out, "string", id.index())?;
        return;
    }
    printQuoted(printer.out, strings.get(id))?;
}

fn printOptionalString(printer: *Printer, id: StringId?)! {
    if (sid := id) {
        printString(printer, sid)?;
    } else {
        printer.out.append('-')?;
    }
}

pub fn printPropertyKey(printer: *Printer, id: PropertyKeyId)! {
    const keys = printer.names.property_keys;
    if (id.index() >= keys.len()) {
        printInvalid(printer.out, "key", id.index())?;
        return;
    }
    const key = keys.get(id);
    switch (key.kind) {
        .Text => printOptionalString(printer, key.text)?,
        .EnginePrivateName => {
            printer.out.append('@')?;
            printOptionalString(printer, key.text)?;
        },
        .ModulePrivateName => {
            printer.out.appendSlice("@#")?;
            printOptionalString(printer, key.text)?;
        },
        .PrivateName => {
            printer.out.append('#')?;
            printOptionalString(printer, key.text)?;
            printer.out.append('@')?;
            printOptionalId(ids.LayoutId, printer.out, key.owner)?;
        },
        .WellKnownSymbol => {
            printer.out.appendSlice("@@")?;
            if (symbol := key.symbol) {
                printSymbolName(printer.out, symbol)?;
            } else {
                printer.out.append('-')?;
            }
        },
        .CreatedSymbol => {
            printer.out.appendSlice("symbol")?;
            if (desc := key.text) {
                printer.out.append('(')?;
                printString(printer, desc)?;
                printer.out.append(')')?;
            }
            printer.out.append('@')?;
            printOptionalId(ids.ModuleId, printer.out, key.module)?;
            printer.out.append(':')?;
            printOptionalU32(printer.out, key.call_number)?;
        },
        .RegisteredSymbol => {
            printer.out.appendSlice("Symbol.for(")?;
            printOptionalString(printer, key.text)?;
            printer.out.append(')')?;
        },
    }
}

fn beginTypePart(printer: *Printer, separator: *string)! {
    printer.out.appendSlice(separator.*)?;
    separator.* = "|";
}

fn printTypeWordPart(printer: *Printer, word: string, separator: *string)! {
    beginTypePart(printer, separator)?;
    printer.out.appendSlice(word)?;
}

fn printIntegerPart(printer: *Printer, minimum: i64, maximum: i64)! {
    const i32_min: i64 = @as(i64, std.math.minInt(i32));
    const i32_max: i64 = @as(i64, std.math.maxInt(i32));
    if (minimum == -MAX_TRACKED_INTEGER && maximum == MAX_TRACKED_INTEGER) {
        printer.out.appendSlice("int")?;
    } else if (minimum == i32_min && maximum == i32_max) {
        printer.out.appendSlice("i32")?;
    } else if (minimum == maximum) {
        const writer = printer.out.writer();
        writer.print("{d}", .{ minimum })?;
    } else {
        const writer = printer.out.writer();
        writer.print("int[{d}, {d}]", .{ minimum, maximum })?;
    }
}

fn printPrimitiveParts(printer: *Printer, ty: TypeRef, separator: *string)! {
    const primitives = ty.primitives;
    if (primitives.contains(Primitives.UNDEFINED)) printTypeWordPart(printer, "undefined", separator)?;
    if (primitives.contains(Primitives.NULL)) printTypeWordPart(printer, "null", separator)?;
    if (primitives.contains(Primitives.BOOLEAN)) {
        printTypeWordPart(printer, "boolean", separator)?;
    } else if (primitives.contains(Primitives.TRUE)) {
        printTypeWordPart(printer, "true", separator)?;
    } else if (primitives.contains(Primitives.FALSE)) {
        printTypeWordPart(printer, "false", separator)?;
    }
    if (primitives.contains(Primitives.NUMBER)) {
        printTypeWordPart(printer, "number", separator)?;
    } else if (rng := ty.integerRange()) {
        beginTypePart(printer, separator)?;
        printIntegerPart(printer, rng.minimum, rng.maximum)?;
    }
    if (primitives.contains(Primitives.STRING)) printTypeWordPart(printer, "string", separator)?;
    if (primitives.contains(Primitives.SYMBOL)) printTypeWordPart(printer, "symbol", separator)?;
    if (primitives.contains(Primitives.BIG_INT)) printTypeWordPart(printer, "bigint", separator)?;
}

struct LiteralSortCtx {
    strings: *const @TypeOf((@as(Printer, undefined)).names.strings.*),
}

fn literalLessThan(ctx: LiteralSortCtx, a: StringId, b: StringId): bool {
    return std.mem.lessThan(u8, ctx.strings.get(a), ctx.strings.get(b));
}

fn printStringLiterals(printer: *Printer, ty: TypeRef, separator: *string)! {
    const strings = printer.names.strings;
    let literals = std.array_list.Managed(StringId).init(printer.out.allocator);
    defer literals.deinit();
    literals.appendSlice(ty.strings)?;
    let all_valid = true;
    for (lit of literals.items) {
        if (lit.index() >= strings.len()) {
            all_valid = false;
            break;
        }
    }
    if (all_valid && literals.items.len > 1) {
        std.mem.sort(StringId, literals.items, LiteralSortCtx{ strings: strings }, literalLessThan);
    }
    for (lit of literals.items) {
        beginTypePart(printer, separator)?;
        printString(printer, lit)?;
    }
}

fn printObjectParts(printer: *Printer, ty: TypeRef, separator: *string)! {
    const writer = printer.out.writer();
    for (layout of ty.layouts) {
        beginTypePart(printer, separator)?;
        writer.print("{s}{d}", .{ ids.LayoutId.PREFIX, layout.toWord() })?;
    }
    if (env_layout := ty.environment) {
        beginTypePart(printer, separator)?;
        writer.print("env {s}{d}", .{ ids.LayoutId.PREFIX, env_layout.toWord() })?;
    }
    for (func of ty.functions) {
        beginTypePart(printer, separator)?;
        writer.print("{s}{d}", .{ ids.FunctionId.PREFIX, func.toWord() })?;
    }
    for (builtin_item of ty.builtins) {
        beginTypePart(printer, separator)?;
        writer.print("builtin({s})", .{ builtin_item.name() })?;
    }
}

fn printClassPart(printer: *Printer, holder: TypeId, part: ClassPart)! {
    printer.out.appendSlice(part.builtin_class.name())?;
    let all_anything = true;
    for (ty of part.contents.items) {
        if (ty.toWord() != TypeTable.ANYTHING.toWord()) {
            all_anything = false;
            break;
        }
    }
    if (all_anything) return;
    printer.out.append('<')?;
    let i: usize = 0;
    while (i < part.contents.items.len) : (i += 1) {
        if (i > 0) printer.out.appendSlice(", ")?;
        const ty = part.contents.items[i];
        if (ty.toWord() < holder.toWord()) {
            printType(printer, ty)?;
        } else {
            printInvalid(printer.out, "type", ty.index())?;
        }
    }
    printer.out.append('>')?;
}

pub fn printType(printer: *Printer, id: TypeId)! {
    const type_table = printer.names.types;
    if (id.index() >= type_table.len()) {
        printInvalid(printer.out, "type", id.index())?;
        return;
    }
    const ty = type_table.get(id);
    if (printer.hides_rewritten_types && namesLayoutOrFunction(type_table, ty)) {
        printer.out.append(REWRITTEN_TYPE)?;
        return;
    }
    let separator: string = "";
    if (ty.isAnything()) {
        printTypeWordPart(printer, "anything", &separator)?;
    } else {
        printPrimitiveParts(printer, ty, &separator)?;
        if (ty.flags.contains(TypeFlags.ANY_OBJECT)) {
            printTypeWordPart(printer, "object", &separator)?;
        } else if (ty.flags.contains(TypeFlags.ANY_FUNCTION)) {
            printTypeWordPart(printer, "function", &separator)?;
        }
    }
    if (ty.primitives.contains(Primitives.ABSENT)) {
        printTypeWordPart(printer, "absent", &separator)?;
    }
    printStringLiterals(printer, ty, &separator)?;
    printObjectParts(printer, ty, &separator)?;
    for (part of ty.classes) {
        beginTypePart(printer, &separator)?;
        printClassPart(printer, id, part)?;
    }
    if (kind := ty.opaque) {
        beginTypePart(printer, &separator)?;
        printLowercaseAscii(printer.out, kind.name())?;
    }
    if (separator.len == 0) {
        printer.out.appendSlice("never")?;
    }
}
