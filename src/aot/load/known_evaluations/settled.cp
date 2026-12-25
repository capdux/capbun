// Source: bun-v1.5.0 src/aot/load/known_evaluations/settled.rs | Eco: decouple

pub type Atom = u32; pub type SymbolId = u32;
pub type ExprId = u32; pub type CallId = u32;
pub type FnId = u32; pub type StmtId = u32;
pub type PatId = u32; pub type PropId = u32;
pub type MemberId = u32; pub type ClassId = u32;
pub type ScopeId = u32; pub type EnvironmentId = usize;
pub type ObjectId = usize; pub type BuiltinId = u16;
pub const ATOM_NONE: Atom = 0; pub const EXPR_ID_NONE: ExprId = 0xFFFF_FFFF;
pub const STMT_ID_NONE: StmtId = 0xFFFF_FFFF; pub const FN_ID_NONE: FnId = 0xFFFF_FFFF;
pub const MAX_STEPS: u32 = 1 << 20; pub const MAX_STEPS_OF_STATEMENT: u32 = 1 << 12;
pub const MAX_DEPTH: u32 = 128; pub const FLAG_ASYNC: u16 = 1 << 0;
pub const FLAG_GENERATOR: u16 = 1 << 1; pub const FLAG_REST: u16 = 1 << 2;
pub const FN_FLAG_HAS_PARAMETER_EXPRESSIONS: u16 = 1 << 0; pub const FN_FLAG_USES_ARGUMENTS: u16 = 1 << 1;
pub const FN_FLAG_HAS_DIRECT_EVAL: u16 = 1 << 2;
pub enum Global: u8 { Object, Array, String, RegExp, Other }
pub enum ObjectKind: u8 { Plain, Array }
pub enum BindingKind: u8 { Var, Let, Const, Parameter, FunctionName, Other }
pub enum VarKind: u8 { Var, Let, Const }
pub enum Chain: u8 { No, Optional }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum UnOp: u8 { PreInc, PreDec, PostInc, PostDec, Delete, Not, Minus, Plus, Void, Typeof, Other }
pub enum BinOp: u8 { Comma, And, Or, Nullish, Add, Sub, Mul, Div, Rem, Lt, Le, Gt, Ge, EqEq, EqEqEq, NotEq, NotEqEq, In, Instanceof, Other }
pub union(enum) Owner {
    File: void,
    Function: FnId,
    FieldValue: void,
    fn eql(other: Owner): bool {
        return switch (_) {
            .File => switch (other) { .File => true, else => false },
            .Function a => switch (other) { .Function b => a == b, else => false },
            .FieldValue => switch (other) { .FieldValue => true, else => false },
        };
    }
}
pub union(enum) CodeUnit { File: void, Function: FnId, FieldInitializer: u32 }
pub union(enum) Binding { Symbol: SymbolId, Free: void, Arguments: u32, CommonJs: u8 }
pub union(enum) Decl { FnDecl: FnId, Other: void }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdSpan }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Private: Atom, None: void }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct TextLoc { pos: u32 = 0, end: u32 = 0 }
pub struct Branches { yes: ExprId = EXPR_ID_NONE, no: ExprId = EXPR_ID_NONE }
pub struct RegexData { pattern: Atom, flags: Atom }
pub struct DotData { obj: ExprId, name: Atom, chain: Chain }
pub struct IndexData { obj: ExprId, index: ExprId, chain: Chain }
pub struct UnaryData { op: UnOp, operand: ExprId }
pub struct BinaryData { op: BinOp, left: ExprId, right: ExprId }
pub struct AssignData { op: BinOp?, target: ExprId, value: ExprId }
pub struct CondData { test_expr: ExprId, branches_idx: u32 }
pub struct IfData { test_expr: ExprId, yes: StmtId, no: StmtId }
pub struct ForData { init: StmtId, test_expr: ExprId, update: ExprId, body: StmtId }
pub struct WhileData { test_expr: ExprId, body: StmtId }
pub struct ForOfData { is_await: bool, left: StmtId, expr: ExprId, body: StmtId }
pub struct ForInData { left: StmtId, expr: ExprId, body: StmtId }
pub union(enum) ExprKind {
    Ident: Atom, Null: void, True: void, False: void, Number: u32, String: Atom,
    Regex: RegexData, Template: IdSpan, Array: IdSpan, Object: IdSpan, Fn: FnId,
    Dot: DotData, Index: IndexData, Call: CallId, New: CallId, Unary: UnaryData,
    Binary: BinaryData, Assign: AssignData, Cond: CondData, Spread: ExprId,
    As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Class: ClassId,
    Missing: void, This: void, Super: void, BigInt: u32, PrivateIdentifier: Atom,
    ImportMeta: void, NewTarget: Atom, Other: void,
}
pub struct ExprNode { kind: ExprKind, pos: u32 = 0, end: u32 = 0 }
pub struct PatNode { kind: PatKind, pos: u32 = 0, end: u32 = 0 }
pub struct PropNode { kind: PropKind, key: PropKey, value: ExprId }
pub struct ParamNode { pat: PatId, default_expr: ExprId = EXPR_ID_NONE, flags: u16 = 0 }
pub struct VarDeclNode { kind: VarKind, pat: PatId, init_expr: ExprId = EXPR_ID_NONE }
pub struct MemberNode { init_expr: ExprId = EXPR_ID_NONE }
pub struct ClassNode { start: u32 = 0 }
pub struct CallNode { callee: ExprId, args: IdSpan, chain: Chain = .No, is_pure: bool = false }
pub struct FnNode { params: IdSpan, body: FnBody, flags: u16 = 0, start: u32 = 0, end: u32 = 0 }
pub union(enum) StmtKind {
    Empty: void, Debugger: void, Fn: FnId, Expr: ExprId, Var: IdSpan, Block: IdSpan,
    If: IfData, Return: ExprId, Break: Atom, Continue: Atom,
    For: ForData, While: WhileData, DoWhile: WhileData, ForOf: ForOfData, ForIn: ForInData, Other: void,
}
pub struct StmtNode { kind: StmtKind, start: u32 = 0, loc: TextLoc = TextLoc{} }
pub struct KnownEvaluation { call: CallId, in_global_scope: bool, called: bool, function: ExprId, arguments: IdSpan, }
pub struct SymbolInfo { decls: []const Decl, scope: ScopeId, kind: BindingKind, has_stores: bool, stored_by_block_fn: bool, }
pub struct BoundFnInfo { enclosing: FnId, scope: ScopeId, flags: u16, finds_itself: bool, }
pub struct EvalScopeEntry { expr: ExprId, scope: ScopeId, }
pub struct Interner {
    entries: std.array_list.Managed(std.array_list.Managed(u8)),
    fn bytes(atom: Atom): []const u8 { if (atom == 0 || atom > _.entries.items.len) return ""; return _.entries.items[atom - 1].items; }
    fn find_atom(text: []const u8): Atom? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { if (std.mem.eql(u8, _.entries.items[i].items, text)) return @as(Atom, @intCast(i + 1)); }
        return null;
    }
    ~init() { for (*item of _.entries.items) item.deinit(); _.entries.deinit(); }
}
pub struct HIRFile {
    exprs: []const ExprNode,
    pats: []const PatNode,
    props: []const PropNode,
    params: []const ParamNode,
    var_decls: []const VarDeclNode,
    members: []const MemberNode,
    classes: []const ClassNode,
    calls: []const CallNode,
    fns: []const FnNode,
    stmts: []const StmtNode,
    numbers: []const f64,
    id_pool: []const u32,
    branches_pool: []const Branches,
    template_text_spans: []const IdSpan,
    known_evaluations: []const KnownEvaluation,
    with_bodies: []const u32,
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (cur < _.exprs.len) {
            switch (_.exprs[cur].kind) { .As inner => cur = inner, .Satisfies inner => cur = inner, .AsConst inner => cur = inner, .NonNull inner => cur = inner, else => return cur, }
        }
        return cur;
    }
    fn ids(span: IdSpan): []const u32 { const s = @as(usize, span.start); const e = s + @as(usize, span.len); return if (e <= _.id_pool.len) _.id_pool[s..e] else _.id_pool[0..0]; }
    fn branches(idx: u32): Branches {
        return if (idx < _.branches_pool.len) _.branches_pool[idx] else Branches{};
    }
    fn written_args(call: CallId): IdSpan {
        return if (call < _.calls.len) _.calls[call].args else IdSpan{};
    }
    fn template_texts(exprs: IdSpan): IdSpan {
        const idx = @as(usize, exprs.start); return if (idx < _.template_text_spans.len) _.template_text_spans[idx] else IdSpan{};
    }
}
pub struct Bound {
    expr_bindings: []const Binding,
    pat_bindings: []const Binding,
    store_targets: []const bool,
    symbols: []const SymbolInfo,
    scope_units: []const CodeUnit,
    fns: []const BoundFnInfo,
    eval_scopes: []const EvalScopeEntry,
    fn binding(expr: ExprId): Binding {
        return if (expr < _.expr_bindings.len) _.expr_bindings[expr] else Binding{ Free: {} };
    }
    fn initialized_binding(pat: PatId): Binding {
        return if (pat < _.pat_bindings.len) _.pat_bindings[pat] else Binding{ Free: {} };
    }
    fn is_store_target(expr: ExprId): bool { return if (expr < _.store_targets.len) _.store_targets[expr] else false; }
    fn symbol_scope(sym: SymbolId): ScopeId { return if (sym < _.symbols.len) _.symbols[sym].scope else 0; }
    fn binding_kind(sym: SymbolId): BindingKind { return if (sym < _.symbols.len) _.symbols[sym].kind else .Other; }
    fn code_unit(scope: ScopeId): CodeUnit {
        return if (scope < _.scope_units.len) _.scope_units[scope] else CodeUnit{ File: {} };
    }
    fn function_flags(f: FnId): u16 { return if (f < _.fns.len) _.fns[f].flags else 0; }
    fn finds_itself(f: FnId): bool { return if (f < _.fns.len) _.fns[f].finds_itself else false; }
}
pub struct Pattern {
    literal: std.array_list.Managed(u8),
    is_global: bool,
    static fn clone_from(allocator: std.mem.Allocator, src: Pattern): Pattern! {
        let lit = std.array_list.Managed(u8).init(allocator); errdefer lit.deinit();
        lit.appendSlice(src.literal.items)?; return Pattern{ literal: lit, is_global: src.is_global };
    }
    fn eql(other: Pattern): bool { return _.is_global == other.is_global && std.mem.eql(u8, _.literal.items, other.literal.items); }
    ~init() { _.literal.deinit(); }
}
pub struct FnValue { function: FnId, environment: EnvironmentId, }
pub union(enum) Value {
    Unknown: void,
    Undefined: void,
    Null: void,
    Boolean: bool,
    Number: f64,
    String: std.array_list.Managed(u8),
    Object: ObjectId,
    Function: FnValue,
    Evaluated: void,
    Global: Global,
    Pattern: Pattern,
    Matcher: u32,
    Path: u32,
    Contents: u32,
    Prototype: Global,
    static fn from_bytes(allocator: std.mem.Allocator, text: []const u8): Value! {
        let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
        buf.appendSlice(text)?; return Value{ String: buf };
    }
    static fn clone_from(allocator: std.mem.Allocator, src: Value): Value! {
        return switch (src) {
            .Unknown => Value{ Unknown: {} },
            .Undefined => Value{ Undefined: {} },
            .Null => Value{ Null: {} },
            .Boolean b => Value{ Boolean: b },
            .Number n => Value{ Number: n },
            .String s => Value.from_bytes(allocator, s.items)?,
            .Object id => Value{ Object: id },
            .Function fv => Value{ Function: fv },
            .Evaluated => Value{ Evaluated: {} },
            .Global g => Value{ Global: g },
            .Pattern p => Value{ Pattern: Pattern.clone_from(allocator, p)? },
            .Matcher m => Value{ Matcher: m },
            .Path p => Value{ Path: p },
            .Contents c => Value{ Contents: c },
            .Prototype g => Value{ Prototype: g },
        };
    }
    fn is_known(): bool {
        return switch (_) { .Unknown => false, else => true };
    }
    fn discriminant(): u8 {
        return switch (_) {
            .Unknown => 0, .Undefined => 1, .Null => 2, .Boolean => 3,
            .Number => 4, .String => 5, .Object => 6, .Function => 7,
            .Evaluated => 8, .Global => 9, .Pattern => 10, .Matcher => 11,
            .Path => 12, .Contents => 13, .Prototype => 14,
        };
    }
    fn to_boolean(): bool? {
        return switch (_) {
            .Undefined, .Null => false,
            .Boolean b => b,
            .Number n => n != 0.0 && !std.math.isNan(n),
            .String s => s.items.len > 0,
            .Object, .Function, .Evaluated, .Global, .Pattern, .Matcher, .Path, .Contents, .Prototype => true,
            .Unknown => null,
        };
    }
    fn as_number(): f64? {
        return switch (_) { .Number n => n, .Boolean b => if (b) 1.0 else 0.0, .Null => 0.0, .Undefined => std.math.nan(f64), else => null, };
    }
    fn to_text(allocator: std.mem.Allocator): std.array_list.Managed(u8)? {
        let buf = std.array_list.Managed(u8).init(allocator);
        switch (_) {
            .String s => buf.appendSlice(s.items) catch { buf.deinit(); return null; },
            .Undefined => buf.appendSlice("undefined") catch { buf.deinit(); return null; },
            .Null => buf.appendSlice("null") catch { buf.deinit(); return null; },
            .Boolean b => buf.appendSlice(if (b) "true" else "false") catch { buf.deinit(); return null; },
            .Number n => {
                if (std.math.isNan(n)) {
                    buf.appendSlice("NaN") catch { buf.deinit(); return null; };
                } else if (std.math.isInf(n)) {
                    buf.appendSlice(if (n < 0.0) "-Infinity" else "Infinity") catch { buf.deinit(); return null; };
                } else {
                    const trunc = @trunc(n);
                    if (trunc == n && @abs(n) < 9.0e15) {
                        const iv: i64 = @intFromFloat(trunc); std.fmt.format(buf.writer(), "{d}", .{iv}) catch { buf.deinit(); return null; };
                    } else {
                        std.fmt.format(buf.writer(), "{d}", .{n}) catch { buf.deinit(); return null; };
                    }
                }
            }
            else => { buf.deinit(); return null; },
        }
        return buf;
    }
    fn is_identical(other: Value): bool? {
        if (!_.is_known() || !other.is_known()) return null; if (_.discriminant() != other.discriminant()) return false;
        return switch (_) {
            .Undefined, .Null => true,
            .Boolean a => switch (other) { .Boolean b => a == b, else => false },
            .Number a => switch (other) { .Number b => a == b, else => false },
            .String a => switch (other) { .String b => std.mem.eql(u8, a.items, b.items), else => false },
            .Object a => switch (other) { .Object b => a == b, else => false },
            .Global a => switch (other) { .Global b => a == b, else => false },
            .Function a => switch (other) { .Function b => a.function == b.function && a.environment == b.environment, else => false },
            else => null,
        };
    }
    fn eql_exact(other: Value): bool {
        if (_.discriminant() != other.discriminant()) return false;
        return switch (_) {
            .Unknown, .Undefined, .Null, .Evaluated => true,
            .Boolean a => switch (other) { .Boolean b => a == b, else => false },
            .Number a => switch (other) { .Number b => a == b || (std.math.isNan(a) && std.math.isNan(b)), else => false },
            .String a => switch (other) { .String b => std.mem.eql(u8, a.items, b.items), else => false },
            .Object a => switch (other) { .Object b => a == b, else => false },
            .Function a => switch (other) { .Function b => a.function == b.function && a.environment == b.environment, else => false },
            .Global a => switch (other) { .Global b => a == b, else => false },
            .Pattern a => switch (other) { .Pattern b => a.eql(b), else => false },
            .Matcher a => switch (other) { .Matcher b => a == b, else => false },
            .Path a => switch (other) { .Path b => a == b, else => false },
            .Contents a => switch (other) { .Contents b => a == b, else => false },
            .Prototype a => switch (other) { .Prototype b => a == b, else => false },
        };
    }
    ~init() {
        switch (_) {
            .String s => s.deinit(),
            .Pattern p => p.~init(),
            else => {},
        }
    }
}
pub struct ObjectProp {
    key: std.array_list.Managed(u8),
    value: Value,
    ~init() { _.key.deinit(); _.value.~init(); }
}
pub struct Object {
    kind: ObjectKind,
    is_open: bool,
    elements: std.array_list.Managed(Value),
    properties: std.array_list.Managed(ObjectProp),
    static fn init_plain(allocator: std.mem.Allocator): Object {
        return Object{ kind: .Plain, is_open: false, elements: std.array_list.Managed(Value).init(allocator), properties: std.array_list.Managed(ObjectProp).init(allocator), };
    }
    static fn init_array(allocator: std.mem.Allocator, move elements: std.array_list.Managed(Value)): Object {
        return Object{ kind: .Array, is_open: false, elements: elements, properties: std.array_list.Managed(ObjectProp).init(allocator), };
    }
    static fn clone_from(allocator: std.mem.Allocator, src: Object): Object! {
        let elems = std.array_list.Managed(Value).init(allocator);
        errdefer { for (*e of elems.items) e.~init(); elems.deinit(); }
        for (e of src.elements.items) { elems.append(Value.clone_from(allocator, e)?)?; }
        let props = std.array_list.Managed(ObjectProp).init(allocator);
        errdefer { for (*p of props.items) p.~init(); props.deinit(); }
        for (p of src.properties.items) {
            let k = std.array_list.Managed(u8).init(allocator); errdefer k.deinit();
            k.appendSlice(p.key.items)?; let v = Value.clone_from(allocator, p.value)?;
            props.append(ObjectProp{ key: k, value: v })?;
        }
        return Object{ kind: src.kind, is_open: src.is_open, elements: elems, properties: props };
    }
    fn size(): usize { return _.elements.items.len + _.properties.items.len; }
    static fn index_of_key(key: []const u8): usize? {
        if (key.len == 0 || (key.len > 1 && key[0] == '0')) return null; let v: usize = 0;
        for (b of key) { if (b < '0' || b > '9') return null; v = v * 10 + @as(usize, b - '0'); if (v > 0x7FFF_FFFF) return null; }
        return v;
    }
    fn get(allocator: std.mem.Allocator, key: []const u8): Value! {
        if (_.is_open) return Value{ Unknown: {} };
        if (_.kind == .Array) {
            if (std.mem.eql(u8, key, "length")) return Value{ Number: @floatFromInt(_.elements.items.len) };
            if (idx := Object.index_of_key(key)) {
                if (idx < _.elements.items.len) return Value.clone_from(allocator, _.elements.items[idx])?; return Value{ Undefined: {} };
            }
            return Value{ Unknown: {} };
        }
        for (p of _.properties.items) { if (std.mem.eql(u8, p.key.items, key)) return Value.clone_from(allocator, p.value)?; }
        return Value{ Undefined: {} };
    }
    fn set(*_, allocator: std.mem.Allocator, key: []const u8, move value: Value)! {
        if (_.is_open) return;
        if (_.kind == .Array) {
            if (idx := Object.index_of_key(key)) {
                if (idx < _.elements.items.len) { _.elements.items[idx].~init(); _.elements.items[idx] = value; return; }
                if (idx == _.elements.items.len) { _.elements.append(value)?; return; }
            }
            _.is_open = true; return;
        }
        for (*p of _.properties.items) {
            if (std.mem.eql(u8, p.key.items, key)) { p.value.~init(); p.value = value; return; }
        }
        let k = std.array_list.Managed(u8).init(allocator); errdefer k.deinit();
        k.appendSlice(key)?; _.properties.append(ObjectProp{ key: k, value: value })?;
    }
    fn keys(allocator: std.mem.Allocator): std.array_list.Managed(std.array_list.Managed(u8))? {
        if (_.is_open) return null; let out = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        for (p of _.properties.items) {
            let k = std.array_list.Managed(u8).init(allocator); k.appendSlice(p.key.items) catch { k.deinit(); for (*item of out.items) item.deinit(); out.deinit(); return null; };
            out.append(k) catch { k.deinit(); for (*item of out.items) item.deinit(); out.deinit(); return null; };
        }
        return out;
    }
    ~init() { for (*e of _.elements.items) e.~init(); _.elements.deinit(); for (*p of _.properties.items) p.~init(); _.properties.deinit(); }
}
pub union(enum) Flow {
    Next: void,
    Break: void,
    Continue: void,
    Return: Value,
    ~init() {
        switch (_) { .Return v => v.~init(), else => {} }
    }
}
pub struct Evals {
    calls: std.array_list.Managed(CallId),
    positions: std.array_list.Managed(u32),
    static fn init_empty(allocator: std.mem.Allocator): Evals {
        return Evals{ calls: std.array_list.Managed(CallId).init(allocator), positions: std.array_list.Managed(u32).init(allocator), };
    }
    fn add_call(*_, call: CallId, pos: u32)! {
        let exists = false;
        for (c of _.calls.items) {
            if (c == call) { exists = true; break; }
        }
        if (!exists) _.calls.append(call)?; _.positions.append(pos)?;
    }
    fn contains_call(call: CallId): bool {
        for (c of _.calls.items) { if (c == call) return true; }
        return false;
    }
    fn min_pos(): u32 {
        if (_.positions.items.len == 0) return 0xFFFF_FFFF; let m = _.positions.items[0];
        for (p of _.positions.items) { if (p < m) m = p; }
        return m;
    }
    fn may_store(hir: HIRFile, atoms: Interner, name: Atom): bool {
        const name_bytes = atoms.bytes(name);
        for (call of _.calls.items) {
            const args = hir.ids(hir.written_args(call)); if (args.len == 0) return true;
            const first = hir.skip_type_assertions(args[0]); if (first >= hir.exprs.len) return true;
            switch (hir.exprs[first].kind) {
                .String text => {
                    const bytes = atoms.bytes(text);
                    if (std.mem.indexOf(u8, bytes, name_bytes) != null
                        || std.mem.indexOf(u8, bytes, "eval") != null
                        || std.mem.indexOfScalar(u8, bytes, '\\') != null)
                    { return true; }
                }
                else => return true,
            }
        }
        return false;
    }
    ~init() { _.calls.deinit(); _.positions.deinit(); }
}
pub struct SettledFunction {
    function: FnId,
    evals: Evals,
    called: std.array_list.Managed(FnId),
    named: std.array_list.Managed(Atom),
    ~init() { _.evals.~init(); _.called.deinit(); _.named.deinit(); }
}
pub struct OwnerEvals {
    owner: Owner,
    evals: Evals,
    ~init() { _.evals.~init(); }
}
pub struct VarEntry {
    symbol: SymbolId,
    value: Value,
    ~init() { _.value.~init(); }
}
pub struct Activation {
    function: FnId,
    environment: EnvironmentId,
    variables: std.array_list.Managed(VarEntry),
    static fn init_empty(allocator: std.mem.Allocator, function: FnId, environment: EnvironmentId): Activation {
        return Activation{ function: function, environment: environment, variables: std.array_list.Managed(VarEntry).init(allocator), };
    }
    fn get(allocator: std.mem.Allocator, symbol: SymbolId): Value?! {
        for (entry of _.variables.items) { if (entry.symbol == symbol) return Value.clone_from(allocator, entry.value)?; }
        return null;
    }
    fn put(*_, symbol: SymbolId, move value: Value)! {
        for (*entry of _.variables.items) {
            if (entry.symbol == symbol) { entry.value.~init(); entry.value = value; return; }
        }
        _.variables.append(VarEntry{ symbol: symbol, value: value })?;
    }
    static fn clone_vars(allocator: std.mem.Allocator, src: Activation): std.array_list.Managed(VarEntry)! {
        let out = std.array_list.Managed(VarEntry).init(allocator);
        errdefer { for (*e of out.items) e.~init(); out.deinit(); }
        for (entry of src.variables.items) {
            out.append(VarEntry{ symbol: entry.symbol, value: Value.clone_from(allocator, entry.value)? })?;
        }
        return out;
    }
    ~init() { for (*e of _.variables.items) e.~init(); _.variables.deinit(); }
}
pub struct PosExprOwner { pos: u32, id: ExprId, owner: Owner }
pub struct PosPat { pos: u32, id: PatId }
pub struct PosStmtOwner { pos: u32, id: StmtId, owner: Owner }
pub struct CallbackEntry { pos: u32, inner: FnId, declaring: FnId }
pub struct DecoratedClassEntry { expr_pos: u32, class_start: u32 }
pub struct RangeOwner { start: u32, end: u32, owner: Owner }
pub struct OpenOwner { end: u32, owner: Owner }
pub struct FoundEval { call: CallId, text: std.array_list.Managed(u8), ~init() { _.text.deinit(); } }
pub struct Identifiers {
    identifiers: std.array_list.Managed(PosExprOwner),
    names: std.array_list.Managed(PosPat),
    jumps: std.array_list.Managed(PosStmtOwner),
    captured: std.array_list.Managed(SymbolId),
    stored_elsewhere: std.array_list.Managed(SymbolId),
    callbacks: std.array_list.Managed(CallbackEntry),
    decorated_classes: std.array_list.Managed(DecoratedClassEntry),
    fn is_captured(sym: SymbolId): bool {
        for (s of _.captured.items) { if (s == sym) return true; }
        return false;
    }
    fn is_stored_elsewhere(sym: SymbolId): bool {
        for (s of _.stored_elsewhere.items) { if (s == sym) return true; }
        return false;
    }
    fn decorated_start(pos: u32): u32 {
        for (d of _.decorated_classes.items) { if (d.expr_pos == pos) return d.class_start; }
        return pos;
    }
    ~init() { _.identifiers.deinit(); _.names.deinit(); _.jumps.deinit(); _.captured.deinit(); _.stored_elsewhere.deinit(); _.callbacks.deinit(); _.decorated_classes.deinit(); }
}
fn u32_lt(ctx: void, a: u32, b: u32): bool { * = ctx; return a < b; }
fn range_owner_lt(ctx: void, a: RangeOwner, b: RangeOwner): bool { * = ctx; return if (a.start != b.start) a.start < b.start else a.end > b.end; }
fn pos_expr_lt(ctx: void, a: PosExprOwner, b: PosExprOwner): bool { * = ctx; return if (a.pos != b.pos) a.pos < b.pos else a.id < b.id; }
fn pos_pat_lt(ctx: void, a: PosPat, b: PosPat): bool { * = ctx; return if (a.pos != b.pos) a.pos < b.pos else a.id < b.id; }
fn pos_stmt_lt(ctx: void, a: PosStmtOwner, b: PosStmtOwner): bool { * = ctx; return if (a.pos != b.pos) a.pos < b.pos else a.id < b.id; }
fn callback_lt(ctx: void, a: CallbackEntry, b: CallbackEntry): bool {
    * = ctx; if (a.pos != b.pos) return a.pos < b.pos;
    if (a.inner != b.inner) return a.inner < b.inner; return a.declaring < b.declaring;
}
fn owner_evals_lt(ctx: void, a: OwnerEvals, b: OwnerEvals): bool { * = ctx; return a.evals.min_pos() < b.evals.min_pos(); }
fn range_of_exprs(sorted: []const PosExprOwner, start: u32, end: u32): []const PosExprOwner {
    let first: usize = 0;
    while (first < sorted.len && sorted[first].pos < start) : (first += 1) {}
    let count: usize = 0;
    while (first + count < sorted.len && sorted[first + count].pos < end) : (count += 1) {}
    return sorted[first..first + count];
}
fn range_of_stmts(sorted: []const PosStmtOwner, start: u32, end: u32): []const PosStmtOwner {
    let first: usize = 0;
    while (first < sorted.len && sorted[first].pos < start) : (first += 1) {}
    let count: usize = 0;
    while (first + count < sorted.len && sorted[first + count].pos < end) : (count += 1) {}
    return sorted[first..first + count];
}
fn end_of_body(hir: HIRFile, f: FnId): u32? {
    if (f >= hir.fns.len) return null; return switch (hir.fns[f].body) { .None => null, else => hir.fns[f].end };
}
fn start_of_code(hir: HIRFile, f: FnId): u32 { return if (f < hir.fns.len) hir.fns[f].start else 0; }
fn push_unique_u32(list: *std.array_list.Managed(u32), val: u32)! {
    for (x of list.items) { if (x == val) return; }
    list.append(val)?;
}
fn is_ascii_slice(bytes: []const u8): bool {
    for (b of bytes) { if (b >= 0x80) return false; }
    return true;
}
fn parse_pattern(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): Pattern? {
    let is_global = false;
    for (f of flags) {
        if (f == 'g') { is_global = true; }
        else if (f != 'u' && f != 'v') return null;
    }
    if (source.len == 0) return null; let lit = std.array_list.Managed(u8).init(allocator);
    let i: usize = 0;
    while (i < source.len) : (i += 1) {
        const b = source[i];
        if (b == '\\') {
            if (i + 1 >= source.len) { lit.deinit(); return null; }
            i += 1; const nxt = source[i];
            if (std.ascii.isAlphanumeric(nxt)) { lit.deinit(); return null; }
            lit.append(nxt) catch { lit.deinit(); return null; };
        } else if (b == '^' || b == '$' || b == '.' || b == '*' || b == '+' || b == '?'
            || b == '(' || b == ')' || b == '[' || b == ']' || b == '{' || b == '}' || b == '|')
        {
            lit.deinit(); return null;
        } else {
            lit.append(b) catch { lit.deinit(); return null; };
        }
    }
    if (lit.items.len == 0) { lit.deinit(); return null; }
    return Pattern{ literal: lit, is_global: is_global };
}
fn expand_replacement(allocator: std.mem.Allocator, replacement: []const u8, literal: []const u8): std.array_list.Managed(u8)? {
    let out = std.array_list.Managed(u8).init(allocator); let i: usize = 0;
    while (i < replacement.len) : (i += 1) {
        if (replacement[i] == '$' && i + 1 < replacement.len) {
            const nxt = replacement[i + 1];
            if (nxt == '$') {
                out.append('$') catch { out.deinit(); return null; }; i += 1;
            } else if (nxt == '&') {
                out.appendSlice(literal) catch { out.deinit(); return null; }; i += 1;
            } else if (nxt == '`' || nxt == '\'' || (nxt >= '0' && nxt <= '9') || nxt == '<') {
                out.deinit(); return null;
            } else {
                out.append('$') catch { out.deinit(); return null; };
            }
        } else {
            out.append(replacement[i]) catch { out.deinit(); return null; };
        }
    }
    return out;
}
fn call_string_method(allocator: std.mem.Allocator, text: []const u8, name: []const u8, args: []const Value): Value?! {
    if (!is_ascii_slice(text)) return null;
    if (std.mem.eql(u8, name, "trim")) { const trimmed = std.mem.trim(u8, text, " \t\r\n"); return Value.from_bytes(allocator, trimmed)?; }
    if (std.mem.eql(u8, name, "toLowerCase")) {
        let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
        for (b of text) buf.append(std.ascii.toLower(b))?; return Value{ String: buf };
    }
    if (std.mem.eql(u8, name, "toUpperCase")) {
        let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
        for (b of text) buf.append(std.ascii.toUpper(b))?; return Value{ String: buf };
    }
    if (std.mem.eql(u8, name, "concat")) {
        let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
        buf.appendSlice(text)?;
        for (arg of args) {
            let t = arg.to_text(allocator);
            if (t == null) { buf.deinit(); return null; }
            defer t.?.deinit(); buf.appendSlice(t.?.items)?;
        }
        return Value{ String: buf };
    }
    if (std.mem.eql(u8, name, "slice") || std.mem.eql(u8, name, "substring")) {
        if (args.len == 0) return Value.from_bytes(allocator, text)?; const start_n = args[0].as_number();
        if (start_n == null || std.math.isNan(start_n.?)) return null; let s: isize = @intFromFloat(@trunc(start_n.?));
        const len_i: isize = @intCast(text.len); if (std.mem.eql(u8, name, "slice") && s < 0) s = @max(0, len_i + s);
        if (s < 0) s = 0; if (s > len_i) s = len_i;
        let e: isize = len_i;
        if (args.len >= 2) {
            const end_n = args[1].as_number(); if (end_n == null || std.math.isNan(end_n.?)) return null;
            e = @intFromFloat(@trunc(end_n.?)); if (std.mem.eql(u8, name, "slice") && e < 0) e = @max(0, len_i + e);
            if (e < 0) e = 0; if (e > len_i) e = len_i;
        }
        if (std.mem.eql(u8, name, "substring") && s > e) { const tmp = s; s = e; e = tmp; }
        if (s >= e) return Value.from_bytes(allocator, "")?; return Value.from_bytes(allocator, text[@intCast(s)..@intCast(e)])?;
    }
    return null;
}
fn find_callbacks(allocator: std.mem.Allocator, hir: HIRFile, bound: Bound, atoms: Interner): std.array_list.Managed(FnId)! {
    let callbacks = std.array_list.Managed(FnId).init(allocator); errdefer callbacks.deinit();
    for (expr of hir.exprs) {
        const call = switch (expr.kind) { .Call c => c, else => continue }; if (call >= hir.calls.len) continue;
        const callee = hir.skip_type_assertions(hir.calls[call].callee); if (callee >= hir.exprs.len) continue;
        const name = switch (hir.exprs[callee].kind) { .Dot d => d.name, else => continue }; const bytes = atoms.bytes(name);
        if (!std.mem.eql(u8, bytes, "forEach") && !std.mem.eql(u8, bytes, "map")) continue;
        for (arg of hir.ids(hir.calls[call].args)) {
            const clean = hir.skip_type_assertions(arg); if (clean >= hir.exprs.len) continue;
            switch (hir.exprs[clean].kind) {
                .Fn f => { if (!bound.finds_itself(f)) push_unique_u32(*callbacks, f)?; }
                else => {},
            }
        }
    }
    return callbacks;
}
fn collect_identifiers(allocator: std.mem.Allocator, hir: HIRFile, bound: Bound, atoms: Interner): Identifiers! {
    let ranges = std.array_list.Managed(RangeOwner).init(allocator); defer ranges.deinit();
    let fi: usize = 0;
    while (fi < hir.fns.len) : (fi += 1) {
        const f = @as(FnId, @intCast(fi));
        if (end := end_of_body(hir, f)) {
            ranges.append(RangeOwner{ start: start_of_code(hir, f), end: end, owner: Owner{ Function: f } })?;
        }
    }
    for (m of hir.members) {
        if (m.init_expr != EXPR_ID_NONE && m.init_expr < hir.exprs.len) {
            ranges.append(RangeOwner{
                start: hir.exprs[m.init_expr].pos,
                end: hir.exprs[m.init_expr].end,
                owner: Owner{ FieldValue: {} },
            })?;
        }
    }
    const sort_ctx: void = undefined; std.mem.sort(RangeOwner, ranges.items, sort_ctx, range_owner_lt);
    let identifiers = std.array_list.Managed(PosExprOwner).init(allocator); errdefer identifiers.deinit();
    let ei: usize = 0;
    while (ei < hir.exprs.len) : (ei += 1) {
        switch (hir.exprs[ei].kind) {
            .Ident => identifiers.append(PosExprOwner{ pos: hir.exprs[ei].pos, id: @as(ExprId, @intCast(ei)), owner: Owner{ File: {} } })?,
            else => {},
        }
    }
    std.mem.sort(PosExprOwner, identifiers.items, sort_ctx, pos_expr_lt);
    {
        let next_idx: usize = 0; let open = std.array_list.Managed(OpenOwner).init(allocator);
        defer open.deinit();
        for (*item of identifiers.items) {
            while (next_idx < ranges.items.len && ranges.items[next_idx].start <= item.pos) : (next_idx += 1) {
                let w: usize = 0;
                for (o of open.items) { if (o.end > ranges.items[next_idx].start) { open.items[w] = o; w += 1; } }
                open.shrinkRetainingCapacity(w); open.append(OpenOwner{ end: ranges.items[next_idx].end, owner: ranges.items[next_idx].owner })?;
            }
            let w: usize = 0;
            for (o of open.items) { if (o.end > item.pos) { open.items[w] = o; w += 1; } }
            open.shrinkRetainingCapacity(w); item.owner = if (open.items.len > 0) open.items[open.items.len - 1].owner else Owner{ File: {} };
        }
    }
    let names = std.array_list.Managed(PosPat).init(allocator); errdefer names.deinit();
    let pi: usize = 0;
    while (pi < hir.pats.len) : (pi += 1) {
        switch (hir.pats[pi].kind) {
            .Ident => names.append(PosPat{ pos: hir.pats[pi].pos, id: @as(PatId, @intCast(pi)) })?,
            else => {},
        }
    }
    std.mem.sort(PosPat, names.items, sort_ctx, pos_pat_lt); let jumps = std.array_list.Managed(PosStmtOwner).init(allocator);
    errdefer jumps.deinit(); let si: usize = 0;
    while (si < hir.stmts.len) : (si += 1) {
        const is_jump = switch (hir.stmts[si].kind) { .Break, .Continue, .Return => true, else => false };
        if (is_jump) {
            jumps.append(PosStmtOwner{ pos: hir.stmts[si].loc.pos, id: @as(StmtId, @intCast(si)), owner: Owner{ File: {} } })?;
        }
    }
    std.mem.sort(PosStmtOwner, jumps.items, sort_ctx, pos_stmt_lt);
    {
        let next_idx: usize = 0; let open = std.array_list.Managed(OpenOwner).init(allocator);
        defer open.deinit();
        for (*item of jumps.items) {
            while (next_idx < ranges.items.len && ranges.items[next_idx].start <= item.pos) : (next_idx += 1) {
                let w: usize = 0;
                for (o of open.items) { if (o.end > ranges.items[next_idx].start) { open.items[w] = o; w += 1; } }
                open.shrinkRetainingCapacity(w); open.append(OpenOwner{ end: ranges.items[next_idx].end, owner: ranges.items[next_idx].owner })?;
            }
            let w: usize = 0;
            for (o of open.items) { if (o.end > item.pos) { open.items[w] = o; w += 1; } }
            open.shrinkRetainingCapacity(w); item.owner = if (open.items.len > 0) open.items[open.items.len - 1].owner else Owner{ File: {} };
        }
    }
    let possible_callbacks = find_callbacks(allocator, hir, bound, atoms)?; defer possible_callbacks.deinit();
    let callbacks = std.array_list.Managed(CallbackEntry).init(allocator); errdefer callbacks.deinit();
    let captured = std.array_list.Managed(SymbolId).init(allocator); errdefer captured.deinit();
    let stored_elsewhere = std.array_list.Managed(SymbolId).init(allocator); errdefer stored_elsewhere.deinit();
    for (entry of identifiers.items) {
        const sym = switch (bound.binding(entry.id)) { .Symbol s => s, else => continue };
        const declaring = switch (bound.code_unit(bound.symbol_scope(sym))) { .Function f => f, else => continue }; if (entry.owner.eql(Owner{ Function: declaring })) continue;
        if (bound.is_store_target(entry.id)) push_unique_u32(*stored_elsewhere, sym)?;
        let inner = switch (entry.owner) {
            .Function f => f,
            else => { push_unique_u32(*captured, sym)?; continue; },
        }; let chain = std.array_list.Managed(FnId).init(allocator);
        defer chain.deinit();
        while (inner != declaring && inner != FN_ID_NONE) {
            let is_cb = false;
            for (c of possible_callbacks.items) { if (c == inner) { is_cb = true; break; } }
            if (!is_cb) break; chain.append(inner)?;
            inner = if (inner < bound.fns.len) bound.fns[inner].enclosing else FN_ID_NONE;
        }
        if (inner == declaring) {
            for (cb of chain.items) {
                const ce = CallbackEntry{ pos: start_of_code(hir, cb), inner: cb, declaring: declaring }; let dup = false;
                for (ex of callbacks.items) {
                    if (ex.pos == ce.pos && ex.inner == ce.inner && ex.declaring == ce.declaring) { dup = true; break; }
                }
                if (!dup) callbacks.append(ce)?;
            }
        } else { push_unique_u32(*captured, sym)?; }
    }
    std.mem.sort(CallbackEntry, callbacks.items, sort_ctx, callback_lt); let decorated_classes = std.array_list.Managed(DecoratedClassEntry).init(allocator);
    errdefer decorated_classes.deinit();
    for (expr of hir.exprs) {
        switch (expr.kind) {
            .Class cid => {
                if (cid < hir.classes.len && hir.classes[cid].start < expr.pos) {
                    decorated_classes.append(DecoratedClassEntry{ expr_pos: expr.pos, class_start: hir.classes[cid].start })?;
                }
            }
            else => {},
        }
    }
    return Identifiers{
        identifiers: identifiers,
        names: names,
        jumps: jumps,
        captured: captured,
        stored_elsewhere: stored_elsewhere,
        callbacks: callbacks,
        decorated_classes: decorated_classes,
    };
}
fn is_fn_within(bound: Bound, start_inner: FnId, outer: FnId): bool {
    let inner = start_inner;
    while (inner != FN_ID_NONE && inner != outer) { inner = if (inner < bound.fns.len) bound.fns[inner].enclosing else FN_ID_NONE; }
    return inner == outer;
}
fn unsettled_may_change(hir: HIRFile, bound: Bound, atoms: Interner, item: OwnerEvals, settled: SettledFunction): bool {
    const other = switch (item.owner) { .Function f => f, else => return true };
    if (is_fn_within(bound, other, settled.function) || is_fn_within(bound, settled.function, other)) return true;
    for (called of settled.called.items) { if (is_fn_within(bound, other, called)) return true; }
    for (name of settled.named.items) { if (item.evals.may_store(hir, atoms, name)) return true; }
    return false;
}
pub fn find_settled_evals(allocator: std.mem.Allocator, hir: HIRFile, bound: Bound, atoms: Interner,): std.array_list.Managed(CallId)! {
    let result = std.array_list.Managed(CallId).init(allocator); errdefer result.deinit();
    if (hir.with_bodies.len > 0) return result; let identifiers = collect_identifiers(allocator, hir, bound, atoms)?;
    let by_function = std.array_list.Managed(OwnerEvals).init(allocator);
    defer { for (*e of by_function.items) e.~init(); by_function.deinit(); }
    for (es of bound.eval_scopes) {
        if (es.expr >= hir.exprs.len) return result; const call = switch (hir.exprs[es.expr].kind) { .Call c => c, else => return result };
        const owner = switch (bound.code_unit(es.scope)) {
            .File => Owner{ File: {} },
            .Function f => Owner{ Function: f },
            .FieldInitializer => Owner{ FieldValue: {} },
        };
        const callee_pos = if (call < hir.calls.len && hir.calls[call].callee < hir.exprs.len)
            hir.exprs[hir.calls[call].callee].pos else 0;
        let found_idx: usize? = null; let i: usize = 0;
        while (i < by_function.items.len) : (i += 1) {
            if (by_function.items[i].owner.eql(owner)) { found_idx = i; break; }
        }
        if (idx := found_idx) {
            by_function.items[idx].evals.add_call(call, callee_pos)?;
        } else {
            let ev = Evals.init_empty(allocator); errdefer ev.~init();
            ev.add_call(call, callee_pos)?; by_function.append(OwnerEvals{ owner: owner, evals: ev })?;
        }
    }
    const sort_ctx: void = undefined; std.mem.sort(OwnerEvals, by_function.items, sort_ctx, owner_evals_lt);
    let steps = MAX_STEPS; let settled = std.array_list.Managed(SettledFunction).init(allocator);
    defer { for (*s of settled.items) s.~init(); settled.deinit(); }
    let unsettled = std.array_list.Managed(OwnerEvals).init(allocator);
    defer { for (*u of unsettled.items) u.~init(); unsettled.deinit(); }
    let idx: usize = 0;
    while (idx < by_function.items.len) : (idx += 1) {
        std.mem.sort(u32, by_function.items[idx].evals.positions.items, sort_ctx, u32_lt); const owner = by_function.items[idx].owner;
        switch (owner) {
            .Function f => {
                let settler = Settler.init(allocator, hir, bound, atoms, identifiers, f, by_function.items[idx].evals, steps); const is_settled = settler.settles()?;
                steps = settler.steps;
                if (is_settled) {
                    let called = settler.called; settler.called = std.array_list.Managed(FnId).init(allocator);
                    let named = settler.named; settler.named = std.array_list.Managed(Atom).init(allocator);
                    settled.append(SettledFunction{ function: f, evals: by_function.items[idx].evals, called: called, named: named })?;
                    by_function.items[idx].evals = Evals.init_empty(allocator);
                } else {
                    unsettled.append(OwnerEvals{ owner: owner, evals: by_function.items[idx].evals })?; by_function.items[idx].evals = Evals.init_empty(allocator);
                }
            }
            else => {
                unsettled.append(OwnerEvals{ owner: owner, evals: by_function.items[idx].evals })?; by_function.items[idx].evals = Evals.init_empty(allocator);
            }
        }
    }
    while (true) {
        let kept = std.array_list.Managed(SettledFunction).init(allocator);
        errdefer { for (*k of kept.items) k.~init(); kept.deinit(); }
        let next_unsettled = std.array_list.Managed(OwnerEvals).init(allocator);
        errdefer { for (*u of next_unsettled.items) u.~init(); next_unsettled.deinit(); }
        let i: usize = 0;
        while (i < settled.items.len) : (i += 1) {
            let changed = false;
            for (u of unsettled.items) {
                if (unsettled_may_change(hir, bound, atoms, u, settled.items[i])) { changed = true; break; }
            }
            let item = settled.items[i];
            settled.items[i] = SettledFunction{
                function: item.function,
                evals: Evals.init_empty(allocator),
                called: std.array_list.Managed(FnId).init(allocator),
                named: std.array_list.Managed(Atom).init(allocator),
            };
            if (!changed) {
                kept.append(item)?;
            } else {
                next_unsettled.append(OwnerEvals{ owner: Owner{ Function: item.function }, evals: item.evals })?; item.evals = Evals.init_empty(allocator);
                item.~init();
            }
        }
        for (*s of settled.items) s.~init(); settled.deinit();
        settled = kept;
        if (next_unsettled.items.len == 0) { next_unsettled.deinit(); break; }
        for (*u of unsettled.items) u.~init(); unsettled.deinit();
        unsettled = next_unsettled;
    }
    for (s of settled.items) { for (c of s.evals.calls.items) result.append(c)?; }
    std.mem.sort(u32, result.items, sort_ctx, u32_lt); return result;
}
pub struct Settler {
    allocator: std.mem.Allocator,
    hir: HIRFile,
    bound: Bound,
    atoms: Interner,
    identifiers: Identifiers,
    function: FnId,
    evals: Evals,
    activations: std.array_list.Managed(Activation),
    objects: std.array_list.Managed(Object),
    found: std.array_list.Managed(FoundEval),
    called: std.array_list.Managed(FnId),
    named: std.array_list.Managed(Atom),
    environments: usize,
    has_lost_callback: bool,
    steps: u32,
    depth: u32,
    loops: u32,
    static fn init(allocator: std.mem.Allocator, hir: HIRFile, bound: Bound, atoms: Interner, identifiers: Identifiers, function: FnId, evals: Evals, steps: u32,): Settler {
        return Settler{
            allocator: allocator,
            hir: hir,
            bound: bound,
            atoms: atoms,
            identifiers: identifiers,
            function: function,
            evals: evals,
            activations: std.array_list.Managed(Activation).init(allocator),
            objects: std.array_list.Managed(Object).init(allocator),
            found: std.array_list.Managed(FoundEval).init(allocator),
            called: std.array_list.Managed(FnId).init(allocator),
            named: std.array_list.Managed(Atom).init(allocator),
            environments: 0,
            has_lost_callback: false,
            steps: steps,
            depth: 0,
            loops: 0,
        };
    }
    fn settles(*_): bool! {
        const ran = _.run_function()?; if (!ran || _.has_lost_callback) return false;
        for (entry of _.found.items) {
            const text_atom = _.atoms.find_atom(entry.text.items); if (text_atom == null) return false;
            let matched = false;
            for (ke of _.hir.known_evaluations) {
                if (ke.call != entry.call) continue; if (ke.in_global_scope || ke.called) continue;
                const root = _.hir.skip_type_assertions(ke.function); const is_fn = root < _.hir.exprs.len && switch (_.hir.exprs[root].kind) { .Fn => true, else => false };
                const args = _.hir.ids(ke.arguments);
                if (is_fn && args.len > 0 && args[0] == text_atom.?) { matched = true; break; }
            }
            if (!matched) return false;
        }
        return true;
    }
    fn run_function(*_): bool! {
        if (_.function >= _.hir.fns.len) return false; const func = _.hir.fns[_.function];
        const p_start = @as(usize, func.params.start); const p_end = p_start + @as(usize, func.params.len);
        let i = p_start;
        while (i < p_end && i < _.hir.params.len) : (i += 1) {
            const p = _.hir.params[i]; const pat_pos = if (p.pat < _.hir.pats.len) _.hir.pats[p.pat].pos else 0;
            const end_pos = if (p.default_expr != EXPR_ID_NONE && p.default_expr < _.hir.exprs.len)
                _.hir.exprs[p.default_expr].end
            else if (p.pat < _.hir.pats.len) _.hir.pats[p.pat].end else 0; if (_.holds_eval(pat_pos, end_pos)) return false;
            const is_name = p.pat < _.hir.pats.len && switch (_.hir.pats[p.pat].kind) { .Ident => true, else => false };
            if (!is_name || p.default_expr != EXPR_ID_NONE) return false;
        }
        if ((_.bound.function_flags(_.function) & FN_FLAG_HAS_PARAMETER_EXPRESSIONS) != 0) return false; _.activate(_.function)?;
        switch (func.body) {
            .None => return false,
            .Expr expr => { let v = _.expression(expr)?; if (v == null) return false; v.?.~init(); return true; }
            .Block body => { let fl = _.statements(body)?; if (fl == null) return false; fl.?.~init(); return true; }
        }
    }
    fn pay(*_, cost: usize): bool { if (cost > 0xFFFF_FFFF) return false; const c: u32 = @intCast(cost); if (_.steps < c) return false; _.steps -= c; return true; }
    fn activate(*_, function: FnId)! { _.environments += 1; _.activations.append(Activation.init_empty(_.allocator, function, _.environments))?; }
    fn holds_eval(start: u32, end: u32): bool {
        const positions = _.evals.positions.items; let first: usize = 0;
        while (first < positions.len && positions[first] < start) : (first += 1) {}
        return first < positions.len && positions[first] < end;
    }
    fn activation_of(symbol: SymbolId): usize? {
        const declaring = switch (_.bound.code_unit(_.bound.symbol_scope(symbol))) { .Function f => f, else => return null };
        if (_.identifiers.is_stored_elsewhere(symbol)) return null; if (symbol < _.bound.symbols.len && _.bound.symbols[symbol].stored_by_block_fn) return null;
        if (declaring == _.function && _.is_parameter(symbol)) return null; if (_.bound.binding_kind(symbol) == .FunctionName) return null;
        if (symbol < _.bound.symbols.len) {
            for (d of _.bound.symbols[symbol].decls) {
                switch (d) { .FnDecl => return null, else => {} }
            }
        }
        let i = _.activations.items.len;
        while (i > 0) { i -= 1; if (_.activations.items[i].function == declaring) return i; }
        return null;
    }
    fn is_parameter(symbol: SymbolId): bool {
        if (_.bound.binding_kind(symbol) == .Parameter) return true; if (_.function >= _.hir.fns.len) return false;
        const func = _.hir.fns[_.function]; const s = @as(usize, func.params.start);
        const e = s + @as(usize, func.params.len); let i = s;
        while (i < e && i < _.hir.params.len) : (i += 1) {
            switch (_.bound.initialized_binding(_.hir.params[i].pat)) {
                .Symbol sym => { if (sym == symbol) return true; }
                else => {},
            }
        }
        return false;
    }
    fn is_one_in_activation(symbol: SymbolId, declaring: FnId): bool {
        const k = _.bound.binding_kind(symbol); if (k == .Var || k == .Parameter) return true;
        return declaring < _.bound.fns.len && _.bound.symbol_scope(symbol) == _.bound.fns[declaring].scope;
    }
    fn environment_around(symbol: SymbolId): EnvironmentId? {
        return switch (_.bound.code_unit(_.bound.symbol_scope(symbol))) {
            .File => 0,
            .Function declaring => {
                let i = _.activations.items.len;
                while (i > 0) { i -= 1; if (_.activations.items[i].function == declaring) return _.activations.items[i].environment; }
                return null;
            }
            .FieldInitializer => null,
        };
    }
    fn function_declared_as(symbol: SymbolId): FnId? {
        if (symbol >= _.bound.symbols.len) return null; const info = _.bound.symbols[symbol];
        if (info.decls.len == 1 && !info.has_stores && !info.stored_by_block_fn) {
            return switch (info.decls[0]) { .FnDecl f => f, .Other => null };
        }
        return null;
    }
    fn read(*_, identifier: ExprId, name: Atom): Value! {
        switch (_.bound.binding(identifier)) {
            .Symbol symbol => {
                if (std.mem.eql(u8, _.atoms.bytes(name), "arguments")) return Value{ Unknown: {} };
                if (f := _.function_declared_as(symbol)) {
                    const env = _.environment_around(symbol); if (env == null) return Value{ Unknown: {} };
                    if (env.? == 0) push_unique_u32(*_.named, name)?; return Value{ Function: FnValue{ function: f, environment: env.? } };
                }
                const act = _.activation_of(symbol); if (act == null) return Value{ Unknown: {} };
                const is_own = act.? + 1 == _.activations.items.len; const declaring = _.activations.items[act.?].function;
                if (!is_own && !_.is_one_in_activation(symbol, declaring)) return Value{ Unknown: {} }; if (v := _.activations.items[act.?].get(_.allocator, symbol)?) return v;
                if (_.bound.binding_kind(symbol) == .Var) return Value{ Undefined: {} }; return Value{ Unknown: {} };
            }
            .Free => {
                const bytes = _.atoms.bytes(name); if (std.mem.eql(u8, bytes, "undefined")) return Value{ Undefined: {} };
                if (std.mem.eql(u8, bytes, "NaN")) return Value{ Number: std.math.nan(f64) }; if (std.mem.eql(u8, bytes, "Infinity")) return Value{ Number: std.math.inf(f64) };
                if (std.mem.eql(u8, bytes, "Object")) return Value{ Global: .Object }; if (std.mem.eql(u8, bytes, "Array")) return Value{ Global: .Array };
                if (std.mem.eql(u8, bytes, "String")) return Value{ Global: .String }; if (std.mem.eql(u8, bytes, "RegExp")) return Value{ Global: .RegExp };
                return Value{ Unknown: {} };
            }
            .Arguments, .CommonJs => return Value{ Unknown: {} },
        }
    }
    fn assign(*_, symbol: SymbolId, move raw_value: Value)! {
        let value = without_pattern(move raw_value); if (_.identifiers.is_captured(symbol)) _.lose(value);
        if (act := _.activation_of(symbol)) {
            _.activations.items[act].put(symbol, move value)?;
        } else { _.lose(value); value.~init(); }
    }
    fn lose(*_, value: Value) {
        switch (value) {
            .Object id => {
                if (id >= _.objects.items.len || _.objects.items[id].is_open) return; _.objects.items[id].is_open = true;
                let elems = _.objects.items[id].elements; _.objects.items[id].elements = std.array_list.Managed(Value).init(_.allocator);
                defer { for (*e of elems.items) e.~init(); elems.deinit(); }
                let props = _.objects.items[id].properties; _.objects.items[id].properties = std.array_list.Managed(ObjectProp).init(_.allocator);
                defer { for (*p of props.items) p.~init(); props.deinit(); }
                for (e of elems.items) _.lose(e); for (p of props.items) _.lose(p.value);
            }
            .Function fv => { const start = start_of_code(_.hir, fv.function); const end = end_of_body(_.hir, fv.function) ?? start; _.lose_callbacks(start, end); _.lose_names(start, end); }
            else => {},
        }
    }
    fn lose_callbacks(*_, start: u32, end: u32) {
        const limit = @max(end, start + 1); const cbs = _.identifiers.callbacks.items;
        let i: usize = 0;
        while (i < cbs.len && cbs[i].pos < start) : (i += 1) {}
        while (i < cbs.len && cbs[i].pos < limit) : (i += 1) {
            for (act of _.activations.items) {
                if (act.function == cbs[i].declaring) { _.has_lost_callback = true; return; }
            }
        }
    }
    fn convert(*_, value: Value) {
        const id = switch (value) { .Object i => i, else => return }; if (id >= _.objects.items.len) return;
        let has_hook = false;
        for (p of _.objects.items[id].properties.items) {
            if (std.mem.eql(u8, p.key.items, "toString") || std.mem.eql(u8, p.key.items, "valueOf")) { has_hook = true; break; }
        }
        if (!has_hook) {
            for (e of _.objects.items[id].elements.items) {
                switch (e) { .Object => { has_hook = true; break; }, else => {} }
            }
        }
        if (has_hook) _.lose(value);
    }
    fn to_key(*_, value: Value): std.array_list.Managed(u8)? { _.convert(value); return value.to_text(_.allocator); }
    fn create(*_, move obj_val: Object): Value?! {
        if (!_.pay(obj_val.size() + 1)) return null; _.objects.append(obj_val)?;
        return Value{ Object: _.objects.items.len - 1 };
    }
    fn elements_of(value: Value): std.array_list.Managed(Value)?! {
        const id = switch (value) { .Object i => i, else => return null }; if (id >= _.objects.items.len) return null;
        if (_.objects.items[id].kind != .Array || _.objects.items[id].is_open) return null; let out = std.array_list.Managed(Value).init(_.allocator);
        errdefer { for (*e of out.items) e.~init(); out.deinit(); }
        for (e of _.objects.items[id].elements.items) { out.append(Value.clone_from(_.allocator, e)?)?; }
        return out;
    }
    fn lose_names(*_, start: u32, end: u32) {
        const named = range_of_exprs(_.identifiers.identifiers.items, start, end); const penalty: u32 = @intCast(named.len / 4);
        _.steps = if (_.steps > penalty) _.steps - penalty else 0;
        for (entry of named) {
            const sym = switch (_.bound.binding(entry.id)) { .Symbol s => s, else => continue }; const act = _.activation_of(sym);
            if (act == null) continue;
            if (v := _.activations.items[act.?].get(_.allocator, sym) catch null) {
                let val = v; defer val.~init();
                switch (val) { .Object => _.lose(val), else => {} }
            }
            if (_.bound.is_store_target(entry.id)) {
                _.activations.items[act.?].put(sym, Value{ Unknown: {} }) catch {};
            }
        }
        const names = _.identifiers.names.items; let first: usize = 0;
        while (first < names.len && names[first].pos < start) : (first += 1) {}
        let i = first;
        while (i < names.len && names[i].pos < end) : (i += 1) {
            switch (_.bound.initialized_binding(names[i].id)) {
                .Symbol sym => {
                    if (act := _.activation_of(sym)) {
                        _.activations.items[act].put(sym, Value{ Unknown: {} }) catch {};
                    }
                }
                else => {},
            }
        }
    }
    fn skip(*_, raw_start: u32, end: u32): bool {
        const start = _.identifiers.decorated_start(raw_start); if (_.holds_eval(start, end)) return false;
        if (!_.pay(1)) return false; if (_.activations.items.len == 0) return false;
        const current = _.activations.items[_.activations.items.len - 1].function; const is_outermost = _.activations.items.len == 1;
        for (j of range_of_stmts(_.identifiers.jumps.items, start, end)) {
            if (j.owner.eql(Owner{ Function: current }) && j.id < _.hir.stmts.len) {
                const leaves = switch (_.hir.stmts[j.id].kind) { .Return => !is_outermost, else => _.loops > 0, }; if (leaves) return false;
            }
        }
        _.lose_callbacks(start, end); _.lose_names(start, end);
        return true;
    }
    fn skip_statement(*_, stmt_id: StmtId): Flow? {
        if (stmt_id >= _.hir.stmts.len) return Flow{ Next: {} }; const st = _.hir.stmts[stmt_id];
        if (!_.skip(@min(st.start, st.loc.pos), st.loc.end)) return null; return Flow{ Next: {} };
    }
    fn skip_expression(*_, expr_id: ExprId): Value? {
        if (expr_id >= _.hir.exprs.len) return Value{ Unknown: {} }; const ex = _.hir.exprs[expr_id];
        if (!_.skip(ex.pos, ex.end)) return null; return Value{ Unknown: {} };
    }
    fn statements(*_, list: IdSpan): Flow?! {
        for (stmt of _.hir.ids(list)) {
            let fl = _.statement(stmt)?; if (fl == null) return null;
            switch (fl.?) {
                .Next => {},
                else => return fl,
            }
        }
        return Flow{ Next: {} };
    }
    fn statement(*_, stmt_id: StmtId): Flow?! {
        if (stmt_id == STMT_ID_NONE) return Flow{ Next: {} }; if (!_.pay(1)) return null;
        _.depth += 1; const flow = if (_.depth < MAX_DEPTH) _.statement_of_kind(stmt_id)? else null;
        _.depth -= 1; return flow;
    }
    fn statement_of_kind(*_, stmt_id: StmtId): Flow?! {
        if (stmt_id >= _.hir.stmts.len) return Flow{ Next: {} };
        switch (_.hir.stmts[stmt_id].kind) {
            .Empty, .Debugger, .Fn => return Flow{ Next: {} },
            .Expr expr => {
                let v = _.expression(expr)?; if (v == null) return null;
                defer v.?.~init(); _.lose_functions(v.?);
                return Flow{ Next: {} };
            }
            .Var decls => {
                const s = @as(usize, decls.start); const e = s + @as(usize, decls.len);
                let i = s;
                while (i < e && i < _.hir.var_decls.len) : (i += 1) {
                    const decl = _.hir.var_decls[i]; let val: Value = Value{ Undefined: {} };
                    if (decl.init_expr != EXPR_ID_NONE) {
                        const v = _.expression(decl.init_expr)?; if (v == null) return null;
                        val = v.?;
                    } else if (decl.kind == .Var) { continue; }
                    if (!_.bind(decl.pat, move val)?) return null;
                }
                return Flow{ Next: {} };
            }
            .Block list => return _.statements(list)?,
            .If info => {
                let cond = _.expression(info.test_expr)?; if (cond == null) return null;
                const b = cond.?.to_boolean(); cond.?.~init();
                if (b != null) { return if (b.?) _.statement(info.yes)? else _.statement(info.no)?; }
                if (_.skip_statement(info.yes) == null) return null; return if (info.no != STMT_ID_NONE) _.skip_statement(info.no) else Flow{ Next: {} };
            }
            .Return expr => {
                if (expr != EXPR_ID_NONE) {
                    const v = _.expression(expr)?; if (v == null) return null;
                    return Flow{ Return: v.? };
                }
                return Flow{ Return: Value{ Undefined: {} } };
            }
            .Break label => {
                if (label == ATOM_NONE && _.loops > 0) return Flow{ Break: {} }; return _.skip_statement(stmt_id);
            }
            .Continue label => {
                if (label == ATOM_NONE && _.loops > 0) return Flow{ Continue: {} }; return _.skip_statement(stmt_id);
            }
            .For, .ForIn, .While, .DoWhile => return _.repetition(stmt_id)?,
            .ForOf info => { if (!info.is_await) return _.repetition(stmt_id)?; return _.skip_statement(stmt_id); }
            .Other => return _.skip_statement(stmt_id),
        }
    }
    fn repetition(*_, stmt_id: StmtId): Flow?! {
        const st = _.hir.stmts[stmt_id]; if (_.holds_eval(st.loc.pos, st.loc.end)) return _.follow_repetition(stmt_id)?;
        let total_size: usize = _.objects.items.len; for (o of _.objects.items) total_size += o.size();
        if (!_.pay(total_size / 8)) return null; let saved_vars = std.array_list.Managed(std.array_list.Managed(VarEntry)).init(_.allocator);
        defer {
            for (*vl of saved_vars.items) { for (*e of vl.items) e.~init(); vl.deinit(); }
            saved_vars.deinit();
        }
        for (act of _.activations.items) { saved_vars.append(Activation.clone_vars(_.allocator, act)?)?; }
        let saved_objects = std.array_list.Managed(Object).init(_.allocator);
        defer { for (*o of saved_objects.items) o.~init(); saved_objects.deinit(); }
        for (o of _.objects.items) { saved_objects.append(Object.clone_from(_.allocator, o)?)?; }
        const count = _.activations.items.len; const loops = _.loops;
        const depth = _.depth; const all = _.steps;
        _.steps = @min(all, MAX_STEPS_OF_STATEMENT); const given = _.steps;
        const followed = _.follow_repetition(stmt_id)?; _.steps = all - (given - _.steps);
        if (followed != null) return followed;
        while (_.activations.items.len > count) { let popped = _.activations.pop().?; popped.~init(); }
        let i: usize = 0;
        while (i < count) : (i += 1) {
            for (*e of _.activations.items[i].variables.items) e.~init(); _.activations.items[i].variables.deinit();
            _.activations.items[i].variables = saved_vars.items[i]; saved_vars.items[i] = std.array_list.Managed(VarEntry).init(_.allocator);
        }
        for (*o of _.objects.items) o.~init(); _.objects.deinit();
        _.objects = saved_objects; saved_objects = std.array_list.Managed(Object).init(_.allocator);
        _.loops = loops; _.depth = depth;
        return _.skip_statement(stmt_id);
    }
    fn follow_repetition(*_, stmt_id: StmtId): Flow?! {
        _.loops += 1; let flow: Flow? = null;
        switch (_.hir.stmts[stmt_id].kind) {
            .For info => {
                let init_fl = _.statement(info.init)?;
                if (init_fl != null) { init_fl.?.~init(); flow = _.repeat(info.test_expr, info.body, info.update, true)?; }
            }
            .While info => flow = _.repeat(info.test_expr, info.body, EXPR_ID_NONE, true)?,
            .DoWhile info => flow = _.repeat(info.test_expr, info.body, EXPR_ID_NONE, false)?,
            .ForOf info => {
                let iterated = _.expression(info.expr)?;
                if (iterated != null) {
                    defer iterated.?.~init();
                    switch (iterated.?) {
                        .Object id => {
                            let idx: usize = 0;
                            while (true) {
                                if (id >= _.objects.items.len || _.objects.items[id].is_open || _.objects.items[id].kind != .Array) { flow = null; break; }
                                if (idx >= _.objects.items[id].elements.items.len) {
                                    flow = Flow{ Next: {} }; break;
                                }
                                let val = Value.clone_from(_.allocator, _.objects.items[id].elements.items[idx])?; idx += 1;
                                let step = _.iteration(info.left, move val, info.body)?;
                                if (step == null) { flow = null; break; }
                                switch (step.?) {
                                    .Next, .Continue => {},
                                    .Break => { flow = Flow{ Next: {} }; break; }
                                    .Return => { flow = step; break; }
                                }
                            }
                        }
                        else => flow = null,
                    }
                }
            }
            .ForIn info => {
                if (info.left < _.hir.stmts.len) {
                    switch (_.hir.stmts[info.left].kind) {
                        .Var => {
                            let lf = _.statement(info.left)?;
                            if (lf == null) { _.loops -= 1; return null; }
                            lf.?.~init();
                        }
                        else => {},
                    }
                }
                let iterated = _.expression(info.expr)?;
                if (iterated != null) {
                    defer iterated.?.~init();
                    switch (iterated.?) {
                        .Object id => {
                            if (id < _.objects.items.len && _.objects.items[id].kind != .Array) {
                                let keys_opt = _.objects.items[id].keys(_.allocator);
                                if (keys_opt != null) {
                                    defer { for (*k of keys_opt.?.items) k.deinit(); keys_opt.?.deinit(); }
                                    let cur_flow: Flow = Flow{ Next: {} }; let ok = true;
                                    for (k of keys_opt.?.items) {
                                        if (!_.pay(keys_opt.?.items.len)) { ok = false; break; }
                                        let kval = Value.from_bytes(_.allocator, k.items)?; let step = _.iteration(info.left, move kval, info.body)?;
                                        if (step == null) { ok = false; break; }
                                        switch (step.?) {
                                            .Next, .Continue => {},
                                            .Break => break,
                                            .Return => { cur_flow = step.?; break; }
                                        }
                                        let after = _.objects.items[id].keys(_.allocator);
                                        if (after == null) { ok = false; break; }
                                        let same = after.?.items.len == keys_opt.?.items.len;
                                        if (same) {
                                            let ki: usize = 0;
                                            while (ki < after.?.items.len) : (ki += 1) {
                                                if (!std.mem.eql(u8, after.?.items[ki].items, keys_opt.?.items[ki].items)) { same = false; break; }
                                            }
                                        }
                                        for (*ak of after.?.items) ak.deinit(); after.?.deinit();
                                        if (!same) { ok = false; break; }
                                    }
                                    if (ok) { flow = cur_flow; } else { cur_flow.~init(); flow = null; }
                                }
                            }
                        }
                        else => flow = null,
                    }
                }
            }
            else => flow = null,
        }
        _.loops -= 1; return flow;
    }
    fn iteration(*_, left: StmtId, move value: Value, body: StmtId): Flow?! {
        if (!_.pay(1) || left >= _.hir.stmts.len) return null; let pat_opt: PatId? = null;
        switch (_.hir.stmts[left].kind) {
            .Var decls => { if (decls.len == 0 || decls.start >= _.hir.var_decls.len) return null; pat_opt = _.hir.var_decls[decls.start].pat; }
            .Expr target => { let copy = Value.clone_from(_.allocator, value)?; if (!_.store(target, move copy)?) return null; return _.statement(body)?; }
            else => return null,
        }
        if (!_.bind(pat_opt.?, move value)?) return null; return _.statement(body)?;
    }
    fn repeat(*_, test_expr: ExprId, body: StmtId, update: ExprId, tests_first: bool): Flow?! {
        let is_tested = tests_first;
        while (true) {
            if (!_.pay(1)) return null; const do_test = is_tested;
            is_tested = true;
            if (do_test && test_expr != EXPR_ID_NONE) {
                let tv = _.expression(test_expr)?; if (tv == null) return null;
                const b = tv.?.to_boolean(); tv.?.~init();
                if (b == null) return null; if (!b.?) return Flow{ Next: {} };
            }
            let step = _.statement(body)?; if (step == null) return null;
            switch (step.?) {
                .Next, .Continue => {},
                .Break => return Flow{ Next: {} },
                .Return => return step,
            }
            if (update != EXPR_ID_NONE) { let uv = _.expression(update)?; if (uv == null) return null; uv.?.~init(); }
        }
    }
    fn bind(*_, pat: PatId, move value: Value): bool! {
        if (pat >= _.hir.pats.len) return false; const is_ident = switch (_.hir.pats[pat].kind) { .Ident => true, .Other => false };
        if (!is_ident) { _.lose(value); return _.skip(_.hir.pats[pat].pos, _.hir.pats[pat].end); }
        const sym_opt: SymbolId? = switch (_.bound.initialized_binding(pat)) { .Symbol s => s, else => null };
        if (sym_opt == null) { _.lose(value); return true; }
        _.assign(sym_opt.?, move value)?; return true;
    }
    fn expression(*_, expr_id: ExprId): Value?! {
        if (!_.pay(1)) return null; _.depth += 1;
        const val = if (_.depth < MAX_DEPTH) _.expression_of_kind(_.hir.skip_type_assertions(expr_id))? else null; _.depth -= 1;
        return val;
    }
    fn string_val(*_, move text: std.array_list.Managed(u8)): Value? {
        if (!_.pay(text.items.len / 16 + 1)) return null; if (!is_ascii_slice(text.items)) return Value{ Unknown: {} };
        return Value{ String: text };
    }
    fn expression_of_kind(*_, expr_id: ExprId): Value?! {
        if (expr_id >= _.hir.exprs.len) return Value{ Unknown: {} };
        switch (_.hir.exprs[expr_id].kind) {
            .Ident name => return _.read(expr_id, name)?,
            .Null => return Value{ Null: {} },
            .True => return Value{ Boolean: true },
            .False => return Value{ Boolean: false },
            .Number idx => {
                const n = if (idx < _.hir.numbers.len) _.hir.numbers[idx] else 0.0; return Value{ Number: n };
            }
            .String text => return Value.from_bytes(_.allocator, _.atoms.bytes(text))?,
            .Regex r => {
                if (pat := parse_pattern(_.allocator, _.atoms.bytes(r.pattern), _.atoms.bytes(r.flags))) {
                    return Value{ Pattern: pat };
                }
                return Value{ Unknown: {} };
            }
            .Template exprs => {
                const texts = _.hir.ids(_.hir.template_texts(exprs)); let joined = std.array_list.Managed(u8).init(_.allocator);
                errdefer joined.deinit(); let is_known = true;
                let ti: usize = 0;
                if (ti < texts.len) { joined.appendSlice(_.atoms.bytes(texts[ti]))?; ti += 1; }
                for (sub of _.hir.ids(exprs)) {
                    let v = _.expression(sub)?;
                    if (v == null) { joined.deinit(); return null; }
                    defer v.?.~init();
                    if (k := _.to_key(v.?)) {
                        defer k.deinit(); joined.appendSlice(k.items)?;
                    } else { is_known = false; }
                    if (ti < texts.len) { joined.appendSlice(_.atoms.bytes(texts[ti]))?; ti += 1; }
                }
                if (!is_known) {
                    joined.deinit(); return Value{ Unknown: {} };
                }
                return _.string_val(move joined);
            }
            .Array list => return _.array(list)?,
            .Object => return _.object(expr_id)?,
            .Fn f => {
                if (_.activations.items.len == 0) return null;
                return Value{ Function: FnValue{ function: f, environment: _.activations.items[_.activations.items.len - 1].environment } };
            }
            .Dot d => {
                if (d.chain != .No) return _.skip_expression(expr_id); let obj = _.expression(d.obj)?;
                if (obj == null) return null; defer obj.?.~init();
                return _.property(obj.?, _.atoms.bytes(d.name))?;
            }
            .Index idx => {
                if (idx.chain != .No) return _.skip_expression(expr_id); let obj = _.expression(idx.obj)?;
                if (obj == null) return null; defer obj.?.~init();
                let key_v = _.expression(idx.index)?; if (key_v == null) return null;
                defer key_v.?.~init();
                if (k := _.to_key(key_v.?)) { defer k.deinit(); return _.property(obj.?, k.items)?; }
                return _.unknown_property(obj.?);
            }
            .Call call_id => {
                if (call_id >= _.hir.calls.len) return Value{ Unknown: {} }; const v = _.call(expr_id, call_id, _.hir.calls[call_id])?;
                if (v == null) return null; _.forget_effects_of_removable_call(expr_id, call_id);
                return v;
            }
            .New call_id => {
                if (call_id >= _.hir.calls.len) return Value{ Unknown: {} }; let callee = _.expression(_.hir.calls[call_id].callee)?;
                if (callee == null) return null; defer callee.?.~init();
                let args = _.arguments(_.hir.written_args(call_id))?; if (args == null) return null;
                defer {
                    if (args.? != null) { for (*a of args.?.?.items) a.~init(); args.?.?.deinit(); }
                }
                let val: Value = Value{ Unknown: {} }; const is_regexp = switch (callee.?) { .Global g => g == .RegExp, else => false };
                if (args.? != null) { for (a of args.?.?.items) _.lose(a); if (is_regexp) val = create_pattern(_.allocator, args.?.?.items); }
                _.forget_effects_of_removable_call(expr_id, call_id); return val;
            }
            .Unary u => {
                const is_upd = u.op == .PreInc || u.op == .PreDec || u.op == .PostInc || u.op == .PostDec;
                if (is_upd && !_.is_variable(u.operand)) return _.skip_expression(expr_id); return _.unary(u.op, u.operand)?;
            }
            .Binary b => return _.binary(b.op, b.left, b.right)?,
            .Assign a => { if (a.op != null && !_.is_variable(a.target)) return _.skip_expression(expr_id); return _.assignment(a.op, a.target, a.value)?; }
            .Cond c => {
                const br = _.hir.branches(c.branches_idx); let tv = _.expression(c.test_expr)?;
                if (tv == null) return null; const b = tv.?.to_boolean();
                tv.?.~init(); if (b != null) return if (b.?) _.expression(br.yes)? else _.expression(br.no)?;
                let y = _.skip_expression(br.yes); if (y == null) return null;
                y.?.~init(); return _.skip_expression(br.no);
            }
            .Missing, .This, .Super, .BigInt, .PrivateIdentifier, .ImportMeta, .NewTarget => return Value{ Unknown: {} },
            else => return _.skip_expression(expr_id),
        }
    }
    fn array(*_, list: IdSpan): Value?! {
        let elements = std.array_list.Managed(Value).init(_.allocator);
        errdefer { for (*e of elements.items) e.~init(); elements.deinit(); }
        let is_known = true;
        for (elem of _.hir.ids(list)) {
            if (elem >= _.hir.exprs.len) { is_known = false; continue; }
            switch (_.hir.exprs[elem].kind) {
                .Spread operand => {
                    let v = _.expression(operand)?;
                    if (v == null) { for (*e of elements.items) e.~init(); elements.deinit(); return null; }
                    defer v.?.~init();
                    if (more := _.elements_of(v.?)?) {
                        defer more.deinit(); for (m of more.items) elements.append(m)?;
                    } else { is_known = false; }
                }
                .Missing => is_known = false,
                else => {
                    let v = _.expression(elem)?;
                    if (v == null) { for (*e of elements.items) e.~init(); elements.deinit(); return null; }
                    elements.append(without_pattern(move v.?))?;
                }
            }
        }
        const arr = _.create(Object.init_array(_.allocator, move elements))?; if (arr == null) return null;
        if (!is_known) _.lose(arr.?); return arr;
    }
    fn object(*_, expr_id: ExprId): Value?! {
        const props = switch (_.hir.exprs[expr_id].kind) { .Object p => p, else => return null }; let obj = Object.init_plain(_.allocator);
        errdefer obj.~init(); let is_known = true;
        const s = @as(usize, props.start); const e = s + @as(usize, props.len);
        let i = s;
        while (i < e && i < _.hir.props.len) : (i += 1) {
            const prop = _.hir.props[i]; let key: std.array_list.Managed(u8)? = null;
            switch (prop.key) {
                .Name name => { let kb = std.array_list.Managed(u8).init(_.allocator); kb.appendSlice(_.atoms.bytes(name))?; key = kb; }
                .Computed kexpr => {
                    let kv = _.expression(kexpr)?;
                    if (kv == null) { obj.~init(); return null; }
                    defer kv.?.~init(); key = _.to_key(kv.?);
                }
                .None, .Private => key = null,
            }
            defer { if (key != null) key.?.deinit(); }
            let val = _.expression(prop.value)?;
            if (val == null) { obj.~init(); return null; }
            let clean = without_pattern(move val.?); const ok_kind = prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method;
            if (ok_kind && key != null && !std.mem.eql(u8, key.?.items, "__proto__")) {
                obj.set(_.allocator, key.?.items, move clean)?;
            } else { _.lose(clean); clean.~init(); is_known = false; }
        }
        const created = _.create(move obj)?; if (created == null) return null;
        if (!is_known) _.lose(created.?); return created;
    }
    fn unknown_property(*_, obj_val: Value): Value {
        switch (obj_val) {
            .Object id => {
                if (id < _.objects.items.len) {
                    if (_.objects.items[id].kind == .Array) {
                        _.lose(obj_val);
                    } else { for (p of _.objects.items[id].properties.items) _.lose(p.value); }
                }
            }
            else => {},
        }
        return Value{ Unknown: {} };
    }
    fn property(*_, obj_val: Value, key: []const u8): Value! {
        switch (obj_val) {
            .Object id => {
                if (id >= _.objects.items.len) return Value{ Unknown: {} };
                if (_.objects.items[id].kind == .Array && !std.mem.eql(u8, key, "length") && Object.index_of_key(key) == null) { return _.unknown_property(obj_val); }
                return _.objects.items[id].get(_.allocator, key)?;
            }
            .String text => {
                if (!is_ascii_slice(text.items)) return Value{ Unknown: {} }; if (std.mem.eql(u8, key, "length")) return Value{ Number: @floatFromInt(text.items.len) };
                if (idx := Object.index_of_key(key)) { if (idx < text.items.len) return Value.from_bytes(_.allocator, text.items[idx..idx + 1])?; }
                return Value{ Unknown: {} };
            }
            else => return Value{ Unknown: {} },
        }
    }
    fn unary(*_, op: UnOp, operand: ExprId): Value?! {
        if (op == .PreInc || op == .PreDec || op == .PostInc || op == .PostDec) {
            let before = _.expression(operand)?; if (before == null) return null;
            defer before.?.~init(); _.convert(before.?);
            const step: f64 = if (op == .PreInc || op == .PostInc) 1.0 else -1.0;
            let after: Value = if (n := before.?.as_number()) Value{ Number: n + step } else Value{ Unknown: {} }; let stored = Value.clone_from(_.allocator, after)?;
            if (!_.store(operand, move stored)?) { after.~init(); return null; }
            if (!after.is_known()) return after; if (op == .PreInc || op == .PreDec) return after;
            after.~init(); return Value.clone_from(_.allocator, before.?)?;
        }
        if (op == .Delete) return _.skip_expression(operand); let value = _.expression(operand)?;
        if (value == null) return null; defer value.?.~init();
        if (op != .Not && op != .Void && op != .Typeof) _.convert(value.?);
        return switch (op) {
            .Not => if (b := value.?.to_boolean()) Value{ Boolean: !b } else Value{ Unknown: {} },
            .Minus => if (n := value.?.as_number()) Value{ Number: -n } else Value{ Unknown: {} },
            .Plus => if (n := value.?.as_number()) Value{ Number: n } else Value{ Unknown: {} },
            .Void => Value{ Undefined: {} },
            .Typeof => switch (value.?) {
                .Unknown => Value{ Unknown: {} },
                .Undefined => Value.from_bytes(_.allocator, "undefined")?,
                .Boolean => Value.from_bytes(_.allocator, "boolean")?,
                .Number => Value.from_bytes(_.allocator, "number")?,
                .String => Value.from_bytes(_.allocator, "string")?,
                .Function, .Evaluated, .Global => Value.from_bytes(_.allocator, "function")?,
                .Null, .Object, .Pattern, .Matcher, .Path, .Contents, .Prototype => Value.from_bytes(_.allocator, "object")?,
            },
            else => Value{ Unknown: {} },
        };
    }
    fn binary(*_, op: BinOp, left_expr: ExprId, right_expr: ExprId): Value?! {
        if (op == .Comma) { let l = _.expression(left_expr)?; if (l == null) return null; l.?.~init(); return _.expression(right_expr)?; }
        if (op == .And || op == .Or || op == .Nullish) {
            let value = _.expression(left_expr)?; if (value == null) return null;
            const goes_on: bool? = switch (op) {
                .And => value.?.to_boolean(),
                .Or => if (b := value.?.to_boolean()) !b else null,
                else => if (value.?.is_known()) switch (value.?) { .Undefined, .Null => true, else => false } else null,
            };
            if (g := goes_on) {
                if (g) { value.?.~init(); return _.expression(right_expr)?; }
                return value;
            }
            value.?.~init(); return _.skip_expression(right_expr);
        }
        let left = _.expression(left_expr)?; if (left == null) return null;
        defer left.?.~init(); let right = _.expression(right_expr)?;
        if (right == null) return null; defer right.?.~init();
        return _.combine(op, left.?, right.?)?;
    }
    fn combine(*_, op: BinOp, left: Value, right: Value): Value?! {
        if (ln := left.as_number()) {
            if (rn := right.as_number()) {
                return switch (op) {
                    .Add => Value{ Number: ln + rn },
                    .Sub => Value{ Number: ln - rn },
                    .Mul => Value{ Number: ln * rn },
                    .Div => Value{ Number: ln / rn },
                    .Rem => Value{ Number: @rem(ln, rn) },
                    .Lt => Value{ Boolean: ln < rn },
                    .Le => Value{ Boolean: ln <= rn },
                    .Gt => Value{ Boolean: ln > rn },
                    .Ge => Value{ Boolean: ln >= rn },
                    .EqEq, .EqEqEq => Value{ Boolean: ln == rn },
                    .NotEq, .NotEqEq => Value{ Boolean: ln != rn },
                    else => Value{ Unknown: {} },
                };
            }
        }
        const both_obj = left.discriminant() == 6 && right.discriminant() == 6;
        if (op == .EqEqEq || op == .NotEqEq || ((op == .EqEq || op == .NotEq) && both_obj)) {
        } else if (op == .In) {
            _.convert(left);
        } else if (op == .Instanceof) {
            if (right.discriminant() != 9) _.lose(left);
        } else { _.convert(left); _.convert(right); }
        const left_created = left.discriminant() == 7 || left.discriminant() == 10; const right_created = right.discriminant() == 7 || right.discriminant() == 10;
        if (op == .Add && (left.discriminant() == 5 || right.discriminant() == 5)) {
            let lt = left.to_text(_.allocator); let rt = right.to_text(_.allocator);
            if (lt != null && rt != null) {
                defer lt.?.deinit(); defer rt.?.deinit();
                let joined = std.array_list.Managed(u8).init(_.allocator); errdefer joined.deinit();
                joined.appendSlice(lt.?.items)?; joined.appendSlice(rt.?.items)?;
                return _.string_val(move joined);
            }
            if (lt != null) lt.?.deinit(); if (rt != null) rt.?.deinit();
            return Value{ Unknown: {} };
        }
        if (op == .EqEqEq || (op == .EqEq && left.discriminant() == right.discriminant())) {
            if (left_created && right_created) return Value{ Unknown: {} }; return if (ans := left.is_identical(right)) Value{ Boolean: ans } else Value{ Unknown: {} };
        }
        if (op == .NotEqEq || (op == .NotEq && left.discriminant() == right.discriminant())) {
            if (left_created && right_created) return Value{ Unknown: {} }; return if (ans := left.is_identical(right)) Value{ Boolean: !ans } else Value{ Unknown: {} };
        }
        return Value{ Unknown: {} };
    }
    fn assignment(*_, op: BinOp?, target: ExprId, value_expr: ExprId): Value?! {
        let result: Value = Value{ Unknown: {} };
        if (op == null) {
            const clean = _.hir.skip_type_assertions(target);
            if (clean < _.hir.exprs.len) {
                switch (_.hir.exprs[clean].kind) {
                    .Dot d => {
                        if (d.chain == .No) {
                            let obj = _.expression(d.obj)?; if (obj == null) return null;
                            defer obj.?.~init(); let val = _.expression(value_expr)?;
                            if (val == null) return null; _.store_property(obj.?, _.atoms.bytes(d.name), val.?)?;
                            return val;
                        }
                    }
                    .Index idx => {
                        if (idx.chain == .No) {
                            let obj = _.expression(idx.obj)?; if (obj == null) return null;
                            defer obj.?.~init(); let kv = _.expression(idx.index)?;
                            if (kv == null) return null; defer kv.?.~init();
                            let val = _.expression(value_expr)?; if (val == null) return null;
                            let k = _.to_key(kv.?);
                            defer { if (k != null) k.?.deinit(); }
                            _.store_property(obj.?, if (k != null) k.?.items else null, val.?)?; return val;
                        }
                    }
                    else => {},
                }
            }
            const v = _.expression(value_expr)?; if (v == null) return null;
            result = v.?;
        } else if (op.? == .And || op.? == .Or || op.? == .Nullish) {
            let before = _.expression(target)?; if (before == null) return null;
            _.lose(before.?); before.?.~init();
            const v = _.skip_expression(value_expr); if (v == null) return null;
            result = v.?;
        } else {
            let before = _.expression(target)?; if (before == null) return null;
            defer before.?.~init(); let operand = _.expression(value_expr)?;
            if (operand == null) return null; defer operand.?.~init();
            const v = _.combine(op.?, before.?, operand.?)?; if (v == null) return null;
            result = v.?;
        }
        let stored = Value.clone_from(_.allocator, result)?;
        if (!_.store(target, move stored)?) { result.~init(); return null; }
        return result;
    }
    fn is_variable(target: ExprId): bool {
        const clean = _.hir.skip_type_assertions(target); return clean < _.hir.exprs.len && switch (_.hir.exprs[clean].kind) { .Ident => true, else => false };
    }
    fn store(*_, raw_target: ExprId, move value: Value): bool! {
        const target = _.hir.skip_type_assertions(raw_target); const is_ident = target < _.hir.exprs.len && switch (_.hir.exprs[target].kind) { .Ident => true, else => false };
        if (!is_ident) { _.lose(value); let sk = _.skip_expression(target); if (sk == null) return false; sk.?.~init(); return true; }
        const sym_opt: SymbolId? = switch (_.bound.binding(target)) { .Symbol s => s, else => null };
        if (sym_opt == null) { _.lose(value); return true; }
        _.assign(sym_opt.?, move value)?; return true;
    }
    fn store_property(*_, obj_val: Value, key: ([]const u8)?, value: Value)! {
        let clean = without_pattern(Value.clone_from(_.allocator, value)?); let obj_id: ObjectId? = null;
        switch (obj_val) {
            .Object id => {
                if (key != null && id < _.objects.items.len && !_.objects.items[id].is_open
                    && !std.mem.eql(u8, key.?, "__proto__") && !std.mem.eql(u8, key.?, "length"))
                { obj_id = id; }
            }
            else => {},
        }
        if (obj_id == null) { _.lose(obj_val); _.lose(clean); clean.~init(); return; }
        const id = obj_id.?; _.objects.items[id].set(_.allocator, key.?, move clean)?;
        if (_.objects.items[id].is_open) { _.objects.items[id].is_open = false; _.lose(obj_val); _.lose(value); }
    }
    fn forget_effects_of_removable_call(*_, expr_id: ExprId, call_id: CallId) {
        if (call_id >= _.hir.calls.len || expr_id >= _.hir.exprs.len) return; let all_pure = true;
        for (arg of _.hir.ids(_.hir.written_args(call_id))) {
            if (!_.has_no_effects(arg)) { all_pure = false; break; }
        }
        const is_removable = _.hir.calls[call_id].is_pure || (_.names_global(_.hir.calls[call_id].callee) && !all_pure);
        if (is_removable && !_.evals.contains_call(call_id)) { const ex = _.hir.exprs[expr_id]; _.lose_callbacks(ex.pos, ex.end); _.lose_names(ex.pos, ex.end); }
    }
    fn names_global(callee: ExprId): bool {
        let root = _.hir.skip_type_assertions(callee);
        while (root < _.hir.exprs.len) {
            switch (_.hir.exprs[root].kind) { .Dot d => root = _.hir.skip_type_assertions(d.obj), .Index idx => root = _.hir.skip_type_assertions(idx.obj), else => break, }
        }
        if (root >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[root].kind) {
            .Ident => switch (_.bound.binding(root)) { .Free => true, else => false },
            .ImportMeta => true,
            else => false,
        };
    }
    fn has_no_effects(expr_id: ExprId): bool {
        const clean = _.hir.skip_type_assertions(expr_id); if (clean >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[clean].kind) {
            .Ident, .Null, .True, .False, .Number, .String, .Regex, .Fn => true,
            .Template exprs => {
                for (it of _.hir.ids(exprs)) { if (!_.has_no_effects(it)) return false; }
                return true;
            }
            .Dot d => _.has_no_effects(d.obj),
            .Index idx => _.has_no_effects(idx.obj) && _.has_no_effects(idx.index),
            .Binary b => _.has_no_effects(b.left) && _.has_no_effects(b.right),
            else => false,
        };
    }
    fn lose_functions(*_, value: Value) {
        switch (value) { .Function => _.lose(value), else => {} }
    }
    fn arguments(*_, list: IdSpan): (std.array_list.Managed(Value)?)?! {
        let args = std.array_list.Managed(Value).init(_.allocator);
        errdefer { for (*a of args.items) a.~init(); args.deinit(); }
        let is_known = true;
        for (arg of _.hir.ids(list)) {
            if (arg < _.hir.exprs.len) {
                switch (_.hir.exprs[arg].kind) {
                    .Spread operand => {
                        let v = _.expression(operand)?;
                        if (v == null) { for (*a of args.items) a.~init(); args.deinit(); return null; }
                        defer v.?.~init();
                        if (elems := _.elements_of(v.?)?) {
                            if (!_.pay(elems.items.len)) { for (*e of elems.items) e.~init(); elems.deinit(); for (*a of args.items) a.~init(); args.deinit(); return null; }
                            for (e of elems.items) args.append(e)?; elems.deinit();
                        } else { _.lose(v.?); is_known = false; }
                        continue;
                    }
                    else => {},
                }
            }
            let v = _.expression(arg)?;
            if (v == null) { for (*a of args.items) a.~init(); args.deinit(); return null; }
            args.append(v.?)?;
        }
        if (!is_known) {
            for (*a of args.items) { _.lose(a.*); a.~init(); }
            args.deinit(); return @as(std.array_list.Managed(Value)?, null);
        }
        return @as(std.array_list.Managed(Value)?, args);
    }
    fn call(*_, expr_id: ExprId, call_id: CallId, site: CallNode): Value?! {
        const written = _.hir.written_args(call_id);
        if (_.evals.contains_call(call_id)) {
            let args_outer = _.arguments(written)?; if (args_outer == null || args_outer.? == null) return null;
            let args = args_outer.?.?;
            defer { for (*a of args.items) a.~init(); args.deinit(); }
            if (args.items.len == 0) return null;
            switch (args.items[0]) {
                .String text => {
                    let copy = std.array_list.Managed(u8).init(_.allocator); errdefer copy.deinit();
                    copy.appendSlice(text.items)?; _.found.append(FoundEval{ call: call_id, text: copy })?;
                    let i: usize = 1; while (i < args.items.len) : (i += 1) _.lose(args.items[i]);
                    return Value{ Unknown: {} };
                }
                else => return null,
            }
        }
        if (site.chain != .No) return _.skip_expression(expr_id); const callee = _.hir.skip_type_assertions(site.callee);
        let receiver: Value? = null; let name: std.array_list.Managed(u8)? = null;
        defer { if (receiver != null) receiver.?.~init(); if (name != null) name.?.deinit(); }
        if (callee < _.hir.exprs.len) {
            switch (_.hir.exprs[callee].kind) {
                .Dot d => {
                    if (d.chain == .No) {
                        receiver = _.expression(d.obj)?; if (receiver == null) return null;
                        let nb = std.array_list.Managed(u8).init(_.allocator); nb.appendSlice(_.atoms.bytes(d.name))?;
                        name = nb;
                    }
                }
                .Index idx => {
                    if (idx.chain == .No) {
                        receiver = _.expression(idx.obj)?; if (receiver == null) return null;
                        let kv = _.expression(idx.index)?; if (kv == null) return null;
                        defer kv.?.~init(); name = _.to_key(kv.?);
                    }
                }
                else => {},
            }
        }
        if (receiver != null) {
            const is_locked = name != null && is_locked_method(receiver.?, name.?.items);
            if (!is_locked) {
                if (name != null) {
                    let tmp = _.property(receiver.?, name.?.items)?; tmp.~init();
                } else { let tmp = _.unknown_property(receiver.?); tmp.~init(); }
            }
            let args_outer = _.arguments(written)?; if (args_outer == null) return null;
            defer {
                if (args_outer.? != null) { for (*a of args_outer.?.?.items) a.~init(); args_outer.?.?.deinit(); }
            }
            if (is_locked && args_outer.? != null) {
                if (res := _.call_method(receiver.?, name.?.items, args_outer.?.?.items)?) {
                    if (res != null) return res.?;
                } else { return null; }
            }
            _.lose(receiver.?);
            if (args_outer.? != null) { for (a of args_outer.?.?.items) _.lose(a); }
            return Value{ Unknown: {} };
        }
        let callee_val = _.expression(callee)?; if (callee_val == null) return null;
        defer callee_val.?.~init(); let args_outer = _.arguments(written)?;
        if (args_outer == null) return null;
        defer {
            if (args_outer.? != null) { for (*a of args_outer.?.?.items) a.~init(); args_outer.?.?.deinit(); }
        }
        if (args_outer.? != null) {
            switch (callee_val.?) {
                .Function fv => {
                    if (res := _.call_function(fv.function, fv.environment, args_outer.?.?.items)?) {
                        if (res != null) return res.?;
                    } else { return null; }
                }
                .Global g => {
                    if (g == .String && args_outer.?.?.items.len > 0) {
                        if (t := args_outer.?.?.items[0].to_text(_.allocator)) return Value{ String: t };
                    } else if (g == .RegExp) { for (a of args_outer.?.?.items) _.lose(a); return create_pattern(_.allocator, args_outer.?.?.items); }
                }
                else => {},
            }
            for (a of args_outer.?.?.items) _.lose(a);
        }
        return Value{ Unknown: {} };
    }
    fn call_function(*_, function: FnId, environment: EnvironmentId, args: []const Value): (Value?)?! {
        if (function >= _.hir.fns.len) return @as(Value?, null); const func = _.hir.fns[function];
        const flags = _.bound.function_flags(function); let finds_vars = environment == 0;
        let is_rec = false;
        for (act of _.activations.items) { if (act.environment == environment) finds_vars = true; if (act.function == function) is_rec = true; }
        let params_ok = true; const p_start = @as(usize, func.params.start);
        const p_end = p_start + @as(usize, func.params.len); let pi = p_start;
        while (pi < p_end && pi < _.hir.params.len) : (pi += 1) {
            const p = _.hir.params[pi]; const is_ident = p.pat < _.hir.pats.len && switch (_.hir.pats[p.pat].kind) { .Ident => true, else => false };
            if (!is_ident || p.default_expr != EXPR_ID_NONE || (p.flags & FLAG_REST) != 0) { params_ok = false; break; }
        }
        const is_followed = finds_vars && !is_rec
            && (func.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0
            && (flags & (FN_FLAG_USES_ARGUMENTS | FN_FLAG_HAS_DIRECT_EVAL)) == 0
            && params_ok;
        if (!is_followed) return @as(Value?, null); push_unique_u32(*_.called, function)?;
        if (!_.pay(4)) return null; _.depth += 4;
        if (_.depth >= MAX_DEPTH) return null; _.activate(function)?;
        const saved_loops = _.loops; _.loops = 0;
        let arg_i: usize = 0; pi = p_start;
        while (pi < p_end && pi < _.hir.params.len) : (pi += 1) {
            let val = if (arg_i < args.len) Value.clone_from(_.allocator, args[arg_i])? else Value{ Undefined: {} }; arg_i += 1;
            if (!_.bind(_.hir.params[pi].pat, move val)?) return null;
        }
        let result: Value = Value{ Undefined: {} };
        switch (func.body) {
            .None => return null,
            .Expr expr => { const v = _.expression(expr)?; if (v == null) return null; result = v.?; }
            .Block body => {
                let fl = _.statements(body)?; if (fl == null) return null;
                switch (fl.?) {
                    .Return v => result = Value.clone_from(_.allocator, v)?,
                    .Next => result = Value{ Undefined: {} },
                    .Break, .Continue => return null,
                }
            }
        }
        _.loops = saved_loops; let popped = _.activations.pop().?;
        popped.~init(); _.depth -= 4;
        return @as(Value?, result);
    }
    fn call_method(*_, receiver: Value, name: []const u8, args: []const Value): (Value?)?! {
        switch (receiver) {
            .String text => {
                let val: Value? = null;
                if (std.mem.eql(u8, name, "replace") || std.mem.eql(u8, name, "replaceAll")) {
                    const r = _.replace(text.items, std.mem.eql(u8, name, "replaceAll"), args)?; if (r == null) return null;
                    val = r.?;
                } else { val = call_string_method(_.allocator, text.items, name, args)?; }
                if (val != null) {
                    switch (val.?) {
                        .String given => {
                            if (!_.pay(given.items.len / 16 + 1)) { val.?.~init(); return null; }
                        }
                        else => {},
                    }
                }
                return val;
            }
            .Object id => {
                if (id < _.objects.items.len && _.objects.items[id].kind == .Array && !_.objects.items[id].is_open) { return _.call_array_method(id, name, args)?; }
                return @as(Value?, null);
            }
            else => return @as(Value?, null),
        }
    }
    fn replace(*_, text: []const u8, replaces_all: bool, args: []const Value): (Value?)?! {
        if (args.len != 2) return @as(Value?, null); let literal: []const u8 = "";
        let is_global = false;
        switch (args[0]) {
            .String lit => { if (lit.items.len == 0) return @as(Value?, null); literal = lit.items; is_global = replaces_all; }
            .Pattern pat => { if (!pat.is_global && replaces_all) return @as(Value?, null); literal = pat.literal.items; is_global = pat.is_global; }
            else => return @as(Value?, null),
        }
        let rep_text = args[1].to_text(_.allocator); if (rep_text == null) return @as(Value?, null);
        defer rep_text.?.deinit(); let expanded = expand_replacement(_.allocator, rep_text.?.items, literal);
        if (expanded == null) return @as(Value?, null); defer expanded.?.deinit();
        if (!_.pay(text.len / 16 + 1)) return null; let replaced = std.array_list.Managed(u8).init(_.allocator);
        errdefer replaced.deinit(); let start_pos: usize = 0;
        while (start_pos <= text.len) {
            const at = std.mem.indexOfPos(u8, text, start_pos, literal); if (at == null) break;
            replaced.appendSlice(text[start_pos..at.?])?; replaced.appendSlice(expanded.?.items)?;
            start_pos = at.? + literal.len; if (!is_global) break;
        }
        replaced.appendSlice(text[start_pos..])?; const s = _.string_val(move replaced);
        if (s == null) return null; return @as(Value?, s.?);
    }
    fn call_array_method(*_, id: ObjectId, name: []const u8, args: []const Value): (Value?)?! {
        let elements = std.array_list.Managed(Value).init(_.allocator);
        defer { for (*e of elements.items) e.~init(); elements.deinit(); }
        for (e of _.objects.items[id].elements.items) { elements.append(Value.clone_from(_.allocator, e)?)?; }
        if (!_.pay(elements.items.len + 1)) return null;
        if (std.mem.eql(u8, name, "push")) {
            for (a of args) { _.objects.items[id].elements.append(without_pattern(Value.clone_from(_.allocator, a)?))?; }
            return @as(Value?, Value{ Number: @floatFromInt(_.objects.items[id].elements.items.len) });
        }
        if (std.mem.eql(u8, name, "join")) {
            let sep: std.array_list.Managed(u8)? = null;
            if (args.len == 0) {
                let s = std.array_list.Managed(u8).init(_.allocator); s.append(',')?;
                sep = s;
            } else { sep = args[0].to_text(_.allocator); }
            if (sep == null) return @as(Value?, null); defer sep.?.deinit();
            let joined = std.array_list.Managed(u8).init(_.allocator); errdefer joined.deinit();
            let i: usize = 0;
            while (i < elements.items.len) : (i += 1) {
                const is_nullish = switch (elements.items[i]) { .Undefined, .Null => true, else => false };
                if (is_nullish) { joined.deinit(); return @as(Value?, null); }
                let t = elements.items[i].to_text(_.allocator);
                if (t == null) { joined.deinit(); return @as(Value?, null); }
                defer t.?.deinit(); if (i > 0) joined.appendSlice(sep.?.items)?;
                joined.appendSlice(t.?.items)?;
            }
            const sv = _.string_val(move joined); if (sv == null) return null;
            return @as(Value?, sv.?);
        }
        if (std.mem.eql(u8, name, "slice") && args.len == 0) {
            let copy = std.array_list.Managed(Value).init(_.allocator);
            errdefer { for (*e of copy.items) e.~init(); copy.deinit(); }
            for (e of elements.items) copy.append(Value.clone_from(_.allocator, e)?)?; const arr = _.create(Object.init_array(_.allocator, move copy))?;
            if (arr == null) return null; return @as(Value?, arr.?);
        }
        if (std.mem.eql(u8, name, "forEach") || std.mem.eql(u8, name, "map")) {
            if (args.len != 1) return @as(Value?, null); const fv = switch (args[0]) { .Function f => f, else => return @as(Value?, null) };
            let results = std.array_list.Managed(Value).init(_.allocator);
            errdefer { for (*r of results.items) r.~init(); results.deinit(); }
            let idx: usize = 0;
            while (idx < elements.items.len) : (idx += 1) {
                let cb_args: [3]Value = [
                    Value.clone_from(_.allocator, elements.items[idx])?,
                    Value{ Number: @floatFromInt(idx) },
                    Value{ Object: id },
                ];
                defer { for (*ca of cb_args) ca.~init(); }
                const call_res = _.call_function(fv.function, fv.environment, cb_args[0..3])?;
                if (call_res == null) { for (*r of results.items) r.~init(); results.deinit(); return null; }
                if (call_res.? == null) { for (*r of results.items) r.~init(); results.deinit(); return @as(Value?, null); }
                results.append(without_pattern(move call_res.?.?))?;
                if (_.objects.items[id].is_open || _.objects.items[id].elements.items.len != elements.items.len) { for (*r of results.items) r.~init(); results.deinit(); return null; }
                let k: usize = 0;
                while (k < elements.items.len) : (k += 1) {
                    if (!_.objects.items[id].elements.items[k].eql_exact(elements.items[k])) { for (*r of results.items) r.~init(); results.deinit(); return null; }
                }
            }
            if (!std.mem.eql(u8, name, "map")) {
                for (*r of results.items) r.~init(); results.deinit();
                return @as(Value?, Value{ Undefined: {} });
            }
            const arr = _.create(Object.init_array(_.allocator, move results))?; if (arr == null) return null;
            return @as(Value?, arr.?);
        }
        return @as(Value?, null);
    }
    ~init() {
        for (*a of _.activations.items) a.~init(); _.activations.deinit();
        for (*o of _.objects.items) o.~init(); _.objects.deinit();
        for (*f of _.found.items) f.~init(); _.found.deinit();
        _.called.deinit(); _.named.deinit();
    }
}
fn is_locked_method(receiver: Value, name: []const u8): bool {
    return switch (receiver) {
        .String => std.mem.eql(u8, name, "replace")
            || std.mem.eql(u8, name, "replaceAll")
            || std.mem.eql(u8, name, "trim")
            || std.mem.eql(u8, name, "toLowerCase")
            || std.mem.eql(u8, name, "toUpperCase")
            || std.mem.eql(u8, name, "concat")
            || std.mem.eql(u8, name, "slice")
            || std.mem.eql(u8, name, "substring"),
        else => std.mem.eql(u8, name, "push")
            || std.mem.eql(u8, name, "join")
            || std.mem.eql(u8, name, "slice")
            || std.mem.eql(u8, name, "forEach")
            || std.mem.eql(u8, name, "map"),
    };
}
fn without_pattern(move value: Value): Value {
    switch (value) {
        .Pattern => return Value{ Unknown: {} },
        else => return value,
    }
}
fn create_pattern(allocator: std.mem.Allocator, args: []const Value): Value {
    if (args.len == 0) return Value{ Unknown: {} }; const source = switch (args[0]) { .String s => s.items, else => return Value{ Unknown: {} } };
    let flags: []const u8 = "";
    if (args.len >= 2) {
        switch (args[1]) {
            .Undefined => flags = "",
            .String s => flags = s.items,
            else => return Value{ Unknown: {} },
        }
    }
    if (pat := parse_pattern(allocator, source, flags)) return Value{ Pattern: pat }; return Value{ Unknown: {} };
}
