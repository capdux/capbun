// Source: bun-v1.5.0 src/runtime/test_runner/test_context_parameter.rs | Eco: bun-only

//! Parses a callback's parameter list to find which test context properties it destructures.

pub type JSValue = i64;
pub type BunStringHandle = *!?;
pub type Utf8Handle = *!?;
pub type PropertyListHandle = *!?;
pub type OwnedBytesHandle = *!?;
pub type SharedCellHandle = *!?;
pub type ParsedParamHandle = *!?;

pub const TEXT_LEFT_OUT: string = "fixtures are chosen by the properties that a callback destructures, and this build has no function source to read them from (--no-compile-function-source)";

pub enum Loader: u8 {
    Js = 0,
    Jsx = 1,
}

/// Kind of the parsed parameter binding at the requested argument index.
pub enum ParsedParamKind: u8 {
    Absent = 0,
    Properties = 1,
    RestProperty = 2,
    OtherIdent = 3,
    OtherUnknown = 4,
}

pub enum PropertyKeyKind: u8 {
    Other = 0,
    String = 1,
    Number = 2,
}

@c pub struct RawPropertyInfo {
    is_spread: bool = false,
    is_computed: bool = false,
    key_kind: u8 = 0,
    str_ptr: ([*]const u8!)? = null,
    str_len: usize = 0,
    num_value: f64 = 0.0,
}

@c pub struct ParsedParamInfo {
    kind: u8 = 0,
    ident_ptr: ([*]const u8!)? = null,
    ident_len: usize = 0,
    props_ptr: ([*]const RawPropertyInfo!)? = null,
    props_len: usize = 0,
}

pub @c {
    fn Bun__JSFunction__sourceFromParameters(
        function: JSValue,
        is_arrow_function: *bool!,
    ): BunStringHandle;
    fn Bun__JSFunction__compiledSource(
        function: JSValue,
        is_text_left_out: *bool!,
    ): BunStringHandle;
    fn Bun__String__isDead(str_handle: BunStringHandle): bool;
    fn Bun__String__toUtf8(
        str_handle: BunStringHandle,
        out_ptr: *([*]const u8!)?!,
        out_len: *usize!,
    ): Utf8Handle;
    fn Bun__String__drop(str_handle: BunStringHandle);
    fn Bun__Utf8__drop(utf8_handle: Utf8Handle);

    fn Bun__OwnedBytes__fromSlice(ptr: [*]const u8!, len: usize): OwnedBytesHandle;
    fn Bun__OwnedBytes__ptr(handle: OwnedBytesHandle): ([*]const u8!)?;
    fn Bun__OwnedBytes__len(handle: OwnedBytesHandle): usize;
    fn Bun__OwnedBytes__drop(handle: OwnedBytesHandle);

    fn Bun__PropertyList__create(capacity: usize): PropertyListHandle;
    fn Bun__PropertyList__push(list: PropertyListHandle, ptr: [*]const u8!, len: usize);
    fn Bun__PropertyList__len(list: PropertyListHandle): usize;
    fn Bun__PropertyList__drop(list: PropertyListHandle);

    fn Bun__TestContextParam__parseWrapped(
        before_ptr: [*]const u8!,
        before_len: usize,
        body_ptr: [*]const u8!,
        body_len: usize,
        after_ptr: [*]const u8!,
        after_len: usize,
        loader: u8,
        is_arrow_function: bool,
        index: usize,
        out_info: *ParsedParamInfo!,
    ): ParsedParamHandle;
    fn Bun__TestContextParam__parsedDrop(handle: ParsedParamHandle);

    fn Bun__SharedContextParam__retain(handle: SharedCellHandle): SharedCellHandle;
    fn Bun__SharedContextParam__release(handle: SharedCellHandle);
}

struct BunStringGuard {
    raw: BunStringHandle = null,

    fn isDead(): bool {
        if (_.raw == null) {
            return true;
        }
        return unsafe { Bun__String__isDead(_.raw) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__String__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct Utf8Guard {
    raw: Utf8Handle = null,
    ptr: ([*]const u8!)? = null,
    len: usize = 0,

    fn asSlice(): string {
        if (_.ptr == null || _.len == 0) {
            return "";
        }
        return unsafe { _.ptr.?[0.._.len] };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__Utf8__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

struct ParsedParamGuard {
    raw: ParsedParamHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__TestContextParam__parsedDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

/// RAII owning byte slice for a destructured identifier name.
pub struct OwnedBytes {
    raw: OwnedBytesHandle = null,

    static fn fromSlice(data: string): OwnedBytes {
        if (data.len == 0) {
            return OwnedBytes{ raw: null };
        }
        const h = unsafe { Bun__OwnedBytes__fromSlice(data.ptr, data.len) };
        return OwnedBytes{ raw: h };
    }

    fn asSlice(): string {
        if (_.raw == null) {
            return "";
        }
        const ptr = unsafe { Bun__OwnedBytes__ptr(_.raw) };
        const n = unsafe { Bun__OwnedBytes__len(_.raw) };
        if (ptr == null || n == 0) {
            return "";
        }
        return unsafe { ptr.?[0..n] };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__OwnedBytes__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

/// RAII owning list of destructured property names.
pub struct PropertyList {
    raw: PropertyListHandle = null,

    static fn withCapacity(cap: usize): PropertyList {
        const h = unsafe { Bun__PropertyList__create(cap) };
        return PropertyList{ raw: h };
    }

    fn push(*_, name: string) {
        if (_.raw == null) {
            return;
        }
        unsafe {
            Bun__PropertyList__push(_.raw, name.ptr, name.len);
        }
    }

    fn len(): usize {
        if (_.raw == null) {
            return 0;
        }
        return unsafe { Bun__PropertyList__len(_.raw) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__PropertyList__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

/// Parsed at most once. The rows of an `.each()` / `.for()` table share one.
pub struct SharedContextParameter {
    raw: SharedCellHandle = null,

    fn cloneRef(): SharedContextParameter {
        if (_.raw == null) {
            return SharedContextParameter{ raw: null };
        }
        const retained = unsafe { Bun__SharedContextParam__retain(_.raw) };
        return SharedContextParameter{ raw: retained };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__SharedContextParam__release(_.raw);
            }
            _.raw = null;
        }
    }
}

pub enum ContextParameterTag: u8 {
    Absent = 0,
    Properties = 1,
    RestProperty = 2,
    Other = 3,
    TextLeftOut = 4,
}

/// Result of parsing a test callback's parameter destructuring.
pub struct ContextParameter {
    tag: ContextParameterTag = .Absent,
    props: PropertyList = PropertyList{},
    other_name: OwnedBytes = OwnedBytes{},
    has_other_name: bool = false,

    static fn absent(): ContextParameter {
        return ContextParameter{ tag: .Absent };
    }

    static fn restProperty(): ContextParameter {
        return ContextParameter{ tag: .RestProperty };
    }

    static fn textLeftOut(): ContextParameter {
        return ContextParameter{ tag: .TextLeftOut };
    }

    static fn otherNone(): ContextParameter {
        return ContextParameter{ tag: .Other, has_other_name: false };
    }

    static fn otherIdent(name: string): ContextParameter {
        return ContextParameter{
            tag: .Other,
            other_name: OwnedBytes.fromSlice(name),
            has_other_name: true,
        };
    }

    static fn withProperties(move list: PropertyList): ContextParameter {
        return ContextParameter{
            tag: .Properties,
            props: move list,
        };
    }

    static fn of(function: JSValue, index: usize): ContextParameter {
        let is_arrow_function = false;
        const from_parameters = BunStringGuard{
            raw: unsafe { Bun__JSFunction__sourceFromParameters(function, &is_arrow_function) },
        };
        if (from_parameters.isDead()) {
            return ContextParameter.ofCompiled(function, index);
        }

        let utf8_ptr: ([*]const u8!)? = null;
        let utf8_len: usize = 0;
        const utf8 = Utf8Guard{
            raw: unsafe { Bun__String__toUtf8(from_parameters.raw, &utf8_ptr, &utf8_len) },
            ptr: utf8_ptr,
            len: utf8_len,
        };
        const body = utf8.asSlice();

        // An async generator or async arrow accepts any body, except that `super.x` and `this.#x` need a class.
        // The class wrapper is tried second because class code is strict mode.
        if (is_arrow_function) {
            if (parsed := ContextParameter.parseWrapped("(async ", body, ")", .Js, true, index)) {
                return move parsed;
            }
            if (parsed := ContextParameter.parseWrapped("(class{m(){(async ", body, ")}})", .Js, true, index)) {
                return move parsed;
            }
        } else {
            if (parsed := ContextParameter.parseWrapped("(async function*", body, ")", .Js, false, index)) {
                return move parsed;
            }
            if (parsed := ContextParameter.parseWrapped("(class{async*m", body, "})", .Js, false, index)) {
                return move parsed;
            }
        }
        return ContextParameter.otherNone();
    }

    /// The whole function as written, without its types, if `bun test --aot` compiled it.
    static fn ofCompiled(function: JSValue, index: usize): ContextParameter {
        let is_text_left_out = false;
        const whole = BunStringGuard{
            raw: unsafe { Bun__JSFunction__compiledSource(function, &is_text_left_out) },
        };
        if (whole.isDead()) {
            if (is_text_left_out) {
                return ContextParameter.textLeftOut();
            }
            return ContextParameter.absent();
        }

        let utf8_ptr: ([*]const u8!)? = null;
        let utf8_len: usize = 0;
        const utf8 = Utf8Guard{
            raw: unsafe { Bun__String__toUtf8(whole.raw, &utf8_ptr, &utf8_len) },
            ptr: utf8_ptr,
            len: utf8_len,
        };
        const body = utf8.asSlice();

        // A method parses in an object or a class and nowhere else. `this.#x` needs a class.
        if (parsed := ContextParameter.parseWrapped("(", body, ")", .Jsx, false, index)) {
            return move parsed;
        }
        if (parsed := ContextParameter.parseWrapped("({", body, "})", .Jsx, false, index)) {
            return move parsed;
        }
        if (parsed := ContextParameter.parseWrapped("(class{", body, "})", .Jsx, false, index)) {
            return move parsed;
        }
        if (parsed := ContextParameter.parseWrapped("(class{m(){(", body, ")}})", .Jsx, true, index)) {
            return move parsed;
        }
        return ContextParameter.otherNone();
    }

    static fn parseWrapped(
        before: string,
        body: string,
        after: string,
        loader: Loader,
        is_arrow_function: bool,
        index: usize,
    ): ContextParameter? {
        let info = ParsedParamInfo{};
        const handle = unsafe {
            Bun__TestContextParam__parseWrapped(
                before.ptr,
                before.len,
                body.ptr,
                body.len,
                after.ptr,
                after.len,
                @intFromEnum(loader),
                is_arrow_function,
                index,
                &info,
            )
        };
        if (handle == null) {
            return null;
        }
        const guard = ParsedParamGuard{ raw: handle };
        * = guard.raw;

        if (info.kind == @intFromEnum(ParsedParamKind.Absent)) {
            return ContextParameter.absent();
        }
        if (info.kind == @intFromEnum(ParsedParamKind.RestProperty)) {
            return ContextParameter.restProperty();
        }
        if (info.kind == @intFromEnum(ParsedParamKind.OtherIdent)) {
            if (info.ident_ptr != null && info.ident_len > 0) {
                const ident = unsafe { info.ident_ptr.?[0..info.ident_len] };
                return ContextParameter.otherIdent(ident);
            }
            return ContextParameter.otherNone();
        }
        if (info.kind == @intFromEnum(ParsedParamKind.Properties)) {
            return ContextParameter.collectProperties(info.props_ptr, info.props_len);
        }
        return ContextParameter.otherNone();
    }

    static fn collectProperties(
        props_ptr: ([*]const RawPropertyInfo!)?,
        props_len: usize,
    ): ContextParameter {
        if (props_ptr == null || props_len == 0) {
            let empty_names = PropertyList.withCapacity(0);
            return ContextParameter.withProperties(move empty_names);
        }
        let names = PropertyList.withCapacity(props_len);
        const raw_props = props_ptr.?;
        let num_buf: [16]u8 = undefined;

        let i: usize = 0;
        while (i < props_len) : (i += 1) {
            const prop = unsafe { raw_props[i] };
            if (prop.is_spread) {
                return ContextParameter.restProperty();
            }
            if (prop.is_computed) {
                continue;
            }
            if (prop.key_kind == @intFromEnum(PropertyKeyKind.String)) {
                if (prop.str_ptr != null) {
                    const name = unsafe { prop.str_ptr.?[0..prop.str_len] };
                    names.push(name);
                }
            } else if (prop.key_kind == @intFromEnum(PropertyKeyKind.Number)) {
                // `({ 0: first }) => {}`
                const v = prop.num_value;
                if (v >= 0.0 && v <= 4294967295.0 && @trunc(v) == v) {
                    const idx_u32 = @as(u32, @intFromFloat(v));
                    const formatted = formatU32Decimal(idx_u32, *num_buf);
                    names.push(formatted);
                }
            }
        }
        return ContextParameter.withProperties(move names);
    }

    ~init() {
        _.props.~init();
        _.other_name.~init();
    }
}

fn formatU32Decimal(value: u32, buf: *[16]u8): string {
    if (value == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    let tmp: [16]u8 = undefined;
    let n: usize = 0;
    let v = value;
    while (v > 0) {
        const digit = @as(u8, @intCast(v % 10));
        tmp[n] = '0' + digit;
        n += 1;
        v = v / 10;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        buf[i] = tmp[n - 1 - i];
    }
    return buf[0..n];
}
