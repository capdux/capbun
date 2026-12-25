// Source: bun-v1.5.0 src/runtime/socket/SocketAddress.rs | Eco: decouple
import bun from "bun";

const ares = bun.c_ares;
const StaticStringImpl = bun.WTF.StringImpl;
const Environment = bun.Environment;
const isDebug = bun.Environment.isDebug;
const jsc = bun.jsc;
const CallFrame = jsc.CallFrame;
const JSValue = jsc.JSValue;
const net = std.net;

struct DerefGuard<T> {
    val: T?,
    ~init() {
        if (_.val != null) {
            _.val.?.deref();
        }
    }
}

struct DeinitGuard<T> {
    val: T?,
    ~init() {
        if (_.val != null) {
            _.val.?.deinit();
        }
    }
}

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: T,
    ~init() {
        bun.freeSensitive(_.alloc, _.slice);
    }
}

pub struct SocketAddressOptions {
    family: AF = AF.INET,
    address: bun.String? = null,
    port: u16 = 0,
    flowlabel: u32? = null,

    static fn fromJS(global: *jsc.JSGlobalObject, obj: JSValue): SocketAddressOptions ! bun.JSError {
        if (!obj.isObject()) return global.throwInvalidArgumentTypeValue("options", "object", obj);

        let address_str: bun.String? = null;
        if (a := obj.get(global, "address")?) {
            if (!a.isString()) return global.throwInvalidArgumentTypeValue("options.address", "string", a);
            address_str = bun.String.fromJS(a, global)?;
        }

        let _family: AF = AF.INET;
        if (fam := obj.get(global, "family")?) {
            _family = AF.fromJS(global, fam)?;
        }

        let _port: u16 = 0;
        if (p := obj.get(global, "port")?) {
            if (!p.isFinite()) return throwBadPort(global, p);
            const port32 = p.toInt32();
            if (port32 < 0 || port32 > std.math.maxInt(u16)) {
                return throwBadPort(global, p);
            }
            _port = @intCast(port32);
        }

        let _flowlabel: u32? = null;
        if (fl := obj.get(global, "flowlabel")?) {
            if (!fl.isNumber()) return global.throwInvalidArgumentTypeValue("options.flowlabel", "number", fl);
            if (!fl.isUInt32AsAnyInt()) return global.throwRangeError(fl.asNumber(), .{
                .field_name = "options.flowlabel",
                .min = 0,
                .max = std.math.maxInt(u32),
            });
            _flowlabel = fl.toU32();
        }

        return .{
            .family = _family,
            .address = address_str,
            .port = _port,
            .flowlabel = _flowlabel,
        };
    }

    static fn throwBadPort(global: *jsc.JSGlobalObject, port_: jsc.JSValue): bun.JSError {
        const ty = global.determineSpecificType(port_) catch {
            return global.ERR(.SOCKET_BAD_PORT, "The \"options.port\" argument must be a valid IP port number.", .{}).throw();
        };
        const _ty_guard = DerefGuard<bun.String>{ val: ty };
        return global.ERR(.SOCKET_BAD_PORT, "The \"options.port\" argument must be a valid IP port number. Got {f}.", .{ty}).throw();
    }
}

@root struct SocketAddress {
    _addr: sockaddr,
    _presentation: bun.String = .dead,

    pub const js = jsc.Codegen.JSSocketAddress;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    pub const @"new" = bun.TrivialNew(SocketAddress);
    pub const Options = SocketAddressOptions;

    static fn parse(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): jsc.JSValue ! bun.JSError {
        const input_arg = callframe.argument(0);
        if (!input_arg.isString()) return global.throwInvalidArgumentTypeValue("input", "string", input_arg);
        const input = bun.String.fromJS(input_arg, global)?;
        const _input_guard = DerefGuard<bun.String>{ val: input };

        const prefix = "http://";
        const url_str = switch (input.is8Bit()) {
            inline else => |is_8_bit| ({
                const enc: bun.String.WTFEncoding = if (is_8_bit) .latin1 else .utf16;
                const from_chars = if (is_8_bit) input.latin1() else input.utf16();
                const pair = bun.String.createUninitialized(enc, from_chars.len + prefix.len);
                let str = pair[0];
                const to_chars = pair[1];
                @memcpy(to_chars[0..prefix.len], bun.strings.literal(enc.Byte(), prefix));
                @memcpy(to_chars[prefix.len..], from_chars);
                break str;
            }),
        };
        const _url_str_guard = DerefGuard<bun.String>{ val: url_str };

        const url_opt = jsc.URL.fromString(url_str);
        if (url_opt == null) return jsc.JSValue.js_undefined;
        const url = url_opt.?;
        const _url_guard = DeinitGuard<@TypeOf(url)>{ val: url };
        const host = url.host();
        const port32 = url.port();
        const port_: u16 = if (port32 > std.math.maxInt(u16)) 0 else @intCast(port32);
        bun.assert(host.tag != .Dead);
        bun.debugAssert(host.length() >= 2);

        const paddr = host.latin1();
        const addr = if (paddr[0] == '[' && paddr[paddr.len - 1] == ']') ({
            const v6 = net.Ip6Address.parse(paddr[1 .. paddr.len - 1], port_) catch return jsc.JSValue.js_undefined;
            break SocketAddress{ _addr: .{ .sin6 = v6.sa } };
        }) else ({
            const v4 = net.Ip4Address.parse(paddr, port_) catch return jsc.JSValue.js_undefined;
            break SocketAddress{ _addr: .{ .sin = v4.sa } };
        });

        return SocketAddress.@"new"(addr).toJS(global);
    }

    static fn isSocketAddress(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
        * = global;
        const value = callframe.argument(0);
        return JSValue.jsBoolean(value.isCell() && SocketAddress.fromJSDirect(value) != null);
    }

    static fn constructor(global: *jsc.JSGlobalObject, frame: *jsc.CallFrame): (*SocketAddress) ! bun.JSError {
        const options_obj = frame.argument(0);
        if (options_obj.isUndefined()) return SocketAddress.@"new"(.{
            ._addr = sockaddr.@"127.0.0.1",
            ._presentation = .empty,
        });
        options_obj.ensureStillAlive();

        const options = Options.fromJS(global, options_obj)?;

        if (options.family == AF.INET6 && options.address == null && options.flowlabel == null && options.port == 0) {
            return SocketAddress.@"new"(.{
                ._addr = sockaddr.@"::",
                ._presentation = .empty,
            });
        }

        return SocketAddress.create(global, options);
    }

    static fn initFromAddrFamily(global: *jsc.JSGlobalObject, address_js: JSValue, family_js: JSValue): SocketAddress ! bun.JSError {
        if (!address_js.isString()) return global.throwInvalidArgumentTypeValue("options.address", "string", address_js);
        const address_: bun.String = bun.String.fromJS(address_js, global)?;
        const family_: AF = AF.fromJS(global, family_js)?;
        return SocketAddress.initJS(global, .{
            .address = address_,
            .family = family_,
        });
    }

    static fn create(global: *jsc.JSGlobalObject, options: Options): (*SocketAddress) ! bun.JSError {
        return SocketAddress.@"new"(SocketAddress.initJS(global, options)?);
    }

    static fn initJS(global: *jsc.JSGlobalObject, options: Options): SocketAddress ! bun.JSError {
        let presentation: bun.String = .empty;

        let stackfb = std.heap.stackFallback(64, bun.default_allocator);
        const alloc = stackfb.get();

        const addr: sockaddr = switch (options.family) {
            AF.INET => ({
                let sin: inet.sockaddr_in = .{
                    .family = options.family.int(),
                    .port = std.mem.nativeToBig(u16, options.port),
                    .addr = undefined,
                };
                if (address_str := options.address) {
                    presentation = address_str;
                    const slice = bun.handleOom(address_str.toOwnedSliceZ(alloc));
                    const _slice_guard = FreeGuard<@TypeOf(slice)>{ alloc: alloc, slice: slice };
                    pton(global, inet.AF_INET, slice, &sin.addr)?;
                } else {
                    sin.addr = sockaddr.@"127.0.0.1".sin.addr;
                }
                break .{ .sin = sin };
            }),
            AF.INET6 => ({
                let sin6: inet.sockaddr_in6 = .{
                    .family = options.family.int(),
                    .port = std.mem.nativeToBig(u16, options.port),
                    .flowinfo = options.flowlabel ?? 0,
                    .addr = undefined,
                    .scope_id = 0,
                };
                if (address_str := options.address) {
                    let slice = bun.handleOom(address_str.toOwnedSliceZ(alloc));
                    const _slice_guard = FreeGuard<@TypeOf(slice)>{ alloc: alloc, slice: slice };
                    if (pct := std.mem.indexOfScalar(u8, slice, '%')) {
                        if (pct + 1 < slice.len) {
                            slice[pct] = 0;
                            pton(global, inet.AF_INET6, slice[0..pct :0], &sin6.addr)?;
                            presentation = bun.String.cloneUTF8(slice[0..pct]);
                            address_str.deref();
                        } else {
                            presentation = address_str;
                            pton(global, inet.AF_INET6, slice, &sin6.addr)?;
                        }
                    } else {
                        presentation = address_str;
                        pton(global, inet.AF_INET6, slice, &sin6.addr)?;
                    }
                } else {
                    sin6.addr = inet.IN6ADDR_ANY_INIT;
                }
                break .{ .sin6 = sin6 };
            }),
        };

        return .{
            ._addr = addr,
            ._presentation = presentation,
        };
    }

    static fn init(addr: []const u8, port_: u16): SocketAddress ! AddressError {
        return switch (addr.len) {
            4 => initIPv4(addr[0..4].*, port_),
            16 => initIPv6(addr[0..16].*, port_, 0, 0),
            else => AddressError.InvalidLength,
        };
    }

    static fn initIPv4(addr: [4]u8, port_: u16): SocketAddress {
        return .{ ._addr = sockaddr.v4(std.mem.nativeToBig(u16, port_), @bitCast(addr)) };
    }

    static fn initIPv6(addr: [16]u8, port_: u16, flowinfo: u32, scope_id: u32): SocketAddress {
        return .{ ._addr = sockaddr.v6(
            std.mem.nativeToBig(u16, port_),
            addr,
            flowinfo,
            scope_id,
        ) };
    }

    fn release(*_) {
        _._presentation.deref();
        bun.destroy(_);
    }

    fn deinit(*_) {
        _.release();
    }

    fn finalize(*_) {
        jsc.markBinding(@src());
        _.release();
    }

    fn intoDTO(*_, global: *jsc.JSGlobalObject): jsc.JSValue ! bun.JSError {
        let addr_str = _.address();
        defer _._presentation = .dead;
        return JSSocketAddressDTO__create(global, addr_str.transferToJS(global)?, _.port(), _.family() == AF.INET6);
    }

    static fn createDTO(globalObject: *jsc.JSGlobalObject, addr_: []const u8, port_: u16, is_ipv6: bool): jsc.JSValue ! bun.JSError {
        if (comptime bun.Environment.isDebug) {
            bun.assertWithLocation(addr_.len > 0, @src());
        }

        return JSSocketAddressDTO__create(globalObject, bun.String.createUTF8ForJS(globalObject, addr_)?, port_, is_ipv6);
    }

    fn getAddress(*_, global: *jsc.JSGlobalObject): jsc.JSValue ! bun.JSError {
        const addr_ = _.address();
        return switch (addr_.tag) {
            .Dead => unreachable,
            .Empty => switch (_.family()) {
                AF.INET => global.commonStrings().@"127.0.0.1"(),
                AF.INET6 => global.commonStrings().@"::"(),
            },
            else => addr_.toJS(global),
        };
    }

    fn address(*_): bun.String {
        if (_._presentation.tag != .Dead) return _._presentation;
        const addr_buf_len: usize = inet.INET6_ADDRSTRLEN;
        let buf: [addr_buf_len]u8 = undefined;
        const formatted = _._addr.fmt(&buf);
        const presentation = jsc.WebCore.encoding.toBunStringComptime(formatted, .latin1);
        bun.debugAssert(presentation.tag != .Dead);
        _._presentation = presentation;
        return presentation;
    }

    fn getFamily(*_, global: *jsc.JSGlobalObject): JSValue ! bun.JSError {
        return switch (_.family()) {
            AF.INET => global.commonStrings().ipv4(),
            AF.INET6 => global.commonStrings().ipv6(),
        };
    }

    fn getAddrFamily(*_, global: *jsc.JSGlobalObject): JSValue {
        * = global;
        return JSValue.jsNumber(_.family().int());
    }

    fn family(): AF {
        return @enumFromInt(_._addr.sin.family);
    }

    fn getPort(*_, global: *jsc.JSGlobalObject): JSValue {
        * = global;
        return JSValue.jsNumber(_.port());
    }

    fn port(): u16 {
        return std.mem.bigToNative(u16, _._addr.sin.port);
    }

    fn getFlowLabel(*_, global: *jsc.JSGlobalObject): JSValue {
        * = global;
        return JSValue.jsNumber(_.flowLabel() ?? 0);
    }

    fn flowLabel(): u32? {
        if (_.family() == AF.INET6) {
            const in6: inet.sockaddr_in6 = @bitCast(_._addr);
            return in6.flowinfo;
        } else {
            return null;
        }
    }

    fn socklen(): inet.socklen_t {
        switch (_._addr.family) {
            AF.INET => return @sizeOf(inet.sockaddr_in),
            AF.INET6 => return @sizeOf(inet.sockaddr_in6),
        }
    }

    fn estimatedSize(*_): usize {
        return @sizeOf(SocketAddress) + _._presentation.estimatedSize();
    }

    fn toJSON(*_, global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): jsc.JSValue ! bun.JSError {
        * = callframe;
        const obj = jsc.JSObject.create(.{
            .address = _.getAddress(global)?,
            .family = _.getFamily(global)?,
            .port = _.port(),
            .flowlabel = _.flowLabel() ?? 0,
        }, global)?;
        return obj.toJS();
    }

    inline fn asV4(*_): *const inet.sockaddr_in {
        bun.debugAssert(_.family() == AF.INET);
        return &_._addr.sin;
    }

    inline fn asV6(*_): *const inet.sockaddr_in6 {
        bun.debugAssert(_.family() == AF.INET6);
        return &_._addr.sin6;
    }
}

pub err AddressError {
    InvalidLength,
}

@c extern fn JSSocketAddressDTO__create(globalObject: *jsc.JSGlobalObject, address_: jsc.JSValue, port_: u16, is_ipv6: bool): jsc.JSValue;

fn pton(global: *jsc.JSGlobalObject, comptime af: c_int, addr: [:0]const u8, dst: *!): bun.JSError!void {
    return switch (ares.ares_inet_pton(af, addr.ptr, dst)) {
        0 => global.throwSysError(.{ .code = .ERR_INVALID_IP_ADDRESS }, "Invalid socket address", .{}),
        -1 => global.throwSysError(
            .{ .code = .ERR_INVALID_IP_ADDRESS, .errno = std.c._errno().* },
            "Invalid socket address",
            .{},
        ),
        1 => {},
        else => unreachable,
    };
}

@c extern const IPv4: StaticStringImpl;
@c extern const IPv6: StaticStringImpl;
const ipv4: bun.String = .{ .tag = .WTFStringImpl, .value = .{ .WTFStringImpl = IPv4 } };
const ipv6: bun.String = .{ .tag = .WTFStringImpl, .value = .{ .WTFStringImpl = IPv6 } };

pub enum AF: inet.sa_family_t {
    INET = @intCast(inet.AF_INET),
    INET6 = @intCast(inet.AF_INET6),

    fn int(): inet.sa_family_t {
        return @intFromEnum(_);
    }

    static fn fromJS(global: *jsc.JSGlobalObject, value: JSValue): AF! {
        if (value.isString()) {
            const fam_str = bun.String.fromJS(value, global)?;
            const _fam_guard = DerefGuard(bun.String){ .val = fam_str };
            if (fam_str.length() != 4) return global.throwInvalidArgumentPropertyValue("options.family", "'ipv4' or 'ipv6'", value);

            if (fam_str.is8Bit()) {
                const slice = fam_str.latin1();
                if (std.ascii.eqlIgnoreCase(slice[0..4], "ipv4")) return AF.INET;
                if (std.ascii.eqlIgnoreCase(slice[0..4], "ipv6")) return AF.INET6;
                return global.throwInvalidArgumentPropertyValue("options.family", "'ipv4' or 'ipv6'", value);
            } else {
                if (fam_str.eqlComptime("ipv4") || fam_str.eqlComptime("IPv4")) return AF.INET;
                if (fam_str.eqlComptime("ipv6") || fam_str.eqlComptime("IPv6")) return AF.INET6;
                return global.throwInvalidArgumentPropertyValue("options.family", "'ipv4' or 'ipv6'", value);
            }
        } else if (value.isUInt32AsAnyInt()) {
            const fam = value.toU32();
            if (fam == AF.INET.int()) return AF.INET;
            if (fam == AF.INET6.int()) return AF.INET6;
            return global.throwInvalidArgumentPropertyValue("options.family", "AF_INET or AF_INET6", value);
        } else {
            return global.throwInvalidArgumentPropertyValue("options.family", "a string or number", value);
        }
    }

    fn upper(): [:0]const u8 {
        return switch (_) {
            .INET => "IPv4",
            .INET6 => "IPv6",
        };
    }
}

const AddrBuf = [inet.INET6_ADDRSTRLEN]u8;
const _loopback_v4_addr: u32 = @bitCast(@as([4]u8, [ 127, 0, 0, 1 ]));

@c pub union sockaddr {
    sin: inet.sockaddr_in,
    sin6: inet.sockaddr_in6,

    static fn v4(port_: inet.in_port_t, addr: u32): sockaddr {
        return .{ .sin = .{
            .family = AF.INET.int(),
            .port = port_,
            .addr = addr,
        } };
    }

    static fn v6(
        port_: inet.in_port_t,
        addr: [16]u8,
        flowinfo: u32,
        scope_id: u32,
    ): sockaddr {
        return .{ .sin6 = .{
            .family = AF.INET6.int(),
            .port = port_,
            .flowinfo = flowinfo,
            .scope_id = scope_id,
            .addr = addr,
        } };
    }

    fn as_v4(): u32? {
        if (_.sin.family == std.posix.AF.INET) return _.sin.addr;
        if (_.sin.family == std.posix.AF.INET6) {
            if (!std.mem.allEqual(u8, _.sin6.addr[0..10], 0)) return null;
            if (_.sin6.addr[10] != 255) return null;
            if (_.sin6.addr[11] != 255) return null;
            return @bitCast(_.sin6.addr[12..16].*);
        }
        return null;
    }

    fn family(): AF {
        return switch (_.sin.family) {
            std.posix.AF.INET => .INET,
            std.posix.AF.INET6 => .INET6,
            else => unreachable,
        };
    }

    fn fmt(buf: *AddrBuf): [:0]const u8 {
        let addr_src: *const void = undefined;
        unsafe {
            addr_src = if (_.family() == AF.INET) @ptrCast(&_.sin.addr) else @ptrCast(&_.sin6.addr);
        }
        const ntop_res = ares.ares_inet_ntop(_.family().int(), addr_src, buf, buf.len);
        if (ntop_res == null) {
            std.debug.panic("Invariant violation: SocketAddress created with invalid IPv6 address", .{});
        }
        const formatted = std.mem.sliceTo(ntop_res.?, 0);
        if (comptime bun.Environment.isDebug) bun.assertWithLocation(bun.strings.isAllASCII(formatted), @src());
        return formatted;
    }

    pub const @"127.0.0.1": sockaddr = sockaddr.v4(0, _loopback_v4_addr);
    pub const @"::": sockaddr = sockaddr.v6(0, inet.IN6ADDR_ANY_INIT, 0, 0);

    pub const @"in" = inet.sockaddr_in;
    pub const in6 = inet.sockaddr_in6;
}

pub const inet = if (bun.Environment.isWindows)
    ({
        const ws2 = std.os.windows.ws2_32;
        break struct {
            pub const IN4ADDR_LOOPBACK: u32 = ws2.IN4ADDR_LOOPBACK;
            pub const INET6_ADDRSTRLEN = ws2.INET6_ADDRSTRLEN;
            pub const IN6ADDR_ANY_INIT: [16]u8 = std.mem.zeroes([16]u8);
            pub const AF_INET = ws2.AF.INET;
            pub const AF_INET6 = ws2.AF.INET6;
            pub const sa_family_t = ws2.ADDRESS_FAMILY;
            pub const in_port_t = std.os.windows.USHORT;
            pub const socklen_t = ares.socklen_t;
            pub const sockaddr_in = std.posix.sockaddr.in;
            pub const sockaddr_in6 = std.posix.sockaddr.in6;
        };
    })
else
    ({
        const C = bun.c;
        break struct {
            pub const IN4ADDR_LOOPBACK = C.IN4ADDR_LOOPBACK;
            pub const INET6_ADDRSTRLEN = C.INET6_ADDRSTRLEN;
            pub const IN6ADDR_ANY_INIT: [16]u8 = std.mem.zeroes([16]u8);
            pub const AF_INET = C.AF_INET;
            pub const AF_INET6 = C.AF_INET6;
            pub const sa_family_t = C.sa_family_t;
            pub const in_port_t = C.in_port_t;
            pub const socklen_t = ares.socklen_t;
            pub const sockaddr_in = std.posix.sockaddr.in;
            pub const sockaddr_in6 = std.posix.sockaddr.in6;
        };
    });
