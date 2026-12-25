// Source: bun-v1.5.0 src/aot/modules/commonjs_exports.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import interop_mod from "./interop.cp";
import order_mod from "./order.cp";
import written_desc from "./written_descriptor.cp";
import facades_mod from "./commonjs_exports/facades.cp";
import inline_star_mod from "./commonjs_exports/inline_star.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const ModuleKind = interop_mod.ModuleKind;
pub const SyntheticExportRule = interop_mod.SyntheticExportRule;
pub const Interop = interop_mod.Interop;
pub const SitePosition = order_mod.SitePosition;
pub const ModuleRequestKind = ir_gen.ModuleRequestKind;
pub const InlineStar = inline_star_mod.InlineStar;
pub const WrittenDescriptor = written_desc.WrittenDescriptor;
pub const DescribedPart = written_desc.DescribedPart;
pub const Facades = facades_mod.Facades;

pub const Atom = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const CallId = u32;
pub const PropId = u32;
pub const VarDeclId = u32;
pub const ParamId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ExportSpecId = u32;
pub const ImportId = u32;
pub const ImportSpecId = u32;
pub const ExportFromId = u32;
pub const ImportEqualsId = u32;
pub const PatId = u32;
pub const PatPropId = u32;
pub const PatElemId = u32;
pub const SyntheticExportId = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const U32_MAX: u32 = 0xFFFF_FFFF;

pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_ES_MODULE: Atom = 2;
pub const KNOWN_EXPORTS: Atom = 3;
const empty_ctx: void = undefined;
const EMPTY_CREATIONS: [0]Creation = [];
const EMPTY_MODULE_REFS: [0]ModuleRef = [];
const EMPTY_ATOMS: [0]Atom = [];

pub struct Sym {
    file: FileId,
    id: SymbolId,
    fn eql(other: Sym): bool  { return _.file == other.file && _.id == other.id; }
}

pub struct InnerModuleKey {
    file: FileId,
    callback: FnId,
    fn eql(other: InnerModuleKey): bool  { return _.file == other.file && _.callback == other.callback; }
}

pub union(enum) ModuleRef {
    File: FileId,
    Inner: InnerModuleKey,
    Facade: FileId,
    Check: FileId,
    Other: void,
    fn eql(other: ModuleRef): bool  { return std.meta.eql(_, other); }
}

pub enum KnownMarker: u8  { Present = 0, Absent = 1, }

pub enum Shape: u8  { AsToday = 0, Names = 1, Value = 2, }

pub union(enum) Member  { OnObject: void, Undefined: void, Marker: KnownMarker, Variable: SyntheticExportId, Copy: SyntheticExportId, Binding: Sym, }

pub struct ModuleAtomKey {
    module: ModuleRef,
    name: Atom,
    fn eql(other: ModuleAtomKey): bool  { return _.module.eql(other.module) && _.name == other.name; }
}

pub struct FileExprKey  { file: FileId, expr: ExprId, }

pub struct FileStmtKey  { file: FileId, stmt: StmtId, }

pub struct ExprAtomPair  { expr: ExprId, name: Atom, }

pub struct InnerIndexEntry  { key: InnerModuleKey, number: u32, }

pub struct FileExprIndexEntry  { key: FileExprKey, number: u32, }

pub struct FileStmtIndexEntry  { key: FileStmtKey, number: u32, }

pub struct SymNumberEntry  { sym: Sym, number: u32, }

pub struct SymbolIndexEntry  { symbol: SymbolId, index: u32, }

pub struct ModuleMemberPair  { module: ModuleRef, member: Member, }

pub struct ModuleAtomPair  { module: ModuleRef, name: Atom, }

pub struct AtomStoredPair  { name: Atom, value: StoredValue, }

pub struct SpreadNamesResult  { module: ModuleRef, names: []const Atom, }

// ---------------------------------------------------------------------------
// Decoupled HIR / Bound / Analysis / Builtins / Helper View Contracts
// ---------------------------------------------------------------------------

pub enum Chain: u8  { No = 0, Optional = 1, }

pub enum BinOp: u8 {
    And = 0,
    Or = 1,
    Nullish = 2,
    EqEq = 3,
    NotEq = 4,
    EqEqEq = 5,
    NotEqEq = 6,
    Other = 7,
}

pub enum UnOp: u8  { Not = 0, Typeof = 1, Void = 2, Delete = 3, Other = 4, }

pub enum FnKind: u8  { Decl = 0, Expr = 1, Arrow = 2, Method = 3, Other = 4, }

pub enum PropKind: u8  { Init = 0, Shorthand = 1, Method = 2, Spread = 3, Getter = 4, Setter = 5, }

pub union(enum) PropKey  { Name: Atom, Computed: ExprId, Other: void, }

pub union(enum) MemberKey  { Name: Atom, Computed: ExprId, PrivateName: Atom, }

pub struct MemberKeyResult  { object: ExprId, key: MemberKey, }

pub union(enum) FnBody  { Expr: ExprId, Block: []const StmtId, None: void, }

pub const FN_FLAG_ASYNC: u32 = 1 << 0;
pub const FN_FLAG_GENERATOR: u32 = 1 << 1;
pub const DECL_FLAG_EXPORT: u32 = 1 << 2;
pub const FN_INFO_HAS_DIRECT_EVAL: u32 = 1 << 0;

pub struct FnNode  { kind: FnKind, params_len: usize, flags: u32, body: FnBody, }

pub struct CallNode  { callee: ExprId, args: []const ExprId, chain: Chain, }

pub struct AssignExprInfo  { op: BinOp?, has_op: bool, target: ExprId, value: ExprId, }

pub struct UnaryExprInfo  { op: UnOp, operand: ExprId, }

pub struct BinaryExprInfo  { op: BinOp, left: ExprId, right: ExprId, }

pub struct CondExprInfo  { test_expr: ExprId, }

pub struct DotOrIndexInfo  { chain: Chain, }

pub union(enum) ExprKind {
    Ident: void,
    This: void,
    Super: void,
    String: Atom,
    Fn: FnId,
    Class: void,
    Object: []const PropId,
    Array: void,
    Regex: void,
    Template: void,
    Assign: AssignExprInfo,
    Unary: UnaryExprInfo,
    Binary: BinaryExprInfo,
    Cond: CondExprInfo,
    Call: CallId,
    TaggedTemplate: CallId,
    Dot: DotOrIndexInfo,
    Index: DotOrIndexInfo,
    Yield: void,
    Await: void,
    Jsx: void,
    Other: void,
}

pub struct ExprNode  { kind: ExprKind, pos: u32, end: u32, }

pub struct PropNode  { key: PropKey, kind: PropKind, value: ExprId, start: u32, end: u32, }

pub struct PatPropNode  { key: PropKey, value: PatId, is_rest: bool, }

pub struct PatElemNode  { pat: PatId, }

pub union(enum) PatKind  { Ident: void, Object: []const PatPropId, Other: void, }

pub struct PatNode  { kind: PatKind, }

pub struct VarDeclNode  { pat: PatId, init_expr: ExprId, flags: u32, }

pub struct ImportEqualsNode  { stmt: StmtId, flags: u32, }

pub struct ImportSpecNode  { imported: Atom, }

pub struct ImportNode  { has_default: bool, has_namespace: bool, named: []const ImportSpecId, }

pub struct ExportFromItemNode  { local: Atom, }

pub struct ExportFromNode  { items: []const ExportFromItemNode, }

pub union(enum) StmtKind {
    Expr: ExprId,
    Block: void,
    If: ExprId,
    While: ExprId,
    DoWhile: ExprId,
    For: ExprId,
    Switch: void,
    Throw: void,
    Return: ExprId,
    Var: usize,
    ExportAssign: ExprId,
    ExportStar: bool,
    Other: void,
}

pub struct StmtNode  { kind: StmtKind, start: u32, end: u32, }

pub union(enum) ConstantVal  { Boolean: bool, Undefined: void, Null: void, Number: f64, String: Atom, BigInt: Atom, }

pub union(enum) FoldedVal  { Constant: ConstantVal, ConstantOutsideDeadZone: ConstantVal, Unknown: void, }

pub enum CommonJsVariable: u8  { Exports = 0, Module = 1, Require = 2, Filename = 3, Dirname = 4, }

pub union(enum) Binding {
    CommonJs: CommonJsVariable,
    Symbol: SymbolId,
    Arguments: void,
    Free: void,
    fn eql(other: Binding): bool  { return std.meta.eql(_, other); }
}

pub enum BindingKind: u8  { Var = 0, Let = 1, Const = 2, Class = 3, Function = 4, Other = 5, }

pub enum BindingStability: u8  { Stable = 0, MappedArgument = 1, Unstable = 2, }

pub union(enum) BindingInitializer  { Function: FnId, Class: void, Expression: ExprId, PatternProperty: ExprId, Other: void, }

pub union(enum) AssignmentTarget  { Assign: BinOp?, ForInOrOf: void, Unary: void, }

pub union(enum) Parent {
    Expr: ExprId,
    Stmt: StmtId,
    VarInit: VarDeclId,
    Prop: PropId,
    PropKey: PropId,
    MethodKey: PropId,
    PatPropDefault: PatPropId,
    PatKey: PatPropId,
    PatElemDefault: PatElemId,
    FnBody: FnId,
    ParamDefault: ParamId,
    MemberInit: void,
    File: void,
    Other: void,
}

pub union(enum) PatParent  { Var: VarDeclId, Other: void, }

pub union(enum) FnOwner  { Expr: ExprId, Stmt: StmtId, Member: void, None: void, Type: void, }

pub enum CodeUnit: u8  { File = 0, Function = 1, }

pub union(enum) Decl  { Var: PatId, ImportEquals: ImportEqualsId, ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId, Other: void, }

pub enum ScopeKind: u8  { With = 0, Other = 1, }

pub enum ModuleObjectOwner: u8  { OwnFile = 0, EntryPoint = 1, Other = 2, }

pub enum ModuleObjectUse: u8  { Tested = 0, Object = 1, Parent = 2, Children = 3, Escaped = 4, HolderEscaped = 5, }

pub struct ModuleObjectMention  { owner: ModuleObjectOwner, object_use: ModuleObjectUse, }

pub enum HelperKind: u8  { ToEsModule = 0, ImportStar = 1, ImportDefault = 2, Other = 3, }

pub enum HelperShape: u8 {
    ExportStarBindsNamesTheTargetLacks = 0,
    ExportStarOfKeysIfMissing = 1,
    ReExportCopiesAllButDefault = 2,
    ExportDefinesGetters = 3,
    ExportGettersOfLiteral = 4,
    ExportGettersIfMissing = 5,
    ExportMarksModuleAndDefinesGetters = 6,
    ToCommonJsCopiesOntoNewMarkedObject = 7,
    CreateBindingDefinesGetter = 8,
    CreateBindingReusesDescriptor = 9,
    Other = 10,
    fn helper(): HelperKind {
        return switch (_) { .Other => .Other, else => .Other, };
    }
}

pub union(enum) KnownReference  { Helper: SymbolId, Global: void, Loaded: void, Holder: void, }

pub struct KnownFunctionInfo  { shape: HelperShape, helper_kind: HelperKind, references: []const KnownReference, }

pub union(enum) ImportSiteKind {
    Require: ExprId,
    ImportMetaRequire: ExprId,
    RequireByTestRunner: ExprId,
    ImportEquals: ImportEqualsId,
    ImportCall: ExprId,
    ImportByTestRunner: ExprId,
    Import: ImportId,
    ExportFrom: ExportFromId,
    ExportStar: StmtId,
    Other: void,
}

pub struct ImportSiteInfo  { kind: ImportSiteKind, }

pub union(enum) ScannedSite  { Module: ModuleRef, Candidates: u32, AllModules: void, Unresolved: void, Erased: void, }

pub struct FileScanView  { sites: []const ScannedSite, candidates: []const ModuleRef, }

pub enum InnerModuleKind: u8  { CommonJs = 0, Other = 1, }

pub struct InnerModule  { kind: InnerModuleKind, callback: FnId, exports_parameter: SymbolId?, module_parameter: SymbolId?, }

pub struct InnerCallPair  { call: ExprId, module: ModuleRef, }

pub struct IdentBindingPair  { expr: ExprId, binding: Binding, }

pub struct StoredGetterInfo  { statement: StmtId, name: Atom, getter: ExprId, is_enumerable: bool, }

pub struct StoredValueInfo  { statement: StmtId, name: Atom, value: ExprId?, }

pub struct StoredAllOfInfo  { statement: StmtId, }

pub union(enum) StoredName {
    Getter: StoredGetterInfo,
    Value: StoredValueInfo,
    AllOf: StoredAllOfInfo,
    fn statement(): StmtId {
        return switch (_) {
            .Getter g => g.statement,
            .Value v => v.statement,
            .AllOf a => a.statement,
        };
    }
}

pub struct ExportsSummary {
    object_escapes: bool,
    module_object_escapes: bool,
    names_exports_of_file: bool,
    first_exports_are_unread: bool,
    replaced_by: ExprId?,
    marker: KnownMarker?,
    names: std.array_list.Managed(StoredName),
    names_read_by_own_text: std.array_list.Managed(Atom),
    static fn ofUnknownText(allocator: std.mem.Allocator): ExportsSummary {
        return ExportsSummary{
            object_escapes: true,
            module_object_escapes: true,
            names_exports_of_file: true,
            first_exports_are_unread: false,
            replaced_by: null,
            marker: null,
            names: std.array_list.Managed(StoredName).init(allocator),
            names_read_by_own_text: std.array_list.Managed(Atom).init(allocator),
        };
    }
    ~init() {
        _.names.deinit();
        _.names_read_by_own_text.deinit();
    }
}

pub union(enum) Resolution  { Synthetic: ModuleAtomPair, Variable: Sym, Other: void, }

pub struct ResolvedExport  { resolution: Resolution, }

pub struct TableNameEntry  { name: Atom, resolved: ResolvedExport, }

pub union(enum) PendingBinding  { Synthetic: ModuleAtomPair, Other: void, }

pub struct AccessedMember  { module: ModuleRef, name: Atom, request_kind: ModuleRequestKind, }

pub struct FileImportBinding  { binding: PendingBinding, }

pub struct FileImportMember  { member: ExprId, binding: PendingBinding, accessed: AccessedMember, }

pub struct FileImportJsx  { binding: PendingBinding, exporter: ModuleRef?, }

pub struct FileImportsView  { bindings: []const FileImportBinding, members: []const FileImportMember, jsx: []const FileImportJsx, }

pub struct SyntheticExportEntry  { id: SyntheticExportId, module: ModuleRef, name: Atom, }

// ---------------------------------------------------------------------------
// Core Public / Internal Domain Types (1:1 with commonjs_exports.rs)
// ---------------------------------------------------------------------------

pub struct AliasMemberInfo  { module: ModuleRef, name: Atom, needs_marker: bool, is_defined_in_front_of_load: bool, }

pub struct AliasBindingInfo  { symbol: Sym, is_seen_unfilled: bool, }

pub union(enum) AliasTarget {
    Member: AliasMemberInfo,
    Binding: AliasBindingInfo,
    fn isSeenUnfilled(): bool {
        return switch (_) { .Binding b => b.is_seen_unfilled, .Member => false, };
    }
}

pub struct NameEntry  { name: Atom, getter: AliasTarget?, created_at: u32, is_enumerable: bool, }

pub fn isListedForImporters(
    is_enumerable: bool,
    is_accessor: bool,
    lists_only_enumerable_names: bool,
): bool {
    return is_enumerable || !(is_accessor || lists_only_enumerable_names);
}

pub struct ModuleEntries {
    module: ModuleRef,
    has_names: bool,
    knows_all_names: bool,
    lists_only_enumerable_names: bool,
    runs_in_place: bool,
    is_half: bool,
    is_replaced_late: bool,
    exports_ordinary_object: bool,
    exports_function: bool,
    exports_ignore_this: bool,
    marker: KnownMarker?,
    names: std.array_list.Managed(NameEntry),
    ~init() {
        _.names.deinit();
    }
}

pub struct CommonJsImport  { importer: FileId, exporter: FileId, name: Atom, }

pub enum StoredValue: u8  { Undefined = 0, IgnoresThis = 1, Unknown = 2, }

pub union(enum) AccessKind {
    Read: void,
    Store: StoredValue,
    Update: void,
    Choice: StoredValue,
    Call: void,
    fn eql(other: AccessKind): bool  { return std.meta.eql(_, other); }
}

pub struct Access  { node: ExprId, name: Atom, kind: AccessKind, }

pub enum Writability: u8 {
    Writable = 0,
    ReadOnly = 1,
    /// Read-only and not configurable.
    Fixed = 2,
}

pub struct Creation {
    name: Atom,
    node: ExprId,
    value: StoredValue,
    value_node: ExprId,
    position: SitePosition,
    is_enumerable: bool,
    writability: Writability,
    start: u32,
    end: u32,
    order: u32,
    fn isInOrder(): bool  { return _.position == .InOrder; }
    fn isReadOnly(): bool  { return _.writability != .Writable; }
}

pub struct StarBindsInfo  { required: ExprId, is_onto_first_exports: bool, helper: ModuleAtomPair?, }

pub struct StarInLineInfo  { redefines_names: bool, leaves_listed_names: bool, }

pub union(enum) StarForm  { Binds: StarBindsInfo, CopiesHiddenNames: ExprId, InLine: StarInLineInfo, }

pub struct Star {
    module: ModuleRef,
    call: ExprId,
    statement: StmtId,
    start: u32,
    form: StarForm,
    fn required(): ExprId? {
        return switch (_.form) {
            .Binds b => b.required,
            .CopiesHiddenNames req => req,
            .InLine => null,
        };
    }
    fn helper(): ModuleAtomPair? {
        return switch (_.form) { .Binds b => b.helper, .CopiesHiddenNames, .InLine => null, };
    }
    fn redefinesNames(): bool {
        return switch (_.form) { .InLine info => info.redefines_names, .Binds, .CopiesHiddenNames => false, };
    }
}
/// `...require("./a")` in the literal that the body stores as its exports.
pub struct SpreadOfRequired {
    module: ModuleRef,
    required: ExprId,
    statement: StmtId,
    start: u32,
    end: u32,
    names: std.array_list.Managed(Atom),
    fn containsName(target: Atom): bool {
        for (n of _.names.items) { if (n == target) return true; }
        return false;
    }
    ~init() {
        _.names.deinit();
    }
}

pub struct Alias {
    name: Atom,
    target: AliasTarget,
    node: ExprId,
    value: StoredValue,
    is_enumerable: bool,
    is_fixed: bool,
    returned: ExprId,
    start: u32,
    returned_start: u32,
}

pub struct DefinedGetter  { definition: ExprId, returned: ExprId, is_enumerable: bool, is_fixed: bool, }

pub struct FixedMemberTarget {
    module: ModuleRef,
    name: Atom,
    /// The variable that holds the exports the getter reads, until then undefined or uninitialized.
    holder: SymbolId,
}

pub union(enum) FixedTarget  { Member: FixedMemberTarget, Binding: Sym, }
/// A getter that the exports have for good before their module runs anything that others may see.
pub struct FixedGetter  { name: Atom, target: FixedTarget, returned: ExprId, }

pub enum OwnAccessKind: u8  { Read = 0, Store = 1, StoreOfNothing = 2, StoreOfMarker = 3, }

pub struct OwnAccess  { node: ExprId, name: Atom, kind: OwnAccessKind, }

pub struct MarkerPresentInfo  { is_fixed: bool, is_hidden_from_loops: bool, }
/// What the text says of `__esModule`.
pub union(enum) Marker {
    Unknown: void,
    LeftToStars: void,
    Absent: void,
    Present: MarkerPresentInfo,
    fn known(): KnownMarker? {
        return switch (_) {
            .Unknown, .LeftToStars => null,
            .Absent => .Absent,
            .Present => .Present,
        };
    }
    fn isFixed(): bool {
        return switch (_) { .Present info => info.is_fixed, else => false, };
    }
    fn mayChange(): bool  { return _.known() != null && !_.isFixed(); }
    fn isUnseenByLoops(): bool {
        return switch (_) {
            .Unknown, .LeftToStars => false,
            .Absent => true,
            .Present info => info.is_hidden_from_loops,
        };
    }
    fn isAbsent(): bool {
        return switch (_) { .Absent => true, else => false, };
    }
    fn isUnknown(): bool {
        return switch (_) { .Unknown => true, else => false, };
    }
    fn isLeftToStars(): bool {
        return switch (_) { .LeftToStars => true, else => false, };
    }
}

// ---------------------------------------------------------------------------
// Sorted-Slice Range Helpers
// ---------------------------------------------------------------------------

fn rangeOfCreations(sorted: []const Creation, name: Atom): []const Creation {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].name < name) { lo = mid + 1; } else {
            hi = mid;
        }
    }
    let end: usize = lo;
    while (end < sorted.len && sorted[end].name == name) { end += 1; }
    return sorted[lo..end];
}

fn rangeOfAliases(sorted: []const Alias, name: Atom): []const Alias {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].name < name) { lo = mid + 1; } else {
            hi = mid;
        }
    }
    let end: usize = lo;
    while (end < sorted.len && sorted[end].name == name) { end += 1; }
    return sorted[lo..end];
}

fn rangeOfFixedGetters(sorted: []const FixedGetter, name: Atom): []const FixedGetter {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].name < name) { lo = mid + 1; } else {
            hi = mid;
        }
    }
    let end: usize = lo;
    while (end < sorted.len && sorted[end].name == name) { end += 1; }
    return sorted[lo..end];
}

fn rangeOfAccesses(sorted: []const Access, name: Atom): []const Access {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].name < name) { lo = mid + 1; } else {
            hi = mid;
        }
    }
    let end: usize = lo;
    while (end < sorted.len && sorted[end].name == name) { end += 1; }
    return sorted[lo..end];
}

fn binarySearchAtom(sorted: []const Atom, needle: Atom): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] < needle) { lo = mid + 1; } else if (sorted[mid] > needle) { hi = mid; } else { return true; }
    }
    return false;
}

fn binarySearchU32(sorted: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] < needle) { lo = mid + 1; } else if (sorted[mid] > needle) { hi = mid; } else { return true; }
    }
    return false;
}

fn binarySearchSym(sorted: []const Sym, needle: Sym): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = sorted[mid];
        if (cur.file < needle.file || (cur.file == needle.file && cur.id < needle.id)) { lo = mid + 1; } else if (cur.file > needle.file || (cur.file == needle.file && cur.id > needle.id)) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

fn binarySearchFileExpr(sorted: []const FileExprKey, file: FileId, expr: ExprId): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = sorted[mid];
        if (cur.file < file || (cur.file == file && cur.expr < expr)) { lo = mid + 1; } else if (cur.file > file || (cur.file == file && cur.expr > expr)) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

fn findByInnerKey(sorted: []const InnerIndexEntry, file: FileId, callback: FnId): u32? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const k = sorted[mid].key;
        if (k.file < file || (k.file == file && k.callback < callback)) { lo = mid + 1; } else if (k.file > file || (k.file == file && k.callback > callback)) {
            hi = mid;
        } else {
            return sorted[mid].number;
        }
    }
    return null;
}

fn findByFileExprKey(sorted: []const FileExprIndexEntry, file: FileId, expr: ExprId): u32? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const k = sorted[mid].key;
        if (k.file < file || (k.file == file && k.expr < expr)) { lo = mid + 1; } else if (k.file > file || (k.file == file && k.expr > expr)) {
            hi = mid;
        } else {
            return sorted[mid].number;
        }
    }
    return null;
}

fn findByFileStmtKey(sorted: []const FileStmtIndexEntry, file: FileId, stmt: StmtId): u32? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const k = sorted[mid].key;
        if (k.file < file || (k.file == file && k.stmt < stmt)) { lo = mid + 1; } else if (k.file > file || (k.file == file && k.stmt > stmt)) {
            hi = mid;
        } else {
            return sorted[mid].number;
        }
    }
    return null;
}

fn findBySymNumber(sorted: []const SymNumberEntry, sym: Sym): u32? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const k = sorted[mid].sym;
        if (k.file < sym.file || (k.file == sym.file && k.id < sym.id)) { lo = mid + 1; } else if (k.file > sym.file || (k.file == sym.file && k.id > sym.id)) {
            hi = mid;
        } else {
            return sorted[mid].number;
        }
    }
    return null;
}

fn findOwnAccessByNode(sorted: []const OwnAccess, node: ExprId): OwnAccess? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].node < node) { lo = mid + 1; } else if (sorted[mid].node > node) {
            hi = mid;
        } else {
            return sorted[mid];
        }
    }
    return null;
}

fn findSymbolIndex(sorted: []const SymbolIndexEntry, sym: SymbolId): usize? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].symbol < sym) { lo = mid + 1; } else if (sorted[mid].symbol > sym) { hi = mid; } else { return mid; }
    }
    return null;
}

fn lessThanU32(ctx: void, a: u32, b: u32): bool {
    * = ctx;
    return a < b;
}

fn lessThanSym(ctx: void, a: Sym, b: Sym): bool {
    * = ctx;
    if (a.file != b.file) return a.file < b.file;
    return a.id < b.id;
}

fn lessThanCreation(ctx: void, a: Creation, b: Creation): bool {
    * = ctx;
    if (a.name != b.name) return a.name < b.name;
    return a.start < b.start;
}

fn lessThanAlias(ctx: void, a: Alias, b: Alias): bool {
    * = ctx;
    if (a.name != b.name) return a.name < b.name;
    return a.start < b.start;
}

fn lessThanAccessByName(ctx: void, a: Access, b: Access): bool {
    * = ctx;
    return a.name < b.name;
}

fn lessThanOwnAccessByNode(ctx: void, a: OwnAccess, b: OwnAccess): bool {
    * = ctx;
    return a.node < b.node;
}

fn lessThanStarByStart(ctx: void, a: Star, b: Star): bool {
    * = ctx;
    return a.start < b.start;
}

fn lessThanInnerIndexEntry(ctx: void, a: InnerIndexEntry, b: InnerIndexEntry): bool {
    * = ctx;
    if (a.key.file != b.key.file) return a.key.file < b.key.file;
    return a.key.callback < b.key.callback;
}

fn lessThanFileExprIndexEntry(ctx: void, a: FileExprIndexEntry, b: FileExprIndexEntry): bool {
    * = ctx;
    if (a.key.file != b.key.file) return a.key.file < b.key.file;
    return a.key.expr < b.key.expr;
}

fn lessThanFileStmtIndexEntry(ctx: void, a: FileStmtIndexEntry, b: FileStmtIndexEntry): bool {
    * = ctx;
    if (a.key.file != b.key.file) return a.key.file < b.key.file;
    return a.key.stmt < b.key.stmt;
}

fn lessThanFileExprKey(ctx: void, a: FileExprKey, b: FileExprKey): bool {
    * = ctx;
    if (a.file != b.file) return a.file < b.file;
    return a.expr < b.expr;
}

fn lessThanSymNumberEntry(ctx: void, a: SymNumberEntry, b: SymNumberEntry): bool {
    * = ctx;
    if (a.sym.file != b.sym.file) return a.sym.file < b.sym.file;
    if (a.sym.id != b.sym.id) return a.sym.id < b.sym.id;
    return a.number < b.number;
}

fn lessThanSymbolIndexEntry(ctx: void, a: SymbolIndexEntry, b: SymbolIndexEntry): bool {
    * = ctx;
    if (a.symbol != b.symbol) return a.symbol < b.symbol;
    return a.index < b.index;
}

fn dedupU32(list: *std.array_list.Managed(u32)) {
    if (list.items.len <= 1) return;
    let write_idx: usize = 1;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        if (list.items[i] != list.items[write_idx - 1]) {
            list.items[write_idx] = list.items[i];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn dedupSym(list: *std.array_list.Managed(Sym)) {
    if (list.items.len <= 1) return;
    let write_idx: usize = 1;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        if (!list.items[i].eql(list.items[write_idx - 1])) {
            list.items[write_idx] = list.items[i];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn dedupSymNumber(list: *std.array_list.Managed(SymNumberEntry)) {
    if (list.items.len <= 1) return;
    let write_idx: usize = 1;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const prev = list.items[write_idx - 1];
        const cur = list.items[i];
        if (!cur.sym.eql(prev.sym) || cur.number != prev.number) {
            list.items[write_idx] = cur;
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

// ---------------------------------------------------------------------------
// ModuleText
// ---------------------------------------------------------------------------

pub struct ModuleText {
    allocator: std.mem.Allocator,
    file: FileId,
    inner: FnId?,
    is_half: bool,
    has_names: bool,
    own_accesses: std.array_list.Managed(OwnAccess),
    creations: std.array_list.Managed(Creation),
    aliases: std.array_list.Managed(Alias),
    fixed_getters: std.array_list.Managed(FixedGetter),
    defined_values: std.array_list.Managed(ExprAtomPair),
    marker_nodes: std.array_list.Managed(ExprId),
    erased: std.array_list.Managed(StmtId),
    evaluated_at_store: StmtId?,
    stars: std.array_list.Managed(Star),
    spreads: std.array_list.Managed(SpreadOfRequired),
    assignments: std.array_list.Managed(ExprId),
    names_left_by_stars: std.array_list.Managed(Atom),
    holders_in_erased_getters: std.array_list.Managed(ExprId),
    names_read: std.array_list.Managed(Atom),
    names_called: std.array_list.Managed(Atom),
    marker: Marker,
    is_marker_ignored_by_imports: bool,
    runs_in_place: bool,
    names_hidden_from_loops: std.array_list.Managed(Atom),
    needs_wrapped_body: bool,
    uses_module_object: bool,
    is_replaced_late: bool,
    exports_ordinary_object: bool,
    /// The body uses its exports, and ends with a function or a class in place of them.
    exports_function: bool,
    exports_ignore_this: bool,
    replaced_by: ExprId?,
    first_exports_are_unread: bool,
    static fn initEmpty(allocator: std.mem.Allocator, file: FileId, inner: FnId?, is_half: bool): ModuleText {
        return ModuleText{
            allocator: allocator,
            file: file,
            inner: inner,
            is_half: is_half,
            has_names: false,
            own_accesses: std.array_list.Managed(OwnAccess).init(allocator),
            creations: std.array_list.Managed(Creation).init(allocator),
            aliases: std.array_list.Managed(Alias).init(allocator),
            fixed_getters: std.array_list.Managed(FixedGetter).init(allocator),
            defined_values: std.array_list.Managed(ExprAtomPair).init(allocator),
            marker_nodes: std.array_list.Managed(ExprId).init(allocator),
            erased: std.array_list.Managed(StmtId).init(allocator),
            evaluated_at_store: null,
            stars: std.array_list.Managed(Star).init(allocator),
            spreads: std.array_list.Managed(SpreadOfRequired).init(allocator),
            assignments: std.array_list.Managed(ExprId).init(allocator),
            names_left_by_stars: std.array_list.Managed(Atom).init(allocator),
            holders_in_erased_getters: std.array_list.Managed(ExprId).init(allocator),
            names_read: std.array_list.Managed(Atom).init(allocator),
            names_called: std.array_list.Managed(Atom).init(allocator),
            marker: .Unknown,
            is_marker_ignored_by_imports: false,
            runs_in_place: false,
            names_hidden_from_loops: std.array_list.Managed(Atom).init(allocator),
            needs_wrapped_body: false,
            uses_module_object: false,
            is_replaced_late: false,
            exports_ordinary_object: false,
            exports_function: false,
            exports_ignore_this: false,
            replaced_by: null,
            first_exports_are_unread: false,
        };
    }
    ~init() {
        _.own_accesses.deinit();
        _.creations.deinit();
        _.aliases.deinit();
        _.fixed_getters.deinit();
        _.defined_values.deinit();
        _.marker_nodes.deinit();
        _.erased.deinit();
        _.stars.deinit();
        for (*sp of _.spreads.items) { sp.~init(); }
        _.spreads.deinit();
        _.assignments.deinit();
        _.names_left_by_stars.deinit();
        _.holders_in_erased_getters.deinit();
        _.names_read.deinit();
        _.names_called.deinit();
        _.names_hidden_from_loops.deinit();
    }
    fn module(): ModuleRef {
        if (cb := _.inner) {
            return ModuleRef{ Inner: InnerModuleKey{ file: _.file, callback: cb } };
        }
        return ModuleRef{ File: _.file };
    }
    /// Nothing reads the names that `star` brings, if listing those of its module has no effects.
    fn onlyLoads(star: Star): bool {
        if (!_.first_exports_are_unread) return false;
        return switch (star.form) { .Binds b => b.is_onto_first_exports, else => false, };
    }
    fn listsNamesWithoutEffects(): bool  { return _.has_names || _.exports_ordinary_object; }
    fn forgetNames(*_) {
        _.has_names = false;
        _.creations.clearRetainingCapacity();
        _.aliases.clearRetainingCapacity();
        _.erased.clearRetainingCapacity();
        _.evaluated_at_store = null;
        _.defined_values.clearRetainingCapacity();
        _.marker = .Unknown;
    }
    fn creationsOf(name: Atom): []const Creation  { return rangeOfCreations(_.creations.items, name); }
    fn aliasOf(name: Atom): Alias? {
        const range = rangeOfAliases(_.aliases.items, name);
        if (range.len == 0) return null;
        return range[0];
    }
    fn fixedGetterOf(name: Atom): FixedGetter? {
        const range = rangeOfFixedGetters(_.fixed_getters.items, name);
        if (range.len == 0) return null;
        return range[0];
    }
    fn alwaysCreates(name: Atom): bool {
        if (_.aliasOf(name) != null) return true;
        for (c of _.creationsOf(name)) { if (c.isInOrder()) return true; }
        return false;
    }
    fn listsOnlyEnumerableNames(): bool {
        return _.aliases.items.len > 0
            && !_.is_marker_ignored_by_imports
            && !_.marker.isAbsent();
    }
    fn alwaysLists(name: Atom): bool {
        let is_enumerable = false;
        let is_accessor = false;
        if (al := _.aliasOf(name)) {
            is_enumerable = al.is_enumerable;
            is_accessor = true;
        } else {
            const creations = _.creationsOf(name);
            if (creations.len == 0) return false;
            is_enumerable = creations[0].is_enumerable;
            is_accessor = false;
        }
        return _.alwaysCreates(name)
            && isListedForImporters(is_enumerable, is_accessor, _.listsOnlyEnumerableNames());
    }
    fn isAlwaysFoundByStatements(name: Atom): bool {
        if (_.runs_in_place) { return _.alwaysLists(name); }
        return _.alwaysCreates(name);
    }
    fn mayLookAtThisUnder(name: Atom): bool {
        if (al := _.aliasOf(name)) {
            return switch (al.target) { .Binding => al.value == .Unknown, .Member => true, };
        }
        for (c of _.creationsOf(name)) { if (c.value == .Unknown) return true; }
        return false;
    }
    fn knowsAllNames(): bool {
        if (!_.has_names) return false;
        for (c of _.creations.items) { if (!_.alwaysCreates(c.name)) return false; }
        return true;
    }
}

// ---------------------------------------------------------------------------
// View Interfaces for Decoupled Analysis & Compilation Context
// ---------------------------------------------------------------------------

pub struct HirView {
    ctx: *!?,
    expr_count: u32,
    stmt_count: u32,
    export_spec_count: u32,
    body: []const StmtId,
    is_js: bool,
    expr_fn: *const fn (*!?, ExprId): ExprNode,
    stmt_fn: *const fn (*!?, StmtId): StmtNode,
    fn_node_fn: *const fn (*!?, FnId): FnNode,
    call_fn: *const fn (*!?, CallId): CallNode,
    prop_fn: *const fn (*!?, PropId): PropNode,
    pat_fn: *const fn (*!?, PatId): PatNode,
    pat_prop_fn: *const fn (*!?, PatPropId): PatPropNode,
    pat_elem_fn: *const fn (*!?, PatElemId): PatElemNode,
    var_decl_fn: *const fn (*!?, VarDeclId): VarDeclNode,
    import_equals_fn: *const fn (*!?, ImportEqualsId): ImportEqualsNode,
    import_node_fn: *const fn (*!?, ImportId): ImportNode,
    import_spec_fn: *const fn (*!?, ImportSpecId): ImportSpecNode,
    export_from_fn: *const fn (*!?, ExportFromId): ExportFromNode,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    member_key_fn: *const fn (*!?, ExprId): MemberKeyResult?,
    fn exprAt(id: ExprId): ExprNode { return _.expr_fn(_.ctx, id); }
    fn stmtAt(id: StmtId): StmtNode { return _.stmt_fn(_.ctx, id); }
    fn fnAt(id: FnId): FnNode { return _.fn_node_fn(_.ctx, id); }
    fn callAt(id: CallId): CallNode { return _.call_fn(_.ctx, id); }
    fn propAt(id: PropId): PropNode { return _.prop_fn(_.ctx, id); }
    fn patAt(id: PatId): PatNode { return _.pat_fn(_.ctx, id); }
    fn patPropAt(id: PatPropId): PatPropNode { return _.pat_prop_fn(_.ctx, id); }
    fn patElemAt(id: PatElemId): PatElemNode { return _.pat_elem_fn(_.ctx, id); }
    fn varDeclAt(id: VarDeclId): VarDeclNode { return _.var_decl_fn(_.ctx, id); }
    fn importEqualsAt(id: ImportEqualsId): ImportEqualsNode { return _.import_equals_fn(_.ctx, id); }
    fn importAt(id: ImportId): ImportNode { return _.import_node_fn(_.ctx, id); }
    fn importSpecAt(id: ImportSpecId): ImportSpecNode { return _.import_spec_fn(_.ctx, id); }
    fn exportFromAt(id: ExportFromId): ExportFromNode { return _.export_from_fn(_.ctx, id); }
    fn skipTypeAssertions(id: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, id); }
    fn memberKey(id: ExprId): MemberKeyResult? { return _.member_key_fn(_.ctx, id); }
}

pub struct BoundView {
    ctx: *!?,
    file_uses_arguments: bool,
    eval_calls: []const ExprId,
    scope_kinds: []const ScopeKind,
    unbound_name_stores: []const ExprId,
    ident_bindings: []const IdentBindingPair,
    export_assignments_in_namespaces: []const StmtId,
    parent_of_expr_fn: *const fn (*!?, ExprId): Parent,
    parent_of_stmt_fn: *const fn (*!?, StmtId): Parent,
    prop_owner_fn: *const fn (*!?, PropId): ExprId,
    var_stmt_fn: *const fn (*!?, VarDeclId): StmtId,
    param_fn_fn: *const fn (*!?, ParamId): FnId,
    pat_parent_fn: *const fn (*!?, PatId): PatParent,
    fn_owner_fn: *const fn (*!?, FnId): FnOwner,
    fn_returns_fn: *const fn (*!?, FnId): []const StmtId,
    function_flags_fn: *const fn (*!?, FnId): u32,
    scope_of_stmt_fn: *const fn (*!?, StmtId): ScopeId,
    code_unit_fn: *const fn (*!?, ScopeId): CodeUnit,
    top_scope_fn: *const fn (*!?, CodeUnit, FnId?): ScopeId,
    symbol_scope_fn: *const fn (*!?, SymbolId): ScopeId,
    binding_fn: *const fn (*!?, ExprId): Binding,
    binding_kind_fn: *const fn (*!?, SymbolId): BindingKind,
    binding_stability_fn: *const fn (*!?, SymbolId): BindingStability,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    binding_initializer_fn: *const fn (*!?, SymbolId): BindingInitializer,
    initializing_declaration_fn: *const fn (*!?, SymbolId): Decl?,
    static_initialized_symbol_fn: *const fn (*!?, PatId): SymbolId?,
    declared_symbol_fn: *const fn (*!?, Decl): SymbolId,
    is_visible_to_eval_fn: *const fn (*!?, SymbolId): bool,
    has_runtime_value_fn: *const fn (*!?, SymbolId): bool,
    is_evaluated_ident_fn: *const fn (*!?, ExprId): bool,
    is_in_type_query_fn: *const fn (*!?, ExprId): bool,
    exported_binding_fn: *const fn (*!?, ExportSpecId): Binding,
    get_assignment_target_fn: *const fn (*!?, ExprId): AssignmentTarget?,
    parent_of_pattern_fn: *const fn (*!?, PatId): Parent,
    find_outermost_type_assertion_fn: *const fn (*!?, ExprId): ExprId,
    redeclares_wrapper_fn: *const fn (*!?): bool,
    is_operand_of_typeof_fn: *const fn (*!?, ExprId): bool,
    fn parentOfExpr(id: ExprId): Parent { return _.parent_of_expr_fn(_.ctx, id); }
    fn parentOfStmt(id: StmtId): Parent { return _.parent_of_stmt_fn(_.ctx, id); }
    fn propOwner(id: PropId): ExprId { return _.prop_owner_fn(_.ctx, id); }
    fn varStmt(id: VarDeclId): StmtId { return _.var_stmt_fn(_.ctx, id); }
    fn paramFn(id: ParamId): FnId { return _.param_fn_fn(_.ctx, id); }
    fn patParent(id: PatId): PatParent { return _.pat_parent_fn(_.ctx, id); }
    fn fnOwner(id: FnId): FnOwner { return _.fn_owner_fn(_.ctx, id); }
    fn fnReturns(id: FnId): []const StmtId { return _.fn_returns_fn(_.ctx, id); }
    fn functionFlags(id: FnId): u32 { return _.function_flags_fn(_.ctx, id); }
    fn scopeOfStmt(id: StmtId): ScopeId { return _.scope_of_stmt_fn(_.ctx, id); }
    fn codeUnit(scope: ScopeId): CodeUnit { return _.code_unit_fn(_.ctx, scope); }
    fn topScope(unit: CodeUnit, cb: FnId?): ScopeId { return _.top_scope_fn(_.ctx, unit, cb); }
    fn symbolScope(sym: SymbolId): ScopeId { return _.symbol_scope_fn(_.ctx, sym); }
    fn binding(id: ExprId): Binding { return _.binding_fn(_.ctx, id); }
    fn bindingKind(sym: SymbolId): BindingKind { return _.binding_kind_fn(_.ctx, sym); }
    fn bindingStability(sym: SymbolId): BindingStability { return _.binding_stability_fn(_.ctx, sym); }
    fn isStableBinding(sym: SymbolId): bool { return _.is_stable_binding_fn(_.ctx, sym); }
    fn bindingInitializer(sym: SymbolId): BindingInitializer { return _.binding_initializer_fn(_.ctx, sym); }
    fn initializingDeclaration(sym: SymbolId): Decl? { return _.initializing_declaration_fn(_.ctx, sym); }
    fn staticInitializedSymbol(pat: PatId): SymbolId? { return _.static_initialized_symbol_fn(_.ctx, pat); }
    fn declaredSymbol(d: Decl): SymbolId { return _.declared_symbol_fn(_.ctx, d); }
    fn isVisibleToEval(sym: SymbolId): bool { return _.is_visible_to_eval_fn(_.ctx, sym); }
    fn hasRuntimeValue(sym: SymbolId): bool { return _.has_runtime_value_fn(_.ctx, sym); }
    fn isEvaluatedIdent(id: ExprId): bool { return _.is_evaluated_ident_fn(_.ctx, id); }
    fn isInTypeQuery(id: ExprId): bool { return _.is_in_type_query_fn(_.ctx, id); }
    fn exportedBinding(id: ExportSpecId): Binding { return _.exported_binding_fn(_.ctx, id); }
    fn getAssignmentTarget(id: ExprId): AssignmentTarget? { return _.get_assignment_target_fn(_.ctx, id); }
    fn parentOfPattern(pat: PatId): Parent { return _.parent_of_pattern_fn(_.ctx, pat); }
    fn findOutermostTypeAssertion(id: ExprId): ExprId { return _.find_outermost_type_assertion_fn(_.ctx, id); }
    fn redeclaresWrapper(): bool { return _.redeclares_wrapper_fn(_.ctx); }
    fn isOperandOfTypeof(id: ExprId): bool { return _.is_operand_of_typeof_fn(_.ctx, id); }
}

pub struct DecisionsView {
    ctx: *!?,
    constant_fn: *const fn (*!?, ExprId): FoldedVal,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    is_dead_stmt_fn: *const fn (*!?, StmtId): bool,
    fn constant(expr: ExprId): FoldedVal { return _.constant_fn(_.ctx, expr); }
    fn isDeadExpr(expr: ExprId): bool { return _.is_dead_expr_fn(_.ctx, expr); }
    fn isDeadStmt(stmt: StmtId): bool { return _.is_dead_stmt_fn(_.ctx, stmt); }
}

pub struct AnalysisView {
    ctx: *!?,
    has_esm_syntax: bool,
    jsx_takes_this: bool,
    import_sites: []const ImportSiteInfo,
    bindings_read_without_expr: []const Binding,
    import_site_of_call_fn: *const fn (*!?, ExprId): usize?,
    evaluates_own_this_fn: *const fn (*!?, FnId): bool,
    fn importSiteOfCall(call: ExprId): usize? { return _.import_site_of_call_fn(_.ctx, call); }
    fn evaluatesOwnThis(func: FnId): bool { return _.evaluates_own_this_fn(_.ctx, func); }
}

pub struct BuiltinsView {
    ctx: *!?,
    reaches_module_cache: bool,
    may_store_path_of_main_module: bool,
    module_object_mentions: []const ModuleObjectMention,
    builtin_of_expression_fn: *const fn (*!?, ExprId): BuiltinId?,
    is_stored_with_module_exports_fn: *const fn (*!?, ExprId): bool,
    fn builtinOfExpression(expr: ExprId): BuiltinId? { return _.builtin_of_expression_fn(_.ctx, expr); }
    fn isStoredWithModuleExports(expr: ExprId): bool { return _.is_stored_with_module_exports_fn(_.ctx, expr); }
}

pub struct KnownHelpersView {
    ctx: *!?,
    certain_callee_fn: *const fn (*!?, FileId, ExprId): KnownFunctionInfo?,
    callee_after_load_fn: *const fn (*!?, FileId, ExprId): KnownFunctionInfo?,
    file_has_star_fn: *const fn (*!?, FileId): bool,
    binding_all_getters_fn: *const fn (*!?, FileId, SymbolId): bool,
    fn certainCallee(file: FileId, callee: ExprId): KnownFunctionInfo?  { return _.certain_callee_fn(_.ctx, file, callee); }
    fn calleeAfterLoad(file: FileId, value: ExprId): KnownFunctionInfo?  { return _.callee_after_load_fn(_.ctx, file, value); }
    fn fileHasStar(file: FileId): bool  { return _.file_has_star_fn(_.ctx, file); }
    fn bindingAllGetters(file: FileId, sym: SymbolId): bool  { return _.binding_all_getters_fn(_.ctx, file, sym); }
}

pub struct FileTextView {
    ctx: *!?,
    may_replace_require: bool,
    inner_commonjs_calls: []const InnerCallPair,
    always_evaluates_fn: *const fn (*!?, ExprId, ExprId): bool,
    is_called_where_written_fn: *const fn (*!?, FnId): bool,
    is_free_fn: *const fn (*!?, ExprId, CommonJsVariable): bool,
    find_inner_cjs_of_call_fn: *const fn (*!?, ExprId): ModuleRef?,
    fn alwaysEvaluates(user: ExprId, operand: ExprId): bool  { return _.always_evaluates_fn(_.ctx, user, operand); }
    fn isCalledWhereWritten(func: FnId): bool  { return _.is_called_where_written_fn(_.ctx, func); }
    fn isFree(expr: ExprId, variable: CommonJsVariable): bool  { return _.is_free_fn(_.ctx, expr, variable); }
    fn findInnerCommonjsOfCall(call: ExprId): ModuleRef?  { return _.find_inner_cjs_of_call_fn(_.ctx, call); }
}

pub struct WrappedModulesView {
    ctx: *!?,
    of_file_fn: *const fn (*!?, FileId): []const InnerModule,
    helper_of_member_fn: *const fn (*!?, FileId, ExprId): KnownFunctionInfo?,
    fn ofFile(file: FileId): []const InnerModule { return _.of_file_fn(_.ctx, file); }
    fn helperOfMember(file: FileId, callee: ExprId): KnownFunctionInfo?  { return _.helper_of_member_fn(_.ctx, file, callee); }
}

pub struct ModuleSetView {
    ctx: *!?,
    compiled_files: []const FileId,
    record_files: []const FileId,
    wrapped: WrappedModulesView,
    interop_fn: *const fn (*!?, ModuleRef): Interop,
    may_be_reevaluated_fn: *const fn (*!?, FileId): bool,
    module_behind_fn: *const fn (*!?, ModuleRef): ModuleRef,
    fn interop(module: ModuleRef): Interop { return _.interop_fn(_.ctx, module); }
    fn mayBeReevaluated(file: FileId): bool { return _.may_be_reevaluated_fn(_.ctx, file); }
    fn moduleBehind(module: ModuleRef): ModuleRef { return _.module_behind_fn(_.ctx, module); }
}

pub struct ExportTablesView {
    ctx: *!?,
    absent_commonjs_names: []const CommonJsImport,
    dropped_commonjs_names: []const CommonJsImport,
    resolve_required_fn: *const fn (*!?, ModuleRef, Atom): ResolvedExport,
    is_copied_fn: *const fn (*!?, ModuleRef, Atom): bool,
    is_copy_of_name_fn: *const fn (*!?, ModuleRef, Atom): bool,
    names_fn: *const fn (*!?, FileId): []const TableNameEntry,
    fn resolveRequired(module: ModuleRef, name: Atom): ResolvedExport  { return _.resolve_required_fn(_.ctx, module, name); }
    fn isCopied(module: ModuleRef, name: Atom): bool  { return _.is_copied_fn(_.ctx, module, name); }
    fn isCopyOfName(module: ModuleRef, name: Atom): bool  { return _.is_copy_of_name_fn(_.ctx, module, name); }
    fn names(file: FileId): []const TableNameEntry  { return _.names_fn(_.ctx, file); }
}

pub struct ScansView {
    ctx: *!?,
    of_fn: *const fn (*!?, FileId): FileScanView,
    fn of(file: FileId): FileScanView { return _.of_fn(_.ctx, file); }
}

pub struct QuietView {
    ctx: *!?,
    is_quiet_statement_fn: *const fn (*!?, StmtId, []const CallId): bool,
    is_quiet_expression_fn: *const fn (*!?, ExprId, []const CallId): bool,
    fn isQuietStatement(stmt: StmtId, defs: []const CallId): bool  { return _.is_quiet_statement_fn(_.ctx, stmt, defs); }
    fn isQuietExpression(expr: ExprId, defs: []const CallId): bool  { return _.is_quiet_expression_fn(_.ctx, expr, defs); }
}

pub struct BindInput {
    ctx: *!?,
    module_count: usize,
    entry_points: []const FileId,
    runs_tests: bool,
    runs_in_place: bool,
    in_parallel: bool,
    known_helpers: KnownHelpersView,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    is_plain_name_fn: *const fn (*!?, Atom): bool,
    is_library_file_fn: *const fn (*!?, FileId): bool,
    hir_fn: *const fn (*!?, FileId): HirView,
    bound_fn: *const fn (*!?, FileId): BoundView,
    analysis_fn: *const fn (*!?, FileId): AnalysisView,
    decisions_fn: *const fn (*!?, FileId): DecisionsView,
    builtins_fn: *const fn (*!?, FileId): BuiltinsView?,
    file_text_fn: *const fn (*!?, FileId): FileTextView,
    quiet_fn: *const fn (*!?, FileId): QuietView,
    written_descriptor_fn: *const fn (*!?, FileId, ExprId): WrittenDescriptor?,
    find_inline_stars_fn: *const fn (*!?, FileId, std.mem.Allocator): std.array_list.Managed(InlineStar),
    read_list_of_names_fn: *const fn (*!?, FileId, []const InlineStar, SymbolId, std.mem.Allocator): (std.array_list.Managed(Atom))?,
    summarize_file_fn: *const fn (*!?, FileId, std.mem.Allocator): ExportsSummary,
    summarize_inner_fn: *const fn (*!?, FileId, []const InnerModule, std.mem.Allocator): std.array_list.Managed(ExportsSummary),
    collect_seen_namespaces_fn: *const fn (*!?, std.mem.Allocator): std.array_list.Managed(FileId),
    fn sourceKind(file: FileId): SourceKind { return _.source_kind_fn(_.ctx, file); }
    fn isPlainName(name: Atom): bool { return _.is_plain_name_fn(_.ctx, name); }
    fn isLibraryFile(file: FileId): bool { return _.is_library_file_fn(_.ctx, file); }
    fn hirOf(file: FileId): HirView { return _.hir_fn(_.ctx, file); }
    fn boundOf(file: FileId): BoundView { return _.bound_fn(_.ctx, file); }
    fn analysisOf(file: FileId): AnalysisView { return _.analysis_fn(_.ctx, file); }
    fn decisionsOf(file: FileId): DecisionsView { return _.decisions_fn(_.ctx, file); }
    fn builtinsOf(file: FileId): BuiltinsView? { return _.builtins_fn(_.ctx, file); }
    fn fileTextOf(file: FileId): FileTextView { return _.file_text_fn(_.ctx, file); }
    fn quietOf(file: FileId): QuietView { return _.quiet_fn(_.ctx, file); }
    fn readWrittenDescriptor(file: FileId, expr: ExprId): WrittenDescriptor?  { return _.written_descriptor_fn(_.ctx, file, expr); }
}

pub struct CommonJsInput {
    bind: *const BindInput,
    scans: ScansView,
    modules: ModuleSetView,
    half_ctx: *!?,
    half_fn: *const fn (*!?, ModuleRef): bool,
    half_at_link_ctx: *!?,
    half_at_link_fn: *const fn (*!?, ModuleRef): bool,
    is_prefix_root_ctx: *!?,
    is_prefix_root_fn: *const fn (*!?, FileId): bool,
    fn isHalf(module: ModuleRef): bool { return _.half_fn(_.half_ctx, module); }
    fn isHalfAtLink(module: ModuleRef): bool { return _.half_at_link_fn(_.half_at_link_ctx, module); }
    fn isPrefixRoot(file: FileId): bool { return _.is_prefix_root_fn(_.is_prefix_root_ctx, file); }
}

// ---------------------------------------------------------------------------
// Text: Per-File AST/Binding Query Context
// ---------------------------------------------------------------------------

pub struct ParentResult  { outermost: ExprId, parent: Parent, }

pub struct AssignPair  { assign_expr: ExprId, value_expr: ExprId, }

pub struct HelperCallResult  { user: ExprId, arg_count: usize, }

pub struct ClimbResult  { position: SitePosition, has_own_this: bool, }

pub union(enum) ClimbNode  { Expression: ExprId, Statement: StmtId, Function: FnId, }

pub struct BodyOfModule  { callback: FnId?, first_return: u32, }

pub struct Text {
    file: FileId,
    hir: HirView,
    bound: BoundView,
    analysis: AnalysisView,
    decisions: DecisionsView,
    builtins: BuiltinsView,
    bind: *const BindInput,
    places: FileTextView,
    has_super_computed: bool,
    has_super_val: bool,
    static fn initForFile(bind: *const BindInput, file: FileId): Text? {
        const builtins_opt = bind.builtinsOf(file); if (builtins_opt == null) return null; const builtins = builtins_opt.?;
        return Text{
            file: file,
            hir: bind.hirOf(file),
            bound: bind.boundOf(file),
            analysis: bind.analysisOf(file),
            decisions: bind.decisionsOf(file),
            builtins: builtins,
            bind: bind,
            places: bind.fileTextOf(file),
            has_super_computed: false,
            has_super_val: false,
        };
    }
    fn parent(expression: ExprId): ParentResult {
        const outermost = _.bound.findOutermostTypeAssertion(expression);
        return ParentResult{ outermost: outermost, parent: _.bound.parentOfExpr(outermost), }; }
    fn statementOf(expression: ExprId): StmtId? {
        const res = _.parent(expression);
        return switch (res.parent) {
            .Stmt s => switch (_.hir.stmtAt(s).kind) {
                .Expr => s,
                else => null,
            },
            else => null,
        };
    }
    fn constant(expression: ExprId): ConstantVal? {
        const expr = _.hir.skipTypeAssertions(expression);
        return switch (_.decisions.constant(expr)) { .Constant c => c, .ConstantOutsideDeadZone, .Unknown => null, };
    }
    fn isPlainName(name: Atom): bool  { return _.bind.isPlainName(name); }
    fn plainConstantName(key: ExprId): Atom? {
        const c_opt = _.constant(key); if (c_opt == null) return null; const c = c_opt.?;
        return switch (c) { .String s => if (_.isPlainName(s)) s else null, else => null, };
    }
    fn plainNameOfKey(key: MemberKey): Atom? {
        return switch (key) {
            .Name name => if (_.isPlainName(name)) name else null,
            .Computed computed => _.plainConstantName(computed),
            .PrivateName => null,
        };
    }
    fn isDeleted(access: ExprId): bool {
        const res = _.parent(access);
        return switch (res.parent) {
            .Expr user => if (user == NONE_ID) false else switch (_.hir.exprAt(user).kind) {
                .Unary u => u.op == .Delete,
                else => false,
            },
            else => false,
        };
    }
    fn definesProperty(callee: ExprId): bool {
        const c = _.hir.skipTypeAssertions(callee);
        const b_opt = _.builtins.builtinOfExpression(c); if (b_opt == null) return false; const b = b_opt.?;
        return b == .ObjectDefineProperty || b == .ReflectDefineProperty;
    }
    fn findAssignment(target: ExprId): AssignPair? {
        const res = _.parent(target);
        const user = switch (res.parent) { .Expr u => u, else => return null, };
        if (user == NONE_ID) return null;
        return switch (_.hir.exprAt(user).kind) {
            .Assign info => {
                if (!info.has_op
                    && info.target == res.outermost
                    && _.bound.getAssignmentTarget(user) == null)
                {
                    return AssignPair{ assign_expr: user, value_expr: info.value };
                }
                return null;
            },
            else => null,
        };
    }
    fn findRightSide(target: ExprId): ExprId? {
        const p = _.bound.parentOfExpr(target);
        const user = switch (p) { .Expr u => u, else => return null, };
        if (user == NONE_ID) return null;
        return switch (_.hir.exprAt(user).kind) { .Assign info => if (info.target == target) info.value else null, else => null, };
    }
    fn findAccess(object: ExprId): Access? {
        const res = _.parent(object);
        const node = switch (res.parent) { .Expr u => u, else => return null, };
        if (node == NONE_ID) return null;
        const mk_opt = _.hir.memberKey(node); if (mk_opt == null) return null; const mk = mk_opt.?;
        const chain: Chain = switch (_.hir.exprAt(node).kind) {
            .Dot d => d.chain,
            .Index ix => ix.chain,
            else => return null,
        };
        if (mk.object != res.outermost || chain != .No) { return null; }
        const name_opt = _.plainNameOfKey(mk.key); if (name_opt == null) return null; const name = name_opt.?;
        const node_parent = _.parent(node);
        if (target := _.bound.getAssignmentTarget(node_parent.outermost)) {
            let kind: AccessKind = AccessKind{ Store: .Unknown };
            switch (target) {
                .Assign op_opt => {
                    if (op_opt == null) {
                        if (assign := _.findAssignment(node)) {
                            kind = AccessKind{ Store: _.classifyValue(assign.value_expr, 0) };
                        } else {
                            kind = AccessKind{ Store: .Unknown };
                        }
                    } else {
                        const op = op_opt.?;
                        if (op == .And || op == .Or || op == .Nullish) {
                            let stored: StoredValue = .Unknown;
                            if (rhs := _.findRightSide(node_parent.outermost)) { stored = _.classifyValue(rhs, 0); }
                            kind = AccessKind{ Choice: stored };
                        } else {
                            kind = .Update;
                        }
                    }
                },
                .ForInOrOf => {
                    kind = AccessKind{ Store: .Unknown };
                },
                .Unary => {
                    kind = .Update;
                },
            }
            return Access{ node: node, name: name, kind: kind };
        }
        let kind: AccessKind = .Read;
        switch (node_parent.parent) {
            .Expr user => {
                if (user != NONE_ID) {
                    switch (_.hir.exprAt(user).kind) {
                        .Call cid => {
                            if (_.hir.callAt(cid).callee == node_parent.outermost) { kind = .Call; }
                        },
                        .TaggedTemplate cid => {
                            if (_.hir.callAt(cid).callee == node_parent.outermost) { kind = .Call; }
                        },
                        .Unary u => {
                            if (u.op == .Delete) return null;
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
        return Access{ node: node, name: name, kind: kind };
    }
    fn onlyReadsOrTests(object: ExprId): bool {
        const res = _.parent(object);
        return switch (res.parent) {
            .VarInit decl => {
                const pat = _.hir.varDeclAt(decl).pat;
                return switch (_.hir.patAt(pat).kind) { .Object => true, else => false, };
            },
            .Stmt user => switch (_.hir.stmtAt(user).kind) {
                .Expr => true,
                .If t => t == res.outermost,
                .While t => t == res.outermost,
                .DoWhile t => t == res.outermost,
                .For t => t == res.outermost,
                else => false,
            },
            .Expr user => {
                if (user == NONE_ID) return false;
                return switch (_.hir.exprAt(user).kind) {
                    .Unary u => u.op == .Not || u.op == .Typeof || u.op == .Void,
                    .Cond c => c.test_expr == res.outermost,
                    .Binary b => switch (b.op) {
                        .EqEq, .NotEq, .EqEqEq, .NotEqEq => true,
                        .And => b.left == res.outermost,
                        else => false,
                    },
                    else => false,
                };
            },
            else => false,
        };
    }
    fn fileNamesSuper(): bool {
        if (_.has_super_computed) return _.has_super_val;
        let idx: u32 = 0;
        while (idx < _.hir.expr_count) : (idx += 1) {
            switch (_.hir.exprAt(idx).kind) {
                .Super => return true,
                else => {},
            }
        }
        return false;
    }
    fn classifyFunction(function: FnId): StoredValue {
        const kind = _.hir.fnAt(function).kind;
        if (kind == .Arrow) return .IgnoresThis;
        const flags = _.bound.functionFlags(function);
        if ((flags & FN_INFO_HAS_DIRECT_EVAL) != 0) return .Unknown;
        if (_.analysis.evaluatesOwnThis(function)) return .Unknown;
        if (kind != .Decl && kind != .Expr && _.fileNamesSuper()) return .Unknown;
        return .IgnoresThis;
    }
    fn classifyName(name: ExprId, names_followed: u32): StoredValue {
        const MAX_NAMES_FOLLOWED: u32 = 8;
        const sym = switch (_.bound.binding(name)) { .Symbol s => s, else => return .Unknown, };
        if (names_followed == MAX_NAMES_FOLLOWED || !_.bound.isStableBinding(sym)) { return .Unknown; }
        return switch (_.bound.bindingInitializer(sym)) {
            .Function func => _.classifyFunction(func),
            .Class => .IgnoresThis,
            .Expression val => _.classifyValue(val, names_followed + 1),
            else => .Unknown,
        };
    }
    fn classifyValue(value_in: ExprId, names_followed: u32): StoredValue {
        const value = _.hir.skipTypeAssertions(value_in);
        if (c := _.constant(value)) {
            return switch (c) { .Undefined => .Undefined, else => .IgnoresThis, };
        }
        return switch (_.hir.exprAt(value).kind) {
            .Assign info => if (!info.has_op) _.classifyValue(info.value, names_followed) else .Unknown,
            .Fn func => _.classifyFunction(func),
            .Ident => _.classifyName(value, names_followed),
            .Class, .Object, .Array, .Regex, .Template => .IgnoresThis,
            else => .Unknown,
        };
    }
    fn alwaysEvaluates(user: ExprId, operand: ExprId): bool {
        return switch (_.hir.exprAt(user).kind) { .Yield, .Await, .Jsx => false, else => _.places.alwaysEvaluates(user, operand), };
    }
    /// What stands around the pattern that `expression` is a default or a computed key of.
    fn parentOfPatternWith(expression: ExprId): Parent? {
        return switch (_.bound.parentOfExpr(expression)) {
            .PatPropDefault prop => _.bound.parentOfPattern(_.hir.patPropAt(prop).value),
            .PatKey prop => _.bound.parentOfPattern(_.hir.patPropAt(prop).value),
            .PatElemDefault elem => _.bound.parentOfPattern(_.hir.patElemAt(elem).pat),
            else => null,
        };
    }
    fn climb(expression: ExprId, callback: FnId?): ClimbResult? {
        let position: SitePosition = .InOrder;
        let has_own_this = false;
        let node: ClimbNode = ClimbNode{ Expression: expression };
        while (true) {
            if (has_own_this && position == .Late) {
                return ClimbResult{ position: position, has_own_this: has_own_this };
            }
            let around_pattern: Parent? = null;
            switch (node) {
                .Expression child => {
                    around_pattern = _.parentOfPatternWith(child);
                },
                .Statement, .Function => {},
            }
            if (around_pattern != null) { position = position.maxWith(.Sometimes); }
            switch (node) {
                .Expression child => {
                    let p: Parent = _.bound.parentOfExpr(child);
                    if (ap := around_pattern) { p = ap; }
                    switch (p) {
                        .Expr user => {
                            if (user != NONE_ID) {
                                if (!_.alwaysEvaluates(user, child)) { position = position.maxWith(.Sometimes); }
                                node = ClimbNode{ Expression: user };
                            } else {
                                if (has_own_this) return ClimbResult{ position: .Late, has_own_this: true };
                                return null;
                            }
                        },
                        .Prop prop => {
                            node = ClimbNode{ Expression: _.bound.propOwner(prop) };
                        },
                        .PropKey prop => {
                            node = ClimbNode{ Expression: _.bound.propOwner(prop) };
                        },
                        .MethodKey prop => {
                            node = ClimbNode{ Expression: _.bound.propOwner(prop) };
                        },
                        .VarInit decl => {
                            node = ClimbNode{ Statement: _.bound.varStmt(decl) };
                        },
                        .Stmt user => {
                            const always_runs = switch (_.hir.stmtAt(user).kind) {
                                .Expr, .Throw, .ExportAssign, .If, .Switch => true,
                                else => false,
                            };
                            if (!always_runs) { position = position.maxWith(.Sometimes); }
                            node = ClimbNode{ Statement: user };
                        },
                        .FnBody func => {
                            node = ClimbNode{ Function: func };
                        },
                        .ParamDefault param => {
                            position = position.maxWith(.Sometimes);
                            node = ClimbNode{ Function: _.bound.paramFn(param) };
                        },
                        .MemberInit => {
                            return ClimbResult{ position: .Late, has_own_this: true };
                        },
                        .File => {
                            return ClimbResult{ position: position, has_own_this: has_own_this };
                        },
                        else => {
                            if (has_own_this) return ClimbResult{ position: .Late, has_own_this: true };
                            return null;
                        },
                    }
                },
                .Statement child => {
                    switch (_.bound.parentOfStmt(child)) {
                        .File => return ClimbResult{ position: position, has_own_this: has_own_this },
                        .FnBody func => {
                            node = ClimbNode{ Function: func };
                        },
                        .Stmt user => {
                            const is_block = switch (_.hir.stmtAt(user).kind) { .Block => true, else => false, };
                            if (!is_block) { position = position.maxWith(.Sometimes); }
                            node = ClimbNode{ Statement: user };
                        },
                        else => {
                            if (has_own_this) return ClimbResult{ position: .Late, has_own_this: true };
                            return null;
                        },
                    }
                },
                .Function func => {
                    if (cb := callback) {
                        if (cb == func) {
                            return ClimbResult{ position: position, has_own_this: has_own_this };
                        }
                    }
                    if (_.hir.fnAt(func).kind != .Arrow) { has_own_this = true; }
                    switch (_.bound.fnOwner(func)) {
                        .Expr written => {
                            if (_.places.isCalledWhereWritten(func)) { position = position.maxWith(.Sometimes); } else {
                                position = .Late;
                            }
                            node = ClimbNode{ Expression: written };
                        },
                        .Stmt stmt => {
                            position = .Late;
                            node = ClimbNode{ Statement: stmt };
                        },
                        .Member => return ClimbResult{ position: .Late, has_own_this: true },
                        .None, .Type => {
                            if (has_own_this) return ClimbResult{ position: .Late, has_own_this: true };
                            return null;
                        },
                    }
                },
            }
        }
    }
    fn findFirstReturn(callback: FnId?): u32 {
        let min_start: u32 = U32_MAX;
        if (cb := callback) {
            const returns = _.bound.fnReturns(cb);
            for (stmt of returns) {
                if (!_.decisions.isDeadStmt(stmt)) {
                    const s = _.hir.stmtAt(stmt).start;
                    if (s < min_start) min_start = s;
                }
            }
            return min_start;
        }
        let idx: u32 = 0;
        while (idx < _.hir.stmt_count) : (idx += 1) {
            const is_ret = switch (_.hir.stmtAt(idx).kind) { .Return => true, else => false, };
            if (!is_ret || _.decisions.isDeadStmt(idx)) continue;
            const scope = _.bound.scopeOfStmt(idx);
            if (scope != NONE_ID && _.bound.codeUnit(scope) == .File) {
                const s = _.hir.stmtAt(idx).start;
                if (s < min_start) min_start = s;
            }
        }
        return min_start;
    }
    fn positionIn(body: BodyOfModule, expression: ExprId): SitePosition {
        if (res := _.climb(expression, body.callback)) {
            if (res.position == .InOrder && _.hir.exprAt(expression).pos >= body.first_return) { return .Sometimes; }
            return res.position;
        }
        return .Late;
    }
}

// ---------------------------------------------------------------------------
// Module-Body & Taken-Object Analysis Functions
// ---------------------------------------------------------------------------

fn needsWrappedBody(text: *const Text): bool {
    if (text.bound.file_uses_arguments || text.bound.redeclaresWrapper()) { return true; }
    for (call of text.bound.eval_calls) { if (!text.decisions.isDeadExpr(call)) return true; }
    for (sk of text.bound.scope_kinds) { if (sk == .With) return true; }
    for (target of text.bound.unbound_name_stores) {
        if (text.decisions.isDeadExpr(target)) continue;
        switch (text.bound.binding(target)) {
            .CommonJs cjs => {
                if (cjs == .Exports) { if (!text.builtins.isStoredWithModuleExports(target)) return true; } else {
                    return true;
                }
            },
            .Symbol, .Arguments, .Free => {},
        }
    }
    return false;
}

fn findHolderDeclaredWith(text: *const Text, value: ExprId): SymbolId? {
    const res = text.parent(value);
    const decl = switch (res.parent) { .VarInit d => d, else => return null, };
    const vd = text.hir.varDeclAt(decl);
    const is_ident = switch (text.hir.patAt(vd.pat).kind) { .Ident => true, else => false, };
    if (!is_ident || (vd.flags & DECL_FLAG_EXPORT) != 0) { return null; }
    const holder_opt = text.bound.staticInitializedSymbol(vd.pat); if (holder_opt == null) return null; const holder = holder_opt.?;
    const is_mapped = text.bound.bindingStability(holder) == .MappedArgument;
    if (!is_mapped && !text.bound.isVisibleToEval(holder)) { return holder; }
    return null;
}

fn findCallOfHelperWithArgument(text: *const Text, argument: ExprId): HelperCallResult? {
    const res = text.parent(argument);
    const user = switch (res.parent) { .Expr u => u, else => return null, };
    if (user == NONE_ID) return null;
    const call_id = switch (text.hir.exprAt(user).kind) { .Call c => c, else => return null, };
    const call = text.hir.callAt(call_id);
    if (call.chain != .No || call.args.len == 0 || call.args[0] != res.outermost) { return null; }
    const known_opt = text.bind.known_helpers.certainCallee(text.file, call.callee); if (known_opt == null) return null; const known = known_opt.?;
    const hk = known.helper_kind;
    if (hk == .ToEsModule || hk == .ImportStar || hk == .ImportDefault) {
        return HelperCallResult{ user: user, arg_count: call.args.len };
    }
    return null;
}
// `{ ...require("./a") }`: the names are read, and what they hold is stored elsewhere.
fn isReadBySpreadAlone(text: *const Text, required: ExprId): bool {
    const res = text.parent(required);
    return switch (res.parent) {
        .Prop prop => text.hir.propAt(prop).kind == .Spread,
        .Expr user => {
            if (user == NONE_ID) return false;
            return switch (text.hir.exprAt(user).kind) {
                .Call cid => {
                    const call = text.hir.callAt(cid);
                    const callee = text.hir.skipTypeAssertions(call.callee);
                    const b_opt = text.builtins.builtinOfExpression(callee); if (b_opt == null) return false; const b = b_opt.?;
                    if (b != .ObjectAssign) return false;
                    let i: usize = 1;
                    while (i < call.args.len) : (i += 1) { if (call.args[i] == res.outermost) return true; }
                    return false;
                },
                else => false,
            };
        },
        else => false,
    };
}
// `__exportStar(require("./a"), exports);`: the helper reads the names and lays getters elsewhere.
fn isReadOnlyByStar(text: *const Text, required: ExprId): bool {
    const res = text.parent(required);
    const user = switch (res.parent) { .Expr u => u, else => return false, };
    if (user == NONE_ID) return false;
    const call_id = switch (text.hir.exprAt(user).kind) { .Call c => c, else => return false, };
    const call = text.hir.callAt(call_id);
    const known_opt = text.bind.known_helpers.certainCallee(text.file, call.callee); if (known_opt == null) return false; const known = known_opt.?;
    const is_star = known.shape == .ExportStarBindsNamesTheTargetLacks
        || known.shape == .ExportStarOfKeysIfMissing
        || known.shape == .ReExportCopiesAllButDefault;
    return is_star && text.statementOf(user) != null;
}

pub enum Held: u8 {
    Object = 0,
    Default = 1,
    Namespace = 2,
    Answer = 3,
    AnswerPastMarker = 4,
    fn shownAsDefault(): Held? {
        return switch (_) {
            .Namespace, .Answer => .Default,
            .AnswerPastMarker => .Object,
            .Object, .Default => null,
        };
    }
}

pub struct HolderEntry  { symbol: SymbolId, held: Held, module: ModuleRef, }

fn lessThanHolderEntry(ctx: void, a: HolderEntry, b: HolderEntry): bool {
    * = ctx;
    return a.symbol < b.symbol;
}

pub struct TakenObjects {
    required: std.array_list.Managed(ModuleRef),
    imported: std.array_list.Managed(ModuleRef),
    defaults: std.array_list.Managed(ModuleRef),
    called: std.array_list.Managed(ModuleAtomPair),
    reaches_module_objects: bool,
    static fn init(allocator: std.mem.Allocator): TakenObjects {
        return TakenObjects{
            required: std.array_list.Managed(ModuleRef).init(allocator),
            imported: std.array_list.Managed(ModuleRef).init(allocator),
            defaults: std.array_list.Managed(ModuleRef).init(allocator),
            called: std.array_list.Managed(ModuleAtomPair).init(allocator),
            reaches_module_objects: false,
        };
    }
    ~init() {
        _.required.deinit();
        _.imported.deinit();
        _.defaults.deinit();
        _.called.deinit();
    }
    fn take(*_, held: Held, module: ModuleRef)! {
        switch (held) {
            .Object, .Answer, .AnswerPastMarker => _.required.append(module)?,
            .Namespace => _.imported.append(module)?,
            .Default => _.defaults.append(module)?,
        }
    }
    fn lookAtUse(*_, text: *const Text, used: ExprId, held: Held, module: ModuleRef)! {
        if (shown := held.shownAsDefault()) {
            if (isDefaultTakenByPattern(text, used)) {
                _.take(shown, module)?;
                return;
            }
        }
        const access_opt = text.findAccess(used);
        if (access_opt == null) {
            if (!text.onlyReadsOrTests(used)) { _.take(held, module)?; }
            return;
        }
        const access = access_opt.?;
        const shown_as_default: Held? = if (access.name == KNOWN_DEFAULT) held.shownAsDefault() else null;
        switch (access.kind) {
            .Read => {
                if (shown := shown_as_default) { _.lookAtUse(text, access.node, shown, module)?; }
            },
            .Call => {
                if (access.name == KNOWN_ES_MODULE) { _.take(held, module)?; } else {
                    _.called.append(ModuleAtomPair{ module: module, name: access.name })?;
                }
            },
            .Choice stored => {
                if (access.name == KNOWN_ES_MODULE) { _.take(held, module)?; } else if (shown := shown_as_default) {
                    if (stored == .Undefined || stored == .IgnoresThis) { _.take(shown, module)?; } else {
                        _.take(held, module)?;
                    }
                } else if (stored == .Unknown) {
                    _.take(held, module)?;
                }
            },
            .Store stored => {
                if (access.name == KNOWN_ES_MODULE || stored == .Unknown) { _.take(held, module)?; }
            },
            .Update => {
                if (access.name == KNOWN_ES_MODULE) { _.take(held, module)?; }
            },
        }
    }
    fn lookAtAnswer(
        *_,
        text: *const Text,
        call: ExprId,
        module: ModuleRef,
        required_by_stars: []const FileExprKey,
        holders: *std.array_list.Managed(HolderEntry),
    )! {
        if (isReadOnlyByStar(text, call)
            || binarySearchFileExpr(required_by_stars, text.file, call)
            || isReadBySpreadAlone(text, call))
        {
            return;
        }
        let answer: ExprId = call;
        let held: Held = .Object;
        if (hc := findCallOfHelperWithArgument(text, call)) {
            answer = hc.user;
            held = if (hc.arg_count == 1) .Answer else .AnswerPastMarker;
        }
        if (holder := findHolderDeclaredWith(text, answer)) {
            holders.append(HolderEntry{ symbol: holder, held: held, module: module })?;
        } else {
            _.lookAtUse(text, answer, held, module)?;
        }
    }
}

fn isDefaultTakenByPattern(text: *const Text, value: ExprId): bool {
    const res = text.parent(value);
    const decl = switch (res.parent) { .VarInit d => d, else => return false, };
    const pat = text.hir.varDeclAt(decl).pat;
    const props = switch (text.hir.patAt(pat).kind) { .Object p => p, else => return false, };
    for (pid of props) {
        const prop = text.hir.patPropAt(pid);
        if (prop.is_rest) return true;
        const is_other_name = switch (prop.key) { .Name name => name != KNOWN_DEFAULT, else => false, };
        if (!is_other_name) return true;
    }
    return false;
}

fn reachesModuleObjects(text: *const Text, commonjs_file_may_be_main: bool): bool {
    for (m of text.builtins.module_object_mentions) {
        if (m.owner == .EntryPoint && !commonjs_file_may_be_main) continue;
        if (m.object_use == .Tested) continue;
        if (m.owner == .EntryPoint) return true;
        if (m.object_use == .Parent
            || m.object_use == .Children
            || m.object_use == .Escaped
            || m.object_use == .HolderEscaped)
        {
            return true;
        }
    }
    return text.bind.runs_tests && text.builtins.reaches_module_cache;
}

fn isOwnModuleExpr(hir: HirView, bound: BoundView, object_in: ExprId): bool {
    const object = hir.skipTypeAssertions(object_in);
    const is_ident = switch (hir.exprAt(object).kind) { .Ident => true, else => false, };
    if (!is_ident) return false;
    return switch (bound.binding(object)) { .CommonJs cjs => cjs == .Module, else => false, };
}

fn argNamesExports(hir: HirView, arg_in: ExprId): bool {
    const arg = hir.skipTypeAssertions(arg_in);
    return switch (hir.exprAt(arg).kind) {
        .String txt => txt == KNOWN_EXPORTS,
        .Object members => {
            for (mid of members) {
                switch (hir.propAt(mid).key) {
                    .Name n => {
                        if (n == KNOWN_EXPORTS) return true;
                    },
                    else => {},
                }
            }
            return false;
        },
        else => false,
    };
}

fn changesExportsOfOtherModules(bind: *const BindInput, file: FileId): bool {
    const builtins_opt = bind.builtinsOf(file); if (builtins_opt == null) return false; const builtins = builtins_opt.?;
    let reaches_other = false;
    for (m of builtins.module_object_mentions) {
        if (m.object_use == .Parent
            || m.object_use == .Children
            || m.object_use == .Escaped
            || (m.owner != .OwnFile && m.object_use == .Object))
        {
            reaches_other = true;
            break;
        }
    }
    if (!reaches_other) return false;
    const hir = bind.hirOf(file);
    const bound = bind.boundOf(file);
    const decisions = bind.decisionsOf(file);
    let idx: u32 = 0;
    while (idx < hir.expr_count) : (idx += 1) {
        let changes = false;
        switch (hir.exprAt(idx).kind) {
            .Unary u => {
                if (u.op == .Delete) {
                    if (mk := hir.memberKey(hir.skipTypeAssertions(u.operand))) {
                        const is_exports_key = switch (mk.key) { .Name n => n == KNOWN_EXPORTS, else => false, };
                        if (is_exports_key && !isOwnModuleExpr(hir, bound, mk.object)) { changes = true; }
                    }
                }
            },
            .Call cid => {
                const call = hir.callAt(cid);
                const is_of_own = call.args.len > 0 && isOwnModuleExpr(hir, bound, call.args[0]);
                if (!is_of_own) {
                    for (arg of call.args) {
                        if (argNamesExports(hir, arg)) {
                            changes = true;
                            break;
                        }
                    }
                }
            },
            else => {},
        }
        if (changes && !decisions.isDeadExpr(idx)) return true;
    }
    return false;
}

fn findOpenMarkerOf(
    texts: *const CommonJsTexts,
    modules: ModuleSetView,
    module: ModuleRef,
): bool? {
    const kind = modules.interop(module).kind;
    if (kind == .CommonJs) {
        const num_opt = texts.index.find(module); if (num_opt == null) return null; const num = num_opt.?;
        if (texts.modules.items[num].marker.mayChange()) return true;
        return null;
    }
    if (kind == .SourceText) return false;
    return null;
}

fn findOpenMarker(
    texts: *const CommonJsTexts,
    modules: ModuleSetView,
    module: ModuleRef,
): bool? {
    if (v := findOpenMarkerOf(texts, modules, module)) return v;
    return findOpenMarkerOf(texts, modules, modules.moduleBehind(module));
}

fn findTakenObjects(
    allocator: std.mem.Allocator,
    text: *const Text,
    scan: FileScanView,
    commonjs_file_may_be_main: bool,
    texts: *const CommonJsTexts,
    modules: ModuleSetView,
    required_by_stars: []const FileExprKey,
): TakenObjects! {
    let taken = TakenObjects.init(allocator);
    taken.reaches_module_objects = reachesModuleObjects(text, commonjs_file_may_be_main);
    let holders = std.array_list.Managed(HolderEntry).init(allocator);
    defer holders.deinit();
    let distinct_candidates = std.array_list.Managed(ModuleRef).init(allocator);
    defer distinct_candidates.deinit();
    let built_candidates = false;
    const site_count = @min(text.analysis.import_sites.len, scan.sites.len);
    let si: usize = 0;
    while (si < site_count) : (si += 1) {
        const site = text.analysis.import_sites[si];
        const answer = scan.sites[si];
        let single_buf: [1]ModuleRef = undefined;
        single_buf[0] = .Other;
        let mods_slice: []const ModuleRef = EMPTY_MODULE_REFS[0..0];
        switch (answer) {
            .Module m => {
                single_buf[0] = m;
                mods_slice = single_buf[0..1];
            },
            .Candidates => {
                if (!built_candidates) {
                    let seen = std.AutoHashMap(ModuleRef, void).init(allocator);
                    defer seen.deinit();
                    for (cand of scan.candidates) {
                        const gop = seen.getOrPut(cand)?;
                        if (!gop.found_existing) { distinct_candidates.append(cand)?; }
                    }
                    built_candidates = true;
                }
                mods_slice = distinct_candidates.items;
            },
            .AllModules, .Unresolved, .Erased => continue,
        }
        for (module of mods_slice) {
            const is_commonjs_opt = findOpenMarker(texts, modules, module); if (is_commonjs_opt == null) continue; const is_commonjs = is_commonjs_opt.?;
            switch (site.kind) {
                .Require call => {
                    if (!text.decisions.isDeadExpr(call)) {
                        taken.lookAtAnswer(text, call, module, required_by_stars, *holders)?;
                    }
                },
                .ImportMetaRequire call => {
                    if (!text.decisions.isDeadExpr(call)) {
                        taken.lookAtAnswer(text, call, module, required_by_stars, *holders)?;
                    }
                },
                .RequireByTestRunner => {
                    taken.take(.Object, module)?;
                },
                .ImportEquals decl_id => {
                    const ie = text.hir.importEqualsAt(decl_id);
                    if ((ie.flags & DECL_FLAG_EXPORT) != 0) { taken.take(.Object, module)?; } else if (!text.decisions.isDeadStmt(ie.stmt)) {
                        const holder = text.bound.declaredSymbol(Decl{ ImportEquals: decl_id });
                        if (holder != NONE_ID && !text.bound.isVisibleToEval(holder)) {
                            holders.append(HolderEntry{ symbol: holder, held: .Object, module: module })?;
                        } else {
                            taken.take(.Object, module)?;
                        }
                    }
                },
                .ImportCall => {
                    if (is_commonjs) taken.take(.Namespace, module)?;
                },
                .ImportByTestRunner => {
                    if (is_commonjs) taken.take(.Namespace, module)?;
                },
                .Import imp_id => {
                    if (!is_commonjs) continue;
                    const imp = text.hir.importAt(imp_id);
                    if (imp.has_default) {
                        const h = text.bound.declaredSymbol(Decl{ ImportDefault: imp_id });
                        if (h != NONE_ID && !text.bound.isVisibleToEval(h)) {
                            holders.append(HolderEntry{ symbol: h, held: .Default, module: module })?;
                        } else {
                            taken.take(.Default, module)?;
                        }
                    }
                    if (imp.has_namespace) {
                        const h = text.bound.declaredSymbol(Decl{ ImportNamespace: imp_id });
                        if (h != NONE_ID && !text.bound.isVisibleToEval(h)) {
                            holders.append(HolderEntry{ symbol: h, held: .Namespace, module: module })?;
                        } else {
                            taken.take(.Namespace, module)?;
                        }
                    }
                    for (spec_id of imp.named) {
                        if (text.hir.importSpecAt(spec_id).imported == KNOWN_DEFAULT) {
                            const h = text.bound.declaredSymbol(Decl{ ImportSpec: spec_id });
                            if (h != NONE_ID && !text.bound.isVisibleToEval(h)) {
                                holders.append(HolderEntry{ symbol: h, held: .Default, module: module })?;
                            } else {
                                taken.take(.Default, module)?;
                            }
                        }
                    }
                },
                .ExportFrom exp_id => {
                    if (!is_commonjs) continue;
                    const ef = text.hir.exportFromAt(exp_id);
                    for (item of ef.items) {
                        if (item.local == KNOWN_DEFAULT) {
                            taken.take(.Default, module)?;
                            break;
                        }
                    }
                },
                .ExportStar stmt_id => {
                    if (!is_commonjs) continue;
                    switch (text.hir.stmtAt(stmt_id).kind) {
                        .ExportStar has_alias => {
                            if (has_alias) taken.take(.Namespace, module)?;
                        },
                        else => {},
                    }
                },
                .Other => {},
            }
        }
    }
    for (pair of text.places.inner_commonjs_calls) {
        if (findOpenMarker(texts, modules, pair.module) != null) {
            taken.lookAtAnswer(text, pair.call, pair.module, required_by_stars, *holders)?;
        }
    }
    if (holders.items.len == 0) { return taken; }
    std.mem.sort(HolderEntry, holders.items, empty_ctx, lessThanHolderEntry);
    let stars = text.bind.find_inline_stars_fn(text.bind.ctx, text.file, allocator);
    defer stars.deinit();
    let ref_id: u32 = 0;
    while (ref_id < text.hir.expr_count) : (ref_id += 1) {
        if (!text.bound.isEvaluatedIdent(ref_id)) continue;
        let held_by_star = false;
        const r_node = text.hir.exprAt(ref_id);
        for (st of stars.items) {
            if (st.start <= r_node.pos && r_node.end <= st.end) {
                held_by_star = true;
                break;
            }
        }
        if (held_by_star || isReadBySpreadAlone(text, ref_id)) continue;
        const sym_id = switch (text.bound.binding(ref_id)) { .Symbol s => s, else => NONE_ID, };
        if (sym_id == NONE_ID) continue;
        let lo: usize = 0;
        let hi: usize = holders.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (holders.items[mid].symbol < sym_id) { lo = mid + 1; } else {
                hi = mid;
            }
        }
        let j = lo;
        while (j < holders.items.len && holders.items[j].symbol == sym_id) : (j += 1) {
            if (!text.decisions.isDeadExpr(ref_id) && !text.bound.isInTypeQuery(ref_id)) {
                taken.lookAtUse(text, ref_id, holders.items[j].held, holders.items[j].module)?;
            }
        }
    }
    let esp: u32 = 0;
    while (esp < text.hir.export_spec_count) : (esp += 1) {
        const b = text.bound.exportedBinding(esp);
        const sym_id = switch (b) { .Symbol s => s, else => NONE_ID, };
        if (sym_id == NONE_ID) continue;
        let lo: usize = 0;
        let hi: usize = holders.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (holders.items[mid].symbol < sym_id) { lo = mid + 1; } else {
                hi = mid;
            }
        }
        let j = lo;
        while (j < holders.items.len && holders.items[j].symbol == sym_id) : (j += 1) {
            taken.take(holders.items[j].held, holders.items[j].module)?;
        }
    }
    for (b of text.analysis.bindings_read_without_expr) {
        const sym_id = switch (b) { .Symbol s => s, else => NONE_ID, };
        if (sym_id == NONE_ID) continue;
        let lo: usize = 0;
        let hi: usize = holders.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (holders.items[mid].symbol < sym_id) { lo = mid + 1; } else {
                hi = mid;
            }
        }
        let j = lo;
        while (j < holders.items.len && holders.items[j].symbol == sym_id) : (j += 1) {
            taken.take(holders.items[j].held, holders.items[j].module)?;
        }
    }
    return taken;
}
/// How a mention gets to the exports.
pub enum ExportsSpelling: u8 {
    /// `exports`, or `this` at the top level.
    FirstExports = 0,
    /// `module.exports`
    ModuleExports = 1,
}

pub struct Mention  { node: ExprId, spelling: ExportsSpelling, }

pub struct ExportedLiteralResult  { literal: ExprId, declared_at: StmtId, }

pub fn findLiteralExportedUnderName(
    hir: HirView,
    bound: BoundView,
    value_in: ExprId,
): ExportedLiteralResult? {
    const value = hir.skipTypeAssertions(value_in);
    const is_ident = switch (hir.exprAt(value).kind) { .Ident => true, else => false, };
    if (!is_ident) return null;
    const symbol = switch (bound.binding(value)) { .Symbol s => s, else => return null, };
    if (!bound.isStableBinding(symbol) || bound.isVisibleToEval(symbol)) { return null; }
    const init_decl_opt = bound.initializingDeclaration(symbol); if (init_decl_opt == null) return null; const init_decl = init_decl_opt.?;
    const pat_id = switch (init_decl) { .Var p => p, else => return null, };
    const decl = switch (bound.patParent(pat_id)) { .Var d => d, else => return null, };
    const vd = hir.varDeclAt(decl);
    if (vd.init_expr == NONE_ID) return null;
    const literal = hir.skipTypeAssertions(vd.init_expr);
    const is_obj = switch (hir.exprAt(literal).kind) { .Object => true, else => false, };
    if (!is_obj) return null;
    const declared_at = bound.varStmt(decl);
    const var_len = switch (hir.stmtAt(declared_at).kind) { .Var n => n, else => return null, };
    if (var_len != 1) return null;
    const stmts: []const StmtId = switch (bound.parentOfStmt(declared_at)) {
        .File => hir.body,
        .FnBody func => switch (hir.fnAt(func).body) {
            .Block b => b,
            .Expr, .None => return null,
        },
        else => return null,
    };
    let found_idx: usize? = null;
    let si: usize = 0;
    while (si < stmts.len) : (si += 1) {
        if (stmts[si] == declared_at) {
            found_idx = si;
            break;
        }
    }
    const idx_opt = found_idx; if (idx_opt == null) return null; const idx = idx_opt.?;
    if (idx + 1 >= stmts.len) return null;
    const store = switch (hir.stmtAt(stmts[idx + 1]).kind) { .Expr e => e, else => return null, };
    const stored = switch (hir.exprAt(hir.skipTypeAssertions(store)).kind) {
        .Assign info => if (!info.has_op) info.value else return null,
        else => return null,
    };
    if (hir.skipTypeAssertions(stored) != value) return null;
    let mention_count: usize = 0;
    let ei: u32 = 0;
    while (ei < hir.expr_count) : (ei += 1) {
        const is_id = switch (hir.exprAt(ei).kind) { .Ident => true, else => false, };
        if (is_id) {
            switch (bound.binding(ei)) {
                .Symbol named => {
                    if (named == symbol) mention_count += 1;
                },
                else => {},
            }
        }
    }
    if (mention_count == 1) {
        return ExportedLiteralResult{ literal: literal, declared_at: declared_at };
    }
    return null;
}
/// The literals and the required modules out of which `{ .. }` or `Object.assign({ .. }, require("./a"), ..)` makes a new object.
pub fn findPartsOfObject(
    allocator: std.mem.Allocator,
    hir: HirView,
    builtins: BuiltinsView,
    value_in: ExprId,
): std.array_list.Managed(ExprId)! {
    const value = hir.skipTypeAssertions(value_in);
    let out = std.array_list.Managed(ExprId).init(allocator);
    switch (hir.exprAt(value).kind) {
        .Object => {
            out.append(value)?;
            return out;
        },
        .Call => {
            let parts = findArgumentsOfAssign(allocator, hir, builtins, value)?;
            if (parts.items.len > 0) {
                const is_obj = switch (hir.exprAt(parts.items[0]).kind) { .Object => true, else => false, };
                if (is_obj) {
                    out.deinit();
                    return parts;
                }
            }
            parts.deinit();
            return out;
        },
        else => return out,
    }
}
/// What `Object.assign(target, require("./a"), { .. })` is given, all of it literals, names and calls.
pub fn findArgumentsOfAssign(
    allocator: std.mem.Allocator,
    hir: HirView,
    builtins: BuiltinsView,
    call_expr: ExprId,
): std.array_list.Managed(ExprId)! {
    let out = std.array_list.Managed(ExprId).init(allocator);
    const cid = switch (hir.exprAt(hir.skipTypeAssertions(call_expr)).kind) { .Call c => c, else => return out, };
    const call = hir.callAt(cid);
    const callee = hir.skipTypeAssertions(call.callee);
    const b_opt = builtins.builtinOfExpression(callee); if (b_opt == null) return out; const b = b_opt.?;
    if (call.chain != .No || b != .ObjectAssign) return out;
    for (arg of call.args) { out.append(hir.skipTypeAssertions(arg))?; }
    let i: usize = 1;
    while (i < out.items.len) : (i += 1) {
        const ok = switch (hir.exprAt(out.items[i]).kind) { .Object, .Call, .Ident => true, else => false, };
        if (!ok) {
            out.clearRetainingCapacity();
            return out;
        }
    }
    return out;
}
/// What is stored in place of the exports.
pub union(enum) NewValue  { Unknown: void, OfOperand: ExprId, OfStatement: ExprId, }

pub struct StoredLiteral {
    node: ExprId,
    /// Of the name under which it is stored.
    declared_at: StmtId?,
}

pub struct Replacement  { node: ExprId, position: SitePosition, literal: StoredLiteral?, value: ExprId?, stores_ordinary_object: bool, }

fn bindsGetters(helpers: KnownHelpersView, file: FileId, star: KnownFunctionInfo): bool {
    for (r of star.references) {
        switch (r) {
            .Helper sym => {
                if (!helpers.bindingAllGetters(file, sym)) return false;
            },
            .Global => {},
            .Loaded, .Holder => return false,
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Scan: Per-Module CommonJS Export Scanner
// ---------------------------------------------------------------------------

pub struct RequiredModuleResult  { module: ModuleRef, site: ExprId, }

pub struct RequiredPastHelperResult  { module: ModuleRef, site: ExprId, is_past_helper: bool, }

pub struct AliasTargetResult  { target: AliasTarget, handed_to_helper: ExprId?, }

pub struct PendingAliasEntry  { name: Atom, target: AliasTarget, returned: ExprId, is_enumerable: bool, }

pub struct Scan {
    allocator: std.mem.Allocator,
    text: *const Text,
    sites: []const ScannedSite,
    summary: *const ExportsSummary,
    wrapped: WrappedModulesView,
    body: BodyOfModule,
    found: ModuleText,
    accesses: std.array_list.Managed(Access),
    mentions: std.array_list.Managed(Mention),
    replacements: std.array_list.Managed(Replacement),
    marking_calls: std.array_list.Managed(ExprId),
    inline_stars: std.array_list.Managed(InlineStar),
    quiet_head: u32?,
    names_by_statement_built: bool,
    names_by_statement: std.array_list.Managed(u32),
    ~init() {
        _.found.~init();
        _.accesses.deinit();
        _.mentions.deinit();
        _.replacements.deinit();
        _.marking_calls.deinit();
        _.inline_stars.deinit();
        _.names_by_statement.deinit();
    }
    fn certainHelper(callee: ExprId): HelperShape? {
        if (own_h := _.text.bind.known_helpers.certainCallee(_.text.file, callee)) { return own_h.shape; }
        if (known := _.wrapped.helperOfMember(_.text.file, callee)) { return known.shape; }
        return null;
    }
    fn positionOf(expression: ExprId): SitePosition  { return _.text.positionIn(_.body, expression); }
    fn isStatementInOrder(expression: ExprId): bool {
        return _.text.statementOf(expression) != null && _.positionOf(expression) == .InOrder;
    }
    fn moduleOfCall(call: ExprId): ModuleRef? {
        const id = switch (_.text.hir.exprAt(call).kind) { .Call c => c, else => return null, };
        if (_.body.callback != null) {
            if (inner := _.text.places.findInnerCommonjsOfCall(call)) { return inner; }
        }
        const cn = _.text.hir.callAt(id);
        const callee = _.text.hir.skipTypeAssertions(cn.callee);
        if (cn.chain != .No
            || !_.text.places.isFree(callee, .Require)
            || _.text.places.may_replace_require)
        {
            return null;
        }
        const site_opt = _.text.analysis.importSiteOfCall(call); if (site_opt == null) return null; const site = site_opt.?;
        if (site >= _.text.analysis.import_sites.len || site >= _.sites.len) return null;
        const is_req = switch (_.text.analysis.import_sites[site].kind) { .Require => true, else => false, };
        if (!is_req) return null;
        return switch (_.sites[site]) { .Module m => m, else => null, };
    }
    fn findRequiredModule(name: ExprId): RequiredModuleResult? {
        const symbol = switch (_.text.bound.binding(name)) { .Symbol s => s, else => return null, };
        if (!_.text.bound.isStableBinding(symbol)) return null;
        const site = switch (_.text.bound.bindingInitializer(symbol)) {
            .Expression val => _.text.hir.skipTypeAssertions(val),
            else => return null,
        };
        const module_opt = _.moduleOfCall(site); if (module_opt == null) return null; const module = module_opt.?;
        return RequiredModuleResult{ module: module, site: site };
    }
    fn operandOfImportDefault(value: ExprId): ExprId? {
        const cid = switch (_.text.hir.exprAt(value).kind) { .Call c => c, else => return null, };
        const call = _.text.hir.callAt(cid);
        if (call.chain != .No || call.args.len != 1) return null;
        const known_opt = _.text.bind.known_helpers.certainCallee(_.text.file, call.callee); if (known_opt == null) return null; const known = known_opt.?;
        if (known.helper_kind == .ImportDefault) { return _.text.hir.skipTypeAssertions(call.args[0]); }
        return null;
    }
    fn findRequiredModulePastHelper(name: ExprId): RequiredPastHelperResult? {
        if (direct := _.findRequiredModule(name)) {
            return RequiredPastHelperResult{ module: direct.module, site: direct.site, is_past_helper: false, }; }
        const symbol = switch (_.text.bound.binding(name)) { .Symbol s => s, else => return null, };
        if (!_.text.bound.isStableBinding(symbol)) return null;
        const answer = switch (_.text.bound.bindingInitializer(symbol)) {
            .Expression val => _.text.hir.skipTypeAssertions(val),
            else => return null,
        };
        const site_opt = _.operandOfImportDefault(answer); if (site_opt == null) return null; const site = site_opt.?;
        const module_opt = _.moduleOfCall(site); if (module_opt == null) return null; const module = module_opt.?;
        return RequiredPastHelperResult{ module: module, site: site, is_past_helper: true, }; }
    fn create(name: Atom, node: ExprId, value_node: ExprId, value: StoredValue): Creation {
        const en = _.text.hir.exprAt(node);
        return Creation{
            name: name,
            node: node,
            value: value,
            value_node: value_node,
            position: _.positionOf(node),
            is_enumerable: true,
            writability: .Writable,
            start: en.pos,
            end: en.end,
            order: 0,
        };
    }
    fn addAccess(*_, access: Access)! {
        _.accesses.append(access)?;
        switch (access.kind) {
            .Store value => {
                let cnode = access.node;
                let vnode = NONE_ID;
                if (assign := _.text.findAssignment(access.node)) {
                    cnode = assign.assign_expr;
                    vnode = assign.value_expr;
                }
                const c = _.create(access.name, cnode, vnode, value);
                _.found.creations.append(c)?;
            },
            .Update => {
                const c = _.create(access.name, access.node, NONE_ID, .IgnoresThis);
                _.found.creations.append(c)?;
            },
            .Choice value => {
                let c = _.create(access.name, access.node, NONE_ID, value);
                c.position = c.position.maxWith(.Sometimes);
                _.found.creations.append(c)?;
            },
            .Read, .Call => {},
        }
    }
    fn findReturnedExpression(getter: ExprId): ExprId? {
        const func = switch (_.text.hir.exprAt(_.text.hir.skipTypeAssertions(getter)).kind) { .Fn f => f, else => return null, };
        const fn_node = _.text.hir.fnAt(func);
        if (fn_node.params_len != 0 || (fn_node.flags & (FN_FLAG_ASYNC | FN_FLAG_GENERATOR)) != 0) { return null; }
        return switch (fn_node.body) {
            .Expr ret => ret,
            .Block stmts => {
                if (stmts.len != 1) return null;
                return switch (_.text.hir.stmtAt(stmts[0]).kind) { .Return ret => if (ret != NONE_ID) ret else null, else => null, };
            },
            .None => null,
        };
    }
    fn findBindingAlias(returned: ExprId): AliasTarget? {
        const id = switch (_.text.bound.binding(returned)) { .Symbol s => s, else => return null, };
        const unit: CodeUnit = if (_.body.callback != null) .Function else .File;
        const is_declared_at_top = _.text.bound.symbolScope(id) == _.text.bound.topScope(unit, _.body.callback);
        const bk = _.text.bound.bindingKind(id);
        const has_variable = bk == .Var || bk == .Let || bk == .Const || bk == .Class || bk == .Function;
        if (is_declared_at_top && has_variable && _.text.bound.hasRuntimeValue(id)) {
            return AliasTarget{
                Binding: AliasBindingInfo{
                    symbol: Sym{ file: _.text.file, id: id },
                    is_seen_unfilled: false,
                },
            };
        }
        return null;
    }
    fn findAliasTargetAroundLoad(returned: ExprId, definition: ExprId, is_read_behind_body: bool,): AliasTargetResult? {
        if (behind := _.findAliasTarget(returned, definition, is_read_behind_body)) { return behind; }
        const found_opt = _.findAliasTarget(returned, definition, true); if (found_opt == null) return null; let found = found_opt.?;
        switch (found.target) {
            .Member info => {
                let updated = info;
                updated.is_defined_in_front_of_load = true;
                found.target = AliasTarget{ Member: updated };
            },
            .Binding => {},
        }
        return found;
    }
    fn findAliasTarget(returned_in: ExprId, definition: ExprId, is_read_behind_body: bool,): AliasTargetResult? {
        const returned = _.text.hir.skipTypeAssertions(returned_in);
        const is_ident = switch (_.text.hir.exprAt(returned).kind) { .Ident => true, else => false, };
        if (is_ident) {
            const target_opt = _.findBindingAlias(returned); if (target_opt == null) return null; const target = target_opt.?;
            return AliasTargetResult{ target: target, handed_to_helper: null };
        }
        const mk_opt = _.text.hir.memberKey(returned); if (mk_opt == null) return null; const mk = mk_opt.?;
        const chain: Chain = switch (_.text.hir.exprAt(returned).kind) {
            .Dot d => d.chain,
            .Index ix => ix.chain,
            else => return null,
        };
        const name_opt = _.text.plainNameOfKey(mk.key); if (name_opt == null) return null; const name = name_opt.?;
        let object = _.text.hir.skipTypeAssertions(mk.object);
        const operand = _.operandOfImportDefault(object);
        if (op := operand) { object = op; }
        const obj_is_ident = switch (_.text.hir.exprAt(object).kind) { .Ident => true, else => false, };
        if (chain != .No || !obj_is_ident) return null;
        const req_opt = _.findRequiredModulePastHelper(object); if (req_opt == null) return null; const req = req_opt.?;
        if (operand != null && req.is_past_helper) return null;
        let lies_in_own_body = true;
        if (cb := _.body.callback) {
            lies_in_own_body = switch (_.text.bound.fnOwner(cb)) {
                .Expr written => {
                    const wn = _.text.hir.exprAt(written);
                    const sn = _.text.hir.exprAt(req.site);
                    return wn.pos <= sn.pos && sn.end <= wn.end;
                },
                else => false,
            };
        }
        const site_end = _.text.hir.exprAt(req.site).end;
        const def_pos = _.text.hir.exprAt(definition).pos;
        const is_loaded_before = _.positionOf(req.site) == .InOrder
            && ((is_read_behind_body && lies_in_own_body) || site_end <= def_pos);
        if (!is_loaded_before) return null;
        const target = AliasTarget{
            Member: AliasMemberInfo{
                module: req.module,
                name: name,
                needs_marker: operand != null || req.is_past_helper,
                is_defined_in_front_of_load: false,
            },
        };
        const handed: ExprId? = if (operand != null) object else null;
        return AliasTargetResult{ target: target, handed_to_helper: handed };
    }
    fn addAlias(*_, name: Atom, target: AliasTarget, getter: DefinedGetter)! {
        const val: StoredValue = switch (target) { .Binding => _.text.classifyValue(getter.returned, 0), .Member => .Unknown, };
        _.found.aliases.append(Alias{
            name: name,
            target: target,
            node: getter.definition,
            value: val,
            is_enumerable: getter.is_enumerable,
            is_fixed: getter.is_fixed,
            returned: getter.returned,
            start: _.text.hir.exprAt(getter.definition).pos,
            returned_start: _.text.hir.exprAt(getter.returned).pos,
        })?;
    }
    fn addDefinition(*_, object: ExprId, call_node: ExprId): bool! {
        const cid = switch (_.text.hir.exprAt(call_node).kind) { .Call c => c, else => return false, };
        const call = _.text.hir.callAt(cid);
        if (!_.text.definesProperty(call.callee)
            || call.args.len != 3
            || call.args[0] != object
            || !_.isStatementInOrder(call_node))
        {
            return false;
        }
        const name_opt = _.text.plainConstantName(call.args[1]); if (name_opt == null) return false; const name = name_opt.?;
        const descriptor = call.args[2];
        const written_opt = _.text.bind.readWrittenDescriptor(_.text.file, descriptor); if (written_opt == null) return false; const written = written_opt.?;
        const is_enumerable = written.is_enumerable == true;
        switch (written.part) {
            .Data d => {
                const value_opt = d.value; if (value_opt == null) return false; const value = value_opt.?;
                const is_method = switch (_.text.hir.exprAt(value).kind) {
                    .Fn f => _.text.hir.fnAt(f).kind == .Method,
                    else => false,
                };
                if (is_method) return false;
                let creation = _.create(name, call_node, value, _.text.classifyValue(value, 0));
                creation.is_enumerable = is_enumerable;
                if (d.is_writable == true) { creation.writability = .Writable; } else if (written.is_configurable == true) {
                    creation.writability = .ReadOnly;
                } else {
                    creation.writability = .Fixed;
                }
                _.found.creations.append(creation)?;
                _.found.defined_values.append(ExprAtomPair{ expr: call_node, name: name })?;
                return true;
            },
            .Accessor acc => {
                if (acc.setter != null) return false;
                const getter_expr_opt = acc.getter; if (getter_expr_opt == null) return false; const getter_expr = getter_expr_opt.?;
                const returned_opt = _.findReturnedExpression(getter_expr); if (returned_opt == null) return false; const returned = returned_opt.?;
                const res_opt = _.findAliasTargetAroundLoad(returned, call_node, false); if (res_opt == null) return false; const res = res_opt.?;
                const dg = DefinedGetter{
                    definition: call_node,
                    returned: returned,
                    is_enumerable: is_enumerable,
                    is_fixed: written.is_configurable != true,
                };
                _.addAlias(name, res.target, dg)?;
                if (h := res.handed_to_helper) { _.found.holders_in_erased_getters.append(h)?; }
                if (st := _.text.statementOf(call_node)) { _.found.erased.append(st)?; }
                return true;
            },
        }
    }
    fn ensureNamesByStatement(*_)! {
        if (_.names_by_statement_built) return;
        const names = _.summary.names.items;
        let i: u32 = 0;
        while (i < names.len) : (i += 1) { _.names_by_statement.append(i)?; }
        // Insertion sort / shell sort by statement id using summary.names
        let items = _.names_by_statement.items;
        let gap: usize = items.len / 2;
        while (gap > 0) : (gap /= 2) {
            let k: usize = gap;
            while (k < items.len) : (k += 1) {
                const temp = items[k];
                const temp_stmt = names[temp].statement();
                let j = k;
                while (j >= gap && names[items[j - gap]].statement() > temp_stmt) {
                    items[j] = items[j - gap];
                    j -= gap;
                }
                items[j] = temp;
            }
        }
        _.names_by_statement_built = true;
    }
    fn addNamesOfHelper(*_, written_at: StmtId, definition: ExprId, is_read_behind_body: bool,): bool! {
        _.ensureNamesByStatement()?;
        const names = _.summary.names.items;
        const by_stmt = _.names_by_statement.items;
        let lo: usize = 0;
        let hi: usize = by_stmt.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (names[by_stmt[mid]].statement() < written_at) { lo = mid + 1; } else {
                hi = mid;
            }
        }
        let aliases = std.array_list.Managed(PendingAliasEntry).init(_.allocator);
        defer aliases.deinit();
        let marks_module = false;
        let idx = lo;
        while (idx < by_stmt.len && names[by_stmt[idx]].statement() == written_at) : (idx += 1) {
            const stored = names[by_stmt[idx]];
            switch (stored) {
                .Getter g => {
                    const returned_opt = _.findReturnedExpression(g.getter); if (returned_opt == null) return false; const returned = returned_opt.?;
                    const res_opt = _.findAliasTargetAroundLoad(returned, definition, is_read_behind_body); if (res_opt == null) return false; const res = res_opt.?;
                    if (res.handed_to_helper != null) return false;
                    aliases.append(PendingAliasEntry{
                        name: g.name,
                        target: res.target,
                        returned: returned,
                        is_enumerable: g.is_enumerable,
                    })?;
                },
                .Value v => {
                    if (v.name == KNOWN_ES_MODULE && v.value == null) { marks_module = true; } else {
                        return false;
                    }
                },
                .AllOf => return false,
            }
        }
        if (aliases.items.len == 0 && !marks_module) return false;
        for (al of aliases.items) { if (!_.text.isPlainName(al.name)) return false; }
        const is_fixed = _.definesFixedGetters(definition);
        for (al of aliases.items) {
            const dg = DefinedGetter{
                definition: definition,
                returned: al.returned,
                is_enumerable: al.is_enumerable,
                is_fixed: is_fixed,
            };
            _.addAlias(al.name, al.target, dg)?;
        }
        if (marks_module) {
            let creation = _.create(KNOWN_ES_MODULE, definition, NONE_ID, .IgnoresThis);
            creation.is_enumerable = false;
            const is_def_prop = switch (_.text.hir.exprAt(definition).kind) {
                .Call cid => _.text.definesProperty(_.text.hir.callAt(cid).callee),
                else => false,
            };
            creation.writability = if (is_def_prop) .ReadOnly else .Fixed;
            _.found.creations.append(creation)?;
            _.marking_calls.append(definition)?;
        }
        _.found.erased.append(written_at)?;
        return true;
    }
    fn definesFixedGetters(definition: ExprId): bool {
        const cid = switch (_.text.hir.exprAt(definition).kind) { .Call c => c, else => return false, };
        const shape_opt = _.certainHelper(_.text.hir.callAt(cid).callee); if (shape_opt == null) return false; const shape = shape_opt.?;
        return shape == .ExportDefinesGetters
            || shape == .ExportGettersOfLiteral
            || shape == .ExportGettersIfMissing
            || shape == .ExportMarksModuleAndDefinesGetters;
    }
    fn findHolderOfReturned(returned: ExprId): SymbolId? {
        const mk_opt = _.text.hir.memberKey(_.text.hir.skipTypeAssertions(returned)); if (mk_opt == null) return null; const mk = mk_opt.?;
        const holder = switch (_.text.bound.binding(_.text.hir.skipTypeAssertions(mk.object))) {
            .Symbol s => s,
            else => return null,
        };
        const cb_opt = _.body.callback; if (cb_opt == null) return null; const cb = cb_opt.?;
        const is_own = _.text.bound.symbolScope(holder) == _.text.bound.topScope(.Function, cb);
        const bk = _.text.bound.bindingKind(holder);
        const is_tested = bk == .Var || bk == .Let || bk == .Const;
        if (is_own && is_tested && !_.text.bound.isVisibleToEval(holder)) { return holder; }
        return null;
    }
    /// The getters of a bundled body that stay what the body defines first: nothing replaces its exports.
    fn findFixedGetters(*_): std.array_list.Managed(FixedGetter)! {
        let out = std.array_list.Managed(FixedGetter).init(_.allocator);
        if (_.body.callback == null
            || _.replacements.items.len > 0
            || _.found.uses_module_object
            || _.summary.module_object_escapes
            || _.summary.replaced_by != null)
        {
            return out;
        }
        let any_fixed = false;
        for (al of _.found.aliases.items) {
            if (al.is_fixed) {
                any_fixed = true;
                break;
            }
        }
        if (!any_fixed) return out;
        for (al of _.found.aliases.items) {
            if (!al.is_fixed) continue;
            const needs_marker = switch (al.target) { .Member m => m.needs_marker, .Binding => false, };
            if (needs_marker) continue;
            if (rangeOfAliases(_.found.aliases.items, al.name).len != 1) continue;
            if (_.found.creationsOf(al.name).len != 0) continue;
            if (!_.runsNothingElseInFrontOf(al.start)?) continue;
            let target_opt: FixedTarget? = null;
            switch (al.target) {
                .Binding b => {
                    target_opt = FixedTarget{ Binding: b.symbol };
                },
                .Member m => {
                    if (holder := _.findHolderOfReturned(al.returned)) {
                        target_opt = FixedTarget{
                            Member: FixedMemberTarget{
                                module: m.module,
                                name: m.name,
                                holder: holder,
                            },
                        };
                    }
                },
            }
            if (target := target_opt) {
                out.append(FixedGetter{
                    name: al.name,
                    target: target,
                    returned: al.returned,
                })?;
            }
        }
        return out;
    }
    fn addStar(*_, exports: ExprId, call_node: ExprId): bool! {
        const cid = switch (_.text.hir.exprAt(call_node).kind) { .Call c => c, else => return false, };
        const call = _.text.hir.callAt(cid);
        if (call.chain != .No || !_.isStatementInOrder(call_node)) return false;
        const own = _.certainHelper(call.callee);
        let helper: ModuleAtomPair? = null;
        if (own == null) {
            const lib_opt = _.findLibraryOfStar(call_node, call.callee);
            if (lib_opt == null) return false;
            helper = lib_opt;
        }
        let shape: HelperShape = .ExportStarBindsNamesTheTargetLacks;
        if (o := own) { shape = o; }
        let source_opt: ExprId? = null;
        if (shape == .ExportStarBindsNamesTheTargetLacks && call.args.len == 2) {
            if (call.args[1] == exports && (helper != null || _.starBindsGetters(call.callee))) {
                source_opt = call.args[0];
            }
        } else if (shape == .ExportStarOfKeysIfMissing && call.args.len == 2) {
            if (call.args[1] == exports) { source_opt = call.args[0]; }
        } else if (shape == .ReExportCopiesAllButDefault && call.args.len == 3) {
            if (call.args[2] == exports && _.isCopiedToExports(call.args[0])) { source_opt = call.args[1]; }
        }
        if (source_opt == null) return false; const source = source_opt.?;
        const required = _.text.hir.skipTypeAssertions(source);
        const module_opt = _.moduleOfCall(required); if (module_opt == null) return false; const module = module_opt.?;
        const statement_opt = _.text.statementOf(call_node); if (statement_opt == null) return false; const statement = statement_opt.?;
        if (helper != null) { _.found.first_exports_are_unread = false; }
        const is_ident_exports = switch (_.text.hir.exprAt(exports).kind) { .Ident => true, else => false, };
        const form: StarForm = if (shape == .ReExportCopiesAllButDefault)
            StarForm{ CopiesHiddenNames: required }
        else
            StarForm{
                Binds: StarBindsInfo{
                    required: required,
                    is_onto_first_exports: is_ident_exports,
                    helper: helper,
                },
            };
        _.found.stars.append(Star{
            module: module,
            call: call_node,
            statement: statement,
            start: _.text.hir.exprAt(call_node).pos,
            form: form,
        })?;
        return true;
    }
    fn findLibraryOfStar(call: ExprId, callee: ExprId): ModuleAtomPair? {
        const mk_opt = _.text.hir.memberKey(_.text.hir.skipTypeAssertions(callee)); if (mk_opt == null) return null; const mk = mk_opt.?;
        const name = switch (mk.key) { .Name n => n, else => return null, };
        const object = _.text.hir.skipTypeAssertions(mk.object);
        const is_ident = switch (_.text.hir.exprAt(object).kind) { .Ident => true, else => false, };
        if (!is_ident) return null;
        const req_opt = _.findRequiredModule(object); if (req_opt == null) return null; const req = req_opt.?;
        const file = switch (req.module) { .File f => f, else => return null, };
        const has_star = _.text.bind.known_helpers.fileHasStar(file);
        if (has_star
            && _.positionOf(req.site) == .InOrder
            && _.text.hir.exprAt(req.site).end <= _.text.hir.exprAt(call).pos)
        {
            return ModuleAtomPair{ module: req.module, name: name };
        }
        return null;
    }
    // `module.exports = __toCommonJS(index_exports)`: the summary has found every mention of the object.
    fn isCopiedToExports(object: ExprId): bool {
        if (_.replacements.items.len != 1) return false;
        const repl = _.replacements.items[0];
        const val = switch (_.text.hir.exprAt(repl.node).kind) {
            .Assign info => if (!info.has_op) info.value else return false,
            else => return false,
        };
        const cid = switch (_.text.hir.exprAt(_.text.hir.skipTypeAssertions(val)).kind) { .Call c => c, else => return false, };
        const copy = _.text.hir.callAt(cid);
        const shape = _.certainHelper(copy.callee);
        if (shape != .ToCommonJsCopiesOntoNewMarkedObject || copy.chain != .No || copy.args.len != 1) { return false; }
        const obj_binding = _.text.bound.binding(_.text.hir.skipTypeAssertions(object));
        const is_sym = switch (obj_binding) { .Symbol => true, else => false, };
        if (!is_sym) return false;
        const arg_binding = _.text.bound.binding(_.text.hir.skipTypeAssertions(copy.args[0]));
        return arg_binding.eql(obj_binding);
    }
    fn addInlineStar(*_, star: InlineStar): bool! {
        for (known of _.found.stars.items) { if (known.call == star.call) return true; }
        const req_opt = _.findRequiredModule(star.holder_name); if (req_opt == null) return false; const req = req_opt.?;
        if (_.body.callback != null
            || !_.isStatementInOrder(star.call)
            || _.positionOf(req.site) != .InOrder
            || _.text.hir.exprAt(req.site).end > star.start)
        {
            return false;
        }
        if (list_sym := star.list) {
            let names_opt = _.text.bind.read_list_of_names_fn(
                _.text.bind.ctx,
                _.text.file,
                _.inline_stars.items,
                list_sym,
                _.allocator,
            );
            if (*names := names_opt) {
                defer names.deinit();
                _.found.names_left_by_stars.appendSlice(names.items)?;
            } else {
                return false;
            }
        }
        let ei: u32 = 0;
        while (ei < _.text.hir.expr_count) : (ei += 1) {
            const en = _.text.hir.exprAt(ei);
            const is_ident = switch (en.kind) { .Ident => true, else => false, };
            if (!is_ident) continue;
            if (star.start <= en.pos && en.end <= star.end) {
                switch (_.text.bound.binding(ei)) {
                    .Symbol s => {
                        if (s == star.holder) { _.found.holders_in_erased_getters.append(ei)?; }
                    },
                    else => {},
                }
            }
        }
        _.found.erased.append(star.statement)?;
        _.found.stars.append(Star{
            module: req.module,
            call: star.call,
            statement: star.statement,
            start: star.start,
            form: StarForm{
                InLine: StarInLineInfo{
                    redefines_names: star.redefines_names,
                    leaves_listed_names: star.list != null,
                },
            },
        })?;
        return true;
    }
    fn starBindsGetters(callee: ExprId): bool {
        const known_opt = _.text.bind.known_helpers.certainCallee(_.text.file, callee); if (known_opt == null) return false; const known = known_opt.?;
        return bindsGetters(_.text.bind.known_helpers, _.text.file, known);
    }
    fn addDefinitionsOfHelper(*_, call_node: ExprId): bool! {
        const written_at_opt = _.text.statementOf(call_node); if (written_at_opt == null) return false; const written_at = written_at_opt.?;
        const is_call = switch (_.text.hir.exprAt(call_node).kind) { .Call => true, else => false, };
        if (!is_call || _.positionOf(call_node) != .InOrder) return false;
        return _.addNamesOfHelper(written_at, call_node, false)?;
    }
    fn findStatementAroundLiteral(getter: ExprId): StmtId? {
        const prop = switch (_.text.bound.parentOfExpr(getter)) { .Prop p => p, else => return null, };
        const owner = _.text.bound.propOwner(prop);
        const res = _.text.parent(owner);
        return switch (res.parent) { .Expr call => if (call != NONE_ID) _.text.statementOf(call) else null, else => null, };
    }
    fn addCopy(*_, replacement: Replacement): bool! {
        const written_at_opt = _.text.statementOf(replacement.node); if (written_at_opt == null) return false; const written_at = written_at_opt.?;
        const is_read_behind_body = !_.found.is_half && _.accesses.items.len == 0;
        const added = _.addNamesOfHelper(written_at, replacement.node, is_read_behind_body)?;
        if (!added) return false;
        let filled = std.array_list.Managed(StmtId).init(_.allocator);
        defer filled.deinit();
        for (stored of _.summary.names.items) {
            switch (stored) {
                .Getter g => {
                    if (g.statement == written_at) {
                        if (st := _.findStatementAroundLiteral(g.getter)) { filled.append(st)?; }
                    }
                },
                .Value, .AllOf => {},
            }
        }
        _.found.erased.appendSlice(filled.items)?;
        return true;
    }
    fn isAskedAsSomeObject(mention: ExprId, user: ExprId): bool {
        return switch (_.text.hir.exprAt(user).kind) {
            .Binary b => switch (b.op) {
                .And => b.left == mention,
                .EqEq, .NotEq, .EqEqEq, .NotEqEq => {
                    const other = if (b.left == mention) b.right else b.left;
                    const c_opt = _.text.constant(other); if (c_opt == null) return false; const c = c_opt.?;
                    return switch (c) { .Undefined, .Null => true, else => false, };
                },
                else => false,
            },
            .Unary u => switch (u.op) {
                .Not => true,
                .Typeof => _.text.constant(user) != null,
                else => false,
            },
            .Cond c => c.test_expr == mention,
            else => false,
        };
    }
    fn addReplacement(*_, node: ExprId, nv: NewValue)! {
        let value: ExprId? = null;
        let of_statement: ExprId? = null;
        switch (nv) {
            .Unknown => {},
            .OfOperand v => {
                value = _.text.hir.skipTypeAssertions(v);
            },
            .OfStatement v => {
                const sv = _.text.hir.skipTypeAssertions(v);
                value = sv;
                of_statement = sv;
            },
        }
        let lit_opt: StoredLiteral? = null;
        if (os := of_statement) {
            if (named := findLiteralExportedUnderName(_.text.hir, _.text.bound, os)) {
                lit_opt = StoredLiteral{ node: named.literal, declared_at: named.declared_at, };
            } else {
                let parts = findPartsOfObject(_.allocator, _.text.hir, _.text.builtins, os)?;
                const non_empty = parts.items.len > 0;
                parts.deinit();
                if (non_empty) {
                    lit_opt = StoredLiteral{ node: os, declared_at: null };
                }
            }
        }
        let stores_ordinary = false;
        if (v := value) { stores_ordinary = _.makesOrdinaryObject(v, 0)?; }
        _.replacements.append(Replacement{
            node: node,
            position: _.positionOf(node),
            literal: lit_opt,
            value: value,
            stores_ordinary_object: stores_ordinary,
        })?;
    }
    fn makesOrdinaryObject(value_in: ExprId, names_followed: u32): bool! {
        const MAX_NAMES_FOLLOWED: u32 = 8;
        const value = _.text.hir.skipTypeAssertions(value_in);
        switch (_.text.hir.exprAt(value).kind) {
            .Fn, .Class, .Object, .Array => return true,
            .Assign info => {
                if (!info.has_op) return _.makesOrdinaryObject(info.value, names_followed)?;
                return false;
            },
            .Call cid => {
                const call = _.text.hir.callAt(cid);
                const copies_names = call.chain == .No
                    && _.certainHelper(call.callee) == .ToCommonJsCopiesOntoNewMarkedObject;
                if (copies_names) return true;
                let parts = findPartsOfObject(_.allocator, _.text.hir, _.text.builtins, value)?;
                const has_parts = parts.items.len > 0;
                parts.deinit();
                if (has_parts) return true;
                if (names_followed < MAX_NAMES_FOLLOWED) { return _.returnsOrdinaryObject(call.callee, names_followed)?; }
                return false;
            },
            .Ident => {
                if (names_followed >= MAX_NAMES_FOLLOWED) return false;
                const sym = switch (_.text.bound.binding(value)) { .Symbol s => s, else => return false, };
                if (!_.text.bound.isStableBinding(sym)) return false;
                return switch (_.text.bound.bindingInitializer(sym)) {
                    .Function, .Class => true,
                    .Expression held => _.makesOrdinaryObject(held, names_followed + 1)?,
                    else => false,
                };
            },
            else => return false,
        }
    }
    fn returnsOrdinaryObject(callee_in: ExprId, names_followed: u32): bool! {
        const callee = _.text.hir.skipTypeAssertions(callee_in);
        let func_opt: FnId? = null;
        switch (_.text.hir.exprAt(callee).kind) {
            .Fn f => { func_opt = f; },
            .Ident => {
                switch (_.text.bound.binding(callee)) {
                    .Symbol sym => {
                        if (_.text.bound.isStableBinding(sym)) {
                            switch (_.text.bound.bindingInitializer(sym)) {
                                .Function f => { func_opt = f; },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        if (func_opt == null) return false; const func = func_opt.?;
        const rec = _.text.hir.fnAt(func);
        if ((rec.flags & (FN_FLAG_ASYNC | FN_FLAG_GENERATOR)) != 0) return false;
        switch (rec.body) {
            .Expr val => return _.makesOrdinaryObject(val, names_followed + 1)?,
            .Block => {
                for (stmt of _.text.bound.fnReturns(func)) {
                    switch (_.text.hir.stmtAt(stmt).kind) {
                        .Return val => {
                            if (val != NONE_ID) { if (!_.makesOrdinaryObject(val, names_followed + 1)?) return false; }
                        },
                        else => return false,
                    }
                }
                return true;
            },
            .None => return false,
        }
    }
    fn makesFunction(value_in: ExprId, names_followed: u32): bool {
        const MAX_NAMES_FOLLOWED: u32 = 8;
        const value = _.text.hir.skipTypeAssertions(value_in);
        switch (_.text.hir.exprAt(value).kind) {
            .Fn, .Class => return true,
            .Assign info => {
                if (!info.has_op) return _.makesFunction(info.value, names_followed);
                return false;
            },
            .Ident => {
                if (names_followed >= MAX_NAMES_FOLLOWED) return false;
                const sym = switch (_.text.bound.binding(value)) { .Symbol s => s, else => return false, };
                if (!_.text.bound.isStableBinding(sym)) return false;
                return switch (_.text.bound.bindingInitializer(sym)) {
                    .Function, .Class => true,
                    .Expression held => _.makesFunction(held, names_followed + 1),
                    else => false,
                };
            },
            // `module.exports = exports.default`
            .Dot, .Index => {
                if (names_followed >= MAX_NAMES_FOLLOWED) return false;
                let read_name: Atom? = null;
                for (acc of _.accesses.items) {
                    if (acc.node == value && acc.kind.eql(.Read)) {
                        read_name = acc.name;
                        break;
                    }
                }
                const rname_opt = read_name; if (rname_opt == null) return false; const rname = rname_opt.?;
                const creations = _.found.creationsOf(rname);
                const val_pos = _.text.hir.exprAt(value).pos;
                let single: Creation? = null;
                for (c of creations) {
                    if (c.start < val_pos) {
                        if (single != null) return false;
                        single = c;
                    }
                }
                const c_opt = single; if (c_opt == null) return false; const c = c_opt.?;
                return c.isInOrder()
                    && c.end <= val_pos
                    && c.value_node != NONE_ID
                    && _.makesFunction(c.value_node, names_followed + 1);
            },
            else => return false,
        }
    }
    fn lookAtObject(*_, object: ExprId, spelling: ExportsSpelling)! {
        const obj_node = _.text.hir.exprAt(object);
        for (star of _.inline_stars.items) {
            if (star.start <= obj_node.pos && obj_node.end <= star.end) {
                const ok = spelling == .FirstExports && _.addInlineStar(star)?;
                _.found.has_names = _.found.has_names && ok;
                return;
            }
        }
        const mention = Mention{ node: object, spelling: spelling };
        if (access := _.text.findAccess(object)) {
            _.mentions.append(mention)?;
            _.addAccess(access)?;
            return;
        }
        const res = _.text.parent(object);
        if (_.text.bound.getAssignmentTarget(res.outermost) != null) {
            if (spelling == .FirstExports) {
                _.found.has_names = false;
                return;
            }
            if (assign := _.text.findAssignment(object)) {
                const nv: NewValue = if (_.text.statementOf(assign.assign_expr) != null)
                    NewValue{ OfStatement: assign.value_expr }
                else
                    NewValue{ OfOperand: assign.value_expr };
                _.addReplacement(assign.assign_expr, nv)?;
            } else {
                _.addReplacement(object, .Unknown)?;
            }
            return;
        }
        _.mentions.append(mention)?;
        let is_followed = false;
        let is_handed_on = false;
        switch (res.parent) {
            .Expr user => {
                if (user != NONE_ID) {
                    is_followed = _.isAskedAsSomeObject(res.outermost, user)
                        || _.addDefinition(res.outermost, user)?
                        || _.addStar(res.outermost, user)?
                        || _.addAssignment(res.outermost, user)?
                        || _.addDefinitionsOfHelper(user)?;
                    if (!is_followed && _.callsUnknownFunction(user)) { is_handed_on = true; }
                }
            },
            .Stmt user => {
                is_followed = switch (_.text.hir.stmtAt(user).kind) {
                    .If => true,
                    else => false,
                };
            },
            else => {},
        }
        _.found.has_names = _.found.has_names && is_followed;
        _.found.first_exports_are_unread = _.found.first_exports_are_unread && !is_handed_on;
    }
    fn callsUnknownFunction(expression: ExprId): bool {
        const cid = switch (_.text.hir.exprAt(expression).kind) { .Call c => c, else => return false, };
        const callee = _.text.hir.callAt(cid).callee;
        return _.certainHelper(callee) == null && _.text.builtins.builtinOfExpression(callee) == null;
    }
    fn isComparedOrTested(expression: ExprId): bool {
        const res = _.text.parent(expression);
        const user = switch (res.parent) { .Expr u => u, else => return false, };
        if (user == NONE_ID) return false;
        return switch (_.text.hir.exprAt(user).kind) {
            .Binary b => b.op == .EqEqEq || b.op == .NotEqEq || b.op == .EqEq || b.op == .NotEq,
            .Unary u => u.op == .Typeof || u.op == .Not,
            else => false,
        };
    }
    /// `module` in `typeof module === "object" && module && module.exports`
    fn isCondition(expression: ExprId): bool {
        let node = expression;
        while (true) {
            const res = _.text.parent(node);
            const user = switch (res.parent) {
                .Expr u => if (u != NONE_ID) u else return false,
                .Stmt s => return switch (_.text.hir.stmtAt(s).kind) {
                    .If => true,
                    else => false,
                },
                else => return false,
            };
            switch (_.text.hir.exprAt(user).kind) {
                .Binary b => {
                    if (b.op == .And && b.left == res.outermost) return true;
                    if (b.op == .And || b.op == .Or) { node = user; } else {
                        return false;
                    }
                },
                .Cond c => return c.test_expr == res.outermost,
                .Unary u => return u.op == .Not,
                else => return false,
            }
        }
    }
    fn lookAtModuleName(*_, name: ExprId)! {
        const res = _.text.parent(name);
        switch (res.parent) {
            .Expr user => {
                if (user != NONE_ID) {
                    if (mk := _.text.hir.memberKey(user)) {
                        if (mk.object == res.outermost && !_.text.isDeleted(user)) {
                            if (b := _.text.builtins.builtinOfExpression(user)) {
                                if (b == .ModuleObjectExports) { _.lookAtObject(user, .ModuleExports)?; }
                                return;
                            }
                        }
                    }
                }
            },
            else => {},
        }
        if (!_.isComparedOrTested(name) && !_.isCondition(name)) {
            _.found.uses_module_object = true;
            _.found.has_names = false;
        }
    }
    fn addLiteral(*_, literal: ExprId, stored_at: ExprId): bool! {
        let parts = findPartsOfObject(_.allocator, _.text.hir, _.text.builtins, literal)?;
        defer parts.deinit();
        return _.addParts(parts.items, stored_at)?;
    }
    /// `Object.assign(exports, require("./a"), { own })`
    fn addAssignment(*_, exports: ExprId, call: ExprId): bool! {
        let args = findArgumentsOfAssign(_.allocator, _.text.hir, _.text.builtins, call)?;
        defer args.deinit();
        const is_followed = args.items.len > 1
            && args.items[0] == _.text.hir.skipTypeAssertions(exports)
            && _.body.callback == null
            && !_.found.is_half
            && _.isStatementInOrder(call)
            && _.addParts(args.items[1..], call)?;
        if (is_followed) { _.found.assignments.append(call)?; }
        return is_followed;
    }
    fn addParts(*_, parts: []const ExprId, stored_at: ExprId): bool! {
        const stored_by = _.text.statementOf(stored_at);
        let creations = std.array_list.Managed(Creation).init(_.allocator);
        defer creations.deinit();
        let spreads = std.array_list.Managed(SpreadOfRequired).init(_.allocator);
        errdefer {
            for (*sp of spreads.items) { sp.~init(); }
            spreads.deinit();
        }
        for (required of parts) {
            const is_obj = switch (_.text.hir.exprAt(required).kind) { .Object => true, else => false, };
            if (is_obj) continue;
            if (_.body.callback != null) {
                for (*sp of spreads.items) { sp.~init(); }
                spreads.deinit();
                return false;
            }
            const module_opt = _.moduleSpread(required);
            if (module_opt == null || stored_by == null) {
                for (*sp of spreads.items) { sp.~init(); }
                spreads.deinit();
                return false;
            }
            const rn = _.text.hir.exprAt(required);
            spreads.append(SpreadOfRequired{
                module: module_opt.?,
                required: required,
                statement: stored_by.?,
                start: rn.pos,
                end: rn.end,
                names: std.array_list.Managed(Atom).init(_.allocator),
            })?;
        }
        for (part of parts) {
            const props = switch (_.text.hir.exprAt(part).kind) { .Object p => p, else => continue, };
            for (pid of props) {
                const prop = _.text.hir.propAt(pid);
                if (prop.kind == .Spread && _.body.callback == null) {
                    const required = _.text.hir.skipTypeAssertions(prop.value);
                    const module_opt = _.moduleSpread(required);
                    if (module_opt == null || stored_by == null) {
                        for (*sp of spreads.items) { sp.~init(); }
                        spreads.deinit();
                        return false;
                    }
                    spreads.append(SpreadOfRequired{
                        module: module_opt.?,
                        required: required,
                        statement: stored_by.?,
                        start: prop.start,
                        end: prop.end,
                        names: std.array_list.Managed(Atom).init(_.allocator),
                    })?;
                    continue;
                }
                const name = switch (prop.key) {
                    .Name n => n,
                    else => {
                        for (*sp of spreads.items) { sp.~init(); }
                        spreads.deinit();
                        return false;
                    },
                };
                const is_plain = prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method;
                const val = _.text.classifyValue(prop.value, 0);
                const needs_literal = prop.kind == .Method && val == .Unknown;
                if (!is_plain || needs_literal || !_.text.isPlainName(name)) {
                    for (*sp of spreads.items) { sp.~init(); }
                    spreads.deinit();
                    return false;
                }
                creations.append(Creation{
                    name: name,
                    node: prop.value,
                    value: val,
                    value_node: prop.value,
                    position: .InOrder,
                    is_enumerable: true,
                    writability: .Writable,
                    start: prop.start,
                    end: prop.end,
                    order: 0,
                })?;
            }
        }
        _.found.creations.appendSlice(creations.items)?;
        for (sp of spreads.items) {
            const is_id = switch (_.text.hir.exprAt(sp.required).kind) { .Ident => true, else => false, };
            if (is_id) { _.found.holders_in_erased_getters.append(sp.required)?; }
        }
        _.found.spreads.appendSlice(spreads.items)?;
        spreads.deinit();
        return true;
    }
    /// The module that is required at `operand`, or that the constant there holds.
    fn moduleSpread(operand: ExprId): ModuleRef? {
        const is_ident = switch (_.text.hir.exprAt(operand).kind) { .Ident => true, else => false, };
        if (!is_ident) return _.moduleOfCall(operand);
        const req_opt = _.findRequiredModule(operand); if (req_opt == null) return null; const req = req_opt.?;
        const is_loaded_before = _.positionOf(req.site) == .InOrder
            && _.text.hir.exprAt(req.site).end <= _.text.hir.exprAt(operand).pos;
        if (is_loaded_before) return req.module;
        return null;
    }
    fn applyReplacement(*_): bool! {
        if (_.replacements.items.len != 1) return false;
        const repl = _.replacements.items[0];
        const end = _.text.hir.exprAt(repl.node).end;
        if (repl.position != .InOrder || _.found.is_half) return false;
        for (m of _.mentions.items) {
            if (m.spelling != .ModuleExports || _.text.hir.exprAt(m.node).pos < end) { return false; }
        }
        for (c of _.found.creations.items) { if (c.position == .Late) return false; }
        if (lit := repl.literal) {
            const is_added = _.addLiteral(lit.node, repl.node)?;
            if (is_added) { _.found.evaluated_at_store = lit.declared_at; }
            return is_added;
        }
        return _.addCopy(repl)?;
    }
    fn findStoresThatFill(*_) {
        for (*creation of _.found.creations.items) {
            if (creation.position != .Sometimes) continue;
            const res = _.text.parent(creation.node);
            const choice = switch (res.parent) { .Expr u => if (u != NONE_ID) u else continue, else => continue, };
            const bin = switch (_.text.hir.exprAt(choice).kind) { .Binary b => b, else => continue, };
            if (bin.op != .Or && bin.op != .Nullish) continue;
            if (bin.right != res.outermost) continue;
            const left = _.text.hir.skipTypeAssertions(bin.left);
            const of_name = rangeOfAccesses(_.accesses.items, creation.name);
            let has_read = false;
            for (acc of of_name) {
                if (acc.node == left && acc.kind.eql(.Read)) {
                    has_read = true;
                    break;
                }
            }
            if (has_read && _.text.positionIn(_.body, choice) == .InOrder) { creation.position = .InOrder; }
        }
    }
    fn collectDefinitionCalls(): std.array_list.Managed(CallId)! {
        let defs = std.array_list.Managed(CallId).init(_.allocator);
        for (al of _.found.aliases.items) {
            switch (_.text.hir.exprAt(al.node).kind) {
                .Call cid => defs.append(cid)?,
                else => {},
            }
        }
        for (dv of _.found.defined_values.items) {
            switch (_.text.hir.exprAt(dv.expr).kind) {
                .Call cid => defs.append(cid)?,
                else => {},
            }
        }
        for (mc of _.marking_calls.items) {
            switch (_.text.hir.exprAt(mc).kind) {
                .Call cid => defs.append(cid)?,
                else => {},
            }
        }
        return defs;
    }
    fn findFirstLoudStatement(include_own_stores: bool): u32! {
        let defs = _.collectDefinitionCalls()?;
        defer defs.deinit();
        let stored_values = std.AutoHashMap(ExprId, ExprId).init(_.allocator);
        defer stored_values.deinit();
        if (include_own_stores) {
            for (c of _.found.creations.items) {
                if (c.isInOrder()) { stored_values.put(c.node, c.value_node)?; }
            }
        }
        const quiet = _.text.bind.quietOf(_.text.file);
        let stmts: []const StmtId = _.text.hir.body;
        if (cb := _.body.callback) {
            if (_.summary.names_exports_of_file) return 0;
            switch (_.text.hir.fnAt(cb).body) {
                .Block b => { stmts = b; },
                .Expr, .None => return 0,
            }
        }
        for (stmt of stmts) {
            if (quiet.isQuietStatement(stmt, defs.items)) continue;
            if (include_own_stores) {
                let is_quiet_store = false;
                switch (_.text.hir.stmtAt(stmt).kind) {
                    .Expr v_start => {
                        let cur = v_start;
                        while (stored := stored_values.get(_.text.hir.skipTypeAssertions(cur))) {
                            if (stored == NONE_ID) break;
                            if (quiet.isQuietExpression(stored, defs.items)) {
                                is_quiet_store = true;
                                break;
                            }
                            cur = stored;
                        }
                    },
                    else => {},
                }
                if (is_quiet_store) continue;
            }
            return _.text.hir.stmtAt(stmt).start;
        }
        return U32_MAX;
    }
    fn runsNothingElseInFrontOf(*_, position: u32): bool! {
        if (_.quiet_head == null) { _.quiet_head = _.findFirstLoudStatement(false)?; }
        return position <= _.quiet_head.?;
    }
    fn findFirstLoudStatementButOwnStores(): u32!  { return _.findFirstLoudStatement(true); }
    fn runsNothingElse(): bool! {
        if (_.replacements.items.len > 0) return false;
        const loud = _.findFirstLoudStatementButOwnStores()?;
        return loud == U32_MAX;
    }
    fn findStoresOfNothing(): std.AutoHashMap(ExprId, void)! {
        let out = std.AutoHashMap(ExprId, void).init(_.allocator);
        if (!_.found.has_names || _.replacements.items.len > 0) return out;
        let has_cand = false;
        for (acc of _.accesses.items) {
            if (acc.kind.eql(AccessKind{ Store: .Undefined })) {
                has_cand = true;
                break;
            }
        }
        if (!has_cand) return out;
        const quiet_head = _.findFirstLoudStatementButOwnStores()?;
        for (acc of _.accesses.items) {
            if (!acc.kind.eql(AccessKind{ Store: .Undefined })) continue;
            const creations = _.found.creationsOf(acc.name);
            if (creations.len == 0) continue;
            const first = creations[0];
            if (assign := _.text.findAssignment(acc.node)) {
                if (first.node == assign.assign_expr && first.isInOrder() && first.end <= quiet_head) {
                    out.put(acc.node, {})?;
                }
            }
        }
        return out;
    }
    fn isFilledFirst(*_, symbol: SymbolId): bool! {
        const filled_at: u32 = switch (_.text.bound.bindingInitializer(symbol)) {
            .Function => return true,
            .Expression val => _.text.hir.exprAt(val).end,
            .PatternProperty src => _.text.hir.exprAt(src).end,
            else => return false,
        };
        return _.runsNothingElseInFrontOf(filled_at)?;
    }
    fn checkDefinitions(*_)! {
        let max_alias_start: u32 = 0;
        let has_alias = false;
        for (al of _.found.aliases.items) {
            if (!has_alias || al.start > max_alias_start) {
                max_alias_start = al.start;
                has_alias = true;
            }
            if (rangeOfAliases(_.found.aliases.items, al.name).len != 1) {
                _.found.has_names = false;
                return;
            }
            for (c of _.found.creationsOf(al.name)) {
                const cleared_before = c.value == .Undefined
                    && c.isInOrder()
                    && !c.isReadOnly()
                    && c.end <= al.start;
                if (!cleared_before) {
                    _.found.has_names = false;
                    return;
                }
            }
            for (acc of rangeOfAccesses(_.accesses.items, al.name)) {
                const is_store = switch (acc.kind) { .Store => true, else => false, };
                if (!is_store) {
                    if (_.text.hir.exprAt(acc.node).pos < al.start
                        || _.text.positionIn(_.body, acc.node) == .Late)
                    {
                        _.found.has_names = false;
                        return;
                    }
                }
            }
        }
        for (c of _.found.creations.items) {
            if (!c.isReadOnly()) continue;
            for (other of _.found.creationsOf(c.name)) {
                if (other.node != c.node) {
                    _.found.has_names = false;
                    return;
                }
            }
        }
        if (_.found.is_half && has_alias) {
            if (!_.runsNothingElseInFrontOf(max_alias_start)?) {
                _.found.has_names = false;
                return;
            }
        }
        let seen_unfilled = std.array_list.Managed(bool).init(_.allocator);
        defer seen_unfilled.deinit();
        for (al of _.found.aliases.items) {
            let unfilled = false;
            switch (al.target) {
                .Binding b => {
                    if (_.found.is_half) { unfilled = !_.isFilledFirst(b.symbol.id)?; }
                },
                .Member => {},
            }
            seen_unfilled.append(unfilled)?;
        }
        // Retain creations whose name is not in aliases
        let write_idx: usize = 0;
        for (c of _.found.creations.items) {
            if (rangeOfAliases(_.found.aliases.items, c.name).len == 0) {
                _.found.creations.items[write_idx] = c;
                write_idx += 1;
            }
        }
        _.found.creations.items.len = write_idx;
        let ai: usize = 0;
        while (ai < _.found.aliases.items.len) : (ai += 1) {
            switch (_.found.aliases.items[ai].target) {
                .Binding b => {
                    let nb = b;
                    nb.is_seen_unfilled = seen_unfilled.items[ai];
                    _.found.aliases.items[ai].target = AliasTarget{ Binding: nb };
                },
                .Member => {},
            }
        }
    }
    fn isMarkedByCall(node: ExprId): bool {
        for (mc of _.marking_calls.items) { if (mc == node) return true; }
        return false;
    }
    fn findMarker(*_)! {
        let creations = std.array_list.Managed(Creation).init(_.allocator);
        defer creations.deinit();
        creations.appendSlice(_.found.creationsOf(KNOWN_ES_MODULE))?;
        let written: KnownMarker? = null;
        if (_.found.aliasOf(KNOWN_ES_MODULE) != null) { written = null; } else if (creations.items.len == 0) {
            written = .Absent;
        } else if (creations.items.len == 1) {
            const c = creations.items[0];
            let is_true = false;
            if (c.value_node != NONE_ID) {
                if (cv := _.text.constant(c.value_node)) {
                    is_true = switch (cv) {
                        .Boolean b => b,
                        else => false,
                    };
                }
            }
            let is_read_before = false;
            for (acc of rangeOfAccesses(_.accesses.items, KNOWN_ES_MODULE)) {
                const is_store = switch (acc.kind) { .Store => true, else => false, };
                if (!is_store) {
                    if (_.text.hir.exprAt(acc.node).pos < c.start
                        || _.text.positionIn(_.body, acc.node) == .Late)
                    {
                        is_read_before = true;
                        break;
                    }
                }
            }
            const half_ok = !_.found.is_half || _.runsNothingElseInFrontOf(c.start)?;
            if (c.isInOrder()
                && (is_true || _.isMarkedByCall(c.node))
                && _.text.statementOf(c.node) != null
                && !is_read_before
                && half_ok)
            {
                written = .Present;
            }
        }
        const marker: KnownMarker? = if (written == _.summary.marker) written else null;
        const is_left_to_stars = written == .Absent
            && _.summary.marker == null
            && !(_.found.stars.items.len == 0 && _.found.spreads.items.len == 0);
        let any_marked_call = false;
        for (c of creations.items) {
            if (_.isMarkedByCall(c.node)) {
                any_marked_call = true;
                break;
            }
        }
        const is_defined_without_store = any_marked_call
            || (written == .Absent && _.summary.marker != .Absent && !is_left_to_stars);
        if (is_defined_without_store && marker != .Present) {
            _.found.has_names = false;
            return;
        }
        if (marker == .Present && creations.items.len == 1) {
            const c = creations.items[0];
            _.found.marker = Marker{
                Present: MarkerPresentInfo{
                    is_fixed: c.writability == .Fixed,
                    is_hidden_from_loops: !c.is_enumerable,
                },
            };
            _.found.marker_nodes.append(c.node)?;
            if (st := _.text.statementOf(c.node)) { _.found.erased.append(st)?; }
            let cw: usize = 0;
            for (it of _.found.creations.items) {
                if (it.name != KNOWN_ES_MODULE) {
                    _.found.creations.items[cw] = it;
                    cw += 1;
                }
            }
            _.found.creations.items.len = cw;
            let dw: usize = 0;
            for (it of _.found.defined_values.items) {
                if (it.name != KNOWN_ES_MODULE) {
                    _.found.defined_values.items[dw] = it;
                    dw += 1;
                }
            }
            _.found.defined_values.items.len = dw;
        } else if (marker == .Absent) {
            _.found.marker = .Absent;
        } else if (is_left_to_stars) {
            _.found.marker = .LeftToStars;
        }
    }
    fn collectOwnAccesses(*_, stores_of_nothing: *const std.AutoHashMap(ExprId, void))! {
        _.found.own_accesses.clearRetainingCapacity();
        for (acc of _.accesses.items) {
            const kind: OwnAccessKind = switch (acc.kind) {
                .Store => if (stores_of_nothing.contains(acc.node)) .StoreOfNothing else .Store,
                .Read, .Update, .Choice, .Call => .Read,
            };
            _.found.own_accesses.append(OwnAccess{ node: acc.node, name: acc.name, kind: kind, })?; }
        for (dv of _.found.defined_values.items) {
            _.found.own_accesses.append(OwnAccess{ node: dv.expr, name: dv.name, kind: .Store, })?; }
        for (mn of _.found.marker_nodes.items) {
            _.found.own_accesses.append(OwnAccess{ node: mn, name: KNOWN_ES_MODULE, kind: .StoreOfMarker, })?; }
        std.mem.sort(OwnAccess, _.found.own_accesses.items, empty_ctx, lessThanOwnAccessByNode);
        _.found.names_read.clearRetainingCapacity();
        for (acc of _.accesses.items) {
            const is_store = switch (acc.kind) { .Store => true, else => false, };
            if (!is_store) { _.found.names_read.append(acc.name)?; }
        }
        _.found.names_read.appendSlice(_.summary.names_read_by_own_text.items)?;
        _.found.names_called.clearRetainingCapacity();
        for (acc of _.accesses.items) {
            if (acc.kind.eql(.Call)) { _.found.names_called.append(acc.name)?; }
        }
    }
    fn finish(*_): ModuleText! {
        if (_.replacements.items.len > 0) {
            const applied = _.applyReplacement()?;
            _.found.has_names = _.found.has_names && applied;
        }
        std.mem.sort(Creation, _.found.creations.items, empty_ctx, lessThanCreation);
        std.mem.sort(Alias, _.found.aliases.items, empty_ctx, lessThanAlias);
        std.mem.sort(Access, _.accesses.items, empty_ctx, lessThanAccessByName);
        let fg = _.findFixedGetters()?;
        _.found.fixed_getters.deinit();
        _.found.fixed_getters = fg;
        let knows_every_name = true;
        for (stored of _.summary.names.items) {
            switch (stored) {
                .Value v => {
                    if (_.found.creationsOf(v.name).len == 0 && _.found.aliasOf(v.name) == null) {
                        knows_every_name = false;
                        break;
                    }
                },
                .Getter g => {
                    if (_.found.creationsOf(g.name).len == 0 && _.found.aliasOf(g.name) == null) {
                        knows_every_name = false;
                        break;
                    }
                },
                .AllOf a => {
                    let matched = false;
                    for (st of _.found.stars.items) {
                        if (st.statement == a.statement) { matched = true; break; }
                    }
                    if (!matched) {
                        for (sp of _.found.spreads.items) {
                            if (sp.statement == a.statement) { matched = true; break; }
                        }
                    }
                    if (!matched) {
                        knows_every_name = false;
                        break;
                    }
                },
            }
        }
        _.found.has_names = _.found.has_names && knows_every_name;
        const is_asked_behind_body = !_.found.is_half && _.accesses.items.len == 0;
        if (!is_asked_behind_body) {
            for (al of _.found.aliases.items) {
                const in_front = switch (al.target) { .Member m => m.is_defined_in_front_of_load, .Binding => false, };
                if (in_front) {
                    _.found.has_names = false;
                    break;
                }
            }
        }
        _.findStoresThatFill();
        let replaced_late = _.found.uses_module_object;
        for (r of _.replacements.items) {
            if (r.position == .Late) {
                replaced_late = true;
                break;
            }
        }
        _.found.is_replaced_late = replaced_late;
        let all_ordinary = !_.found.uses_module_object && !_.found.needs_wrapped_body;
        if (all_ordinary) {
            for (r of _.replacements.items) {
                if (!r.stores_ordinary_object) {
                    all_ordinary = false;
                    break;
                }
            }
        }
        _.found.exports_ordinary_object = all_ordinary;
        let exports_fn = false;
        if (!_.found.uses_module_object && !_.found.needs_wrapped_body && _.replacements.items.len == 1) {
            const only = _.replacements.items[0];
            const start = _.text.hir.exprAt(only.node).pos;
            let has_earlier_mention = false;
            for (m of _.mentions.items) {
                if (_.text.hir.exprAt(m.node).pos < start) {
                    has_earlier_mention = true;
                    break;
                }
            }
            if (only.position == .InOrder && has_earlier_mention) {
                if (val := only.value) { exports_fn = _.makesFunction(val, 0); }
            }
        }
        _.found.exports_function = exports_fn;
        let ignore_this = _.found.exports_ordinary_object;
        if (ignore_this) {
            for (r of _.replacements.items) {
                if (val := r.value) {
                    if (_.text.classifyValue(val, 0) == .Unknown) {
                        ignore_this = false;
                        break;
                    }
                } else {
                    ignore_this = false;
                    break;
                }
            }
        }
        _.found.exports_ignore_this = ignore_this;
        if (_.found.is_half) {
            if (_.runsNothingElse()?) { _.found.is_half = false; }
        }
        let stores_of_nothing = _.findStoresOfNothing()?;
        defer stores_of_nothing.deinit();
        if (_.found.has_names) { _.checkDefinitions()?; }
        if (_.found.has_names) { _.findMarker()?; }
        if (_.found.has_names) { _.collectOwnAccesses(&stores_of_nothing)?; }
        std.mem.sort(u32, _.found.erased.items, empty_ctx, lessThanU32);
        dedupU32(*_.found.erased);
        _.found.names_hidden_from_loops.clearRetainingCapacity();
        for (c of _.found.creations.items) {
            if (!c.is_enumerable) { _.found.names_hidden_from_loops.append(c.name)?; }
        }
        for (al of _.found.aliases.items) {
            if (!al.is_enumerable) { _.found.names_hidden_from_loops.append(al.name)?; }
        }
        std.mem.sort(u32, _.found.names_hidden_from_loops.items, empty_ctx, lessThanU32);
        dedupU32(*_.found.names_hidden_from_loops);
        if (!_.found.has_names) { _.found.forgetNames(); }
        const result = _.found;
        _.found = ModuleText.initEmpty(_.allocator, _.text.file, _.body.callback, false);
        return result;
    }
}

fn beginScan(
    allocator: std.mem.Allocator,
    text: *const Text,
    sites: []const ScannedSite,
    summary: *const ExportsSummary,
    wrapped: WrappedModulesView,
    callback: FnId?,
    is_half: bool,
): Scan {
    let found = ModuleText.initEmpty(allocator, text.file, callback, is_half);
    found.has_names = !summary.object_escapes
        && !summary.module_object_escapes
        && summary.replaced_by == null;
    found.uses_module_object = summary.module_object_escapes;
    found.replaced_by = summary.replaced_by;
    found.first_exports_are_unread = summary.first_exports_are_unread;
    let inline_stars = if (callback != null)
        std.array_list.Managed(InlineStar).init(allocator)
    else
        text.bind.find_inline_stars_fn(text.bind.ctx, text.file, allocator);
    return Scan{
        allocator: allocator,
        text: text,
        sites: sites,
        summary: summary,
        wrapped: wrapped,
        body: BodyOfModule{ callback: callback, first_return: text.findFirstReturn(callback), },
        found: found,
        accesses: std.array_list.Managed(Access).init(allocator),
        mentions: std.array_list.Managed(Mention).init(allocator),
        replacements: std.array_list.Managed(Replacement).init(allocator),
        marking_calls: std.array_list.Managed(ExprId).init(allocator),
        inline_stars: inline_stars,
        quiet_head: null,
        names_by_statement_built: false,
        names_by_statement: std.array_list.Managed(u32).init(allocator),
    };
}

fn scanTextsOfInnerModules(
    allocator: std.mem.Allocator,
    text: *const Text,
    sites: []const ScannedSite,
    inner_modules: []const InnerModule,
    summaries: []const ExportsSummary,
    wrapped: WrappedModulesView,
    input: *const CommonJsInput,
): std.array_list.Managed(ModuleText)! {
    let parameters = std.array_list.Managed(SymbolIndexEntry).init(allocator);
    defer parameters.deinit();
    let scans = std.array_list.Managed(Scan).init(allocator);
    defer {
        for (*s of scans.items) { s.~init(); }
        scans.deinit();
    }
    let idx: u32 = 0;
    while (idx < inner_modules.len) : (idx += 1) {
        const inner = inner_modules[idx];
        if (ep := inner.exports_parameter) {
            parameters.append(SymbolIndexEntry{ symbol: ep, index: idx })?;
        }
        if (mp := inner.module_parameter) {
            parameters.append(SymbolIndexEntry{ symbol: mp, index: idx })?;
        }
        const mref = ModuleRef{ Inner: InnerModuleKey{ file: text.file, callback: inner.callback } };
        const is_half = input.isHalf(mref);
        scans.append(beginScan(
            allocator,
            text,
            sites,
            &summaries[idx],
            wrapped,
            inner.callback,
            is_half,
        ))?;
    }
    std.mem.sort(SymbolIndexEntry, parameters.items, empty_ctx, lessThanSymbolIndexEntry);
    let name_id: u32 = 0;
    while (name_id < text.hir.expr_count) : (name_id += 1) {
        if (!text.bound.isEvaluatedIdent(name_id) || text.decisions.isDeadExpr(name_id)) { continue; }
        const symbol = switch (text.bound.binding(name_id)) { .Symbol s => s, else => continue, };
        const at_opt = findSymbolIndex(parameters.items, symbol); if (at_opt == null) continue; const at = at_opt.?;
        const sc_idx = parameters.items[at].index;
        if (inner_modules[sc_idx].exports_parameter == symbol) {
            scans.items[sc_idx].lookAtObject(name_id, .FirstExports)?;
            continue;
        }
        if (text.bound.isOperandOfTypeof(name_id)) continue;
        const res = text.parent(name_id);
        switch (res.parent) {
            .Expr member => {
                if (member != NONE_ID) { scans.items[sc_idx].lookAtObject(member, .ModuleExports)?; } else {
                    scans.items[sc_idx].found.has_names = false;
                }
            },
            else => {
                scans.items[sc_idx].found.has_names = false;
            },
        }
    }
    let out = std.array_list.Managed(ModuleText).init(allocator);
    for (*sc of scans.items) { out.append(sc.finish()?)?; }
    return out;
}

fn scanOwnText(
    allocator: std.mem.Allocator,
    text: *const Text,
    sites: []const ScannedSite,
    summary: *const ExportsSummary,
    wrapped: WrappedModulesView,
    is_half: bool,
    is_entry_point: bool,
    may_be_reevaluated: bool,
): ModuleText! {
    const needs_wrapped = needsWrappedBody(text);
    let scan = beginScan(allocator, text, sites, summary, wrapped, null, is_half);
    defer scan.~init();
    scan.found.has_names = scan.found.has_names && !needs_wrapped && !is_entry_point && !may_be_reevaluated;
    scan.found.needs_wrapped_body = needs_wrapped;
    for (pair of text.bound.ident_bindings) {
        if (text.decisions.isDeadExpr(pair.expr)) continue;
        switch (pair.binding) {
            .CommonJs cjs => {
                if (cjs == .Exports) { scan.lookAtObject(pair.expr, .FirstExports)?; } else if (cjs == .Module) {
                    scan.lookAtModuleName(pair.expr)?;
                }
            },
            .Symbol, .Arguments, .Free => {},
        }
    }
    if (scan.found.has_names && !text.analysis.has_esm_syntax) {
        let ei: u32 = 0;
        while (ei < text.hir.expr_count) : (ei += 1) {
            const is_this = switch (text.hir.exprAt(ei).kind) { .This => true, else => false, };
            if (!is_this || text.decisions.isDeadExpr(ei)) continue;
            if (cl := text.climb(ei, null)) {
                if (!cl.has_own_this) { scan.lookAtObject(ei, .FirstExports)?; }
            } else {
                scan.found.has_names = false;
            }
        }
    }
    for (binding of text.analysis.bindings_read_without_expr) {
        switch (binding) {
            .CommonJs cjs => {
                if (cjs == .Exports) { scan.found.has_names = false; } else if (cjs == .Module) {
                    scan.found.uses_module_object = true;
                    scan.found.has_names = false;
                }
            },
            else => {},
        }
    }
    if (!text.hir.is_js) {
        for (stmt of text.hir.body) {
            switch (text.hir.stmtAt(stmt).kind) {
                .ExportAssign val => {
                    scan.addReplacement(val, NewValue{ OfStatement: val })?;
                },
                else => {},
            }
        }
        for (stmt of text.bound.export_assignments_in_namespaces) {
            switch (text.hir.stmtAt(stmt).kind) {
                .ExportAssign val => {
                    scan.addReplacement(val, NewValue{ OfStatement: val })?;
                },
                else => {},
            }
        }
    }
    return scan.finish()?;
}

// ---------------------------------------------------------------------------
// ModuleIndex & Tarjan Strongly Connected Components
// ---------------------------------------------------------------------------

pub struct ModuleIndex {
    files: std.array_list.Managed(u32),
    inner_modules: std.array_list.Managed(InnerIndexEntry),
    static fn init(allocator: std.mem.Allocator): ModuleIndex {
        return ModuleIndex{
            files: std.array_list.Managed(u32).init(allocator),
            inner_modules: std.array_list.Managed(InnerIndexEntry).init(allocator),
        };
    }
    ~init() {
        _.files.deinit();
        _.inner_modules.deinit();
    }
    fn find(module: ModuleRef): usize? {
        return switch (module) {
            .File file => {
                if (file >= _.files.items.len) return null;
                const number = _.files.items[file];
                if (number == U32_MAX) return null;
                return number;
            },
            .Inner k => {
                if (num := findByInnerKey(_.inner_modules.items, k.file, k.callback)) { return num; }
                return null;
            },
            else => null,
        };
    }
}

pub struct SccComponent {
    members: std.array_list.Managed(usize),
    ~init() {
        _.members.deinit();
    }
}

pub struct SccList {
    components: std.array_list.Managed(SccComponent),
    ~init() {
        for (*c of _.components.items) { c.~init(); }
        _.components.deinit();
    }
}

pub struct TarjanFrame  { node: usize, edge_idx: usize, }

fn computeStronglyConnectedComponents(
    allocator: std.mem.Allocator,
    edges: []const std.array_list.Managed(u32),
): SccList! {
    const n = edges.len;
    let indices = std.array_list.Managed(u32).init(allocator);
    defer indices.deinit();
    let lowlink = std.array_list.Managed(u32).init(allocator);
    defer lowlink.deinit();
    let on_stack = std.array_list.Managed(bool).init(allocator);
    defer on_stack.deinit();
    let stack = std.array_list.Managed(usize).init(allocator);
    defer stack.deinit();
    let call_stack = std.array_list.Managed(TarjanFrame).init(allocator);
    defer call_stack.deinit();
    indices.appendNTimes(U32_MAX, n)?;
    lowlink.appendNTimes(0, n)?;
    on_stack.appendNTimes(false, n)?;
    let result = SccList{ components: std.array_list.Managed(SccComponent).init(allocator), };
    errdefer result.~init();
    let next_index: u32 = 0;
    let root: usize = 0;
    while (root < n) : (root += 1) {
        if (indices.items[root] != U32_MAX) continue;
        indices.items[root] = next_index;
        lowlink.items[root] = next_index;
        next_index += 1;
        stack.append(root)?;
        on_stack.items[root] = true;
        call_stack.append(TarjanFrame{ node: root, edge_idx: 0 })?;
        while (call_stack.items.len > 0) {
            const top_idx = call_stack.items.len - 1;
            const v = call_stack.items[top_idx].node;
            const ei = call_stack.items[top_idx].edge_idx;
            if (ei < edges[v].items.len) {
                call_stack.items[top_idx].edge_idx = ei + 1;
                const w: usize = edges[v].items[ei];
                if (indices.items[w] == U32_MAX) {
                    indices.items[w] = next_index;
                    lowlink.items[w] = next_index;
                    next_index += 1;
                    stack.append(w)?;
                    on_stack.items[w] = true;
                    call_stack.append(TarjanFrame{ node: w, edge_idx: 0 })?;
                } else if (on_stack.items[w]) {
                    if (indices.items[w] < lowlink.items[v]) { lowlink.items[v] = indices.items[w]; }
                }
            } else {
                call_stack.items.len = top_idx;
                if (lowlink.items[v] == indices.items[v]) {
                    let comp = SccComponent{ members: std.array_list.Managed(usize).init(allocator), };
                    errdefer comp.~init();
                    while (stack.items.len > 0) {
                        const w = stack.items[stack.items.len - 1];
                        stack.items.len -= 1;
                        on_stack.items[w] = false;
                        comp.members.append(w)?;
                        if (w == v) break;
                    }
                    result.components.append(comp)?;
                }
                if (call_stack.items.len > 0) {
                    const parent_v = call_stack.items[call_stack.items.len - 1].node;
                    if (lowlink.items[v] < lowlink.items[parent_v]) { lowlink.items[parent_v] = lowlink.items[v]; }
                }
            }
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// CommonJsTexts & Global CommonJS Module Scanning
// ---------------------------------------------------------------------------

pub struct SpreadNameList {
    items: std.array_list.Managed(AtomStoredPair),
    ~init() {
        _.items.deinit();
    }
}

pub struct CommonJsTexts {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(ModuleText),
    index: ModuleIndex,
    stored_markers: std.array_list.Managed(ModuleRef),
    ~init() {
        for (*m of _.modules.items) { m.~init(); }
        _.modules.deinit();
        _.index.~init();
        _.stored_markers.deinit();
    }
    fn holdAliasesToMarkers(*_) {
        let number: usize = 0;
        while (number < _.modules.items.len) : (number += 1) {
            let holds = true;
            for (al of _.modules.items[number].aliases.items) {
                switch (al.target) {
                    .Member m => {
                        if (m.needs_marker) {
                            if (src_num := _.index.find(m.module)) {
                                const src = &_.modules.items[src_num];
                                if (!src.has_names || src.is_half || src.is_replaced_late || !src.marker.isFixed()) {
                                    holds = false;
                                    break;
                                }
                            } else {
                                holds = false;
                                break;
                            }
                        }
                    },
                    .Binding => {},
                }
            }
            if (!holds) { _.modules.items[number].forgetNames(); }
        }
    }
    fn starHelperHolds(bind: *const BindInput, pair: ModuleAtomPair): bool {
        const num_opt = _.index.find(pair.module); if (num_opt == null) return false; const num = num_opt.?;
        const text = &_.modules.items[num];
        if (!text.has_names || text.is_half || text.is_replaced_late || text.aliasOf(pair.name) != null) { return false; }
        const creations = text.creationsOf(pair.name);
        if (creations.len != 1) return false;
        const creation = creations[0];
        if (!creation.isInOrder() || bind.runs_tests || creation.value_node == NONE_ID) { return false; }
        const known_opt = bind.known_helpers.calleeAfterLoad(text.file, creation.value_node); if (known_opt == null) return false; const known = known_opt.?;
        return known.shape == .ExportStarBindsNamesTheTargetLacks
            && bindsGetters(bind.known_helpers, text.file, known);
    }
    fn holdStarsToHelpers(*_, bind: *const BindInput)! {
        let refuted = std.array_list.Managed(usize).init(_.allocator);
        defer refuted.deinit();
        let num: usize = 0;
        while (num < _.modules.items.len) : (num += 1) {
            let all_hold = true;
            for (st of _.modules.items[num].stars.items) {
                if (h := st.helper()) {
                    if (!_.starHelperHolds(bind, h)) {
                        all_hold = false;
                        break;
                    }
                }
            }
            if (!all_hold) { refuted.append(num)?; }
        }
        for (idx of refuted.items) {
            const text = &_.modules.items[idx];
            let w: usize = 0;
            for (st of text.stars.items) {
                if (st.helper() == null) {
                    text.stars.items[w] = st;
                    w += 1;
                }
            }
            text.stars.items.len = w;
            text.forgetNames();
        }
    }
    fn expandStars(*_)! {
        let any_takes = false;
        for (m of _.modules.items) {
            if (m.stars.items.len > 0 || m.spreads.items.len > 0) {
                any_takes = true;
                break;
            }
        }
        if (!any_takes) return;
        let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(_.allocator);
        defer {
            for (*e of edges.items) { e.deinit(); }
            edges.deinit();
        }
        for (m of _.modules.items) {
            let list = std.array_list.Managed(u32).init(_.allocator);
            errdefer list.deinit();
            for (st of m.stars.items) {
                if (num := _.index.find(st.module)) { list.append(@intCast(num))?; }
            }
            for (sp of m.spreads.items) {
                if (num := _.index.find(sp.module)) { list.append(@intCast(num))?; }
            }
            edges.append(list)?;
        }
        let sccs = computeStronglyConnectedComponents(_.allocator, edges.items)?;
        defer sccs.~init();
        for (comp of sccs.components.items) {
            let is_cycle = true;
            if (comp.members.items.len == 1) {
                const only = comp.members.items[0];
                is_cycle = false;
                for (dst of edges.items[only].items) {
                    if (dst == only) {
                        is_cycle = true;
                        break;
                    }
                }
            }
            for (member of comp.members.items) {
                if (_.modules.items[member].stars.items.len == 0
                    && _.modules.items[member].spreads.items.len == 0)
                {
                    continue;
                }
                let ok = !is_cycle;
                let star_names_opt: (std.array_list.Managed(Alias))? = null;
                let spread_names_opt: (std.array_list.Managed(SpreadNameList))? = null;
                if (ok) {
                    star_names_opt = _.findNamesOfStars(member)?;
                    if (star_names_opt != null) {
                        spread_names_opt = _.findNamesOfSpreads(member)?;
                        if (spread_names_opt == null) { ok = false; }
                    } else {
                        ok = false;
                    }
                }
                if (ok) {
                    let star_names = star_names_opt.?;
                    defer star_names.deinit();
                    let spread_names = spread_names_opt.?;
                    defer {
                        for (*sn of spread_names.items) { sn.~init(); }
                        spread_names.deinit();
                    }
                    const text = &_.modules.items[member];
                    text.aliases.appendSlice(star_names.items)?;
                    std.mem.sort(Alias, text.aliases.items, empty_ctx, lessThanAlias);
                    let si: usize = 0;
                    while (si < text.spreads.items.len && si < spread_names.items.len) : (si += 1) {
                        const sp = &text.spreads.items[si];
                        const sn_items = spread_names.items[si].items.items;
                        sp.names.clearRetainingCapacity();
                        let order: u32 = 0;
                        for (pair of sn_items) {
                            text.creations.append(Creation{
                                name: pair.name,
                                node: sp.required,
                                value: pair.value,
                                value_node: NONE_ID,
                                position: .InOrder,
                                is_enumerable: true,
                                writability: .Writable,
                                start: sp.start,
                                end: sp.end,
                                order: order,
                            })?;
                            sp.names.append(pair.name)?;
                            order += 1;
                        }
                    }
                    std.mem.sort(Creation, text.creations.items, empty_ctx, lessThanCreation);
                    if (text.marker.isLeftToStars() && text.stars.items.len == 0) { text.marker = .Absent; }
                } else {
                    if (*sn := star_names_opt) { sn.deinit(); }
                    if (*spn := spread_names_opt) {
                        for (*item of spn.items) { item.~init(); }
                        spn.deinit();
                    }
                    const text = &_.modules.items[member];
                    for (*sp of text.spreads.items) { sp.~init(); }
                    text.spreads.clearRetainingCapacity();
                    text.forgetNames();
                }
            }
        }
    }
    fn valueStoredUnder(module_in: ModuleRef, name_in: Atom): StoredValue {
        let module = module_in;
        let name = name_in;
        let step: usize = 0;
        while (step <= _.modules.items.len) : (step += 1) {
            const num_opt = _.index.find(module); if (num_opt == null) return .Unknown; const num = num_opt.?;
            const text = &_.modules.items[num];
            if (!text.has_names) return .Unknown;
            if (al := text.aliasOf(name)) {
                switch (al.target) {
                    .Binding => return al.value,
                    .Member m => {
                        module = m.module;
                        name = m.name;
                        continue;
                    },
                }
            }
            for (c of text.creationsOf(name)) { if (c.value == .Unknown) return .Unknown; }
            return .IgnoresThis;
        }
        return .Unknown;
    }
    fn findNamesOfSpreads(number: usize): ((std.array_list.Managed(SpreadNameList))?)! {
        const text = &_.modules.items[number];
        let out = std.array_list.Managed(SpreadNameList).init(_.allocator);
        errdefer {
            for (*item of out.items) { item.~init(); }
            out.deinit();
        }
        for (spread of text.spreads.items) {
            const src_num_opt = _.index.find(spread.module);
            if (src_num_opt == null) {
                for (*item of out.items) { item.~init(); }
                out.deinit();
                return null;
            }
            const src_num = src_num_opt.?;
            const source = &_.modules.items[src_num];
            const brings_no_marker = source.marker.isUnseenByLoops();
            if (!source.has_names
                || source.is_half
                || source.is_replaced_late
                || !source.knowsAllNames()
                || !brings_no_marker)
            {
                for (*item of out.items) { item.~init(); }
                out.deinit();
                return null;
            }
            const hidden = source.names_hidden_from_loops.items;
            let mod_entries = createEntries(_.allocator, source)?;
            defer mod_entries.~init();
            let names = std.array_list.Managed(AtomStoredPair).init(_.allocator);
            errdefer names.deinit();
            for (entry of mod_entries.names.items) {
                const is_hidden = binarySearchAtom(hidden, entry.name);
                let any_enum_creation = false;
                for (c of source.creationsOf(entry.name)) {
                    if (c.is_enumerable) {
                        any_enum_creation = true;
                        break;
                    }
                }
                const getter_unfilled = if (g := entry.getter) g.isSeenUnfilled() else false;
                if (entry.name == KNOWN_ES_MODULE
                    || entry.created_at == U32_MAX
                    || is_hidden == entry.is_enumerable
                    || (is_hidden && any_enum_creation)
                    || getter_unfilled)
                {
                    names.deinit();
                    for (*item of out.items) { item.~init(); }
                    out.deinit();
                    return null;
                }
                if (!entry.is_enumerable) continue;
                let own_conflict = text.aliasOf(entry.name) != null;
                if (!own_conflict) {
                    for (c of text.creationsOf(entry.name)) {
                        if (c.isReadOnly() || !c.is_enumerable) {
                            own_conflict = true;
                            break;
                        }
                    }
                }
                if (own_conflict) {
                    names.deinit();
                    for (*item of out.items) { item.~init(); }
                    out.deinit();
                    return null;
                }
                names.append(AtomStoredPair{
                    name: entry.name,
                    value: _.valueStoredUnder(spread.module, entry.name),
                })?;
            }
            out.append(SpreadNameList{ items: names })?;
        }
        return out;
    }
    fn findNamesOfStars(number: usize): ((std.array_list.Managed(Alias))?)! {
        const text = &_.modules.items[number];
        if (!text.has_names || text.is_half || text.marker.isUnknown()) { return null; }
        let stars = std.array_list.Managed(Star).init(_.allocator);
        defer stars.deinit();
        stars.appendSlice(text.stars.items)?;
        std.mem.sort(Star, stars.items, empty_ctx, lessThanStarByStart);
        let some_redefines = false;
        for (st of stars.items) {
            if (st.redefinesNames()) {
                some_redefines = true;
                break;
            }
        }
        let found = std.array_list.Managed(Alias).init(_.allocator);
        errdefer found.deinit();
        let taken = std.AutoHashMap(Atom, void).init(_.allocator);
        defer taken.deinit();
        let read = std.AutoHashMap(Atom, void).init(_.allocator);
        defer read.deinit();
        for (nr of text.names_read.items) {
            read.put(nr, {})?;
        }
        for (oa of text.own_accesses.items) {
            if (oa.kind == .Read) {
                read.put(oa.name, {})?;
            }
        }
        for (star of stars.items) {
            const src_num_opt = _.index.find(star.module);
            if (src_num_opt == null) {
                found.deinit();
                return null;
            }
            const src_num = src_num_opt.?;
            const source = &_.modules.items[src_num];
            if (!source.has_names
                || source.is_half
                || source.is_replaced_late
                || !source.knowsAllNames())
            {
                found.deinit();
                return null;
            }
            const brings_no_marker = source.marker.isUnseenByLoops();
            const copies_hidden = switch (star.form) { .CopiesHiddenNames => true, else => false, };
            const is_followed_unmarked = brings_no_marker && !copies_hidden && !star.redefinesNames();
            if (text.marker.known() != .Present && !is_followed_unmarked) {
                found.deinit();
                return null;
            }
            let mod_entries = createEntries(_.allocator, source)?;
            defer mod_entries.~init();
            const leaves_listed = switch (star.form) { .InLine info => info.leaves_listed_names, else => false, };
            let order: u32 = 0;
            for (entry of mod_entries.names.items) {
                const name = entry.name;
                if (leaves_listed) {
                    let is_left = false;
                    for (ln of text.names_left_by_stars.items) {
                        if (ln == name) { is_left = true; break; }
                    }
                    if (is_left) {
                        order += 1;
                        continue;
                    }
                }
                const is_marker_or_default = name == KNOWN_DEFAULT || name == KNOWN_ES_MODULE;
                if (copies_hidden && !entry.is_enumerable && !is_marker_or_default) {
                    found.deinit();
                    return null;
                }
                const is_hidden = binarySearchAtom(source.names_hidden_from_loops.items, name);
                let any_enum = false;
                for (c of source.creationsOf(name)) {
                    if (c.is_enumerable) { any_enum = true; break; }
                }
                if (is_hidden == entry.is_enumerable || (is_hidden && any_enum)) {
                    found.deinit();
                    return null;
                }
                const is_asked = entry.is_enumerable && !is_marker_or_default;
                let is_laid = false;
                if (is_asked) {
                    const gop = taken.getOrPut(name)?;
                    is_laid = !gop.found_existing;
                }
                if (is_asked && !is_laid && some_redefines) {
                    found.deinit();
                    return null;
                }
                if (!is_laid) {
                    order += 1;
                    continue;
                }
                let src_has_readonly = false;
                for (c of source.creationsOf(name)) {
                    if (c.isReadOnly()) { src_has_readonly = true; break; }
                }
                if (entry.created_at == U32_MAX || src_has_readonly || read.contains(name)) {
                    found.deinit();
                    return null;
                }
                const own = text.creationsOf(name);
                const getter = text.aliasOf(name);
                if (star.redefinesNames() && (own.len > 0 || getter != null)) {
                    found.deinit();
                    return null;
                }
                if (own.len > 0 || getter != null) {
                    let is_there = false;
                    let is_late = false;
                    for (c of own) {
                        if (c.isInOrder() && c.end <= star.start) is_there = true;
                        if (!c.isInOrder()) is_late = true;
                    }
                    if (g := getter) {
                        if (g.start < star.start) is_there = true;
                        if (g.start > star.start) is_late = true;
                    }
                    if (is_there && !is_late) {
                        order += 1;
                        continue;
                    }
                    found.deinit();
                    return null;
                }
                found.append(Alias{
                    name: name,
                    target: AliasTarget{
                        Member: AliasMemberInfo{
                            module: star.module,
                            name: name,
                            needs_marker: false,
                            is_defined_in_front_of_load: false,
                        },
                    },
                    node: star.call,
                    value: .Unknown,
                    is_enumerable: true,
                    is_fixed: false,
                    returned: NONE_ID,
                    start: star.start,
                    returned_start: order,
                })?;
                order += 1;
            }
        }
        return found;
    }
    fn isHolderInErasedGetter(file: FileId, holder: ExprId): bool {
        const num_opt = _.index.find(ModuleRef{ File: file }); if (num_opt == null) return false; const num = num_opt.?;
        const text = &_.modules.items[num];
        if (!text.has_names) return false;
        for (h of text.holders_in_erased_getters.items) { if (h == holder) return true; }
        return false;
    }
    /// The calls that load the modules of stars and spreads, in order.
    fn findCallsRequiredByStars(): std.array_list.Managed(FileExprKey)! {
        let calls = std.array_list.Managed(FileExprKey).init(_.allocator);
        for (text of _.modules.items) {
            for (star of text.stars.items) {
                const req_opt = star.required(); if (req_opt == null) continue; const req = req_opt.?;
                let is_read_by_star = text.has_names;
                if (!is_read_by_star && star.helper() == null && text.onlyLoads(star)) {
                    if (src_num := _.index.find(star.module)) {
                        is_read_by_star = _.modules.items[src_num].listsNamesWithoutEffects();
                    }
                }
                if (is_read_by_star) {
                    calls.append(FileExprKey{ file: text.file, expr: req })?;
                }
            }
            if (text.has_names) {
                for (sp of text.spreads.items) {
                    calls.append(FileExprKey{ file: text.file, expr: sp.required })?;
                }
            }
        }
        std.mem.sort(FileExprKey, calls.items, empty_ctx, lessThanFileExprKey);
        return calls;
    }
    /// The modules that the literal which `module` exports spreads, where they bring it `name`.
    fn sourcesOfSpreadName(module: ModuleRef, name: Atom): std.array_list.Managed(ModuleRef)! {
        let out = std.array_list.Managed(ModuleRef).init(_.allocator);
        const num_opt = _.index.find(module); if (num_opt == null) return out; const num = num_opt.?;
        const text = &_.modules.items[num];
        if (!text.has_names) return out;
        for (sp of text.spreads.items) {
            if (sp.containsName(name)) { out.append(sp.module)?; }
        }
        return out;
    }
    fn forgetMarkersThatMayChange(*_, modules: ModuleSetView, taken: *const TakenObjects)! {
        let changed = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer changed.deinit();
        changed.appendSlice(taken.required.items)?;
        changed.appendSlice(taken.imported.items)?;
        for (def_mod of taken.defaults.items) {
            if (num := _.index.find(def_mod)) {
                if (_.modules.items[num].marker.known() != .Present) { changed.append(def_mod)?; }
            }
        }
        for (pair of taken.called.items) {
            if (num := _.index.find(pair.module)) {
                if (_.modules.items[num].mayLookAtThisUnder(pair.name)) { changed.append(pair.module)?; }
            }
        }
        for (text of _.modules.items) {
            const mref = text.module();
            for (cname of text.names_called.items) {
                if (text.mayLookAtThisUnder(cname)) { changed.append(mref)?; }
            }
        }
        // What was stored into a module may be spread into another.
        let spread_into = std.AutoHashMap(ModuleRef, std.array_list.Managed(ModuleRef)).init(_.allocator);
        defer {
            let it = spread_into.valueIterator();
            while (v := it.next()) { v.deinit(); }
            spread_into.deinit();
        }
        for (text of _.modules.items) {
            const taker = text.module();
            for (sp of text.spreads.items) {
                const gop = spread_into.getOrPut(sp.module)?;
                if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(ModuleRef).init(_.allocator); }
                gop.value_ptr.append(taker)?;
            }
        }
        if (spread_into.count() > 0) {
            let known = std.AutoHashMap(ModuleRef, void).init(_.allocator);
            defer known.deinit();
            for (m of changed.items) {
                known.put(m, {})?;
            }
            let next: usize = 0;
            while (next < changed.items.len) : (next += 1) {
                const source = changed.items[next];
                if (takers := spread_into.get(source)) {
                    for (taker of takers.items) {
                        const gop = known.getOrPut(taker)?;
                        if (!gop.found_existing) { changed.append(taker)?; }
                    }
                }
            }
        }
        let is_listed = std.AutoHashMap(ModuleRef, void).init(_.allocator);
        defer is_listed.deinit();
        for (orig of changed.items) {
            const pair_mods: [2]ModuleRef = [ orig, modules.moduleBehind(orig) ];
            for (m of pair_mods) {
                if (num := _.index.find(m)) {
                    const text = &_.modules.items[num];
                    if (!text.marker.mayChange()) continue;
                    text.marker = .Unknown;
                }
                const gop = is_listed.getOrPut(m)?;
                if (!gop.found_existing) { _.stored_markers.append(m)?; }
            }
        }
        if (taken.reaches_module_objects) {
            for (*text of _.modules.items) {
                if (!text.marker.isFixed()) { text.marker = .Unknown; }
            }
        }
    }
    fn marker(module: ModuleRef): KnownMarker? {
        const num_opt = _.index.find(module); if (num_opt == null) return null; const num = num_opt.?;
        return _.modules.items[num].marker.known();
    }
    fn markersStoredFromOutside(): std.array_list.Managed(ModuleRef)! {
        let out = std.array_list.Managed(ModuleRef).init(_.allocator);
        out.appendSlice(_.stored_markers.items)?;
        return out;
    }
    fn entries(): std.array_list.Managed(ModuleEntries)! {
        let out = std.array_list.Managed(ModuleEntries).init(_.allocator);
        errdefer {
            for (*e of out.items) { e.~init(); }
            out.deinit();
        }
        for (m of _.modules.items) { out.append(createEntries(_.allocator, &m)?)?; }
        return out;
    }
    fn mayEndWithout(module: ModuleRef, name: Atom): bool {
        const num_opt = _.index.find(module); if (num_opt == null) return false; const num = num_opt.?;
        const text = &_.modules.items[num];
        return text.is_half || !text.has_names || !text.isAlwaysFoundByStatements(name);
    }
    fn namesReadByOwnText(): std.array_list.Managed(ModuleAtomPair)! {
        let out = std.array_list.Managed(ModuleAtomPair).init(_.allocator);
        for (text of _.modules.items) {
            if (!text.has_names) continue;
            const mref = text.module();
            for (name of text.names_read.items) {
                out.append(ModuleAtomPair{ module: mref, name: name })?;
            }
        }
        return out;
    }
}

pub fn scanCommonJsModules(allocator: std.mem.Allocator, input: *const CommonJsInput): CommonJsTexts! {
    const bind = input.bind;
    const modules = input.modules;
    let is_entry_point = std.array_list.Managed(bool).init(allocator);
    defer is_entry_point.deinit();
    is_entry_point.appendNTimes(false, bind.module_count)?;
    for (ep of bind.entry_points) {
        if (ep < is_entry_point.items.len) { is_entry_point.items[ep] = true; }
    }
    let commonjs_file_may_be_main = false;
    for (ep of bind.entry_points) {
        if (modules.interop(ModuleRef{ File: ep }).kind == .CommonJs) {
            commonjs_file_may_be_main = true;
            break;
        }
    }
    if (!commonjs_file_may_be_main) {
        for (file of modules.compiled_files) {
            if (b := bind.builtinsOf(file)) {
                if (b.may_store_path_of_main_module) {
                    commonjs_file_may_be_main = true;
                    break;
                }
            }
        }
    }
    let exports_are_changed_from_outside = false;
    for (file of modules.compiled_files) {
        if (bind.sourceKind(file) == .Program
            && !bind.isLibraryFile(file)
            && changesExportsOfOtherModules(bind, file))
        {
            exports_are_changed_from_outside = true;
            break;
        }
    }
    let is_any_module_object_reached = false;
    let texts = CommonJsTexts{
        allocator: allocator,
        modules: std.array_list.Managed(ModuleText).init(allocator),
        index: ModuleIndex.init(allocator),
        stored_markers: std.array_list.Managed(ModuleRef).init(allocator),
    };
    errdefer texts.~init();
    texts.index.files.appendNTimes(U32_MAX, bind.module_count)?;
    for (file of modules.compiled_files) {
        const text_opt = Text.initForFile(bind, file); if (text_opt == null) continue; const text = text_opt.?;
        if (bind.sourceKind(file) == .Program
            && !bind.isLibraryFile(file)
            && reachesModuleObjects(&text, commonjs_file_may_be_main))
        {
            is_any_module_object_reached = true;
        }
        const scan = input.scans.of(file);
        const all_inner = modules.wrapped.ofFile(file);
        let cjs_inner = std.array_list.Managed(InnerModule).init(allocator);
        defer cjs_inner.deinit();
        for (im of all_inner) {
            if (im.kind == .CommonJs) { cjs_inner.append(im)?; }
        }
        let inner_texts = std.array_list.Managed(ModuleText).init(allocator);
        errdefer {
            for (*m of inner_texts.items) { m.~init(); }
            inner_texts.deinit();
        }
        if (cjs_inner.items.len > 0) {
            let summaries = bind.summarize_inner_fn(bind.ctx, file, cjs_inner.items, allocator);
            defer {
                for (*s of summaries.items) { s.~init(); }
                summaries.deinit();
            }
            inner_texts.deinit();
            inner_texts = scanTextsOfInnerModules(
                allocator,
                &text,
                scan.sites,
                cjs_inner.items,
                summaries.items,
                modules.wrapped,
                input,
            )?;
        }
        const mref = ModuleRef{ File: file };
        const interop = modules.interop(mref);
        if (interop.kind == .CommonJs
            && bind.sourceKind(file) == .Program
            && !bind.isLibraryFile(file))
        {
            let summary = if (exports_are_changed_from_outside)
                ExportsSummary.ofUnknownText(allocator)
            else
                bind.summarize_file_fn(bind.ctx, file, allocator);
            defer summary.~init();
            const is_half = input.isHalf(mref);
            const is_ep = if (file < is_entry_point.items.len) is_entry_point.items[file] else false;
            let own_text = scanOwnText(
                allocator,
                &text,
                scan.sites,
                &summary,
                modules.wrapped,
                is_half,
                is_ep,
                modules.mayBeReevaluated(file),
            )?;
            own_text.is_marker_ignored_by_imports = interop.export_rule == .CommonJsIgnoringAnnotation;
            own_text.runs_in_place = bind.runs_in_place;
            const number: u32 = @intCast(texts.modules.items.len);
            if (file < texts.index.files.items.len) { texts.index.files.items[file] = number; }
            texts.modules.append(own_text)?;
        }
        for (it_mod of inner_texts.items) {
            const number: u32 = @intCast(texts.modules.items.len);
            if (cb := it_mod.inner) {
                texts.index.inner_modules.append(InnerIndexEntry{
                    key: InnerModuleKey{ file: file, callback: cb },
                    number: number,
                })?;
            }
            texts.modules.append(it_mod)?;
        }
        inner_texts.deinit();
    }
    if (is_any_module_object_reached) {
        for (*mt of texts.modules.items) { mt.first_exports_are_unread = false; }
    }
    std.mem.sort(InnerIndexEntry, texts.index.inner_modules.items, empty_ctx, lessThanInnerIndexEntry);
    texts.holdAliasesToMarkers();
    texts.holdStarsToHelpers(bind)?;
    texts.expandStars()?;
    let required_by_stars = texts.findCallsRequiredByStars()?;
    defer required_by_stars.deinit();
    let all_taken = TakenObjects.init(allocator);
    defer all_taken.~init();
    for (file of modules.compiled_files) {
        if (bind.sourceKind(file) != .Program || bind.isLibraryFile(file)) continue;
        const text_opt = Text.initForFile(bind, file); if (text_opt == null) continue; const text = text_opt.?;
        const scan = input.scans.of(file);
        let taken = findTakenObjects(
            allocator,
            &text,
            scan,
            commonjs_file_may_be_main,
            &texts,
            modules,
            required_by_stars.items,
        )?;
        defer taken.~init();
        all_taken.required.appendSlice(taken.required.items)?;
        all_taken.imported.appendSlice(taken.imported.items)?;
        all_taken.defaults.appendSlice(taken.defaults.items)?;
        all_taken.called.appendSlice(taken.called.items)?;
        if (taken.reaches_module_objects) { all_taken.reaches_module_objects = true; }
    }
    texts.forgetMarkersThatMayChange(modules, &all_taken)?;
    return texts;
}

pub struct RankedNameEntry  { start: u32, tie: u32, entry: NameEntry, }

fn lessThanRankedNameEntry(ctx: void, a: RankedNameEntry, b: RankedNameEntry): bool {
    * = ctx;
    if (a.start != b.start) return a.start < b.start;
    return a.tie < b.tie;
}

fn createEntries(allocator: std.mem.Allocator, text: *const ModuleText): ModuleEntries! {
    let ranked = std.array_list.Managed(RankedNameEntry).init(allocator);
    defer ranked.deinit();
    for (creation of text.creations.items) {
        const created_at: u32 = if (creation.isInOrder()) creation.end else U32_MAX;
        if (ranked.items.len > 0 && ranked.items[ranked.items.len - 1].entry.name == creation.name) {
            const last = &ranked.items[ranked.items.len - 1];
            if (created_at < last.entry.created_at) { last.entry.created_at = created_at; }
        } else {
            ranked.append(RankedNameEntry{
                start: creation.start,
                tie: creation.start + creation.order,
                entry: NameEntry{
                    name: creation.name,
                    getter: null,
                    created_at: created_at,
                    is_enumerable: creation.is_enumerable,
                },
            })?;
        }
    }
    for (al of text.aliases.items) {
        ranked.append(RankedNameEntry{
            start: al.start,
            tie: al.returned_start,
            entry: NameEntry{
                name: al.name,
                getter: al.target,
                created_at: al.start,
                is_enumerable: al.is_enumerable,
            },
        })?;
    }
    std.mem.sort(RankedNameEntry, ranked.items, empty_ctx, lessThanRankedNameEntry);
    let names = std.array_list.Managed(NameEntry).init(allocator);
    errdefer names.deinit();
    for (r of ranked.items) { names.append(r.entry)?; }
    const marker_out: KnownMarker? = if (text.is_marker_ignored_by_imports) .Absent else text.marker.known();
    return ModuleEntries{
        module: text.module(),
        has_names: text.has_names,
        knows_all_names: text.knowsAllNames(),
        lists_only_enumerable_names: text.listsOnlyEnumerableNames(),
        runs_in_place: text.runs_in_place,
        is_half: text.is_half,
        is_replaced_late: text.is_replaced_late,
        exports_ordinary_object: text.exports_ordinary_object,
        exports_function: text.exports_function,
        exports_ignore_this: text.exports_ignore_this,
        marker: marker_out,
        names: names,
    };
}

// ---------------------------------------------------------------------------
// CommonJsExports: Final Resolved Export Graph & Query API
// ---------------------------------------------------------------------------

pub union(enum) Target {
    Name: ModuleAtomPair,
    Binding: Sym,
    Nothing: void,
    fn eql(other: Target): bool  { return std.meta.eql(_, other); }
}

pub union(enum) ForwardedName  { Export: ModuleAtomPair, Binding: Sym, }

pub struct FacadeDriver {
    ctx: *!?,
    decide_behind_fn: *const fn (*!?, *const CommonJsExports, ModuleRef): void,
    see_namespace_fn: *const fn (*!?, *const CommonJsExports, FileId): void,
}

pub struct CommonJsExports {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(ModuleText),
    index: ModuleIndex,
    accesses_of_inner_modules: std.array_list.Managed(FileExprIndexEntry),
    statements_of_inner_modules: std.array_list.Managed(FileStmtIndexEntry),
    stars_of_inner_modules: std.array_list.Managed(FileExprIndexEntry),
    has_object: std.array_list.Managed(bool),
    dependents: std.array_list.Managed(std.array_list.Managed(ModuleRef)),
    name_sources: std.array_list.Managed(std.array_list.Managed(ModuleRef)),
    /// The sources whose objects the code of a module reads. A getter that returns a member reads that name alone.
    object_sources: std.array_list.Managed(std.array_list.Managed(ModuleRef)),
    ids: std.AutoHashMap(ModuleAtomKey, SyntheticExportId),
    names_by_id: std.array_list.Managed(ModuleAtomPair?),
    targets: std.AutoHashMap(ModuleAtomKey, Target),
    copied_names: std.AutoHashMap(ModuleAtomKey, bool),
    stored_by_other_files: std.AutoHashMap(ModuleAtomKey, bool),
    exported_bindings: std.array_list.Managed(Sym),
    /// The fixed getters that members read off an object, with the getters behind them.
    read_getters: std.AutoHashMap(ModuleAtomKey, FixedGetter),
    holders_in_getters: std.array_list.Managed(SymNumberEntry),
    facade_driver: FacadeDriver?,
    static fn initEmpty(allocator: std.mem.Allocator): CommonJsExports {
        return CommonJsExports{
            allocator: allocator,
            modules: std.array_list.Managed(ModuleText).init(allocator),
            index: ModuleIndex.init(allocator),
            accesses_of_inner_modules: std.array_list.Managed(FileExprIndexEntry).init(allocator),
            statements_of_inner_modules: std.array_list.Managed(FileStmtIndexEntry).init(allocator),
            stars_of_inner_modules: std.array_list.Managed(FileExprIndexEntry).init(allocator),
            has_object: std.array_list.Managed(bool).init(allocator),
            dependents: std.array_list.Managed(std.array_list.Managed(ModuleRef)).init(allocator),
            name_sources: std.array_list.Managed(std.array_list.Managed(ModuleRef)).init(allocator),
            object_sources: std.array_list.Managed(std.array_list.Managed(ModuleRef)).init(allocator),
            ids: std.AutoHashMap(ModuleAtomKey, SyntheticExportId).init(allocator),
            names_by_id: std.array_list.Managed(ModuleAtomPair?).init(allocator),
            targets: std.AutoHashMap(ModuleAtomKey, Target).init(allocator),
            copied_names: std.AutoHashMap(ModuleAtomKey, bool).init(allocator),
            stored_by_other_files: std.AutoHashMap(ModuleAtomKey, bool).init(allocator),
            exported_bindings: std.array_list.Managed(Sym).init(allocator),
            read_getters: std.AutoHashMap(ModuleAtomKey, FixedGetter).init(allocator),
            holders_in_getters: std.array_list.Managed(SymNumberEntry).init(allocator),
            facade_driver: null,
        };
    }
    ~init() {
        for (*m of _.modules.items) { m.~init(); }
        _.modules.deinit();
        _.index.~init();
        _.accesses_of_inner_modules.deinit();
        _.statements_of_inner_modules.deinit();
        _.stars_of_inner_modules.deinit();
        _.has_object.deinit();
        for (*d of _.dependents.items) { d.deinit(); }
        _.dependents.deinit();
        for (*ns of _.name_sources.items) { ns.deinit(); }
        _.name_sources.deinit();
        for (*os of _.object_sources.items) { os.deinit(); }
        _.object_sources.deinit();
        _.ids.deinit();
        _.names_by_id.deinit();
        _.targets.deinit();
        _.copied_names.deinit();
        _.stored_by_other_files.deinit();
        _.exported_bindings.deinit();
        _.read_getters.deinit();
        _.holders_in_getters.deinit();
    }
    static fn finish(
        allocator: std.mem.Allocator,
        input: *const CommonJsInput,
        texts: *CommonJsTexts,
        tables: ExportTablesView,
        imports: []const FileImportsView,
        synthetic: []const SyntheticExportEntry,
        facade_driver: FacadeDriver?,
    ): CommonJsExports! {
        let exports = CommonJsExports.initEmpty(allocator);
        errdefer exports.~init();
        exports.facade_driver = facade_driver;
        const mod_len = texts.modules.items.len;
        exports.has_object.appendNTimes(false, mod_len)?;
        let mi: usize = 0;
        while (mi < mod_len) : (mi += 1) {
            exports.dependents.append(std.array_list.Managed(ModuleRef).init(allocator))?;
            exports.name_sources.append(std.array_list.Managed(ModuleRef).init(allocator))?;
            exports.object_sources.append(std.array_list.Managed(ModuleRef).init(allocator))?;
        }
        // Transfer index ownership from texts
        exports.index.~init();
        exports.index = texts.index;
        texts.index = ModuleIndex.init(allocator);
        for (entry of synthetic) {
            const key = ModuleAtomKey{ module: entry.module, name: entry.name };
            const is_own = exports.numberOf(entry.module) != null;
            if (is_own) {
                exports.names_by_id.append(ModuleAtomPair{ module: entry.module, name: entry.name })?;
                exports.ids.put(key, entry.id)?;
            } else {
                exports.names_by_id.append(null)?;
            }
        }
        let looked_at = std.array_list.Managed(ModuleRef).init(allocator);
        defer looked_at.deinit();
        looked_at.appendSlice(texts.stored_markers.items)?;
        let number: usize = 0;
        while (number < texts.modules.items.len) : (number += 1) {
            const text = &texts.modules.items[number];
            const bound_ok = exports.bindNamesOfModule(tables, number, text)?;
            if (!bound_ok) { looked_at.append(text.module())?; }
            if (text.inner != null) {
                const file = text.file;
                const num_u32: u32 = @intCast(number);
                for (acc of text.own_accesses.items) {
                    exports.accesses_of_inner_modules.append(FileExprIndexEntry{
                        key: FileExprKey{ file: file, expr: acc.node },
                        number: num_u32,
                    })?;
                }
                for (stmt of text.erased.items) {
                    exports.statements_of_inner_modules.append(FileStmtIndexEntry{
                        key: FileStmtKey{ file: file, stmt: stmt },
                        number: num_u32,
                    })?;
                }
                if (ev := text.evaluated_at_store) {
                    exports.statements_of_inner_modules.append(FileStmtIndexEntry{
                        key: FileStmtKey{ file: file, stmt: ev },
                        number: num_u32,
                    })?;
                }
                for (st of text.stars.items) {
                    exports.stars_of_inner_modules.append(FileExprIndexEntry{
                        key: FileExprKey{ file: file, expr: st.call },
                        number: num_u32,
                    })?;
                }
            }
        }
        std.mem.sort(FileExprIndexEntry, exports.accesses_of_inner_modules.items, empty_ctx, lessThanFileExprIndexEntry);
        std.mem.sort(FileStmtIndexEntry, exports.statements_of_inner_modules.items, empty_ctx, lessThanFileStmtIndexEntry);
        std.mem.sort(FileExprIndexEntry, exports.stars_of_inner_modules.items, empty_ctx, lessThanFileExprIndexEntry);
        // Transfer modules ownership from texts
        exports.modules.deinit();
        exports.modules = texts.modules;
        texts.modules = std.array_list.Managed(ModuleText).init(allocator);
        std.mem.sort(Sym, exports.exported_bindings.items, empty_ctx, lessThanSym);
        dedupSym(*exports.exported_bindings);
        for (m of looked_at.items) { exports.lookAt(m)?; }
        exports.addStoresOfOtherFiles(input, imports)?;
        exports.lookAtModulesWhoseGettersReadCopies()?;
        exports.lookAtModulesThatCallThroughTheirObject()?;
        exports.lookAtModulesWhoseObjectImportersSee(input, tables, imports)?;
        exports.collectReadGetters(imports)?;
        return exports;
    }
    fn collectReadGetters(*_, imports: []const FileImportsView)! {
        let any_fixed = false;
        for (m of _.modules.items) {
            if (m.fixed_getters.items.len > 0) {
                any_fixed = true;
                break;
            }
        }
        if (!any_fixed) return;
        let pending = std.array_list.Managed(ModuleAtomPair).init(_.allocator);
        defer pending.deinit();
        for (file_imports of imports) {
            for (mem of file_imports.members) {
                if (mem.accessed.request_kind != .Require) continue;
                if (num := _.numberOf(mem.accessed.module)) {
                    if (_.modules.items[num].fixedGetterOf(mem.accessed.name) != null) {
                        pending.append(ModuleAtomPair{
                            module: mem.accessed.module,
                            name: mem.accessed.name,
                        })?;
                    }
                }
            }
        }
        while (pending.items.len > 0) {
            const pair = pending.items[pending.items.len - 1];
            pending.items.len -= 1;
            const num_opt = _.numberOf(pair.module); if (num_opt == null) continue; const num = num_opt.?;
            const getter_opt = _.modules.items[num].fixedGetterOf(pair.name); if (getter_opt == null) continue; const getter = getter_opt.?;
            const key = ModuleAtomKey{ module: pair.module, name: pair.name };
            const gop = _.read_getters.getOrPut(key)?;
            if (gop.found_existing) continue;
            gop.value_ptr.* = getter;
            const text = &_.modules.items[num];
            switch (getter.target) {
                .Binding sym => {
                    if (!text.has_names) { _.exported_bindings.append(sym)?; }
                },
                .Member m => {
                    pending.append(ModuleAtomPair{ module: m.module, name: m.name })?;
                    _.holders_in_getters.append(SymNumberEntry{
                        sym: Sym{ file: text.file, id: m.holder },
                        number: @intCast(num),
                    })?;
                },
            }
        }
        std.mem.sort(Sym, _.exported_bindings.items, empty_ctx, lessThanSym);
        dedupSym(*_.exported_bindings);
        std.mem.sort(SymNumberEntry, _.holders_in_getters.items, empty_ctx, lessThanSymNumberEntry);
        dedupSymNumber(*_.holders_in_getters);
    }
    fn readGetter(module: ModuleRef, name: Atom): FixedGetter? {
        return _.read_getters.get(ModuleAtomKey{ module: module, name: name });
    }
    fn moduleCount(): usize  { return _.modules.items.len; }
    fn addNameSource(*_, number: usize, taker: ModuleRef, source: ModuleRef)! {
        for (existing of _.name_sources.items[number].items) { if (existing.eql(source)) return; }
        _.name_sources.items[number].append(source)?;
        if (src_num := _.numberOf(source)) { _.dependents.items[src_num].append(taker)?; }
    }
    fn bindNamesOfModule(*_, tables: ExportTablesView, number: usize, text: *const ModuleText,): bool! {
        const module = text.module();
        let is_bound = true;
        if (text.has_names) {
            for (star of text.stars.items) {
                if (h := star.helper()) {
                    if (lib_num := _.numberOf(h.module)) { _.dependents.items[lib_num].append(module)?; }
                }
                _.addNameSource(number, module, star.module)?;
                _.object_sources.items[number].append(star.module)?;
            }
            for (spread of text.spreads.items) {
                _.addNameSource(number, module, spread.module)?;
                _.object_sources.items[number].append(spread.module)?;
            }
        }
        for (al of text.aliases.items) {
            switch (al.target) {
                .Member m => {
                    _.addNameSource(number, module, m.module)?;
                    if (m.needs_marker) { _.object_sources.items[number].append(m.module)?; }
                },
                .Binding => {},
            }
            const resolved = tables.resolveRequired(module, al.name);
            const target: Target = switch (resolved.resolution) {
                .Synthetic s => Target{ Name: s },
                .Variable sym => Target{ Binding: sym },
                .Other => .Nothing,
            };
            const self_target = Target{ Name: ModuleAtomPair{ module: module, name: al.name } };
            if (target.eql(self_target)) {
                is_bound = false;
                continue;
            }
            const key = ModuleAtomKey{ module: module, name: al.name };
            _.targets.put(key, target)?;
            switch (target) {
                .Name owner => {
                    _.addNameSource(number, module, owner.module)?;
                },
                .Binding sym => {
                    _.exported_bindings.append(sym)?;
                },
                .Nothing => {},
            }
            if (tables.isCopied(module, al.name)) {
                const is_copy_of_name = tables.isCopyOfName(module, al.name);
                _.copied_names.put(key, is_copy_of_name)?;
            }
        }
        return is_bound;
    }
    fn addStoresOfOtherFiles(*_, input: *const CommonJsInput, imports: []const FileImportsView,)! {
        let looked_at = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer looked_at.deinit();
        const count = @min(input.modules.compiled_files.len, imports.len);
        let fi: usize = 0;
        while (fi < count) : (fi += 1) {
            const file = input.modules.compiled_files[fi];
            const file_imports = imports[fi];
            const bound = input.bind.boundOf(file);
            let text_loaded = false;
            let text_opt: Text? = null;
            for (mem of file_imports.members) {
                const syn = switch (mem.binding) { .Synthetic s => s, .Other => continue, };
                const own_num_opt = _.numberOf(syn.module); if (own_num_opt == null) continue; const own_num = own_num_opt.?;
                const outermost = bound.findOutermostTypeAssertion(mem.member);
                if (bound.getAssignmentTarget(outermost) == null) continue;
                if (!mem.accessed.module.eql(syn.module)) { looked_at.append(mem.accessed.module)?; }
                let has_readonly = false;
                for (c of _.modules.items[own_num].creationsOf(syn.name)) {
                    if (c.isReadOnly()) {
                        has_readonly = true;
                        break;
                    }
                }
                if (has_readonly) { looked_at.append(syn.module)?; }
                if (!text_loaded) {
                    text_opt = Text.initForFile(input.bind, file);
                    text_loaded = true;
                }
                let ignores_this = false;
                if (t := text_opt) {
                    if (assign := t.findAssignment(mem.member)) {
                        ignores_this = t.classifyValue(assign.value_expr, 0) != .Unknown;
                    }
                }
                const key = ModuleAtomKey{ module: syn.module, name: syn.name };
                const gop = _.stored_by_other_files.getOrPut(key)?;
                if (!gop.found_existing) { gop.value_ptr.* = ignores_this; } else {
                    gop.value_ptr.* = gop.value_ptr.* && ignores_this;
                }
            }
        }
        for (text of _.modules.items) {
            let any_replaced = false;
            for (st of text.stars.items) {
                if (h := st.helper()) {
                    if (_.stored_by_other_files.contains(ModuleAtomKey{ module: h.module, name: h.name })) {
                        any_replaced = true;
                        break;
                    }
                }
            }
            if (any_replaced) { looked_at.append(text.module())?; }
        }
        for (m of looked_at.items) { _.lookAt(m)?; }
    }
    fn isReadOffAnotherKindOfModule(module_in: ModuleRef, name_in: Atom): bool {
        let module = module_in;
        let name = name_in;
        let step: usize = 0;
        while (step <= _.modules.items.len) : (step += 1) {
            const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
            const al_opt = _.modules.items[num].aliasOf(name); if (al_opt == null) return false; const al = al_opt.?;
            switch (al.target) {
                .Member m => {
                    if (_.numberOf(m.module) == null) return true;
                    module = m.module;
                    name = m.name;
                },
                .Binding => return false,
            }
        }
        return true;
    }
    fn hasGetterForUnknownName(text: *const ModuleText): bool {
        for (al of text.aliases.items) {
            if (al.is_enumerable && _.readsUnknownName(al.target)) { return true; }
        }
        return false;
    }
    fn readsUnknownName(target_in: AliasTarget): bool {
        let target = target_in;
        let step: usize = 0;
        while (step <= _.modules.items.len) : (step += 1) {
            switch (target) {
                .Member m => {
                    const num_opt = _.numberOf(m.module); if (num_opt == null) return false; const num = num_opt.?;
                    const text = &_.modules.items[num];
                    if (!text.has_names) return true;
                    const al_opt = text.aliasOf(m.name); if (al_opt == null) return false; const al = al_opt.?;
                    target = al.target;
                },
                .Binding => return false,
            }
        }
        return true;
    }
    fn lookAtModulesWhoseGettersReadCopies(*_)! {
        let mods = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer mods.deinit();
        let it = _.targets.iterator();
        while (entry := it.next()) {
            const key = entry.key_ptr.*;
            const target = entry.value_ptr.*;
            switch (target) {
                .Name owner => {
                    if (!_.isImportBoundToVariable(owner.module, owner.name)
                        && _.isReadOffAnotherKindOfModule(key.module, key.name))
                    {
                        mods.append(key.module)?;
                    }
                },
                .Binding, .Nothing => {},
            }
        }
        for (m of mods.items) { _.lookAt(m)?; }
    }
    fn lookAtModulesThatCallThroughTheirObject(*_)! {
        let mods = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer mods.deinit();
        for (text of _.modules.items) {
            if (!text.has_names) continue;
            const mref = text.module();
            for (cname of text.names_called.items) {
                if (!_.ignoresThis(mref, cname)) {
                    mods.append(mref)?;
                    break;
                }
            }
        }
        for (m of mods.items) { _.lookAt(m)?; }
    }
    fn hasDefaultOfItsOwn(module: ModuleRef): bool {
        if (_.markerForImports(module) != .Present) return false;
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        return _.modules.items[num].alwaysLists(KNOWN_DEFAULT);
    }
    fn isHalfWhen(input: *const CommonJsInput, module: ModuleRef, linked: ModuleRef): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        return _.modules.items[num].is_half && input.isHalfAtLink(linked);
    }
    fn lookAtModulesWhoseObjectImportersSee(
        *_,
        input: *const CommonJsInput,
        tables: ExportTablesView,
        imports: []const FileImportsView,
    )! {
        let mods = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer mods.deinit();
        let asked_for_default = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer asked_for_default.deinit();
        for (file_imports of imports) {
            for (b of file_imports.bindings) {
                switch (b.binding) {
                    .Synthetic s => {
                        if (s.name == KNOWN_DEFAULT) { asked_for_default.append(s.module)?; }
                    },
                    .Other => {},
                }
            }
            for (mem of file_imports.members) {
                if (mem.accessed.request_kind != .Import) continue;
                switch (mem.binding) {
                    .Synthetic s => {
                        if (s.name == KNOWN_DEFAULT) {
                            asked_for_default.append(s.module)?;
                            asked_for_default.append(mem.accessed.module)?;
                        }
                        if (_.isHalfWhen(input, s.module, s.module)
                            || _.isHalfWhen(input, s.module, mem.accessed.module))
                        {
                            mods.append(s.module)?;
                        }
                    },
                    .Other => {},
                }
            }
            for (jsx of file_imports.jsx) {
                if (exp := jsx.exporter) {
                    switch (jsx.binding) {
                        .Synthetic s => {
                            if (s.name == KNOWN_DEFAULT) {
                                asked_for_default.append(s.module)?;
                                asked_for_default.append(exp)?;
                            }
                            if (_.isHalfWhen(input, s.module, s.module)
                                || _.isHalfWhen(input, s.module, exp))
                            {
                                mods.append(s.module)?;
                            }
                        },
                        .Other => {},
                    }
                }
            }
        }
        for (file of input.modules.record_files) {
            for (entry of tables.names(file)) {
                switch (entry.resolved.resolution) {
                    .Synthetic s => {
                        if (s.name == KNOWN_DEFAULT) { asked_for_default.append(s.module)?; }
                    },
                    .Variable, .Other => {},
                }
            }
        }
        let seen = input.bind.collect_seen_namespaces_fn(input.bind.ctx, _.allocator);
        defer seen.deinit();
        for (sf of seen.items) {
            asked_for_default.append(ModuleRef{ File: sf })?;
        }
        for (m of asked_for_default.items) {
            if (!_.hasDefaultOfItsOwn(m) || _.isHalfWhen(input, m, m)) { mods.append(m)?; }
        }
        for (sf of seen.items) {
            const mref = ModuleRef{ File: sf };
            const knows_all = if (num := _.numberOf(mref)) _.modules.items[num].knowsAllNames() else false;
            if (!knows_all) { mods.append(mref)?; }
        }
        for (imported of tables.absent_commonjs_names) {
            const exporter = ModuleRef{ File: imported.exporter };
            if (owner := _.ownerOf(exporter, imported.name)) { mods.append(owner.module)?; } else {
                mods.append(exporter)?;
            }
        }
        for (imported of tables.dropped_commonjs_names) {
            const exporter = ModuleRef{ File: imported.exporter };
            if (owner := _.ownerOf(exporter, imported.name)) { mods.append(owner.module)?; } else {
                mods.append(exporter)?;
            }
        }
        for (m of mods.items) { _.lookAt(m)?; }
    }
    fn numberOf(module: ModuleRef): usize?  { return _.index.find(module); }
    fn lookAt(*_, module: ModuleRef)! {
        let pending = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer pending.deinit();
        let fallen = std.array_list.Managed(ModuleRef).init(_.allocator);
        defer fallen.deinit();
        pending.append(module)?;
        while (pending.items.len > 0) {
            const cur = pending.items[pending.items.len - 1];
            pending.items.len -= 1;
            const num_opt = _.numberOf(cur); if (num_opt == null) continue; const num = num_opt.?;
            if (_.has_object.items[num]) continue;
            _.has_object.items[num] = true;
            fallen.append(cur)?;
            pending.appendSlice(_.dependents.items[num].items)?;
            pending.appendSlice(_.object_sources.items[num].items)?;
        }
        if (fallen.items.len == 0) return;
        if (driver := _.facade_driver) {
            for (m of fallen.items) { driver.decide_behind_fn(driver.ctx, _, m); }
        }
    }
    fn callThroughNamespace(*_, module: ModuleRef, name: Atom)! {
        const is_stored_by_name = _.hasNames(module)
            && (name != KNOWN_DEFAULT || _.hasDefaultOfItsOwn(module));
        if (!is_stored_by_name || !_.ignoresThis(module, name)) { _.seeNamespace(module)?; }
    }
    fn seeNamespace(*_, module: ModuleRef)! {
        let file: FileId = undefined;
        switch (module) {
            .File f => { file = f; },
            else => { return; },
        }
        if (_.numberOf(module) == null) return;
        _.lookAt(module)?;
        if (driver := _.facade_driver) { driver.see_namespace_fn(driver.ctx, _, file); }
    }
    fn shape(module: ModuleRef): Shape {
        const num_opt = _.numberOf(module); if (num_opt == null) return .AsToday; const num = num_opt.?;
        return if (_.keepsNames(num)) .Names else .Value;
    }
    /// The value that the body of `module` stores as its exports.
    fn replacingValue(module: ModuleRef): ExprId? {
        const num_opt = _.numberOf(module); if (num_opt == null) return null; const num = num_opt.?;
        return _.modules.items[num].replaced_by;
    }
    fn hasNames(module: ModuleRef): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        return _.keepsNames(num);
    }
    fn keepsNames(number: usize): bool  { return _.modules.items[number].has_names && !_.has_object.items[number]; }
    fn nameSources(module: ModuleRef): []const ModuleRef {
        const num_opt = _.numberOf(module); if (num_opt == null) return EMPTY_MODULE_REFS[0..0]; const num = num_opt.?;
        return _.name_sources.items[num].items;
    }
    fn objectSources(module: ModuleRef): []const ModuleRef {
        const num_opt = _.numberOf(module); if (num_opt == null) return EMPTY_MODULE_REFS[0..0]; const num = num_opt.?;
        return _.object_sources.items[num].items;
    }
    fn namesBoundElsewhere(): std.array_list.Managed(ModuleMemberPair)! {
        let out = std.array_list.Managed(ModuleMemberPair).init(_.allocator);
        for (text of _.modules.items) {
            const module = text.module();
            for (al of text.aliases.items) {
                const key = ModuleAtomKey{ module: module, name: al.name };
                let imported: Target = _.importedTarget(module, al.name);
                if (copied := _.copied_names.get(key)) {
                    if (copied) {
                        if (t := _.targets.get(key)) { imported = t; }
                    }
                }
                const read_off_opt = _.targets.get(key);
                let second_target: Target? = null;
                if (ro := read_off_opt) {
                    if (!ro.eql(imported)) { second_target = ro; }
                }
                const targets_arr: [2]Target? = [ imported, second_target ];
                for (t_opt of targets_arr) {
                    const target_opt = t_opt; if (target_opt == null) continue; const target = target_opt.?;
                    switch (target) {
                        .Name owner => {
                            if (owner.module.eql(module)) continue;
                            const id_opt = _.ids.get(ModuleAtomKey{ module: owner.module, name: owner.name }); if (id_opt == null) continue; const id = id_opt.?;
                            out.append(ModuleMemberPair{
                                module: module,
                                member: Member{ Variable: id },
                            })?;
                        },
                        .Binding sym => {
                            out.append(ModuleMemberPair{
                                module: module,
                                member: Member{ Binding: sym },
                            })?;
                        },
                        .Nothing => {},
                    }
                }
            }
        }
        return out;
    }
    fn importedTarget(module: ModuleRef, name: Atom): Target {
        const key = ModuleAtomKey{ module: module, name: name };
        if (target := _.targets.get(key)) {
            if (!_.copied_names.contains(key)) { return target; }
        }
        return Target{ Name: ModuleAtomPair{ module: module, name: name } };
    }
    fn ownerOf(module: ModuleRef, name: Atom): ModuleAtomPair? {
        if (_.numberOf(module) == null) return null;
        return switch (_.importedTarget(module, name)) { .Name owner => owner, .Binding, .Nothing => null, };
    }
    /// What `name` is where another module exports it, or where it is a variable of the module's own.
    fn findForwardedName(module: ModuleRef, name: Atom): ForwardedName? {
        const target_opt = _.targets.get(ModuleAtomKey{ module: module, name: name }); if (target_opt == null) return null; const target = target_opt.?;
        return switch (target) {
            .Name owner => {
                if (!owner.module.eql(module) || owner.name != name) {
                    return ForwardedName{ Export: owner };
                }
                return null;
            },
            .Binding sym => ForwardedName{ Binding: sym },
            .Nothing => null,
        };
    }
    fn memberNamed(module: ModuleRef, name: Atom): Member? {
        const num_opt = _.numberOf(module); if (num_opt == null) return null; const num = num_opt.?;
        if (!_.keepsNames(num)) return .OnObject;
        if (name == KNOWN_ES_MODULE) {
            if (m := _.modules.items[num].marker.known()) {
                if (m == .Absent) {
                    if (!_.stored_by_other_files.contains(ModuleAtomKey{ module: module, name: name })) {
                        return Member{ Marker: .Absent };
                    }
                } else {
                    return Member{ Marker: .Present };
                }
            }
        }
        const key = ModuleAtomKey{ module: module, name: name };
        const target = _.targets.get(key) ?? Target{ Name: ModuleAtomPair{ module: module, name: name } };
        return switch (target) {
            .Name owner => {
                const id_opt = _.ids.get(ModuleAtomKey{ module: owner.module, name: owner.name }); if (id_opt == null) return null; const id = id_opt.?;
                return Member{ Variable: id };
            },
            .Binding sym => Member{ Binding: sym },
            .Nothing => .Undefined,
        };
    }
    fn ownMember(file: FileId, access: ExprId): Member? {
        const num_opt = _.findModuleOfAccess(file, access); if (num_opt == null) return null; const num = num_opt.?;
        return _.ownMemberIn(num, access);
    }
    fn ownMemberIn(number: usize, access: ExprId): Member? {
        const entry_opt = _.findOwnAccessIn(number, access); if (entry_opt == null) return null; const entry = entry_opt.?;
        const text = &_.modules.items[number];
        if (!_.keepsNames(number)) return .OnObject;
        if (entry.kind == .StoreOfMarker) return Member{ Marker: .Present };
        if (entry.kind != .Read && text.aliasOf(entry.name) != null) return .Undefined;
        if (member := _.memberNamed(text.module(), entry.name)) { return member; }
        return .Undefined;
    }
    fn findModuleOfAccess(file: FileId, access: ExprId): usize? {
        if (_.accesses_of_inner_modules.items.len > 0) {
            if (num := findByFileExprKey(_.accesses_of_inner_modules.items, file, access)) { return num; }
        }
        return _.numberOf(ModuleRef{ File: file });
    }
    fn findOwnAccessIn(number: usize, access: ExprId): OwnAccess? {
        return findOwnAccessByNode(_.modules.items[number].own_accesses.items, access);
    }
    fn moduleOfStoreOfNothing(file: FileId, access: ExprId): ModuleRef? {
        const num_opt = _.findModuleOfAccess(file, access); if (num_opt == null) return null; const num = num_opt.?;
        const entry_opt = _.findOwnAccessIn(num, access); if (entry_opt == null) return null; const entry = entry_opt.?;
        if (entry.kind == .StoreOfNothing && _.keepsNames(num)) { return _.modules.items[num].module(); }
        return null;
    }
    fn nameOfVariable(variable: SyntheticExportId): ModuleAtomPair? {
        if (variable >= _.names_by_id.items.len) return null;
        return _.names_by_id.items[variable];
    }
    fn requiredMember(accessed: ModuleRef, variable: SyntheticExportId): Member {
        if (pair := _.nameOfVariable(variable)) {
            if (_.hasNames(accessed)) {
                if (behind := _.memberBehindGetter(pair.module, pair.name)) { return behind; }
                return Member{ Variable: variable };
            }
        }
        return .OnObject;
    }
    fn memberBehindGetter(module: ModuleRef, name: Atom): Member? {
        if (_.targets.contains(ModuleAtomKey{ module: module, name: name })) { return _.memberNamed(module, name); }
        return null;
    }
    /// The variable that the getter of `name` returns, also where the exports object of `module` is used as a whole.
    fn variableBehindGetter(module: ModuleRef, name: Atom): SyntheticExportId? {
        const target_opt = _.targets.get(ModuleAtomKey{ module: module, name: name }); if (target_opt == null) return null; const target = target_opt.?;
        return switch (target) {
            .Name owner => _.ids.get(ModuleAtomKey{ module: owner.module, name: owner.name }),
            .Binding, .Nothing => null,
        };
    }
    fn isLeftOutByCaptureOfExecutable(module: ModuleRef, name: Atom): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        const text = &_.modules.items[num];
        return !text.runs_in_place && binarySearchAtom(text.names_hidden_from_loops.items, name);
    }
    fn isGetterThatNoLoopSees(module: ModuleRef, name: Atom): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        const al_opt = _.modules.items[num].aliasOf(name); if (al_opt == null) return false; const al = al_opt.?;
        return !al.is_enumerable;
    }
    /// The call that loads the module of a star which only has to be loaded.
    fn findRequireOfStar(file: FileId, call: ExprId): ExprId? {
        let num_opt: usize? = null;
        if (_.stars_of_inner_modules.items.len > 0) {
            if (inner := findByFileExprKey(_.stars_of_inner_modules.items, file, call)) { num_opt = inner; }
        }
        if (num_opt == null) {
            num_opt = _.numberOf(ModuleRef{ File: file });
        }
        if (num_opt == null) return null; const num = num_opt.?;
        const text = &_.modules.items[num];
        for (star of text.stars.items) {
            if (star.call != call) continue;
            const req_opt = star.required(); if (req_opt == null) continue; const req = req_opt.?;
            let is_helper_kept = true;
            if (h := star.helper()) {
                is_helper_kept = _.hasNames(h.module)
                    && !_.stored_by_other_files.contains(ModuleAtomKey{ module: h.module, name: h.name });
            }
            if (!is_helper_kept) return null;
            let brings_unread = false;
            if (text.onlyLoads(star)) {
                if (src_num := _.numberOf(star.module)) {
                    brings_unread = _.modules.items[src_num].listsNamesWithoutEffects();
                }
            }
            if (_.keepsNames(num) || brings_unread) { return req; }
            return null;
        }
        return null;
    }
    /// `{ ...required }` in the literal that the body of `file` stores as its exports: the module and its names, in their order.
    fn findNamesOfSpread(file: FileId, required: ExprId): SpreadNamesResult? {
        const num_opt = _.numberOf(ModuleRef{ File: file }); if (num_opt == null) return null; const num = num_opt.?;
        if (!_.keepsNames(num)) return null;
        for (sp of _.modules.items[num].spreads.items) {
            if (sp.required == required) {
                return SpreadNamesResult{ module: sp.module, names: sp.names.items, }; } }
        return null;
    }
    /// `Object.assign(exports, ..)` whose names are kept.
    fn isAssignmentToExports(file: FileId, call: ExprId): bool {
        const num_opt = _.numberOf(ModuleRef{ File: file }); if (num_opt == null) return false; const num = num_opt.?;
        if (!_.keepsNames(num)) return false;
        for (a of _.modules.items[num].assignments.items) { if (a == call) return true; }
        return false;
    }
    /// The modules that the literal which `module` exports spreads, where they bring it `name`.
    fn sourcesOfSpreadName(module: ModuleRef, name: Atom): std.array_list.Managed(ModuleRef)! {
        let out = std.array_list.Managed(ModuleRef).init(_.allocator);
        const num_opt = _.numberOf(module); if (num_opt == null) return out; const num = num_opt.?;
        if (!_.keepsNames(num)) return out;
        for (sp of _.modules.items[num].spreads.items) {
            if (sp.containsName(name)) { out.append(sp.module)?; }
        }
        return out;
    }
    fn importedMember(variable: SyntheticExportId): Member {
        if (pair := _.nameOfVariable(variable)) {
            if (_.isImportBoundToVariable(pair.module, pair.name)) {
                if (behind := _.memberBehindGetter(pair.module, pair.name)) { return behind; }
                return Member{ Variable: variable };
            }
        }
        return Member{ Copy: variable };
    }
    fn isImportBoundToVariable(owner: ModuleRef, name: Atom): bool {
        return (name != KNOWN_DEFAULT || _.markerForImports(owner) == .Present)
            && _.settled(owner, name);
    }
    fn erased(file: FileId, statement: StmtId): bool {
        if (_.statements_of_inner_modules.items.len > 0) {
            if (num := findByFileStmtKey(_.statements_of_inner_modules.items, file, statement)) {
                return _.isErasedIn(num, statement);
            }
        }
        const num_opt = _.numberOf(ModuleRef{ File: file }); if (num_opt == null) return false; const num = num_opt.?;
        return _.isErasedIn(num, statement);
    }
    fn isErasedIn(number: usize, statement: StmtId): bool {
        return _.keepsNames(number) && binarySearchU32(_.modules.items[number].erased.items, statement);
    }
    fn isEvaluatedAtStore(file: FileId, statement: StmtId): bool {
        let num_opt: usize? = null;
        if (inner := findByFileStmtKey(_.statements_of_inner_modules.items, file, statement)) { num_opt = inner; } else {
            num_opt = _.numberOf(ModuleRef{ File: file });
        }
        if (num_opt == null) return false; const num = num_opt.?;
        return _.keepsNames(num) && _.modules.items[num].evaluated_at_store == statement;
    }
    fn isExportedBinding(file: FileId, symbol: SymbolId): bool {
        const binding = Sym{ file: file, id: symbol };
        if (binarySearchSym(_.exported_bindings.items, binding)) return true;
        if (num := findBySymNumber(_.holders_in_getters.items, binding)) { return !_.keepsNames(num); }
        return false;
    }
    fn settled(module: ModuleRef, name: Atom): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        const key = ModuleAtomKey{ module: module, name: name };
        if (_.copied_names.get(key) == true) {
            if (target := _.targets.get(key)) {
                switch (target) {
                    .Name owner => {
                        return _.hasNames(module) && _.settled(owner.module, owner.name);
                    },
                    .Binding, .Nothing => {},
                }
            }
        }
        const text = &_.modules.items[num];
        const creations = text.creationsOf(name);
        if (!_.hasNames(module)
            || text.is_half
            || _.targets.contains(key)
            || _.stored_by_other_files.contains(key))
        {
            return false;
        }
        let any_in_order = false;
        for (c of creations) {
            if (c.isInOrder()) any_in_order = true;
            if (c.position == .Late) return false;
        }
        return any_in_order;
    }
    fn ignoresThis(module_in: ModuleRef, name_in: Atom): bool {
        let module = module_in;
        let name = name_in;
        let step: usize = 0;
        while (step <= _.modules.items.len) : (step += 1) {
            const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
            const text = &_.modules.items[num];
            const key = ModuleAtomKey{ module: module, name: name };
            if (!text.has_names || _.stored_by_other_files.get(key) == false) { return false; }
            const al_opt = text.aliasOf(name);
            if (al := al_opt) {
                switch (al.target) {
                    .Binding => return al.value != .Unknown,
                    .Member => {},
                }
            }
            if (target := _.targets.get(key)) {
                switch (target) {
                    .Name owner => {
                        module = owner.module;
                        name = owner.name;
                        continue;
                    },
                    .Binding => return false,
                    .Nothing => return true,
                }
            }
            if (al_opt != null) return false;
            for (c of text.creationsOf(name)) { if (c.value == .Unknown) return false; }
            for (sp of text.spreads.items) {
                if (sp.containsName(name)) { if (!_.ignoresThis(sp.module, name)) return false; }
            }
            return true;
        }
        return false;
    }
    fn marker(module: ModuleRef): KnownMarker? {
        const num_opt = _.numberOf(module); if (num_opt == null) return null; const num = num_opt.?;
        const m_opt = _.modules.items[num].marker.known(); if (m_opt == null) return null; const m = m_opt.?;
        if (_.stored_by_other_files.contains(ModuleAtomKey{ module: module, name: KNOWN_ES_MODULE })) { return null; }
        return m;
    }
    fn markerForImports(module: ModuleRef): KnownMarker? {
        const num_opt = _.numberOf(module); if (num_opt == null) return null; const num = num_opt.?;
        if (_.modules.items[num].is_marker_ignored_by_imports) { return .Absent; }
        return _.marker(module);
    }
    fn needsWrappedBody(module: ModuleRef): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        return _.modules.items[num].needs_wrapped_body;
    }
    fn usesModuleObject(module: ModuleRef): bool {
        const num_opt = _.numberOf(module); if (num_opt == null) return false; const num = num_opt.?;
        return _.modules.items[num].uses_module_object;
    }
}
