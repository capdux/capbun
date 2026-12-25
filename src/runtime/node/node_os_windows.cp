// Source: bun-v1.5.0 src/runtime/node/node_os_windows.rs | Eco: bun-only

//! CPU and network interface lists for `node:os` and `process.report`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopePtr = *!?;
pub type ProcessorsPtr = *!?;
pub type InterfacesPtr = *!?;
pub type JSValue = i64;

pub err JsError {
    PendingException,
}

@c pub struct ProcessorTimes {
    user: u64 = 0,
    sys: u64 = 0,
    idle: u64 = 0,
    irq: u64 = 0,
}

@c pub struct CPUTimes {
    user: u64 = 0,
    nice: u64 = 0,
    sys: u64 = 0,
    idle: u64 = 0,
    irq: u64 = 0,

    static fn fromProcessorTimes(times: ProcessorTimes): CPUTimes {
        return CPUTimes{
            user: times.user,
            nice: 0,
            sys: times.sys,
            idle: times.idle,
            irq: times.irq,
        };
    }
}

@c pub struct ProcessorView {
    model_ptr: ([*]const u8!)? = null,
    model_len: usize = 0,
    has_model: bool = false,
    speed_mhz: u32 = 0,
    has_speed: bool = false,
    times: ProcessorTimes = ProcessorTimes{},
}

@c pub struct InterfaceView {
    name_ptr: ([*]const u8!)? = null,
    name_len: usize = 0,
    mac: [6]u8 = [ 0, 0, 0, 0, 0, 0 ],
    is_loopback: bool = false,
    address_count: usize = 0,
}

@c pub struct InterfaceAddressView {
    is_ipv6: bool = false,
    ip_bytes: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],
    netmask_bytes: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],
    prefix_len: u8 = 0,
    has_scope_id: bool = false,
    scope_id: u32 = 0,
}

pub @c {
    fn Bun__sys__win__processors(out_len: *usize!): ProcessorsPtr;
    fn Bun__sys__win__processorsGet(list: ProcessorsPtr, index: usize, out: *ProcessorView!);
    fn Bun__sys__win__processorsDrop(list: ProcessorsPtr);

    fn Bun__sys__win__networkInterfaces(out_len: *usize!, out_errno: *c_int!): InterfacesPtr;
    fn Bun__sys__win__networkInterfacesGet(list: InterfacesPtr, index: usize, out: *InterfaceView!);
    fn Bun__sys__win__networkInterfacesGetAddr(
        list: InterfacesPtr,
        iface_index: usize,
        addr_index: usize,
        out: *InterfaceAddressView!,
    );
    fn Bun__sys__win__networkInterfacesDrop(list: InterfacesPtr);

    fn Bun__errno__toUv(errno: c_int): c_int;
    fn Bun__JsScope__global(cx: JsScopePtr): JSGlobalObjectPtr;
    fn Bun__JSValue__createUtf8(global: JSGlobalObjectPtr, ptr: ([*]const u8!)?, len: usize, out: *JSValue!): bool;
    fn Bun__JSValue__createEmptyObject(global: JSGlobalObjectPtr, capacity: usize): JSValue;
    fn Bun__JSValue__createEmptyArray(global: JSGlobalObjectPtr, len: usize, out: *JSValue!): bool;
    fn Bun__JSValue__putProp(obj: JSValue, global: JSGlobalObjectPtr, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValue);
    fn Bun__JSValue__putIndex(arr: JSValue, global: JSGlobalObjectPtr, index: u32, val: JSValue): bool;
    fn Bun__JSValue__getOwn(obj: JSValue, global: JSGlobalObjectPtr, key_ptr: ([*]const u8!)?, key_len: usize, out_found: *bool!, out_val: *JSValue!): bool;
    fn Bun__JSValue__putMayBeIndex(obj: JSValue, global: JSGlobalObjectPtr, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValue): bool;
    fn Bun__JSValue__getLength(arr: JSValue, global: JSGlobalObjectPtr, out_len: *u32!): bool;
    fn Bun__JSValue__jsNumber(n: f64): JSValue;
    fn Bun__JSValue__jsBoolean(b: bool): JSValue;
    fn Bun__CommonStrings__unknown(global: JSGlobalObjectPtr): JSValue;
    fn Bun__CommonStrings__ipv4(global: JSGlobalObjectPtr): JSValue;
    fn Bun__CommonStrings__ipv6(global: JSGlobalObjectPtr): JSValue;
    fn Bun__CPUTimes__toValue(times: *const CPUTimes!, global: JSGlobalObjectPtr): JSValue;
    fn Bun__CPUTimes__putFields(times: *const CPUTimes!, cpu: JSValue, global: JSGlobalObjectPtr);
    fn Bun__Os__throwInterfaceAddressesError(global: JSGlobalObjectPtr, uv_errno: c_int);
    fn Bun__Jsc__toHostFnResult(global: JSGlobalObjectPtr, ok: bool, val: JSValue): JSValue;
    fn Bun__fmt__ipAddress(is_ipv6: bool, bytes: *const [16]u8!, has_prefix: bool, prefix_len: u8, out_buf: [*]u8!, out_cap: usize): usize;
}

/// RAII handle to Windows processor list.
pub struct ProcessorsHandle {
    ptr: ProcessorsPtr = null,
    len: usize = 0,

    static fn query(): ProcessorsHandle {
        let count: usize = 0;
        const raw = unsafe { Bun__sys__win__processors(&count) };
        return ProcessorsHandle{ ptr: raw, len: count };
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn get(index: usize): ProcessorView {
        let view = ProcessorView{};
        unsafe { Bun__sys__win__processorsGet(_.ptr, index, &view); }
        return view;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__sys__win__processorsDrop(p); }
        }
    }
}

/// RAII handle to Windows network interfaces list.
pub struct InterfacesHandle {
    ptr: InterfacesPtr = null,
    len: usize = 0,

    static fn query(out_errno: *c_int!): InterfacesHandle {
        let count: usize = 0;
        const raw = unsafe { Bun__sys__win__networkInterfaces(&count, out_errno) };
        return InterfacesHandle{ ptr: raw, len: count };
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn get(index: usize): InterfaceView {
        let view = InterfaceView{};
        unsafe { Bun__sys__win__networkInterfacesGet(_.ptr, index, &view); }
        return view;
    }

    fn getAddress(iface_index: usize, addr_index: usize): InterfaceAddressView {
        let view = InterfaceAddressView{};
        unsafe { Bun__sys__win__networkInterfacesGetAddr(_.ptr, iface_index, addr_index, &view); }
        return view;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__sys__win__networkInterfacesDrop(p); }
        }
    }
}

fn createUtf8(global: JSGlobalObjectPtr, s: string): JSValue!JsError {
    let val: JSValue = 0;
    if (!unsafe { Bun__JSValue__createUtf8(global, s.ptr, s.len, &val) }) {
        return error.PendingException;
    }
    return val;
}

fn putProp(obj: JSValue, global: JSGlobalObjectPtr, key: string, val: JSValue) {
    unsafe { Bun__JSValue__putProp(obj, global, key.ptr, key.len, val); }
}

fn putCpuFields(global: JSGlobalObjectPtr, cpu: JSValue, processor: ProcessorView)!JsError {
    let model: JSValue = 0;
    if (processor.has_model) {
        let model_slice: string = "";
        if (p := processor.model_ptr) {
            model_slice = unsafe { p[0..processor.model_len] };
        }
        model = createUtf8(global, model_slice)?;
    } else {
        model = unsafe { Bun__CommonStrings__unknown(global) };
    }
    putProp(cpu, global, "model", model);
    const speed_mhz = if (processor.has_speed) processor.speed_mhz else 0;
    const speed = unsafe { Bun__JSValue__jsNumber(@as(f64, @floatFromInt(speed_mhz))) };
    putProp(cpu, global, "speed", speed);
}

/// `null` if the system query fails.
pub fn cpus(global: JSGlobalObjectPtr): (JSValue?)!JsError {
    const procs = ProcessorsHandle.query();
    if (!procs.isPresent()) {
        return null;
    }
    let arr: JSValue = 0;
    if (!unsafe { Bun__JSValue__createEmptyArray(global, procs.len, &arr) }) {
        return error.PendingException;
    }
    let i: usize = 0;
    while (i < procs.len) : (i += 1) {
        const processor = procs.get(i);
        const cpu = unsafe { Bun__JSValue__createEmptyObject(global, 3) };
        putCpuFields(global, cpu, processor)?;
        const cpu_times = CPUTimes.fromProcessorTimes(processor.times);
        const times_val = unsafe { Bun__CPUTimes__toValue(&cpu_times, global) };
        putProp(cpu, global, "times", times_val);
        if (!unsafe { Bun__JSValue__putIndex(arr, global, @as(u32, @intCast(i)), cpu) }) {
            return error.PendingException;
        }
    }
    return arr;
}

fn createReportCpus(global: JSGlobalObjectPtr): JSValue!JsError {
    const procs = ProcessorsHandle.query();
    if (!procs.isPresent()) {
        let empty_arr: JSValue = 0;
        if (!unsafe { Bun__JSValue__createEmptyArray(global, 0, &empty_arr) }) {
            return error.PendingException;
        }
        return empty_arr;
    }
    let arr: JSValue = 0;
    if (!unsafe { Bun__JSValue__createEmptyArray(global, procs.len, &arr) }) {
        return error.PendingException;
    }
    let i: usize = 0;
    while (i < procs.len) : (i += 1) {
        const processor = procs.get(i);
        const cpu = unsafe { Bun__JSValue__createEmptyObject(global, 7) };
        putCpuFields(global, cpu, processor)?;
        const cpu_times = CPUTimes.fromProcessorTimes(processor.times);
        unsafe { Bun__CPUTimes__putFields(&cpu_times, cpu, global); }
        if (!unsafe { Bun__JSValue__putIndex(arr, global, @as(u32, @intCast(i)), cpu) }) {
            return error.PendingException;
        }
    }
    return arr;
}

pub export fn Bun__Os__createReportCpus(global: JSGlobalObjectPtr): JSValue {
    const val = createReportCpus(global) catch {
        return unsafe { Bun__Jsc__toHostFnResult(global, false, 0) };
    };
    return unsafe { Bun__Jsc__toHostFnResult(global, true, val) };
}

fn formatIp(global: JSGlobalObjectPtr, is_ipv6: bool, bytes: [16]u8, has_prefix: bool, prefix_len: u8): JSValue!JsError {
    let buf: [64]u8 = undefined;
    const written = unsafe { Bun__fmt__ipAddress(is_ipv6, &bytes, has_prefix, prefix_len, &buf[0], buf.len) };
    return createUtf8(global, buf[0..written]);
}

fn putAddressFields(global: JSGlobalObjectPtr, entry: JSValue, address: InterfaceAddressView)!JsError {
    const ip = formatIp(global, address.is_ipv6, address.ip_bytes, false, 0)?;
    putProp(entry, global, "address", ip);
    const netmask = formatIp(global, address.is_ipv6, address.netmask_bytes, false, 0)?;
    putProp(entry, global, "netmask", netmask);
    const family = if (address.is_ipv6)
        unsafe { Bun__CommonStrings__ipv6(global) }
    else
        unsafe { Bun__CommonStrings__ipv4(global) };
    putProp(entry, global, "family", family);
}

fn putMac(global: JSGlobalObjectPtr, entry: JSValue, mac: [6]u8)!JsError {
    const hex: string = "0123456789abcdef";
    let buf: [17]u8 = undefined;
    let i: usize = 0;
    while (i < 6) : (i += 1) {
        const b = mac[i];
        buf[i * 3] = hex[b >> 4];
        buf[i * 3 + 1] = hex[b & 0x0f];
        if (i < 5) {
            buf[i * 3 + 2] = ':';
        }
    }
    const mac_val = createUtf8(global, buf[0..17])?;
    putProp(entry, global, "mac", mac_val);
}

fn putScopeId(global: JSGlobalObjectPtr, entry: JSValue, address: InterfaceAddressView) {
    if (address.has_scope_id) {
        const val = unsafe { Bun__JSValue__jsNumber(@as(f64, @floatFromInt(address.scope_id))) };
        putProp(entry, global, "scopeid", val);
    }
}

pub fn networkInterfaces(cx: JsScopePtr): JSValue!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    let errno: c_int = 0;
    const interfaces = InterfacesHandle.query(&errno);
    if (!interfaces.isPresent()) {
        const uv_errno = unsafe { Bun__errno__toUv(errno) };
        unsafe { Bun__Os__throwInterfaceAddressesError(global, uv_errno); }
        return error.PendingException;
    }
    const interfaces_by_name = unsafe { Bun__JSValue__createEmptyObject(global, 8) };
    let i: usize = 0;
    while (i < interfaces.len) : (i += 1) {
        const iface = interfaces.get(i);
        // The OS picks the interface name, so it can be an array index like "0".
        let found = false;
        let entries: JSValue = 0;
        if (!unsafe { Bun__JSValue__getOwn(interfaces_by_name, global, iface.name_ptr, iface.name_len, &found, &entries) }) {
            return error.PendingException;
        }
        if (!found) {
            if (!unsafe { Bun__JSValue__createEmptyArray(global, 0, &entries) }) {
                return error.PendingException;
            }
            if (!unsafe { Bun__JSValue__putMayBeIndex(interfaces_by_name, global, iface.name_ptr, iface.name_len, entries) }) {
                return error.PendingException;
            }
        }
        let first_index: u32 = 0;
        if (!unsafe { Bun__JSValue__getLength(entries, global, &first_index) }) {
            return error.PendingException;
        }
        let j: usize = 0;
        while (j < iface.address_count) : (j += 1) {
            const addr = interfaces.getAddress(i, j);
            const entry = unsafe { Bun__JSValue__createEmptyObject(global, 7) };
            putAddressFields(global, entry, addr)?;
            putMac(global, entry, iface.mac)?;
            putProp(entry, global, "internal", unsafe { Bun__JSValue__jsBoolean(iface.is_loopback) });
            const cidr = formatIp(global, addr.is_ipv6, addr.ip_bytes, true, addr.prefix_len)?;
            putProp(entry, global, "cidr", cidr);
            putScopeId(global, entry, addr);
            const idx = first_index + @as(u32, @intCast(j));
            if (!unsafe { Bun__JSValue__putIndex(entries, global, idx, entry) }) {
                return error.PendingException;
            }
        }
    }
    return interfaces_by_name;
}

fn createReportNetworkInterfaces(global: JSGlobalObjectPtr): JSValue!JsError {
    let errno: c_int = 0;
    const interfaces = InterfacesHandle.query(&errno);
    let entries: JSValue = 0;
    if (!unsafe { Bun__JSValue__createEmptyArray(global, 0, &entries) }) {
        return error.PendingException;
    }
    if (!interfaces.isPresent()) {
        return entries;
    }
    let out_index: u32 = 0;
    let i: usize = 0;
    while (i < interfaces.len) : (i += 1) {
        const iface = interfaces.get(i);
        let name_slice: string = "";
        if (p := iface.name_ptr) {
            name_slice = unsafe { p[0..iface.name_len] };
        }
        let j: usize = 0;
        while (j < iface.address_count) : (j += 1) {
            const addr = interfaces.getAddress(i, j);
            const entry = unsafe { Bun__JSValue__createEmptyObject(global, 7) };
            const name_val = createUtf8(global, name_slice)?;
            putProp(entry, global, "name", name_val);
            putProp(entry, global, "internal", unsafe { Bun__JSValue__jsBoolean(iface.is_loopback) });
            putAddressFields(global, entry, addr)?;
            putScopeId(global, entry, addr);
            putMac(global, entry, iface.mac)?;
            if (!unsafe { Bun__JSValue__putIndex(entries, global, out_index, entry) }) {
                return error.PendingException;
            }
            out_index += 1;
        }
    }
    return entries;
}

pub export fn Bun__Os__createReportNetworkInterfaces(global: JSGlobalObjectPtr): JSValue {
    const val = createReportNetworkInterfaces(global) catch {
        return unsafe { Bun__Jsc__toHostFnResult(global, false, 0) };
    };
    return unsafe { Bun__Jsc__toHostFnResult(global, true, val) };
}
