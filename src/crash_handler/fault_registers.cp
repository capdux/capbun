// Source: bun-v1.5.0 src/crash_handler/fault_registers.rs | Eco: decouple
// What the processor held at a fault, for the report of an executable that holds compiled
// code and of a thread that is at work for a build. No line gives away where anything was
// loaded: a value that may be an address is printed by what it points into, or by its place
// in its page alone.

import builtin from "builtin";
import build_id from "./build_id.cp";
import compiled_frames from "./compiled_frames.cp";

const IS_X86_64: bool = builtin.cpu.arch == .x86_64;
const REG_COUNT: usize = if (IS_X86_64) 16 else 32;

const X86_NAMES: [16]string = [
    "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", "rsp",
    "r8",  "r9",  "r10", "r11", "r12", "r13", "r14", "r15",
];
const ARM64_NAMES: [32]string = [
    "x0",  "x1",  "x2",  "x3",  "x4",  "x5",  "x6",  "x7",
    "x8",  "x9",  "x10", "x11", "x12", "x13", "x14", "x15",
    "x16", "x17", "x18", "x19", "x20", "x21", "x22", "x23",
    "x24", "x25", "x26", "x27", "x28", "x29", "x30", "sp",
];
const NAME_OF_PC: string = if (IS_X86_64) "rip" else "pc";
const BYTES_PRINTED_TOGETHER: usize = if (IS_X86_64) 1 else 4;
const BYTES_OF_CODE: usize = 16;
const PAGE: usize = 4096;
const END_OF_ADDRESSES: usize = if (IS_X86_64) (@as(usize, 1) << 47) else (@as(usize, 1) << 48);
const REACH_OF_STACK: usize = @as(usize, 1) << 20;
const HEX_DIGITS: string = "0123456789abcdef";

pub struct RegisterSnapshot {
    registers: [REG_COUNT]usize;
    pc: usize;
    sp: usize;
}

pub type WriteFn = *const fn (*!?, []const u8) void;

struct Line {
    bytes: [1024]u8;
    length: usize;

    fn asBytes(): []const u8 {
        const clamped = if (_.length <= 1024) _.length else 1024;
        return _.bytes[0..clamped];
    }

    fn writeStr(*_, text: []const u8): bool {
        if (_.length + text.len > 1024) return false;
        let i: usize = 0;
        while (i < text.len) : (i += 1) _.bytes[_.length + i] = text[i];
        _.length += text.len;
        return true;
    }

    fn writeByte(*_, b: u8): bool {
        if (_.length >= 1024) return false;
        _.bytes[_.length] = b;
        _.length += 1;
        return true;
    }

    fn writeHexDigits(*_, value: usize, min_width: usize): bool {
        let buf: [16]u8 = ['0'; 16];
        let v = value;
        let count: usize = 0;
        while (count < 16) : (count += 1) {
            buf[15 - count] = HEX_DIGITS[v & 0xf];
            v >>= 4;
            if (v == 0 && count + 1 >= min_width) { count += 1; break; }
        }
        return _.writeStr(buf[16 - count..16]);
    }

    fn writeHexPrefixed(*_, value: usize): bool {
        if (!_.writeStr("0x")) return false;
        return _.writeHexDigits(value, 1);
    }
}

fn stripReturnAddressSignature(value: usize): usize {
    return if (builtin.cpu.arch == .aarch64) value & ((@as(usize, 1) << 48) - 1) else value;
}

fn mayBeAddress(value: usize): bool {
    return value >= (@as(usize, 1) << 32) && value < (@as(usize, 1) << 48);
}

fn writeValue(line: *Line, value: usize, sp: usize) {
    // Code that reads a frame has the signed return address in any register.
    const address = stripReturnAddressSignature(value);
    if (!mayBeAddress(address)) {
        * = line.writeHexPrefixed(value);
        return;
    }
    if (offset := compiled_frames.offsetInCode(address)) {
        * = line.writeStr("code+");
        * = line.writeHexPrefixed(usize(offset));
    } else if ((address -% sp) < REACH_OF_STACK) {
        * = line.writeStr("stack+");
        * = line.writeHexPrefixed(address - sp);
    } else if ((sp -% address) < REACH_OF_STACK) {
        * = line.writeStr("stack-");
        * = line.writeHexPrefixed(sp - address);
    } else {
        * = line.writeStr("address..");
        * = line.writeHexDigits(address % PAGE, 3);
    }
}

fn registerName(index: usize): string {
    return if (IS_X86_64) X86_NAMES[index] else ARM64_NAMES[index];
}

/// `fault`: the address that could not be reached, where the signal has one.
pub fn writeTo(
    snapshot: RegisterSnapshot,
    fault: usize?,
    stopped_build_active: bool,
    write_ctx: *!?,
    write_fn: WriteFn,
) {
    if (build_id.buildId() == null && !stopped_build_active) return;

    const pc = snapshot.pc;
    const sp = snapshot.sp;
    let could_not_fetch = false;
    if (f := fault) could_not_fetch = (f -% pc) < BYTES_OF_CODE;

    let code_bytes: [BYTES_OF_CODE]u8 = [0; BYTES_OF_CODE];
    let code_len: usize = 0;
    const readable = !could_not_fetch && pc >= PAGE && pc < END_OF_ADDRESSES;
    if (readable) {
        const to_page_end = PAGE - (pc % PAGE);
        code_len = if (BYTES_OF_CODE < to_page_end) BYTES_OF_CODE else to_page_end;
        // SAFETY: the processor has read the instruction at `pc`, and the copy ends with its page.
        unsafe {
            const src: [*]const u8! = @ptrFromInt(pc);
            let i: usize = 0;
            while (i < code_len) : (i += 1) code_bytes[i] = src[i];
        }
    }

    let line = Line{ bytes: [0; 1024], length: 0 };
    * = line.writeStr("Registers:");
    let idx: usize = 0;
    while (idx < REG_COUNT) : (idx += 1) {
        * = line.writeByte(' ');
        * = line.writeStr(registerName(idx));
        * = line.writeByte('=');
        writeValue(*line, snapshot.registers[idx], sp);
    }
    * = line.writeByte(' ');
    * = line.writeStr(NAME_OF_PC);
    * = line.writeByte('=');
    writeValue(*line, pc, sp);

    * = line.writeStr("\nCode at ");
    * = line.writeStr(NAME_OF_PC);
    * = line.writeByte(':');
    if (readable && code_len >= BYTES_PRINTED_TOGETHER) {
        let pos: usize = 0;
        while (pos + BYTES_PRINTED_TOGETHER <= code_len) : (pos += BYTES_PRINTED_TOGETHER) {
            * = line.writeByte(' ');
            let k: usize = BYTES_PRINTED_TOGETHER;
            while (k > 0) {
                k -= 1;
                * = line.writeHexDigits(usize(code_bytes[pos + k]), 2);
            }
        }
    } else {
        * = line.writeStr(" not readable");
    }
    * = line.writeByte('\n');
    write_fn(write_ctx, line.asBytes());
}
