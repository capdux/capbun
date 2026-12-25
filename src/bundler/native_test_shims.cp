// Source: bun-v1.5.0 src/bundler/native_test_shims.rs | Eco: bun-only

/// Standalone test shims for bundler unit tests when JSC / Bake / uWS are not linked.
/// Never compiled into production Bun binaries.

pub const STUB_SYMBOL_NAMES: [38][]const u8 = [
    "bun_resolver.__bun_resolver_parse_dependency",
    "bun_resolver.__bun_resolver_init_package_manager",
    "bun_bundler.__bun_call_macro",
    "bun_bundler.__bun_jsc_wtf_string_hash",
    "bun_bundler.__bun_jsc_host_builtins",
    "bun_bundler.__bun_jsc_generate_internal_module_bytecode_from_source",
    "bun_bundler.__bun_jsc_generate_internal_module_bytecode",
    "bun_bundler.__bun_jsc_generate_cached_bytecode",
    "bun_bundler.__bun_jsc_encoder_string_table_take",
    "bun_bundler.__bun_jsc_encoder_string_table_slot",
    "bun_bundler.__bun_jsc_encoder_string_table_new",
    "bun_bundler.__bun_jsc_bytecode_link_encoder_new",
    "bun_bundler.__bun_jsc_bytecode_link_encoder_finish",
    "bun_bundler.__bun_jsc_bytecode_link_encoder_destroy",
    "bun_bundler.__bun_jsc_bytecode_link_encoder_add_module",
    "bun_bundler.__bun_jsc_bytecode_link_encoder_add_internal_module_from_source",
    "bun_bundler.__bun_jsc_bytecode_link_encoder_add_internal_module",
    "__bun_dispatch__JsEventLoop__Jsc__tick",
    "__bun_dispatch__JsEventLoop__Jsc__js_poster",
    "__bun_dispatch__JsEventLoop__Jsc__auto_tick",
    "__bun_dispatch__DevServerHandle__Bake__track_resolution_failure",
    "__bun_dispatch__DevServerHandle__Bake__register_barrel_with_deferrals",
    "__bun_dispatch__DevServerHandle__Bake__register_barrel_export",
    "__bun_dispatch__DevServerHandle__Bake__put_or_overwrite_asset",
    "__bun_dispatch__DevServerHandle__Bake__log_for_resolution_failures",
    "__bun_dispatch__DevServerHandle__Bake__is_file_cached",
    "__bun_dispatch__DevServerHandle__Bake__handle_parse_task_failure",
    "__bun_dispatch__DevServerHandle__Bake__finalize_bundle",
    "__bun_dispatch__DevServerHandle__Bake__finish_async_bundle",
    "__bun_dispatch__DevServerHandle__Bake__barrel_needed_exports",
    "__bun_dispatch__DevServerHandle__Bake__asset_hash",
    "URL__getFileURLString",
    "JSBundlerPlugin__hasOnBeforeParsePlugins",
    "JSBundlerPlugin__freezeFilters",
    "JSBundlerPlugin__callOnBeforeParsePlugins",
    "JSBundlerPlugin__anyLoadMatches",
    "JSBundlerPlugin__anyResolveMatches",
    "Yarr__RegularExpression__deinit",
];

pub fn panicUnimplementedShim(name: []const u8): noreturn {
    * = name;
    @panic("symbol has no stand-in in native_test_shims.cp");
}

pub fn bunLinuxTraceInit(): c_int { return 0; }

pub fn bunLinuxTraceEmit(_event_name: [*:0]const u8!, _duration_ns: i64): c_int {
    * = _event_name;
    * = _duration_ns;
    return 0;
}

/// JS `**` semantics where `Math.pow(±1, ±Infinity)` is `NaN` (unlike C `pow`).
pub fn bunJscOperationMathPow(base: f64, exponent: f64): f64 {
    if (std.math.isNan(exponent) || (@abs(base) == 1.0 && std.math.isInf(exponent))) {
        return std.math.nan(f64);
    }
    return std.math.pow(f64, base, exponent);
}

@c pub struct DeadBunString {
    tag: u8 = 0,
    len: u32 = 0,
    ptr: u64 = 0,
}

pub const DEAD_STRING = DeadBunString{ tag: 0, len: 0, ptr: 0 };

pub fn urlGetHref(_text: *const DeadBunString!, _exclude_fragment: bool): DeadBunString {
    * = _text; * = _exclude_fragment;
    return DEAD_STRING;
}

pub fn urlGetHrefJoin(
    _base: *const DeadBunString!,
    _relative: *const DeadBunString!,
    _exclude_fragment: bool,
): DeadBunString {
    * = _base; * = _relative; * = _exclude_fragment;
    return DEAD_STRING;
}

pub fn urlPathFromFileUrl(_url: *const DeadBunString!): DeadBunString {
    * = _url;
    return DEAD_STRING;
}

pub const SIZE_OF_LOOP: usize = 64 * 1024;

/// Thread-local zeroed event-loop scratch buffer for standalone test shims.
@tls let tls_loop_buf: [SIZE_OF_LOOP / 16]u128 = std.mem.zeroes([SIZE_OF_LOOP / 16]u128);

pub fn uwsGetLoop(): *! {
    return unsafe { @ptrCast(&tls_loop_buf) };
}

pub fn usWakeupLoop(_event_loop: *!?) {
    * = _event_loop;
}

pub fn usLoopRunBunTick(_event_loop: *!?, _timeout: *const void!?, _now_ns: u64) {
    * = _event_loop; * = _timeout; * = _now_ns;
    std.Thread.sleep(std.time.ns_per_ms);
}
