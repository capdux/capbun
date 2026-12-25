// Source: bun-v1.5.0 src/aot/ir/print_body.rs | Eco: standalone

import body_mod from "./body.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";
import print_mod from "./print.cp";

pub const BlockView = body_mod.BlockView;
pub const Body = body_mod.Body;
pub const TargetView = body_mod.TargetView;
pub const TerminatorView = body_mod.TerminatorView;
pub const ValueView = body_mod.ValueView;
pub const BlockFrequency = gen.BlockFrequency;
pub const BlockRole = gen.BlockRole;
pub const ValueId = ids.ValueId;
pub const Printer = print_mod.Printer;

pub fn printBody(printer: *Printer, body: Body)! {
    if (body.block_count == 0) return;
    printer.writeStr(" {\n")?;
    if (body.checkStream()) {
        let it = body.blocks();
        while (block := it.next()) {
            printBlock(printer, block)?;
        }
    } else {
        printer.writeFmt("  <invalid body {d}>\n", .{ body.code.items.len })?;
    }
    printer.writeByte('}')?;
}

fn printBlock(printer: *Printer, block: BlockView)! {
    printer.writeFmt("  {s}{d}(", .{ ids.BlockId.PREFIX, block.id.toWord() })?;
    let param_it = block.parameterTypes();
    let p_idx: usize = 0;
    while (ty_opt := param_it.next()) : (p_idx += 1) {
        if (p_idx > 0) printer.writeStr(", ")?;
        const value = ValueId.new(block.first_parameter.index() + p_idx);
        printer.writeFmt("{s}{d}", .{ ValueId.PREFIX, value.toWord() })?;
        if (ty := ty_opt) {
            printer.writeStr(": ")?;
            printer.printType(ty)?;
        }
    }
    printer.writeByte(')')?;
    if (block.role != BlockRole.default()) {
        printer.writeFmt(" role={s}", .{ block.role.name() })?;
    }
    if (subject := block.subject) {
        printer.writeFmt(" subject={s}{d}", .{ ValueId.PREFIX, subject.toWord() })?;
    }
    if (handler := block.handler()) {
        printer.writeStr(" handler=")?;
        printTarget(printer, handler)?;
    }
    if (block.frequency != BlockFrequency.default()) {
        printer.writeFmt(" frequency={s}", .{ block.frequency.name() })?;
    }
    printer.writeStr(":\n")?;
    let val_it = block.values();
    while (value := val_it.next()) {
        printValue(printer, value)?;
    }
    printTerminator(printer, block.terminator())?;
}

fn printValue(printer: *Printer, value: ValueView)! {
    printer.writeStr("    ")?;
    if (value.opcode.hasResult()) {
        printer.writeFmt("{s}{d} = ", .{ ValueId.PREFIX, value.id.toWord() })?;
    }
    printer.writeStr(value.opcode.name())?;
    gen.printValueFields(value.opcode, value.fields, printer)?;
    printPosition(printer, value.position)?;
    printPosition(printer, value.second_position)?;
    printer.writeByte('\n')?;
}

fn printTerminator(printer: *Printer, terminator: TerminatorView)! {
    const kind = terminator.kind;
    printer.writeFmt("    {s}", .{ kind.name() })?;
    gen.printTerminatorFields(kind, terminator.fields, printer)?;
    const target_count = terminator.targetCount();
    if (target_count > 0) {
        printer.writeStr(" -> ")?;
        let t_it = terminator.targets();
        let t_idx: usize = 0;
        while (target := t_it.next()) : (t_idx += 1) {
            if (t_idx > 0) printer.writeStr(", ")?;
            const name = kind.targetName(t_idx, target_count) ?? "<invalid target>";
            printer.writeStr(name)?;
            printer.writeByte(' ')?;
            printTarget(printer, target)?;
        }
    }
    printPosition(printer, terminator.position)?;
    printer.writeByte('\n')?;
}

fn printTarget(printer: *Printer, target: TargetView)! {
    printer.writeFmt("{s}{d}(", .{ ids.BlockId.PREFIX, target.block.toWord() })?;
    let arg_it = target.arguments();
    let has_arguments = false;
    let a_idx: usize = 0;
    while (argument := arg_it.next()) : (a_idx += 1) {
        if (a_idx > 0) printer.writeStr(", ")?;
        has_arguments = true;
        printer.writeFmt("{s}{d}", .{ ValueId.PREFIX, argument.toWord() })?;
    }
    if (target.proofs.len > 0) {
        printer.writeStr(if (has_arguments) " | " else "| ")?;
        let pr_idx: usize = 0;
        while (pr_idx < target.proofs.len) : (pr_idx += 1) {
            if (pr_idx > 0) printer.writeStr(", ")?;
            printer.writeFmt("{s}{d}", .{ ValueId.PREFIX, target.proofs[pr_idx].toWord() })?;
        }
    }
    printer.writeByte(')')?;
}

fn printPosition(printer: *Printer, position: u32?)! {
    if (pos := position) {
        printer.writeFmt(" @{d}", .{ pos })?;
    }
}
