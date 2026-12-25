// Source: bun-v1.5.0 src/aot/load/contents/worker_entries/texts.rs | Eco: decouple

pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type SymbolId = u32;
pub type BuiltinId = u16;
pub type RuntimeModule = u16;

pub enum PathStyle: u8 { Posix, Windows }
pub enum Constructor: u8 { Url, Worker }
pub enum CommonJsVariable: u8 { Filename, Dirname, Require, Module, Exports }
pub enum BinOp: u8 { Add, Or, Nullish, And, Comma, Other }
pub enum PropKind: u8 { Init, Spread, Other }

pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct Branches { yes: ExprId, no: ExprId }
pub struct CallNode { callee: ExprId, args: IdSpan }
pub union(enum) PropKey { Name: Atom, Computed: ExprId }
pub struct PropNode { kind: PropKind, key: PropKey, value: ExprId }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub struct MemberKeyPair { obj: ExprId, key: MemberKey }
pub struct TemplatePart { raw: Atom }
pub struct CondInfo { branches: u32 }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }

pub union(enum) ExprKind {
    Ident: Atom,
    Call: CallId,
    New: CallId,
    Dot: ExprId,
    Index: ExprId,
    Object: IdSpan,
    Array: IdSpan,
    Template: IdSpan,
    TaggedTemplate: CallId,
    Cond: CondInfo,
    Binary: BinaryInfo,
    Await: ExprId,
    ImportMeta: void,
    As: ExprId,
    Satisfies: ExprId,
    AsConst: ExprId,
    NonNull: ExprId,
    Other: void,
}

pub struct ExprNode {
    kind: ExprKind,
}

pub union(enum) Constant {
    String: Atom,
    Number: f64,
    Boolean: bool,
    Null: void,
    Undefined: void,
    BigInt: Atom,
}

pub union(enum) FoldedValue {
    Constant: Constant,
    ConstantOutsideDeadZone: Constant,
    Unknown: void,
}

pub union(enum) Binding {
    Symbol: SymbolId,
    CommonJs: CommonJsVariable,
    Unbound: void,
}

pub union(enum) BindingInitializer {
    Expression: ExprId,
    Other: void,
}

pub union(enum) ImportSpecifier {
    Constant: Atom,
    Dynamic: void,
}

pub struct AtomTable {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): AtomTable {
        return AtomTable{
            allocator: allocator,
            entries: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*e of _.entries.items) e.deinit();
        _.entries.deinit();
    }

    fn bytes(atom: Atom): []const u8 {
        if (atom < _.entries.items.len) return _.entries.items[atom].items;
        return "";
    }

    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].items, text)) return u32(i);
        }
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(text)?;
        const id = u32(_.entries.items.len);
        _.entries.append(copy)?;
        return id;
    }
}

pub struct HirFile {
    exprs: []const ExprNode = [],
    calls: []const CallNode = [],
    props: []const PropNode = [],
    branches_pool: []const Branches = [],
    id_pool: []const u32 = [],
    member_keys: []const MemberKeyPair? = [],
    template_parts_pool: []const TemplatePart = [],

    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (cur < _.exprs.len) {
            switch (_.exprs[cur].kind) {
                .As inner => { cur = inner; }
                .Satisfies inner => { cur = inner; }
                .AsConst inner => { cur = inner; }
                .NonNull inner => { cur = inner; }
                else => return cur,
            }
        }
        return cur;
    }

    fn ids_slice(span: IdSpan): []const u32 {
        const s = usize(span.start);
        const e = s + usize(span.len);
        if (e <= _.id_pool.len) return _.id_pool[s..e];
        return [];
    }

    fn member_key(expr: ExprId): MemberKeyPair? {
        if (expr < _.member_keys.len) return _.member_keys[expr];
        return null;
    }
}

pub struct BoundInfo {
    expr_bindings: []const Binding = [],
    dynamic_scopes: []const bool = [],
    stable_symbols: []const bool = [],
    initializers: []const BindingInitializer = [],
    import_meta_modified: bool = false,
    unbound_stores: []const ExprId = [],

    fn binding(expr: ExprId): Binding {
        if (expr < _.expr_bindings.len) return _.expr_bindings[expr];
        return .Unbound;
    }

    fn has_dynamic_lookup(expr: ExprId): bool {
        if (expr < _.dynamic_scopes.len) return _.dynamic_scopes[expr];
        return false;
    }

    fn is_stable_binding(sym: SymbolId): bool {
        if (sym < _.stable_symbols.len) return _.stable_symbols[sym];
        return false;
    }

    fn binding_initializer(sym: SymbolId): BindingInitializer {
        if (sym < _.initializers.len) return _.initializers[sym];
        return .Other;
    }
}

pub struct AnalysisInfo {
    dead_exprs: []const bool = [],
    folded: []const FoldedValue = [],

    fn is_dead_expr(expr: ExprId): bool {
        if (expr < _.dead_exprs.len) return _.dead_exprs[expr];
        return false;
    }

    fn constant(expr: ExprId): FoldedValue {
        if (expr < _.folded.len) return _.folded[expr];
        return .Unknown;
    }
}

pub struct WorkerBuiltins {
    raw_text_maker: BuiltinId? = null,
    paths: RuntimeModule? = null,
    urls: RuntimeModule? = null,
    object_url_maker: BuiltinId? = null,
    blob_constructor: BuiltinId? = null,
}

pub struct ObjectUrlEntry { text: Atom, mime_type: Atom? }
pub struct LeveledCodeEntry { levels: usize, text: Atom, mime_type: (Atom?)? }

pub struct FileContents {
    urls_with_code: std.array_list.Managed(Atom),
    texts_behind_object_urls: std.array_list.Managed(ObjectUrlEntry),
    code_by_levels_above_root: std.array_list.Managed(LeveledCodeEntry),

    static fn init(allocator: std.mem.Allocator): FileContents {
        return FileContents{
            urls_with_code: std.array_list.Managed(Atom).init(allocator),
            texts_behind_object_urls: std.array_list.Managed(ObjectUrlEntry).init(allocator),
            code_by_levels_above_root: std.array_list.Managed(LeveledCodeEntry).init(allocator),
        };
    }

    ~init() {
        _.urls_with_code.deinit();
        _.texts_behind_object_urls.deinit();
        _.code_by_levels_above_root.deinit();
    }
}

pub fn is_absolute(path: []const u8): bool {
    if (path.len >= 1 && path[0] == '/') return true;
    if (path.len >= 3) {
        const c = path[0];
        const is_drive = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        if (is_drive && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) return true;
    }
    return false;
}

pub fn is_url_with_text(bytes: []const u8): bool {
    return std.mem.startsWith(u8, bytes, "data:") || std.mem.startsWith(u8, bytes, "blob:");
}

pub fn with_forward_slashes(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (b of path) {
        out.append(if (b == '\\') '/' else b)?;
    }
    return out;
}

pub fn with_separators_of_host(allocator: std.mem.Allocator, path: []const u8, style: PathStyle): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (b of path) {
        if (style == .Windows && b == '/') {
            out.append('\\')?;
        } else {
            out.append(b)?;
        }
    }
    return out;
}

pub fn without_separators_of_run(allocator: std.mem.Allocator, path: []const u8, style: PathStyle): std.array_list.Managed(u8)! {
    if (style == .Windows) return with_forward_slashes(allocator, path);
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(path)?;
    return out;
}

pub fn join_paths(allocator: std.mem.Allocator, parts: []const []const u8): (std.array_list.Managed(u8)?)! {
    let joined = std.array_list.Managed(u8).init(allocator);
    defer joined.deinit();
    let first_non_empty = true;
    for (part of parts) {
        if (part.len == 0) continue;
        if (!first_non_empty) joined.append('/')?;
        joined.appendSlice(part)?;
        first_non_empty = false;
    }
    if (std.mem.indexOfScalar(u8, joined.items, '\\') != null || std.mem.indexOfScalar(u8, joined.items, 0) != null) {
        return null;
    }
    let root_length: usize = 0;
    if (joined.items.len > 0 && joined.items[0] == '/') {
        root_length = 1;
    } else if (is_absolute(joined.items)) {
        root_length = 3;
    }
    let segments = std.array_list.Managed([]const u8).init(allocator);
    defer segments.deinit();
    const rest = joined.items[root_length..];
    let start: usize = 0;
    while (start <= rest.len) {
        let end = start;
        while (end < rest.len && rest[end] != '/') : (end += 1) {}
        const seg = rest[start..end];
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) {
            // skip
        } else if (std.mem.eql(u8, seg, "..")) {
            if (segments.items.len > 0 && !std.mem.eql(u8, segments.items[segments.items.len - 1], "..")) {
                * = segments.pop();
            } else if (root_length == 0) {
                segments.append(seg)?;
            }
        } else {
            segments.append(seg)?;
        }
        if (end >= rest.len) break;
        start = end + 1;
    }
    let path = std.array_list.Managed(u8).init(allocator);
    errdefer path.deinit();
    path.appendSlice(joined.items[0..root_length])?;
    let i: usize = 0;
    while (i < segments.items.len) : (i += 1) {
        if (i > 0) path.append('/')?;
        path.appendSlice(segments.items[i])?;
    }
    if (path.items.len == 0) path.append('.')?;
    if (joined.items.len > 0 && joined.items[joined.items.len - 1] == '/' && path.items[path.items.len - 1] != '/') {
        path.append('/')?;
    }
    return path;
}

pub fn find_folder(path: []const u8): ([]const u8)? {
    if (!is_absolute(path)) return null;
    const root_length: usize = if (std.mem.startsWith(u8, path, "/")) 1 else 3;
    let trimmed = path;
    if (trimmed.len > root_length && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0..trimmed.len - 1];
    }
    let last_opt: usize? = null;
    let i = trimmed.len;
    while (i > 0) {
        i -= 1;
        if (trimmed[i] == '/') { last_opt = i; break; }
    }
    if (last := last_opt) {
        const end = if (last > root_length) last else root_length;
        return trimmed[0..end];
    }
    return null;
}

pub struct WorkerTextsScan {
    allocator: std.mem.Allocator,
    path: []const u8,
    hir: HirFile,
    bound: BoundInfo,
    analysis: AnalysisInfo,
    atoms: *AtomTable,
    builtins: WorkerBuiltins,
    expr_builtins: []const BuiltinId? = [],
    path_style: PathStyle? = null,
    levels_above_root: usize? = null,
    runtime_path: ([]const u8)? = null,
    found: FileContents,

    static fn init(
        allocator: std.mem.Allocator,
        path: []const u8,
        hir: HirFile,
        bound: BoundInfo,
        analysis: AnalysisInfo,
        atoms: *AtomTable,
        builtins: WorkerBuiltins,
    ): WorkerTextsScan {
        return WorkerTextsScan{
            allocator: allocator,
            path: path,
            hir: hir,
            bound: bound,
            analysis: analysis,
            atoms: atoms,
            builtins: builtins,
            found: FileContents.init(allocator),
        };
    }

    ~init() {
        _.found.~init();
    }

    fn find_constant_text(expr: ExprId): Atom? {
        switch (_.analysis.constant(expr)) {
            .Constant c => return switch (c) { .String t => t, else => null },
            .ConstantOutsideDeadZone c => return switch (c) { .String t => t, else => null },
            .Unknown => return null,
        }
    }

    fn find_symbol_read(expr: ExprId): SymbolId? {
        return switch (_.bound.binding(expr)) {
            .Symbol sym => sym,
            else => null,
        };
    }

    fn find_value_under_name(raw_expr: ExprId): ExprId {
        let cur = _.hir.skip_type_assertions(raw_expr);
        if (cur < _.hir.exprs.len) {
            switch (_.hir.exprs[cur].kind) {
                .Ident => {
                    if (sym := _.find_symbol_read(cur)) {
                        if (!_.bound.has_dynamic_lookup(cur) && _.bound.is_stable_binding(sym)) {
                            switch (_.bound.binding_initializer(sym)) {
                                .Expression v => return _.hir.skip_type_assertions(v),
                                else => {},
                            }
                        }
                    }
                }
                else => {},
            }
        }
        return cur;
    }

    fn find_builtin_named(raw_expr: ExprId): BuiltinId? {
        const expr = _.hir.skip_type_assertions(raw_expr);
        if (expr < _.expr_builtins.len) return _.expr_builtins[expr];
        return null;
    }

    fn is_told_to_evaluate(options: ExprId): bool {
        const val = _.find_value_under_name(options);
        if (val >= _.hir.exprs.len) return false;
        let props_span = IdSpan{};
        switch (_.hir.exprs[val].kind) {
            .Object s => { props_span = s; }
            else => return false,
        }
        let i: u32 = 0;
        while (i < props_span.len) : (i += 1) {
            const pid = props_span.start + i;
            if (pid >= _.hir.props.len) continue;
            const prop = _.hir.props[pid];
            if (prop.kind != .Init) continue;
            switch (prop.key) {
                .Name n => {
                    if (std.mem.eql(u8, _.atoms.bytes(n), "eval")) {
                        switch (_.analysis.constant(prop.value)) {
                            .Constant c => {
                                switch (c) {
                                    .Boolean b => { if (b) return true; }
                                    else => {},
                                }
                            }
                            else => {},
                        }
                    }
                }
                else => {},
            }
        }
        return false;
    }

    fn find_values_given(argument: ExprId): std.array_list.Managed(ExprId)! {
        let values = std.array_list.Managed(ExprId).init(_.allocator);
        errdefer values.deinit();
        let followed = std.AutoHashMap(ExprId, void).init(_.allocator);
        defer followed.deinit();
        let pending = std.array_list.Managed(ExprId).init(_.allocator);
        defer pending.deinit();
        pending.append(argument)?;

        while (pending.items.len > 0) {
            const raw_expr = pending.pop() ?? break;
            const expr = _.hir.skip_type_assertions(raw_expr);
            if (_.analysis.is_dead_expr(expr)) continue;
            const gop = followed.getOrPut(expr)?;
            if (gop.found_existing) continue;
            if (_.find_constant_text(expr) != null) {
                values.append(expr)?;
                continue;
            }
            if (expr >= _.hir.exprs.len) continue;
            switch (_.hir.exprs[expr].kind) {
                .Cond c => {
                    if (c.branches < _.hir.branches_pool.len) {
                        const br = _.hir.branches_pool[c.branches];
                        pending.append(br.no)?;
                        pending.append(br.yes)?;
                    }
                }
                .Binary b => {
                    if (b.op == .Or || b.op == .Nullish) {
                        pending.append(b.right)?;
                        pending.append(b.left)?;
                    } else if (b.op == .And || b.op == .Comma) {
                        pending.append(b.right)?;
                    } else {
                        values.append(expr)?;
                    }
                }
                .Await awaited => pending.append(awaited)?,
                .Ident => {
                    let pushed_held = false;
                    if (sym := _.find_symbol_read(expr)) {
                        if (!_.bound.has_dynamic_lookup(expr) && _.bound.is_stable_binding(sym)) {
                            switch (_.bound.binding_initializer(sym)) {
                                .Expression v => {
                                    pending.append(v)?;
                                    pushed_held = true;
                                }
                                else => {},
                            }
                        }
                    }
                    if (!pushed_held) values.append(expr)?;
                }
                else => values.append(expr)?,
            }
        }
        return values;
    }

    fn find_text(raw_expr: ExprId, names: *std.array_list.Managed(SymbolId)): (std.array_list.Managed(u8)?)! {
        let right_operands = std.array_list.Managed(ExprId).init(_.allocator);
        defer right_operands.deinit();
        let expr = raw_expr;
        let text = std.array_list.Managed(u8).init(_.allocator);
        errdefer text.deinit();

        while (true) {
            expr = _.hir.skip_type_assertions(expr);
            let folded_const: Constant? = null;
            switch (_.analysis.constant(expr)) {
                .Constant c => { folded_const = c; }
                .ConstantOutsideDeadZone c => { folded_const = c; }
                .Unknown => {},
            }
            if (c := folded_const) {
                switch (c) {
                    .String s => text.appendSlice(_.atoms.bytes(s))?,
                    .Number n => {
                        let tmp: [64]u8 = undefined;
                        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{n}) catch { text.deinit(); return null; };
                        text.appendSlice(formatted)?;
                    }
                    .Boolean b => text.appendSlice(if (b) "true" else "false")?,
                    .Null => text.appendSlice("null")?,
                    .Undefined => text.appendSlice("undefined")?,
                    .BigInt => { text.deinit(); return null; }
                }
                break;
            }
            if (expr < _.hir.exprs.len) {
                switch (_.hir.exprs[expr].kind) {
                    .Binary b => {
                        if (b.op == .Add) {
                            right_operands.append(b.right)?;
                            expr = b.left;
                            continue;
                        }
                    }
                    else => {},
                }
            }
            const op_opt = _.find_text_of_operand(expr, names)?;
            if (op_buf := op_opt) {
                let m = op_buf;
                defer m.deinit();
                text.appendSlice(m.items)?;
                break;
            } else {
                text.deinit();
                return null;
            }
        }

        while (right_operands.items.len > 0) {
            const right = right_operands.pop() ?? break;
            const r_opt = _.find_text(right, names)?;
            if (r_buf := r_opt) {
                let m = r_buf;
                defer m.deinit();
                text.appendSlice(m.items)?;
            } else {
                text.deinit();
                return null;
            }
        }
        return text;
    }

    fn find_text_of_operand(expr: ExprId, names: *std.array_list.Managed(SymbolId)): (std.array_list.Managed(u8)?)! {
        if (expr >= _.hir.exprs.len) return null;
        switch (_.hir.exprs[expr].kind) {
            .Template exprs => {
                const sub_slice = _.hir.ids_slice(exprs);
                const text_span = IdSpan{ start: exprs.start + exprs.len, len: exprs.len + 1 };
                const written = _.hir.ids_slice(text_span);
                if (written.len == 0) return null;
                let out = std.array_list.Managed(u8).init(_.allocator);
                errdefer out.deinit();
                out.appendSlice(_.atoms.bytes(written[0]))?;
                let i: usize = 0;
                while (i < sub_slice.len && i + 1 < written.len) : (i += 1) {
                    const sub_opt = _.find_text(sub_slice[i], names)?;
                    if (sub_buf := sub_opt) {
                        let m = sub_buf;
                        defer m.deinit();
                        out.appendSlice(m.items)?;
                    } else {
                        out.deinit();
                        return null;
                    }
                    out.appendSlice(_.atoms.bytes(written[i + 1]))?;
                }
                return out;
            }
            .Ident => return _.find_text_under_name(expr, names),
            .Dot, .Index => return _.find_text_of_member(expr, names),
            else => return null,
        }
    }

    fn find_text_under_name(name: ExprId, names: *std.array_list.Managed(SymbolId)): (std.array_list.Managed(u8)?)! {
        switch (_.bound.binding(name)) {
            .CommonJs v => return _.find_source_path(name, v),
            else => {},
        }
        const sym_opt = _.find_symbol_read(name);
        if (sym_opt == null) return null;
        const sym = sym_opt.?;
        if (_.bound.has_dynamic_lookup(name) || !_.bound.is_stable_binding(sym)) return null;
        for (seen of names.items) { if (seen == sym) return null; }
        let init_expr: ExprId = 0;
        switch (_.bound.binding_initializer(sym)) {
            .Expression v => { init_expr = v; }
            else => return null,
        }
        names.append(sym)?;
        const text = _.find_text(init_expr, names)?;
        * = names.pop();
        return text;
    }

    fn find_source_path(name: ExprId, variable: CommonJsVariable): (std.array_list.Managed(u8)?)! {
        for (target of _.bound.unbound_stores) {
            if (!_.analysis.is_dead_expr(target)) {
                switch (_.bound.binding(target)) {
                    .CommonJs v => { if (v == variable) return null; }
                    else => {},
                }
            }
        }
        if (_.bound.has_dynamic_lookup(name)) return null;
        switch (variable) {
            .Filename => {
                let out = std.array_list.Managed(u8).init(_.allocator);
                errdefer out.deinit();
                out.appendSlice(_.path)?;
                return out;
            }
            .Dirname => {
                let fwd = with_forward_slashes(_.allocator, _.path)?;
                defer fwd.deinit();
                if (folder := find_folder(fwd.items)) {
                    let out = std.array_list.Managed(u8).init(_.allocator);
                    errdefer out.deinit();
                    out.appendSlice(folder)?;
                    return out;
                }
                return null;
            }
            else => return null,
        }
    }

    fn find_text_of_member(member: ExprId, names: *std.array_list.Managed(SymbolId)): (std.array_list.Managed(u8)?)! {
        * = names;
        const pair_opt = _.hir.member_key(member);
        if (pair_opt == null) return null;
        const pair = pair_opt.?;
        let name_atom: Atom = 0;
        switch (pair.key) {
            .Name n => { name_atom = n; }
            .Computed => return null,
        }
        const obj = _.hir.skip_type_assertions(pair.obj);
        if (obj >= _.hir.exprs.len) return null;
        const is_import_meta = switch (_.hir.exprs[obj].kind) { .ImportMeta => true, else => false };
        if (!is_import_meta || _.bound.import_meta_modified) return null;
        const rt_opt = _.runtime_path;
        if (rt_opt == null) return null;
        const rt_path = rt_opt.?;
        const name_bytes = _.atoms.bytes(name_atom);
        let fwd = with_forward_slashes(_.allocator, rt_path)?;
        defer fwd.deinit();
        const style: PathStyle = if (std.mem.eql(u8, fwd.items, rt_path)) .Posix else .Windows;
        if (std.mem.eql(u8, name_bytes, "path") || std.mem.eql(u8, name_bytes, "filename")) {
            let out = std.array_list.Managed(u8).init(_.allocator);
            errdefer out.deinit();
            out.appendSlice(rt_path)?;
            return out;
        }
        if (std.mem.eql(u8, name_bytes, "dir") || std.mem.eql(u8, name_bytes, "dirname")) {
            if (folder := find_folder(fwd.items)) {
                return with_separators_of_host(_.allocator, folder, style);
            }
            return null;
        }
        if (std.mem.eql(u8, name_bytes, "url")) {
            let out = std.array_list.Managed(u8).init(_.allocator);
            errdefer out.deinit();
            out.appendSlice("file://")?;
            out.appendSlice(fwd.items)?;
            return out;
        }
        return null;
    }

    fn find_type_of_blob(options: ExprId): (Atom?)? {
        const expr = _.hir.skip_type_assertions(options);
        if (expr >= _.hir.exprs.len) return null;
        let props_span = IdSpan{};
        switch (_.hir.exprs[expr].kind) {
            .Object s => { props_span = s; }
            else => return null,
        }
        let mime_type: Atom? = null;
        let i: u32 = 0;
        while (i < props_span.len) : (i += 1) {
            const pid = props_span.start + i;
            if (pid >= _.hir.props.len) return null;
            const prop = _.hir.props[pid];
            if (prop.kind != .Init) return null;
            switch (prop.key) {
                .Name n => {
                    if (std.mem.eql(u8, _.atoms.bytes(n), "type")) {
                        if (t := _.find_constant_text(prop.value)) {
                            mime_type = t;
                        } else return null;
                    }
                }
                .Computed => return null,
            }
        }
        return mime_type;
    }

    fn add_code_made_of_known_paths(*_, argument: ExprId, options: ExprId?, name: ImportSpecifier): bool! {
        let is_evaluated = false;
        if (opt := options) { is_evaluated = _.is_told_to_evaluate(opt); }
        let texts = std.array_list.Managed(Atom).init(_.allocator);
        defer texts.deinit();
        let is_constant = false;
        switch (name) {
            .Constant t => {
                is_constant = true;
                texts.append(t)?;
            }
            .Dynamic => {},
        }
        let is_known = true;
        if (!is_constant) {
            let vals = _.find_values_given(argument)?;
            defer vals.deinit();
            for (v of vals.items) {
                let visited = std.array_list.Managed(SymbolId).init(_.allocator);
                defer visited.deinit();
                const found_opt = _.find_text(v, &visited)?;
                if (buf := found_opt) {
                    let m = buf;
                    defer m.deinit();
                    const interned = _.atoms.intern(m.items)?;
                    texts.append(interned)?;
                } else {
                    is_known = false;
                }
            }
        }
        for (t of texts.items) {
            if (is_evaluated) {
                _.found.texts_behind_object_urls.append(ObjectUrlEntry{ text: t, mime_type: null })?;
            } else if (is_url_with_text(_.atoms.bytes(t))) {
                _.found.urls_with_code.append(t)?;
            } else {
                is_known = false;
            }
        }
        return is_known;
    }
}
