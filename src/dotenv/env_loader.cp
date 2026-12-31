// Source: bun-v1.5.0 src/dotenv/env_loader.rs | Eco: standalone
import Fs from "../resolver/fs.zig";
import * as url_mod from "../url/url.zig";
import * as which_mod from "../which/which.zig";
import bun from "bun";

const URL = url_mod.URL;
const which = which_mod.which;
const Environment = bun.Environment;
const OOM = bun.OOM;
const Output = bun.Output;
const analytics = bun.analytics;
const logger = bun.logger;
const s3 = bun.S3;
const strings = bun.strings;
const api = bun.schema.api;

let empty_u8: [0]u8 = undefined;
let empty_files: [0][]const u8 = undefined;

fn isEmptyish(value: []const u8): bool { return value.len == 0 || strings.eqlComptime(value, "\"\"") || strings.eqlComptime(value, "''"); }

fn s3EndpointWithoutHost(allocator: std.mem.Allocator, name: []const u8, value: []const u8): []const u8 {
    if (strings.indexOfChar(value, '@') != null) return bun.handleOom(std.fmt.allocPrint(allocator, "Invalid S3 endpoint. {s} has no host", .{name}));
    const line = value[0..(strings.indexOfAny(value, "\r\n") ?? value.len)];
    const shown = if (line.len > 28) line[0..25] else line;
    const cut: []const u8 = if (shown.len < value.len) "..." else "";
    return bun.handleOom(std.fmt.allocPrint(allocator, "Invalid S3 endpoint. {s} {f}{s} has no host", .{ name, bun.fmt.quote(shown), cut }));
}

enum DotEnvFileSuffix {
    development,
    production,
    @"test",
}

pub struct DirEntryKeys {
    has_env: bool = false,
    has_env_local: bool = false,
    has_env_dev: bool = false,
    has_env_dev_local: bool = false,
    has_env_prod: bool = false,
    has_env_prod_local: bool = false,
    has_env_test: bool = false,
    has_env_test_local: bool = false,

    pub static fn fromDirEntry(entry: *const Fs.FileSystem.DirEntry): DirEntryKeys {
        return {
            has_env: entry.hasComptimeQuery(".env"),
            has_env_local: entry.hasComptimeQuery(".env.local"),
            has_env_dev: entry.hasComptimeQuery(".env.development"),
            has_env_dev_local: entry.hasComptimeQuery(".env.development.local"),
            has_env_prod: entry.hasComptimeQuery(".env.production"),
            has_env_prod_local: entry.hasComptimeQuery(".env.production.local"),
            has_env_test: entry.hasComptimeQuery(".env.test"),
            has_env_test_local: entry.hasComptimeQuery(".env.test.local"),
        };
    }

    pub fn hasComptimeQuery(comptime query_str: auto): bool {
        if (comptime strings.eqlComptime(query_str, ".env")) return _.has_env;
        if (comptime strings.eqlComptime(query_str, ".env.local")) return _.has_env_local;
        if (comptime strings.eqlComptime(query_str, ".env.development")) return _.has_env_dev;
        if (comptime strings.eqlComptime(query_str, ".env.development.local")) return _.has_env_dev_local;
        if (comptime strings.eqlComptime(query_str, ".env.production")) return _.has_env_prod;
        if (comptime strings.eqlComptime(query_str, ".env.production.local")) return _.has_env_prod_local;
        if (comptime strings.eqlComptime(query_str, ".env.test")) return _.has_env_test;
        if (comptime strings.eqlComptime(query_str, ".env.test.local")) return _.has_env_test_local;
        @compileError("Unexpected comptime query: " ++ query_str);
    }
}

pub struct Loader {
    map: *EnvMap,
    allocator: std.mem.Allocator,

    @".env.local": (logger.Source)? = null,
    @".env.development": (logger.Source)? = null,
    @".env.production": (logger.Source)? = null,
    @".env.test": (logger.Source)? = null,
    @".env.development.local": (logger.Source)? = null,
    @".env.production.local": (logger.Source)? = null,
    @".env.test.local": (logger.Source)? = null,
    @".env": (logger.Source)? = null,

    // only populated with files specified explicitly (e.g. --env-file arg)
    custom_files_loaded: bun.StringArrayHashMap(logger.Source),

    quiet: bool = false,
    quiet_loaded_files: bool = false,

    did_load_process: bool = false,
    reject_unauthorized: bool? = null,

    aws_credentials: (s3.S3Credentials)? = null,
    s3_endpoint_error: ([]const u8)? = null,

    fn iterator(): EnvMap.HashTable.Iterator {
        return _.map.iterator();
    }

    fn has(input: []const u8): bool {
        const maybe_value = _.get(input);
        if (maybe_value == null) return false;
        const value = maybe_value.?;
        if (value.len == 0) return false;

        return !strings.eqlComptime(value, "\"\"") && !strings.eqlComptime(value, "''") && !strings.eqlComptime(value, "0") && !strings.eqlComptime(value, "false");
    }

    /// As if the process had started with this `NODE_ENV` and `BUN_ENV` (1.5.0).
    fn setNodeEnv(*_, value: []const u8)! { _.loadProcess()?; _.map.put("NODE_ENV", value)?; _.map.put("BUN_ENV", value)?; }
    fn s3EndpointError(): ([]const u8)? { return _.s3_endpoint_error; }
    fn filesOfVariable(name: []const u8): []const []const u8 { * = name; return empty_files[0..0]; }

    fn isProduction(): bool {
        const maybe_env = _.get("BUN_ENV") ?? _.get("NODE_ENV");
        if (maybe_env == null) return false;
        const env = maybe_env.?;
        return strings.eqlComptime(env, "production");
    }

    fn isTest(): bool {
        const maybe_env = _.get("BUN_ENV") ?? _.get("NODE_ENV");
        if (maybe_env == null) return false;
        const env = maybe_env.?;
        return strings.eqlComptime(env, "test");
    }

    fn getNodePath(*_, fs: *Fs.FileSystem, buf: *bun.PathBuffer): ([:0]const u8)? {
        // Check NODE || npm_node_execpath env var, but only use it if the file actually exists
        if (node := _.get("NODE") ?? _.get("npm_node_execpath")) {
            if (node.len > 0 && node.len < bun.MAX_PATH_BYTES) {
                @memcpy(buf[0..node.len], node);
                buf[node.len] = 0;
                if (bun.sys.isExecutableFilePath(buf[0..node.len :0])) {
                    return buf[0..node.len :0];
                }
            }
        }

        const path_val = _.get("PATH");
        if (path_val == null) return null;
        if (node := which(buf, path_val.?, fs.top_level_dir, "node")) {
            return node;
        }

        return null;
    }

    fn isCI(): bool {
        return (_.get("CI") ??
            _.get("TDDIUM") ??
            _.get("GITHUB_ACTIONS") ??
            _.get("JENKINS_URL") ??
            _.get("bamboo.buildKey")) != null;
    }

    fn loadTracy() {
        const _self = _;
        * = _self;
    }

    fn getS3Credentials(*_): s3.S3Credentials {
        if (credentials := _.aws_credentials) {
            return credentials;
        }

        let accessKeyId: []const u8 = "";
        let secretAccessKey: []const u8 = "";
        let region: []const u8 = "";
        let endpoint: []const u8 = "";
        let bucket: []const u8 = "";
        let session_token: []const u8 = "";
        let insecure_http: bool = false;

        if (access_key := _.get("S3_ACCESS_KEY_ID")) {
            accessKeyId = access_key;
        } else if (access_key := _.get("AWS_ACCESS_KEY_ID")) {
            accessKeyId = access_key;
        }
        if (access_key := _.get("S3_SECRET_ACCESS_KEY")) {
            secretAccessKey = access_key;
        } else if (access_key := _.get("AWS_SECRET_ACCESS_KEY")) {
            secretAccessKey = access_key;
        }

        if (region_ := _.get("S3_REGION")) {
            region = region_;
        } else if (region_ := _.get("AWS_REGION")) {
            region = region_;
        }
        let endpoint_has_no_host = false;
        if (endpoint_ := _.get("S3_ENDPOINT")) {
            if (parsed := s3.S3Credentials.parseEndpoint(_.allocator, endpoint_) catch null) {
                endpoint = parsed.host_with_path;
                insecure_http = parsed.insecure_http;
            } else if (!isEmptyish(endpoint_)) {
                const url = bun.URL.parse(endpoint_);
                const is_hostless_file = url.isFile() && url.port.len == 0 && strings.eqlComptime(url.hostname, "localhost");
                endpoint = if (is_hostless_file) "" else url.hostWithPath();
                insecure_http = url.isHTTP();
                if (endpoint.len == 0) {
                    endpoint_has_no_host = true;
                    _.s3_endpoint_error = s3EndpointWithoutHost(_.allocator, "S3_ENDPOINT", endpoint_);
                }
            }
        } else if (endpoint_ := _.get("AWS_ENDPOINT")) {
            if (parsed := s3.S3Credentials.parseEndpoint(_.allocator, endpoint_) catch null) {
                endpoint = parsed.host_with_path;
                insecure_http = parsed.insecure_http;
            } else if (!isEmptyish(endpoint_)) {
                const url = bun.URL.parse(endpoint_);
                const is_hostless_file = url.isFile() && url.port.len == 0 && strings.eqlComptime(url.hostname, "localhost");
                endpoint = if (is_hostless_file) "" else url.hostWithPath();
                insecure_http = url.isHTTP();
                if (endpoint.len == 0) {
                    endpoint_has_no_host = true;
                    _.s3_endpoint_error = s3EndpointWithoutHost(_.allocator, "AWS_ENDPOINT", endpoint_);
                }
            }
        }
        if (bucket_ := _.get("S3_BUCKET")) {
            bucket = bucket_;
        } else if (bucket_ := _.get("AWS_BUCKET")) {
            bucket = bucket_;
        }
        if (token := _.get("S3_SESSION_TOKEN")) {
            session_token = token;
        } else if (token := _.get("AWS_SESSION_TOKEN")) {
            session_token = token;
        }
        _.aws_credentials = .{
            .ref_count = .init(),
            .accessKeyId = accessKeyId,
            .secretAccessKey = secretAccessKey,
            .region = region,
            .endpoint = endpoint,
            .endpoint_has_no_host = endpoint_has_no_host,
            .bucket = bucket,
            .sessionToken = session_token,
            .insecure_http = insecure_http,
        };

        return _.aws_credentials.?;
    }
    /// Checks whether `NODE_TLS_REJECT_UNAUTHORIZED` is set to `0` || `false`.
    ///
    /// **Prefer VirtualMachine.getTLSRejectUnauthorized()** for JavaScript, as individual workers could have different settings.
    fn getTLSRejectUnauthorized(*_): bool {
        if (reject_unauthorized := _.reject_unauthorized) {
            return reject_unauthorized;
        }
        if (reject := _.get("NODE_TLS_REJECT_UNAUTHORIZED")) {
            if (strings.eql(reject, "0")) {
                _.reject_unauthorized = false;
                return false;
            }
            if (strings.eql(reject, "false")) {
                _.reject_unauthorized = false;
                return false;
            }
        }
        // default: true
        _.reject_unauthorized = true;
        return true;
    }

    fn isSocksProxy(p: []const u8): bool {
        const schemes: [5][]const u8 = [
            "socks4://",
            "socks4a://",
            "socks5://",
            "socks5h://",
            "socks://",
        ];
        for (s of schemes) {
            if (p.len >= s.len && strings.eqlCaseInsensitiveASCII(p[0..s.len], s, true)) {
                return true;
            }
        }
        return false;
    }

    fn parseStrictU16(s: []const u8): u16? {
        if (s.len == 0) return null;
        let val: u32 = 0;
        for (c of s) {
            if (c < '0' || c > '9') return null;
            val = val * 10 + @as(u32, c - '0');
            if (val > 65535) return null;
        }
        return @intCast(val);
    }

    fn parseStrictIPv4(s: []const u8): ([4]u8)? {
        let out: [4]u8 = undefined;
        let idx: usize = 0;
        let it = std.mem.splitScalar(u8, s, '.');
        while (part := it.next()) {
            if (idx >= 4 || part.len == 0 || part.len > 3) return null;
            if (part.len > 1 && part[0] == '0') return null;
            let v: u16 = 0;
            for (c of part) {
                if (c < '0' || c > '9') return null;
                v = v * 10 + @as(u16, c - '0');
            }
            if (v > 255) return null;
            out[idx] = @intCast(v);
            idx += 1;
        }
        if (idx != 4) return null;
        return out;
    }

    fn parseHexGroup(s: []const u8): u16? {
        if (s.len == 0 || s.len > 4) return null;
        let v: u16 = 0;
        for (c of s) {
            const d: u16 = if (c >= '0' && c <= '9')
                @as(u16, c - '0')
            else if (c >= 'a' && c <= 'f')
                @as(u16, c - 'a' + 10)
            else if (c >= 'A' && c <= 'F')
                @as(u16, c - 'A' + 10)
            else
                return null;
            v = (v << 4) | d;
        }
        return v;
    }

    fn parseIPv6Side(s: []const u8, buf: *[16]u8, out_len: *usize, allow_v4: bool): bool {
        out_len.* = 0;
        if (s.len == 0) return true;
        let it = std.mem.splitScalar(u8, s, ':');
        while (part := it.next()) {
            if (part.len == 0) return false;
            if (std.mem.indexOfScalar(u8, part, '.') != null) {
                if (!allow_v4 || it.next() != null || out_len.* + 4 > 16) return false;
                const v4 = parseStrictIPv4(part) ?? return false;
                @memcpy(buf[out_len.* .. out_len.* + 4], &v4);
                out_len.* += 4;
                return true;
            }
            if (out_len.* + 2 > 16) return false;
            const g = parseHexGroup(part) ?? return false;
            buf[out_len.*] = @intCast(g >> 8);
            buf[out_len.* + 1] = @intCast(g & 0xFF);
            out_len.* += 2;
        }
        return true;
    }

    fn parseStrictIPv6(s: []const u8): ([16]u8)? {
        if (s.len < 2 || std.mem.indexOfScalar(u8, s, ':') == null) return null;
        let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let left_len: usize = 0;
        let right_len: usize = 0;
        let left: [16]u8 = undefined;
        let right: [16]u8 = undefined;
        let has_dc = false;

        if (dc := std.mem.indexOf(u8, s, "::")) {
            has_dc = true;
            if (std.mem.indexOf(u8, s[dc + 2 ..], "::") != null) return null;
            if (!parseIPv6Side(s[0..dc], &left, &left_len, false)) return null;
            if (!parseIPv6Side(s[dc + 2 ..], &right, &right_len, true)) return null;
            if (left_len + right_len >= 16) return null;
        } else {
            if (!parseIPv6Side(s, &left, &left_len, true)) return null;
            if (left_len != 16) return null;
        }

        if (left_len > 0) @memcpy(out[0..left_len], left[0..left_len]);
        if (has_dc && right_len > 0) @memcpy(out[16 - right_len .. 16], right[0..right_len]);
        return out;
    }

    fn isMappedV4(a: [16]u8): bool {
        let i: usize = 0;
        while (i < 10) : (i += 1) {
            if (a[i] != 0) return false;
        }
        return a[10] == 0xFF && a[11] == 0xFF;
    }

    fn toMappedV4(v4: [4]u8): [16]u8 {
        return [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, v4[0], v4[1], v4[2], v4[3]];
    }

    fn prefixMatches(a: []const u8, b: []const u8, bits: u8): bool {
        const full: usize = bits / 8;
        const rem: u3 = @intCast(bits % 8);
        if (full > 0 && !std.mem.eql(u8, a[0..full], b[0..full])) return false;
        if (rem == 0) return true;
        const mask: u8 = @as(u8, 0xFF) << @as(u3, @intCast(8 - @as(u8, rem)));
        return (a[full] & mask) == (b[full] & mask);
    }

    fn stripOneTrailingDot(s: []const u8): []const u8 {
        return if (s.len > 0 && s[s.len - 1] == '.') s[0 .. s.len - 1] else s;
    }

    fn extractHostPort(host: []const u8): u16? {
        if (strings.startsWithChar(host, '[')) {
            if (idx := std.mem.indexOf(u8, host, "]:")) {
                return parseStrictU16(host[idx + 2 ..]);
            }
            return null;
        }
        if (std.mem.count(u8, host, ":") == 1) {
            if (idx := std.mem.indexOfScalar(u8, host, ':')) {
                return parseStrictU16(host[idx + 1 ..]);
            }
        }
        return null;
    }

    fn getHttpProxyFor(*_, url: URL): URL? {
        return _.getHttpProxy(url.isHTTP(), url.hostname, url.host);
    }

    fn hasHTTPProxy(): bool {
        return _.has("http_proxy") || _.has("HTTP_PROXY") ||
            _.has("https_proxy") || _.has("HTTPS_PROXY") ||
            _.has("all_proxy") || _.has("ALL_PROXY");
    }

    fn getNonEmptyEnv(lower: []const u8, upper: []const u8): ([]const u8)? {
        if (p := _.get(lower)) {
            if (!isEmptyish(p)) return p;
        }
        if (p := _.get(upper)) {
            if (!isEmptyish(p)) return p;
        }
        return null;
    }

    fn getHttpProxy(*_, is_http: bool, hostname: ([]const u8)?, host: ([]const u8)?): URL? {
        const scheme_proxy = if (is_http)
            _.getNonEmptyEnv("http_proxy", "HTTP_PROXY")
        else
            _.getNonEmptyEnv("https_proxy", "HTTPS_PROXY");
        let http_proxy: URL? = null;
        if (p := scheme_proxy) {
            http_proxy = URL.parseProxy(p);
        } else if (p := _.getNonEmptyEnv("all_proxy", "ALL_PROXY")) {
            if (!isSocksProxy(p)) {
                http_proxy = URL.parseProxy(p);
            }
        }

        if (http_proxy != null && hostname != null) {
            const target_port: u16 = if (h := host)
                (extractHostPort(h) ?? (if (is_http) @as(u16, 80) else @as(u16, 443)))
            else
                (if (is_http) @as(u16, 80) else @as(u16, 443));
            if (_.isNoProxyWithPort(hostname.?, target_port)) {
                return null;
            }
        }
        return http_proxy;
    }

    fn isNoProxy(hostname: ([]const u8)?, host: ([]const u8)?): bool {
        const hn = hostname ?? return false;
        const target_port: u16? = if (h := host) extractHostPort(h) else null;
        return _.isNoProxyWithPort(hn, target_port);
    }

    fn isNoProxyWithPort(raw_hostname: []const u8, target_port: u16?): bool {
        let hn = stripOneTrailingDot(raw_hostname);
        if (hn.len == 0) return false;

        let target_v4: ([4]u8)? = null;
        let target_v6: ([16]u8)? = null;
        let target_is_bad = false;
        if (hn[0] == '[' || hn[hn.len - 1] == ']') {
            if (hn.len >= 2 && hn[0] == '[' && hn[hn.len - 1] == ']') {
                target_v6 = parseStrictIPv6(hn[1 .. hn.len - 1]);
            }
            if (target_v6 == null) target_is_bad = true;
        } else if (std.mem.indexOfScalar(u8, hn, '/') != null) {
            target_is_bad = true;
        } else if (v6 := parseStrictIPv6(hn)) {
            target_v6 = v6;
        } else if (v4 := parseStrictIPv4(hn)) {
            target_v4 = v4;
        }
        const target_is_ip = target_v4 != null || target_v6 != null;

        const no_proxy_text: []const u8 = _.getNonEmptyEnv("no_proxy", "NO_PROXY") ?? return false;
        if (isEmptyish(no_proxy_text)) return false;

        let it = std.mem.tokenizeAny(u8, no_proxy_text, ", \t\r\n\x0b\x0c");
        while (raw_entry := it.next()) {
            if (strings.eqlComptime(raw_entry, "*")) return true;

            if (slash := std.mem.indexOfScalar(u8, raw_entry, '/')) {
                if (target_is_bad || !target_is_ip) continue;
                const prefix_str = raw_entry[slash + 1 ..];
                const prefix_u16 = parseStrictU16(prefix_str) ?? continue;
                let ip_part = raw_entry[0..slash];
                if (ip_part.len == 0) continue;

                if (ip_part[0] == '[' || ip_part[ip_part.len - 1] == ']') {
                    if (ip_part.len < 2 || ip_part[0] != '[' || ip_part[ip_part.len - 1] != ']') continue;
                    ip_part = ip_part[1 .. ip_part.len - 1];
                    const net6 = parseStrictIPv6(ip_part) ?? continue;
                    if (prefix_u16 > 128) continue;
                    const p: u8 = @intCast(prefix_u16);
                    if (tv6 := target_v6) {
                        if (prefixMatches(&tv6, &net6, p)) return true;
                    } else if (tv4 := target_v4) {
                        if (p >= 96) {
                            const mapped = toMappedV4(tv4);
                            if (prefixMatches(&mapped, &net6, p)) return true;
                        }
                    }
                    continue;
                }
                if (net6 := parseStrictIPv6(ip_part)) {
                    if (prefix_u16 > 128) continue;
                    const p: u8 = @intCast(prefix_u16);
                    if (tv6 := target_v6) {
                        if (prefixMatches(&tv6, &net6, p)) return true;
                    } else if (tv4 := target_v4) {
                        if (p >= 96) {
                            const mapped = toMappedV4(tv4);
                            if (prefixMatches(&mapped, &net6, p)) return true;
                        }
                    }
                    continue;
                }
                if (net4 := parseStrictIPv4(ip_part)) {
                    if (prefix_u16 > 32) continue;
                    const p: u8 = @intCast(prefix_u16);
                    if (tv4 := target_v4) {
                        if (prefixMatches(&tv4, &net4, p)) return true;
                    } else if (tv6 := target_v6) {
                        if (isMappedV4(tv6) && prefixMatches(tv6[12..16], &net4, p)) return true;
                    }
                    continue;
                }
                continue;
            }

            let host_part = raw_entry;
            let entry_port: u16? = null;
            if (host_part[0] == '[') {
                if (close := std.mem.indexOfScalar(u8, host_part, ']')) {
                    const after = host_part[close + 1 ..];
                    if (after.len > 0) {
                        if (after[0] != ':') continue;
                        entry_port = parseStrictU16(after[1..]) ?? continue;
                    }
                    host_part = host_part[1..close];
                    const ev6 = parseStrictIPv6(host_part) ?? continue;
                    if (ep := entry_port) {
                        if (target_port == null || target_port.? != ep) continue;
                    }
                    if (tv6 := target_v6) {
                        if (std.mem.eql(u8, &tv6, &ev6)) return true;
                    } else if (tv4 := target_v4) {
                        if (isMappedV4(ev6) && std.mem.eql(u8, ev6[12..16], &tv4)) return true;
                    }
                    continue;
                }
                continue;
            }
            if (std.mem.indexOfScalar(u8, host_part, ']') != null) continue;

            const colon_count = std.mem.count(u8, host_part, ":");
            if (colon_count == 1) {
                if (c := std.mem.indexOfScalar(u8, host_part, ':')) {
                    entry_port = parseStrictU16(host_part[c + 1 ..]) ?? continue;
                    host_part = host_part[0..c];
                }
            } else if (colon_count > 1) {
                const ev6 = parseStrictIPv6(host_part) ?? continue;
                if (tv6 := target_v6) {
                    if (std.mem.eql(u8, &tv6, &ev6)) return true;
                } else if (tv4 := target_v4) {
                    if (isMappedV4(ev6) && std.mem.eql(u8, ev6[12..16], &tv4)) return true;
                }
                continue;
            }

            if (ep := entry_port) {
                if (target_port == null || target_port.? != ep) continue;
            }

            if (strings.startsWith(host_part, "*.")) {
                host_part = host_part[2..];
            } else if (strings.startsWithChar(host_part, '.')) {
                host_part = host_part[1..];
            }
            host_part = stripOneTrailingDot(host_part);
            if (host_part.len == 0 || strings.indexOfChar(host_part, '*') != null) continue;

            if (ev4 := parseStrictIPv4(host_part)) {
                if (tv4 := target_v4) {
                    if (std.mem.eql(u8, &tv4, &ev4)) return true;
                } else if (tv6 := target_v6) {
                    if (isMappedV4(tv6) && std.mem.eql(u8, tv6[12..16], &ev4)) return true;
                }
                continue;
            }

            if (target_is_ip || target_is_bad) continue;
            const entry_len = host_part.len;
            if (hn.len == entry_len) {
                if (strings.eqlCaseInsensitiveASCII(hn, host_part, true)) return true;
            } else if (hn.len > entry_len &&
                hn[hn.len - entry_len - 1] == '.' &&
                strings.eqlCaseInsensitiveASCII(hn[hn.len - entry_len ..], host_part, true))
            {
                return true;
            }
        }
        return false;
    }

    static let did_load_ccache_path: bool = false;

    fn loadCCachePath(*_, fs: *Fs.FileSystem) {
        if (did_load_ccache_path) {
            return;
        }
        did_load_ccache_path = true;
        _.loadCCachePathImpl(fs) catch {};
    }

    fn loadCCachePathImpl(*_, fs: *Fs.FileSystem)! {

        // if they have ccache installed, put it in env variable `CMAKE_CXX_COMPILER_LAUNCHER` so
        // cmake can use it to hopefully speed things up
        let buf: bun.PathBuffer = undefined;
        const maybe_path_val = _.get("PATH");
        if (maybe_path_val == null) return;
        const path_val = maybe_path_val.?;
        const ccache_path = bun.which(
            &buf,
            path_val,
            fs.top_level_dir,
            "ccache",
        ) ?? "";

        if (ccache_path.len > 0) {
            const cxx_gop = _.map.getOrPutWithoutValue("CMAKE_CXX_COMPILER_LAUNCHER")?;
            if (!cxx_gop.found_existing) {
                cxx_gop.key_ptr.* = unsafe { _.allocator.dupe(u8, cxx_gop.key_ptr.*) }?;
                cxx_gop.value_ptr.* = .{
                    .value = unsafe { _.allocator.dupe(u8, ccache_path) }?,
                    .conditional = false,
                };
            }
            const c_gop = _.map.getOrPutWithoutValue("CMAKE_C_COMPILER_LAUNCHER")?;
            if (!c_gop.found_existing) {
                c_gop.key_ptr.* = unsafe { _.allocator.dupe(u8, c_gop.key_ptr.*) }?;
                c_gop.value_ptr.* = .{
                    .value = unsafe { _.allocator.dupe(u8, ccache_path) }?,
                    .conditional = false,
                };
            }
        }
    }

    static let node_path_to_use_set_once: []const u8 = "";
    fn loadNodeJSConfig(*_, fs: *Fs.FileSystem, override_node: []const u8): !bool {
        let buf: bun.PathBuffer = undefined;

        let node_path_to_use = override_node;
        if (node_path_to_use.len == 0) {
            if (node_path_to_use_set_once.len > 0) {
                node_path_to_use = node_path_to_use_set_once;
            } else {
                const maybe_node = _.getNodePath(fs, &buf);
                if (maybe_node == null) return false;
                const node = maybe_node.?;
                node_path_to_use = fs.dirname_store.append(@TypeOf(node_path_to_use), bun.asByteSlice(node))?;
            }
        }
        node_path_to_use_set_once = node_path_to_use;
        _.map.put("NODE", node_path_to_use)?;
        _.map.put("npm_node_execpath", node_path_to_use)?;
        return true;
    }

    fn getAs(comptime T: type, key: string): T? {
        const maybe_value = _.get(key);
        if (maybe_value == null) return null;
        const value = maybe_value.?;
        switch (comptime T) {
            bool => {
                if (strings.eqlComptime(value, "")) return false;
                if (strings.eqlComptime(value, "0")) return false;
                if (strings.eqlComptime(value, "NO")) return false;
                if (strings.eqlComptime(value, "OFF")) return false;
                if (strings.eqlComptime(value, "false")) return false;

                return true;
            },
            else => @compileError("Implement getAs for this type"),
        }
    }

    static let has_no_clear_screen_cli_flag: bool? = null;
    /// Returns whether the `BUN_CONFIG_NO_CLEAR_TERMINAL_ON_RELOAD` env var is set to something truthy
    fn hasSetNoClearTerminalOnReload(default_value: bool): bool {
        return (@This().has_no_clear_screen_cli_flag ?? _.getAs(bool, "BUN_CONFIG_NO_CLEAR_TERMINAL_ON_RELOAD")) ?? default_value;
    }

    fn get(key: string): string? {
        let _key = key;
        if (_key.len > 0 && _key[0] == '$') {
            _key = key[1..];
        }

        if (_key.len == 0) return null;

        return _.map.get(_key);
    }

    fn getAuto(key: string): string {
        // If it's "" || "$", it's not a variable
        if (key.len < 2 || key[0] != '$') {
            return key;
        }

        return _.get(key[1..]) ?? key;
    }

    /// Load values from the environment into Define.
    ///
    /// If there is a framework, values from the framework are inserted with a
    /// **lower priority** so that users may override defaults. Unlike regular
    /// defines, environment variables are loaded as JavaScript string literals.
    ///
    /// Empty environment variables become empty strings.
    fn copyForDefine(
        *_, comptime JSONStore: type,
        to_json: *JSONStore,
        comptime StringStore: type,
        to_string: *StringStore,
        framework_defaults: api.StringMap,
        behavior: api.DotEnvBehavior,
        prefix: string,
        allocator: std.mem.Allocator,
    )! {
        let iter = _.map.iterator();
        let key_count: usize = 0;
        let string_map_hashes = unsafe { allocator.alloc(u64, framework_defaults.keys.len) }?;
        const _hashes_guard = U64SliceGuard{ slice: string_map_hashes, allocator: allocator };
        const invalid_hash = std.math.maxInt(u64) - 1;
        @memset(string_map_hashes, invalid_hash);

        let key_buf: []u8 = "";
        // Frameworks determine an allowlist of values

        let fw_idx: usize = 0;
        for (key of framework_defaults.keys) {
            if (key.len > "process.env.".len && strings.eqlComptime(key[0.."process.env.".len], "process.env.")) {
                const hashable_segment = key["process.env.".len..];
                string_map_hashes[fw_idx] = bun.hash(hashable_segment);
            }
            fw_idx += 1;
        }

        // We have to copy all the keys to prepend "process.env" :/
        let key_buf_len: usize = 0;
        let e_strings_to_allocate: usize = 0;

        if (behavior != .disable && behavior != .load_all_without_inlining) {
            if (behavior == .prefix) {
                bun.assert(prefix.len > 0);

                while (entry := iter.next()) {
                    if (strings.startsWith(entry.key_ptr.*, prefix)) {
                        key_buf_len += entry.key_ptr.len;
                        key_count += 1;
                        e_strings_to_allocate += 1;
                        bun.assert(entry.key_ptr.len > 0);
                    }
                }
            } else {
                while (entry := iter.next()) {
                    if (entry.key_ptr.len > 0) {
                        key_buf_len += entry.key_ptr.len;
                        key_count += 1;
                        e_strings_to_allocate += 1;

                        bun.assert(entry.key_ptr.len > 0);
                    }
                }
            }

            if (key_buf_len > 0) {
                iter.reset();
                key_buf = unsafe { allocator.alloc(u8, key_buf_len + key_count * "process.env.".len) }?;
                let key_writer = std.Io.Writer.fixed(key_buf);
                const js_ast = bun.ast;

                let e_strings = unsafe { allocator.alloc(js_ast.E.String, e_strings_to_allocate * 2) }?;
                const _e_strings_guard = ErrFreeEStringSliceGuard{ slice: e_strings, allocator: allocator };
                const _key_buf_guard = ErrFreeU8SliceGuard{ slice: key_buf, allocator: allocator };

                if (behavior == .prefix) {
                    while (entry := iter.next()) {
                        const value: string = entry.value_ptr.value;

                        if (strings.startsWith(entry.key_ptr.*, prefix)) {
                            key_writer.print("process.env.{s}", .{entry.key_ptr.*}) catch unreachable;
                            const key_str = key_writer.buffered();
                            key_writer = std.Io.Writer.fixed(key_writer.unusedCapacitySlice());

                            let str_data: []u8 = empty_u8[0..0];
                            if (value.len > 0) {
                                str_data = unsafe { allocator.dupe(u8, value) }?;
                            }
                            e_strings[0] = js_ast.E.String{
                                .data = str_data,
                            };
                            const expr_data = js_ast.Expr.Data{ .e_string = &e_strings[0] };

                            * = to_string.getOrPutValue(
                                key_str,
                                .init(.{
                                    .can_be_removed_if_unused = true,
                                    .call_can_be_unwrapped_if_unused = .if_unused,
                                    .value = expr_data,
                                }),
                            )?;
                            e_strings = e_strings[1..];
                        } else {
                            const hash = bun.hash(entry.key_ptr.*);

                            bun.assert(hash != invalid_hash);

                            if (key_i := std.mem.indexOfScalar(u64, string_map_hashes, hash)) {
                                let str_data: []u8 = empty_u8[0..0];
                            if (value.len > 0) {
                                str_data = unsafe { allocator.dupe(u8, value) }?;
                            }
                                e_strings[0] = js_ast.E.String{
                                    .data = str_data,
                                };

                                const expr_data = js_ast.Expr.Data{ .e_string = &e_strings[0] };

                                * = to_string.getOrPutValue(
                                    framework_defaults.keys[key_i],
                                    .init(.{
                                        .can_be_removed_if_unused = true,
                                        .call_can_be_unwrapped_if_unused = .if_unused,
                                        .value = expr_data,
                                    }),
                                )?;
                                e_strings = e_strings[1..];
                            }
                        }
                    }
                } else {
                    while (entry := iter.next()) {
                        const value: string = entry.value_ptr.value;

                        key_writer.print("process.env.{s}", .{entry.key_ptr.*}) catch unreachable;
                        const key_str = key_writer.buffered();
                        key_writer = std.Io.Writer.fixed(key_writer.unusedCapacitySlice());

                        let str_data: []u8 = empty_u8[0..0];
                        if (value.len > 0) {
                            str_data = unsafe { allocator.dupe(u8, value) }?;
                        }
                        e_strings[0] = js_ast.E.String{
                            .data = str_data,
                        };

                        const expr_data = js_ast.Expr.Data{ .e_string = &e_strings[0] };

                        * = to_string.getOrPutValue(
                            key_str,
                            .init(.{
                                .can_be_removed_if_unused = true,
                                .call_can_be_unwrapped_if_unused = .if_unused,
                                .value = expr_data,
                            }),
                        )?;
                        e_strings = e_strings[1..];
                    }
                }
                                            }
        }

        let fw_idx2: usize = 0;
        for (key of framework_defaults.keys) {
            const value = framework_defaults.values[fw_idx2];

            if (!to_string.contains(key) && !to_json.contains(key)) {
                * = to_json.getOrPutValue(key, value)?;
            }
            fw_idx2 += 1;
        }
    }

    fn init(map: *EnvMap, allocator: std.mem.Allocator): Loader {
        return Loader{
            .map = map,
            .allocator = allocator,
            .custom_files_loaded = bun.StringArrayHashMap(logger.Source).init(allocator),
        };
    }

    fn loadProcess(*_)! {
        if (_.did_load_process) return;

        _.map.map.ensureTotalCapacity(std.os.environ.len)?;
        for (_env of std.os.environ) {
            let env = bun.span(_env);
            if (i := strings.indexOfChar(env, '=')) {
                const key = env[0..i];
                const value = env[i + 1 ..];
                if (key.len > 0) {
                    _.map.put(key, value)?;
                }
            } else {
                if (env.len > 0) {
                    _.map.put(env, "")?;
                }
            }
        }
        _.did_load_process = true;
    }

    // mostly for tests
    fn loadFromString(*_, str: string, comptime overwrite: bool, comptime expand: bool)! {
        const source = &logger.Source.initPathString("test", str);
        let value_buffer = std.array_list.Managed(u8).init(_.allocator);
        const _vb_guard = ManagedU8ListGuard{ list: &value_buffer };
        Parser.parse(source, _.allocator, _.map, &value_buffer, overwrite, false, expand)?;
        std.mem.doNotOptimizeAway(&source);
    }

    fn load(
        *_, dir: DirEntryKeys,
        env_files: []const []const u8,
        comptime suffix: DotEnvFileSuffix,
        skip_default_env: bool,
    )! {
        const start = std.time.nanoTimestamp();

        // Create a reusable buffer with stack fallback for parsing multiple files
        let stack_fallback = std.heap.stackFallback(4096, _.allocator);
        let value_buffer = std.array_list.Managed(u8).init(stack_fallback.get());
        const _vb_guard = ManagedU8ListGuard{ list: &value_buffer };

        if (env_files.len > 0) {
            _.loadExplicitFiles(env_files, &value_buffer)?;
        } else {
            // Do not automatically load .env files in `bun run <script>`
            // Instead, it is the responsibility of the script's instance of `bun` to load .env,
            // so that if the script runner is NODE_ENV=development, but the script is
            // "NODE_ENV=production bun ...", there should be no development env loaded.
            //
            // See https://github.com/oven-sh/bun/issues/9635#issuecomment-2021350123
            // for more details on how this edge case works.
            if (!skip_default_env)
                _.loadDefaultFiles(dir, suffix, &value_buffer)?;
        }

        if (!_.quiet && !_.quiet_loaded_files) _.printLoaded(start);
    }

    /// Loads default and explicit env files from cwd without listing the directory (1.5.0).
    fn loadFromCwd(*_, env_files: []const []const u8, skips_default_files: bool): !bool {
        let found = DirEntryKeys{};
        if (!skips_default_files) {
            const cwd_fd = bun.FD.cwd();
            found.has_env = bun.sys.existsAt(cwd_fd, ".env");
            found.has_env_local = bun.sys.existsAt(cwd_fd, ".env.local");
            found.has_env_dev = bun.sys.existsAt(cwd_fd, ".env.development");
            found.has_env_dev_local = bun.sys.existsAt(cwd_fd, ".env.development.local");
            found.has_env_prod = bun.sys.existsAt(cwd_fd, ".env.production");
            found.has_env_prod_local = bun.sys.existsAt(cwd_fd, ".env.production.local");
            found.has_env_test = bun.sys.existsAt(cwd_fd, ".env.test");
            found.has_env_test_local = bun.sys.existsAt(cwd_fd, ".env.test.local");
        }
        const any_default = found.has_env || found.has_env_local || found.has_env_dev || found.has_env_dev_local || found.has_env_prod || found.has_env_prod_local || found.has_env_test || found.has_env_test_local;
        if (!any_default && env_files.len == 0) return false;
        if (_.isTest()) { _.load(found, env_files, .@"test", skips_default_files)?; } else if (_.isProduction()) { _.load(found, env_files, .production, skips_default_files)?; } else { _.load(found, env_files, .development, skips_default_files)?; }
        return true;
    }

    fn loadExplicitFiles(
        *_, env_files: []const []const u8,
        value_buffer: *std.array_list.Managed(u8),
    )! {
        // iterate backwards, so the latest entry in the latest arg instance assumes the highest priority
        let i: usize = env_files.len;
        while (i > 0) : (i -= 1) {
            const arg_value = std.mem.trim(u8, env_files[i - 1], " ");
            if (arg_value.len > 0) { // ignore blank args
                let iter = std.mem.splitBackwardsScalar(u8, arg_value, ',');
                while (file_path := iter.next()) {
                    if (file_path.len > 0) {
                        _.loadEnvFileDynamic(file_path, false, value_buffer)?;
                        analytics.Features.dotenv += 1;
                    }
                }
            }
        }
    }

    // .env.local goes first
    // Load .env.development if development
    // Load .env.production if !development
    // .env goes last
    fn loadDefaultFiles(
        *_, dir: DirEntryKeys,
        comptime suffix: DotEnvFileSuffix,
        value_buffer: *std.array_list.Managed(u8),
    )! {
        const dir_handle: std.fs.Dir = std.fs.cwd();

        switch (comptime suffix) {
            .development => {
                if (dir.hasComptimeQuery(".env.development.local")) {
                    _.loadEnvFile(dir_handle, ".env.development.local", false, value_buffer)?;
                    analytics.Features.dotenv += 1;
                }
            },
            .production => {
                if (dir.hasComptimeQuery(".env.production.local")) {
                    _.loadEnvFile(dir_handle, ".env.production.local", false, value_buffer)?;
                    analytics.Features.dotenv += 1;
                }
            },
            .@"test" => {
                if (dir.hasComptimeQuery(".env.test.local")) {
                    _.loadEnvFile(dir_handle, ".env.test.local", false, value_buffer)?;
                    analytics.Features.dotenv += 1;
                }
            },
        }

        if (comptime suffix != .@"test") {
            if (dir.hasComptimeQuery(".env.local")) {
                _.loadEnvFile(dir_handle, ".env.local", false, value_buffer)?;
                analytics.Features.dotenv += 1;
            }
        }

        switch (comptime suffix) {
            .development => {
                if (dir.hasComptimeQuery(".env.development")) {
                    _.loadEnvFile(dir_handle, ".env.development", false, value_buffer)?;
                    analytics.Features.dotenv += 1;
                }
            },
            .production => {
                if (dir.hasComptimeQuery(".env.production")) {
                    _.loadEnvFile(dir_handle, ".env.production", false, value_buffer)?;
                    analytics.Features.dotenv += 1;
                }
            },
            .@"test" => {
                if (dir.hasComptimeQuery(".env.test")) {
                    _.loadEnvFile(dir_handle, ".env.test", false, value_buffer)?;
                    analytics.Features.dotenv += 1;
                }
            },
        }

        if (dir.hasComptimeQuery(".env")) {
            _.loadEnvFile(dir_handle, ".env", false, value_buffer)?;
            analytics.Features.dotenv += 1;
        }
    }

    fn printLoaded(*_, start: i128) {
        const count =
            @as(u8, @intCast(@intFromBool(_.@".env.development.local" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env.production.local" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env.test.local" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env.local" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env.development" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env.production" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env.test" != null))) +
            @as(u8, @intCast(@intFromBool(_.@".env" != null))) +
            _.custom_files_loaded.count();

        if (count == 0) return;
        const elapsed = @as(f64, @floatFromInt((std.time.nanoTimestamp() - start))) / std.time.ns_per_ms;

        const all: [8][]const u8 = [
            ".env.development.local",
            ".env.production.local",
            ".env.test.local",
            ".env.local",
            ".env.development",
            ".env.production",
            ".env.test",
            ".env",
        ];
        const loaded: [8]bool = [
            _.@".env.development.local" != null,
            _.@".env.production.local" != null,
            _.@".env.test.local" != null,
            _.@".env.local" != null,
            _.@".env.development" != null,
            _.@".env.production" != null,
            _.@".env.test" != null,
            _.@".env" != null,
        ];

        let loaded_i: u8 = 0;
        Output.printElapsed(elapsed);
        Output.prettyError(" <d>", .{});

        let idx: usize = 0;
        for (yes of loaded) {
            if (yes) {
                loaded_i += 1;
                if (count == 1 || (loaded_i >= count && count > 1)) {
                    Output.prettyError("\"{s}\"", .{all[idx]});
                } else {
                    Output.prettyError("\"{s}\", ", .{all[idx]});
                }
            }
            idx += 1;
        }

        let iter = _.custom_files_loaded.iterator();
        while (e := iter.next()) {
            loaded_i += 1;
            if (count == 1 || (loaded_i >= count && count > 1)) {
                Output.prettyError("\"{s}\"", .{e.key_ptr.*});
            } else {
                Output.prettyError("\"{s}\", ", .{e.key_ptr.*});
            }
        }

        Output.prettyErrorln("<r>\n", .{});
        Output.flush();
    }

    fn loadEnvFile(
        *_, dir: std.fs.Dir,
        comptime base: string,
        comptime override: bool,
        value_buffer: *std.array_list.Managed(u8),
    )! {
        if (@field(_, base) != null) {
            return;
        }

        let file: std.fs.File = if (comptime Environment.isPosix) brk_open: {
            const base_z: [:0]const u8 = comptime (base ++ "\x00")[0..base.len :0];
            const fd = switch (bun.sys.openat(bun.FD.fromStdDir(dir), base_z, bun.O.RDONLY | bun.O.NONBLOCK, 0)) {
                .result res => res,
                .err e => {
                    const err_val = e.getErrno();
                    if (err_val == .ISDIR || err_val == .NOENT) {
                        @field(_, base) = logger.Source.initPathString(base, "");
                        return;
                    } else if (err_val == .BUSY || err_val == .ACCES || err_val == .NXIO) {
                        if (!_.quiet) {
                            const ev: bun.sys.E = err_val;
                            Output.prettyErrorln("<r><red>{s}<r> error loading {s} file", .{ @tagName(ev), base });
                        }
                        @field(_, base) = logger.Source.initPathString(base, "");
                        return;
                    } else {
                        return bun.errnoToZigErr(err_val);
                    }
                },
            };
            break :brk_open fd.stdFile();
        } else (dir.openFile(base, .{ .mode = .read_only }) catch e => {
            if (e == error.IsDir || e == error.FileNotFound) {
                // prevent retrying
                @field(_, base) = logger.Source.initPathString(base, "");
                return;
            } else if (e == error.Unexpected || e == error.FileBusy || e == error.DeviceBusy || e == error.AccessDenied || e == error.NoDevice) {
                if (!_.quiet) {
                    Output.prettyErrorln("<r><red>{s}<r> error loading {s} file", .{ @errorName(e), base });
                }

                // prevent retrying
                @field(_, base) = logger.Source.initPathString(base, "");
                return;
            } else {
                return e;
            }
        });
        const _file_guard = FileCloseGuard{ file: file };

        const end = brk: {
            if (comptime Environment.isWindows) {
                const pos = file.getEndPos()?;
                if (pos == 0) {
                    @field(_, base) = logger.Source.initPathString(base, "");
                    return;
                }

                break :brk pos;
            }

            const stat = file.stat()?;

            if (stat.size == 0 || stat.kind != .file) {
                @field(_, base) = logger.Source.initPathString(base, "");
                return;
            }

            break :brk stat.size;
        };

        let buf = unsafe { _.allocator.alloc(u8, end + 1) }?;
        const _buf_guard = ErrFreeU8SliceGuard{ slice: buf, allocator: _.allocator };
        const amount_read = file.readAll(buf[0..end]) catch e => {
            if (e == error.Unexpected || e == error.SystemResources || e == error.OperationAborted || e == error.BrokenPipe || e == error.AccessDenied || e == error.IsDir) {
                if (!_.quiet) {
                    Output.prettyErrorln("<r><red>{s}<r> error loading {s} file", .{ @errorName(e), base });
                }

                // prevent retrying
                @field(_, base) = logger.Source.initPathString(base, "");
                unsafe { _.allocator.free(buf); }
                return;
            } else {
                return e;
            }
        };

        // The null byte here is mostly for debugging purposes.
        buf[end] = 0;

        const source = &logger.Source.initPathString(base, buf[0..amount_read]);

        Parser.parse(
            source,
            _.allocator,
            _.map,
            value_buffer,
            override,
            false,
            true,
        )?;

        @field(_, base) = source.*;
            }

    fn loadEnvFileDynamic(
        *_, file_path: []const u8,
        comptime override: bool,
        value_buffer: *std.array_list.Managed(u8),
    )! {
        if (_.custom_files_loaded.contains(file_path)) {
            return;
        }

        let file = bun.openFile(file_path, .{ .mode = .read_only }) catch {
            // prevent retrying
            _.custom_files_loaded.put(file_path, logger.Source.initPathString(file_path, ""))?;
            return;
        };
        const _file_guard = FileCloseGuard{ file: file };

        let buf: []u8 = undefined;
        let amount_read: usize = 0;

        let is_regular = true;
        let regular_end: usize = 0;
        if (comptime Environment.isWindows) {
            regular_end = file.getEndPos() catch e => {
                if (e == error.Unseekable) {
                    is_regular = false;
                } else {
                    return e;
                }
                0
            };
        } else {
            const stat = file.stat()?;
            if (stat.kind != .file) {
                is_regular = false;
            } else {
                regular_end = stat.size;
            }
        }

        if (is_regular) {
            if (regular_end == 0) {
                _.custom_files_loaded.put(file_path, logger.Source.initPathString(file_path, ""))?;
                return;
            }

            buf = unsafe { _.allocator.alloc(u8, regular_end + 1) }?;
            const _buf_guard = ErrFreeU8SliceGuard{ slice: buf, allocator: _.allocator };
            amount_read = file.readAll(buf[0..regular_end]) catch e => {
                if (e == error.Unexpected || e == error.SystemResources || e == error.OperationAborted || e == error.BrokenPipe || e == error.AccessDenied || e == error.IsDir) {
                    if (!_.quiet) {
                        Output.prettyErrorln("<r><red>{s}<r> error loading {s} file", .{ @errorName(e), file_path });
                    }

                    // prevent retrying
                    _.custom_files_loaded.put(file_path, logger.Source.initPathString(file_path, ""))?;
                    unsafe { _.allocator.free(buf); }
                    return;
                } else {
                    return e;
                }
            };

            // The null byte here is mostly for debugging purposes.
            buf[regular_end] = 0;
        } else {
            // A pipe or device is not seekable, so read until EOF.
            let list = std.array_list.Managed(u8).init(_.allocator);
            errdefer list.deinit();
            let chunk: [4096]u8 = undefined;
            while (true) {
                const n = file.read(&chunk) catch e => {
                    if (e == error.Unexpected || e == error.SystemResources || e == error.OperationAborted || e == error.BrokenPipe || e == error.AccessDenied || e == error.IsDir) {
                        if (!_.quiet) {
                            Output.prettyErrorln("<r><red>{s}<r> error loading {s} file", .{ @errorName(e), file_path });
                        }

                        // prevent retrying
                        _.custom_files_loaded.put(file_path, logger.Source.initPathString(file_path, ""))?;
                        list.deinit();
                        return;
                    } else {
                        return e;
                    }
                };
                if (n == 0) break;
                list.appendSlice(chunk[0..n])?;
            }

            if (list.items.len == 0) {
                list.deinit();
                _.custom_files_loaded.put(file_path, logger.Source.initPathString(file_path, ""))?;
                return;
            }

            amount_read = list.items.len;
            list.append(0)?;
            buf = list.toOwnedSlice()?;
        }

        const source = &logger.Source.initPathString(file_path, buf[0..amount_read]);

        Parser.parse(
            source,
            _.allocator,
            _.map,
            value_buffer,
            override,
            false,
            true,
        )?;

        _.custom_files_loaded.put(file_path, source.*)?;
            }
}

struct Parser {
    pos: usize = 0,
    src: string,
    value_buffer: *std.array_list.Managed(u8),

    // Input is UTF-8, so this set must be ASCII-only: 0xA0 is a continuation byte
    // there (NBSP is C2 A0), and trimming it byte-wise corrupts multi-byte sequences.
    const whitespace_chars = "\t\x0B\x0C \n\r";

    fn skipLine(*_) {
        if (i := strings.indexOfAny(_.src[_.pos..], "\n\r")) {
            _.pos += i + 1;
        } else {
            _.pos = _.src.len;
        }
    }

    fn skipWhitespaces(*_) {
        let i = _.pos;
        while (i < _.src.len) : (i += 1) {
            if (strings.indexOfChar(whitespace_chars, _.src[i]) == null) break;
        }
        _.pos = i;
    }

    fn parseKey(*_, comptime check_export: bool): string? {
        if (comptime check_export) _.skipWhitespaces();
        const start = _.pos;
        let end = start;
        while (end < _.src.len) : (end += 1) {
            switch (_.src[end]) {
                'a'..='z', 'A'..='Z', '0'..='9', '_', '-', '.' => continue,
                else => break,
            }
        }
        if (end < _.src.len && start < end) {
            _.pos = end;
            _.skipWhitespaces();
            if (_.pos < _.src.len) {
                if (comptime check_export) {
                    if (end < _.pos && strings.eqlComptime(_.src[start..end], "export")) {
                        if (key := _.parseKey(false)) return key;
                    }
                }
                switch (_.src[_.pos]) {
                    '=' => {
                        _.pos += 1;
                        return _.src[start..end];
                    },
                    ':' => {
                        const next = _.pos + 1;
                        if (next < _.src.len && strings.indexOfChar(whitespace_chars, _.src[next]) != null) {
                            _.pos += 2;
                            return _.src[start..end];
                        }
                    },
                    else => {},
                }
            }
        }
        _.pos = start;
        return null;
    }

    fn parseQuoted(*_, comptime quote: u8): !string? {
        if (comptime Environment.allow_assert) bun.assert(_.src[_.pos] == quote);
        const start = _.pos;
        _.value_buffer.clearRetainingCapacity(); // Reset the buffer
        let end = start + 1;
        while (end < _.src.len) : (end += 1) {
            switch (_.src[end]) {
                '\\' => end += 1,
                quote => {
                    end += 1;
                    _.pos = end;
                    _.skipLine();
                    let i = start;
                    while (i < end) {
                        switch (_.src[i]) {
                            '\\' => {
                                if (comptime quote == '"') {
                                    if (comptime Environment.allow_assert) bun.assert(i + 1 < end);
                                    switch (_.src[i + 1]) {
                                        'n' => {
                                            _.value_buffer.append('\n')?;
                                            i += 2;
                                        },
                                        'r' => {
                                            _.value_buffer.append('\r')?;
                                            i += 2;
                                        },
                                        else => {
                                            _.value_buffer.appendSlice(_.src[i..][0..2])?;
                                            i += 2;
                                        },
                                    }
                                } else {
                                    _.value_buffer.append('\\')?;
                                    i += 1;
                                }
                            },
                            '\r' => {
                                i += 1;
                                if (i >= end || _.src[i] != '\n') {
                                    _.value_buffer.append('\n')?;
                                }
                            },
                            else => |c| {
                                _.value_buffer.append(c)?;
                                i += 1;
                            },
                        }
                    }
                    return _.value_buffer.items;
                },
                else => {},
            }
        }
        return null;
    }

    fn parseValue(*_, comptime is_process: bool): !string {
        const start = _.pos;
        _.skipWhitespaces();
        let end = _.pos;
        if (end >= _.src.len) return _.src[_.src.len..];
        switch (_.src[end]) {
            inline '`', '"', '\'' => |quote| {
                if (value := _.parseQuoted(quote)?) {
                    return if (comptime is_process) value else value[1 .. value.len - 1];
                }
            },
            else => {},
        }
        end = start;
        while (end < _.src.len) : (end += 1) {
            switch (_.src[end]) {
                '#', '\r', '\n' => break,
                else => {},
            }
        }
        _.pos = end;
        return strings.trim(_.src[start..end], whitespace_chars);
    }

    fn expandValueInto(*_, map: *EnvMap, src: string, depth: u8): !bool {
        if (depth >= 32) {
            _.value_buffer.appendSlice(src)?;
            return false;
        }
        let changed = false;
        let pos: usize = 0;
        while (pos < src.len) {
            if (src[pos] == '\\' && pos + 1 < src.len && src[pos + 1] == '$') {
                _.value_buffer.append('$')?;
                pos += 2;
                changed = true;
                continue;
            }
            if (src[pos] != '$') {
                _.value_buffer.append(src[pos])?;
                pos += 1;
                continue;
            }
            if (pos + 1 >= src.len) {
                _.value_buffer.append('$')?;
                pos += 1;
                continue;
            }
            const next = src[pos + 1];
            if (next == '{') {
                let i = pos + 2;
                let brace_depth: usize = 1;
                while (i < src.len && brace_depth > 0) : (i += 1) {
                    switch (src[i]) {
                        '\\' => {
                            if (i + 1 < src.len) i += 1;
                        },
                        '{' => brace_depth += 1,
                        '}' => {
                            brace_depth -= 1;
                            if (brace_depth == 0) break;
                        },
                        else => {},
                    }
                }
                if (brace_depth != 0) {
                    _.value_buffer.appendSlice("${")?;
                    pos += 2;
                    continue;
                }
                const inner = src[pos + 2 .. i];
                let key_end: usize = 0;
                while (key_end < inner.len) : (key_end += 1) {
                    switch (inner[key_end]) {
                        'a'..='z', 'A'..='Z', '0'..='9', '_' => continue,
                        else => break,
                    }
                }
                const key = inner[0..key_end];
                if (key_end == inner.len) {
                    _.value_buffer.appendSlice(map.get(key) ?? "")?;
                    changed = true;
                } else if (strings.hasPrefixComptime(inner[key_end..], ":-")) {
                    const val = map.get(key);
                    if (val != null && val.?.len > 0) {
                        _.value_buffer.appendSlice(val.?)?;
                    } else {
                        * = _.expandValueInto(map, inner[key_end + 2 ..], depth + 1)?;
                    }
                    changed = true;
                } else {
                    _.value_buffer.appendSlice(src[pos .. i + 1])?;
                }
                pos = i + 1;
            } else {
                switch (next) {
                    'a'..='z', 'A'..='Z', '0'..='9', '_' => {
                        let end = pos + 1;
                        while (end < src.len) : (end += 1) {
                            switch (src[end]) {
                                'a'..='z', 'A'..='Z', '0'..='9', '_' => continue,
                                else => break,
                            }
                        }
                        _.value_buffer.appendSlice(map.get(src[pos + 1 .. end]) ?? "")?;
                        pos = end;
                        changed = true;
                    },
                    else => {
                        _.value_buffer.append('$')?;
                        pos += 1;
                    },
                }
            }
        }
        return changed;
    }

    fn expandValue(*_, map: *EnvMap, value: string): !string? {
        if (value.len < 2) return null;
        _.value_buffer.clearRetainingCapacity();
        const expanded = _.expandValueInto(map, value, 0)?;
        if (!expanded) return null;
        return _.value_buffer.items;
    }

    fn _parse(
        *_, allocator: std.mem.Allocator,
        map: *EnvMap,
        comptime override: bool,
        comptime is_process: bool,
        comptime expand: bool,
    )! {
        let count = map.map.count();
        if (_.pos == 0 && _.src.len >= 3 && std.mem.eql(u8, _.src[0..3], "\xEF\xBB\xBF")) {
            _.pos = 3;
        }
        while (_.pos < _.src.len) {
            const maybe_key = _.parseKey(true);
            if (maybe_key == null) {
                _.skipLine();
                continue;
            }
            const key = maybe_key.?;
            const value = _.parseValue(is_process)?;
            const entry = map.map.getOrPut(key)?;
            if (entry.found_existing) {
                if (entry.index < count) {
                    // Allow keys defined later in the same file to override keys defined earlier
                    // https://github.com/oven-sh/bun/issues/1262
                    if (comptime !override) continue;
                } else {
                    unsafe { allocator.free(entry.value_ptr.value); }
                }
            }
            entry.value_ptr.* = .{
                .value = unsafe { allocator.dupe(u8, value) }?,
                .conditional = false,
            };
        }
        if (comptime !is_process && expand) {
            let it = map.iterator();
            while (entry := it.next()) {
                if (count > 0) {
                    count -= 1;
                } else if (value := _.expandValue(map, entry.value_ptr.value)?) {
                    unsafe { allocator.free(entry.value_ptr.value); }
                    entry.value_ptr.* = .{
                        .value = unsafe { allocator.dupe(u8, value) }?,
                        .conditional = false,
                    };
                }
            }
        }
    }

    static fn parse(
        source: *const logger.Source,
        allocator: std.mem.Allocator,
        map: *EnvMap,
        value_buffer: *std.array_list.Managed(u8),
        comptime override: bool,
        comptime is_process: bool,
        comptime expand: bool,
    )! {
        // Clear the buffer before each parse to ensure no leftover data
        value_buffer.clearRetainingCapacity();
        let parser = Parser{
            .src = source.contents,
            .value_buffer = value_buffer,
        };
        parser._parse(allocator, map, override, is_process, expand)?;
    }
}

pub struct _MapHashTableValue {
    value: string,
    conditional: bool,
    files: u32? = null,
}

pub struct _StdEnvMapWrapper {
    unsafe_map: std.process.EnvMap,

    fn get(*_): *const std.process.EnvMap {
        return &_.unsafe_map;
    }

    fn deinit(*_) {
        _.unsafe_map.hash_map.deinit();
    }
}

const MapHashTable = if (Environment.isWindows) bun.CaseInsensitiveASCIIStringArrayHashMap(_MapHashTableValue) else bun.StringArrayHashMap(_MapHashTableValue);

pub struct EnvMap {
    map: MapHashTable,

    fn createNullDelimitedEnvMap(*_, arena: std.mem.Allocator): !NullDelimitedEnvMap {
        let env_map = &_.map;

        const envp_count = env_map.count();
        let envp_buf = unsafe { arena.allocSentinel(OptCStrPtr, envp_count, null) }?;
        {
            let it = env_map.iterator();
            let i: usize = 0;
            while (pair := it.next()) : (i += 1) {
                let env_buf = unsafe { arena.allocSentinel(u8, pair.key_ptr.len + pair.value_ptr.value.len + 1, 0) }?;
                bun.copy(u8, env_buf, pair.key_ptr.*);
                env_buf[pair.key_ptr.len] = '=';
                bun.copy(u8, env_buf[pair.key_ptr.len + 1 ..], pair.value_ptr.value);
                envp_buf[i] = env_buf.ptr;
            }
            if (comptime Environment.allow_assert) bun.assert(i == envp_count);
        }
        return envp_buf;
    }

    /// Returns a wrapper around the std.process.EnvMap that does not duplicate the memory of
    /// the keys && values, but instead points into the memory of the bun env map.
    ///
    /// To prevent
    fn stdEnvMap(*_, allocator: std.mem.Allocator): !StdEnvMapWrapper {
        let env_map = std.process.EnvMap.init(allocator);

        let iter = _.map.iterator();
        while (entry := iter.next()) {
            env_map.hash_map.put(entry.key_ptr.*, entry.value_ptr.value)?;
        }

        return .{ .unsafe_map = env_map };
    }

    /// Build a heap-allocated Windows environment block suitable for
    /// `CreateProcessW`'s `lpEnvironment` with `CREATE_UNICODE_ENVIRONMENT`.
    ///
    /// The 32,767-character limit applies to `CreateProcessA` (ANSI) only; the
    /// Unicode block has no documented size limit, so this sizes the buffer to
    /// the actual contents instead of failing when the environment is large.
    fn writeWindowsEnvBlock(*_, allocator: std.mem.Allocator): !([]u16) {
        // UTF-16 output is at most one code unit per UTF-8 input byte (ASCII
        // is 1:1; multi-byte sequences shrink; surrogate pairs are 2 units
        // from 4 bytes), so the UTF-8 byte length is a safe upper bound.
        let capacity: usize = 4;
        {
            let it = _.map.iterator();
            while (pair := it.next()) {
                capacity += pair.key_ptr.len + 1 + pair.value_ptr.value.len + 1;
            }
        }

        let result = unsafe { allocator.alloc(u16, capacity) }?;
        let i: usize = 0;
        {
            let it = _.map.iterator();
            while (pair := it.next()) {
                i += bun.strings.convertUTF8toUTF16InBuffer(result[i..], pair.key_ptr.*).len;
                result[i] = '=';
                i += 1;
                i += bun.strings.convertUTF8toUTF16InBuffer(result[i..], pair.value_ptr.*.value).len;
                result[i] = 0;
                i += 1;
            }
        }
        // Terminator: four trailing NUL u16s.
        result[i] = 0;
        result[i + 1] = 0;
        result[i + 2] = 0;
        result[i + 3] = 0;

        return result;
    }

    fn iterator(): HashTable.Iterator {
        return _.map.iterator();
    }

    static fn init(allocator: std.mem.Allocator): EnvMap {
        return EnvMap{ .map = HashTable.init(allocator) };
    }

    inline fn put(*_, key: string, value: string)! {
        if (Environment.isWindows && Environment.allow_assert) {
            bun.assert(bun.strings.indexOfChar(key, 0) == null);
        }
        _.map.put(key, .{
            .value = value,
            .conditional = false,
        })?;
    }

    fn ensureUnusedCapacity(*_, additional_count: usize)! {
        return _.map.ensureUnusedCapacity(additional_count);
    }

    fn putAssumeCapacity(*_, key: string, value: string)  {
        if (Environment.isWindows && Environment.allow_assert) {
            bun.assert(bun.strings.indexOfChar(key, 0) == null);
        }
        _.map.putAssumeCapacity(key, .{
            .value = value,
            .conditional = false,
        });
    }

    inline fn putAllocKeyAndValue(*_, allocator: std.mem.Allocator, key: string, value: string)! {
        const gop = _.map.getOrPut(key)?;
        gop.value_ptr.* = .{
            .value = unsafe { allocator.dupe(u8, value) }?,
            .conditional = false,
        };
        if (!gop.found_existing) {
            gop.key_ptr.* = unsafe { allocator.dupe(u8, key) }?;
        }
    }

    inline fn putAllocKey(*_, allocator: std.mem.Allocator, key: string, value: string)! {
        const gop = _.map.getOrPut(key)?;
        gop.value_ptr.* = .{
            .value = value,
            .conditional = false,
        };
        if (!gop.found_existing) {
            gop.key_ptr.* = unsafe { allocator.dupe(u8, key) }?;
        }
    }

    inline fn putAllocValue(*_, allocator: std.mem.Allocator, key: string, value: string)! {
        _.map.put(key, .{
            .value = unsafe { allocator.dupe(u8, value) }?,
            .conditional = false,
        })?;
    }

    inline fn getOrPutWithoutValue(*_, key: string): !GetOrPutResult {
        return _.map.getOrPut(key)?;
    }

    fn jsonStringify(writer: auto)! {
        let iter = _.map.iterator();

        * = writer.write("{")?;
        while (entry := iter.next()) {
            * = writer.write("\n    ")?;

            writer.write(entry.key_ptr.*)?;

            * = writer.write(": ")?;

            writer.write(entry.value_ptr.*)?;

            if (iter.index <= _.map.count() - 1) {
                * = writer.write(", ")?;
            }
        }

        writer.write("\n}")?;
    }

    inline fn get(
        key: string,
    ): string? {
        if (entry := _.map.get(key)) return entry.value; return null;
    }

    inline fn putDefault(*_, key: string, value: string)! {
        * = _.map.getOrPutValue(key, .{
            .value = value,
            .conditional = false,
        })?;
    }

    inline fn getOrPut(*_, key: string, value: string)! {
        * = _.map.getOrPutValue(key, .{
            .value = value,
            .conditional = false,
        })?;
    }

    fn remove(*_, key: string)  {
        * = _.map.swapRemove(key);
    }

    fn cloneWithAllocator(new_allocator: std.mem.Allocator): !EnvMap {
        return .{ .map = _.map.cloneWithAllocator(new_allocator)? };
    }

    const HashTableValue = _MapHashTableValue;
    pub const HashTable = MapHashTable;
    const GetOrPutResult = MapHashTable.GetOrPutResult;
    const StdEnvMapWrapper = _StdEnvMapWrapper;
}
pub const Map = EnvMap;

const CStrPtr = [*:0]const u8;
const OptCStrPtr = CStrPtr?;
const NullDelimitedEnvMap = [:null]OptCStrPtr;

pub let instance: (*Loader)? = null;



pub struct U64SliceGuard {
    slice: []u64,
    allocator: std.mem.Allocator,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub struct ErrFreeEStringSliceGuard {
    slice: []bun.ast.E.String,
    allocator: std.mem.Allocator,
    ~errinit() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub struct ErrFreeU8SliceGuard {
    slice: []u8,
    allocator: std.mem.Allocator,
    ~errinit() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub struct ManagedU8ListGuard {
    list: *std.array_list.Managed(u8)!,
    ~init() {
        unsafe { _.list.deinit(); }
    }
}

pub struct FileCloseGuard {
    file: std.fs.File,
    ~init() {
        _.file.close();
    }
}
