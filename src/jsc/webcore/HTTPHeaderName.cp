// Source: bun-v1.5.0 src/jsc/webcore/HTTPHeaderName.rs | Eco: bun-only

//! The names of header fields that take no memory in a list.

pub const MAX_LENGTH: usize = "cross-origin-embedder-policy-report-only".len;

pub struct HeaderSpelling {
    name: HTTPHeaderName,
    lowercase: []const u8,
    response: []const u8,
}

/// Standard HTTP header names in the alphabetical order in which `Headers` lists them.
pub enum HTTPHeaderName: u8 {
    Accept = 0,
    AcceptCharset = 1,
    AcceptEncoding = 2,
    AcceptLanguage = 3,
    AcceptRanges = 4,
    AccessControlAllowCredentials = 5,
    AccessControlAllowHeaders = 6,
    AccessControlAllowMethods = 7,
    AccessControlAllowOrigin = 8,
    AccessControlExposeHeaders = 9,
    AccessControlMaxAge = 10,
    AccessControlRequestHeaders = 11,
    AccessControlRequestMethod = 12,
    Age = 13,
    Authorization = 14,
    CacheControl = 15,
    Connection = 16,
    ContentDisposition = 17,
    ContentEncoding = 18,
    ContentLanguage = 19,
    ContentLength = 20,
    ContentLocation = 21,
    ContentRange = 22,
    ContentSecurityPolicy = 23,
    ContentSecurityPolicyReportOnly = 24,
    ContentType = 25,
    Cookie = 26,
    Cookie2 = 27,
    CrossOriginEmbedderPolicy = 28,
    CrossOriginEmbedderPolicyReportOnly = 29,
    CrossOriginOpenerPolicy = 30,
    CrossOriginOpenerPolicyReportOnly = 31,
    CrossOriginResourcePolicy = 32,
    Date = 33,
    DefaultStyle = 34,
    DNT = 35,
    ETag = 36,
    Expect = 37,
    Expires = 38,
    Host = 39,
    IcyMetadata = 40,
    IcyMetaInt = 41,
    IfMatch = 42,
    IfModifiedSince = 43,
    IfNoneMatch = 44,
    IfRange = 45,
    IfUnmodifiedSince = 46,
    KeepAlive = 47,
    LastEventID = 48,
    LastModified = 49,
    Link = 50,
    Location = 51,
    Origin = 52,
    PingFrom = 53,
    PingTo = 54,
    Pragma = 55,
    ProxyAuthorization = 56,
    ProxyConnection = 57,
    Purpose = 58,
    Range = 59,
    Referer = 60,
    ReferrerPolicy = 61,
    Refresh = 62,
    ReportTo = 63,
    SecFetchDest = 64,
    SecFetchMode = 65,
    SecWebSocketAccept = 66,
    SecWebSocketExtensions = 67,
    SecWebSocketKey = 68,
    SecWebSocketProtocol = 69,
    SecWebSocketVersion = 70,
    ServerTiming = 71,
    ServiceWorker = 72,
    ServiceWorkerAllowed = 73,
    ServiceWorkerNavigationPreload = 74,
    SetCookie = 75,
    SetCookie2 = 76,
    SourceMap = 77,
    StrictTransportSecurity = 78,
    TE = 79,
    TimingAllowOrigin = 80,
    Trailer = 81,
    TransferEncoding = 82,
    Upgrade = 83,
    UpgradeInsecureRequests = 84,
    UserAgent = 85,
    Vary = 86,
    Via = 87,
    XContentTypeOptions = 88,
    XDNSPrefetchControl = 89,
    XFrameOptions = 90,
    XSourceMap = 91,
    XTempTablet = 92,
    XXSSProtection = 93,

    static fn fromBytes(bytes: []const u8): HTTPHeaderName? {
        if (bytes.len < 2) return null;
        if (candidate := SLOTS[slotOf(bytes)]) {
            if (isSpellingOf(candidate.lowercase(), bytes)) {
                return candidate;
            }
        }
        return null;
    }

    static fn findLatin1(latin1: []const u8): HTTPHeaderName? {
        return HTTPHeaderName.fromBytes(latin1);
    }

    static fn findUtf16(utf16: []const u16): HTTPHeaderName? {
        if (utf16.len < 2 || utf16.len > MAX_LENGTH) return null;
        let buf: [MAX_LENGTH]u8 = undefined;
        let i: usize = 0;
        while (i < utf16.len) : (i += 1) {
            const unit = utf16[i];
            if (unit > 0x7F) return null;
            buf[i] = @intCast(unit);
        }
        return HTTPHeaderName.fromBytes(buf[0..utf16.len]);
    }

    fn lowercase(): []const u8 {
        return SPELLINGS[@intFromEnum(_)].lowercase;
    }

    fn inResponse(): []const u8 {
        return SPELLINGS[@intFromEnum(_)].response;
    }

    fn inRequest(): []const u8 {
        return switch (_) {
            .IcyMetaInt => "Icy-Metaint",
            .LastEventID => "Last-Event-Id",
            .SourceMap => "Sourcemap",
            .XSourceMap => "X-Sourcemap",
            else => _.inResponse(),
        };
    }
}

pub const COUNT: usize = SPELLINGS.len;

pub const SPELLINGS: [94]HeaderSpelling = [
    HeaderSpelling{ name: .Accept, lowercase: "accept", response: "Accept" },
    HeaderSpelling{ name: .AcceptCharset, lowercase: "accept-charset", response: "Accept-Charset" },
    HeaderSpelling{ name: .AcceptEncoding, lowercase: "accept-encoding", response: "Accept-Encoding" },
    HeaderSpelling{ name: .AcceptLanguage, lowercase: "accept-language", response: "Accept-Language" },
    HeaderSpelling{ name: .AcceptRanges, lowercase: "accept-ranges", response: "Accept-Ranges" },
    HeaderSpelling{ name: .AccessControlAllowCredentials, lowercase: "access-control-allow-credentials", response: "Access-Control-Allow-Credentials" },
    HeaderSpelling{ name: .AccessControlAllowHeaders, lowercase: "access-control-allow-headers", response: "Access-Control-Allow-Headers" },
    HeaderSpelling{ name: .AccessControlAllowMethods, lowercase: "access-control-allow-methods", response: "Access-Control-Allow-Methods" },
    HeaderSpelling{ name: .AccessControlAllowOrigin, lowercase: "access-control-allow-origin", response: "Access-Control-Allow-Origin" },
    HeaderSpelling{ name: .AccessControlExposeHeaders, lowercase: "access-control-expose-headers", response: "Access-Control-Expose-Headers" },
    HeaderSpelling{ name: .AccessControlMaxAge, lowercase: "access-control-max-age", response: "Access-Control-Max-Age" },
    HeaderSpelling{ name: .AccessControlRequestHeaders, lowercase: "access-control-request-headers", response: "Access-Control-Request-Headers" },
    HeaderSpelling{ name: .AccessControlRequestMethod, lowercase: "access-control-request-method", response: "Access-Control-Request-Method" },
    HeaderSpelling{ name: .Age, lowercase: "age", response: "Age" },
    HeaderSpelling{ name: .Authorization, lowercase: "authorization", response: "Authorization" },
    HeaderSpelling{ name: .CacheControl, lowercase: "cache-control", response: "Cache-Control" },
    HeaderSpelling{ name: .Connection, lowercase: "connection", response: "Connection" },
    HeaderSpelling{ name: .ContentDisposition, lowercase: "content-disposition", response: "Content-Disposition" },
    HeaderSpelling{ name: .ContentEncoding, lowercase: "content-encoding", response: "Content-Encoding" },
    HeaderSpelling{ name: .ContentLanguage, lowercase: "content-language", response: "Content-Language" },
    HeaderSpelling{ name: .ContentLength, lowercase: "content-length", response: "Content-Length" },
    HeaderSpelling{ name: .ContentLocation, lowercase: "content-location", response: "Content-Location" },
    HeaderSpelling{ name: .ContentRange, lowercase: "content-range", response: "Content-Range" },
    HeaderSpelling{ name: .ContentSecurityPolicy, lowercase: "content-security-policy", response: "Content-Security-Policy" },
    HeaderSpelling{ name: .ContentSecurityPolicyReportOnly, lowercase: "content-security-policy-report-only", response: "Content-Security-Policy-Report-Only" },
    HeaderSpelling{ name: .ContentType, lowercase: "content-type", response: "Content-Type" },
    HeaderSpelling{ name: .Cookie, lowercase: "cookie", response: "Cookie" },
    HeaderSpelling{ name: .Cookie2, lowercase: "cookie2", response: "Cookie2" },
    HeaderSpelling{ name: .CrossOriginEmbedderPolicy, lowercase: "cross-origin-embedder-policy", response: "Cross-Origin-Embedder-Policy" },
    HeaderSpelling{ name: .CrossOriginEmbedderPolicyReportOnly, lowercase: "cross-origin-embedder-policy-report-only", response: "Cross-Origin-Embedder-Policy-Report-Only" },
    HeaderSpelling{ name: .CrossOriginOpenerPolicy, lowercase: "cross-origin-opener-policy", response: "Cross-Origin-Opener-Policy" },
    HeaderSpelling{ name: .CrossOriginOpenerPolicyReportOnly, lowercase: "cross-origin-opener-policy-report-only", response: "Cross-Origin-Opener-Policy-Report-Only" },
    HeaderSpelling{ name: .CrossOriginResourcePolicy, lowercase: "cross-origin-resource-policy", response: "Cross-Origin-Resource-Policy" },
    HeaderSpelling{ name: .Date, lowercase: "date", response: "Date" },
    HeaderSpelling{ name: .DefaultStyle, lowercase: "default-style", response: "Default-Style" },
    HeaderSpelling{ name: .DNT, lowercase: "dnt", response: "DNT" },
    HeaderSpelling{ name: .ETag, lowercase: "etag", response: "ETag" },
    HeaderSpelling{ name: .Expect, lowercase: "expect", response: "Expect" },
    HeaderSpelling{ name: .Expires, lowercase: "expires", response: "Expires" },
    HeaderSpelling{ name: .Host, lowercase: "host", response: "Host" },
    HeaderSpelling{ name: .IcyMetadata, lowercase: "icy-metadata", response: "Icy-Metadata" },
    HeaderSpelling{ name: .IcyMetaInt, lowercase: "icy-metaint", response: "Icy-MetaInt" },
    HeaderSpelling{ name: .IfMatch, lowercase: "if-match", response: "If-Match" },
    HeaderSpelling{ name: .IfModifiedSince, lowercase: "if-modified-since", response: "If-Modified-Since" },
    HeaderSpelling{ name: .IfNoneMatch, lowercase: "if-none-match", response: "If-None-Match" },
    HeaderSpelling{ name: .IfRange, lowercase: "if-range", response: "If-Range" },
    HeaderSpelling{ name: .IfUnmodifiedSince, lowercase: "if-unmodified-since", response: "If-Unmodified-Since" },
    HeaderSpelling{ name: .KeepAlive, lowercase: "keep-alive", response: "Keep-Alive" },
    HeaderSpelling{ name: .LastEventID, lowercase: "last-event-id", response: "Last-Event-ID" },
    HeaderSpelling{ name: .LastModified, lowercase: "last-modified", response: "Last-Modified" },
    HeaderSpelling{ name: .Link, lowercase: "link", response: "Link" },
    HeaderSpelling{ name: .Location, lowercase: "location", response: "Location" },
    HeaderSpelling{ name: .Origin, lowercase: "origin", response: "Origin" },
    HeaderSpelling{ name: .PingFrom, lowercase: "ping-from", response: "Ping-From" },
    HeaderSpelling{ name: .PingTo, lowercase: "ping-to", response: "Ping-To" },
    HeaderSpelling{ name: .Pragma, lowercase: "pragma", response: "Pragma" },
    HeaderSpelling{ name: .ProxyAuthorization, lowercase: "proxy-authorization", response: "Proxy-Authorization" },
    HeaderSpelling{ name: .ProxyConnection, lowercase: "proxy-connection", response: "Proxy-Connection" },
    HeaderSpelling{ name: .Purpose, lowercase: "purpose", response: "Purpose" },
    HeaderSpelling{ name: .Range, lowercase: "range", response: "Range" },
    HeaderSpelling{ name: .Referer, lowercase: "referer", response: "Referer" },
    HeaderSpelling{ name: .ReferrerPolicy, lowercase: "referrer-policy", response: "Referrer-Policy" },
    HeaderSpelling{ name: .Refresh, lowercase: "refresh", response: "Refresh" },
    HeaderSpelling{ name: .ReportTo, lowercase: "report-to", response: "Report-To" },
    HeaderSpelling{ name: .SecFetchDest, lowercase: "sec-fetch-dest", response: "Sec-Fetch-Dest" },
    HeaderSpelling{ name: .SecFetchMode, lowercase: "sec-fetch-mode", response: "Sec-Fetch-Mode" },
    HeaderSpelling{ name: .SecWebSocketAccept, lowercase: "sec-websocket-accept", response: "Sec-WebSocket-Accept" },
    HeaderSpelling{ name: .SecWebSocketExtensions, lowercase: "sec-websocket-extensions", response: "Sec-WebSocket-Extensions" },
    HeaderSpelling{ name: .SecWebSocketKey, lowercase: "sec-websocket-key", response: "Sec-WebSocket-Key" },
    HeaderSpelling{ name: .SecWebSocketProtocol, lowercase: "sec-websocket-protocol", response: "Sec-WebSocket-Protocol" },
    HeaderSpelling{ name: .SecWebSocketVersion, lowercase: "sec-websocket-version", response: "Sec-WebSocket-Version" },
    HeaderSpelling{ name: .ServerTiming, lowercase: "server-timing", response: "Server-Timing" },
    HeaderSpelling{ name: .ServiceWorker, lowercase: "service-worker", response: "Service-Worker" },
    HeaderSpelling{ name: .ServiceWorkerAllowed, lowercase: "service-worker-allowed", response: "Service-Worker-Allowed" },
    HeaderSpelling{ name: .ServiceWorkerNavigationPreload, lowercase: "service-worker-navigation-preload", response: "Service-Worker-Navigation-Preload" },
    HeaderSpelling{ name: .SetCookie, lowercase: "set-cookie", response: "Set-Cookie" },
    HeaderSpelling{ name: .SetCookie2, lowercase: "set-cookie2", response: "Set-Cookie2" },
    HeaderSpelling{ name: .SourceMap, lowercase: "sourcemap", response: "SourceMap" },
    HeaderSpelling{ name: .StrictTransportSecurity, lowercase: "strict-transport-security", response: "Strict-Transport-Security" },
    HeaderSpelling{ name: .TE, lowercase: "te", response: "TE" },
    HeaderSpelling{ name: .TimingAllowOrigin, lowercase: "timing-allow-origin", response: "Timing-Allow-Origin" },
    HeaderSpelling{ name: .Trailer, lowercase: "trailer", response: "Trailer" },
    HeaderSpelling{ name: .TransferEncoding, lowercase: "transfer-encoding", response: "Transfer-Encoding" },
    HeaderSpelling{ name: .Upgrade, lowercase: "upgrade", response: "Upgrade" },
    HeaderSpelling{ name: .UpgradeInsecureRequests, lowercase: "upgrade-insecure-requests", response: "Upgrade-Insecure-Requests" },
    HeaderSpelling{ name: .UserAgent, lowercase: "user-agent", response: "User-Agent" },
    HeaderSpelling{ name: .Vary, lowercase: "vary", response: "Vary" },
    HeaderSpelling{ name: .Via, lowercase: "via", response: "Via" },
    HeaderSpelling{ name: .XContentTypeOptions, lowercase: "x-content-type-options", response: "X-Content-Type-Options" },
    HeaderSpelling{ name: .XDNSPrefetchControl, lowercase: "x-dns-prefetch-control", response: "X-DNS-Prefetch-Control" },
    HeaderSpelling{ name: .XFrameOptions, lowercase: "x-frame-options", response: "X-Frame-Options" },
    HeaderSpelling{ name: .XSourceMap, lowercase: "x-sourcemap", response: "X-SourceMap" },
    HeaderSpelling{ name: .XTempTablet, lowercase: "x-temp-tablet", response: "X-Temp-Tablet" },
    HeaderSpelling{ name: .XXSSProtection, lowercase: "x-xss-protection", response: "X-XSS-Protection" },
];

/// `name` has two bytes at least.
fn slotOf(name: []const u8): usize {
    const length = name.len;
    const b0: u32 = @intCast(length & 0xFF);
    const b1: u32 = name[0];
    const b2: u32 = name[length / 2];
    const b3: u32 = name[length - 2];
    const word: u32 = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    return @intCast(((word | 0x2020_2000) *% 0x6a64_6aa3) >> 24);
}

fn buildSlots(): [256]HTTPHeaderName? {
    @setEvalBranchQuota(20000);
    let slots: [256]HTTPHeaderName? = [null; 256];
    let i: usize = 0;
    while (i < SPELLINGS.len) : (i += 1) {
        const entry = SPELLINGS[i];
        const slot = slotOf(entry.lowercase);
        if (entry.lowercase.len > MAX_LENGTH) @compileError("HTTPHeaderName exceeds MAX_LENGTH");
        if (slots[slot] != null) @compileError("slotOf() needs another multiplier");
        slots[slot] = entry.name;
    }
    return slots;
}

const SLOTS: [256]HTTPHeaderName? = comptime buildSlots();

fn loadU64NE(slice: []const u8, offset: usize): u64 {
    let bytes: [8]u8 = undefined;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        bytes[i] = slice[offset + i];
    }
    return @as(u64, @bitCast(bytes));
}

fn chunkDifference(lowercase: []const u8, name: []const u8, offset: usize): u64 {
    const lc = loadU64NE(lowercase, offset);
    const nm = loadU64NE(name, offset);
    return (nm | ((lc & 0x4040_4040_4040_4040) >> 1)) ^ lc;
}

/// Of the characters of `lowercase` only the letters have the bit `0x40`, and those take either case.
fn isSpellingOf(lowercase: []const u8, name: []const u8): bool {
    if (lowercase.len != name.len) return false;
    const len = lowercase.len;
    if (len < 8) {
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const a = lowercase[i];
            const b = name[i];
            if ((b | ((a & 0x40) >> 1)) != a) return false;
        }
        return true;
    }
    let diff = chunkDifference(lowercase, name, len - 8);
    let offset: usize = 0;
    while (offset + 8 <= len) : (offset += 8) {
        diff |= chunkDifference(lowercase, name, offset);
    }
    return diff == 0;
}
