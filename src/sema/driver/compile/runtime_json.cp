// Source: bun-v1.5.0 src/sema/driver/compile/runtime_json.rs | Eco: standalone
//! Converts parsed runtime `package.json` / `tsconfig.json` AST values into owned `sema::json::Json`.

pub type JsonNodeId = u32;
pub type JsonObjectId = u32;

pub const MAX_RECURSION_DEPTH: usize = 512;

/// Owned heap byte buffer with RAII cleanup.
pub struct OwnedBytes {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn fromSlice(src: []const u8): OwnedBytes {
        if (src.len == 0) {
            return OwnedBytes{};
        }
        let out_ptr: [*]u8! = undefined;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            @memcpy(mem, src);
            out_ptr = mem.ptr;
        }
        return OwnedBytes{
            ptr: out_ptr,
            len_val: src.len,
            cap_val: src.len,
        };
    }

    fn slice(): []const u8 {
        if (_.cap_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Owned growable array of `Json` values with recursive RAII cleanup.
pub struct JsonArray {
    ptr: [*]Json! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn initCapacity(cap: usize): JsonArray {
        if (cap == 0) return JsonArray{};
        let out_ptr: [*]Json! = undefined;
        unsafe {
            const mem = std.heap.c_allocator.alloc(Json, cap) catch @panic("OOM");
            out_ptr = mem.ptr;
        }
        return JsonArray{
            ptr: out_ptr,
            len_val: 0,
            cap_val: cap,
        };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn push(*_, move item: Json) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const mem = std.heap.c_allocator.alloc(Json, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            _.ptr[_.len_val] = move item;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe {
                    _.ptr[i].~init();
                }
            }
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

pub struct JsonEntry {
    key: OwnedBytes,
    value: Json,

    ~init() {
        _.key.~init();
        _.value.~init();
    }
}

/// Owned growable object entry list with recursive RAII cleanup.
pub struct JsonObject {
    ptr: [*]JsonEntry! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn initCapacity(cap: usize): JsonObject {
        if (cap == 0) return JsonObject{};
        let out_ptr: [*]JsonEntry! = undefined;
        unsafe {
            const mem = std.heap.c_allocator.alloc(JsonEntry, cap) catch @panic("OOM");
            out_ptr = mem.ptr;
        }
        return JsonObject{
            ptr: out_ptr,
            len_val: 0,
            cap_val: cap,
        };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn push(*_, move entry: JsonEntry) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const mem = std.heap.c_allocator.alloc(JsonEntry, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            _.ptr[_.len_val] = move entry;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe {
                    _.ptr[i].~init();
                }
            }
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Owned JSON value matching `bun_sema::json::Json`.
pub union(enum) Json {
    Null,
    Bool: bool,
    Number: f64,
    String: OwnedBytes,
    Array: JsonArray,
    Object: JsonObject,

    static fn emptyObject(): Json {
        return Json{ Object: JsonObject.initCapacity(0) };
    }

    ~init() {
        switch (_.*) {
            .Null, .Bool, .Number => {},
            .String => {
                _.String.~init();
            },
            .Array => {
                _.Array.~init();
            },
            .Object => {
                _.Object.~init();
            },
        }
    }
}

pub enum JsonAstKind: u8 {
    Null,
    Boolean,
    Number,
    String,
    Array,
    Object,
}

pub struct JsonAstNode {
    kind: JsonAstKind = .Null,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    text: []const u8 = "",
    array_items: []const JsonNodeId = [],
    object_id: JsonObjectId = 0,
}

pub struct JsonAstProperty {
    key: []const u8 = "",
    value_id: JsonNodeId = 0,
}

pub struct ParsedJsonView {
    is_object_root: bool = false,
    root_object_id: JsonObjectId = 0,
    nodes: []const JsonAstNode = [],
    object_props: []const []const JsonAstProperty = [],
}

pub const StackCheckFn = *const fn (*!?) bool;
pub const EnterAstScopeFn = *const fn (*!?) *!?;
pub const ExitAstScopeFn = *const fn (*!?, *!?);
pub const ParseJsonFn = *const fn (*!?, []const u8, []const u8) ParsedJsonView?;

struct AstScopeGuard {
    arena_ctx: *!?,
    scope_handle: *!?,
    exit_fn: ExitAstScopeFn?,

    ~init() {
        if (f := _.exit_fn) {
            f(_.arena_ctx, _.scope_handle);
        }
    }
}

/// Standalone parser/arena runtime view for `parseRuntimePackageJson` / `parseRuntimeTsconfig`.
pub struct RuntimeJsonHost {
    arena_ctx: *!? = null,
    stack_check_fn: StackCheckFn? = null,
    enter_scope_fn: EnterAstScopeFn? = null,
    exit_scope_fn: ExitAstScopeFn? = null,
    parse_package_json_fn: ParseJsonFn? = null,
    parse_jsonc_fn: ParseJsonFn? = null,

    fn isSafeToRecurse(depth: usize): bool {
        if (depth >= MAX_RECURSION_DEPTH) return false;
        if (f := _.stack_check_fn) {
            return f(_.arena_ctx);
        }
        return true;
    }

    fn parsePackageJson(name: []const u8, text: []const u8): ParsedJsonView? {
        if (f := _.parse_package_json_fn) {
            return f(_.arena_ctx, name, text);
        }
        return null;
    }

    fn parseJsonc(name: []const u8, text: []const u8): ParsedJsonView? {
        if (f := _.parse_jsonc_fn) {
            return f(_.arena_ctx, name, text);
        }
        return null;
    }
}

pub fn runtimeJsonValue(host: RuntimeJsonHost, parsed: ParsedJsonView, node_id: JsonNodeId, depth: usize): Json? {
    if (!host.isSafeToRecurse(depth)) {
        return null;
    }
    const node = parsed.nodes[node_id];
    switch (node.kind) {
        .Null => return Json.Null,
        .Boolean => return Json{ Bool: node.bool_val },
        .Number => return Json{ Number: node.num_val },
        .String => return Json{ String: OwnedBytes.fromSlice(node.text) },
        .Array => {
            let elements = JsonArray.initCapacity(node.array_items.len);
            for (item_id of node.array_items) {
                if (item := runtimeJsonValue(host, parsed, item_id, depth + 1)) {
                    elements.push(move item);
                } else {
                    return null;
                }
            }
            return Json{ Array: move elements };
        },
        .Object => return runtimeJsonObject(host, parsed, node.object_id, depth + 1),
    }
}

pub fn runtimeJsonObject(host: RuntimeJsonHost, parsed: ParsedJsonView, object_id: JsonObjectId, depth: usize): Json? {
    const props = parsed.object_props[object_id];
    let entries = JsonObject.initCapacity(props.len);
    for (prop of props) {
        if (val := runtimeJsonValue(host, parsed, prop.value_id, depth)) {
            entries.push(JsonEntry{
                key: OwnedBytes.fromSlice(prop.key),
                value: move val,
            });
        } else {
            return null;
        }
    }
    return Json{ Object: move entries };
}

pub fn parseRuntimeJson(
    host: RuntimeJsonHost,
    name: []const u8,
    text: []const u8,
    use_jsonc: bool,
    move in_place_of_another_value: Json?,
): Json? {
    let scope_handle: *!? = null;
    if (enter := host.enter_scope_fn) {
        scope_handle = enter(host.arena_ctx);
    }
    const ast_scope = AstScopeGuard{
        arena_ctx: host.arena_ctx,
        scope_handle: scope_handle,
        exit_fn: host.exit_scope_fn,
    };
    * = ast_scope;

    const parsed_opt = if (use_jsonc) host.parseJsonc(name, text) else host.parsePackageJson(name, text);
    if (parsed := parsed_opt) {
        if (parsed.is_object_root) {
            return runtimeJsonObject(host, parsed, parsed.root_object_id, 0);
        }
        return move in_place_of_another_value;
    }
    return null;
}

pub fn parseRuntimePackageJson(host: RuntimeJsonHost, text: []const u8): Json? {
    return parseRuntimeJson(host, "package.json", text, false, null);
}

pub fn parseRuntimeTsconfig(host: RuntimeJsonHost, text: []const u8): Json? {
    return parseRuntimeJson(host, "tsconfig.json", text, true, Json.emptyObject());
}
