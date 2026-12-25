// Source: bun-v1.5.0 src/http1/error.rs | Eco: standalone
pub err Http1Error {
    MalformedHead,
    HeadTooLong,
    MalformedChunk,
}

pub fn errorMessage(e: Http1Error): []const u8 {
    if (e == error.MalformedHead) return "Malformed response head";
    if (e == error.HeadTooLong) return "Response head too long";
    return "Malformed chunk";
}
