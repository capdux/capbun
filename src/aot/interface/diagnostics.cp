// Source: bun-v1.5.0 src/aot/interface/diagnostics.rs | Eco: standalone

import linked from "./linked.cp";

pub enum Severity: u8 { Error = 0, Warning = 1, Note = 2 }
pub struct InternalError { message: string }
pub const log_diagnostic = linked.bun_aot_log_diagnostic;
