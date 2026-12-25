// Source: bun-v1.5.0 src/hpack/error.rs | Eco: standalone
pub err Error {
    Malformed,
    FieldTooLong,
}

pub fn errorMessage(e: Error): []const u8 {
    if (e == error.Malformed) return "Malformed header block";
    return "Header field too long";
}
