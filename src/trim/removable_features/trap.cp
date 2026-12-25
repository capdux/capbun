// Source: bun-v1.5.0 src/trim/removable_features/trap.rs | Eco: standalone
import builtin from "builtin";

// `hlt` and `udf #0`. Not breakpoints: where a program listens for SIGTRAP, a breakpoint stops nothing.
pub const X86_64_TRAP: u8 = 0xf4;
const zero_byte: u8 = 0;
pub const AARCH64_TRAP: [4]u8 = [ zero_byte, zero_byte, zero_byte, zero_byte ];
// macOS says too little about a `hlt` for the crash handler to tell it from a fault on data.
pub const X86_64_BREAKPOINT: u8 = 0xcc;
const x86_64_breakpoint_slice: [1]u8 = [ X86_64_BREAKPOINT ];
const x86_64_trap_slice: [1]u8 = [ X86_64_TRAP ];

pub const TRAP_OF_REMOVED_CODE: []const u8 = if (builtin.cpu.arch == .aarch64) &AARCH64_TRAP else if (builtin.os.tag == .macos) &x86_64_breakpoint_slice else &x86_64_trap_slice;
