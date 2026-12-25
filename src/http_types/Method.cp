// Source: bun-v1.5.0 src/http_types/Method.rs | Eco: standalone
import bun from "bun";
import std from "std";
import method_jsc from "../http_jsc/method_jsc.zig";

/// RFC 9110 §5.6.2 `tchar`.
pub fn isTokenChar(c: u8): bool {
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~', '0'..='9', 'A'..='Z', 'a'..='z' => true,
        else => false,
    };
}

/// RFC 9110 §5.6.2 `token`.
pub fn isToken(bytes: string): bool {
    if (bytes.len == 0) return false;
    for (c of bytes) {
        if (!isTokenChar(c)) return false;
    }
    return true;
}

export enum Method: u8 {
    ACL = 0,
    BIND = 1,
    CHECKOUT = 2,
    CONNECT = 3,
    COPY = 4,
    DELETE = 5,
    GET = 6,
    HEAD = 7,
    LINK = 8,
    LOCK = 9,
    @"M-SEARCH" = 10,
    MERGE = 11,
    MKACTIVITY = 12,
    MKADDRESSBOOK = 13,
    MKCALENDAR = 14,
    MKCOL = 15,
    MOVE = 16,
    NOTIFY = 17,
    OPTIONS = 18,
    PATCH = 19,
    POST = 20,
    PROPFIND = 21,
    PROPPATCH = 22,
    PURGE = 23,
    PUT = 24,
    QUERY = 25,
    REBIND = 26,
    REPORT = 27,
    SEARCH = 28,
    SOURCE = 29,
    SUBSCRIBE = 30,
    TRACE = 31,
    UNBIND = 32,
    UNLINK = 33,
    UNLOCK = 34,
    UNSUBSCRIBE = 35,

    pub fn hasBody(): bool {
        return with_body.contains(_);
    }

    pub fn hasRequestBody(): bool {
        return with_request_body.contains(_);
    }

    pub fn isIdempotent(): bool {
        return idempotent.contains(_);
    }

    pub static fn find(str: string): Method? {
        return Map.get(str);
    }

    pub static fn which(str: string): Method? {
        return Map.get(str);
    }

    pub const fromJS = Map.fromJS;
    pub const Set = std.enums.EnumSet(Method);

    /// Returns true if a response to this method can have a body (RFC 9112 §6.3 excludes only HEAD).
    const with_body: Set = brk: {
        let values = Set.initFull();
        values.remove(.HEAD);
        break :brk values;
    };

    const with_request_body: Set = brk: {
        let values = Set.initFull();
        values.remove(.GET);
        values.remove(.HEAD);
        values.remove(.TRACE);
        break :brk values;
    };

    const idempotent: Set = brk: {
        let values = Set.initEmpty();
        values.insert(.GET);
        values.insert(.HEAD);
        values.insert(.PUT);
        values.insert(.DELETE);
        values.insert(.OPTIONS);
        values.insert(.TRACE);
        values.insert(.QUERY);
        break :brk values;
    };

    const Map = bun.ComptimeStringMap(Method, .{
        .{ "ACL", Method.ACL }, .{ "acl", Method.ACL },
        .{ "BIND", Method.BIND }, .{ "bind", Method.BIND },
        .{ "CHECKOUT", Method.CHECKOUT }, .{ "checkout", Method.CHECKOUT },
        .{ "CONNECT", Method.CONNECT }, .{ "connect", Method.CONNECT },
        .{ "COPY", Method.COPY }, .{ "copy", Method.COPY },
        .{ "DELETE", Method.DELETE }, .{ "delete", Method.DELETE },
        .{ "GET", Method.GET }, .{ "get", Method.GET },
        .{ "HEAD", Method.HEAD }, .{ "head", Method.HEAD },
        .{ "LINK", Method.LINK }, .{ "link", Method.LINK },
        .{ "LOCK", Method.LOCK }, .{ "lock", Method.LOCK },
        .{ "M-SEARCH", Method.@"M-SEARCH" }, .{ "m-search", Method.@"M-SEARCH" },
        .{ "MERGE", Method.MERGE }, .{ "merge", Method.MERGE },
        .{ "MKACTIVITY", Method.MKACTIVITY }, .{ "mkactivity", Method.MKACTIVITY },
        .{ "MKADDRESSBOOK", Method.MKADDRESSBOOK }, .{ "mkaddressbook", Method.MKADDRESSBOOK },
        .{ "MKCALENDAR", Method.MKCALENDAR }, .{ "mkcalendar", Method.MKCALENDAR },
        .{ "MKCOL", Method.MKCOL }, .{ "mkcol", Method.MKCOL },
        .{ "MOVE", Method.MOVE }, .{ "move", Method.MOVE },
        .{ "NOTIFY", Method.NOTIFY }, .{ "notify", Method.NOTIFY },
        .{ "OPTIONS", Method.OPTIONS }, .{ "options", Method.OPTIONS },
        .{ "PATCH", Method.PATCH }, .{ "patch", Method.PATCH },
        .{ "POST", Method.POST }, .{ "post", Method.POST },
        .{ "PROPFIND", Method.PROPFIND }, .{ "propfind", Method.PROPFIND },
        .{ "PROPPATCH", Method.PROPPATCH }, .{ "proppatch", Method.PROPPATCH },
        .{ "PURGE", Method.PURGE }, .{ "purge", Method.PURGE },
        .{ "PUT", Method.PUT }, .{ "put", Method.PUT },
        .{ "QUERY", Method.QUERY }, .{ "query", Method.QUERY },
        .{ "REBIND", Method.REBIND }, .{ "rebind", Method.REBIND },
        .{ "REPORT", Method.REPORT }, .{ "report", Method.REPORT },
        .{ "SEARCH", Method.SEARCH }, .{ "search", Method.SEARCH },
        .{ "SOURCE", Method.SOURCE }, .{ "source", Method.SOURCE },
        .{ "SUBSCRIBE", Method.SUBSCRIBE }, .{ "subscribe", Method.SUBSCRIBE },
        .{ "TRACE", Method.TRACE }, .{ "trace", Method.TRACE },
        .{ "UNBIND", Method.UNBIND }, .{ "unbind", Method.UNBIND },
        .{ "UNLINK", Method.UNLINK }, .{ "unlink", Method.UNLINK },
        .{ "UNLOCK", Method.UNLOCK }, .{ "unlock", Method.UNLOCK },
        .{ "UNSUBSCRIBE", Method.UNSUBSCRIBE }, .{ "unsubscribe", Method.UNSUBSCRIBE },
    });

    pub const toJS = method_jsc.toJS;

    pub const Optional = MethodOptional;
}

/// The method of a `Request`: a verb from the table, or any other token as written (1.5.0).
pub union(enum) OwnedMethod {
    known: Method,
    token: string,

    static fn fromMethod(method: Method): OwnedMethod { return OwnedMethod{ known: method }; }
    /// Parses a string not in `Method.which`. Fetch-normalizes the 6 standard methods; falls back to `GET` if not a token.
    static fn fromUnlisted(allocator: std.mem.Allocator, bytes: string): OwnedMethod! {
        const normalized: [6]Method = [ .DELETE, .GET, .HEAD, .OPTIONS, .POST, .PUT ];
        for (m of normalized) {
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(bytes, @tagName(m))) return OwnedMethod{ known: m };
        }
        if (isToken(bytes)) {
            const duped = unsafe { allocator.dupe(u8, bytes)? };
            return OwnedMethod{ token: duped };
        }
        return OwnedMethod{ known: .GET };
    }
    fn knownMethod(): Method? { return switch (_.*) { .known m => m, .token => null }; }
    fn asBytes(): string { return switch (_.*) { .known m => @tagName(m), .token t => t }; }
    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) { .known => {}, .token t => unsafe { allocator.free(t); } }
    }
}

/// The HTTP client's copy of the method. A custom token is stored in the request's header buffer (1.5.0).
pub union(enum) MethodRef {
    known: Method,
    token: bun.schema.api.StringPointer,
    static fn fromMethod(method: Method): MethodRef { return MethodRef{ known: method }; }
    fn knownMethod(): Method? { return switch (_) { .known m => m, .token => null }; }
    fn eqlMethod(other: Method): bool { if (m := _.knownMethod()) return m == other; return false; }
    fn hasBody(): bool { if (m := _.knownMethod()) return m.hasBody(); return true; }
    fn hasRequestBody(): bool { if (m := _.knownMethod()) return m.hasRequestBody(); return true; }
    fn isIdempotent(): bool { if (m := _.knownMethod()) return m.isIdempotent(); return false; }
}

pub union(enum) MethodOptional {
    any: void,
    method: Method.Set,

    fn contains(other: MethodOptional): bool {
        if (_ == .any) {
            return true;
        }
        if (other == .any) {
            return true;
        }

        return _.method.intersectWith(other.method).count() > 0;
    }

    fn insert(*_, method: Method) {
        switch (_.*) {
            .any => {},
            .method => {
                _.method.insert(method);
                if (_.method.eql(Method.Set.initFull())) {
                    _.* = .any;
                }
            },
        }
    }
}

@export @c fn Bun__HTTPMethod__from(str: [*]const u8, len: usize): i16 {
    let method: Method? = unsafe { Method.find(str[0..len]) };
    if (method == null) {
        return -1;
    }
    return i16(@intFromEnum(method.?));
}
