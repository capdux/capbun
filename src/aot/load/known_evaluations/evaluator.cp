// Source: bun-v1.5.0 src/aot/load/known_evaluations/evaluator.rs | Eco: decouple

pub type Atom = u32; pub type CallId = u32; pub type ClassId = u32; pub type ExprId = u32;
pub type FnId = u32; pub type ImportId = u32; pub type PatId = u32; pub type StmtId = u32;
pub type ObjectId = usize; pub type EnvironmentId = usize;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const KNOWN_EMPTY: Atom = 1;
pub const KNOWN_DEFAULT: Atom = 2;
pub const KNOWN_REQUIRE: Atom = 3;
pub const KNOWN_EXPORTS: Atom = 4;
pub const KNOWN_MODULE: Atom = 5;
pub const KNOWN_ARGUMENTS: Atom = 6;

pub const ALLOWANCE: u32 = 1 << 18;
pub const TEXT_PER_SOURCE: usize = 8;
pub const MAX_DEPTH: u32 = 256;
pub const GLOBAL_ENVIRONMENT: EnvironmentId = 1;

pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const FLAG_REST: u32 = 1 << 2;
pub const FLAG_STATIC: u32 = 1 << 3;

pub enum Chain: u8 { No, Optional }
pub enum FnKind: u8 { Arrow, Decl, Expr, Method }
pub enum EvaluatingKind: u8 { DirectEval, IndirectEval, Function }
pub enum MemberKind: u8 { Constructor, Method, Field, Other }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum VarKind: u8 { Var, Let, Const }
pub enum UnOp: u8 { PreInc, PreDec, PostInc, PostDec, Not, Minus, Plus, Void, Typeof, BitNot }
pub enum BinOp: u8 {
    Add, Sub, Mul, Div, Rem, BitOr, BitAnd, BitXor, Lt, Le, Gt, Ge, EqEq, EqEqEq, NotEq, NotEqEq,
    Comma, And, Or, Nullish, Other,
}

pub enum Global: u8 {
    Object, ObjectPrototype, HasOwnProperty, Array, ArrayPrototype, Date, DatePrototype,
    Number, NumberPrototype, String, StringPrototype, RegExp, Url, UrlModule,
    Require, RequireResolve, ImportMeta, FileSystem, ReadFileSync, Path, PathDirname, PathJoin, FileUrlToPath,
    static fn of_module(specifier: []const u8): Global? {
        const stripped = if (std.mem.startsWith(u8, specifier, "node:")) specifier[5..] else specifier;
        if (std.mem.eql(u8, stripped, "fs")) return .FileSystem;
        if (std.mem.eql(u8, stripped, "path")) return .Path;
        if (std.mem.eql(u8, stripped, "url")) return .UrlModule;
        return null;
    }
    fn is_prototype_of_class(): bool {
        return switch (_) { .ArrayPrototype, .DatePrototype, .NumberPrototype, .StringPrototype => true, else => false };
    }
    fn is_function(): bool {
        const non_fn = switch (_) { .ObjectPrototype, .ImportMeta, .FileSystem, .Path, .UrlModule => true, else => false };
        return !non_fn && !_.is_prototype_of_class();
    }
    fn takes_properties(): bool {
        const is_cls = switch (_) { .Array, .Date, .Number, .String => true, else => false };
        return is_cls || _.is_prototype_of_class();
    }
    fn property(key: []const u8): Global? {
        switch (_) {
            .Object => { if (std.mem.eql(u8, key, "prototype")) return .ObjectPrototype; }
            .ObjectPrototype => { if (std.mem.eql(u8, key, "hasOwnProperty")) return .HasOwnProperty; }
            .Array => { if (std.mem.eql(u8, key, "prototype")) return .ArrayPrototype; }
            .Date => { if (std.mem.eql(u8, key, "prototype")) return .DatePrototype; }
            .Number => { if (std.mem.eql(u8, key, "prototype")) return .NumberPrototype; }
            .String => { if (std.mem.eql(u8, key, "prototype")) return .StringPrototype; }
            .ImportMeta => { if (std.mem.eql(u8, key, "require")) return .Require; }
            .Require => { if (std.mem.eql(u8, key, "resolve")) return .RequireResolve; }
            .FileSystem => {
                if (std.mem.eql(u8, key, "default")) return .FileSystem;
                if (std.mem.eql(u8, key, "readFileSync")) return .ReadFileSync;
            }
            .Path => {
                if (std.mem.eql(u8, key, "default") || std.mem.eql(u8, key, "posix")) return .Path;
                if (std.mem.eql(u8, key, "dirname")) return .PathDirname;
                if (std.mem.eql(u8, key, "join") || std.mem.eql(u8, key, "resolve")) return .PathJoin;
            }
            .UrlModule => {
                if (std.mem.eql(u8, key, "default")) return .UrlModule;
                if (std.mem.eql(u8, key, "URL")) return .Url;
                if (std.mem.eql(u8, key, "fileURLToPath")) return .FileUrlToPath;
            }
            else => {},
        }
        return null;
    }
}

fn dup_bytes(allocator: std.mem.Allocator, s: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(s)?;
    return out;
}

pub struct Pattern {
    literal: std.array_list.Managed(u8), is_global: bool,
    static fn clone_from(allocator: std.mem.Allocator, src: Pattern): Pattern! {
        return Pattern{ literal: dup_bytes(allocator, src.literal.items)?, is_global: src.is_global };
    }
    fn eql(other: Pattern): bool { return _.is_global == other.is_global && std.mem.eql(u8, _.literal.items, other.literal.items); }
    ~init() { _.literal.deinit(); }
}

pub struct CharacterPattern {
    characters: std.array_list.Managed(u8), is_captured: bool,
    is_global: bool,
    static fn clone_from(allocator: std.mem.Allocator, src: CharacterPattern): CharacterPattern! {
        return CharacterPattern{
            characters: dup_bytes(allocator, src.characters.items)?, is_captured: src.is_captured, is_global: src.is_global,
        };
    }
    fn eql(other: CharacterPattern): bool {
        return _.is_captured == other.is_captured && _.is_global == other.is_global &&
            std.mem.eql(u8, _.characters.items, other.characters.items);
    }
    ~init() { _.characters.deinit(); }
}

pub union(enum) Matcher {
    Start: std.array_list.Managed(u8), End: std.array_list.Managed(u8),
    Blanks: void, Characters: CharacterPattern,
    static fn clone_from(allocator: std.mem.Allocator, src: Matcher): Matcher! {
        switch (src) {
            .Start s => return Matcher{ Start: dup_bytes(allocator, s.items)? },
            .End s => return Matcher{ End: dup_bytes(allocator, s.items)? }, .Blanks => return .Blanks,
            .Characters cp => return Matcher{ Characters: CharacterPattern.clone_from(allocator, cp)? },
        }
    }
    fn eql(other: Matcher): bool {
        switch (_) {
            .Start a => return switch (other) { .Start b => std.mem.eql(u8, a.items, b.items), else => false },
            .End a => return switch (other) { .End b => std.mem.eql(u8, a.items, b.items), else => false },
            .Blanks => return switch (other) { .Blanks => true, else => false },
            .Characters a => return switch (other) { .Characters b => a.eql(b), else => false },
        }
    }
    ~init() {
        switch (_) {
            .Start *s => s.deinit(), .End *s => s.deinit(),
            .Blanks => {}, .Characters *cp => cp.~init(),
        }
    }
}

pub struct FunctionVal {
    func: FnId, around: EnvironmentId,
}

pub union(enum) Value {
    Unknown: void, Undefined: void,
    Null: void, Boolean: bool,
    Number: f64, String: std.array_list.Managed(u8),
    Path: std.array_list.Managed(u8), Contents: std.array_list.Managed(u8),
    Pattern: Pattern, Matcher: Matcher,
    Function: FunctionVal, Prototype: FnId,
    Object: ObjectId, Global: Global,
    Evaluated: void,
    static fn from_string(allocator: std.mem.Allocator, text: []const u8): Value! { return Value{ String: dup_bytes(allocator, text)? }; }
    static fn from_path(allocator: std.mem.Allocator, path: []const u8): Value! { return Value{ Path: dup_bytes(allocator, path)? }; }
    static fn from_contents(allocator: std.mem.Allocator, data: []const u8): Value! { return Value{ Contents: dup_bytes(allocator, data)? }; }
    static fn clone_from(allocator: std.mem.Allocator, src: Value): Value! {
        switch (src) {
            .Unknown => return .Unknown, .Undefined => return .Undefined,
            .Null => return .Null, .Boolean b => return Value{ Boolean: b },
            .Number n => return Value{ Number: n }, .String s => return Value{ String: dup_bytes(allocator, s.items)? },
            .Path p => return Value{ Path: dup_bytes(allocator, p.items)? },
            .Contents c => return Value{ Contents: dup_bytes(allocator, c.items)? },
            .Pattern pat => return Value{ Pattern: Pattern.clone_from(allocator, pat)? },
            .Matcher mat => return Value{ Matcher: Matcher.clone_from(allocator, mat)? }, .Function fv => return Value{ Function: fv },
            .Prototype fn_id => return Value{ Prototype: fn_id }, .Object oid => return Value{ Object: oid },
            .Global g => return Value{ Global: g }, .Evaluated => return .Evaluated,
        }
    }
    fn is_known(): bool { return switch (_) { .Unknown => false, else => true }; }
    fn is_undefined(): bool { return switch (_) { .Undefined => true, else => false }; }
    fn tag_id(): u8 {
        return switch (_) {
            .Unknown => 0, .Undefined => 1, .Null => 2, .Boolean => 3, .Number => 4,
            .String => 5, .Path => 6, .Contents => 7, .Pattern => 8, .Matcher => 9,
            .Function => 10, .Prototype => 11, .Object => 12, .Global => 13, .Evaluated => 14,
        };
    }
    fn as_string(): ([]const u8)? { return switch (_) { .String s => s.items, else => null }; }
    fn as_number(): f64? {
        return switch (_) {
            .Number n => n, .Boolean b => if (b) 1.0 else 0.0, .Null => 0.0, .Undefined => std.math.nan(f64),
            else => null,
        };
    }
    fn to_boolean(): bool? {
        return switch (_) {
            .Unknown => null, .Undefined, .Null => false, .Boolean b => b, .Number n => n != 0.0 && !std.math.isNan(n),
            .String s => s.items.len > 0, .Path p => p.items.len > 0,
            .Contents, .Pattern, .Matcher, .Function, .Prototype, .Object, .Global, .Evaluated => true,
        };
    }
    fn to_text(allocator: std.mem.Allocator): (std.array_list.Managed(u8)?)! {
        switch (_) {
            .String s => return dup_bytes(allocator, s.items)?, .Contents c => return dup_bytes(allocator, c.items)?,
            .Undefined => return dup_bytes(allocator, "undefined")?, .Null => return dup_bytes(allocator, "null")?,
            .Boolean b => return dup_bytes(allocator, if (b) "true" else "false")?,
            .Number n => {
                if (std.math.isNan(n)) return dup_bytes(allocator, "NaN")?;
                if (std.math.isPositiveInf(n)) return dup_bytes(allocator, "Infinity")?;
                if (std.math.isNegativeInf(n)) return dup_bytes(allocator, "-Infinity")?;
                let buf: [64]u8 = undefined;
                if (n == @trunc(n) && @abs(n) < 9007199254740992.0) {
                    const iv = @as(i64, @intFromFloat(n));
                    const slice = std.fmt.bufPrint(&buf, "{d}", .{ iv }) catch return null;
                    return dup_bytes(allocator, slice)?;
                }
                const slice = std.fmt.bufPrint(&buf, "{d}", .{ n }) catch return null;
                return dup_bytes(allocator, slice)?;
            }
            else => return null,
        }
    }
    fn is_identical(other: Value): bool? {
        if (!_.is_known() || !other.is_known()) return null;
        if (_.tag_id() != other.tag_id()) return false;
        switch (_) {
            .Undefined, .Null => return true, .Boolean a => return switch (other) { .Boolean b => a == b, else => false },
            .Number a => return switch (other) { .Number b => a == b, else => false },
            .String a => return switch (other) { .String b => std.mem.eql(u8, a.items, b.items), else => false },
            .Path a => return switch (other) { .Path b => std.mem.eql(u8, a.items, b.items), else => false },
            .Function a => return switch (other) { .Function b => a.func == b.func && a.around == b.around, else => false },
            .Prototype a => return switch (other) { .Prototype b => a == b, else => false },
            .Object a => return switch (other) { .Object b => a == b, else => false },
            .Global a => return switch (other) { .Global b => a == b, else => false },
            else => return null,
        }
    }
    fn eql(other: Value): bool {
        if (_.tag_id() != other.tag_id()) return false;
        switch (_) {
            .Unknown, .Undefined, .Null, .Evaluated => return true,
            .Boolean a => return switch (other) { .Boolean b => a == b, else => false },
            .Number a => return switch (other) { .Number b => (std.math.isNan(a) && std.math.isNan(b)) || a == b, else => false },
            .String a => return switch (other) { .String b => std.mem.eql(u8, a.items, b.items), else => false },
            .Path a => return switch (other) { .Path b => std.mem.eql(u8, a.items, b.items), else => false },
            .Contents a => return switch (other) { .Contents b => std.mem.eql(u8, a.items, b.items), else => false },
            .Pattern a => return switch (other) { .Pattern b => a.eql(b), else => false },
            .Matcher a => return switch (other) { .Matcher b => a.eql(b), else => false },
            .Function a => return switch (other) { .Function b => a.func == b.func && a.around == b.around, else => false },
            .Prototype a => return switch (other) { .Prototype b => a == b, else => false },
            .Object a => return switch (other) { .Object b => a == b, else => false },
            .Global a => return switch (other) { .Global b => a == b, else => false },
        }
    }
    ~init() {
        switch (_) {
            .String *s => s.deinit(), .Path *p => p.deinit(), .Contents *c => c.deinit(), .Pattern *pat => pat.~init(),
            .Matcher *mat => mat.~init(),
            else => {},
        }
    }
}

pub union(enum) ObjectKind {
    Plain: void, Array: void,
    Instance: FnId,
    fn eql(other: ObjectKind): bool {
        switch (_) {
            .Plain => return switch (other) { .Plain => true, else => false },
            .Array => return switch (other) { .Array => true, else => false },
            .Instance a => return switch (other) { .Instance b => a == b, else => false },
        }
    }
}

pub struct PropertyEntry {
    key: std.array_list.Managed(u8), value: Value,
    static fn clone_from(allocator: std.mem.Allocator, src: PropertyEntry): PropertyEntry! {
        let k = dup_bytes(allocator, src.key.items)?; errdefer k.deinit();
        let v = Value.clone_from(allocator, src.value)?;
        return PropertyEntry{ key: k, value: v };
    }
    ~init() { _.key.deinit(); _.value.~init(); }
}

pub struct Object {
    allocator: std.mem.Allocator, kind: ObjectKind,
    parent: ObjectId?, is_open: bool,
    elements: std.array_list.Managed(Value), properties: std.array_list.Managed(PropertyEntry),
    static fn init_plain(allocator: std.mem.Allocator): Object {
        return Object{
            allocator: allocator, kind: .Plain, parent: null, is_open: false,
            elements: std.array_list.Managed(Value).init(allocator),
            properties: std.array_list.Managed(PropertyEntry).init(allocator),
        };
    }
    static fn unseen(allocator: std.mem.Allocator): Object {
        let o = Object.init_plain(allocator); o.is_open = true;
        return o;
    }
    static fn array(allocator: std.mem.Allocator, elems: std.array_list.Managed(Value)): Object {
        return Object{
            allocator: allocator, kind: .Array, parent: null, is_open: false,
            elements: elems, properties: std.array_list.Managed(PropertyEntry).init(allocator),
        };
    }
    static fn instance(allocator: std.mem.Allocator, ctor: FnId): Object {
        return Object{
            allocator: allocator, kind: ObjectKind{ Instance: ctor }, parent: null, is_open: false,
            elements: std.array_list.Managed(Value).init(allocator),
            properties: std.array_list.Managed(PropertyEntry).init(allocator),
        };
    }
    static fn clone_from(allocator: std.mem.Allocator, src: Object): Object! {
        let out = Object.init_plain(allocator); errdefer out.~init();
        out.kind = src.kind; out.parent = src.parent;
        out.is_open = src.is_open;
        for (el of src.elements.items) out.elements.append(Value.clone_from(allocator, el)?)?;
        for (pr of src.properties.items) out.properties.append(PropertyEntry.clone_from(allocator, pr)?)?; return out;
    }
    static fn index_of_key(key: []const u8): usize? {
        if (key.len == 0) return null;
        if (key.len > 1 && key[0] == '0') return null;
        return std.fmt.parseInt(usize, key, 10) catch null;
    }
    fn size(): usize { return _.elements.items.len + _.properties.items.len; }
    fn set(*_, key: []const u8, val: Value): void! {
        if (_.kind.eql(.Array)) {
            if (idx := Object.index_of_key(key)) {
                while (_.elements.items.len <= idx) _.elements.append(.Undefined)?; _.elements.items[idx].~init();
                _.elements.items[idx] = val; return;
            }
        }
        for (*pr of _.properties.items) {
            if (std.mem.eql(u8, pr.key.items, key)) {
                pr.value.~init(); pr.value = val;
                return;
            }
        }
        _.properties.append(PropertyEntry{ key: dup_bytes(_.allocator, key)?, value: val })?;
    }
    fn get(allocator: std.mem.Allocator, key: []const u8): Value! {
        if (_.kind.eql(.Array)) {
            if (std.mem.eql(u8, key, "length")) {
                return if (_.is_open) .Unknown else Value{ Number: @as(f64, @floatFromInt(_.elements.items.len)) };
            }
            if (idx := Object.index_of_key(key)) {
                if (idx < _.elements.items.len) return Value.clone_from(allocator, _.elements.items[idx]);
                return if (_.is_open) .Unknown else .Undefined;
            }
        }
        for (pr of _.properties.items) { if (std.mem.eql(u8, pr.key.items, key)) return Value.clone_from(allocator, pr.value); }
        return if (_.is_open) .Unknown else .Undefined;
    }
    fn keys(allocator: std.mem.Allocator): (std.array_list.Managed(std.array_list.Managed(u8))?)! {
        if (_.is_open) return null;
        let out = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        errdefer { for (*k of out.items) k.deinit(); out.deinit(); }
        if (_.kind.eql(.Array)) {
            let i: usize = 0;
            while (i < _.elements.items.len) : (i += 1) {
                let buf: [32]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{ i }) catch "";
                out.append(dup_bytes(allocator, s)?)?;
            }
        }
        for (pr of _.properties.items) out.append(dup_bytes(allocator, pr.key.items)?)?; return out;
    }
    fn eql(other: Object): bool {
        if (!_.kind.eql(other.kind) || _.is_open != other.is_open) return false;
        if (a := _.parent) { if (b := other.parent) { if (a != b) return false; } else return false; }
        else if (other.parent != null) return false;
        if (_.elements.items.len != other.elements.items.len || _.properties.items.len != other.properties.items.len) return false;
        let i: usize = 0;
        while (i < _.elements.items.len) : (i += 1) { if (!_.elements.items[i].eql(other.elements.items[i])) return false; }
        let j: usize = 0;
        while (j < _.properties.items.len) : (j += 1) {
            if (!std.mem.eql(u8, _.properties.items[j].key.items, other.properties.items[j].key.items) ||
                !_.properties.items[j].value.eql(other.properties.items[j].value)) return false;
        }
        return true;
    }
    fn merge_with(allocator: std.mem.Allocator, other: Object): Object! {
        let out = Object.init_plain(allocator); errdefer out.~init();
        out.kind = if (_.kind.eql(other.kind)) _.kind else .Plain; out.parent = _.parent;
        out.is_open = _.is_open || other.is_open || _.elements.items.len != other.elements.items.len;
        const min_len = @min(_.elements.items.len, other.elements.items.len); let i: usize = 0;
        while (i < min_len) : (i += 1) {
            if (_.elements.items[i].eql(other.elements.items[i])) {
                out.elements.append(Value.clone_from(allocator, _.elements.items[i])?)?;
            } else { out.elements.append(.Unknown)?; }
        }
        for (pr of _.properties.items) {
            let matched = false;
            for (opr of other.properties.items) {
                if (std.mem.eql(u8, pr.key.items, opr.key.items)) {
                    matched = true;
                    const v = if (pr.value.eql(opr.value)) Value.clone_from(allocator, pr.value)? else Value.Unknown;
                    out.properties.append(PropertyEntry{ key: dup_bytes(allocator, pr.key.items)?, value: v })?;
                    break;
                }
            }
            if (!matched) out.is_open = true;
        }
        if (other.properties.items.len != _.properties.items.len) out.is_open = true;
        return out;
    }
    ~init() {
        for (*e of _.elements.items) e.~init(); _.elements.deinit();
        for (*p of _.properties.items) p.~init(); _.properties.deinit();
    }
}

pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct TextLoc { start: u32 = 0, end: u32 = 0 }
pub struct ImportedName { import_id: ImportId, export_name: Atom, member: Atom }
pub struct NamedImportSpec { local: Atom, imported: Atom }
pub struct ImportDecl { spec: Atom, default_local: Atom, namespace_local: Atom, named: []const NamedImportSpec, type_only: bool }
pub struct ImportedConstant { name: ImportedName, value: ConstantVal }
pub union(enum) ConstantVal { String: Atom, Number: f64, Boolean: bool, Null: void, Undefined: void, BigInt: Atom }
pub struct CallSite { callee: ExprId, args: IdList, chain: Chain = .No }
pub struct CondBranches { yes: ExprId, no: ExprId }
pub struct DotExpr { obj: ExprId, name: Atom }
pub struct IndexExpr { obj: ExprId, index: ExprId }
pub struct UnaryExpr { op: UnOp, operand: ExprId }
pub struct BinaryExpr { op: BinOp, left: ExprId, right: ExprId }
pub struct AssignExpr { op: BinOp?, target: ExprId, value: ExprId }
pub struct RegexExpr { pattern: Atom, flags: Atom }
pub struct TemplateExpr { exprs: IdList, texts: IdList }
pub union(enum) PropKey { None: void, Name: Atom, Computed: ExprId, Private: Atom }
pub struct ObjProp { kind: PropKind, key: PropKey, value: ExprId }
pub struct PatProp { key: PropKey, value: PatId, default_expr: ExprId, is_rest: bool }
pub struct PatElem { pat: PatId, default_expr: ExprId, is_rest: bool }
pub union(enum) PatKind { Missing: void, Ident: Atom, Object: []const PatProp, Array: []const PatElem }
pub struct PatNode { kind: PatKind }
pub struct VarDecl { kind: VarKind, pat: PatId, init_expr: ExprId }
pub struct ParamNode { pat: PatId, default_expr: ExprId, flags: u32 }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdList }
pub struct FuncNode { name: Atom, kind: FnKind, params: []const ParamNode, body: FnBody, flags: u32, text_start: u32 }
pub struct ClassMember { kind: MemberKind, key: PropKey, func: FnId, flags: u32 }
pub struct ClassNode { name: Atom, members: []const ClassMember }
pub struct SwitchCase { test_expr: ExprId, body: IdList }
pub struct IfStmt { test_expr: ExprId, yes: StmtId, no: StmtId }
pub struct LabeledStmt { label: Atom, body: StmtId }
pub struct ForStmt { init_stmt: StmtId, test_expr: ExprId, update: ExprId, body: StmtId }
pub struct WhileStmt { test_expr: ExprId, body: StmtId }
pub struct ForEachStmt { left: StmtId, expr: ExprId, body: StmtId }
pub struct SwitchStmt { expr: ExprId, cases: []const SwitchCase }
pub struct TryStmt { block: StmtId, handler: StmtId, finalizer: StmtId }

pub union(enum) StmtKind {
    Expr: ExprId, ExportDefault: ExprId, Var: []const VarDecl, Fn: FnId, Class: ClassId,
    Return: ExprId, Throw: ExprId, Break: Atom, Continue: Atom, Block: IdList,
    If: IfStmt, Labeled: LabeledStmt, For: ForStmt, While: WhileStmt, DoWhile: WhileStmt,
    ForOf: ForEachStmt, ForIn: ForEachStmt, Switch: SwitchStmt, Try: TryStmt, With: StmtId, Other: void,
}
pub struct StmtNode { kind: StmtKind, loc: TextLoc = TextLoc{} }

pub union(enum) ExprKind {
    Ident: Atom, This: void, Class: ClassId, Null: void, True: void, False: void,
    Number: u32, String: Atom, Regex: RegexExpr, Template: TemplateExpr, ImportMeta: void,
    Array: IdList, Object: []const ObjProp, Fn: FnId, Dot: DotExpr, Index: IndexExpr,
    Call: CallId, New: CallId, Unary: UnaryExpr, Binary: BinaryExpr, Assign: AssignExpr,
    Cond: CondBranches, Await: ExprId, Spread: ExprId, Missing: void, TypeAssert: ExprId, Other: void,
}
pub struct ExprNode { kind: ExprKind, end: u32 = 0 }

pub struct KnownEvalEntry { call: CallId, arguments: []const Atom, function: ExprId, is_called: bool }

pub struct HirFile {
    text: []const u8 = "", written_text_end_pos: u32 = 0, is_js_file: bool = true,
    body: IdList = IdList{}, numbers: []const f64 = "",
    stmts: []const StmtNode = "", exprs: []const ExprNode = "", pats: []const PatNode = "",
    fns: []const FuncNode = "", classes: []const ClassNode = "", calls: []const CallSite = "",
    stmt_ids: []const StmtId = "", expr_ids: []const ExprId = "", atom_ids: []const Atom = "",
    imports: []const ImportDecl = "", imported_constants: []const ImportedConstant = "",
    known_evals: []const KnownEvalEntry = "",
    fn written_text_end(): u32 { return _.written_text_end_pos; }
    fn is_js(): bool { return _.is_js_file; }
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr; let steps: u32 = 0;
        while (cur != ID_NONE && cur < _.exprs.len && steps < 64) : (steps += 1) {
            switch (_.exprs[cur].kind) { .TypeAssert inner => cur = inner, else => break }
        }
        return cur;
    }
    fn stmt_slice(list: IdList): []const StmtId {
        const s: usize = list.start; const e: usize = s + list.len;
        if (s <= e && e <= _.stmt_ids.len) return _.stmt_ids[s..e];
        return "";
    }
    fn expr_slice(list: IdList): []const ExprId {
        const s: usize = list.start; const e: usize = s + list.len;
        if (s <= e && e <= _.expr_ids.len) return _.expr_ids[s..e];
        return "";
    }
    fn atom_slice(list: IdList): []const Atom {
        const s: usize = list.start; const e: usize = s + list.len;
        if (s <= e && e <= _.atom_ids.len) return _.atom_ids[s..e];
        return "";
    }
}

pub struct AtomInterner {
    allocator: std.mem.Allocator, entries: std.array_list.Managed(std.array_list.Managed(u8)),
    static fn init(allocator: std.mem.Allocator): AtomInterner {
        return AtomInterner{ allocator: allocator, entries: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }
    fn bytes(atom: Atom): []const u8 {
        const idx: usize = atom; return if (idx < _.entries.items.len) _.entries.items[idx].items else "";
    }
    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { if (std.mem.eql(u8, _.entries.items[i].items, text)) return u32(i); }
        const id = u32(_.entries.items.len); _.entries.append(dup_bytes(_.allocator, text)?)?;
        return id;
    }
    ~init() { for (*e of _.entries.items) e.deinit(); _.entries.deinit(); }
}

pub struct EvaluatingCall {
    call: CallId, kind: EvaluatingKind,
    functions: []const FnId,
}

pub struct CodeBeside {
    path: []const u8 = "", allow_disk_read: bool = false,
}

pub struct FoundText {
    call: CallId, arguments: std.array_list.Managed(std.array_list.Managed(u8)),
    fn eql(other: FoundText): bool {
        if (_.call != other.call || _.arguments.items.len != other.arguments.items.len) return false;
        let i: usize = 0;
        while (i < _.arguments.items.len) : (i += 1) {
            if (!std.mem.eql(u8, _.arguments.items[i].items, other.arguments.items[i].items)) return false;
        }
        return true;
    }
    ~init() { for (*a of _.arguments.items) a.deinit(); _.arguments.deinit(); }
}

pub struct FindTextsResult {
    texts: std.array_list.Managed(FoundText), text_allowance: usize,
    ~init() { for (*t of _.texts.items) t.~init(); _.texts.deinit(); }
}

pub union(enum) Completion {
    Normal: void, Break: Atom,
    Continue: Atom, Return: void,
    Throw: void,
    fn eql(other: Completion): bool {
        switch (_) {
            .Normal => return switch (other) { .Normal => true, else => false },
            .Break a => return switch (other) { .Break b => a == b, else => false },
            .Continue a => return switch (other) { .Continue b => a == b, else => false },
            .Return => return switch (other) { .Return => true, else => false },
            .Throw => return switch (other) { .Throw => true, else => false },
        }
    }
}

pub struct IterAlt { body: StmtId, update: ExprId }
pub union(enum) Alternative { Nothing: void, Statement: StmtId, Statements: IdList, Expression: ExprId, Iteration: IterAlt, }

pub struct VarPlace { env: EnvironmentId, name: Atom }
pub union(enum) Place {
    Variable: VarPlace, Object: ObjectId,
    fn eql(other: Place): bool {
        switch (_) {
            .Variable a => return switch (other) { .Variable b => a.env == b.env && a.name == b.name, else => false },
            .Object a => return switch (other) { .Object b => a == b, else => false },
        }
    }
}

pub union(enum) Contents {
    Variable: Value?, Object: Object,
    static fn clone_from(allocator: std.mem.Allocator, src: Contents): Contents! {
        switch (src) {
            .Variable v => return Contents{ Variable: if (val := v) Value.clone_from(allocator, val)? else null },
            .Object o => return Contents{ Object: Object.clone_from(allocator, o)? },
        }
    }
    fn eql(other: Contents): bool {
        switch (_) {
            .Variable a => return switch (other) {
                .Variable b => {
                    if (va := a) { if (vb := b) return va.eql(vb); return false; }
                    return b == null;
                },
                else => false,
            },
            .Object a => return switch (other) { .Object b => a.eql(b), else => false },
        }
    }
    ~init() {
        switch (_) {
            .Variable *v => { if (*val := v.*) val.~init(); } .Object *o => o.~init(),
        }
    }
}

pub struct EnvBinding { name: Atom, value: Value, ~init() { _.value.~init(); } }
pub struct Environment {
    parent: EnvironmentId?, is_of_function: bool,
    variables: std.array_list.Managed(EnvBinding),
    static fn init(allocator: std.mem.Allocator, parent: EnvironmentId?, is_of_function: bool): Environment {
        return Environment{ parent: parent, is_of_function: is_of_function, variables: std.array_list.Managed(EnvBinding).init(allocator) };
    }
    fn get_index(name: Atom): usize? {
        let i: usize = 0;
        while (i < _.variables.items.len) : (i += 1) { if (_.variables.items[i].name == name) return i; }
        return null;
    }
    fn insert(*_, name: Atom, val: Value): void! {
        if (idx := _.get_index(name)) {
            _.variables.items[idx].value.~init(); _.variables.items[idx].value = val;
            return;
        }
        _.variables.append(EnvBinding{ name: name, value: val })?;
    }
    fn remove(*_, name: Atom) {
        if (idx := _.get_index(name)) {
            let rem = _.variables.swapRemove(idx); rem.~init();
        }
    }
    ~init() { for (*v of _.variables.items) v.~init(); _.variables.deinit(); }
}

pub struct FileCacheEntry { path: std.array_list.Managed(u8), contents: std.array_list.Managed(u8)?, ~init() { _.path.deinit(); if (*c := _.contents) c.deinit(); } }
pub struct ClosureEntry { func: FnId, env: EnvironmentId }
pub struct EndEntry { func: FnId, end: u32 }
pub struct ProtoProp { ctor: FnId, key: std.array_list.Managed(u8), value: Value, ~init() { _.key.deinit(); _.value.~init(); } }
pub struct GlobalProp { global: Global, key: std.array_list.Managed(u8), value: Value, ~init() { _.key.deinit(); _.value.~init(); } }
pub struct LocalImportEntry { local: Atom, imported: ImportedName }
pub struct ImportedConstEntry { name: ImportedName, value: Value, ~init() { _.value.~init(); } }
pub struct MethodOwnerPair { owner: FnId, method: FnId }
pub struct JournalEntry { place: Place, before: Contents, ~init() { _.before.~init(); } }
pub struct FinalEntry { place: Place, contents: Contents, ~init() { _.contents.~init(); } }
pub struct AltResult { completion: Completion, value: Value, finals: std.array_list.Managed(FinalEntry), ~init() { _.value.~init(); for (*f of _.finals.items) f.~init(); _.finals.deinit(); } }
pub struct CompletionValue { completion: Completion, value: Value, ~init() { _.value.~init(); } }
pub struct RunResult { env: EnvironmentId, value: Value, ~init() { _.value.~init(); } }

fn imported_name_eql(a: ImportedName, b: ImportedName): bool {
    return a.import_id == b.import_id && a.export_name == b.export_name && a.member == b.member;
}

pub fn parent_directory(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) return path[0..idx];
    return "";
}

pub fn is_relative_path(text: []const u8): bool { return std.mem.startsWith(u8, text, "./") || std.mem.startsWith(u8, text, "../"); }

pub fn join_from_argument(allocator: std.mem.Allocator, folder: []const u8, relative: []const u8): std.array_list.Managed(u8)! {
    let segs = std.array_list.Managed([]const u8).init(allocator);
    defer segs.deinit();
    let it1 = std.mem.splitScalar(u8, folder, '/');
    while (s := it1.next()) { if (s.len > 0 && !std.mem.eql(u8, s, ".")) segs.append(s)?; }
    let it2 = std.mem.splitScalar(u8, relative, '/');
    while (s := it2.next()) {
        if (s.len == 0 || std.mem.eql(u8, s, ".")) continue;
        if (std.mem.eql(u8, s, "..")) { if (segs.items.len > 0) * = segs.pop(); } else segs.append(s)?;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (folder.len > 0 && folder[0] == '/') out.append('/')?;
    let i: usize = 0;
    while (i < segs.items.len) : (i += 1) { if (i > 0) out.append('/')?; out.appendSlice(segs.items[i])?; }
    return out;
}

pub fn is_nullish(value: Value): bool { return switch (value) { .Undefined, .Null => true, else => false }; }

pub fn append_to_path(allocator: std.mem.Allocator, folder: []const u8, added: []const u8): Value! {
    if (!std.mem.startsWith(u8, added, "/")) return .Unknown;
    return Value{ Path: join_from_argument(allocator, folder, added[1..])? };
}

pub fn to_int32(number: f64): i32 {
    if (!std.math.isFinite(number)) return 0;
    const t = @trunc(number);
    const m = @mod(t, 4294967296.0);
    const pos = if (m < 0.0) m + 4294967296.0 else m;
    const u = @as(u32, @intFromFloat(pos));
    return @bitCast(u);
}

pub fn merge_contents(allocator: std.mem.Allocator, left: Contents, right: Contents): Contents! {
    if (left.eql(right)) return Contents.clone_from(allocator, left);
    switch (left) {
        .Object lo => {
            switch (right) {
                .Object ro => return Contents{ Object: lo.merge_with(allocator, ro)? },
                else => return Contents{ Variable: .Unknown },
            }
        }
        else => return Contents{ Variable: .Unknown },
    }
}

pub fn parse_pattern(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): (Pattern?)! {
    let is_global = false;
    for (f of flags) {
        if (f == 'g') is_global = true
        else if (f != 'm' && f != 'u' && f != 's') return null;
    }
    for (b of source) {
        if (b == '^' || b == '$' || b == '\\' || b == '.' || b == '*' || b == '+' || b == '?' || b == '(' || b == ')' || b == '[' || b == ']' || b == '{' || b == '}' || b == '|') return null;
    }
    if (source.len == 0) return null;
    return Pattern{ literal: dup_bytes(allocator, source)?, is_global: is_global };
}

pub fn parse_matcher(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): (Matcher?)! {
    let is_global = false;
    for (f of flags) { if (f == 'g') is_global = true else if (f != 'm') return null; }
    if (std.mem.eql(u8, source, "\\s+")) return .Blanks;
    if (source.len > 1 && source[0] == '^') return Matcher{ Start: dup_bytes(allocator, source[1..])? };
    if (source.len > 1 && source[source.len - 1] == '$') return Matcher{ End: dup_bytes(allocator, source[0 .. source.len - 1])? };
    if (source.len >= 3 && source[0] == '[' && source[source.len - 1] == ']') {
        return Matcher{ Characters: CharacterPattern{ characters: dup_bytes(allocator, source[1 .. source.len - 1])?, is_captured: false, is_global: is_global } };
    }
    return null;
}

pub fn pattern_of(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): Value! {
    if (pat := parse_pattern(allocator, source, flags)?) return Value{ Pattern: pat };
    if (mat := parse_matcher(allocator, source, flags)?) return Value{ Matcher: mat };
    return .Unknown;
}

pub fn matcher_is_match(text: []const u8, matcher: Matcher): bool? {
    switch (matcher) {
        .Start s => return std.mem.startsWith(u8, text, s.items), .End s => return std.mem.endsWith(u8, text, s.items),
        .Blanks => {
            for (b of text) { if (std.ascii.isWhitespace(b)) return true; }
            return false;
        }
        .Characters cp => {
            for (b of text) { if (std.mem.indexOfScalar(u8, cp.characters.items, b) != null) return true; }
            return false;
        }
    }
}

pub fn str_find_matches(allocator: std.mem.Allocator, text: []const u8, lit: []const u8, is_global: bool): std.array_list.Managed(usize)! {
    let out = std.array_list.Managed(usize).init(allocator);
    errdefer out.deinit();
    if (lit.len == 0) return out;
    let pos: usize = 0;
    while (pos <= text.len) {
        if (at := std.mem.indexOf(u8, text[pos..], lit)) {
            out.append(pos + at)?;
            if (!is_global) break;
            pos += at + lit.len;
        } else break;
    }
    return out;
}

pub fn str_expand_replacement(allocator: std.mem.Allocator, repl: []const u8, matched: []const u8): (std.array_list.Managed(u8)?)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < repl.len) : (i += 1) {
        if (repl[i] == '$' && i + 1 < repl.len) {
            const next = repl[i + 1];
            if (next == '$') { out.append('$')?; i += 1; continue; }
            if (next == '&') { out.appendSlice(matched)?; i += 1; continue; }
            out.deinit(); return null;
        }
        out.append(repl[i])?;
    }
    return out;
}

pub fn str_replace_characters(allocator: std.mem.Allocator, text: []const u8, cp: CharacterPattern, repl: []const u8): (std.array_list.Managed(u8)?)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let replaced_once = false;
    for (b of text) {
        if ((!replaced_once || cp.is_global) && std.mem.indexOfScalar(u8, cp.characters.items, b) != null) {
            out.appendSlice(repl)?; replaced_once = true;
        } else { out.append(b)?; }
    }
    return out;
}

pub fn str_split_literal(allocator: std.mem.Allocator, text: []const u8, sep: []const u8): std.array_list.Managed(Value)! {
    let out = std.array_list.Managed(Value).init(allocator);
    errdefer { for (*v of out.items) v.~init(); out.deinit(); }
    if (sep.len == 0) {
        for (b of text) {
            let s = std.array_list.Managed(u8).init(allocator); errdefer s.deinit();
            s.append(b)?;
            out.append(Value{ String: s })?;
        }
        return out;
    }
    let pos: usize = 0;
    while (true) {
        if (at := std.mem.indexOf(u8, text[pos..], sep)) {
            out.append(Value.from_string(allocator, text[pos .. pos + at])?)?; pos += at + sep.len;
        } else {
            out.append(Value.from_string(allocator, text[pos..])?)?; break;
        }
    }
    return out;
}

pub fn str_split_blanks(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(Value)! {
    let out = std.array_list.Managed(Value).init(allocator);
    errdefer { for (*v of out.items) v.~init(); out.deinit(); }
    let i: usize = 0;
    let start: usize = 0;
    let in_blank = false;
    while (i < text.len) : (i += 1) {
        const ws = std.ascii.isWhitespace(text[i]);
        if (ws && !in_blank) {
            out.append(Value.from_string(allocator, text[start..i])?)?; in_blank = true;
        } else if (!ws && in_blank) {
            start = i; in_blank = false;
        }
    }
    if (!in_blank) out.append(Value.from_string(allocator, text[start..])?)?;
    return out;
}

pub fn str_call_method(allocator: std.mem.Allocator, text: []const u8, name: []const u8, args: []const Value): (Value?)! {
    if (std.mem.eql(u8, name, "trim")) { return Value.from_string(allocator, std.mem.trim(u8, text, " \t\r\n"))?; }
    if (std.mem.eql(u8, name, "toLowerCase")) {
        let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
        for (b of text) out.append(std.ascii.toLower(b))?;
        return Value{ String: out };
    }
    if (std.mem.eql(u8, name, "toUpperCase")) {
        let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
        for (b of text) out.append(std.ascii.toUpper(b))?;
        return Value{ String: out };
    }
    if (std.mem.eql(u8, name, "startsWith") && args.len >= 1) {
        const prefix = args[0].as_string() ?? return null;
        return Value{ Boolean: std.mem.startsWith(u8, text, prefix) };
    }
    if (std.mem.eql(u8, name, "endsWith") && args.len >= 1) {
        const suffix = args[0].as_string() ?? return null;
        return Value{ Boolean: std.mem.endsWith(u8, text, suffix) };
    }
    if (std.mem.eql(u8, name, "includes") && args.len >= 1) {
        const sub = args[0].as_string() ?? return null;
        return Value{ Boolean: std.mem.indexOf(u8, text, sub) != null };
    }
    if (std.mem.eql(u8, name, "indexOf") && args.len >= 1) {
        const sub = args[0].as_string() ?? return null;
        if (pos := std.mem.indexOf(u8, text, sub)) return Value{ Number: @as(f64, @floatFromInt(pos)) };
        return Value{ Number: -1.0 };
    }
    if (std.mem.eql(u8, name, "slice")) {
        let start_f: f64 = 0.0;
        if (args.len >= 1) { if (!args[0].is_undefined()) start_f = args[0].as_number() ?? return null; }
        let end_f: f64 = @as(f64, @floatFromInt(text.len));
        if (args.len >= 2) { if (!args[1].is_undefined()) end_f = args[1].as_number() ?? return null; }
        const len_f = @as(f64, @floatFromInt(text.len));
        if (start_f < 0.0) start_f = @max(0.0, len_f + start_f);
        if (end_f < 0.0) end_f = @max(0.0, len_f + end_f);
        const s = @min(@as(usize, @intFromFloat(@max(0.0, start_f))), text.len);
        const e = @min(@as(usize, @intFromFloat(@max(0.0, end_f))), text.len);
        if (s >= e) return Value.from_string(allocator, "")?;
        return Value.from_string(allocator, text[s..e])?;
    }
    if (std.mem.eql(u8, name, "concat")) {
        let out = dup_bytes(allocator, text)?; errdefer out.deinit();
        for (a of args) {
            let t = a.to_text(allocator)? ?? return null; out.appendSlice(t.items)?;
            t.deinit();
        }
        return Value{ String: out };
    }
    if (std.mem.eql(u8, name, "charAt") && args.len >= 1) {
        const n = args[0].as_number() ?? return null;
        if (n < 0.0) return Value.from_string(allocator, "")?;
        const idx = @as(usize, @intFromFloat(n));
        if (idx >= text.len) return Value.from_string(allocator, "")?;
        return Value.from_string(allocator, text[idx .. idx + 1])?;
    }
    return null;
}

pub struct Evaluator {
    allocator: std.mem.Allocator, hir: HirFile,
    atoms: AtomInterner, beside: CodeBeside,
    first_call: CallId, files: std.array_list.Managed(FileCacheEntry),
    whole_paths: std.array_list.Managed(std.array_list.Managed(u8)), appended: u32,
    evals: std.array_list.Managed(CallId), calls_of_function: std.array_list.Managed(CallId),
    indirect_evals: std.array_list.Managed(CallId), texts: std.array_list.Managed(FoundText),
    noted: std.array_list.Managed(FoundText), text_allowance: usize,
    environments: std.array_list.Managed(Environment), current: EnvironmentId,
    closures: std.array_list.Managed(ClosureEntry), ends: std.array_list.Managed(EndEntry),
    prototypes: std.array_list.Managed(ProtoProp), properties_of_globals: std.array_list.Managed(GlobalProp),
    imports: std.array_list.Managed(LocalImportEntry), imported_constants: std.array_list.Managed(ImportedConstEntry),
    unknown_imports: std.array_list.Managed(ImportedName), evaluating: std.array_list.Managed(FnId),
    evaluating_methods: std.array_list.Managed(MethodOwnerPair), receiver: Value,
    entered: std.array_list.Managed(FnId), objects: std.array_list.Managed(Object),
    journal: std.array_list.Managed(JournalEntry), alternatives: u32,
    returned: Value?, allowance: u32,
    repetitions: u32, depth: u32,
    static fn init(
        allocator: std.mem.Allocator, hir: HirFile,
        atoms: AtomInterner, beside: CodeBeside,
        calls: []const EvaluatingCall, first_call: CallId,
        text_allowance: usize,
    ): Evaluator! {
        const text_len = u32(hir.text.len); const w_end = hir.written_text_end();
        const appended: u32 = if (text_len > w_end) text_len - w_end else 0;
        let ev = Evaluator{
            allocator: allocator, hir: hir, atoms: atoms, beside: beside, first_call: first_call,
            files: std.array_list.Managed(FileCacheEntry).init(allocator),
            whole_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator), appended: appended,
            evals: std.array_list.Managed(CallId).init(allocator),
            calls_of_function: std.array_list.Managed(CallId).init(allocator),
            indirect_evals: std.array_list.Managed(CallId).init(allocator),
            texts: std.array_list.Managed(FoundText).init(allocator),
            noted: std.array_list.Managed(FoundText).init(allocator), text_allowance: text_allowance,
            environments: std.array_list.Managed(Environment).init(allocator), current: 0,
            closures: std.array_list.Managed(ClosureEntry).init(allocator),
            ends: std.array_list.Managed(EndEntry).init(allocator),
            prototypes: std.array_list.Managed(ProtoProp).init(allocator),
            properties_of_globals: std.array_list.Managed(GlobalProp).init(allocator),
            imports: std.array_list.Managed(LocalImportEntry).init(allocator),
            imported_constants: std.array_list.Managed(ImportedConstEntry).init(allocator),
            unknown_imports: std.array_list.Managed(ImportedName).init(allocator),
            evaluating: std.array_list.Managed(FnId).init(allocator),
            evaluating_methods: std.array_list.Managed(MethodOwnerPair).init(allocator), receiver: .Unknown,
            entered: std.array_list.Managed(FnId).init(allocator), objects: std.array_list.Managed(Object).init(allocator),
            journal: std.array_list.Managed(JournalEntry).init(allocator), alternatives: 0, returned: null,
            allowance: ALLOWANCE +| appended, repetitions: 0, depth: 0,
        };
        errdefer ev.~init(); ev.environments.append(Environment.init(allocator, GLOBAL_ENVIRONMENT, true))?;
        ev.environments.append(Environment.init(allocator, null, true))?;
        for (c of calls) {
            switch (c.kind) {
                .DirectEval => ev.evals.append(c.call)?, .Function => ev.calls_of_function.append(c.call)?,
                .IndirectEval => ev.indirect_evals.append(c.call)?,
            }
            for (fn_id of c.functions) ev.evaluating.append(fn_id)?;
        }
        return ev;
    }
    ~init() {
        _.atoms.~init();
        for (*f of _.files.items) f.~init(); _.files.deinit();
        for (*w of _.whole_paths.items) w.deinit(); _.whole_paths.deinit();
        _.evals.deinit(); _.calls_of_function.deinit(); _.indirect_evals.deinit();
        for (*t of _.texts.items) t.~init(); _.texts.deinit();
        for (*n of _.noted.items) n.~init(); _.noted.deinit();
        for (*e of _.environments.items) e.~init(); _.environments.deinit(); _.closures.deinit(); _.ends.deinit();
        for (*p of _.prototypes.items) p.~init(); _.prototypes.deinit();
        for (*gp of _.properties_of_globals.items) gp.~init(); _.properties_of_globals.deinit(); _.imports.deinit();
        for (*ic of _.imported_constants.items) ic.~init(); _.imported_constants.deinit();
        _.unknown_imports.deinit(); _.evaluating.deinit(); _.evaluating_methods.deinit();
        _.receiver.~init(); _.entered.deinit();
        for (*o of _.objects.items) o.~init(); _.objects.deinit();
        for (*j of _.journal.items) j.~init(); _.journal.deinit();
        if (*r := _.returned) r.~init();
    }
    fn has_call(list: []const CallId, target_call: CallId): bool {
        for (c of list) { if (c == target_call) return true; }
        return false;
    }
    fn has_fn(list: []const FnId, func: FnId): bool {
        for (f of list) { if (f == func) return true; }
        return false;
    }
    fn get_closure(func: FnId): EnvironmentId? {
        for (c of _.closures.items) { if (c.func == func) return c.env; }
        return null;
    }
    fn set_closure(*_, func: FnId, env: EnvironmentId): void! {
        for (*c of _.closures.items) { if (c.func == func) { c.env = env; return; } }
        _.closures.append(ClosureEntry{ func: func, env: env })?;
    }
    fn get_end(func: FnId): u32? {
        for (e of _.ends.items) { if (e.func == func) return e.end; }
        return null;
    }
    fn set_end(*_, func: FnId, end: u32): void! {
        for (*e of _.ends.items) { if (e.func == func) { e.end = end; return; } }
        _.ends.append(EndEntry{ func: func, end: end })?;
    }
    fn renew_allowance(*_) { _.allowance = ALLOWANCE +| _.appended; }
    fn declare_module_names(*_): void! {
        let exports = _.create(Object.unseen(_.allocator))?; let mod_obj = Object.unseen(_.allocator);
        mod_obj.set("exports", Value.clone_from(_.allocator, exports)?)?; let module_val = _.create(mod_obj)?;
        let folder = Value.from_path(_.allocator, parent_directory(_.beside.path))?;
        let dirname_atom = _.atoms.intern("__dirname")?; let filename_atom = _.atoms.intern("__filename")?;
        _.declare(0, KNOWN_REQUIRE, Value{ Global: .Require })?;
        _.declare(0, KNOWN_EXPORTS, exports)?; _.declare(0, KNOWN_MODULE, module_val)?;
        _.declare(0, dirname_atom, folder)?;
        _.declare(0, filename_atom, Value.from_path(_.allocator, _.beside.path)?)?; let idx: u32 = 0;
        while (idx < _.hir.imports.len) : (idx += 1) {
            const imp = _.hir.imports[idx];
            if (imp.type_only) continue;
            const mod_global = Global.of_module(_.atoms.bytes(imp.spec));
            if (mg := mod_global) {
                if (imp.default_local != ATOM_NONE) _.declare(0, imp.default_local, Value{ Global: mg })?;
                if (imp.namespace_local != ATOM_NONE) _.declare(0, imp.namespace_local, Value{ Global: mg })?;
                for (sp of imp.named) {
                    if (pv := mg.property(_.atoms.bytes(sp.imported))) { _.declare(0, sp.local, Value{ Global: pv })?; }
                }
            } else {
                if (imp.default_local != ATOM_NONE) {
                    _.declare(0, imp.default_local, .Unknown)?;
                    _.imports.append(LocalImportEntry{ local: imp.default_local, imported: ImportedName{ import_id: idx, export_name: KNOWN_DEFAULT, member: ATOM_NONE } })?;
                }
                if (imp.namespace_local != ATOM_NONE) {
                    _.declare(0, imp.namespace_local, .Unknown)?;
                    _.imports.append(LocalImportEntry{ local: imp.namespace_local, imported: ImportedName{ import_id: idx, export_name: ATOM_NONE, member: ATOM_NONE } })?;
                }
                for (sp of imp.named) {
                    if (sp.local != ATOM_NONE) {
                        _.declare(0, sp.local, .Unknown)?;
                        _.imports.append(LocalImportEntry{ local: sp.local, imported: ImportedName{ import_id: idx, export_name: sp.imported, member: ATOM_NONE } })?;
                    }
                }
            }
        }
    }
    fn declare_imported_constants(*_): void! {
        for (c of _.hir.imported_constants) {
            const val: Value = switch (c.value) {
                .String text => _.string(dup_bytes(_.allocator, _.atoms.bytes(text))?)?,
                .Number n => Value{ Number: n },
                .Boolean b => Value{ Boolean: b },
                .Null => .Null, .Undefined => .Undefined,
                .BigInt => .Unknown,
            };
            _.imported_constants.append(ImportedConstEntry{ name: c.name, value: val })?;
        }
        for (entry of _.imports.items) {
            for (ic of _.imported_constants.items) {
                if (imported_name_eql(ic.name, entry.imported)) {
                    _.declare(0, entry.local, Value.clone_from(_.allocator, ic.value)?)?; break;
                }
            }
        }
    }
    pub fn take_unknown_imports(*_): std.array_list.Managed(ImportedName) {
        let out = _.unknown_imports; _.unknown_imports = std.array_list.Managed(ImportedName).init(_.allocator);
        return out;
    }
    pub fn find_texts(*_, calls: []const EvaluatingCall): FindTextsResult! {
        _.declare_module_names()?; _.declare_imported_constants()?;
        _.hoist(_.hir.body)?; * = _.statements(_.hir.body)?;
        _.call_methods_of_globals()?;
        for (call_item of calls) {
            let around: EnvironmentId = 0;
            for (func of call_item.functions) {
                if (own_env := _.get_closure(func)) around = own_env;
                if (!_.has_fn(_.entered.items, func)) {
                    _.renew_allowance(); let run_res = _.run(func, around, "", .Unknown)?;
                    around = run_res.env; run_res.~init();
                }
            }
        }
        _.construct_with_constants()?; let out_texts = _.texts;
        _.texts = std.array_list.Managed(FoundText).init(_.allocator);
        return FindTextsResult{ texts: out_texts, text_allowance: _.text_allowance };
    }
    fn call_methods_of_globals(*_): void! {
        let has_eval_prop = false;
        for (gp of _.properties_of_globals.items) {
            switch (gp.value) {
                .Function fv => { if (_.has_fn(_.evaluating.items, fv.func)) { has_eval_prop = true; break; } }
                else => {},
            }
        }
        if (!has_eval_prop) return;
        _.renew_allowance();
        for (expr of _.hir.exprs) {
            const call_id: CallId = switch (expr.kind) { .Call cid => cid, else => continue };
            if (call_id >= _.hir.calls.len) continue;
            const site = _.hir.calls[call_id]; const callee = _.hir.skip_type_assertions(site.callee);
            if (callee >= _.hir.exprs.len) continue;
            const dot: DotExpr = switch (_.hir.exprs[callee].kind) { .Dot d => d, else => continue };
            const obj_id = _.hir.skip_type_assertions(dot.obj); let holder: Value = .Unknown;
            if (obj_id < _.hir.exprs.len) { switch (_.hir.exprs[obj_id].kind) { .Ident nm => holder = _.read(nm)?, else => {} } }
            defer holder.~init(); const prop_name = _.atoms.bytes(dot.name);
            let method = switch (holder) {
                .Global => _.property(holder, prop_name)?, else => _.method_of_global(prop_name)?,
            };
            defer method.~init();
            const fv: FunctionVal = switch (method) { .Function f => f, else => continue };
            let args = std.array_list.Managed(Value).init(_.allocator);
            defer { for (*a of args.items) a.~init(); args.deinit(); }
            let any_known = false;
            for (aid of _.hir.expr_slice(site.args)) {
                const v = _.constant(aid)?;
                if (v.is_known()) any_known = true;
                args.append(v)?;
            }
            if (any_known) {
                let res = _.call_function(fv.func, fv.around, args.items, Value.clone_from(_.allocator, holder)?)?;
                res.~init();
            }
        }
    }
    fn method_of_global(name: []const u8): Value! {
        let found_idx: usize? = null; let i: usize = 0;
        while (i < _.properties_of_globals.items.len) : (i += 1) {
            const gp = _.properties_of_globals.items[i];
            if (gp.global.is_prototype_of_class() && std.mem.eql(u8, gp.key.items, name)) {
                if (found_idx != null) return .Unknown;
                found_idx = i;
            }
        }
        if (idx := found_idx) {
            switch (_.properties_of_globals.items[idx].value) {
                .Function fv => return Value{ Function: fv },
                else => return .Unknown,
            }
        }
        return .Unknown;
    }
    fn construct_with_constants(*_): void! {
        if (_.evaluating_methods.items.len == 0) return;
        let ctors = std.array_list.Managed(FnId).init(_.allocator); defer ctors.deinit();
        for (pair of _.evaluating_methods.items) { if (!_.has_fn(ctors.items, pair.owner)) ctors.append(pair.owner)?; }
        _.renew_allowance(); const outer = _.current;
        for (expr of _.hir.exprs) {
            const call_id: CallId = switch (expr.kind) { .New cid => cid, else => continue };
            if (call_id >= _.hir.calls.len) continue;
            const site = _.hir.calls[call_id]; const callee = _.hir.skip_type_assertions(site.callee);
            if (callee >= _.hir.exprs.len) continue;
            const name: Atom = switch (_.hir.exprs[callee].kind) { .Ident nm => nm, else => continue };
            for (ctor of ctors.items) {
                const around = _.get_closure(ctor) ?? continue; _.current = around;
                let cur_val = _.read(name)?;
                const matches = switch (cur_val) { .Function fv => fv.func == ctor && fv.around == around, else => false };
                cur_val.~init();
                if (!matches) continue;
                let args = std.array_list.Managed(Value).init(_.allocator);
                defer { for (*a of args.items) a.~init(); args.deinit(); }
                for (aid of _.hir.expr_slice(site.args)) args.append(_.constant(aid)?)?;
                let inst = _.construct(ctor, around, args.items)?; defer inst.~init();
                _.call_evaluating_methods(ctor, inst)?;
            }
        }
        _.current = outer;
    }
    fn call_evaluating_methods(*_, ctor: FnId, inst: Value): void! {
        let i: usize = 0;
        while (i < _.evaluating_methods.items.len) : (i += 1) {
            const pair = _.evaluating_methods.items[i];
            if (pair.owner != ctor) continue;
            const around = _.get_closure(pair.method) ?? continue;
            const pcount = if (pair.method < _.hir.fns.len) _.hir.fns[pair.method].params.len else 0;
            let args = std.array_list.Managed(Value).init(_.allocator);
            defer { for (*a of args.items) a.~init(); args.deinit(); }
            let k: usize = 0;
            while (k < pcount) : (k += 1) args.append(.Unknown)?;
            let r = _.call_function(pair.method, around, args.items, Value.clone_from(_.allocator, inst)?)?; r.~init();
        }
    }
    fn constant(expr: ExprId): Value! {
        const id = _.hir.skip_type_assertions(expr);
        if (id >= _.hir.exprs.len) return .Unknown;
        return switch (_.hir.exprs[id].kind) {
            .Null => .Null, .True => Value{ Boolean: true },
            .False => Value{ Boolean: false },
            .Number idx => if (idx < _.hir.numbers.len) Value{ Number: _.hir.numbers[idx] } else .Unknown,
            .String text => Value.from_string(_.allocator, _.atoms.bytes(text))?, else => .Unknown,
        };
    }
    fn construct(*_, func: FnId, around: EnvironmentId, args: []const Value): Value! {
        let inst = _.create(Object.instance(_.allocator, func))?;
        let res = _.call_function(func, around, args, Value.clone_from(_.allocator, inst)?)?;
        switch (res) {
            .Object => { inst.~init(); return res; }
            else => { res.~init(); return inst; }
        }
    }
    fn has_evaluating_methods(ctor: FnId): bool {
        for (pair of _.evaluating_methods.items) { if (pair.owner == ctor) return true; }
        return false;
    }
    fn set_on_prototype(*_, ctor: FnId, key: []const u8, value: Value): void! {
        switch (value) {
            .Function fv => { if (_.has_fn(_.evaluating.items, fv.func)) _.evaluating_methods.append(MethodOwnerPair{ owner: ctor, method: fv.func })?; }
            else => {},
        }
        for (*pr of _.prototypes.items) {
            if (pr.ctor == ctor && std.mem.eql(u8, pr.key.items, key)) {
                pr.value.~init(); pr.value = value;
                return;
            }
        }
        _.prototypes.append(ProtoProp{ ctor: ctor, key: dup_bytes(_.allocator, key)?, value: value })?;
    }
    fn eval_class(*_, cid: ClassId): Value! {
        if (cid >= _.hir.classes.len) return .Unknown;
        const cls = _.hir.classes[cid]; const cur = _.current;
        let ctor_opt: FnId? = null;
        for (mem of cls.members) {
            if (mem.func == ID_NONE || mem.func >= _.hir.fns.len) continue;
            const has_body = switch (_.hir.fns[mem.func].body) { .None => false, else => true };
            if (!has_body) continue;
            _.set_closure(mem.func, cur)?;
            if (mem.kind == .Constructor) ctor_opt = mem.func;
        }
        const ctor = ctor_opt ?? return .Unknown;
        for (mem of cls.members) {
            if (mem.kind == .Method && (mem.flags & FLAG_STATIC) == 0 && _.get_closure(mem.func) != null) {
                switch (mem.key) {
                    .Name nm => _.set_on_prototype(ctor, _.atoms.bytes(nm), Value{ Function: FunctionVal{ func: mem.func, around: cur } })?,
                    else => {},
                }
            }
        }
        return Value{ Function: FunctionVal{ func: ctor, around: cur } };
    }
    fn pays(*_, cost: usize): bool {
        if (_.repetitions == 0) return true;
        const c: u32 = if (cost > 0xFFFF_FFFF) 0xFFFF_FFFF else u32(cost);
        if (_.allowance >= c) { _.allowance -= c; return true; }
        _.allowance = 0; return false;
    }
    fn pays_for_text(*_, length: usize): bool {
        _.repetitions += 1; const ok = _.pays(length / 16 + 1);
        _.repetitions -= 1; return ok;
    }
    fn string(*_, text: std.array_list.Managed(u8)): Value! {
        if (_.pays_for_text(text.items.len)) return Value{ String: text };
        let drop_t = text; drop_t.deinit(); return .Unknown;
    }
    fn create(*_, move obj: Object): Value! {
        if (!_.pays(obj.size() + 1)) {
            obj.~init(); return .Unknown;
        }
        const id = _.objects.items.len; _.objects.append(obj)?;
        return Value{ Object: id };
    }
    fn create_array(*_, elems: std.array_list.Managed(Value)): Value! { return _.create(Object.array(_.allocator, elems)); }
    fn elements_of(value: Value): (std.array_list.Managed(Value)?)! {
        switch (value) {
            .Object id => {
                if (id >= _.objects.items.len) return null;
                const o = _.objects.items[id];
                if (!o.kind.eql(.Array) || o.is_open) return null;
                let out = std.array_list.Managed(Value).init(_.allocator);
                errdefer { for (*v of out.items) v.~init(); out.deinit(); }
                for (el of o.elements.items) out.append(Value.clone_from(_.allocator, el)?)?; return out;
            }
            .String text => {
                for (b of text.items) { if (b >= 0x80) return null; }
                let out = std.array_list.Managed(Value).init(_.allocator);
                errdefer { for (*v of out.items) v.~init(); out.deinit(); }
                for (b of text.items) {
                    let s = std.array_list.Managed(u8).init(_.allocator); errdefer s.deinit(); s.append(b)?;
                    out.append(Value{ String: s })?;
                }
                return out;
            }
            else => return null,
        }
    }
    fn contents(place: Place): Contents! {
        switch (place) {
            .Variable vp => {
                const env = _.environments.items[vp.env];
                if (idx := env.get_index(vp.name)) {
                    return Contents{ Variable: Value.clone_from(_.allocator, env.variables.items[idx].value)? };
                }
                return Contents{ Variable: null };
            }
            .Object id => return Contents{ Object: Object.clone_from(_.allocator, _.objects.items[id])? },
        }
    }
    fn restore(*_, place: Place, move saved: Contents): void! {
        switch (place) {
            .Variable vp => {
                switch (saved) {
                    .Variable val_opt => {
                        if (v := val_opt) _.environments.items[vp.env].insert(vp.name, v)?
                        else _.environments.items[vp.env].remove(vp.name);
                    }
                    .Object o => { let d = o; d.~init(); }
                }
            }
            .Object id => {
                switch (saved) {
                    .Object o => { _.objects.items[id].~init(); _.objects.items[id] = o; }
                    .Variable v => { if (val := v) { let d = val; d.~init(); } }
                }
            }
        }
    }
    fn note_write(*_, place: Place): void! {
        if (_.alternatives > 0) {
            switch (place) { .Object id => { * = _.pays(_.objects.items[id].size()); } else => {} }
            const before = _.contents(place)?;
            _.journal.append(JournalEntry{ place: place, before: before })?;
        }
    }
    fn declare(*_, env: EnvironmentId, name: Atom, value: Value): void! {
        _.note_write(Place{ Variable: VarPlace{ env: env, name: name } })?;
        _.environments.items[env].insert(name, value)?;
    }
    fn environment_of(name: Atom): EnvironmentId? {
        let at: EnvironmentId? = _.current;
        while (env_id := at) {
            if (_.environments.items[env_id].get_index(name) != null) return env_id;
            at = _.environments.items[env_id].parent;
        }
        return null;
    }
    fn function_environment(): EnvironmentId {
        let at = _.current;
        while (!_.environments.items[at].is_of_function) { at = _.environments.items[at].parent ?? 0; }
        return at;
    }
    fn enter_block(*_): EnvironmentId! {
        const outer = _.current; const idx = _.environments.items.len;
        _.environments.append(Environment.init(_.allocator, outer, false))?; _.current = idx;
        return outer;
    }
    fn note_import(*_, name: ImportedName): void! {
        if (name.export_name == ATOM_NONE && name.member == ATOM_NONE) return;
        for (ic of _.imported_constants.items) { if (imported_name_eql(ic.name, name)) return; }
        for (u of _.unknown_imports.items) { if (imported_name_eql(u, name)) return; }
        _.unknown_imports.append(name)?;
    }
    fn read(*_, name: Atom): Value! {
        if (env_id := _.environment_of(name)) {
            if (env_id == 0) {
                for (entry of _.imports.items) { if (entry.local == name) { _.note_import(entry.imported)?; break; } }
            }
            if (idx := _.environments.items[env_id].get_index(name)) {
                return Value.clone_from(_.allocator, _.environments.items[env_id].variables.items[idx].value);
            }
            return .Unknown;
        }
        const s = _.atoms.bytes(name);
        if (std.mem.eql(u8, s, "undefined")) return .Undefined;
        if (std.mem.eql(u8, s, "NaN")) return Value{ Number: std.math.nan(f64) };
        if (std.mem.eql(u8, s, "Infinity")) return Value{ Number: std.math.inf(f64) };
        if (std.mem.eql(u8, s, "Object")) return Value{ Global: .Object };
        if (std.mem.eql(u8, s, "Array")) return Value{ Global: .Array };
        if (std.mem.eql(u8, s, "Date")) return Value{ Global: .Date };
        if (std.mem.eql(u8, s, "Number")) return Value{ Global: .Number };
        if (std.mem.eql(u8, s, "String")) return Value{ Global: .String };
        if (std.mem.eql(u8, s, "RegExp")) return Value{ Global: .RegExp };
        if (std.mem.eql(u8, s, "URL")) return Value{ Global: .Url };
        return .Unknown;
    }
    fn imported_member(*_, holder_expr: ExprId, member: Atom): (Value?)! {
        const id = _.hir.skip_type_assertions(holder_expr);
        if (id >= _.hir.exprs.len) return null;
        const local: Atom = switch (_.hir.exprs[id].kind) { .Ident nm => nm, else => return null };
        let holder_imp: ImportedName? = null;
        for (entry of _.imports.items) { if (entry.local == local) { holder_imp = entry.imported; break; } }
        const h = holder_imp ?? return null;
        if (_.environment_of(local) != 0) return null;
        for (ic of _.imported_constants.items) { if (imported_name_eql(ic.name, h)) return null; }
        const full = ImportedName{ import_id: h.import_id, export_name: h.export_name, member: member };
        _.note_import(full)?;
        for (ic of _.imported_constants.items) { if (imported_name_eql(ic.name, full)) return Value.clone_from(_.allocator, ic.value)?; }
        return null;
    }
    fn assign(*_, name: Atom, value: Value): void! {
        const env = _.environment_of(name) ?? GLOBAL_ENVIRONMENT; _.declare(env, name, value)?;
    }
    fn run_alternatives(*_, alts: []const Alternative): CompletionValue! {
        const first = _.journal.items.len; _.alternatives += 1;
        let results = std.array_list.Managed(AltResult).init(_.allocator);
        defer { for (*r of results.items) r.~init(); results.deinit(); }
        for (alt of alts) {
            let comp: Completion = .Normal; let val: Value = .Undefined;
            switch (alt) {
                .Nothing => {},
                .Statement s => comp = _.statement(s)?, .Statements list => comp = _.statements(list)?,
                .Expression e => { val.~init(); val = _.expression(e)?; }
                .Iteration it => {
                    comp = _.statement(it.body)?;
                    if (it.update != ID_NONE) { let uv = _.expression(it.update)?; uv.~init(); }
                }
            }
            let finals = std.array_list.Managed(FinalEntry).init(_.allocator); let ji = first;
            while (ji < _.journal.items.len) : (ji += 1) {
                const pl = _.journal.items[ji].place; let found_f = false;
                for (*fe of finals.items) {
                    if (fe.place.eql(pl)) { fe.contents.~init(); fe.contents = _.contents(pl)?; found_f = true; break; }
                }
                if (!found_f) finals.append(FinalEntry{ place: pl, contents: _.contents(pl)? })?;
            }
            while (_.journal.items.len > first) {
                let entry = _.journal.pop().?; _.restore(entry.place, entry.before)?;
            }
            results.append(AltResult{ completion: comp, value: val, finals: finals })?;
        }
        _.alternatives -= 1;
        let chosen_comp: Completion = if (results.items.len > 0) results.items[0].completion else .Normal;
        for (r of results.items) { if (r.completion.eql(.Normal)) { chosen_comp = .Normal; break; } }
        let places = std.array_list.Managed(Place).init(_.allocator); defer places.deinit();
        for (r of results.items) {
            if (!r.completion.eql(chosen_comp)) continue;
            for (fe of r.finals.items) {
                let exists = false;
                for (p of places.items) { if (p.eql(fe.place)) { exists = true; break; } }
                if (!exists) places.append(fe.place)?;
            }
        }
        for (pl of places.items) {
            let merged_opt: Contents? = null;
            for (r of results.items) {
                if (!r.completion.eql(chosen_comp)) continue;
                let cur_c: Contents? = null;
                for (fe of r.finals.items) { if (fe.place.eql(pl)) { cur_c = Contents.clone_from(_.allocator, fe.contents)?; break; } }
                const c = cur_c ?? _.contents(pl)?;
                if (prev := merged_opt) {
                    const next_m = merge_contents(_.allocator, prev, c)?; let d1 = move prev; d1.~init();
                    let d2 = move c; d2.~init(); merged_opt = next_m;
                } else { merged_opt = c; }
            }
            if (m := merged_opt) {
                _.note_write(pl)?; _.restore(pl, m)?;
            }
        }
        let first_val_opt: Value? = null; let all_eq = true;
        for (r of results.items) {
            if (!r.completion.eql(chosen_comp)) continue;
            if (fv := first_val_opt) {
                if (!r.value.eql(fv)) { all_eq = false; break; }
            } else { first_val_opt = Value.clone_from(_.allocator, r.value)?; }
        }
        let final_val: Value = .Undefined;
        if (fv := first_val_opt) { if (all_eq) final_val = fv else { let d = move fv; d.~init(); final_val = .Unknown; } }
        return CompletionValue{ completion: chosen_comp, value: final_val };
    }
    fn run(*_, func: FnId, around: EnvironmentId, args: []const Value, move recv_owned: Value): RunResult! {
        if (func >= _.hir.fns.len) {
            recv_owned.~init();
            return RunResult{ env: around, value: .Unknown };
        }
        const fnode = _.hir.fns[func]; let prev_returned = _.returned;
        _.returned = null; const outer = _.current;
        const next_recv = if (fnode.kind == .Arrow) Value.clone_from(_.allocator, _.receiver)? else recv_owned;
        if (fnode.kind == .Arrow) { recv_owned.~init(); }
        let outer_recv = _.receiver; _.receiver = next_recv;
        if (!_.has_fn(_.entered.items, func)) _.entered.append(func)?;
        const own_env = _.environments.items.len; _.environments.append(Environment.init(_.allocator, around, true))?;
        _.current = own_env;
        if (fnode.name != ATOM_NONE && fnode.name != KNOWN_EMPTY) {
            _.declare(own_env, fnode.name, Value{ Function: FunctionVal{ func: func, around: around } })?;
        }
        _.declare(own_env, KNOWN_ARGUMENTS, .Unknown)?; let idx: usize = 0;
        while (idx < fnode.params.len) : (idx += 1) {
            const param = fnode.params[idx];
            if ((param.flags & FLAG_REST) != 0) {
                let rest: Value = .Unknown;
                if (args.len > 0) {
                    let elems = std.array_list.Managed(Value).init(_.allocator); let k = idx;
                    while (k < args.len) : (k += 1) elems.append(Value.clone_from(_.allocator, args[k])?)?;
                    rest = _.create_array(elems)?;
                }
                _.bind(param.pat, rest, null)?; break;
            }
            let given: Value = if (idx < args.len) Value.clone_from(_.allocator, args[idx])?
                else if (args.len == 0) .Unknown else .Undefined;
            if (given.is_undefined() && param.default_expr != ID_NONE) {
                given.~init(); given = _.expression(param.default_expr)?;
            }
            _.bind(param.pat, given, null)?;
        }
        let result: Value = .Unknown;
        switch (fnode.body) {
            .None => {}, .Expr ex => result = _.expression(ex)?,
            .Block body => {
                _.hoist(body)?; const comp = _.statements(body)?;
                let ret = _.returned; _.returned = null;
                if (comp.eql(.Return)) {
                    if (rv := ret) result = rv;
                } else if (comp.eql(.Normal) && ret == null) {
                    result = .Undefined;
                } else if (rv := ret) { let d = move rv; d.~init(); }
            }
        }
        _.current = outer;
        if (*r := _.returned) r.~init();
        _.returned = prev_returned; _.receiver.~init();
        _.receiver = outer_recv;
        return RunResult{ env: own_env, value: result };
    }
    fn call_function(*_, func: FnId, around: EnvironmentId, args: []const Value, move receiver: Value): Value! {
        if (func >= _.hir.fns.len) { receiver.~init(); return .Unknown; }
        const fnode = _.hir.fns[func];
        if ((fnode.flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) { receiver.~init(); return .Unknown; }
        let is_inst = false;
        switch (receiver) {
            .Object oid => { if (oid < _.objects.items.len) switch (_.objects.items[oid].kind) { .Instance => is_inst = true, else => {} } }
            else => {},
        }
        if (args.len > 0 && !is_inst) {
            let any_known = false;
            for (a of args) { if (a.is_known()) { any_known = true; break; } }
            if (!any_known) { receiver.~init(); return .Unknown; }
        }
        if (_.depth + 4 >= MAX_DEPTH || _.allowance == 0) { receiver.~init(); return .Unknown; }
        const undef_arg: [1]Value = [ .Undefined ];
        const handed: []const Value = if (args.len == 0) undef_arg[0..1] else args;
        const share = @min(@max(_.allowance / 4, 1), _.allowance); const rest = _.allowance - share;
        _.allowance = share; _.repetitions += 1;
        _.depth += 4; let run_res = _.run(func, around, handed, receiver)?;
        _.depth -= 4; _.repetitions -= 1;
        const exhausted = _.allowance == 0; _.allowance += rest;
        if (exhausted) { run_res.~init(); return .Unknown; }
        return run_res.value;
    }
    fn call_value(*_, callee: Value, args: []const Value, move receiver: Value): Value! {
        switch (callee) {
            .Function fv => return _.call_function(fv.func, fv.around, args, receiver),
            .Global g => {
                receiver.~init();
                switch (g) {
                    .String => {
                        if (args.len == 0) return Value.from_string(_.allocator, "");
                        switch (args[0]) {
                            .Function => {
                                if (src := _.text_of(args[0])?) return Value{ String: src };
                                return .Unknown;
                            }
                            else => {
                                if (txt := args[0].to_text(_.allocator)?) return Value{ String: txt };
                                return .Unknown;
                            }
                        }
                    }
                    .RegExp => return _.create_pattern(args), .Array => return _.create_array_of(args),
                    .Require => {
                        if (args.len >= 1) {
                            if (spec := args[0].as_string()) { if (mg := Global.of_module(spec)) return Value{ Global: mg }; }
                        }
                        return .Unknown;
                    }
                    .RequireResolve => {
                        if (args.len == 1) {
                            if (spec := args[0].as_string()) {
                                if (is_relative_path(spec)) return _.join_path(parent_directory(_.beside.path), spec);
                                if (std.mem.startsWith(u8, spec, "/")) {
                                    let p = join_from_argument(_.allocator, "/", spec[1..])?;
                                    _.whole_paths.append(dup_bytes(_.allocator, p.items)?)?;
                                    return Value{ Path: p };
                                }
                            }
                        }
                        return .Unknown;
                    }
                    .ReadFileSync => return _.read_file(args),
                    .PathDirname => {
                        if (args.len == 1) {
                            switch (args[0]) { .Path p => return Value.from_path(_.allocator, parent_directory(p.items)), else => {} }
                        }
                        return .Unknown;
                    }
                    .PathJoin => {
                        if (args.len == 0) return .Unknown;
                        let joined = switch (args[0]) { .Path p => dup_bytes(_.allocator, p.items)?, else => return .Unknown };
                        errdefer joined.deinit(); let i: usize = 1;
                        while (i < args.len) : (i += 1) {
                            const part_opt = args[i].as_string();
                            if (part_opt == null) { joined.deinit(); return .Unknown; }
                            let next = _.join_path(joined.items, part_opt.?)?;
                            switch (next) {
                                .Path np => { joined.deinit(); joined = np; }
                                else => { next.~init(); joined.deinit(); return .Unknown; }
                            }
                        }
                        return Value{ Path: joined };
                    }
                    .FileUrlToPath => {
                        if (args.len == 1) { switch (args[0]) { .Path p => return Value.from_path(_.allocator, p.items), else => {} } }
                        return .Unknown;
                    }
                    else => return .Unknown,
                }
            }
            .Evaluated => { receiver.~init(); return _.create(Object.unseen(_.allocator)); }
            else => { receiver.~init(); return .Unknown; }
        }
    }
    fn join_path(folder: []const u8, relative: []const u8): Value! {
        if (relative.len == 0 || relative[0] == '/') return .Unknown;
        return Value{ Path: join_from_argument(_.allocator, folder, relative)? };
    }
    fn read_file(*_, args: []const Value): Value! {
        if (args.len == 0) return .Unknown;
        const path = switch (args[0]) { .Path p => p.items, else => return .Unknown };
        let enc: Value = .Undefined;
        if (args.len >= 2) {
            switch (args[1]) {
                .Object oid => { if (oid < _.objects.items.len) enc = _.objects.items[oid].get(_.allocator, "encoding")?; }
                else => enc = Value.clone_from(_.allocator, args[1])?,
            }
        }
        defer enc.~init(); let is_text = false;
        switch (enc) {
            .Undefined, .Null => is_text = false,
            .String s => {
                if (std.mem.eql(u8, s.items, "utf8") || std.mem.eql(u8, s.items, "utf-8") ||
                    std.mem.eql(u8, s.items, "UTF-8") || std.mem.eql(u8, s.items, "UTF8")) is_text = true
                else return .Unknown;
            }
            else => return .Unknown,
        }
        for (entry of _.files.items) {
            if (std.mem.eql(u8, entry.path.items, path)) {
                if (c := entry.contents) return if (is_text) Value.from_string(_.allocator, c.items) else Value.from_contents(_.allocator, c.items);
                return .Unknown;
            }
        }
        let read_opt: std.array_list.Managed(u8)? = null;
        if (_.beside.allow_disk_read && std.mem.indexOfScalar(u8, path, 0) == null) {
            const opened = std.fs.cwd().openFile(path, .{}) catch null;
            if (f := opened) {
                defer f.close(); let buf = std.array_list.Managed(u8).init(_.allocator);
                let chunk: [4096]u8 = undefined; let ok = true;
                while (true) {
                    const n = f.read(&chunk) catch { ok = false; break; };
                    if (n == 0) break;
                    buf.appendSlice(chunk[0..n])?;
                }
                if (ok && std.unicode.utf8ValidateSlice(buf.items)) read_opt = buf else buf.deinit();
            }
        }
        const len = if (c := read_opt) c.items.len else 0; _.text_allowance += len * TEXT_PER_SOURCE;
        const added: u32 = if (len > 0x3FFF_FFFF) 0xFFFF_FFFF else u32(4 * len); _.allowance = _.allowance +| added;
        let cached_opt: std.array_list.Managed(u8)? = if (c := read_opt) dup_bytes(_.allocator, c.items)? else null;
        _.files.append(FileCacheEntry{ path: dup_bytes(_.allocator, path)?, contents: cached_opt })?;
        if (c := read_opt) return if (is_text) Value{ String: c } else Value{ Contents: c };
        return .Unknown;
    }
    fn has_own_property(obj_opt: Value?, key_opt: Value?): Value! {
        const obj = obj_opt ?? return .Unknown; const key_v = key_opt ?? return .Unknown;
        const oid = switch (obj) { .Object id => id, else => return .Unknown };
        const key = key_v.as_string() ?? return .Unknown;
        if (oid >= _.objects.items.len) return .Unknown;
        let keys_opt = _.objects.items[oid].keys(_.allocator)?; let keys = keys_opt ?? return .Unknown;
        defer { for (*k of keys.items) k.deinit(); keys.deinit(); }
        for (k of keys.items) { if (std.mem.eql(u8, k.items, key)) return Value{ Boolean: true }; }
        return Value{ Boolean: false };
    }
    fn create_array_of(*_, args: []const Value): Value! {
        if (args.len == 1) {
            switch (args[0]) {
                .Number n => {
                    if (n >= 0.0 && n < 1024.0 && n == @trunc(n)) {
                        const count = @as(usize, @intFromFloat(n));
                        let elems = std.array_list.Managed(Value).init(_.allocator); let i: usize = 0;
                        while (i < count) : (i += 1) elems.append(.Undefined)?; return _.create_array(elems);
                    }
                    return .Unknown;
                }
                .Unknown => return .Unknown,
                else => {},
            }
        }
        let elems = std.array_list.Managed(Value).init(_.allocator);
        for (a of args) elems.append(Value.clone_from(_.allocator, a)?)?; return _.create_array(elems);
    }
    fn create_pattern(args: []const Value): Value! {
        if (args.len == 0) return .Unknown;
        const src = args[0].as_string() ?? return .Unknown; let flags: []const u8 = "";
        if (args.len >= 2) {
            switch (args[1]) {
                .Undefined => flags = "", .String s => flags = s.items,
                else => return .Unknown,
            }
        }
        return pattern_of(_.allocator, src, flags);
    }
    fn hoist(*_, list: IdList): void! {
        for (stmt of _.hir.stmt_slice(list)) _.hoist_vars(stmt, 0)?; _.hoist_functions(list)?;
    }
    fn hoist_functions(*_, list: IdList): void! {
        for (stmt of _.hir.stmt_slice(list)) {
            if (stmt >= _.hir.stmts.len) continue;
            switch (_.hir.stmts[stmt].kind) {
                .Fn func => {
                    if (func >= _.hir.fns.len) continue;
                    const has_body = switch (_.hir.fns[func].body) { .None => false, else => true };
                    if (has_body) {
                        const cur = _.current; _.set_closure(func, cur)?;
                        _.set_end(func, _.hir.stmts[stmt].loc.end)?;
                        _.declare(cur, _.hir.fns[func].name, Value{ Function: FunctionVal{ func: func, around: cur } })?;
                    }
                }
                else => {},
            }
        }
    }
    fn hoist_vars(*_, stmt: StmtId, depth: u32): void! {
        if (stmt == ID_NONE || stmt >= _.hir.stmts.len || depth > MAX_DEPTH || !_.pays(1)) return;
        switch (_.hir.stmts[stmt].kind) {
            .Var decls => {
                for (d of decls) {
                    if (d.kind == .Var && d.pat < _.hir.pats.len) {
                        switch (_.hir.pats[d.pat].kind) {
                            .Ident nm => { if (_.environments.items[_.current].get_index(nm) == null) _.declare(_.current, nm, .Undefined)?; }
                            else => {},
                        }
                    }
                }
            }
            .If s => { _.hoist_vars(s.yes, depth + 1)?; _.hoist_vars(s.no, depth + 1)?; }
            .For s => { _.hoist_vars(s.init_stmt, depth + 1)?; _.hoist_vars(s.body, depth + 1)?; }
            .ForIn s => { _.hoist_vars(s.left, depth + 1)?; _.hoist_vars(s.body, depth + 1)?; }
            .ForOf s => { _.hoist_vars(s.left, depth + 1)?; _.hoist_vars(s.body, depth + 1)?; }
            .While s => _.hoist_vars(s.body, depth + 1)?, .DoWhile s => _.hoist_vars(s.body, depth + 1)?,
            .Labeled s => _.hoist_vars(s.body, depth + 1)?, .With body => _.hoist_vars(body, depth + 1)?,
            .Block list => { for (st of _.hir.stmt_slice(list)) _.hoist_vars(st, depth + 1)?; }
            .Switch s => { for (cs of s.cases) { for (st of _.hir.stmt_slice(cs.body)) _.hoist_vars(st, depth + 1)?; } }
            .Try s => { _.hoist_vars(s.block, depth + 1)?; _.hoist_vars(s.handler, depth + 1)?; _.hoist_vars(s.finalizer, depth + 1)?; }
            else => {},
        }
    }
    fn bind(*_, pat: PatId, move value: Value, kind: VarKind?): void! {
        if (pat == ID_NONE || pat >= _.hir.pats.len) { value.~init(); return; }
        switch (_.hir.pats[pat].kind) {
            .Missing => value.~init(),
            .Ident name => {
                const env = if (k := kind) (if (k == .Var) _.function_environment() else _.current) else _.current;
                _.declare(env, name, value)?;
            }
            .Object props => {
                defer value.~init();
                for (prop of props) {
                    let prop_val: Value = .Unknown;
                    if (!prop.is_rest) { switch (prop.key) { .Name nm => prop_val = _.property(value, _.atoms.bytes(nm))?, else => {} } }
                    if (prop_val.is_undefined() && prop.default_expr != ID_NONE) { prop_val.~init(); prop_val = _.expression(prop.default_expr)?; }
                    _.bind(prop.value, prop_val, kind)?;
                }
            }
            .Array elems => {
                let el_opt = _.elements_of(value)?; value.~init();
                defer { if (*el := el_opt) { for (*v of el.items) v.~init(); el.deinit(); } }
                let idx: usize = 0;
                while (idx < elems.len) : (idx += 1) {
                    const elem = elems[idx];
                    if (elem.pat == ID_NONE) continue;
                    let elem_val: Value = .Unknown;
                    if (el := el_opt) {
                        if (elem.is_rest) {
                            let rest = std.array_list.Managed(Value).init(_.allocator); let k = idx;
                            while (k < el.items.len) : (k += 1) rest.append(Value.clone_from(_.allocator, el.items[k])?)?;
                            elem_val = _.create_array(rest)?;
                        } else if (idx < el.items.len) {
                            elem_val = Value.clone_from(_.allocator, el.items[idx])?;
                        } else { elem_val = .Undefined; }
                    }
                    if (elem_val.is_undefined() && elem.default_expr != ID_NONE) { elem_val.~init(); elem_val = _.expression(elem.default_expr)?; }
                    _.bind(elem.pat, elem_val, kind)?;
                }
            }
        }
    }
    fn statements(*_, list: IdList): Completion! {
        for (stmt of _.hir.stmt_slice(list)) {
            const comp = _.statement(stmt)?;
            if (!comp.eql(.Normal)) return comp;
        }
        return .Normal;
    }
    fn block(*_, list: IdList): Completion! {
        let has_own = false;
        for (stmt of _.hir.stmt_slice(list)) {
            if (stmt < _.hir.stmts.len) { switch (_.hir.stmts[stmt].kind) { .Var, .Fn, .Class => { has_own = true; break; } else => {} } }
        }
        if (!has_own) return _.statements(list);
        const outer = _.enter_block()?; _.hoist_functions(list)?;
        const comp = _.statements(list)?; _.current = outer;
        return comp;
    }
    fn statement(*_, stmt: StmtId): Completion! {
        if (stmt == ID_NONE || stmt >= _.hir.stmts.len) return .Normal;
        if (_.depth >= MAX_DEPTH || !_.pays(1)) return .Throw;
        _.depth += 1; const comp = _.statement_of_kind(stmt)?;
        _.depth -= 1; return comp;
    }
    fn statement_of_kind(*_, stmt: StmtId): Completion! {
        switch (_.hir.stmts[stmt].kind) {
            .Expr ex => { let v = _.expression(ex)?; v.~init(); return .Normal; }
            .ExportDefault ex => { let v = _.expression(ex)?; v.~init(); return .Normal; }
            .Var decls => {
                for (d of decls) {
                    if (d.init_expr == ID_NONE) {
                        if (d.kind != .Var) _.bind(d.pat, .Undefined, d.kind)?;
                        continue;
                    }
                    const val = _.expression(d.init_expr)?; _.bind(d.pat, val, d.kind)?;
                }
                return .Normal;
            }
            .Class cid => {
                const nm = if (cid < _.hir.classes.len) _.hir.classes[cid].name else ATOM_NONE;
                const val = _.eval_class(cid)?; _.declare(_.current, nm, val)?;
                return .Normal;
            }
            .Return ex => {
                let val: Value = if (ex != ID_NONE) _.expression(ex)? else .Undefined;
                if (earlier := _.returned) {
                    if (!earlier.eql(val)) {
                        let d1 = move earlier; d1.~init(); val.~init();
                        _.returned = .Unknown;
                    } else { val.~init(); }
                } else { _.returned = val; }
                return .Return;
            }
            .Throw ex => { let v = _.expression(ex)?; v.~init(); return .Throw; } .Break lbl => return Completion{ Break: lbl },
            .Continue lbl => return Completion{ Continue: lbl }, .Block list => return _.block(list),
            .If s => {
                let tv = _.expression(s.test_expr)?; const tb = tv.to_boolean();
                tv.~init();
                if (b := tb) return if (b) _.statement(s.yes) else _.statement(s.no);
                const no_alt: Alternative = if (s.no != ID_NONE) Alternative{ Statement: s.no } else .Nothing;
                const alts: [2]Alternative = [ Alternative{ Statement: s.yes }, no_alt ];
                let r = _.run_alternatives(alts[0..2])?; const comp = r.completion;
                r.~init(); return comp;
            }
            .Labeled s => {
                const comp = _.statement(s.body)?;
                switch (comp) { .Break left => { if (left == s.label) return .Normal; } else => {} }
                return comp;
            }
            .For s => {
                const outer = _.enter_block()?; * = _.statement(s.init_stmt)?;
                const comp = _.repeat(s.test_expr, s.body, s.update, true)?; _.current = outer;
                return comp;
            }
            .While s => return _.repeat(s.test_expr, s.body, ID_NONE, true),
            .DoWhile s => return _.repeat(s.test_expr, s.body, ID_NONE, false),
            .ForOf s => {
                let iter_v = _.expression(s.expr)?; let vals = _.elements_of(iter_v)?;
                iter_v.~init(); return _.for_each(s.left, vals, s.body);
            }
            .ForIn s => {
                let obj_v = _.expression(s.expr)?; let vals_opt: std.array_list.Managed(Value)? = null;
                switch (obj_v) {
                    .Object oid => {
                        if (oid < _.objects.items.len) {
                            if (ks := _.objects.items[oid].keys(_.allocator)?) {
                                let vs = std.array_list.Managed(Value).init(_.allocator);
                                for (k of ks.items) vs.append(Value{ String: k })?;
                                let drop_ks = ks; drop_ks.deinit(); vals_opt = vs;
                            }
                        }
                    }
                    .Undefined, .Null => vals_opt = std.array_list.Managed(Value).init(_.allocator),
                    else => {},
                }
                obj_v.~init(); return _.for_each(s.left, vals_opt, s.body);
            }
            .Switch s => {
                let val = _.expression(s.expr)?; defer val.~init();
                let first_idx: usize? = null; let idx: usize = 0;
                while (idx < s.cases.len) : (idx += 1) {
                    const cs = s.cases[idx];
                    if (cs.test_expr == ID_NONE) continue;
                    let cand = _.expression(cs.test_expr)?; const eq_opt = cand.is_identical(val);
                    cand.~init();
                    if (eq := eq_opt) {
                        if (eq) { first_idx = idx; break; }
                    } else {
                        for (all_cs of s.cases) {
                            const alts: [2]Alternative = [ Alternative{ Statements: all_cs.body }, .Nothing ];
                            let r = _.run_alternatives(alts[0..2])?; r.~init();
                        }
                        return .Normal;
                    }
                }
                if (first_idx == null) {
                    let di: usize = 0;
                    while (di < s.cases.len) : (di += 1) { if (s.cases[di].test_expr == ID_NONE) { first_idx = di; break; } }
                }
                if (start := first_idx) {
                    let ci = start;
                    while (ci < s.cases.len) : (ci += 1) {
                        const comp = _.statements(s.cases[ci].body)?;
                        if (comp.eql(.Normal)) continue;
                        switch (comp) { .Break lbl => { if (lbl == ATOM_NONE) return .Normal; } else => {} }
                        return comp;
                    }
                }
                return .Normal;
            }
            .Try s => {
                let comp = _.statement(s.block)?;
                if (comp.eql(.Throw) && s.handler != ID_NONE) comp = .Normal;
                if (s.handler != ID_NONE) {
                    const alts: [2]Alternative = [ .Nothing, Alternative{ Statement: s.handler } ];
                    let r = _.run_alternatives(alts[0..2])?; r.~init();
                }
                const fin = _.statement(s.finalizer)?; return if (fin.eql(.Normal)) comp else fin;
            }
            else => return .Normal,
        }
    }
    fn repeat(*_, test_expr: ExprId, body: StmtId, update: ExprId, tests_first: bool): Completion! {
        _.repetitions += 1; let is_tested = tests_first;
        let comp: Completion = .Normal;
        while (true) {
            if (!_.pays(1)) { comp = .Throw; break; }
            const check_now = is_tested; is_tested = true;
            if (check_now && test_expr != ID_NONE) {
                let tv = _.expression(test_expr)?; const tb = tv.to_boolean();
                tv.~init();
                if (b := tb) {
                    if (!b) { comp = .Normal; break; }
                } else {
                    const alts: [2]Alternative = [ .Nothing, Alternative{ Iteration: IterAlt{ body: body, update: update } } ];
                    let r = _.run_alternatives(alts[0..2])?; r.~init();
                    comp = .Normal; break;
                }
            }
            const bc = _.statement(body)?; let keep_going = false;
            switch (bc) {
                .Normal => keep_going = true,
                .Continue lbl => { if (lbl == ATOM_NONE) keep_going = true else { comp = bc; break; } }
                .Break lbl => { comp = if (lbl == ATOM_NONE) .Normal else bc; break; }
                else => { comp = bc; break; }
            }
            if (!keep_going) break;
            if (update != ID_NONE) { let uv = _.expression(update)?; uv.~init(); }
        }
        _.repetitions -= 1; return comp;
    }
    fn for_each(*_, left: StmtId, values_opt: std.array_list.Managed(Value)?, body: StmtId): Completion! {
        if (values_opt == null) {
            const outer = _.enter_block()?; _.bind_left(left, .Unknown)?;
            const alts: [2]Alternative = [ .Nothing, Alternative{ Statement: body } ];
            let r = _.run_alternatives(alts[0..2])?; r.~init();
            _.current = outer; return .Normal;
        }
        let values = values_opt.?;
        defer { for (*v of values.items) v.~init(); values.deinit(); }
        _.repetitions += 1; let result: Completion = .Normal;
        for (val of values.items) {
            const outer = _.enter_block()?; _.bind_left(left, Value.clone_from(_.allocator, val)?)?;
            const comp = _.statement(body)?; _.current = outer;
            switch (comp) {
                .Normal => {},
                .Continue lbl => { if (lbl != ATOM_NONE) { result = comp; break; } }
                .Break lbl => { if (lbl != ATOM_NONE) result = comp; break; }
                else => { result = comp; break; }
            }
        }
        _.repetitions -= 1; return result;
    }
    fn bind_left(*_, left: StmtId, move value: Value): void! {
        if (left == ID_NONE || left >= _.hir.stmts.len) { value.~init(); return; }
        switch (_.hir.stmts[left].kind) {
            .Var decls => {
                defer value.~init();
                for (d of decls) _.bind(d.pat, Value.clone_from(_.allocator, value)?, d.kind)?;
            }
            .Expr target => _.store(target, value)?, else => value.~init(),
        }
    }
    fn expression(*_, expr: ExprId): Value! {
        if (expr == ID_NONE || expr >= _.hir.exprs.len || _.depth >= MAX_DEPTH || !_.pays(1)) return .Unknown;
        _.depth += 1; const val = _.expression_of_kind(_.hir.skip_type_assertions(expr))?;
        _.depth -= 1; return val;
    }
    fn expression_of_kind(*_, expr: ExprId): Value! {
        if (expr >= _.hir.exprs.len) return .Unknown;
        switch (_.hir.exprs[expr].kind) {
            .Ident nm => return _.read(nm), .This => return Value.clone_from(_.allocator, _.receiver),
            .Class cid => return _.eval_class(cid), .Null => return .Null,
            .True => return Value{ Boolean: true }, .False => return Value{ Boolean: false },
            .Number idx => return if (idx < _.hir.numbers.len) Value{ Number: _.hir.numbers[idx] } else .Unknown,
            .String text_atom => {
                const s = _.atoms.bytes(text_atom);
                return if (_.pays(s.len / 16)) Value.from_string(_.allocator, s) else .Unknown;
            }
            .Regex r => return pattern_of(_.allocator, _.atoms.bytes(r.pattern), _.atoms.bytes(r.flags)),
            .Template tmpl => {
                const texts = _.hir.atom_slice(tmpl.texts); const subs = _.hir.expr_slice(tmpl.exprs);
                let joined = std.array_list.Managed(u8).init(_.allocator); errdefer joined.deinit();
                let is_known = true; let path_opt: std.array_list.Managed(u8)? = null;
                defer { if (*p := path_opt) p.deinit(); }
                if (texts.len > 0) joined.appendSlice(_.atoms.bytes(texts[0]))?;
                let i: usize = 0;
                while (i < subs.len) : (i += 1) {
                    let sv = _.expression(subs[i])?;
                    switch (sv) {
                        .Path p => {
                            if (joined.items.len == 0 && path_opt == null) { path_opt = p; }
                            else { p.deinit(); is_known = false; }
                        }
                        else => {
                            if (!is_known || !sv.is_known()) { is_known = false; }
                            else if (t := _.text_of(sv)?) { joined.appendSlice(t.items)?; let dt = t; dt.deinit(); }
                            else is_known = false; sv.~init();
                        }
                    }
                    if (i + 1 < texts.len) joined.appendSlice(_.atoms.bytes(texts[i + 1]))?;
                }
                if (!is_known) { joined.deinit(); return .Unknown; }
                if (p := path_opt) {
                    const res = append_to_path(_.allocator, p.items, joined.items)?; joined.deinit();
                    return res;
                }
                return _.string(joined);
            }
            .ImportMeta => return Value{ Global: .ImportMeta },
            .Array list => {
                let arr = Object.array(_.allocator, std.array_list.Managed(Value).init(_.allocator));
                for (el of _.hir.expr_slice(list)) {
                    if (el >= _.hir.exprs.len) continue;
                    switch (_.hir.exprs[el].kind) {
                        .Spread op => {
                            let v = _.expression(op)?;
                            if (els := _.elements_of(v)?) {
                                for (item of els.items) arr.elements.append(item)?; let d = els; d.deinit();
                            } else arr.is_open = true;
                            v.~init();
                        }
                        .Missing => arr.elements.append(.Undefined)?, else => arr.elements.append(_.expression(el)?)?,
                    }
                }
                return _.create(arr);
            }
            .Object props => {
                let obj = Object.init_plain(_.allocator);
                for (prop of props) {
                    if (prop.kind == .Spread) {
                        let v = _.expression(prop.value)?;
                        let ks_opt: std.array_list.Managed(std.array_list.Managed(u8))? = null;
                        switch (v) { .Object oid => { if (oid < _.objects.items.len) ks_opt = _.objects.items[oid].keys(_.allocator)?; } else => {} }
                        if (ks := ks_opt) {
                            for (k of ks.items) { obj.set(k.items, _.property(v, k.items)?)?; let dk = k; dk.deinit(); }
                            let dks = ks; dks.deinit();
                        } else obj.is_open = true;
                        v.~init(); continue;
                    }
                    if (prop.kind == .Getter || prop.kind == .Setter) {
                        let v = _.expression(prop.value)?; v.~init(); obj.is_open = true;
                        continue;
                    }
                    let key_opt: std.array_list.Managed(u8)? = null;
                    switch (prop.key) {
                        .Name nm => key_opt = dup_bytes(_.allocator, _.atoms.bytes(nm))?,
                        .Computed ke => { let kv = _.expression(ke)?; key_opt = _.text_of(kv)?; kv.~init(); }
                        .None, .Private => {},
                    }
                    const val = _.expression(prop.value)?;
                    if (k := key_opt) { obj.set(k.items, val)?; let dk = k; dk.deinit(); }
                    else { let dv = move val; dv.~init(); obj.is_open = true; }
                }
                return _.create(obj);
            }
            .Fn func => {
                const cur = _.current; _.set_closure(func, cur)?;
                _.set_end(func, _.hir.exprs[expr].end)?;
                return Value{ Function: FunctionVal{ func: func, around: cur } };
            }
            .Dot d => {
                let obj = _.expression(d.obj)?; defer obj.~init();
                if (imp := _.imported_member(d.obj, d.name)?) return imp;
                return _.property(obj, _.atoms.bytes(d.name));
            }
            .Index ix => {
                let obj = _.expression(ix.obj)?; defer obj.~init();
                let idx = _.expression(ix.index)?; defer idx.~init(); let key = _.text_of(idx)? ?? return .Unknown;
                defer key.deinit(); const atom = _.atoms.intern(key.items)?;
                if (imp := _.imported_member(ix.obj, atom)?) return imp;
                return _.property(obj, key.items);
            }
            .Call cid => {
                if (cid >= _.hir.calls.len) return .Unknown;
                return _.call(cid, _.hir.calls[cid]);
            }
            .New cid => {
                if (_.has_call(_.calls_of_function.items, cid)) return _.evaluate_function(cid);
                if (cid >= _.hir.calls.len) return .Unknown;
                const site = _.hir.calls[cid]; let callee = _.expression(site.callee)?; defer callee.~init();
                let args_opt = _.arguments(site)?; let args = args_opt ?? return .Unknown;
                defer { for (*a of args.items) a.~init(); args.deinit(); }
                switch (callee) {
                    .Global g => {
                        if (g == .RegExp) return _.create_pattern(args.items);
                        if (g == .Array) return _.create_array_of(args.items);
                        if (g == .Url && args.items.len == 2) {
                            if (rel := args.items[0].as_string()) {
                                if (is_relative_path(rel)) {
                                    switch (args.items[1]) { .Path p => return _.join_path(parent_directory(p.items), rel), else => {} }
                                }
                            }
                        }
                        return .Unknown;
                    }
                    .Evaluated => return _.create(Object.unseen(_.allocator)),
                    .Function fv => { if (_.has_evaluating_methods(fv.func)) return _.construct(fv.func, fv.around, args.items); return .Unknown; }
                    else => return .Unknown,
                }
            }
            .Unary u => return _.unary(u.op, u.operand),
            .Binary b => return if (b.op == .Add) _.addition(expr) else _.binary(b.op, b.left, b.right),
            .Assign a => return _.assignment(a.op, a.target, a.value),
            .Cond br => {
                let tv = _.expression(br.yes)?; * = tv;
                tv.~init();
                const alts: [2]Alternative = [ Alternative{ Expression: br.yes }, Alternative{ Expression: br.no } ];
                let r = _.run_alternatives(alts[0..2])?; return r.value;
            }
            .Await op => { let v = _.expression(op)?; v.~init(); return .Unknown; }
            .Spread op => { let v = _.expression(op)?; v.~init(); return .Unknown; }
            else => return .Unknown,
        }
    }
    fn text_of(*_, value: Value): (std.array_list.Managed(u8)?)! {
        switch (value) {
            .Object => return _.join_array(value, ","), .Function fv => return _.source_of(fv.func),
            else => return value.to_text(_.allocator),
        }
    }
    fn source_of(*_, func: FnId): (std.array_list.Managed(u8)?)! {
        if (!_.hir.is_js() || func >= _.hir.fns.len) return null;
        const end = _.get_end(func) ?? return null; const start = _.hir.fns[func].text_start;
        if (start > end || end > _.hir.text.len) return null;
        let v = _.string(dup_bytes(_.allocator, _.hir.text[start..end])?)?;
        return switch (v) { .String s => s, else => { v.~init(); return null; } };
    }
    fn join_array(*_, array: Value, sep: []const u8): (std.array_list.Managed(u8)?)! {
        switch (array) { .Object => {}, else => return null }
        let elems = _.elements_of(array)? ?? return null;
        defer { for (*e of elems.items) e.~init(); elems.deinit(); }
        let joined = std.array_list.Managed(u8).init(_.allocator); errdefer joined.deinit();
        let i: usize = 0;
        while (i < elems.items.len) : (i += 1) {
            if (i > 0) joined.appendSlice(sep)?;
            if (is_nullish(elems.items[i])) continue;
            const t_opt = elems.items[i].to_text(_.allocator)?;
            if (t_opt == null) { joined.deinit(); return null; }
            let t = t_opt.?; joined.appendSlice(t.items)?;
            t.deinit();
        }
        let v = _.string(joined)?;
        return switch (v) { .String s => s, else => { v.~init(); return null; } };
    }
    fn property(object: Value, key: []const u8): Value! {
        switch (object) {
            .Object oid => {
                if (oid >= _.objects.items.len) return .Unknown;
                const obj = _.objects.items[oid]; const v = obj.get(_.allocator, key)?;
                if (v.is_undefined()) {
                    switch (obj.kind) {
                        .Instance ctor => return _.property_of_prototype(ctor, key),
                        else => {},
                    }
                    if (parent := obj.parent) { if (parent < oid) return _.property(Value{ Object: parent }, key); }
                }
                return v;
            }
            .Global g => {
                if (g == .ImportMeta) {
                    if (std.mem.eql(u8, key, "url") || std.mem.eql(u8, key, "filename") || std.mem.eql(u8, key, "path")) {
                        return Value.from_path(_.allocator, _.beside.path);
                    }
                    if (std.mem.eql(u8, key, "dirname") || std.mem.eql(u8, key, "dir")) {
                        return Value.from_path(_.allocator, parent_directory(_.beside.path));
                    }
                }
                for (gp of _.properties_of_globals.items) {
                    if (gp.global == g && std.mem.eql(u8, gp.key.items, key)) return Value.clone_from(_.allocator, gp.value);
                }
                if (own_prop := g.property(key)) return Value{ Global: own_prop };
                return .Unknown;
            }
            .Path p => { if (std.mem.eql(u8, key, "pathname")) return Value.from_path(_.allocator, p.items); return .Unknown; }
            .Function fv => {
                if (std.mem.eql(u8, key, "prototype")) return Value{ Prototype: fv.func };
                if (std.mem.eql(u8, key, "length") && fv.func < _.hir.fns.len) {
                    let count: usize = 0;
                    for (p of _.hir.fns[fv.func].params) {
                        if (p.default_expr != ID_NONE || (p.flags & FLAG_REST) != 0) break;
                        count += 1;
                    }
                    return Value{ Number: @as(f64, @floatFromInt(count)) };
                }
                return .Unknown;
            }
            .Prototype ctor => return _.property_of_prototype(ctor, key),
            .String s => {
                for (b of s.items) { if (b >= 0x80) return .Unknown; }
                if (std.mem.eql(u8, key, "length")) return Value{ Number: @as(f64, @floatFromInt(s.items.len)) };
                if (idx := Object.index_of_key(key)) {
                    if (idx < s.items.len) return Value.from_string(_.allocator, s.items[idx .. idx + 1]);
                    return .Undefined;
                }
                return .Unknown;
            }
            else => return .Unknown,
        }
    }
    fn property_of_prototype(ctor: FnId, key: []const u8): Value! {
        for (pr of _.prototypes.items) {
            if (pr.ctor == ctor && std.mem.eql(u8, pr.key.items, key)) return Value.clone_from(_.allocator, pr.value);
        }
        return .Unknown;
    }
    fn unary(*_, op: UnOp, operand: ExprId): Value! {
        if (op == .PreInc || op == .PreDec || op == .PostInc || op == .PostDec) {
            let before = _.expression(operand)?; const num_opt = before.as_number();
            if (num_opt == null) { before.~init(); _.store(operand, .Unknown)?; return .Unknown; }
            const step: f64 = if (op == .PreInc || op == .PostInc) 1.0 else -1.0;
            const after = Value{ Number: num_opt.? + step };
            _.store(operand, Value.clone_from(_.allocator, after)?)?;
            if (op == .PreInc || op == .PreDec) { before.~init(); return after; }
            return before;
        }
        let val = _.expression(operand)?; defer val.~init();
        return switch (op) {
            .Not => if (b := val.to_boolean()) Value{ Boolean: !b } else .Unknown,
            .Minus => if (n := val.as_number()) Value{ Number: -n } else .Unknown,
            .Plus => if (n := val.as_number()) Value{ Number: n } else .Unknown, .Void => .Undefined,
            .Typeof => switch (val) {
                .Unknown, .Path => .Unknown, .Undefined => Value.from_string(_.allocator, "undefined")?,
                .Boolean => Value.from_string(_.allocator, "boolean")?,
                .Number => Value.from_string(_.allocator, "number")?, .String => Value.from_string(_.allocator, "string")?,
                .Global g => Value.from_string(_.allocator, if (g.is_function()) "function" else "object")?,
                .Function, .Evaluated => Value.from_string(_.allocator, "function")?,
                .Null, .Object, .Pattern, .Matcher, .Contents, .Prototype => Value.from_string(_.allocator, "object")?,
            },
            else => .Unknown,
        };
    }
    fn addition(*_, expr: ExprId): Value! {
        let operands = std.array_list.Managed(ExprId).init(_.allocator); defer operands.deinit();
        let at = expr;
        while (at < _.hir.exprs.len) {
            switch (_.hir.exprs[at].kind) {
                .Binary b => {
                    if (b.op != .Add) break;
                    operands.append(b.right)?; at = _.hir.skip_type_assertions(b.left);
                }
                else => break,
            }
        }
        let sum = _.expression(at)?; let text_opt: std.array_list.Managed(u8)? = null;
        let i = operands.items.len;
        while (i > 0) {
            i -= 1; let val = _.expression(operands.items[i])?;
            defer val.~init();
            if (*joined := text_opt) {
                if (added := _.text_of(val)?) {
                    joined.appendSlice(added.items)?; let da = added; da.deinit();
                } else {
                    joined.deinit(); text_opt = null;
                    sum.~init(); sum = .Unknown;
                }
                continue;
            }
            if (!sum.is_known() || !val.is_known()) { sum.~init(); sum = .Unknown; continue; }
            const sum_tag = sum.tag_id(); const val_tag = val.tag_id();
            if (sum_tag == 4 && val_tag == 4) {
                const l = sum.as_number().?; const r = val.as_number().?;
                sum.~init();
                sum = Value{ Number: l + r };
            } else if (sum_tag == 6 && val_tag == 5) {
                const p = switch (sum) { .Path pb => pb.items, else => "" };
                const next = append_to_path(_.allocator, p, val.as_string().?)?; sum.~init();
                sum = next;
            } else if (sum_tag == 5 || sum_tag == 7 || sum_tag == 12 || sum_tag == 10 ||
                val_tag == 5 || val_tag == 7 || val_tag == 12 || val_tag == 10)
            {
                let lt = _.text_of(sum)?; let rt = _.text_of(val)?;
                if (l := lt) {
                    if (r := rt) {
                        let joined = dup_bytes(_.allocator, l.items)?; joined.appendSlice(r.items)?;
                        text_opt = joined; let dr = r; dr.deinit();
                    }
                    let dl = l; dl.deinit();
                } else if (r := rt) { let dr = r; dr.deinit(); }
                sum.~init(); sum = .Unknown;
            } else {
                sum.~init(); sum = .Unknown;
            }
        }
        if (t := text_opt) { sum.~init(); return _.string(t); }
        return sum;
    }
    fn binary(*_, op: BinOp, left_id: ExprId, right_id: ExprId): Value! {
        if (op == .Comma) { let lv = _.expression(left_id)?; lv.~init(); return _.expression(right_id); }
        if (op == .And || op == .Or || op == .Nullish) {
            let val = _.expression(left_id)?;
            const goes_on: bool? = switch (op) {
                .And => val.to_boolean(), .Or => if (b := val.to_boolean()) !b else null,
                else => if (val.is_known()) is_nullish(val) else null,
            };
            if (g := goes_on) {
                if (g) { val.~init(); return _.expression(right_id); }
                return val;
            }
            val.~init();
            const alts: [2]Alternative = [ .Nothing, Alternative{ Expression: right_id } ];
            let r = _.run_alternatives(alts[0..2])?; r.~init();
            return .Unknown;
        }
        let left = _.expression(left_id)?; defer left.~init();
        let right = _.expression(right_id)?; defer right.~init();
        if (ln := left.as_number()) {
            if (rn := right.as_number()) {
                return switch (op) {
                    .Sub => Value{ Number: ln - rn }, .Mul => Value{ Number: ln * rn },
                    .Div => Value{ Number: ln / rn }, .Rem => Value{ Number: @rem(ln, rn) },
                    .BitOr => Value{ Number: @as(f64, @floatFromInt(to_int32(ln) | to_int32(rn))) },
                    .BitAnd => Value{ Number: @as(f64, @floatFromInt(to_int32(ln) & to_int32(rn))) },
                    .BitXor => Value{ Number: @as(f64, @floatFromInt(to_int32(ln) ^ to_int32(rn))) },
                    .Lt => Value{ Boolean: ln < rn }, .Le => Value{ Boolean: ln <= rn },
                    .Gt => Value{ Boolean: ln > rn }, .Ge => Value{ Boolean: ln >= rn },
                    .EqEq, .EqEqEq => Value{ Boolean: ln == rn },
                    .NotEq, .NotEqEq => Value{ Boolean: ln != rn },
                    else => .Unknown,
                };
            }
        }
        if (op == .EqEqEq) return if (eq := left.is_identical(right)) Value{ Boolean: eq } else .Unknown;
        if (op == .NotEqEq) return if (eq := left.is_identical(right)) Value{ Boolean: !eq } else .Unknown;
        if ((op == .EqEq || op == .NotEq) && left.is_known() && right.is_known() && (is_nullish(left) || is_nullish(right))) {
            const both = is_nullish(left) && is_nullish(right);
            return Value{ Boolean: both == (op == .EqEq) };
        }
        if (left.tag_id() == right.tag_id()) {
            if (op == .EqEq) return if (eq := left.is_identical(right)) Value{ Boolean: eq } else .Unknown;
            if (op == .NotEq) return if (eq := left.is_identical(right)) Value{ Boolean: !eq } else .Unknown;
        }
        return .Unknown;
    }
    fn assignment(*_, op_opt: BinOp?, target: ExprId, value_id: ExprId): Value! {
        let val: Value = .Unknown;
        if (op := op_opt) {
            if (op == .Add) {
                let before = _.expression(target)?; defer before.~init();
                let added = _.expression(value_id)?; defer added.~init();
                if (before.is_known() && added.is_known()) {
                    if (before.tag_id() == 4 && added.tag_id() == 4) {
                        val = Value{ Number: before.as_number().? + added.as_number().? };
                    } else if (before.tag_id() == 5 || added.tag_id() == 5) {
                        let lt = _.text_of(before)?; let rt = _.text_of(added)?;
                        if (l := lt) {
                            if (r := rt) {
                                let joined = dup_bytes(_.allocator, l.items)?; joined.appendSlice(r.items)?;
                                val = _.string(joined)?; let dr = r; dr.deinit();
                            }
                            let dl = l; dl.deinit();
                        } else if (r := rt) { let dr = r; dr.deinit(); }
                    }
                }
            } else { val = _.binary(op, target, value_id)?; }
        } else { val = _.expression(value_id)?; }
        _.store(target, Value.clone_from(_.allocator, val)?)?; return val;
    }
    fn store(*_, target: ExprId, move value: Value): void! {
        const id = _.hir.skip_type_assertions(target);
        if (id >= _.hir.exprs.len) { value.~init(); return; }
        switch (_.hir.exprs[id].kind) {
            .Ident nm => _.assign(nm, value)?,
            .Dot d => {
                const key = _.atoms.bytes(d.name); let obj = _.expression(d.obj)?; defer obj.~init();
                switch (obj) {
                    .Object oid => {
                        if (oid < _.objects.items.len) {
                            _.note_write(Place{ Object: oid })?;
                            _.objects.items[oid].set(key, value)?;
                        } else value.~init();
                    }
                    .Prototype ctor => _.set_on_prototype(ctor, key, value)?,
                    .Global g => {
                        if (g.takes_properties()) {
                            for (*gp of _.properties_of_globals.items) {
                                if (gp.global == g && std.mem.eql(u8, gp.key.items, key)) { gp.value.~init(); gp.value = value; return; }
                            }
                            _.properties_of_globals.append(GlobalProp{ global: g, key: dup_bytes(_.allocator, key)?, value: value })?;
                        } else value.~init();
                    }
                    .Function fv => {
                        if (std.mem.eql(u8, key, "prototype")) {
                            switch (value) {
                                .Object oid => {
                                    if (oid < _.objects.items.len) {
                                        let props_copy = std.array_list.Managed(PropertyEntry).init(_.allocator);
                                        for (pr of _.objects.items[oid].properties.items) props_copy.append(PropertyEntry.clone_from(_.allocator, pr)?)?;
                                        for (pr of props_copy.items) { _.set_on_prototype(fv.func, pr.key.items, pr.value)?; let dk = pr.key; dk.deinit(); }
                                        props_copy.deinit();
                                    }
                                }
                                else => {},
                            }
                        }
                        value.~init();
                    }
                    else => value.~init(),
                }
            }
            .Index ix => {
                let obj = _.expression(ix.obj)?; defer obj.~init();
                let idx = _.expression(ix.index)?; defer idx.~init(); let key_opt = _.text_of(idx)?;
                switch (obj) {
                    .Object oid => {
                        if (oid < _.objects.items.len) {
                            _.note_write(Place{ Object: oid })?;
                            if (k := key_opt) { _.objects.items[oid].set(k.items, value)?; let dk = k; dk.deinit(); }
                            else { _.objects.items[oid].is_open = true; value.~init(); }
                        } else {
                            if (k := key_opt) { let dk = k; dk.deinit(); }
                            value.~init();
                        }
                    }
                    else => {
                        if (k := key_opt) { let dk = k; dk.deinit(); }
                        value.~init();
                    }
                }
            }
            else => value.~init(),
        }
    }
    fn arguments(*_, site: CallSite): (std.array_list.Managed(Value)?)! {
        let args = std.array_list.Managed(Value).init(_.allocator);
        errdefer { for (*a of args.items) a.~init(); args.deinit(); }
        let is_known = true;
        for (aid of _.hir.expr_slice(site.args)) {
            if (aid < _.hir.exprs.len) {
                switch (_.hir.exprs[aid].kind) {
                    .Spread op => {
                        let v = _.expression(op)?;
                        if (els := _.elements_of(v)?) {
                            for (e of els.items) args.append(e)?; let d = els; d.deinit();
                        } else is_known = false;
                        v.~init();
                    }
                    else => args.append(_.expression(aid)?)?,
                }
            }
        }
        if (is_known) return args;
        for (*a of args.items) a.~init(); args.deinit();
        return null;
    }
    fn note_texts(*_, call_id: CallId, args_in: std.array_list.Managed(std.array_list.Managed(u8))): void! {
        let ft = FoundText{ call: call_id, arguments: args_in };
        let total_len: usize = 0;
        for (a of ft.arguments.items) total_len += a.items.len;
        if (call_id < _.first_call) { ft.~init(); return; }
        for (n of _.noted.items) { if (n.eql(ft)) { ft.~init(); return; } }
        if (!_.pays_for_text(total_len * 16) || _.text_allowance < total_len) { ft.~init(); return; }
        _.text_allowance -= total_len;
        let copy_args = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        for (a of ft.arguments.items) copy_args.append(dup_bytes(_.allocator, a.items)?)?;
        _.noted.append(FoundText{ call: call_id, arguments: copy_args })?;
        _.texts.append(ft)?;
    }
    fn known_function(*_, call_id: CallId, texts: []const std.array_list.Managed(u8), around: EnvironmentId): (Value?)! {
        for (ke of _.hir.known_evals) {
            if (ke.call != call_id || ke.arguments.len != texts.len) continue;
            let matches = true; let i: usize = 0;
            while (i < texts.len) : (i += 1) {
                if (!std.mem.eql(u8, _.atoms.bytes(ke.arguments[i]), texts[i].items)) { matches = false; break; }
            }
            if (!matches) continue;
            const root = _.hir.skip_type_assertions(ke.function);
            if (root >= _.hir.exprs.len) return null;
            switch (_.hir.exprs[root].kind) {
                .Assign => {
                    const prev = _.current; _.current = around; const assigned = _.expression(root)?;
                    _.current = prev; return assigned;
                }
                .Fn func => {
                    if (ke.is_called && func < _.hir.fns.len) {
                        switch (_.hir.fns[func].body) {
                            .Expr body => {
                                const prev = _.current; _.current = around; const ret = _.expression(body)?;
                                _.current = prev; return ret;
                            }
                            else => {},
                        }
                    }
                    _.set_closure(func, around)?; _.set_end(func, _.hir.exprs[root].end)?;
                    return Value{ Function: FunctionVal{ func: func, around: around } };
                }
                else => return null,
            }
        }
        return null;
    }
    fn evaluate_function(*_, call_id: CallId): Value! {
        if (call_id >= _.hir.calls.len) return .Unknown;
        const site = _.hir.calls[call_id]; let args = _.arguments(site)? ?? return .Unknown;
        defer { for (*a of args.items) a.~init(); args.deinit(); }
        if (args.items.len != site.args.len) return .Unknown;
        let texts = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer { for (*t of texts.items) t.deinit(); texts.deinit(); }
        for (a of args.items) {
            const s_opt = a.as_string();
            if (s_opt == null) { for (*t of texts.items) t.deinit(); texts.deinit(); return .Unknown; }
            texts.append(dup_bytes(_.allocator, s_opt.?)?)?;
        }
        if (kf := _.known_function(call_id, texts.items, GLOBAL_ENVIRONMENT)?) {
            for (*t of texts.items) t.deinit(); texts.deinit(); return kf;
        }
        _.note_texts(call_id, texts)?; return .Evaluated;
    }
    fn call(*_, call_id: CallId, site: CallSite): Value! {
        if (_.has_call(_.evals.items, call_id)) {
            let args = _.arguments(site)? ?? return .Unknown;
            defer { for (*a of args.items) a.~init(); args.deinit(); }
            if (args.items.len == 0) return .Unknown;
            const s = args.items[0].as_string() ?? return .Unknown;
            let list = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
            list.append(dup_bytes(_.allocator, s)?)?;
            if (kf := _.known_function(call_id, list.items, _.current)?) {
                for (*t of list.items) t.deinit(); list.deinit(); return kf;
            }
            _.note_texts(call_id, list)?; return .Unknown;
        }
        if (_.has_call(_.calls_of_function.items, call_id)) return _.evaluate_function(call_id);
        if (_.has_call(_.indirect_evals.items, call_id)) {
            let args = _.arguments(site)? ?? return .Unknown;
            defer { for (*a of args.items) a.~init(); args.deinit(); }
            if (args.items.len > 0) {
                if (s := args.items[0].as_string()) {
                    let list = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
                    list.append(dup_bytes(_.allocator, s)?)?; _.note_texts(call_id, list)?;
                }
            }
            return .Unknown;
        }
        const callee_id = _.hir.skip_type_assertions(site.callee);
        if (callee_id < _.hir.exprs.len) {
            switch (_.hir.exprs[callee_id].kind) {
                .Dot d => {
                    let recv = _.expression(d.obj)?; defer recv.~init();
                    let args = _.arguments(site)? ?? return .Unknown;
                    defer { for (*a of args.items) a.~init(); args.deinit(); }
                    if (site.chain != .No) return .Unknown;
                    return _.call_method(recv, _.atoms.bytes(d.name), args.items);
                }
                .Index ix => {
                    let recv = _.expression(ix.obj)?; defer recv.~init();
                    let idx_v = _.expression(ix.index)?; defer idx_v.~init(); let name_opt = _.text_of(idx_v)?;
                    let args_opt = _.arguments(site)?;
                    if (args_opt == null) { if (n := name_opt) { let dn = n; dn.deinit(); } return .Unknown; }
                    let args = args_opt.?;
                    defer { for (*a of args.items) a.~init(); args.deinit(); }
                    if (n := name_opt) {
                        defer { let dn = n; dn.deinit(); }
                        if (site.chain != .No) return .Unknown;
                        return _.call_method(recv, n.items, args.items);
                    }
                    return .Unknown;
                }
                else => {},
            }
        }
        let callee = _.expression(callee_id)?; defer callee.~init(); let args = _.arguments(site)? ?? return .Unknown;
        defer { for (*a of args.items) a.~init(); args.deinit(); }
        if (site.chain != .No) return .Unknown;
        return _.call_value(callee, args.items, .Unknown);
    }
    fn call_method(*_, receiver: Value, name: []const u8, args: []const Value): Value! {
        switch (receiver) {
            .String s => return _.call_string_method(s.items, name, args),
            .Object oid => {
                if (oid < _.objects.items.len && _.objects.items[oid].kind.eql(.Array)) return _.call_array_method(oid, name, args);
                if (std.mem.eql(u8, name, "hasOwnProperty")) return _.has_own_property(receiver, if (args.len > 0) args[0] else null);
                let method = _.property(receiver, name)?; defer method.~init();
                return _.call_value(method, args, Value.clone_from(_.allocator, receiver)?);
            }
            .Matcher m => {
                if (std.mem.eql(u8, name, "test") && args.len == 1) {
                    if (t := args[0].as_string()) return if (b := matcher_is_match(t, m)) Value{ Boolean: b } else .Unknown;
                }
                return .Unknown;
            }
            .Contents c => {
                if (std.mem.eql(u8, name, "toString")) {
                    if (args.len == 0) return Value.from_string(_.allocator, c.items);
                    if (args.len == 1) {
                        if (enc := args[0].as_string()) {
                            if (std.mem.eql(u8, enc, "utf8") || std.mem.eql(u8, enc, "utf-8")) return Value.from_string(_.allocator, c.items);
                        }
                    }
                }
                return .Unknown;
            }
            .Global g => {
                if (g == .HasOwnProperty && std.mem.eql(u8, name, "call")) {
                    return _.has_own_property(if (args.len > 0) args[0] else null, if (args.len > 1) args[1] else null);
                }
                if (g == .Object) return _.call_static_of_object(name, args);
                if (g == .Array && std.mem.eql(u8, name, "isArray")) {
                    if (args.len == 0) return Value{ Boolean: false };
                    return switch (args[0]) {
                        .Object oid => Value{ Boolean: oid < _.objects.items.len && _.objects.items[oid].kind.eql(.Array) },
                        .Unknown => .Unknown,
                        else => Value{ Boolean: false },
                    };
                }
                let method = _.property(receiver, name)?; defer method.~init();
                return _.call_value(method, args, Value.clone_from(_.allocator, receiver)?);
            }
            .Function fv => {
                if (std.mem.eql(u8, name, "call")) {
                    const r = if (args.len > 0) Value.clone_from(_.allocator, args[0])? else Value.Unknown;
                    const rest: []const Value = if (args.len > 1) args[1..] else "";
                    return _.call_function(fv.func, fv.around, rest, r);
                }
                if (std.mem.eql(u8, name, "toString")) {
                    if (src := _.source_of(fv.func)?) return Value{ String: src };
                    return .Unknown;
                }
                if (std.mem.eql(u8, name, "apply")) {
                    const r = if (args.len > 0) Value.clone_from(_.allocator, args[0])? else Value.Unknown;
                    if (args.len >= 2) {
                        if (els := _.elements_of(args[1])?) {
                            defer { for (*e of els.items) e.~init(); let de = els; de.deinit(); }
                            return _.call_function(fv.func, fv.around, els.items, r);
                        }
                    }
                    let dr = move r; dr.~init(); return .Unknown;
                }
                return .Unknown;
            }
            .Unknown => {
                let method = _.method_of_global(name)?; defer method.~init();
                return _.call_value(method, args, .Unknown);
            }
            else => return .Unknown,
        }
    }
    fn call_static_of_object(*_, name: []const u8, args: []const Value): Value! {
        if (std.mem.eql(u8, name, "create") && args.len == 1) {
            let parent: ObjectId? = null;
            switch (args[0]) { .Object oid => parent = oid, .Null => parent = null, else => return .Unknown }
            let o = Object.init_plain(_.allocator); o.parent = parent;
            return _.create(o);
        }
        if (args.len == 0) return .Unknown;
        const oid = switch (args[0]) { .Object id => id, else => return .Unknown };
        const obj_val = Value{ Object: oid };
        if (std.mem.eql(u8, name, "freeze")) return obj_val;
        if (oid >= _.objects.items.len) return .Unknown;
        let ks = _.objects.items[oid].keys(_.allocator)? ?? return .Unknown;
        defer { for (*k of ks.items) k.deinit(); ks.deinit(); }
        let elems = std.array_list.Managed(Value).init(_.allocator);
        if (std.mem.eql(u8, name, "keys")) {
            for (k of ks.items) elems.append(Value.from_string(_.allocator, k.items)?)?; return _.create_array(elems);
        }
        if (std.mem.eql(u8, name, "values")) {
            for (k of ks.items) elems.append(_.property(obj_val, k.items)?)?; return _.create_array(elems);
        }
        if (std.mem.eql(u8, name, "entries")) {
            for (k of ks.items) {
                let pair = std.array_list.Managed(Value).init(_.allocator);
                pair.append(Value.from_string(_.allocator, k.items)?)?; pair.append(_.property(obj_val, k.items)?)?;
                elems.append(_.create_array(pair)?)?;
            }
            return _.create_array(elems);
        }
        elems.deinit(); return .Unknown;
    }
    fn call_string_method(*_, text: []const u8, name: []const u8, args: []const Value): Value! {
        if (std.mem.eql(u8, name, "replace") || std.mem.eql(u8, name, "replaceAll")) {
            return _.replace_str(text, std.mem.eql(u8, name, "replaceAll"), args);
        }
        if (std.mem.eql(u8, name, "split") && args.len == 1) {
            let parts_opt: std.array_list.Managed(Value)? = null;
            switch (args[0]) {
                .String sep => parts_opt = str_split_literal(_.allocator, text, sep.items)?,
                .Pattern pat => parts_opt = str_split_literal(_.allocator, text, pat.literal.items)?,
                .Matcher m => { switch (m) { .Blanks => parts_opt = str_split_blanks(_.allocator, text)?, else => {} } }
                else => {},
            }
            if (parts := parts_opt) {
                if (_.pays_for_text(text.len + 16 * parts.items.len)) return _.create_array(parts);
                for (*v of parts.items) v.~init(); let dp = parts; dp.deinit();
            }
            return .Unknown;
        }
        if (res := str_call_method(_.allocator, text, name, args)?) {
            switch (res) {
                .String s => { if (_.pays_for_text(s.items.len)) return Value{ String: s }; let ds = s; ds.deinit(); return .Unknown; }
                else => return res,
            }
        }
        return .Unknown;
    }
    fn replace_str(*_, text: []const u8, replaces_all: bool, args: []const Value): Value! {
        if (args.len == 0) return .Unknown;
        let lit_slice: []const u8 = ""; let is_global = false;
        switch (args[0]) {
            .String s => { if (s.items.len == 0) return .Unknown; lit_slice = s.items; is_global = replaces_all; }
            .Pattern p => { if (!p.is_global && replaces_all) return .Unknown; lit_slice = p.literal.items; is_global = p.is_global; }
            .Matcher m => {
                switch (m) {
                    .Characters cp => {
                        if (args.len < 2 || (!cp.is_global && replaces_all)) return .Unknown;
                        const repl = args[1].as_string() ?? return .Unknown;
                        if (out := str_replace_characters(_.allocator, text, cp, repl)?) return _.string(out);
                        return .Unknown;
                    }
                    else => return .Unknown,
                }
            }
            else => return .Unknown,
        }
        let matches = str_find_matches(_.allocator, text, lit_slice, is_global)?; defer matches.deinit();
        if (!_.pays_for_text(text.len)) return .Unknown;
        let is_ascii = true;
        for (b of text) { if (b >= 0x80) { is_ascii = false; break; } }
        let replaced = std.array_list.Managed(u8).init(_.allocator); errdefer replaced.deinit();
        let start_pos: usize = 0;
        for (at of matches.items) {
            replaced.appendSlice(text[start_pos..at])?;
            if (args.len < 2) { replaced.deinit(); return .Unknown; }
            let repl_opt: std.array_list.Managed(u8)? = null;
            switch (args[1]) {
                .Function fv => {
                    if (is_ascii) {
                        const cb_args: [3]Value = [
                            Value.from_string(_.allocator, lit_slice)?,
                            Value{ Number: @as(f64, @floatFromInt(at)) },
                            Value.from_string(_.allocator, text)?,
                        ]; let rv = _.call_function(fv.func, fv.around, cb_args[0..3], .Unknown)?;
                        cb_args[0].~init(); cb_args[2].~init();
                        repl_opt = _.text_of(rv)?; rv.~init();
                    }
                }
                else => {
                    if (tv := _.text_of(args[1])?) {
                        repl_opt = str_expand_replacement(_.allocator, tv.items, lit_slice)?; let dt = tv; dt.deinit();
                    }
                }
            }
            if (repl_opt == null) { replaced.deinit(); return .Unknown; }
            let r_buf = repl_opt.?; replaced.appendSlice(r_buf.items)?;
            r_buf.deinit(); start_pos = at + lit_slice.len;
        }
        replaced.appendSlice(text[start_pos..])?; return _.string(replaced);
    }
    fn call_array_method(*_, id: ObjectId, name: []const u8, args: []const Value): Value! {
        const array = Value{ Object: id };
        if (std.mem.eql(u8, name, "push")) {
            _.note_write(Place{ Object: id })?;
            for (a of args) _.objects.items[id].elements.append(Value.clone_from(_.allocator, a)?)?;
            return _.property(array, "length");
        }
        let elems = _.elements_of(array)? ?? return .Unknown;
        defer { for (*e of elems.items) e.~init(); elems.deinit(); }
        if (!_.pays(elems.items.len + 1)) return .Unknown;
        if (std.mem.eql(u8, name, "join")) {
            let sep_buf = if (args.len == 0 || args[0].is_undefined()) dup_bytes(_.allocator, ",")?
                else (args[0].to_text(_.allocator)? ?? return .Unknown);
            defer sep_buf.deinit();
            if (j := _.join_array(array, sep_buf.items)?) return Value{ String: j };
            return .Unknown;
        }
        if (std.mem.eql(u8, name, "toString")) {
            if (j := _.join_array(array, ",")?) return Value{ String: j };
            return .Unknown;
        }
        if (std.mem.eql(u8, name, "concat")) {
            let all = std.array_list.Managed(Value).init(_.allocator);
            errdefer { for (*v of all.items) v.~init(); all.deinit(); }
            for (e of elems.items) all.append(Value.clone_from(_.allocator, e)?)?;
            for (a of args) {
                switch (a) {
                    .Unknown => { for (*v of all.items) v.~init(); all.deinit(); return .Unknown; }
                    .Object oid => {
                        if (more := _.elements_of(a)?) {
                            for (m of more.items) all.append(m)?; let dm = more; dm.deinit();
                        } else if (oid < _.objects.items.len && !_.objects.items[oid].kind.eql(.Array)) {
                            all.append(Value.clone_from(_.allocator, a)?)?;
                        } else { for (*v of all.items) v.~init(); all.deinit(); return .Unknown; }
                    }
                    else => all.append(Value.clone_from(_.allocator, a)?)?,
                }
            }
            return _.create_array(all);
        }
        if (std.mem.eql(u8, name, "slice") && args.len <= 1) {
            let start_f: f64 = 0.0;
            if (args.len == 1 && !args[0].is_undefined()) {
                const n = args[0].as_number() ?? return .Unknown;
                start_f = if (n < 0.0) @as(f64, @floatFromInt(elems.items.len)) + n else n;
            }
            const start = @min(@as(usize, @intFromFloat(@max(0.0, start_f))), elems.items.len);
            let out = std.array_list.Managed(Value).init(_.allocator); let i = start;
            while (i < elems.items.len) : (i += 1) out.append(Value.clone_from(_.allocator, elems.items[i])?)?;
            return _.create_array(out);
        }
        if (std.mem.eql(u8, name, "reverse")) {
            _.note_write(Place{ Object: id })?;
            let rev = std.array_list.Managed(Value).init(_.allocator); let i = elems.items.len;
            while (i > 0) { i -= 1; rev.append(Value.clone_from(_.allocator, elems.items[i])?)?; }
            for (*old of _.objects.items[id].elements.items) old.~init(); _.objects.items[id].elements.deinit();
            _.objects.items[id].elements = rev; return array;
        }
        if ((std.mem.eql(u8, name, "includes") || std.mem.eql(u8, name, "indexOf")) && args.len == 1) {
            let found_idx: usize? = null; let i: usize = 0;
            while (i < elems.items.len) : (i += 1) {
                const eq = elems.items[i].is_identical(args[0]) ?? return .Unknown;
                if (eq && found_idx == null) found_idx = i;
            }
            if (std.mem.eql(u8, name, "includes")) return Value{ Boolean: found_idx != null };
            return Value{ Number: if (at := found_idx) @as(f64, @floatFromInt(at)) else -1.0 };
        }
        if (std.mem.eql(u8, name, "forEach") || std.mem.eql(u8, name, "map") || std.mem.eql(u8, name, "filter")) {
            if (args.len == 0) return .Unknown;
            const fv: FunctionVal = switch (args[0]) { .Function f => f, else => return .Unknown };
            let results = std.array_list.Managed(Value).init(_.allocator);
            defer { for (*r of results.items) r.~init(); results.deinit(); }
            let i: usize = 0;
            while (i < elems.items.len) : (i += 1) {
                let cb_args: [3]Value = [
                    Value.clone_from(_.allocator, elems.items[i])?,
                    Value{ Number: @as(f64, @floatFromInt(i)) },
                    array,
                ]; results.append(_.call_function(fv.func, fv.around, cb_args[0..3], .Unknown)?)?;
                cb_args[0].~init();
            }
            if (std.mem.eql(u8, name, "forEach")) return .Undefined;
            if (std.mem.eql(u8, name, "map")) {
                let out = std.array_list.Managed(Value).init(_.allocator);
                for (r of results.items) out.append(Value.clone_from(_.allocator, r)?)?; return _.create_array(out);
            }
            let kept = std.array_list.Managed(Value).init(_.allocator); let k: usize = 0;
            while (k < elems.items.len) : (k += 1) {
                const ok_opt = results.items[k].to_boolean();
                if (ok_opt == null) { for (*v of kept.items) v.~init(); kept.deinit(); return .Unknown; }
                if (ok_opt.?) kept.append(Value.clone_from(_.allocator, elems.items[k])?)?;
            }
            return _.create_array(kept);
        }
        if (std.mem.eql(u8, name, "reduce") && args.len == 2) {
            const fv: FunctionVal = switch (args[0]) { .Function f => f, else => return .Unknown };
            let sum = Value.clone_from(_.allocator, args[1])?; let i: usize = 0;
            while (i < elems.items.len) : (i += 1) {
                let cb_args: [4]Value = [
                    sum, Value.clone_from(_.allocator, elems.items[i])?,
                    Value{ Number: @as(f64, @floatFromInt(i)) },
                    array,
                ]; sum = _.call_function(fv.func, fv.around, cb_args[0..4], .Unknown)?;
                cb_args[0].~init(); cb_args[1].~init();
            }
            return sum;
        }
        return .Unknown;
    }
}
