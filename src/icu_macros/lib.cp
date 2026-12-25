// Source: bun-v1.5.0 src/icu_macros/lib.rs | Eco: standalone
//! `#[capi]` forwards to `export!` in src/icu/capi/ffi/export.rs.
pub const export_macro_path: string = "crate::capi::ffi::export!";

pub fn capiForward(function_tokens: string, out: []u8): usize {
    const p = export_macro_path;
    const total = p.len + function_tokens.len + 2;
    if (out.len < total) return 0;
    @memcpy(out[0..p.len], p);
    out[p.len] = '{';
    @memcpy(out[p.len + 1..p.len + 1 + function_tokens.len], function_tokens);
    out[total - 1] = '}';
    return total;
}
