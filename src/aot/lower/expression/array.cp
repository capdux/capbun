// Source: bun-v1.5.0 src/aot/lower/expression/array.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";
import ir_generated from "../../ir/generated.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const RegExpFlags = ir_generated.RegExpFlags;
pub const ExprId = u32;
pub const Atom = u32;

pub const TOO_MANY_NESTED_DISJUNCTIONS: string =
    "Invalid regular expression: too many nested disjunctions";

pub enum RegExpLiteralCreation {
    FromRecord,
    NeverBuilt,
    DependsOnStack,
}

pub struct RegExpFlagBits {
    bits: u8 = 0,

    const HAS_INDICES: u8 = 1 << 0;
    const GLOBAL: u8 = 1 << 1;
    const IGNORE_CASE: u8 = 1 << 2;
    const MULTILINE: u8 = 1 << 3;
    const DOT_ALL: u8 = 1 << 4;
    const UNICODE: u8 = 1 << 5;
    const UNICODE_SETS: u8 = 1 << 6;
    const STICKY: u8 = 1 << 7;
    const ALL: u8 = 0xFF;

    fn contains(flag: u8): bool {
        return (_.bits & flag) != 0;
    }

    fn add(*_, flag: u8) {
        _.bits |= flag;
    }

    fn without(flag: u8): RegExpFlagBits {
        return RegExpFlagBits{ bits: _.bits & ~flag };
    }

    fn eql(other: RegExpFlagBits): bool {
        return _.bits == other.bits;
    }
}

pub fn regexp_flags(letters: []const u8): RegExpFlagBits? {
    let flags = RegExpFlagBits{ bits: 0 };
    for (letter of letters) {
        const flag: u8 = switch (letter) {
            'd' => RegExpFlagBits.HAS_INDICES,
            'g' => RegExpFlagBits.GLOBAL,
            'i' => RegExpFlagBits.IGNORE_CASE,
            'm' => RegExpFlagBits.MULTILINE,
            's' => RegExpFlagBits.DOT_ALL,
            'u' => RegExpFlagBits.UNICODE,
            'v' => RegExpFlagBits.UNICODE_SETS,
            'y' => RegExpFlagBits.STICKY,
            else => return null,
        };
        if (flags.contains(flag)) {
            return null;
        }
        flags.add(flag);
    }
    if (flags.contains(RegExpFlagBits.UNICODE) && flags.contains(RegExpFlagBits.UNICODE_SETS)) {
        return null;
    }
    return flags;
}

fn emit_regexp_construction(
    lowering: auto,
    pattern: StringId,
    letters: []const u8,
): ValueId {
    const letters_id = lowering.file.intern_bytes(letters);
    const constructor = lowering.emit_builtin_itself(BuiltinId.RegExp);
    const pattern_val = lowering.builder.string(pattern);
    const letters_val = lowering.builder.string(letters_id);
    const args: [2]ValueId = [pattern_val, letters_val];
    return lowering.emit_construct_values(constructor, args[0..], null);
}

fn emit_syntax_error(
    lowering: auto,
    message: []const u8,
): ValueId {
    const message_id = lowering.file.intern_bytes(message);
    const message_val = lowering.builder.string(message_id);
    const constructor = lowering.emit_builtin_itself(BuiltinId.SyntaxError);
    const args: [1]ValueId = [message_val];
    return lowering.emit_construct_values(constructor, args[0..], null);
}

fn emit_deeply_nested_regexp(
    lowering: auto,
    pattern: StringId,
    letters: []const u8,
): ValueId {
    const after = lowering.create_block();
    const handler = lowering.begin_handler();
    const created = emit_regexp_construction(lowering, pattern, letters);
    lowering.end_handler(handler);
    lowering.jump(after);

    lowering.continue_in(handler.block());
    * = lowering.builder.catch_value();
    const syntax_err = emit_syntax_error(lowering, TOO_MANY_NESTED_DISJUNCTIONS);
    lowering.builder.throw(syntax_err);

    lowering.continue_in(after);
    return created;
}

pub fn lower_array_literal(
    allocator: std.mem.Allocator,
    lowering: auto,
    literal: ExprId,
    elements_list: auto,
): ValueId! {
    const hir = lowering.file.hir;
    const contents = lowering.file.array_literal_contents(literal);
    let elements = std.array_list.Managed(ExprId).init(allocator);
    defer elements.deinit();
    for (el of hir.ids(elements_list)) {
        elements.append(el)?;
    }
    let empty_prefix: [0]ValueId = undefined;
    return lower_elements(
        allocator,
        lowering,
        contents,
        empty_prefix[0..0],
        elements.items,
        hir.exprAt(literal).pos,
    );
}

pub fn lower_regexp_literal(
    lowering: auto,
    literal: ExprId,
    pattern: Atom,
    flags_atom: Atom,
    engine: auto,
): ValueId {
    if (lowering.file.is_invalid_regexp_literal_left_out(literal)) {
        const empty = lowering.file.intern_bytes("(?:)");
        return lowering.builder.new_reg_exp(empty, RegExpFlags.default());
    }
    const letters = lowering.file.queries.atom_bytes(flags_atom);
    const parsed_flags = regexp_flags(letters);
    if (parsed_flags == null) {
        const span = lowering.file.span_of_expr(literal);
        const diag_args: [1][]const u8 = [letters];
        lowering.file.diagnostics.report_invalid_regexp_flags(span, diag_args[0..]);
        return lowering.builder.emit_undefined();
    }
    const flags = parsed_flags.?;
    const written = lowering.file.queries.atom_bytes(pattern);
    const is_known = lowering.file.is_in_known_evaluation(literal);
    const printed_opt = if (is_known) null else lowering.file.regexp_pattern_as_printed(written);
    const text = if (printed := printed_opt) printed.slice() else written;
    const creation = engine.classify_regexp_literal(text, letters);
    if (creation == RegExpLiteralCreation.NeverBuilt) {
        if (message := engine.describe_regexp_construction_error(text, letters)) {
            const syntax_err = emit_syntax_error(lowering, message);
            lowering.emit_throw(syntax_err);
            return lowering.builder.emit_undefined();
        }
    }
    const pattern_id = if (printed := printed_opt)
        lowering.file.intern_bytes(printed.slice())
    else
        lowering.file.intern_atom(pattern);
    return switch (creation) {
        .FromRecord => lowering.builder.new_reg_exp(pattern_id, flags),
        .NeverBuilt => emit_regexp_construction(lowering, pattern_id, letters),
        .DependsOnStack => emit_deeply_nested_regexp(lowering, pattern_id, letters),
    };
}

pub fn lower_argument_list(
    allocator: std.mem.Allocator,
    lowering: auto,
    prefix: []const ValueId,
    arguments: []const ExprId,
    position: u32,
): ValueId! {
    return lower_elements(
        allocator,
        lowering,
        lowering.file.anything_type_id(),
        prefix,
        arguments,
        position,
    );
}

pub fn lower_elements(
    allocator: std.mem.Allocator,
    lowering: auto,
    contents: TypeId,
    prefix: []const ValueId,
    elements: []const ExprId,
    position: u32,
): ValueId! {
    const hir = lowering.file.hir;
    let holes = std.array_list.Managed(u32).init(allocator);
    defer holes.deinit();
    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    values.appendSlice(prefix)?;
    let length: u32 = u32(prefix.len);
    let idx: usize = 0;
    while (idx < elements.len) {
        const element = elements[idx];
        if (!lowering.may_wait_with(values.items.len - prefix.len)) {
            break;
        }
        switch (hir.exprAt(element).kind) {
            .Spread => break,
            .Missing => holes.append(length)?,
            else => values.append(lowering.lower_expression(element))?,
        }
        length += 1;
        idx += 1;
    }
    lowering.set_position(position);
    const array = lowering.builder.new_array(contents, holes.items, values.items);
    while (idx < elements.len) : (idx += 1) {
        lower_appended_element(allocator, lowering, array, elements[idx])?;
    }
    return array;
}

fn lower_appended_spread(
    allocator: std.mem.Allocator,
    lowering: auto,
    array: ValueId,
    spread: ExprId,
    iterable: ExprId,
)! {
    const hir = lowering.file.hir;
    if (!ends_in_array_literal(allocator, lowering.file, iterable)?) {
        const position = hir.exprAt(spread).pos + 3;
        const lowered_iter = lowering.lower_expression(iterable);
        lowering.set_position(position);
        lowering.builder.append_spread(array, lowered_iter);
        return;
    }
    if (!lowering.enter_nesting(hir.exprAt(iterable).pos)) {
        return;
    }
    const counted = lowering.enter_counted_expression(iterable);
    switch (hir.exprAt(iterable).kind) {
        .Array elements => {
            for (element of hir.ids(elements)) {
                lower_appended_element(allocator, lowering, array, element)?;
            }
        }
        .Cond cond => {
            const branches = hir.branches(cond.branches);
            const if_true = lowering.create_block();
            const if_false = lowering.create_block();
            const join = lowering.create_block();
            lowering.lower_condition(cond.test_expr, if_true, if_false);

            lowering.continue_in(if_true);
            lower_appended_spread(allocator, lowering, array, spread, branches.yes)?;
            lowering.jump(join);

            lowering.continue_in(if_false);
            lower_appended_spread(allocator, lowering, array, spread, branches.no)?;
            lowering.jump(join);

            lowering.continue_in(join);
        }
        else => unreachable,
    }
    lowering.leave_counted_expression(counted);
    lowering.leave_nesting();
}

fn lower_appended_element(
    allocator: std.mem.Allocator,
    lowering: auto,
    array: ValueId,
    element: ExprId,
)! {
    const hir = lowering.file.hir;
    const position = hir.exprAt(element).pos;
    switch (hir.exprAt(element).kind) {
        .Spread iterable => {
            lower_appended_spread(allocator, lowering, array, element, iterable)?;
        }
        .Missing => {
            lowering.set_position(position);
            lowering.builder.append_hole(array);
        }
        else => {
            const value = lowering.lower_expression(element);
            lowering.set_position(position);
            lowering.builder.append_element(array, value);
        }
    }
}

pub fn ends_in_array_literal(
    allocator: std.mem.Allocator,
    file: auto,
    iterable: ExprId,
): bool! {
    const hir = file.hir;
    if (!file.is_array_iterator_protocol_intact()) {
        return false;
    }
    let pending = std.array_list.Managed(ExprId).init(allocator);
    defer pending.deinit();
    pending.append(iterable)?;
    while (pending.items.len > 0) {
        const candidate = pending.pop().?;
        if (file.is_statically_resolved(candidate) || file.is_simplified(candidate)) {
            continue;
        }
        switch (hir.exprAt(candidate).kind) {
            .Array elements => {
                let has_hole = false;
                for (el of hir.ids(elements)) {
                    switch (hir.exprAt(el).kind) {
                        .Missing => {
                            has_hole = true;
                            break;
                        }
                        else => {}
                    }
                }
                if (!has_hole) {
                    return true;
                }
            }
            .Cond cond => {
                const branches = hir.branches(cond.branches);
                const decisions = file.decisions();
                if (!decisions.is_dead_expr(branches.yes) && !decisions.is_dead_expr(branches.no)) {
                    pending.append(branches.no)?;
                    pending.append(branches.yes)?;
                }
            }
            else => {}
        }
    }
    return false;
}
