// Source: bun-v1.5.0 src/http1/message/method.rs | Eco: standalone

pub const GET: u8 = 1;
pub const POST: u8 = 3;
pub const CONNECT: u8 = 5;
pub const OPTIONS: u8 = 6;
pub const SOURCE: u8 = 33;
pub const PRI: u8 = 34;
pub const DESCRIBE: u8 = 35;
pub const FLUSH: u8 = 45;

// Keep in sync with `binding(m: "http_parser")` in packages/bun-types/overrides.d.ts.
pub const METHOD_NAMES: [47][]const u8 = [
    "DELETE",
    "GET",
    "HEAD",
    "POST",
    "PUT",
    "CONNECT",
    "OPTIONS",
    "TRACE",
    "COPY",
    "LOCK",
    "MKCOL",
    "MOVE",
    "PROPFIND",
    "PROPPATCH",
    "SEARCH",
    "UNLOCK",
    "BIND",
    "REBIND",
    "UNBIND",
    "ACL",
    "REPORT",
    "MKACTIVITY",
    "CHECKOUT",
    "MERGE",
    "M-SEARCH",
    "NOTIFY",
    "SUBSCRIBE",
    "UNSUBSCRIBE",
    "PATCH",
    "PURGE",
    "MKCALENDAR",
    "LINK",
    "UNLINK",
    "SOURCE",
    "PRI",
    "DESCRIBE",
    "ANNOUNCE",
    "SETUP",
    "PLAY",
    "PAUSE",
    "TEARDOWN",
    "GET_PARAMETER",
    "SET_PARAMETER",
    "REDIRECT",
    "RECORD",
    "FLUSH",
    "QUERY",
];

/// What a request line can start with. A method is the position of its name.
pub fn methodNames(): []const []const u8 {
    return METHOD_NAMES[0..];
}

/// Resolves an exact method name to its numeric method code.
pub fn parseMethod(name: []const u8): u8? {
    let i: usize = 0;
    while (i < METHOD_NAMES.len) : (i += 1) {
        if (std.mem.eql(u8, METHOD_NAMES[i], name)) return @intCast(i);
    }
    return null;
}

/// Whether an HTTP/1 message can have the method.
pub fn isHttp1Method(method: u8): bool {
    return !(method >= PRI && method <= FLUSH);
}

/// The start of a name that is `prefix` and then `byte`.
pub fn extendPrefix(prefix: []const u8, byte: u8): ([]const u8)? {
    for (name of METHOD_NAMES) {
        if (name.len > prefix.len && std.mem.startsWith(u8, name, prefix) && name[prefix.len] == byte) {
            return name[0..prefix.len + 1];
        }
    }
    return null;
}
