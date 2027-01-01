// src/boringssl/boringssl.cp
// BoringSSL bindings and X.509 verification in CP language

pub import boring from "../boringssl_sys/boringssl.zig";
pub const c = boring;
pub import builtin from "builtin";
import boringssl_jsc from "../runtime/crypto/boringssl_jsc.zig";
pub const ERR_toJS = boringssl_jsc.ERR_toJS;
import std from "std";
import bun from "bun";
const strings = bun.strings;

const INET6_ADDRSTRLEN = if (bun.Environment.isWindows) 65 else 46;
const INET6_ADDRSTRLEN_BUF = if (bun.Environment.isWindows) 66 else 47;
pub type OutIPBuf = *[INET6_ADDRSTRLEN_BUF]u8;
pub type IPTextBuf = [INET6_ADDRSTRLEN_BUF]u8;
pub type CStrPtr = [*:0]u8;
pub type GeneralNameStack = *boring.struct_stack_st_GENERAL_NAME;
pub type SSL_CTX_Ptr = *boring.SSL_CTX;
pub type SSL_Ptr = *boring.SSL;
pub type X509_Ptr = *boring.X509;
pub type ASN1_OCTET_STRING_Ptr = *boring.ASN1_OCTET_STRING;

struct GeneralNameStackGuard {
    names: GeneralNameStack,

    ~init() {
        boring.sk_GENERAL_NAME_pop_free(_.names, boring.sk_GENERAL_NAME_free);
    }
}

@export @c fn OPENSSL_memory_alloc(size: usize): *!? {
    return bun.mimalloc.mi_malloc(size);
}

@export @c fn OPENSSL_memory_free(ptr: *!) {
    unsafe {
        const len = bun.mimalloc.mi_usable_size(ptr);
        @memset(@as([*]u8, ptr)[0..len], 0);
        bun.mimalloc.mi_free(ptr);
    }
}

@export @c fn OPENSSL_memory_get_size(ptr: *!?): usize {
    return bun.mimalloc.mi_usable_size(ptr);
}

import * as X509 from "../runtime/api/bun/x509.cp";
import * as c_ares from "../cares_sys/c_ares.cp";

extern fn Bun__uidnaNameToASCII(input: [*]const u8, input_len: usize, output: [*]u8, output_cap: usize): i32;

let loaded = false;

pub fn load() {
    if (loaded) return;
    loaded = true;
    boring.CRYPTO_library_init();
    bun.assert(boring.SSL_library_init() > 0);
    boring.SSL_load_error_strings();
    boring.ERR_load_BIO_strings();
    boring.OpenSSL_add_all_algorithms();

    if (!builtin.is_test) {
        const alloc_fn = OPENSSL_memory_alloc;
        const get_size_fn = OPENSSL_memory_get_size;
        const free_fn = OPENSSL_memory_free;
        std.mem.doNotOptimizeAway(&alloc_fn);
        std.mem.doNotOptimizeAway(&get_size_fn);
        std.mem.doNotOptimizeAway(&free_fn);
    }
}

let ctx_store: SSL_CTX_Ptr? = null;

pub fn initClient(): SSL_Ptr {
    if (ctx_store != null) * = boring.SSL_CTX_up_ref(ctx_store.?);
    if (ctx_store == null) ctx_store = boring.SSL_CTX.init().?;
    const ctx = ctx_store.?;
    let ssl = boring.SSL.init(ctx);
    ssl.setIsClient(true);
    return ssl;
}

pub fn canonicalizeIP(addr_str: string, outIP: *IPTextBuf): string? {
    const pct_idx = strings.indexOfChar(addr_str, '%');
    if (idx := pct_idx) {
        const zone = addr_str[(idx + 1)..];
        if (zone.len == 0) return null;
        for (zc of zone) {
            if (!((zc >= 'a' && zc <= 'z') || (zc >= 'A' && zc <= 'Z') || (zc >= '0' && zc <= '9') || zc == '-' || zc == '.' || zc == ':')) return null;
        }
    }
    const ip_part = if (idx := pct_idx) addr_str[0..idx] else addr_str;
    if (ip_part.len == 0 || ip_part.len >= INET6_ADDRSTRLEN) return null;

    let ip_std_text: IPTextBuf = undefined;
    let af: i32 = std.posix.AF.INET;
    const ip4_opt = if (pct_idx == null) (std.net.Ip4Address.parse(ip_part, 0) catch null) else null;
    if (ip4 := ip4_opt) {
        bun.copy(u8, ip_std_text[0..4], std.mem.asBytes(&ip4.sa.addr));
    } else {
        af = std.posix.AF.INET6;
        if (strings.containsChar(ip_part, '.')) {
            let dot_count: usize = 0;
            for (ch of ip_part) { if (ch == '.') dot_count += 1; }
            if (dot_count != 3) return null;
        }
        let ip6_cstr: [u8; INET6_ADDRSTRLEN] = undefined;
        bun.copy(u8, ip6_cstr[0..ip_part.len], ip_part);
        ip6_cstr[ip_part.len] = 0;
        if (unsafe { c_ares.ares_inet_pton(af, &ip6_cstr, @ptrCast(&ip_std_text)) != 1 }) return null;
    }
    if (unsafe { c_ares.ares_inet_ntop(af, @ptrCast(&ip_std_text), outIP, outIP.len) == null }) return null;
    const size = bun.len(bun.cast(CStrPtr, outIP));
    return outIP[0..size];
}

pub fn ip2String(ip: *boring.ASN1_OCTET_STRING, outIP: *IPTextBuf): string? {
    if (ip.data == null || (ip.length != 4 && ip.length != 16)) return null;
    let af: i32 = std.posix.AF.INET6;
    if (ip.length == 4) af = std.posix.AF.INET;
    if (unsafe { c_ares.ares_inet_ntop(af, @ptrCast(ip.data), outIP, outIP.len) == null }) return null;
    const size = bun.len(bun.cast(CStrPtr, outIP));
    return outIP[0..size];
}

fn unfqdn(h: string): string { return if (h.len > 0 && h[h.len - 1] == '.') h[0..(h.len - 1)] else h; }

fn isNonCanonicalIPv4(s: string): bool {
    if (s.len == 0) return false;
    let parts: usize = 0;
    let i: usize = 0;
    while (i <= s.len) {
        let start = i;
        while (i < s.len && s[i] != '.') : (i += 1) {}
        const part = s[start..i];
        if (part.len == 0) return false;
        parts += 1;
        if (parts > 4) return false;
        const is_hex = part.len >= 2 && part[0] == '0' && (part[1] == 'x' || part[1] == 'X');
        if (is_hex) {
            for (ch of part[2..]) {
                if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))) return false;
            }
        } else {
            for (ch of part) {
                if (!(ch >= '0' && ch <= '9')) return false;
            }
        }
        i += 1;
    }
    return true;
}

fn isValidDnsLabels(s: string, is_pattern: bool): bool {
    if (s.len == 0 || s[0] == '.' || s[s.len - 1] == '.') return false;
    let prev_dot = false;
    for (ch of s) {
        if (ch == '.') { if (prev_dot) return false; prev_dot = true; continue; }
        prev_dot = false;
        if (is_pattern) { if (ch < 0x21 || ch > 0x7E) return false; }
        else if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')) return false;
    }
    return true;
}

fn containsXnPrefix(label: string): bool {
    if (label.len < 4) return false;
    let i: usize = 0;
    while (i < label.len - 3) : (i += 1) { if (strings.eqlCaseInsensitiveASCII(label[i..(i + 4)], "xn--", true)) return true; }
    return false;
}

fn matchDnsName(pattern_raw: string, hostname: string): bool {
    const pattern = unfqdn(pattern_raw);
    if (!isValidDnsLabels(pattern, true)) return false;
    const pat_dot = strings.indexOfChar(pattern, '.');
    const host_dot = strings.indexOfChar(hostname, '.');
    if ((pat_dot == null) != (host_dot == null)) return false;
    if (pat_dot == null) return strings.eqlCaseInsensitiveASCII(pattern, hostname, true);
    const p_dot = pat_dot.?; const h_dot = host_dot.?;
    const pat_first = pattern[0..p_dot]; const pat_rest = pattern[(p_dot + 1)..];
    const host_first = hostname[0..h_dot]; const host_rest = hostname[(h_dot + 1)..];
    if (!strings.eqlCaseInsensitiveASCII(pat_rest, host_rest, true)) return false;
    const first_star = strings.indexOfChar(pat_first, '*');
    if (first_star == null) return strings.eqlCaseInsensitiveASCII(pat_first, host_first, true);
    const star_idx = first_star.?;
    if (strings.indexOfChar(pat_first[(star_idx + 1)..], '*') != null) return false;
    if (containsXnPrefix(pat_first) || !strings.containsChar(pat_rest, '.')) return false;
    const prefix = pat_first[0..star_idx]; const suffix = pat_first[(star_idx + 1)..];
    if (prefix.len + suffix.len > host_first.len) return false;
    return strings.eqlCaseInsensitiveASCII(host_first[0..prefix.len], prefix, true) &&
        strings.eqlCaseInsensitiveASCII(host_first[(host_first.len - suffix.len)..], suffix, true);
}

fn hasUrlDelimiter(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch == '/' || ch == '\\' || ch == '?' || ch == '#' || ch == '@') return true;
        if (ch == 0xEF && i + 2 < s.len && s[i + 1] == 0xBC && s[i + 2] == 0x8F) return true;
    }
    return false;
}

pub fn checkX509ServerIdentity(x509: *boring.X509, hostname: string): bool {
    const host_unfqdn = unfqdn(hostname);
    if (hasUrlDelimiter(host_unfqdn)) return false;
    let host_ip_probe_buf: IPTextBuf = undefined;
    const host_is_ip = strings.isIPAddress(host_unfqdn) || canonicalizeIP(host_unfqdn, &host_ip_probe_buf) != null;
    let ascii_host_buf: [u8; 2048] = undefined;
    let normalized_host = host_unfqdn;
    if (!host_is_ip) {
        if (isNonCanonicalIPv4(host_unfqdn)) return false;
        if (!strings.isAllASCII(host_unfqdn)) {
            const converted_len = Bun__uidnaNameToASCII(host_unfqdn.ptr, host_unfqdn.len, &ascii_host_buf, ascii_host_buf.len);
            if (converted_len <= 0) return false;
            normalized_host = unfqdn(ascii_host_buf[0..@intCast(converted_len)]);
            if (isNonCanonicalIPv4(normalized_host)) return false;
        }
        if (!isValidDnsLabels(normalized_host, false)) return false;
    }
    let has_identifier_san = false;
    const index = boring.X509_get_ext_by_NID(x509, boring.NID_subject_alt_name, -1);
    if (index >= 0) {
        if (ext := boring.X509_get_ext(x509, index)) {
            if (boring.X509V3_EXT_get(ext) != boring.X509V3_EXT_get_nid(boring.NID_subject_alt_name)) return false;
            if (names_ := boring.X509V3_EXT_d2i(ext)) {
                const names = bun.cast(GeneralNameStack, names_);
                const names_guard = GeneralNameStackGuard{ names: names };
                let canonicalIPBuf: IPTextBuf = undefined; let certIPBuf: IPTextBuf = undefined;
                const host_ip = if (host_is_ip) (canonicalizeIP(host_unfqdn, &canonicalIPBuf) ?? host_unfqdn) else "";
                for (i in 0..boring.sk_GENERAL_NAME_num(names)) {
                    const name = boring.sk_GENERAL_NAME_value(names, i as usize) ?? continue;
                    switch (name.name_type) {
                        .GEN_DNS => {
                            has_identifier_san = true;
                            if (!host_is_ip) {
                                const dnsName = name.d.dNSName;
                                const dnsNameSlice = unsafe { dnsName.data[0..@as(usize, @intCast(dnsName.length))] };
                                if (matchDnsName(dnsNameSlice, normalized_host)) return true;
                            }
                        },
                        .GEN_IPADD => {
                            if (host_is_ip) {
                                if (cert_ip := ip2String(name.d.ip, &certIPBuf)) { if (strings.eql(host_ip, cert_ip)) return true; }
                            }
                        },
                        else => {},
                    }
                }
            }
        }
    }
    if (!host_is_ip && !has_identifier_san) {
        if (subject := boring.X509_get_subject_name(x509)) {
            let last: i32 = -1;
            while (true) {
                const entry_idx = boring.X509_NAME_get_index_by_NID(subject, boring.NID_commonName, last);
                if (entry_idx < 0) break;
                last = entry_idx;
                const entry = boring.X509_NAME_get_entry(subject, entry_idx) ?? continue;
                const data = boring.X509_NAME_ENTRY_get_data(entry) ?? continue;
                const cn_ptr = boring.ASN1_STRING_get0_data(data); const cn_len = boring.ASN1_STRING_length(data);
                if (cn_ptr == null || cn_len <= 0) continue;
                const cn = unsafe { cn_ptr[0..@as(usize, @intCast(cn_len))] };
                if (matchDnsName(cn, normalized_host)) return true;
            }
        }
    }
    return false;
}

export fn Bun__checkX509ServerIdentity(x509: *boring.X509, host: [*]const u8, len: usize): c_int {
    const host_slice = unsafe { host[0..len] };
    return if (checkX509ServerIdentity(x509, host_slice)) @as(c_int, 1) else @as(c_int, 0);
}

pub fn checkServerIdentity(
    ssl_ptr: *boring.SSL,
    hostname: string,
): bool {
    if (cert_chain := boring.SSL_get_peer_cert_chain(ssl_ptr)) {
        if (x509 := boring.sk_X509_value(cert_chain, 0)) {
            return checkX509ServerIdentity(x509, hostname);
        }
    }
    return false;
}

fn isSafeAltName(name: string): bool {
    for (ch of name) {
        if (ch == '"' || ch == '\\' || ch == ',' || ch == '\'' || ch < ' ' || ch > '~') return false;
    }
    return true;
}

fn writeEscapedAltName(out: *std.array_list.Managed(u8), prefix: string, name: string): ! {
    out.appendSlice(prefix)?;
    out.appendSlice(":")?;
    if (isSafeAltName(name)) {
        out.appendSlice(name)?;
        return;
    }
    out.append('"')?;
    const hex = "0123456789abcdef";
    for (ch of name) {
        if (ch == '\\') { out.appendSlice("\\\\")?; }
        else if (ch == '"') { out.appendSlice("\\\"")?; }
        else if (ch >= ' ' && ch != ',' && ch <= '~') { out.append(ch)?; }
        else {
            const u = @as([6]u8, [ '\\', 'u', '0', '0', hex[(ch & 0xf0) >> 4], hex[ch & 0x0f] ]);
            out.appendSlice(&u)?;
        }
    }
    out.append('"')?;
}

/// Writes Node's `checkServerIdentity` failure reason for the peer's leaf certificate.
pub fn writeServerIdentityMismatchReason(ssl_ptr: *boring.SSL, hostname: string, out: *std.array_list.Managed(u8)): ! {
    const NO_DNS = "Cert does not contain a DNS name";
    const host_unfqdn = unfqdn(hostname);
    let host_is_ip = if (pct := strings.indexOfChar(host_unfqdn, '%')) blk: {
        const prefix = host_unfqdn[0..pct];
        const zone = host_unfqdn[(pct + 1)..];
        let valid_zone = zone.len > 0;
        for (ch of zone) {
            if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '-' || ch == '.' || ch == ':')) {
                valid_zone = false;
                break;
            }
        }
        break :blk valid_zone && strings.indexOfChar(prefix, ':') != null && strings.isIPAddress(prefix);
    } else strings.isIPAddress(host_unfqdn);
    if (!host_is_ip) {
        if (isNonCanonicalIPv4(host_unfqdn)) {
            host_is_ip = true;
        } else if (!strings.isAllASCII(host_unfqdn)) {
            let ascii_host_buf: [2048]u8 = undefined;
            const converted_len = Bun__uidnaNameToASCII(host_unfqdn.ptr, host_unfqdn.len, &ascii_host_buf, ascii_host_buf.len);
            if (converted_len > 0 && isNonCanonicalIPv4(unfqdn(ascii_host_buf[0..@intCast(converted_len)]))) {
                host_is_ip = true;
            }
        }
    }
    let writer = out.writer();
    const cert_chain = boring.SSL_get_peer_cert_chain(ssl_ptr);
    const x509 = if (cert_chain != null) boring.sk_X509_value(cert_chain.?, 0) else null;
    if (x509 == null) { out.appendSlice(NO_DNS)?; return; }
    const index = boring.X509_get_ext_by_NID(x509.?, boring.NID_subject_alt_name, -1);
    const ext = if (index >= 0) boring.X509_get_ext(x509.?, index) else null;
    const names_raw = if (ext != null && boring.X509V3_EXT_get(ext.?) == boring.X509V3_EXT_get_nid(boring.NID_subject_alt_name)) boring.X509V3_EXT_d2i(ext.?) else null;
    if (names_raw != null) {
        const names = bun.cast(GeneralNameStack, names_raw.?);
        const names_guard = GeneralNameStackGuard{ names: names };
        const count = boring.sk_GENERAL_NAME_num(names);
        if (host_is_ip) {
            writer.print("IP: {s} is not in the cert's list: ", .{host_unfqdn})?;
            let certIPBuf: IPTextBuf = undefined;
            let first = true;
            for (i in 0..count) {
                const name = boring.sk_GENERAL_NAME_value(names, i as usize) ?? continue;
                if (name.name_type != .GEN_IPADD) continue;
                if (cert_ip := ip2String(name.d.ip, &certIPBuf)) {
                    if (!first) out.appendSlice(", ")?;
                    first = false;
                    out.appendSlice(cert_ip)?;
                }
            }
            return;
        }
        let has_dns = false; let has_id = false;
        for (i in 0..count) {
            const name = boring.sk_GENERAL_NAME_value(names, i as usize) ?? continue;
            if (name.name_type == .GEN_DNS) { has_id = true; has_dns = true; } else if (name.name_type == .GEN_IPADD || name.name_type == .GEN_URI) { has_id = true; }
        }
        if (has_id) {
            if (!has_dns) { out.appendSlice(NO_DNS)?; return; }
            writer.print("Host: {s}. is not in the cert's altnames: ", .{host_unfqdn})?;
            let first = true;
            for (i in 0..count) {
                const name = boring.sk_GENERAL_NAME_value(names, i as usize) ?? continue;
                if (name.name_type == .GEN_DNS || name.name_type == .GEN_URI) {
                    if (!first) out.appendSlice(", ")?;
                    first = false;
                    const s = if (name.name_type == .GEN_DNS) name.d.dNSName else name.d.uniformResourceIdentifier;
                    const alt_str = unsafe { s.data[0..@as(usize, @intCast(@max(s.length, 0)))] };
                    writeEscapedAltName(out, if (name.name_type == .GEN_DNS) "DNS" else "URI", alt_str)?;
                } else if (name.name_type == .GEN_IPADD) {
                    const ip_len: usize = @intCast(@max(name.d.ip.length, 0));
                    if (ip_len != 4 && ip_len != 16) continue;
                    if (!first) out.appendSlice(", ")?;
                    first = false;
                    const oct = unsafe { name.d.ip.data[0..ip_len] };
                    if (ip_len == 4) { writer.print("IP Address:{d}.{d}.{d}.{d}", .{ oct[0], oct[1], oct[2], oct[3] })?; }
                    else { out.appendSlice("IP Address:")?; for (g in 0..8) { if (g > 0) out.append(':')?; writer.print("{x}", .{(@as(u16, oct[g * 2]) << 8) | oct[g * 2 + 1]})?; } }
                }
            }
            return;
        }
    }
    if (host_is_ip) { writer.print("IP: {s} is not in the cert's list: ", .{host_unfqdn})?; return; }
    if (subject := boring.X509_get_subject_name(x509.?)) {
        const entry_idx = boring.X509_NAME_get_index_by_NID(subject, boring.NID_commonName, -1);
        const entry = if (entry_idx >= 0) boring.X509_NAME_get_entry(subject, entry_idx) else null;
        const data = if (entry != null) boring.X509_NAME_ENTRY_get_data(entry.?) else null;
        if (data != null && boring.ASN1_STRING_get0_data(data.?) != null && boring.ASN1_STRING_length(data.?) > 0) {
            writer.print("Host: {s}. is not cert's CN: {s}", .{ host_unfqdn, unsafe { boring.ASN1_STRING_get0_data(data.?)[0..@as(usize, @intCast(boring.ASN1_STRING_length(data.?)))] } })?; return;
        }
    }
    out.appendSlice(NO_DNS)?;
}
