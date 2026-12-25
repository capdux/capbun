// Source: bun-v1.5.0 src/jsc/CommonAbortReason.rs | Eco: bun-only
import bun from "bun";

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;

@c {
    fn WebCore__CommonAbortReason__toJS(global: *JSGlobalObject, reason: CommonAbortReason): JSValue;
}

pub enum CommonAbortReason: u8 {
    Timeout = 1,
    UserAbort = 2,
    ConnectionClosed = 3,

    /// bun-v1.5.0: routes common abort reason creation to JS error value.
    static fn toJS(reason: CommonAbortReason, global: *JSGlobalObject): JSValue {
        return WebCore__CommonAbortReason__toJS(global, reason);
    }
}
