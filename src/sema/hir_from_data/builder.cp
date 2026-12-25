// Source: bun-v1.5.0 src/sema/hir_from_data/builder.rs | Eco: standalone
//! Builds a HIR `DataModuleTree` from a `DataModule` (JSON, TOML, YAML, bytes, native addon, sqlite, etc.).

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type PatId = u32;
pub type CallId = u32; pub type ExportId = u32; pub type TypeNodeId = u32;

pub const ATOM_NONE: Atom = 0; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const STMT_NONE: StmtId = 0xFFFF_FFFF; pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const KNOWN_PROTO: Atom = 1; pub const KNOWN_DEFAULT: Atom = 2; pub const KNOWN_ES_MODULE: Atom = 3;
pub const KNOWN_REQUIRE: Atom = 4; pub const KNOWN_EXPORTS: Atom = 5; pub const KNOWN_PROCESS: Atom = 6;
pub const KNOWN_TYPE: Atom = 7;
pub const EXPR_FLAG_RESOLVED_AT_RUNTIME: u32 = 1 << 0;
pub const FOLDER_OF_DATABASE: []const u8 = "bun:sqlite-folder:";

pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx }
pub enum Strictness: u8 { Sloppy, Strict, BySyntax }
pub enum NameKind: u8 { Identifier, StringLiteral, ComputedString }
pub enum PropKind: u8 { Init, Get, Set, Method }
pub enum Chain: u8 { No, Start, Continue }
pub enum UnOp: u8 { Void, Minus, Plus, Not, Typeof }
pub enum VarKind: u8 { Const, Let, Var }
pub enum ResolutionMode: u8 { Default, Import, Require }
pub enum DatabasePlace: u8 { Executable, Disk, WorkingDirectory }

pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct ListAt { start: u32 = 0, len: u32 = 0 }
pub struct TextRange { start: u32 = 0, end: u32 = 0 }
pub union(enum) FileKind { code: ScriptKind, data: u8 }
pub union(enum) PropKey { name: Atom, computed: ExprId }
pub union(enum) PatKind { ident: Atom }

pub struct Prop {
    kind: PropKind = .Init, key: PropKey = PropKey{ name: 0 }, name_kind: NameKind = .Identifier,
    value: ExprId = 0, pos: u32 = 0, start: u32 = 0, end: u32 = 0, postfix_token: u32 = 0,
}
pub struct Call {
    callee: ExprId, args: ListAt, type_args: ListAt = ListAt{},
    close_pos: u32 = 0, chain: Chain = .No, is_pure: bool = false,
}
pub struct VarDecl {
    pat: PatId, ty: TypeNodeId = TYPE_NONE, init: ExprId,
    kind: VarKind = .Const, flags: u32 = 0, loc: TextRange = TextRange{},
}
pub struct ExportSpec {
    start: u32 = 0, local: Atom, exported: Atom, pos: u32 = 0,
    type_only: bool = false, local_pos: u32 = 0, end: u32 = 0, export_id: ExportId,
}
pub struct Export {
    spec: Atom = ATOM_NONE, has_module_specifier: bool = false, items: Span,
    type_only: bool = false, mode: ResolutionMode = .Default, stmt: StmtId = STMT_NONE, attributes: ExprId = EXPR_NONE,
}

pub struct UnaryExpr { op: UnOp, operand: ExprId }
pub struct IndexExpr { obj: ExprId, index: ExprId, chain: Chain }
pub struct DotExpr { obj: ExprId, name: Atom, chain: Chain }

pub union(enum) ExprKind {
    null_lit: void, true_lit: void, false_lit: void, import_meta: void,
    number: u32, str: Atom, bigint: Atom, ident: Atom, unary: UnaryExpr,
    array: ListAt, object: Span, call: CallId, new_call: CallId, index: IndexExpr, dot: DotExpr,
}
pub union(enum) StmtKind { expr: ExprId, var_decl: Span, export_named: ExportId, export_default: ExprId }

pub struct TemporalData { cls: Atom, text: Atom }
pub struct DataProp { key: Atom, value: *const DataValue! }
pub union(enum) DataValue {
    undef: void, null_val: void, boolean: bool, number: f64, str: Atom, bigint: Atom,
    temporal: TemporalData, array: []const DataValue, object: []const DataProp,
}
pub struct ValueModule { default_val: *const DataValue!, exports_keys: bool }
pub struct RuntimeRequireModule { specifier: Atom, loader_type: Atom?, member: Atom? }
pub struct DatabaseModule { path: Atom, place: DatabasePlace }
pub union(enum) DataModule {
    value: ValueModule, marked_default: *const DataValue!, runtime_require: RuntimeRequireModule,
    bytes: Atom, native_addon: Atom, embedded_file: Atom, file_in_place: *const DataValue!,
    database: DatabaseModule, page: void,
}
pub union(enum) HostValue { data: *const DataValue!, deferred: void }
pub struct HostValueEntry { expr: ExprId, value: HostValue }
pub struct AtomExprPair { name: Atom, expr: ExprId }
pub struct AtomPair { local: Atom, exported: Atom }

pub struct InternerView {
    ctx: *!? = null,
    intern_fn: *const fn (*!?, []const u8) Atom,
    bytes_fn: *const fn (*!?, Atom) []const u8,
    fn intern(s: []const u8): Atom { return _.intern_fn(_.ctx, s); }
    fn bytes(a: Atom): []const u8 { return _.bytes_fn(_.ctx, a); }
}

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn pop(*_): T? { if (_.len == 0) return null; _.len -= 1; return unsafe { _.ptr.?[_.len] }; }
    fn lastPtr(*_): (*T!)? { return if (_.len == 0) null else unsafe { &_.ptr.?[_.len - 1] }; }
    fn truncate(*_, n: usize) { if (n < _.len) _.len = n; }
    fn get(i: usize): T { return unsafe { _.ptr.?[i] }; }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct FileBuilder {
    kind: FileKind = FileKind{ code: .Jsx },
    has_module_syntax: bool = true,
    strictness: Strictness = .BySyntax,
    body: ListAt = ListAt{},
    exprs: VecBuf<ExprKind> = VecBuf<ExprKind>{},
    expr_flags: VecBuf<u32> = VecBuf<u32>{},
    stmts: VecBuf<StmtKind> = VecBuf<StmtKind>{},
    pats: VecBuf<PatKind> = VecBuf<PatKind>{},
    props: VecBuf<Prop> = VecBuf<Prop>{},
    calls: VecBuf<Call> = VecBuf<Call>{},
    var_decls: VecBuf<VarDecl> = VecBuf<VarDecl>{},
    exports: VecBuf<Export> = VecBuf<Export>{},
    export_specs: VecBuf<ExportSpec> = VecBuf<ExportSpec>{},
    numbers: VecBuf<f64> = VecBuf<f64>{},
    id_list_pool: VecBuf<u32> = VecBuf<u32>{},

    fn list(*_, ids: []const u32): ListAt {
        const start = _.id_list_pool.len as u32;
        for (id of ids) _.id_list_pool.push(id);
        return ListAt{ start: start, len: ids.len as u32 };
    }
    fn expr(*_, kind: ExprKind): ExprId {
        const id = _.exprs.len as ExprId;
        _.exprs.push(kind); _.expr_flags.push(0);
        return id;
    }
    fn addFlags(*_, id: ExprId, flags: u32) {
        if ((id as usize) < _.expr_flags.len) unsafe { _.expr_flags.ptr.?[id as usize] |= flags; }
    }
    fn stmt(*_, kind: StmtKind): StmtId { const id = _.stmts.len as StmtId; _.stmts.push(kind); return id; }
    fn pat(*_, kind: PatKind): PatId { const id = _.pats.len as PatId; _.pats.push(kind); return id; }
    fn addProps(*_, items: []const Prop): Span {
        const start = _.props.len as u32;
        for (p of items) _.props.push(p);
        return Span{ start: start, len: items.len as u32 };
    }
    fn addCall(*_, c: Call): CallId { const id = _.calls.len as CallId; _.calls.push(c); return id; }
    fn addVarDecl(*_, decl: VarDecl) { _.var_decls.push(decl); }
    fn number(*_, n: f64): u32 { const id = _.numbers.len as u32; _.numbers.push(n); return id; }
    fn dot(obj: ExprId, name: Atom): ExprKind { return ExprKind{ dot: DotExpr{ obj: obj, name: name, chain: .No } }; }
    fn finishNodes(*_) {}
    ~init() {}
}

pub struct DataModuleTree {
    file: FileBuilder,
    host_values: VecBuf<HostValueEntry>,
    ~init() {}
}

pub fn build(module: DataModule, atoms: InternerView): DataModuleTree {
    let builder = Builder{
        file: javascriptModuleFile(),
        atoms: atoms,
        host_values: VecBuf<HostValueEntry>{},
        has_written_temporal: false,
    };
    let statements = builder.statements(module);
    return builder.finish(statements.slice());
}

fn javascriptModuleFile(): FileBuilder {
    return FileBuilder{ kind: FileKind{ code: .Jsx }, has_module_syntax: true, strictness: .BySyntax };
}

fn makeProperty(key: Atom, name_kind: NameKind, val: ExprId): Prop {
    return Prop{ kind: .Init, key: PropKey{ name: key }, name_kind: name_kind, value: val };
}

fn dataKeyKind(key: Atom): NameKind {
    return if (key == KNOWN_PROTO) .ComputedString else .StringLiteral;
}

union(enum) Composite { array: []const DataValue, object: []const DataProp }

struct Frame {
    composite: Composite,
    next_child: usize = 0,
    child_ids_start: usize = 0,

    static fn init(composite: Composite, child_ids_start: usize): Frame {
        return Frame{ composite: composite, next_child: 0, child_ids_start: child_ids_start };
    }

    fn takeChild(*_): (*const DataValue!)? {
        const idx = _.next_child;
        _.next_child += 1;
        return switch (_.composite) {
            .array elements => if (idx < elements.len) unsafe { &elements[idx] } else null,
            .object props => if (idx < props.len) props[idx].value else null,
        };
    }
}

fn formatUnderscoreIndex(num: usize, out: *[32]u8): []const u8 {
    out[0] = '_';
    if (num == 0) { out[1] = '0'; return out[0..2]; }
    let rev: [24]u8 = undefined;
    let n = num; let rlen: usize = 0;
    while (n > 0) { rev[rlen] = ('0' as u8) + ((n % 10) as u8); n /= 10; rlen += 1; }
    let i: usize = 0;
    while (i < rlen) : (i += 1) out[1 + i] = rev[rlen - 1 - i];
    return out[0..(1 + rlen)];
}

pub struct Builder {
    file: FileBuilder,
    atoms: InternerView,
    host_values: VecBuf<HostValueEntry>,
    has_written_temporal: bool = false,

    fn statements(*_, module: DataModule): VecBuf<StmtId> {
        let out = VecBuf<StmtId>{};
        switch (module) {
            .value vm => {
                if (!vm.exports_keys) {
                    const def_expr = _.hostValue(vm.default_val);
                    out.push(_.exportDefault(def_expr));
                    return out;
                }
                const val = unsafe { vm.default_val.* };
                switch (val) {
                    .object props => return _.objectExports(vm.default_val, props),
                    else => return _.defaultExportWithMarker(vm.default_val),
                }
            },
            .marked_default def_ptr => return _.defaultExportWithMarker(def_ptr),
            .runtime_require rr => {
                const val = _.runtimeRequire(rr.specifier, rr.loader_type, rr.member);
                out.push(_.exportDefault(val));
                return out;
            },
            .bytes b64 => {
                const u8_arr = _.expr(ExprKind{ ident: _.atoms.intern("Uint8Array") });
                const from_b64 = _.member(u8_arr, _.atoms.intern("fromBase64"));
                const arg = _.expr(ExprKind{ str: b64 });
                const args: [1]ExprId = [arg];
                const bytes_expr = _.expr(ExprKind{ call: _.call(from_b64, args[0..1]) });
                out.push(_.exportDefault(bytes_expr));
                return out;
            },
            .native_addon path => return _.nativeAddon(path),
            .embedded_file path => {
                const p_expr = _.expr(ExprKind{ str: path });
                _.file.addFlags(p_expr, EXPR_FLAG_RESOLVED_AT_RUNTIME);
                return _.exportDefaultBesideMarker(p_expr);
            },
            .file_in_place path_ptr => return _.exportDefaultBesideMarker(_.hostValue(path_ptr)),
            .database db => {
                const empty_props: [0]DataProp = undefined;
                let names = _.localNames(empty_props[0..0], 2);
                const db_name = names.get(0); const marker_name = names.get(1);
                const db_expr = _.database(db.path, db.place);
                const marker = _.expr(ExprKind{ true_lit: {} });
                const consts: [2]AtomExprPair = [
                    AtomExprPair{ name: db_name, expr: db_expr },
                    AtomExprPair{ name: marker_name, expr: marker },
                ];
                const exps: [3]AtomPair = [
                    AtomPair{ local: db_name, exported: KNOWN_DEFAULT },
                    AtomPair{ local: db_name, exported: _.atoms.intern("db") },
                    AtomPair{ local: marker_name, exported: KNOWN_ES_MODULE },
                ];
                out.push(_.constants(consts[0..2]));
                out.push(_.exportList(exps[0..3]));
                return out;
            },
            .page => {
                const manifest = _.expr(_.unary(.Void, 0.0));
                _.host_values.push(HostValueEntry{ expr: manifest, value: HostValue{ deferred: {} } });
                out.push(_.exportDefault(manifest));
                return out;
            },
        }
    }

    fn finish(move _, stmts: []const StmtId): DataModuleTree {
        let fb = move _.file;
        let hv = move _.host_values;
        fb.body = fb.list(stmts);
        fb.finishNodes();
        return DataModuleTree{ file: move fb, host_values: move hv };
    }

    fn hostValue(*_, val_ptr: *const DataValue!): ExprId {
        _.has_written_temporal = false;
        const root = _.value(val_ptr);
        if (!_.has_written_temporal) {
            _.host_values.push(HostValueEntry{ expr: root, value: HostValue{ data: val_ptr } });
        }
        return root;
    }

    fn objectExports(*_, obj_ptr: *const DataValue!, props: []const DataProp): VecBuf<StmtId> {
        let keys = VecBuf<Atom>{};
        for (p of props) { if (p.key != KNOWN_DEFAULT) keys.push(p.key); }
        let names = _.localNames(props, 1 + keys.len);
        const obj_name = names.get(0);
        let exps = VecBuf<AtomPair>{};
        exps.push(AtomPair{ local: obj_name, exported: KNOWN_DEFAULT });
        let i: usize = 0;
        while (i < keys.len) : (i += 1) exps.push(AtomPair{ local: names.get(1 + i), exported: keys.get(i) });
        const obj_expr = _.hostValue(obj_ptr);
        let stmts = VecBuf<StmtId>{};
        const first_const: [1]AtomExprPair = [AtomExprPair{ name: obj_name, expr: obj_expr }];
        stmts.push(_.constants(first_const[0..1]));
        if (keys.len > 0) {
            let reads = VecBuf<AtomExprPair>{};
            let k: usize = 0;
            while (k < keys.len) : (k += 1) {
                reads.push(AtomExprPair{ name: names.get(1 + k), expr: _.keyRead(obj_name, keys.get(k)) });
            }
            stmts.push(_.constants(reads.slice()));
        }
        stmts.push(_.exportList(exps.slice()));
        return stmts;
    }

    fn exportDefaultBesideMarker(*_, def_expr: ExprId): VecBuf<StmtId> {
        const empty_props: [0]DataProp = undefined;
        let names = _.localNames(empty_props[0..0], 1);
        const marker_name = names.get(0);
        const marker = _.expr(ExprKind{ true_lit: {} });
        let out = VecBuf<StmtId>{};
        out.push(_.exportDefault(def_expr));
        const c: [1]AtomExprPair = [AtomExprPair{ name: marker_name, expr: marker }];
        out.push(_.constants(c[0..1]));
        const e: [1]AtomPair = [AtomPair{ local: marker_name, exported: KNOWN_ES_MODULE }];
        out.push(_.exportList(e[0..1]));
        return out;
    }

    fn defaultExportWithMarker(*_, def_ptr: *const DataValue!): VecBuf<StmtId> {
        const empty_props: [0]DataProp = undefined;
        let names = _.localNames(empty_props[0..0], 2);
        const def_name = names.get(0); const marker_name = names.get(1);
        const def_expr = _.hostValue(def_ptr);
        const marker = _.expr(ExprKind{ true_lit: {} });
        const consts: [2]AtomExprPair = [
            AtomExprPair{ name: def_name, expr: def_expr },
            AtomExprPair{ name: marker_name, expr: marker },
        ];
        const exps: [2]AtomPair = [
            AtomPair{ local: def_name, exported: KNOWN_DEFAULT },
            AtomPair{ local: marker_name, exported: KNOWN_ES_MODULE },
        ];
        let out = VecBuf<StmtId>{};
        out.push(_.constants(consts[0..2]));
        out.push(_.exportList(exps[0..2]));
        return out;
    }

    fn localNames(props: []const DataProp, count: usize): VecBuf<Atom> {
        let out = VecBuf<Atom>{};
        let buf: [32]u8 = undefined;
        let num: usize = 0;
        while (out.len < count) : (num += 1) {
            const candidate = _.atoms.intern(formatUnderscoreIndex(num, *buf));
            let clash = false;
            for (p of props) { if (p.key == candidate) { clash = true; break; } }
            if (!clash) out.push(candidate);
        }
        return out;
    }

    fn value(*_, root: *const DataValue!): ExprId {
        let frames = VecBuf<Frame>{};
        let child_ids = VecBuf<ExprId>{};
        _.visitValue(root, *frames, *child_ids);
        while (frames.len > 0) {
            const frame_ptr = frames.lastPtr().?;
            const next_opt = unsafe { frame_ptr.takeChild() };
            if (next_val := next_opt) { _.visitValue(next_val, *frames, *child_ids); continue; }
            const comp = unsafe { frame_ptr.composite };
            const start = unsafe { frame_ptr.child_ids_start };
            * = frames.pop();
            const id = _.composite(comp, child_ids.slice()[start..]);
            child_ids.truncate(start);
            child_ids.push(id);
        }
        return child_ids.get(0);
    }

    fn visitValue(*_, val_ptr: *const DataValue!, frames: *VecBuf<Frame>, child_ids: *VecBuf<ExprId>) {
        const val = unsafe { val_ptr.* };
        const kind: ExprKind = switch (val) {
            .undef => _.unary(.Void, 0.0),
            .null_val => ExprKind{ null_lit: {} },
            .boolean b => if (b) ExprKind{ true_lit: {} } else ExprKind{ false_lit: {} },
            .number n => blk: {
                if (std.math.signbit(n) && !std.math.isNan(n)) break :blk _.unary(.Minus, -n);
                break :blk ExprKind{ number: _.file.number(n) };
            },
            .str text => ExprKind{ str: text },
            .bigint digits => ExprKind{ bigint: digits },
            .temporal td => blk: {
                _.has_written_temporal = true;
                const temporal = _.expr(ExprKind{ ident: _.atoms.intern("Temporal") });
                const from_fn = _.member(_.member(temporal, td.cls), _.atoms.intern("from"));
                const args: [1]ExprId = [_.expr(ExprKind{ str: td.text })];
                break :blk ExprKind{ call: _.call(from_fn, args[0..1]) };
            },
            .array elements => { frames.push(Frame.init(Composite{ array: elements }, child_ids.len)); return; },
            .object props => { frames.push(Frame.init(Composite{ object: props }, child_ids.len)); return; },
        };
        child_ids.push(_.expr(kind));
    }

    fn composite(*_, comp: Composite, child_ids: []const ExprId): ExprId {
        const kind: ExprKind = switch (comp) {
            .array => ExprKind{ array: _.file.list(child_ids) },
            .object props => blk: {
                const start = _.file.props.len as u32;
                let i: usize = 0;
                while (i < props.len) : (i += 1) {
                    const key = props[i].key;
                    _.file.props.push(makeProperty(key, dataKeyKind(key), child_ids[i]));
                }
                break :blk ExprKind{ object: Span{ start: start, len: props.len as u32 } };
            },
        };
        return _.expr(kind);
    }

    fn runtimeRequire(*_, specifier: Atom, loader_type: Atom?, member_name: Atom?): ExprId {
        const callee = _.member(_.expr(ExprKind{ import_meta: {} }), KNOWN_REQUIRE);
        const spec_expr = _.expr(ExprKind{ str: specifier });
        let cid: CallId = 0;
        if (lt := loader_type) {
            const args2: [2]ExprId = [spec_expr, _.loaderTypeOptions(lt)];
            cid = _.call(callee, args2[0..2]);
        } else {
            const args1: [1]ExprId = [spec_expr];
            cid = _.call(callee, args1[0..1]);
        }
        const call_expr = _.expr(ExprKind{ call: cid });
        _.file.addFlags(call_expr, EXPR_FLAG_RESOLVED_AT_RUNTIME);
        if (m := member_name) return _.member(call_expr, m);
        return call_expr;
    }

    fn nativeAddon(*_, path: Atom): VecBuf<StmtId> {
        const empty_props: [0]DataProp = undefined;
        let names = _.localNames(empty_props[0..0], 1);
        const module_name = names.get(0);
        const no_props_arr: [0]Prop = undefined;
        const exports_obj = _.expr(ExprKind{ object: _.file.addProps(no_props_arr[0..0]) });
        const one_prop: [1]Prop = [makeProperty(KNOWN_EXPORTS, .Identifier, exports_obj)];
        const mod_obj = _.expr(ExprKind{ object: _.file.addProps(one_prop[0..1]) });
        const decl_pair: [1]AtomExprPair = [AtomExprPair{ name: module_name, expr: mod_obj }];
        const declaration = _.constants(decl_pair[0..1]);

        const callee = _.member(_.expr(ExprKind{ ident: KNOWN_PROCESS }), _.atoms.intern("dlopen"));
        const dl_args: [2]ExprId = [_.expr(ExprKind{ ident: module_name }), _.expr(ExprKind{ str: path })];
        const load_stmt = _.file.stmt(StmtKind{ expr: _.expr(ExprKind{ call: _.call(callee, dl_args[0..2]) }) });

        const val = _.member(_.expr(ExprKind{ ident: module_name }), KNOWN_EXPORTS);
        let out = VecBuf<StmtId>{};
        out.push(declaration); out.push(load_stmt); out.push(_.exportDefault(val));
        return out;
    }

    fn database(*_, name: Atom, place: DatabasePlace): ExprId {
        const path_expr = _.expr(ExprKind{ str: name });
        let source: ExprId = path_expr;
        switch (place) {
            .Executable => {
                const args: [1]ExprId = [path_expr];
                source = _.expr(ExprKind{ call: _.call(_.memberOfRequiredModule("node:fs", "readFileSync"), args[0..1]) });
            },
            .Disk => {},
            .WorkingDirectory => {
                let holder = VecBuf<u8>{};
                for (b of FOLDER_OF_DATABASE) holder.push(b);
                for (b of _.atoms.bytes(name)) holder.push(b);
                const folder = _.requiredModule(holder.slice());
                const resolve_fn = _.member(_.expr(ExprKind{ ident: _.atoms.intern("Bun") }), _.atoms.intern("resolveSync"));
                const args: [2]ExprId = [path_expr, folder];
                source = _.expr(ExprKind{ call: _.call(resolve_fn, args[0..2]) });
            },
        }
        const ctor = _.memberOfRequiredModule("bun:sqlite", "Database");
        const new_args: [1]ExprId = [source];
        return _.expr(ExprKind{ new_call: _.call(ctor, new_args[0..1]) });
    }

    fn memberOfRequiredModule(*_, specifier: []const u8, member_name: []const u8): ExprId {
        return _.member(_.requiredModule(specifier), _.atoms.intern(member_name));
    }

    fn requiredModule(*_, specifier: []const u8): ExprId {
        const req = _.member(_.expr(ExprKind{ import_meta: {} }), KNOWN_REQUIRE);
        const args: [1]ExprId = [_.expr(ExprKind{ str: _.atoms.intern(specifier) })];
        return _.expr(ExprKind{ call: _.call(req, args[0..1]) });
    }

    fn call(*_, callee: ExprId, args: []const ExprId): CallId {
        return _.file.addCall(Call{ callee: callee, args: _.file.list(args) });
    }

    fn loaderTypeOptions(*_, loader_type: Atom): ExprId {
        const opt_prop: [1]Prop = [makeProperty(KNOWN_TYPE, .Identifier, _.expr(ExprKind{ str: loader_type }))];
        return _.expr(ExprKind{ object: _.file.addProps(opt_prop[0..1]) });
    }

    fn constants(*_, decls: []const AtomExprPair): StmtId {
        const start = _.file.var_decls.len as u32;
        for (d of decls) _.file.addVarDecl(VarDecl{ pat: _.file.pat(PatKind{ ident: d.name }), init: d.expr });
        return _.file.stmt(StmtKind{ var_decl: Span{ start: start, len: decls.len as u32 } });
    }

    fn exportList(*_, items: []const AtomPair): StmtId {
        const exp_id = _.file.exports.len as ExportId;
        const start = _.file.export_specs.len as u32;
        for (it of items) _.file.export_specs.push(ExportSpec{ local: it.local, exported: it.exported, export_id: exp_id });
        _.file.exports.push(Export{ items: Span{ start: start, len: items.len as u32 } });
        return _.file.stmt(StmtKind{ export_named: exp_id });
    }

    fn exportDefault(*_, val: ExprId): StmtId { return _.file.stmt(StmtKind{ export_default: val }); }

    fn keyRead(*_, object_name: Atom, key: Atom): ExprId {
        const obj = _.expr(ExprKind{ ident: object_name });
        const idx = _.expr(ExprKind{ str: key });
        return _.expr(ExprKind{ index: IndexExpr{ obj: obj, index: idx, chain: .No } });
    }

    fn member(*_, obj: ExprId, name: Atom): ExprId { return _.expr(_.file.dot(obj, name)); }

    fn unary(*_, op: UnOp, operand: f64): ExprKind {
        return ExprKind{ unary: UnaryExpr{ op: op, operand: _.expr(ExprKind{ number: _.file.number(operand) }) } };
    }

    fn expr(*_, kind: ExprKind): ExprId { return _.file.expr(kind); }

    ~init() {}
}
