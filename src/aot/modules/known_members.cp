// Source: bun-v1.5.0 src/aot/modules/known_members.rs | Eco: decouple

import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import graph_mod from "./graph.cp";
import interop_mod from "./interop.cp";

pub const NameClass = ir_gen.NameClass;
pub const FileId = load_proj.FileId;

pub const Atom = bindings_mod.Atom;
pub const SymbolId = bindings_mod.SymbolId;
pub const ExprId = bindings_mod.ExprId;
pub const StmtId = u32;
pub const EnumId = u32;
pub const EnumMemberId = u32;
pub const VarDeclId = u32;
pub const Sym = bindings_mod.Sym;
pub const ExportBinding = bindings_mod.ExportBinding;
pub const ImportBinding = bindings_mod.ImportBinding;

pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;

pub const FileRow = graph_mod.FileRow;
pub const StoredSiteAnswer = graph_mod.StoredSiteAnswer;
pub const ModuleGraph = graph_mod.ModuleGraph;
pub const RangeU32 = graph_mod.RangeU32;

pub const ImportPhase = interop_mod.ImportPhase;
pub const ModuleKind = interop_mod.ModuleKind;

pub const MAX_FOLDED_STRING_BYTES: usize = 65536;
pub const KNOWN_DEFAULT: u32 = 1;
pub const KNOWN_LENGTH: u32 = 2;
pub const KNOWN_PROTO: u32 = 3;
pub const EXPR_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: u32 = 0;

pub enum Validity: u8 {
    Always = 0,
    WhileObjectIsNotHandedOn = 1,
}

pub union(enum) KnownConstant {
    Undefined: void,
    Null: void,
    Boolean: bool,
    Number: f64,
    String: Atom,
}

pub struct MemberRead {
    object: Sym,
    value: KnownConstant,
    validity: Validity,
}

pub enum KnownTo: u8 {
    EveryTranspiler = 0,
    BunRun = 1,
    BuildAlone = 2,
}

fn knownToMax(a: KnownTo, b: KnownTo): KnownTo {
    return if (@intFromEnum(a) >= @intFromEnum(b)) a else b;
}

pub struct MemberValue {
    value: KnownConstant,
    known_to: KnownTo,
}

pub enum NamedScope: u8 {
    OwnAndEarlier = 0,
    Own = 1,
}

pub struct DeclarationKey {
    file: FileId,
    declaration: EnumId,
    named: NamedScope,
}

struct DeclarationValues {
    members: std.array_list.Managed(MemberValue?),
    relies_on: std.array_list.Managed(Sym),
    may_store_over_members: bool,

    ~init() {
        _.members.deinit();
        _.relies_on.deinit();
    }
}

pub struct Evaluated {
    first_value: u32,
    value_count: u32,
    first_relied_on: u32,
    relied_on_count: u32,
    may_store_over_members: bool,

    fn valueStart(): usize { return @as(usize, _.first_value); }
    fn valueEnd(): usize { return @as(usize, _.first_value) + @as(usize, _.value_count); }
    fn reliedStart(): usize { return @as(usize, _.first_relied_on); }
    fn reliedEnd(): usize { return @as(usize, _.first_relied_on) + @as(usize, _.relied_on_count); }
}

pub union(enum) EvaluationState {
    NotAsked: void,
    Waiting: void,
    Done: Evaluated,
}

struct DeclarationMemo {
    evaluations: [2]EvaluationState,
    names: RangeU32?,

    static fn initDefault(): DeclarationMemo {
        return DeclarationMemo{
            evaluations: [ EvaluationState{ .NotAsked = {} }, EvaluationState{ .NotAsked = {} } ],
            names: null,
        };
    }
}

struct FileMemo {
    file: FileId,
    declarations: std.array_list.Managed(DeclarationMemo),

    ~init() {
        _.declarations.deinit();
    }
}

pub struct NamedEnumMember {
    name: Atom,
    declaration: EnumId,
    member: EnumMemberId,
}

pub struct KnownMemberValues {
    allocator: std.mem.Allocator,
    files: std.array_list.Managed(FileMemo),
    values: std.array_list.Managed(MemberValue?),
    relied_on: std.array_list.Managed(Sym),
    names: std.array_list.Managed(NamedEnumMember),

    static fn init(allocator: std.mem.Allocator): KnownMemberValues {
        return KnownMemberValues{
            allocator: allocator,
            files: std.array_list.Managed(FileMemo).init(allocator),
            values: std.array_list.Managed(MemberValue?).init(allocator),
            relied_on: std.array_list.Managed(Sym).init(allocator),
            names: std.array_list.Managed(NamedEnumMember).init(allocator),
        };
    }

    ~init() {
        for (*fm of _.files.items) fm.~init();
        _.files.deinit();
        _.values.deinit();
        _.relied_on.deinit();
        _.names.deinit();
    }

    fn ensureMemo(*_, file: FileId, declaration: EnumId): (*DeclarationMemo)! {
        let lo: usize = 0;
        let hi: usize = _.files.items.len;
        let found: usize? = null;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.files.items[mid].file.raw;
            if (cur == file.raw) {
                found = mid;
                break;
            }
            if (cur < file.raw) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        const at: usize = found ?? lo;
        if (found == null) {
            _.files.insert(at, FileMemo{
                file: file,
                declarations: std.array_list.Managed(DeclarationMemo).init(_.allocator),
            })?;
        }
        const decls = &_.files.items[at].declarations;
        const need = @as(usize, declaration) + 1;
        while (decls.items.len < need) {
            decls.append(DeclarationMemo.initDefault())?;
        }
        return &decls.items[declaration];
    }

    fn evaluation(*_, key: DeclarationKey): EvaluationState! {
        const memo = _.ensureMemo(key.file, key.declaration)?;
        return memo.evaluations[@intFromEnum(key.named)];
    }

    fn setEvaluation(*_, key: DeclarationKey, state: EvaluationState)! {
        const memo = _.ensureMemo(key.file, key.declaration)?;
        memo.evaluations[@intFromEnum(key.named)] = state;
    }

    fn keep(*_, key: DeclarationKey, found: *const DeclarationValues)! {
        const ev = Evaluated{
            first_value: @intCast(_.values.items.len),
            value_count: @intCast(found.members.items.len),
            first_relied_on: @intCast(_.relied_on.items.len),
            relied_on_count: @intCast(found.relies_on.items.len),
            may_store_over_members: found.may_store_over_members,
        };
        _.values.appendSlice(found.members.items)?;
        _.relied_on.appendSlice(found.relies_on.items)?;
        _.setEvaluation(key, EvaluationState{ .Done = ev })?;
    }

    fn valueAt(evaluated: Evaluated, index: usize): MemberValue? {
        const slice = _.values.items[evaluated.valueStart()..evaluated.valueEnd()];
        if (index >= slice.len) return null;
        return slice[index];
    }
}

pub enum KnownUnOp: u8 {
    Plus = 0,
    Minus = 1,
    BitNot = 2,
    Not = 3,
    Delete = 4,
    Other = 5,
}

pub enum KnownBinOp: u8 {
    Add = 0,
    And = 1,
    Or = 2,
    Nullish = 3,
    In = 4,
    Other = 5,
}

pub union(enum) KnownParent {
    None: void,
    File: void,
    Expr: ExprId,
    Stmt: StmtId,
}

pub union(enum) KnownDecl {
    Enum: EnumId,
    EnumMember: EnumMemberId,
    Other: void,
}

pub union(enum) FoldedKind {
    None: void,
    Constant: KnownConstant,
    ConstantOutsideDeadZone: KnownConstant,
}

pub union(enum) DataValueKind {
    Primitive: KnownConstant,
    Array: u32,
    Object: u32,
    Other: void,
}

pub struct BinaryExprInfo {
    op: KnownBinOp,
    left: ExprId,
    right: ExprId,
}

pub struct UnaryExprInfo {
    op: KnownUnOp,
    operand: ExprId,
}

pub struct CondExprInfo {
    test_expr: ExprId,
    yes: ExprId,
    no: ExprId,
}

pub struct MemberKeyInfo {
    object: ExprId,
    name: Atom,
}

pub struct EnumMemberInfo {
    name: Atom,
    has_computed_name: bool,
    init_expr: ExprId,
}

pub struct EnumRange {
    start: u32,
    len: u32,
    is_ambient: bool,
    stmt: StmtId,
}

pub struct KnownMemberMatch {
    enumeration: Sym,
    declaration: EnumId,
    member: EnumMemberId,
}

pub struct MemberReadWithKnown {
    read: MemberRead,
    known_to: KnownTo,
}

pub struct SymConstPair {
    symbol: Sym,
    value: KnownConstant,
}

pub struct SymDataPair {
    symbol: Sym,
    value: DataValueKind,
}

pub struct VarDeclSym {
    symbol: Sym,
    decl: VarDeclId,
}

pub struct KnownHostView {
    ctx: *!?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    classify_name_fn: *const fn (*!?, []const u8): NameClass,
    wtf8_len_utf16_fn: *const fn (*!?, []const u8): u32,
    skip_type_assertions_fn: *const fn (*!?, FileId, ExprId): ExprId,
    type_assertion_operand_fn: *const fn (*!?, FileId, ExprId): ExprId?,
    parent_of_expr_fn: *const fn (*!?, FileId, ExprId): KnownParent,
    parent_of_stmt_fn: *const fn (*!?, FileId, StmtId): KnownParent,
    is_assignment_target_fn: *const fn (*!?, FileId, ExprId): bool,
    is_callee_of_parent_fn: *const fn (*!?, FileId, ExprId, ExprId): bool,
    unary_expr_fn: *const fn (*!?, FileId, ExprId): UnaryExprInfo?,
    binary_expr_fn: *const fn (*!?, FileId, ExprId): BinaryExprInfo?,
    cond_expr_fn: *const fn (*!?, FileId, ExprId): CondExprInfo?,
    is_string_or_template_fn: *const fn (*!?, FileId, ExprId): bool,
    is_ident_expr_fn: *const fn (*!?, FileId, ExprId): bool,
    is_for_in_expr_fn: *const fn (*!?, FileId, StmtId, ExprId): bool,
    link_no_chain_obj_fn: *const fn (*!?, FileId, ExprId): ExprId?,
    member_key_fn: *const fn (*!?, FileId, ExprId): MemberKeyInfo?,
    binding_symbol_fn: *const fn (*!?, FileId, ExprId): SymbolId?,
    symbol_decls_fn: *const fn (*!?, FileId, SymbolId): []const KnownDecl,
    has_enums_fn: *const fn (*!?, FileId): bool,
    has_eval_scopes_fn: *const fn (*!?, FileId): bool,
    enum_range_fn: *const fn (*!?, FileId, EnumId): EnumRange,
    enum_member_info_fn: *const fn (*!?, FileId, EnumMemberId): EnumMemberInfo,
    enum_member_owner_fn: *const fn (*!?, FileId, EnumMemberId): EnumId,
    enum_declared_symbol_fn: *const fn (*!?, FileId, EnumId): SymbolId,
    find_member_by_transpiler_fn: *const fn (*!?, FileId, ExprId): EnumMemberId?,
    find_link_by_transpiler_fn: *const fn (*!?, FileId, ExprId): MemberKeyInfo?,
    is_member_visited_before_fn: *const fn (*!?, FileId, EnumMemberId, ExprId): bool,
    graph_member_binding_sym_fn: *const fn (*!?, FileId, ExprId): Sym?,
    graph_runs_tests_fn: *const fn (*!?): bool,
    graph_half_fn: *const fn (*!?, ModuleRef): bool,
    graph_is_replaceable_fn: *const fn (*!?, Sym): bool,
    graph_may_be_mocked_fn: *const fn (*!?, ModuleRef): bool,
    graph_may_be_evicted_fn: *const fn (*!?, ModuleRef): bool,
    binding_init_expr_fn: *const fn (*!?, FileId, SymbolId): ExprId?,
    decision_data_fn: *const fn (*!?, FileId, ExprId): DataValueKind?,
    data_object_lookup_fn: *const fn (*!?, FileId, u32, Atom): DataValueKind?,
    var_decl_count_fn: *const fn (*!?, FileId): u32,
    var_decl_symbol_fn: *const fn (*!?, FileId, VarDeclId): SymbolId,
    folded_constant_fn: *const fn (*!?, FileId, ExprId): FoldedKind,
    is_const_in_bun_run_fn: *const fn (*!?, FileId, ExprId): bool,
    is_const_under_minify_fn: *const fn (*!?, FileId, ExprId): bool,
    apply_unary_fn: *const fn (*!?, KnownUnOp, KnownConstant): KnownConstant?,
    apply_binary_fn: *const fn (*!?, KnownBinOp, KnownConstant, KnownConstant, usize): KnownConstant?,
    is_computed_by_transpiler_fn: *const fn (*!?, KnownBinOp, KnownConstant, KnownConstant): bool,
    template_exprs_fn: *const fn (*!?, FileId, ExprId): ([]const ExprId)?,
    apply_template_fn: *const fn (*!?, FileId, ExprId, []const KnownConstant, usize): KnownConstant?,
    is_enum_stored_into_fn: *const fn (*!?, Sym): bool,
}

fn findParent(host: KnownHostView, file: FileId, expression: ExprId): struct { outermost: ExprId, parent: KnownParent } {
    let outermost = expression;
    while (true) {
        const parent = host.parent_of_expr_fn(host.ctx, file, outermost);
        switch (parent) {
            .Expr p => {
                if (op := host.type_assertion_operand_fn(host.ctx, file, p)) {
                    if (op == outermost) {
                        outermost = p;
                        continue;
                    }
                }
                return .{ outermost: outermost, parent: parent };
            },
            else => return .{ outermost: outermost, parent: parent },
        }
    }
}

fn isReadUnder(host: KnownHostView, file: FileId, outermost: ExprId, parent: KnownParent): bool {
    const is_deleted = switch (parent) {
        .Expr p => if (u := host.unary_expr_fn(host.ctx, file, p)) u.op == .Delete else false,
        else => false,
    };
    return !is_deleted && !host.is_assignment_target_fn(host.ctx, file, outermost);
}

fn isRead(host: KnownHostView, file: FileId, access: ExprId): bool {
    const res = findParent(host, file, access);
    return isReadUnder(host, file, res.outermost, res.parent);
}

fn isPlainRead(host: KnownHostView, file: FileId, access: ExprId): bool {
    const res = findParent(host, file, access);
    const is_callee = switch (res.parent) {
        .Expr p => host.is_callee_of_parent_fn(host.ctx, file, p, res.outermost),
        else => false,
    };
    return !is_callee && isReadUnder(host, file, res.outermost, res.parent);
}

fn isWrittenAsString(host: KnownHostView, file: FileId, initializer: ExprId): bool {
    const inner = host.skip_type_assertions_fn(host.ctx, file, initializer);
    if (bin := host.binary_expr_fn(host.ctx, file, inner)) {
        if (bin.op == .Add) {
            const l = host.skip_type_assertions_fn(host.ctx, file, bin.left);
            const r = host.skip_type_assertions_fn(host.ctx, file, bin.right);
            return host.is_string_or_template_fn(host.ctx, file, l) || host.is_string_or_template_fn(host.ctx, file, r);
        }
    }
    return host.is_string_or_template_fn(host.ctx, file, inner);
}

pub fn isEnum(host: KnownHostView, file: FileId, symbol: SymbolId): bool {
    const decls = host.symbol_decls_fn(host.ctx, file, symbol);
    if (decls.len == 0) return false;
    return switch (decls[0]) {
        .Enum => true,
        else => false,
    };
}

fn linksNamesAlone(site: ImportSiteKind): bool {
    return switch (site) {
        .Import => true,
        .ExportFrom => true,
        .ExportStar => true,
        else => false,
    };
}

fn binarySearchFileId(files: []const FileId, target: FileId): usize? {
    let lo: usize = 0;
    let hi: usize = files.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = files[mid].raw;
        if (cur == target.raw) return mid;
        if (cur < target.raw) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

fn lessThanNamedMember(_: void, a: NamedEnumMember, b: NamedEnumMember): bool {
    return a.name < b.name;
}

struct DataLinks {
    files: std.array_list.Managed(FileId),
    has_other_references: std.array_list.Managed(bool),

    ~init() {
        _.files.deinit();
        _.has_other_references.deinit();
    }

    fn noteOtherReference(*_, module: ModuleRef) {
        switch (module) {
            .File f => {
                if (place := binarySearchFileId(_.files.items, f)) {
                    _.has_other_references.items[place] = true;
                }
            },
            else => {},
        }
    }

    fn lookAtBinding(*_, binding: ImportBinding) {
        switch (binding) {
            .Namespace ns => {
                if (ns.phase != .Evaluation) _.noteOtherReference(ns.module);
            },
            .NamespaceRead nr => _.noteOtherReference(nr.module),
            .Exports exp => _.noteOtherReference(exp),
            else => {},
        }
    }

    fn lookAt(*_, row: *const FileRow) {
        for (imp of row.imports.items) _.lookAtBinding(imp.binding);
        for (mem of row.members.items) _.lookAtBinding(mem.binding);
        for (j of row.jsx.items) {
            _.lookAtBinding(j.binding);
            switch (j.binding) {
                .Namespace ns => _.noteOtherReference(ns.module),
                else => {},
            }
        }
        for (mod of row.namespace_values.items) _.noteOtherReference(mod);
        for (exp of row.exports.items) {
            switch (exp.binding) {
                .Namespace ns => _.noteOtherReference(ns.module),
                .Indirect ind => _.noteOtherReference(ind.module),
                else => {},
            }
        }
        for (entry of row.sites.items) {
            if (linksNamesAlone(entry.site)) continue;
            switch (entry.answer) {
                .Module m => _.noteOtherReference(m),
                .AllModules => {
                    for (*flag of _.has_other_references.items) flag.* = true;
                },
                .Candidates range => {
                    const slice = row.spellings.items[@as(usize, range.start)..@as(usize, range.end)];
                    for (sp of slice) _.noteOtherReference(sp.module);
                },
                else => {},
            }
        }
    }
}

pub fn listDataLinkedByNamesAlone(
    allocator: std.mem.Allocator,
    rows: []const FileRow,
    forms_require_checks_first: []const graph_mod.FilePairEntry,
): (std.array_list.Managed(FileId))! {
    let files = std.array_list.Managed(FileId).init(allocator);
    errdefer files.deinit();
    for (r of rows) {
        if (r.interop.kind == .Data && !r.is_library) {
            files.append(r.file)?;
        }
    }
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    if (files.items.len > 0) {
        let has_other = std.array_list.Managed(bool).init(allocator);
        errdefer has_other.deinit();
        has_other.resize(files.items.len)?;
        for (*f of has_other.items) f.* = false;

        let links = DataLinks{
            files: move files,
            has_other_references: move has_other,
        };
        defer links.~init();

        for (r of rows) links.lookAt(&r);
        for (pair of forms_require_checks_first) {
            links.noteOtherReference(ModuleRef{ .File = pair.second });
        }

        let i: usize = 0;
        while (i < links.files.items.len) : (i += 1) {
            if (!links.has_other_references.items[i]) {
                out.append(links.files.items[i])?;
            }
        }
    } else {
        files.deinit();
    }
    return move out;
}

struct InitializersCtx {
    file: FileId,
    declaration: EnumId,
    earlier: []const MemberValue?,
    named: NamedScope,
    known_to: *KnownTo,
    relies_on: *std.array_list.Managed(Sym),
    asked_for: *(DeclarationKey?),

    fn findEarlier(host: KnownHostView, member: EnumMemberId): KnownConstant? {
        const range = host.enum_range_fn(host.ctx, _.file, _.declaration);
        const index = @as(usize, member - range.start);
        if (index >= _.earlier.len) return null;
        const earlier_val = _.earlier[index] ?? return null;
        _.known_to.* = knownToMax(_.known_to.*, earlier_val.known_to);
        return earlier_val.value;
    }

    fn restOn(k: KnownTo) {
        _.known_to.* = knownToMax(_.known_to.*, k);
    }
}

struct RightOperand {
    op: KnownBinOp,
    right: ExprId,
}

pub struct KnownObjects {
    allocator: std.mem.Allocator,
    host: KnownHostView,
    graph: *const ModuleGraph,
    known: *KnownMemberValues,

    fn followImports(defined_in: Sym): struct { sym: Sym, row: *const FileRow }? {
        let defined = defined_in;
        while (true) {
            const r = _.graph.findRow(defined.file) ?? return null;
            const imports = r.imports.items;
            const is_among = imports.len > 0 && imports[0].symbol <= defined.id && defined.id <= imports[imports.len - 1].symbol;
            if (!is_among) return .{ sym: defined, row: r };
            switch (_.graph.importBinding(defined.file, defined.id)) {
                .Local => return .{ sym: defined, row: r },
                .Variable elsewhere => {
                    if (elsewhere.eql(defined)) return null;
                    defined = elsewhere;
                },
                else => return null,
            }
        }
    }

    fn mayBeReplaced(variable: Sym): bool {
        return _.host.graph_may_be_mocked_fn(_.host.ctx, ModuleRef{ .File = variable.file }) || _.host.graph_is_replaceable_fn(_.host.ctx, variable);
    }

    fn findEnum(file: FileId, expression: ExprId): Sym? {
        const r = _.graph.findRow(file) ?? return null;
        const inner = _.host.skip_type_assertions_fn(_.host.ctx, file, expression);
        let named: Sym = Sym{ file: file, id: 0 };

        if (_.host.is_ident_expr_fn(_.host.ctx, file, inner)) {
            if (!_.host.has_enums_fn(_.host.ctx, file) && r.imports.items.len == 0) return null;
            const id = _.host.binding_symbol_fn(_.host.ctx, file, inner) ?? return null;
            named = Sym{ file: file, id: id };
        } else if (_.host.link_no_chain_obj_fn(_.host.ctx, file, inner) != null) {
            if (mb := _.graph.memberBinding(file, inner)) {
                switch (mb) {
                    .Variable defined => { named = defined; },
                    else => return null,
                }
            } else {
                named = _.host.graph_member_binding_sym_fn(_.host.ctx, file, inner) ?? return null;
            }
        } else {
            return null;
        }

        const followed = _.followImports(named) ?? return null;
        const defined = followed.sym;
        if (defined.file.raw != file.raw && _.mayBeReplaced(defined)) return null;
        if (!_.host.has_enums_fn(_.host.ctx, defined.file)) return null;

        const decls = _.host.symbol_decls_fn(_.host.ctx, defined.file, defined.id);
        if (decls.len == 0 || _.host.has_eval_scopes_fn(_.host.ctx, defined.file)) return null;
        for (d of decls) {
            switch (d) {
                .Enum eid => {
                    const range = _.host.enum_range_fn(_.host.ctx, defined.file, eid);
                    if (range.is_ambient) return null;
                    const p = _.host.parent_of_stmt_fn(_.host.ctx, defined.file, range.stmt);
                    const is_file = switch (p) { .File => true, else => false };
                    if (!is_file) return null;
                },
                else => return null,
            }
        }
        return defined;
    }

    fn mayBeTextOfNumber(name: Atom): bool {
        const nc = _.host.classify_name_fn(_.host.ctx, _.host.atom_bytes_fn(_.host.ctx, name));
        return nc == .Index || nc == .CanonicalNumericString;
    }

    fn listMembersByName(enumeration: Sym): (std.array_list.Managed(NamedEnumMember))! {
        let members = std.array_list.Managed(NamedEnumMember).init(_.allocator);
        defer members.deinit();
        const decls = _.host.symbol_decls_fn(_.host.ctx, enumeration.file, enumeration.id);
        let all_enum = true;
        for (d of decls) {
            switch (d) {
                .Enum eid => {
                    const range = _.host.enum_range_fn(_.host.ctx, enumeration.file, eid);
                    let mi: u32 = 0;
                    while (mi < range.len) : (mi += 1) {
                        const mem_id = range.start + mi;
                        const info = _.host.enum_member_info_fn(_.host.ctx, enumeration.file, mem_id);
                        if (!info.has_computed_name) {
                            members.append(NamedEnumMember{ name: info.name, declaration: eid, member: mem_id })?;
                        }
                    }
                },
                else => {
                    all_enum = false;
                    break;
                },
            }
        }
        let unique = std.array_list.Managed(NamedEnumMember).init(_.allocator);
        errdefer unique.deinit();
        if (all_enum) {
            const empty_ctx: void = undefined;
            std.mem.sort(NamedEnumMember, members.items, empty_ctx, lessThanNamedMember);

            let i: usize = 0;
            while (i < members.items.len) {
                let j = i + 1;
                while (j < members.items.len && members.items[j].name == members.items[i].name) : (j += 1) {}
                if (j == i + 1) unique.append(members.items[i])?;
                i = j;
            }
        }
        return move unique;
    }

    fn findMember(enumeration: Sym, name: Atom): struct { declaration: EnumId, member: EnumMemberId }? {
        const decls = _.host.symbol_decls_fn(_.host.ctx, enumeration.file, enumeration.id);
        if (decls.len == 0) return null;
        const first = switch (decls[0]) {
            .Enum id => id,
            else => return null,
        };
        const memo = _.known.ensureMemo(enumeration.file, first) catch return null;
        let range: RangeU32 = RangeU32{ start: 0, end: 0 };
        if (r := memo.names) {
            range = r;
        } else {
            let members = _.listMembersByName(enumeration) catch return null;
            defer members.deinit();
            const start: u32 = @intCast(_.known.names.items.len);
            _.known.names.appendSlice(members.items) catch return null;
            const end: u32 = @intCast(_.known.names.items.len);
            range = RangeU32{ start: start, end: end };
            const memo2 = _.known.ensureMemo(enumeration.file, first) catch return null;
            memo2.names = range;
        }
        const slice = _.known.names.items[@as(usize, range.start)..@as(usize, range.end)];
        let lo: usize = 0;
        let hi: usize = slice.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = slice[mid].name;
            if (cur == name) return .{ declaration: slice[mid].declaration, member: slice[mid].member };
            if (cur < name) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn findNamedMember(file: FileId, access: ExprId): KnownMemberMatch? {
        const obj = _.host.link_no_chain_obj_fn(_.host.ctx, file, access) ?? return null;
        const declares_enums = _.host.has_enums_fn(_.host.ctx, file);
        if (declares_enums) {
            if (!isRead(_.host, file, access)) return null;
            if (mem := _.host.find_member_by_transpiler_fn(_.host.ctx, file, access)) {
                const decl = _.host.enum_member_owner_fn(_.host.ctx, file, mem);
                const id = _.host.enum_declared_symbol_fn(_.host.ctx, file, decl);
                return KnownMemberMatch{
                    enumeration: Sym{ file: file, id: id },
                    declaration: decl,
                    member: mem,
                };
            }
        }
        const enumeration = _.findEnum(file, obj) ?? return null;
        if (enumeration.file.raw == file.raw || !(declares_enums || isRead(_.host, file, access))) {
            return null;
        }
        const link = _.host.find_link_by_transpiler_fn(_.host.ctx, file, access) ?? return null;
        const found = _.findMember(enumeration, link.name) ?? return null;
        return KnownMemberMatch{
            enumeration: enumeration,
            declaration: found.declaration,
            member: found.member,
        };
    }

    fn findRead(file: FileId, access: ExprId): MemberRead? {
        const named = _.findNamedMember(file, access) ?? return null;
        const values = _.valuesOf(DeclarationKey{
            file: named.enumeration.file,
            declaration: named.declaration,
            named: .OwnAndEarlier,
        }) catch return null;
        const rw = _.readMember(file, access, named, values) ?? return null;
        if (rw.read.validity == .WhileObjectIsNotHandedOn) {
            const decls = _.host.symbol_decls_fn(_.host.ctx, named.enumeration.file, named.enumeration.id);
            for (d of decls) {
                switch (d) {
                    .Enum eid => {
                        const ev = _.valuesOf(DeclarationKey{
                            file: named.enumeration.file,
                            declaration: eid,
                            named: .OwnAndEarlier,
                        }) catch return null;
                        if (ev.may_store_over_members) return null;
                    },
                    else => {},
                }
            }
        }
        return rw.read;
    }

    fn enumsReliedOn(allocator: std.mem.Allocator, enumeration: Sym): (std.array_list.Managed(Sym))! {
        let out = std.array_list.Managed(Sym).init(allocator);
        errdefer out.deinit();
        const decls = _.host.symbol_decls_fn(_.host.ctx, enumeration.file, enumeration.id);
        for (d of decls) {
            switch (d) {
                .Enum eid => {
                    const ev = _.valuesOf(DeclarationKey{
                        file: enumeration.file,
                        declaration: eid,
                        named: .OwnAndEarlier,
                    })?;
                    out.appendSlice(_.known.relied_on.items[ev.reliedStart()..ev.reliedEnd()])?;
                },
                else => {},
            }
        }
        return move out;
    }

    fn findValueInPlace(file: FileId, member: EnumMemberId): KnownConstant? {
        const decl = _.host.enum_member_owner_fn(_.host.ctx, file, member);
        const values = _.valuesOf(DeclarationKey{ file: file, declaration: decl, named: .OwnAndEarlier }) catch return null;
        const range = _.host.enum_range_fn(_.host.ctx, file, decl);
        const idx = @as(usize, member - range.start);
        const mv = _.known.valueAt(values, idx) ?? return null;
        return if (mv.known_to != .BuildAlone) mv.value else null;
    }

    fn findSignedMemberInPlace(file: FileId, expression: ExprId): f64? {
        let innermost = _.host.skip_type_assertions_fn(_.host.ctx, file, expression);
        let sign: f64? = null;
        while (true) {
            const u = _.host.unary_expr_fn(_.host.ctx, file, innermost) ?? break;
            if (u.op != .Plus && u.op != .Minus) break;
            const outer = sign ?? 1.0;
            sign = if (u.op == .Minus) -outer else outer;
            innermost = _.host.skip_type_assertions_fn(_.host.ctx, file, u.operand);
        }
        const s = sign ?? return null;
        const read = _.findRead(file, innermost) ?? return null;
        return switch (read.value) {
            .Number num => if (read.object.file.raw == file.raw && read.validity == .Always) s * num else null,
            else => null,
        };
    }

    fn readMember(file: FileId, access: ExprId, found: KnownMemberMatch, values: Evaluated): MemberReadWithKnown? {
        const range = _.host.enum_range_fn(_.host.ctx, found.enumeration.file, found.declaration);
        const index = @as(usize, found.member - range.start);
        const mv = _.known.valueAt(values, index) ?? return null;
        const info = _.host.enum_member_info_fn(_.host.ctx, found.enumeration.file, found.member);
        if (found.enumeration.file.raw != file.raw && _.isLaidOnObjectPrototype(info.name)) {
            return null;
        }
        const same_file = found.enumeration.file.raw == file.raw;
        const is_in_place = switch (mv.known_to) {
            .EveryTranspiler => same_file || !(_.host.graph_runs_tests_fn(_.host.ctx) || _.host.is_enum_stored_into_fn(_.host.ctx, found.enumeration)),
            .BunRun => same_file,
            .BuildAlone => false,
        };
        let validity = Validity.Always;
        if (is_in_place) {
            validity = .Always;
        } else if (!same_file && !_.host.graph_half_fn(_.host.ctx, ModuleRef{ .File = file }) && info.name != KNOWN_PROTO && !_.mayBeTextOfNumber(info.name) && isPlainRead(_.host, file, access)) {
            validity = .WhileObjectIsNotHandedOn;
        } else {
            return null;
        }
        return MemberReadWithKnown{
            read: MemberRead{
                object: found.enumeration,
                value: mv.value,
                validity: validity,
            },
            known_to: mv.known_to,
        };
    }

    fn findLookup(file: FileId, object: ExprId): Sym? {
        const res = findParent(_.host, file, object);
        let link: ExprId? = null;
        let may_be_lookup = false;
        switch (res.parent) {
            .Expr p => {
                if (obj := _.host.link_no_chain_obj_fn(_.host.ctx, file, p)) {
                    link = p;
                    may_be_lookup = obj == res.outermost;
                } else if (bin := _.host.binary_expr_fn(_.host.ctx, file, p)) {
                    may_be_lookup = bin.op == .In && bin.right == res.outermost;
                }
            },
            .Stmt s => {
                may_be_lookup = _.host.is_for_in_expr_fn(_.host.ctx, file, s, res.outermost);
            },
            else => {},
        }
        if (!may_be_lookup) return null;
        const enumeration = _.findEnum(file, object) ?? return null;
        if (l := link) {
            if (!isPlainRead(_.host, file, l)) return null;
        }
        return enumeration;
    }

    fn isDataModule(file: FileId): bool {
        if (r := _.graph.findRow(file)) return r.interop.kind == .Data;
        return false;
    }

    fn isReachedThroughVariablesAlone(file: FileId): bool {
        const mod = ModuleRef{ .File = file };
        return _.isDataModule(file) && !_.host.graph_may_be_mocked_fn(_.host.ctx, mod) && !_.host.graph_may_be_evicted_fn(_.host.ctx, mod) && binarySearchFileId(_.graph.data_linked_by_names_alone.items, file) != null;
    }

    fn findDataIn(variable: Sym): DataValueKind? {
        if (!_.isDataModule(variable.file)) return null;
        const init_expr = _.host.binding_init_expr_fn(_.host.ctx, variable.file, variable.id) ?? return null;
        return _.host.decision_data_fn(_.host.ctx, variable.file, init_expr);
    }

    fn findVariableWithObject(file: FileId): Sym? {
        for (exp of _.graph.exports(file)) {
            if (exp.name != KNOWN_DEFAULT) continue;
            const variable = switch (exp.binding) {
                .Variable v => v,
                else => return null,
            };
            if (variable.file.raw != file.raw) return null;
            const data = _.findDataIn(variable) ?? return null;
            return switch (data) {
                .Object => variable,
                else => null,
            };
        }
        return null;
    }

    fn findDataObject(file: FileId): Sym? {
        if (!_.isReachedThroughVariablesAlone(file)) return null;
        const obj = _.findVariableWithObject(file) ?? return null;
        return if (!_.host.graph_is_replaceable_fn(_.host.ctx, obj)) obj else null;
    }

    fn findDataObjectSharedBy(variable: Sym): Sym? {
        if (!_.isDataModule(variable.file)) return null;
        const obj = _.findVariableWithObject(variable.file) ?? return null;
        const holds_no_obj = !variable.eql(obj) && _.findDataVariable(variable) != null;
        return if (!holds_no_obj) obj else null;
    }

    fn findDataVariable(variable_in: Sym): SymConstPair? {
        const followed = _.followImports(variable_in) ?? return null;
        const variable = followed.sym;
        if (followed.row.interop.kind != .Data || _.mayBeReplaced(variable)) return null;
        const init_expr = _.host.binding_init_expr_fn(_.host.ctx, variable.file, variable.id) ?? return null;
        const pair = _.findDataValue(variable.file, init_expr) ?? return null;
        return SymConstPair{ symbol: variable, value: pair.value };
    }

    fn dataVariables(allocator: std.mem.Allocator, file: FileId): (std.array_list.Managed(VarDeclSym))! {
        let out = std.array_list.Managed(VarDeclSym).init(allocator);
        errdefer out.deinit();
        const count = _.host.var_decl_count_fn(_.host.ctx, file);
        let d: u32 = 0;
        while (d < count) : (d += 1) {
            const id = _.host.var_decl_symbol_fn(_.host.ctx, file, d);
            out.append(VarDeclSym{ symbol: Sym{ file: file, id: id }, decl: d })?;
        }
        return move out;
    }

    fn findDataRead(file: FileId, access: ExprId): MemberRead? {
        const pair = _.findDataValue(file, access) ?? return null;
        if (!_.isReachedThroughVariablesAlone(pair.symbol.file)) return null;
        return MemberRead{
            object: pair.symbol,
            value: pair.value,
            validity: .WhileObjectIsNotHandedOn,
        };
    }

    fn findDataValue(file: FileId, access: ExprId): SymConstPair? {
        const pair = _.findDataAt(file, access) ?? return null;
        return switch (pair.value) {
            .Primitive c => SymConstPair{ symbol: pair.symbol, value: c },
            else => null,
        };
    }

    fn findDataMember(file: FileId, initializer: ExprId): SymDataPair? {
        if (!_.isDataModule(file)) return null;
        const pair = _.findDataAt(file, initializer) ?? return null;
        return switch (pair.value) {
            .Array => pair,
            .Object => pair,
            else => null,
        };
    }

    fn findObjectWithDataMember(variable: Sym): Sym? {
        if (!_.isDataModule(variable.file) || _.mayBeReplaced(variable)) return null;
        const obj = _.findDataObject(variable.file) ?? return null;
        const init_expr = _.host.binding_init_expr_fn(_.host.ctx, variable.file, variable.id) ?? return null;
        const mem = _.findDataMember(variable.file, init_expr) ?? return null;
        return if (mem.symbol.eql(obj)) obj else null;
    }

    fn findDataAt(file: FileId, access: ExprId): SymDataPair? {
        const r = _.graph.findRow(file) ?? return null;
        if (r.interop.kind != .Data && r.imports.items.len == 0) return null;
        const outermost_link = _.host.skip_type_assertions_fn(_.host.ctx, file, access);
        let link = outermost_link;
        let root: ExprId = outermost_link;
        while (true) {
            const obj = _.host.link_no_chain_obj_fn(_.host.ctx, file, link) ?? return null;
            link = _.host.skip_type_assertions_fn(_.host.ctx, file, obj);
            if (_.host.is_ident_expr_fn(_.host.ctx, file, link)) {
                root = link;
                break;
            }
        }
        const id = _.host.binding_symbol_fn(_.host.ctx, file, root) ?? return null;
        const followed = _.followImports(Sym{ file: file, id: id }) ?? return null;
        const obj_sym = followed.sym;
        if (followed.row.interop.kind != .Data || _.mayBeReplaced(obj_sym)) return null;
        const var_obj = _.findVariableWithObject(obj_sym.file) ?? return null;
        if (!var_obj.eql(obj_sym)) return null;

        let names = std.array_list.Managed(Atom).init(_.allocator);
        defer names.deinit();
        link = outermost_link;
        while (link != root) {
            const mk = _.host.member_key_fn(_.host.ctx, file, link) ?? return null;
            names.append(mk.name) catch return null;
            link = _.host.skip_type_assertions_fn(_.host.ctx, file, mk.object);
        }
        let val = _.findDataIn(obj_sym) ?? return null;
        let ni = names.items.len;
        while (ni > 0) {
            ni -= 1;
            const name = names.items[ni];
            if (name == KNOWN_PROTO) return null;
            const obj_id = switch (val) {
                .Object oid => oid,
                else => return null,
            };
            val = _.host.data_object_lookup_fn(_.host.ctx, obj_sym.file, obj_id, name) ?? return null;
        }
        if (!isPlainRead(_.host, file, access)) return null;
        return SymDataPair{ symbol: obj_sym, value: val };
    }

    fn isLaidOnObjectPrototype(name: Atom): bool {
        if (name != ATOM_NONE) {
            return _.graph.isLaidOnObjectPrototype(_.host.atom_bytes_fn(_.host.ctx, name));
        }
        return _.graph.names_laid_on_object_prototype.items.len > 0;
    }

    fn storesUnderNameLaidOnObjectPrototype(file: FileId, declaration: EnumId): bool {
        const range = _.host.enum_range_fn(_.host.ctx, file, declaration);
        let mi: u32 = 0;
        while (mi < range.len) : (mi += 1) {
            const info = _.host.enum_member_info_fn(_.host.ctx, file, range.start + mi);
            if (_.isLaidOnObjectPrototype(info.name)) return true;
        }
        return false;
    }

    fn knowsEveryMember(file: FileId, declaration: EnumId): bool {
        const values = _.valuesOf(DeclarationKey{ file: file, declaration: declaration, named: .OwnAndEarlier }) catch return false;
        const slice = _.known.values.items[values.valueStart()..values.valueEnd()];
        for (v of slice) {
            if (v == null) return false;
        }
        return true;
    }

    fn valuesOf(declaration: DeclarationKey): Evaluated! {
        let waiting = std.array_list.Managed(DeclarationKey).init(_.allocator);
        defer waiting.deinit();
        let next = declaration;
        while (true) {
            const state = _.known.evaluation(next)?;
            switch (state) {
                .Done ev => {
                    if (waiting.items.len == 0) return ev;
                    next = waiting.items[waiting.items.len - 1];
                    waiting.items.len -= 1;
                    continue;
                },
                else => {},
            }
            _.known.setEvaluation(next, EvaluationState{ .Waiting = {} })?;
            let asked_for: DeclarationKey? = null;
            let computed = _.computeValues(next, &asked_for)?;
            if (asked := asked_for) {
                computed.~init();
                const asked_state = _.known.evaluation(asked)?;
                switch (asked_state) {
                    .NotAsked => {
                        waiting.append(next)?;
                        next = asked;
                    },
                    else => {
                        const range = _.host.enum_range_fn(_.host.ctx, next.file, next.declaration);
                        let nothing_m = std.array_list.Managed(MemberValue?).init(_.allocator);
                        errdefer nothing_m.deinit();
                        nothing_m.resize(range.len)?;
                        for (*slot of nothing_m.items) slot.* = null;
                        let nothing = DeclarationValues{
                            members: move nothing_m,
                            relies_on: std.array_list.Managed(Sym).init(_.allocator),
                            may_store_over_members: true,
                        };
                        defer nothing.~init();
                        _.known.keep(next, &nothing)?;
                    },
                }
            } else {
                defer computed.~init();
                _.known.keep(next, &computed)?;
            }
        }
    }

    fn computeValues(key: DeclarationKey, asked_for_out: *(DeclarationKey?)): DeclarationValues! {
        const range = _.host.enum_range_fn(_.host.ctx, key.file, key.declaration);
        let values = std.array_list.Managed(MemberValue?).init(_.allocator);
        errdefer values.deinit();
        let relies_on = std.array_list.Managed(Sym).init(_.allocator);
        errdefer relies_on.deinit();

        let may_store_over = false;
        let counted: f64? = 0.0;
        let known_to = KnownTo.EveryTranspiler;
        let asked_for: DeclarationKey? = null;

        let mi: u32 = 0;
        while (mi < range.len) : (mi += 1) {
            const info = _.host.enum_member_info_fn(_.host.ctx, key.file, range.start + mi);
            let val: KnownConstant? = null;
            if (info.has_computed_name) {
                val = null;
            } else if (info.init_expr != EXPR_NONE) {
                known_to = .EveryTranspiler;
                const init_ctx = InitializersCtx{
                    file: key.file,
                    declaration: key.declaration,
                    earlier: values.items,
                    named: key.named,
                    known_to: &known_to,
                    relies_on: &relies_on,
                    asked_for: &asked_for,
                };
                val = _.evaluate(init_ctx, info.init_expr);
                if (asked := asked_for) {
                    asked_for_out.* = asked;
                    break;
                }
            } else if (c := counted) {
                val = KnownConstant{ .Number = c };
            }

            counted = null;
            if (v := val) {
                switch (v) {
                    .Number num => {
                        if (known_to != .BuildAlone) counted = num + 1.0;
                    },
                    else => {},
                }
            }
            const holds_num = if (v := val) switch (v) { .Number => true, else => false } else false;
            const holds_str = info.init_expr != EXPR_NONE && isWrittenAsString(_.host, key.file, info.init_expr);
            if (!holds_num && !holds_str) may_store_over = true;

            if (v := val) {
                values.append(MemberValue{ value: v, known_to: known_to })?;
            } else {
                values.append(null)?;
            }
        }

        return DeclarationValues{
            members: move values,
            relies_on: move relies_on,
            may_store_over_members: may_store_over,
        };
    }

    fn evaluate(initializers: InitializersCtx, expression: ExprId): KnownConstant? {
        const val = _.evaluateConstant(initializers, expression) ?? return null;
        return switch (val) {
            .Number => val,
            .String => val,
            else => null,
        };
    }

    fn isTruthy(val: KnownConstant): bool? {
        const negated = _.host.apply_unary_fn(_.host.ctx, .Not, val) ?? return null;
        return switch (negated) {
            .Boolean is_falsy => !is_falsy,
            else => null,
        };
    }

    fn evaluateConstant(initializers: InitializersCtx, expression: ExprId): KnownConstant? {
        let right_ops = std.array_list.Managed(RightOperand).init(_.allocator);
        defer right_ops.deinit();

        let leftmost = _.host.skip_type_assertions_fn(_.host.ctx, initializers.file, expression);
        let value: KnownConstant = KnownConstant{ .Undefined = {} };

        while (true) {
            const folded = _.host.folded_constant_fn(_.host.ctx, initializers.file, leftmost);
            switch (folded) {
                .Constant c => {
                    if (_.host.is_const_in_bun_run_fn(_.host.ctx, initializers.file, leftmost)) {
                        initializers.restOn(.EveryTranspiler);
                    } else if (_.host.is_const_under_minify_fn(_.host.ctx, initializers.file, leftmost)) {
                        initializers.restOn(.BunRun);
                    } else {
                        initializers.restOn(.BuildAlone);
                    }
                    value = c;
                    break;
                },
                .ConstantOutsideDeadZone c => {
                    if (_.host.is_const_under_minify_fn(_.host.ctx, initializers.file, leftmost)) {
                        const k: KnownTo = if (_.host.is_const_in_bun_run_fn(_.host.ctx, initializers.file, leftmost)) .EveryTranspiler else .BunRun;
                        initializers.restOn(k);
                        value = c;
                        break;
                    }
                },
                .None => {},
            }
            if (bin := _.host.binary_expr_fn(_.host.ctx, initializers.file, leftmost)) {
                right_ops.append(RightOperand{ op: bin.op, right: bin.right }) catch return null;
                leftmost = _.host.skip_type_assertions_fn(_.host.ctx, initializers.file, bin.left);
                continue;
            }
            value = _.evaluateOperand(initializers, leftmost) ?? return null;
            break;
        }

        while (right_ops.items.len > 0) {
            const rop = right_ops.items[right_ops.items.len - 1];
            right_ops.items.len -= 1;

            let takes_right: bool? = null;
            switch (rop.op) {
                .And => { takes_right = _.isTruthy(value) ?? return null; },
                .Or => { takes_right = !(_.isTruthy(value) ?? return null); },
                .Nullish => {
                    takes_right = switch (value) {
                        .Null => true,
                        .Undefined => true,
                        else => false,
                    };
                },
                else => {},
            }
            if (tr := takes_right) {
                if (tr) value = _.evaluateConstant(initializers, rop.right) ?? return null;
            } else {
                const rhs = _.evaluateConstant(initializers, rop.right) ?? return null;
                if (!_.host.is_computed_by_transpiler_fn(_.host.ctx, rop.op, value, rhs)) {
                    initializers.restOn(.BuildAlone);
                }
                value = _.host.apply_binary_fn(_.host.ctx, rop.op, value, rhs, MAX_FOLDED_STRING_BYTES) ?? return null;
            }
        }
        return value;
    }

    fn evaluateOperand(initializers: InitializersCtx, expression: ExprId): KnownConstant? {
        const file = initializers.file;
        if (u := _.host.unary_expr_fn(_.host.ctx, file, expression)) {
            if (u.op == .Plus || u.op == .Minus || u.op == .BitNot) {
                const op_val = _.evaluate(initializers, u.operand) ?? return null;
                return _.host.apply_unary_fn(_.host.ctx, u.op, op_val);
            }
            if (u.op == .Not) {
                const op_val = _.evaluateConstant(initializers, u.operand) ?? return null;
                return _.host.apply_unary_fn(_.host.ctx, .Not, op_val);
            }
        }
        if (tpl_exprs := _.host.template_exprs_fn(_.host.ctx, file, expression)) {
            let subs = std.array_list.Managed(KnownConstant).init(_.allocator);
            defer subs.deinit();
            for (sub of tpl_exprs) {
                const sv = _.evaluate(initializers, sub) ?? return null;
                subs.append(sv) catch return null;
            }
            return _.host.apply_template_fn(_.host.ctx, file, expression, subs.items, MAX_FOLDED_STRING_BYTES);
        }
        if (_.host.is_ident_expr_fn(_.host.ctx, file, expression)) {
            const sym = _.host.binding_symbol_fn(_.host.ctx, file, expression) ?? return null;
            const decls = _.host.symbol_decls_fn(_.host.ctx, file, sym);
            if (decls.len != 1) return null;
            const mem = switch (decls[0]) {
                .EnumMember m => m,
                else => return null,
            };
            const owner = _.host.enum_member_owner_fn(_.host.ctx, file, mem);
            if (owner == initializers.declaration) {
                return initializers.findEarlier(_.host, mem);
            }
            const id = _.host.enum_declared_symbol_fn(_.host.ctx, file, owner);
            const enumeration = Sym{ file: file, id: id };
            const info = _.host.enum_member_info_fn(_.host.ctx, file, mem);
            const found = _.findMember(enumeration, info.name) ?? return null;
            return _.evaluateMemberFound(initializers, expression, KnownMemberMatch{
                enumeration: enumeration,
                declaration: found.declaration,
                member: found.member,
            });
        }
        if (_.host.link_no_chain_obj_fn(_.host.ctx, file, expression) != null) {
            if (len_val := _.evaluateLength(initializers, expression)) return len_val;
            return _.evaluateMemberRead(initializers, expression);
        }
        if (cond := _.host.cond_expr_fn(_.host.ctx, file, expression)) {
            const test_val = _.evaluateConstant(initializers, cond.test_expr) ?? return null;
            const truth = _.isTruthy(test_val) ?? return null;
            const arm = if (truth) cond.yes else cond.no;
            return _.evaluateConstant(initializers, arm);
        }
        return null;
    }

    fn evaluateLength(initializers: InitializersCtx, access: ExprId): KnownConstant? {
        const mk = _.host.member_key_fn(_.host.ctx, initializers.file, access) ?? return null;
        if (mk.name != KNOWN_LENGTH) return null;
        const val = _.evaluate(initializers, mk.object) ?? return null;
        const text = switch (val) {
            .String s => s,
            else => return null,
        };
        initializers.restOn(.BuildAlone);
        const len = _.host.wtf8_len_utf16_fn(_.host.ctx, _.host.atom_bytes_fn(_.host.ctx, text));
        return KnownConstant{ .Number = @as(f64, @floatFromInt(len)) };
    }

    fn evaluateMemberRead(initializers: InitializersCtx, access: ExprId): KnownConstant? {
        const found = _.findNamedMember(initializers.file, access) ?? return null;
        return _.evaluateMemberFound(initializers, access, found);
    }

    fn evaluateMemberFound(initializers: InitializersCtx, access: ExprId, found: KnownMemberMatch): KnownConstant? {
        const file = initializers.file;
        const same_file = found.enumeration.file.raw == file.raw;
        if (same_file && found.declaration == initializers.declaration) {
            return initializers.findEarlier(_.host, found.member);
        }
        if (initializers.named == .Own) return null;

        const has_run_before = if (same_file) _.host.is_member_visited_before_fn(_.host.ctx, file, found.member, access) else !_.host.graph_half_fn(_.host.ctx, ModuleRef{ .File = file });
        let other = DeclarationKey{ file: found.enumeration.file, declaration: found.declaration, named: .OwnAndEarlier };
        if (has_run_before) {
            other.named = .OwnAndEarlier;
        } else if (same_file) {
            return null;
        } else {
            other.named = .Own;
        }

        const other_state = _.known.evaluation(other) catch return null;
        const values = switch (other_state) {
            .Done ev => ev,
            else => {
                initializers.asked_for.* = other;
                return null;
            },
        };
        const rw = _.readMember(file, access, found, values) ?? return null;
        initializers.restOn(if (same_file) rw.known_to else .BuildAlone);

        if (rw.read.validity == .WhileObjectIsNotHandedOn) {
            let parts = std.array_list.Managed(Evaluated).init(_.allocator);
            defer parts.deinit();
            const decls = _.host.symbol_decls_fn(_.host.ctx, found.enumeration.file, found.enumeration.id);
            for (d of decls) {
                switch (d) {
                    .Enum eid => {
                        const part_key = DeclarationKey{ file: found.enumeration.file, declaration: eid, named: .OwnAndEarlier };
                        const pstate = _.known.evaluation(part_key) catch return null;
                        switch (pstate) {
                            .Done ev => {
                                if (ev.may_store_over_members) return null;
                                parts.append(ev) catch return null;
                            },
                            else => {
                                initializers.asked_for.* = part_key;
                                return null;
                            },
                        }
                    },
                    else => {},
                }
            }
            initializers.restOn(.BuildAlone);
            appendUniqueSym(initializers.relies_on, found.enumeration) catch return null;
            for (part of parts.items) {
                const slice = _.known.relied_on.items[part.reliedStart()..part.reliedEnd()];
                for (r_sym of slice) {
                    appendUniqueSym(initializers.relies_on, r_sym) catch return null;
                }
            }
        }
        return rw.read.value;
    }
}

fn appendUniqueSym(list: *std.array_list.Managed(Sym), sym: Sym)! {
    for (existing of list.items) {
        if (existing.eql(sym)) return;
    }
    list.append(sym)?;
}
