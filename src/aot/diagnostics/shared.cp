// Source: bun-v1.5.0 src/aot/diagnostics/shared.rs | Eco: decouple

import messages from "../../sema/messages.cp";

pub const Category = messages.Category;

pub enum Severity: u8 {
    Error,
    Warning,
    Note,

    fn category(): Category {
        return switch (_) {
            .Error => .Error,
            .Warning, .Note => .Warning,
        };
    }
}

pub struct InternalError {
    stage: u8,
    message: std.array_list.Managed(u8),

    ~init() {
        _.message.deinit();
    }
}
