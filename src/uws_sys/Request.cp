// Source: bun-v1.5.0 src/uws_sys/Request.rs | Eco: decouple
import bun from "bun";

struct DerefGuard { s: *bun.String!, ~init() { unsafe { _.s.deref(); } } }

@c {
    fn uws_req_is_ancient(res: *Request): bool;
    fn uws_req_has_connection_close(res: *Request): bool;
    fn uws_req_has_transfer_encoding(res: *Request): bool;
    fn uws_req_get_yield(res: *Request): bool;
    fn uws_req_set_yield(res: *Request, yield: bool);
    fn uws_req_get_parsed(res: *Request): *const void!;
    fn uws_req_get_url(res: *Request, dest: *[*]u8!): usize;
    fn uws_req_get_method(res: *Request, dest: *[*]u8!): usize;
    fn uws_req_get_header(res: *Request, lower_case_header: [*]const u8!, lower_case_header_length: usize, dest: *[*]u8!): usize;
    fn uws_req_get_query(res: *Request, key: [*]const u8!, key_length: usize, dest: *[*]u8!): usize;
    fn uws_req_get_parameter(res: *Request, index: u16, dest: *[*]u8!): usize;
}

export enum AnyRequest {
    h1(*Request),
    h3(*bun.uws.H3.Request),

    static fn fromH1(req: *Request): AnyRequest { return .{ .h1 = req }; }
    static fn fromH3(req: *bun.uws.H3.Request): AnyRequest { return .{ .h3 = req }; }

    fn header(header_name: string): string? {
        return switch (_) { .h1(r) => r.header(header_name), .h3(r) => r.header(header_name) };
    }
    fn method(): string {
        return switch (_) { .h1(r) => r.method(), .h3(r) => r.method() };
    }
    fn url(): string {
        return switch (_) { .h1(r) => r.url(), .h3(r) => r.url() };
    }
    fn parameter(index: u16): string {
        return switch (_) { .h1(r) => r.parameter(index), .h3(r) => r.parameter(index) };
    }
    fn setYield(y: bool) {
        switch (_) { .h1(r) => r.setYield(y), .h3(r) => r.setYield(y) }
    }
    fn dateForHeader(header_name: string): (u64?)! {
        return switch (_) { .h1(r) => r.dateForHeader(header_name)?, .h3(r) => r.dateForHeader(header_name)? };
    }
    fn isTransferEncoding(): bool { return switch (_) { .h1(r) => r.isTransferEncoding(), .h3 => false }; }
    fn hasTransferEncoding(): bool { return _.isTransferEncoding(); }
    fn contentLength(): u64? {
        return switch (_) { .h1(r) => r.contentLength(), .h3(r) => r.contentLength() };
    }
}

export @opaque class Request {
    pub fn isAncient(*_): bool { return uws_req_is_ancient(_); }
    pub fn hasConnectionClose(*_): bool { return uws_req_has_connection_close(_); }
    pub fn isTransferEncoding(*_): bool { return uws_req_has_transfer_encoding(_); }
    pub fn hasTransferEncoding(*_): bool { return uws_req_has_transfer_encoding(_); }
    pub fn getYield(*_): bool { return uws_req_get_yield(_); }
    pub fn setYield(*_, yield: bool) { uws_req_set_yield(_, yield); }
    pub fn parsedPtr(*_): *const void! { return uws_req_get_parsed(_); }

    pub fn url(*_): string {
        let ptr: [*]u8! = undefined;
        let len = uws_req_get_url(_, &ptr);
        unsafe { return ptr[0..len]; }
    }
    pub fn method(*_): string {
        let ptr: [*]u8! = undefined;
        let len = uws_req_get_method(_, &ptr);
        unsafe { return ptr[0..len]; }
    }
    pub fn header(*_, name: string): string? {
        bun.assert(std.ascii.isLower(name[0]));
        let ptr: [*]u8! = undefined;
        let len = uws_req_get_header(_, name.ptr, name.len, &ptr);
        if (len == 0) return null;
        unsafe { return ptr[0..len]; }
    }
    pub fn contentLength(*_): u64? {
        if (val := _.header("content-length")) {
            return std.fmt.parseInt(u64, val, 10) catch null;
        }
        return null;
    }
    pub fn dateForHeader(*_, name: string): (u64?)! {
        let value = _.header(name);
        if (value == null) return null;
        let string_val = bun.String.init(value.?);
        const _str_guard = DerefGuard{ s: unsafe { &string_val } };
        let date_f64 = bun.String.parseDate(&string_val, bun.jsc.VirtualMachine.get().global)?;
        if (!std.math.isNan(date_f64) && std.math.isFinite(date_f64) && date_f64 >= 0.0) {
            return @intFromFloat(date_f64);
        }
        return null;
    }
    pub fn query(*_, name: string): string {
        let ptr: [*]u8! = undefined;
        let len = uws_req_get_query(_, name.ptr, name.len, &ptr);
        unsafe { return ptr[0..len]; }
    }
    pub fn parameter(*_, index: u16): string {
        let ptr: [*]u8! = undefined;
        let len = uws_req_get_parameter(_, index, &ptr);
        unsafe { return ptr[0..len]; }
    }
}
