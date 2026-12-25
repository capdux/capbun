// Source: bun-v1.5.0 src/aot/lower/parts.rs | Eco: decouple

import diag_sink from "../diagnostics/sink.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import class_mod from "./class.cp";
import fragment_mod from "./fragment.cp";
import function_mod from "./function.cp";
import positions_mod from "./positions.cp";
import tables_mod from "./tables.cp";

pub const DiagnosticBuffer = diag_sink.DiagnosticBuffer;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const FunctionKind = ir_gen.FunctionKind;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const Fragment = fragment_mod.Fragment;
pub const ModuleFragment = fragment_mod.ModuleFragment;
pub const TaskState = tables_mod.TaskState;

pub const ClassId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const ScopeId = u32;

const LEAST_TEXT: usize = 4 << 20;
const TEXT_OF_A_PART: usize = 1 << 20;
const MOST_PARTS: usize = 8;
const TEXT_OF_A_LAYOUT: u32 = 1 << 10;
const VARIABLES_ASKED_ABOUT_AT_A_TIME: usize = 1 << 10;
const ROOTS_ASKED_ABOUT_AT_A_TIME: usize = 16;

const TRUNK: u16 = std.math.maxInt(u16);
const UNPLACED: u16 = std.math.maxInt(u16) - 1;
const NONE_U32: u32 = std.math.maxInt(u32);

pub struct RootAssignment {
    function: FnId,
    part: u16,
}

pub struct PartsOfFile {
    count: usize,
    of_functions: std.array_list.Managed(u16),
    of_classes: std.array_list.Managed(u16),
    roots: std.array_list.Managed(RootAssignment),
    scopes_of_trunk: std.array_list.Managed(ScopeId),

    static fn init_sized(
        allocator: std.mem.Allocator,
        count: usize,
        fn_count: usize,
        class_count: usize,
    ): PartsOfFile {
        let of_functions = std.array_list.Managed(u16).init(allocator);
        of_functions.appendNTimes(UNPLACED, fn_count) catch unreachable;
        let of_classes = std.array_list.Managed(u16).init(allocator);
        of_classes.appendNTimes(UNPLACED, class_count) catch unreachable;
        return PartsOfFile{
            count: count,
            of_functions: move of_functions,
            of_classes: move of_classes,
            roots: std.array_list.Managed(RootAssignment).init(allocator),
            scopes_of_trunk: std.array_list.Managed(ScopeId).init(allocator),
        };
    }

    ~init() {
        _.scopes_of_trunk.deinit();
        _.roots.deinit();
        _.of_classes.deinit();
        _.of_functions.deinit();
    }
}

pub enum Declaration {
    Named,
    NamedByComputedKey,
    ModuleBody,
}

pub struct Request {
    key: FunctionKey,
    name: std.array_list.Managed(u8)?,
    declaration: Declaration,

    ~init() {
        if (buf := _.name) {
            let owned = move buf;
            owned.deinit();
        }
    }
}

pub struct PartState {
    allocator: std.mem.Allocator,
    parts: *const PartsOfFile!,
    own_part: u16,
    requests: std.array_list.Managed(Request),
    requested: std.AutoHashMap(FunctionKey, void),
    with_positions: std.AutoHashMap(FnId, void),
    evaluated_classes: std.AutoHashMap(ClassId, void),

    static fn init(
        allocator: std.mem.Allocator,
        parts: *const PartsOfFile!,
        own_part: u16,
    ): PartState {
        return PartState{
            allocator: allocator,
            parts: parts,
            own_part: own_part,
            requests: std.array_list.Managed(Request).init(allocator),
            requested: std.AutoHashMap(FunctionKey, void).init(allocator),
            with_positions: std.AutoHashMap(FnId, void).init(allocator),
            evaluated_classes: std.AutoHashMap(ClassId, void).init(allocator),
        };
    }

    ~init() {
        for (*req of _.requests.items) {
            req.~init();
        }
        _.requests.deinit();
        _.requested.deinit();
        _.with_positions.deinit();
        _.evaluated_classes.deinit();
    }
}

pub struct BeginningOfPart {
    requests: std.array_list.Managed(Request),
    evaluated_classes: std.AutoHashMap(ClassId, void),

    static fn init(allocator: std.mem.Allocator): BeginningOfPart {
        return BeginningOfPart{
            requests: std.array_list.Managed(Request).init(allocator),
            evaluated_classes: std.AutoHashMap(ClassId, void).init(allocator),
        };
    }

    ~init() {
        for (*req of _.requests.items) {
            req.~init();
        }
        _.requests.deinit();
        _.evaluated_classes.deinit();
    }
}

pub struct SharedOfFile {
    simplified_expressions: []const ExprId,
    invalid_regexp_literals_left_out: []const ExprId,
}

pub struct LoweredPart {
    known_helpers_functions: u64,
    known_helpers_calls: u64,
    written_function_names: std.array_list.Managed(u8),
    requests: std.array_list.Managed(Request),

    ~init() {
        for (*req of _.requests.items) {
            req.~init();
        }
        _.requests.deinit();
        _.written_function_names.deinit();
    }
}

pub enum NotInParts {
    Discarded,
    Shared,
}

union(enum) RootKind {
    Function: FnId,
    Class: ClassId,
}

struct PlannedRoot {
    text_start: u32,
    length: u32,
    kind: RootKind,
}

fn can_be_root(kind: auto): bool {
    return switch (kind) {
        .Decl, .Expr, .Arrow, .Method, .Getter, .Setter => true,
        else => false,
    };
}

pub union(enum) CodeUnitKind {
    File,
    Function: FnId,
    FieldInitializer: u32,
}

fn unit_around(bound: auto, scope: ScopeId): CodeUnitKind? {
    if (scope == NONE_U32) {
        return null;
    }
    const parent = bound.scopes[scope].parent;
    if (parent == NONE_U32) {
        return null;
    }
    return bound.code_unit(parent);
}

fn can_be_constructed_in_part(hir: auto, class_id: ClassId): bool {
    const node = hir.classAt(class_id);
    if (node.is_ambient() || class_mod.has_decorators(hir, node.modifiers)) {
        return false;
    }
    for (member_id of class_mod.runtime_members(hir, class_id)) {
        const mem = hir.memberAt(member_id);
        if (class_mod.has_decorators(hir, mem.modifiers)) {
            return false;
        }
        const is_field = hir.runtime_member_kind(member_id) == .Property;
        if (is_field && hir.is_computed_member_key(member_id)) {
            return false;
        }
    }
    return true;
}

fn constructor_of(hir: auto, class_id: ClassId): FnId? {
    for (member_id of class_mod.runtime_members(hir, class_id)) {
        if (hir.runtime_member_kind(member_id) == .Constructor) {
            return hir.memberAt(member_id).func;
        }
    }
    return null;
}

fn function_length(hir: auto, bound: auto, func_id: FnId): u32 {
    const func = hir.fnAt(func_id);
    if (!func.has_body()) {
        return 0;
    }
    if (end := function_mod.end_of_function(hir, bound, func_id)) {
        if (end >= func.text_start) {
            return end - func.text_start;
        }
    }
    return 0;
}

fn sort_fns_by_scope(bound: auto, items: []FnId) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const key_scope = bound.fns[key].scope;
        let j: usize = i;
        while (j > 0 && bound.fns[items[j - 1]].scope > key_scope) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn root_less_than(a: PlannedRoot, b: PlannedRoot): bool {
    if (a.text_start != b.text_start) {
        return a.text_start < b.text_start;
    }
    if (a.length != b.length) {
        return a.length < b.length;
    }
    const a_tag: u8 = switch (a.kind) {
        .Function => 0,
        .Class => 1,
    };
    const b_tag: u8 = switch (b.kind) {
        .Function => 0,
        .Class => 1,
    };
    if (a_tag != b_tag) {
        return a_tag < b_tag;
    }
    const a_id: u32 = switch (a.kind) {
        .Function f => f,
        .Class c => c,
    };
    const b_id: u32 = switch (b.kind) {
        .Function f => f,
        .Class c => c,
    };
    return a_id < b_id;
}

fn sort_planned_roots(items: []PlannedRoot) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && root_less_than(key, items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn find_opened_functions(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    divides_small_files: bool,
): std.AutoHashMap(FnId, void) {
    const least: u32 = if (divides_small_files) 64 else u32(TEXT_OF_A_PART / 4);
    let lengths_inside = std.AutoHashMap(FnId, u32).init(allocator);
    defer lengths_inside.deinit();
    let long = std.array_list.Managed(FnId).init(allocator);
    defer long.deinit();

    let fn_idx: usize = 0;
    while (fn_idx < hir.fns.len) : (fn_idx += 1) {
        const func_id: FnId = u32(fn_idx);
        const length = function_length(hir, bound, func_id);
        if (length >= least && can_be_root(hir.runtime_function_kind(func_id))) {
            long.append(func_id) catch unreachable;
        }
        if (length != 0) {
            if (unit := unit_around(bound, bound.fns[fn_idx].scope)) {
                switch (unit) {
                    .Function around => {
                        if (function_length(hir, bound, around) >= least) {
                            const prev = lengths_inside.get(around) ?? 0;
                            lengths_inside.put(around, prev + length) catch unreachable;
                        }
                    },
                    else => {},
                }
            }
        }
    }

    sort_fns_by_scope(bound, long.items);
    let opened = std.AutoHashMap(FnId, void).init(allocator);
    for (func_id of long.items) {
        let is_outermost = false;
        if (unit := unit_around(bound, bound.fns[func_id].scope)) {
            switch (unit) {
                .File => {
                    is_outermost = true;
                },
                .Function around => {
                    is_outermost = opened.contains(around);
                },
                else => {},
            }
        }
        const is_tried = !divides_small_files || ((hir.fnAt(func_id).text_start % 2) == 0);
        const inside = lengths_inside.get(func_id) ?? 0;
        const own_len = function_length(hir, bound, func_id);
        if (is_outermost && is_tried && inside >= own_len / 2) {
            opened.put(func_id, {}) catch unreachable;
        }
    }
    return opened;
}

fn is_unit_divided(opened: std.AutoHashMap(FnId, void), unit_opt: auto): bool {
    if (unit := unit_opt) {
        return switch (unit) {
            .File => true,
            .Function around => opened.contains(around),
            else => false,
        };
    }
    return false;
}

pub fn plan_parts_of_file(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    divides_small_files: bool,
): PartsOfFile? {
    let opened = find_opened_functions(allocator, hir, bound, divides_small_files);
    defer opened.deinit();

    let roots = std.array_list.Managed(PlannedRoot).init(allocator);
    defer roots.deinit();

    let fn_idx: usize = 0;
    while (fn_idx < hir.fns.len) : (fn_idx += 1) {
        const func_id: FnId = u32(fn_idx);
        if (can_be_root(hir.runtime_function_kind(func_id))
            && is_unit_divided(opened, unit_around(bound, bound.fns[fn_idx].scope))
            && !opened.contains(func_id))
        {
            const length = function_length(hir, bound, func_id);
            if (length != 0) {
                roots.append(PlannedRoot{
                    text_start: hir.fnAt(func_id).text_start,
                    length: length,
                    kind: RootKind{ Function: func_id },
                }) catch unreachable;
            }
        }
    }

    let cls_idx: usize = 0;
    while (cls_idx < hir.classes.len) : (cls_idx += 1) {
        const class_id: ClassId = u32(cls_idx);
        const scope = bound.class_scope[cls_idx];
        if (scope != NONE_U32
            && is_unit_divided(opened, bound.code_unit(scope))
            && can_be_constructed_in_part(hir, class_id))
        {
            let of_ctor: u32 = 0;
            if (ctor := constructor_of(hir, class_id)) {
                of_ctor = function_length(hir, bound, ctor);
            }
            const length = of_ctor + TEXT_OF_A_LAYOUT;
            roots.append(PlannedRoot{
                text_start: hir.classAt(class_id).text_start,
                length: length,
                kind: RootKind{ Class: class_id },
            }) catch unreachable;
        }
    }

    let total: u64 = 0;
    for (root of roots.items) {
        total += u64(root.length);
    }
    let count: usize = 0;
    if (divides_small_files) {
        count = @min(roots.items.len, 3);
    } else {
        count = @min(usize(total) / TEXT_OF_A_PART, MOST_PARTS);
    }
    if (count < 2) {
        return null;
    }

    sort_planned_roots(roots.items);
    let parts = PartsOfFile.init_sized(allocator, count, hir.fns.len, hir.classes.len);

    let opened_it = opened.keyIterator();
    while (fn_ptr := opened_it.next()) {
        parts.of_functions.items[fn_ptr.*] = TRUNK;
    }

    let text_before: u64 = 0;
    const denom: u64 = @max(total, 1);
    for (root of roots.items) {
        const part: u16 = u16((text_before * u64(count)) / denom);
        text_before += u64(root.length);
        switch (root.kind) {
            .Function func_id => {
                parts.of_functions.items[func_id] = part;
                parts.roots.append(RootAssignment{
                    function: func_id,
                    part: part,
                }) catch unreachable;
            },
            .Class class_id => {
                parts.of_classes.items[class_id] = part;
                for (member_id of class_mod.runtime_members(hir, class_id)) {
                    const kind = hir.runtime_member_kind(member_id);
                    if (kind == .Constructor || kind == .StaticBlock) {
                        const fn_id = hir.memberAt(member_id).func;
                        if (fn_id != NONE_U32) {
                            parts.of_functions.items[fn_id] = part;
                        }
                    }
                }
            },
        }
    }

    let of_scopes = std.array_list.Managed(u16).init(allocator);
    defer of_scopes.deinit();
    of_scopes.appendNTimes(TRUNK, bound.scopes.len) catch unreachable;

    let sc_idx: usize = 0;
    while (sc_idx < bound.scopes.len) : (sc_idx += 1) {
        const scope = bound.scopes[sc_idx];
        const around = if (scope.parent != NONE_U32) of_scopes.items[scope.parent] else TRUNK;
        let assigned = around;
        switch (scope.kind) {
            .Fn func_id => {
                if (parts.of_functions.items[func_id] == UNPLACED) {
                    parts.of_functions.items[func_id] = around;
                }
                assigned = parts.of_functions.items[func_id];
            },
            .Class class_id => {
                if (parts.of_classes.items[class_id] == UNPLACED) {
                    parts.of_classes.items[class_id] = around;
                }
                assigned = around;
            },
            .FieldInitializer member_id => {
                if (class_id := bound.member_class(member_id)) {
                    assigned = parts.of_classes.items[class_id];
                } else {
                    assigned = around;
                }
            },
            else => {
                assigned = around;
            },
        }
        of_scopes.items[sc_idx] = assigned;
        if (assigned == TRUNK) {
            parts.scopes_of_trunk.append(u32(sc_idx)) catch unreachable;
        }
    }

    for (*p of parts.of_functions.items) {
        if (p.* == UNPLACED) {
            p.* = TRUNK;
        }
    }
    for (*p of parts.of_classes.items) {
        if (p.* == UNPLACED) {
            p.* = TRUNK;
        }
    }
    return parts;
}

pub fn plan_parts(
    allocator: std.mem.Allocator,
    inputs: auto,
    queries: auto,
    file: FileId,
): PartsOfFile? {
    const hir = queries.hir();
    const bound = queries.bound();
    const options = inputs.options;
    const modules = inputs.modules;
    const is_large = hir.text.len >= LEAST_TEXT || options.divides_small_files;
    const file_inputs_opt = inputs.files[file];
    if (file_inputs_opt == null) {
        return null;
    }
    const kind_of_source = file_inputs_opt.?.source;
    const can_be_divided = is_large
        && hir.is_js()
        && queries.role(file) == .Inferred
        && kind_of_source == .Program
        && !bound.has_loop_types_that_depend_on_order
        && !options.counts_executions
        && !modules.has_instances(file)
        && modules.load_failure(file) == null
        && !modules.is_placeholder(file)
        && (modules.kind(file) == .SourceText || modules.kind(file) == .CommonJs);
    if (!can_be_divided) {
        return null;
    }
    return plan_parts_of_file(allocator, hir, bound, options.divides_small_files);
}

fn is_coprime(a_in: usize, b_in: usize): bool {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        const rem = a % b;
        a = b;
        b = rem;
    }
    return a == 1;
}

pub fn find_stride(count: usize): usize {
    if (count <= 1) {
        return 1;
    }
    let stride = (count * 5) / 13 + 1;
    while (stride < count + 64) : (stride += 1) {
        if (is_coprime(stride, count)) {
            return stride;
        }
    }
    return 1;
}

pub fn infer_types_for_all_parts(
    inputs: auto,
    queries: auto,
    parts: PartsOfFile,
): bool {
    const file = queries.file();
    const count = parts.roots.items.len;
    queries.note_functions_inferred();
    const stride = find_stride(count);
    let place: usize = 0;
    let asked: usize = 0;
    let functions_of_others: usize = 0;

    while (asked < count) {
        let functions: usize = 0;
        let of_others: usize = 0;
        const batch = @min(ROOTS_ASKED_ABOUT_AT_A_TIME, count - asked);
        let step: usize = 0;
        while (step < batch) : (step += 1) {
            const root = parts.roots.items[place];
            place = (place + stride) % count;
            asked += 1;
            queries.function_signature_of(file, root.function);
            for (inferred of queries.take_functions_inferred()) {
                functions += 1;
                if (parts.of_functions.items[inferred] != root.part) {
                    of_others += 1;
                }
            }
        }
        functions_of_others += of_others;
        const is_local = of_others * 4 <= functions;
        const too_much = functions_of_others * 4 > count && !inputs.options.divides_small_files;
        if (is_local || too_much || queries.is_discarded()) {
            break;
        }
    }
    queries.forget_functions_inferred();
    return !(functions_of_others * 4 > count && !inputs.options.divides_small_files);
}

pub fn find_variables_assigned_by_calls(
    allocator: std.mem.Allocator,
    queries: auto,
    parts: PartsOfFile,
    scopes: auto,
): std.array_list.Managed(PatId) {
    const hir = queries.hir();
    const bound = queries.bound();
    let given = std.array_list.Managed(PatId).init(allocator);
    for (scope of parts.scopes_of_trunk.items) {
        for (binding of scopes.bindings(scope)) {
            switch (binding) {
                .Symbol sym => {
                    const decls = bound.symbol(sym).decls;
                    if (decls.len == 1) {
                        switch (decls[0]) {
                            .Var pattern => {
                                if (bound.is_stable_binding(sym)
                                    && positions_mod.comes_from_elsewhere(hir, bound, pattern))
                                {
                                    given.append(pattern) catch unreachable;
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
    }
    return given;
}

pub fn begin_trunk(file_ctx: auto, allocator: std.mem.Allocator, parts: *const PartsOfFile!) {
    file_ctx.part = PartState.init(allocator, parts, TRUNK);
}

pub fn is_of_other_part(file_ctx: auto, function_id: FnId): bool {
    if (part := file_ctx.part) {
        return unsafe { part.parts.of_functions.items[function_id] != part.own_part };
    }
    return false;
}

pub fn is_class_of_other_part(file_ctx: auto, class_id: ClassId): bool {
    if (part := file_ctx.part) {
        return unsafe { part.parts.of_classes.items[class_id] != part.own_part };
    }
    return false;
}

pub fn is_key_of_other_part(file_ctx: auto, key: FunctionKey): bool {
    return switch (key) {
        .Source src => is_of_other_part(file_ctx, src.function),
        .ImplicitConstructor cls => is_class_of_other_part(file_ctx, cls.class_id),
        .InstanceInitializer cls => is_class_of_other_part(file_ctx, cls.class_id),
        .StaticInitializer cls => is_class_of_other_part(file_ctx, cls.class_id),
        else => false,
    };
}

pub fn request_function(file_ctx: auto, key: FunctionKey, header: auto) {
    if (file_ctx.part == null) {
        return;
    }
    const part = *file_ctx.part.?;
    if (part.requested.contains(key)) {
        return;
    }
    part.requested.put(key, {}) catch unreachable;
    let copied_name: std.array_list.Managed(u8)? = null;
    if (name_id := header.name) {
        const bytes = file_ctx.fragment.strings.get(name_id);
        let buf = std.array_list.Managed(u8).init(part.allocator);
        buf.appendSlice(bytes) catch unreachable;
        copied_name = move buf;
    }
    let decl = Declaration.Named;
    if (header.kind == FunctionKind.CommonJsModule) {
        decl = Declaration.ModuleBody;
    } else if (header.flags.contains(FunctionFlags.IS_NAMED_BY_COMPUTED_KEY)) {
        decl = Declaration.NamedByComputedKey;
    }
    part.requests.append(Request{
        key: key,
        name: move copied_name,
        declaration: decl,
    }) catch unreachable;
}

pub fn request_class(file_ctx: auto, class_id: ClassId): LayoutId {
    if (file_ctx.part != null) {
        const part = *file_ctx.part.?;
        part.evaluated_classes.put(class_id, {}) catch unreachable;
    }
    return file_ctx.own_class_layout(class_id);
}

pub fn constructor_of_class_evaluated_elsewhere(file_ctx: auto, class_id: ClassId): FunctionId? {
    if (part := file_ctx.part) {
        if (!part.evaluated_classes.contains(class_id)) {
            return null;
        }
        if (ctor := constructor_of(file_ctx.hir, class_id)) {
            return file_ctx.reference_source_function(file_ctx.file, ctor);
        }
        return file_ctx.reference_implicit_constructor(class_id);
    }
    return null;
}

pub fn needs_positions_of_other_part(file_ctx: auto, function_id: FnId): bool {
    if (file_ctx.part == null) {
        return false;
    }
    const part = *file_ctx.part.?;
    if (part.with_positions.contains(function_id)) {
        return false;
    }
    part.with_positions.put(function_id, {}) catch unreachable;
    return true;
}

pub fn declare_requested(file_ctx: auto, request: Request) {
    let name_opt: ir_ids.StringId? = null;
    if (buf := request.name) {
        name_opt = file_ctx.intern_bytes(buf.items);
    }
    const is_under_computed = request.declaration == Declaration.NamedByComputedKey;
    switch (request.key) {
        .ImplicitConstructor cls => {
            class_mod.declare_constructor_of_class(file_ctx, cls.class_id, name_opt, is_under_computed);
            return;
        },
        .InstanceInitializer cls => {
            class_mod.declare_initializer(file_ctx, cls.class_id, .Instance);
            return;
        },
        .StaticInitializer cls => {
            class_mod.declare_initializer(file_ctx, cls.class_id, .Static);
            return;
        },
        .Source src => {
            const function_id = src.function;
            if (request.declaration == Declaration.ModuleBody) {
                file_ctx.declare_inner_module_body(function_id);
            } else if (file_ctx.hir.runtime_function_kind(function_id) == .Constructor) {
                if (class_id := file_ctx.bound.function_class(function_id)) {
                    class_mod.declare_constructor_of_class(file_ctx, class_id, name_opt, is_under_computed);
                    return;
                }
                * = function_mod.declare_source_function(file_ctx, function_id, name_opt);
            } else if (is_under_computed) {
                file_ctx.declare_computed_named_source_function(function_id, name_opt);
            } else {
                * = function_mod.declare_source_function(file_ctx, function_id, name_opt);
            }
        },
        else => unreachable,
    }
}

pub fn begin_parts(
    file_ctx: auto,
    allocator: std.mem.Allocator,
): std.array_list.Managed(BeginningOfPart) {
    const part = *file_ctx.part.?;
    const parts_ptr = part.parts;
    const part_count = unsafe { parts_ptr.count };

    let beginnings = std.array_list.Managed(BeginningOfPart).init(allocator);
    let idx: usize = 0;
    while (idx < part_count) : (idx += 1) {
        beginnings.append(BeginningOfPart.init(allocator)) catch unreachable;
    }

    let cls_it = part.evaluated_classes.keyIterator();
    while (cls_ptr := cls_it.next()) {
        const class_id = cls_ptr.*;
        const of_class = unsafe { parts_ptr.of_classes.items[class_id] };
        beginnings.items[of_class].evaluated_classes.put(class_id, {}) catch unreachable;
    }
    part.evaluated_classes.clearRetainingCapacity();

    for (req of part.requests.items) {
        const of_req: u16 = switch (req.key) {
            .Source src => unsafe { parts_ptr.of_functions.items[src.function] },
            .ImplicitConstructor cls => unsafe { parts_ptr.of_classes.items[cls.class_id] },
            .InstanceInitializer cls => unsafe { parts_ptr.of_classes.items[cls.class_id] },
            .StaticInitializer cls => unsafe { parts_ptr.of_classes.items[cls.class_id] },
            else => unreachable,
        };
        let cloned_name: std.array_list.Managed(u8)? = null;
        if (buf := req.name) {
            let copy_buf = std.array_list.Managed(u8).init(allocator);
            copy_buf.appendSlice(buf.items) catch unreachable;
            cloned_name = move copy_buf;
        }
        beginnings.items[of_req].requests.append(Request{
            key: req.key,
            name: move cloned_name,
            declaration: req.declaration,
        }) catch unreachable;
    }
    for (*req of part.requests.items) {
        req.~init();
    }
    part.requests.clearRetainingCapacity();

    const roots_slice = unsafe { parts_ptr.roots.items };
    for (root of roots_slice) {
        const func_id = root.function;
        const key = file_ctx.source_function_key(func_id);
        let is_inner = true;
        if (unit := unit_around(file_ctx.bound, file_ctx.bound.fns[func_id].scope)) {
            switch (unit) {
                .File => {
                    is_inner = false;
                },
                else => {},
            }
        }
        const symbol = file_ctx.bound.symbol_of_fn_decl(func_id);
        const is_live = file_ctx.hir.fnAt(func_id).kind == .Decl
            && !part.requested.contains(key)
            && !(is_inner && file_ctx.scopes.is_never_named(symbol))
            && !file_ctx.decisions().is_dead_function(func_id)
            && !file_ctx.inputs.library_functions.is_left_out_source(file_ctx.file, func_id);
        if (is_live) {
            beginnings.items[root.part].requests.append(Request{
                key: key,
                name: null,
                declaration: Declaration.Named,
            }) catch unreachable;
        }
    }
    part.requested.clearRetainingCapacity();
    return beginnings;
}
