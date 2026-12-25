// Source: bun-v1.5.0 src/sema/import_sites/named_paths.rs | Eco: standalone
//! Collects module-relative named path candidates, disk-use classification,
//! created paths, and forwarding functions for static asset/path analysis.

pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type StmtId = u32;
pub type PropId = u32;
pub type VarDeclId = u32;
pub type SymbolId = u32;
pub type ListRange = u64;

pub const LONGEST_CHAIN: usize = 6;
pub const LONGEST_PATH: usize = 512;
pub const KNOWN_META_DIR: Atom = 1;
pub const KNOWN_META_DIRNAME: Atom = 2;
pub const KNOWN_META_FILENAME: Atom = 3;
pub const KNOWN_PATH: Atom = 4;
pub const KNOWN_URL: Atom = 5;
pub const KNOWN_GLOBAL_URL: Atom = 6;

pub enum BinOp: u8 { Add, Or, And, Nullish, Other }
pub enum CommonJsVariable: u8 { Module, Exports, Require, Filename, Dirname }
pub enum DiskUse: u8 { Path, WorkingFolder, Program }
pub enum CandidateKind: u8 { HandedOn, NamedByArguments, NeededOnDisk, Started }
pub struct CandidateArg { operand: ExprId = 0, callee: ExprId? = null }

pub struct Candidate {
    operand: ExprId = 0, callee: ExprId? = null, kind: CandidateKind = .HandedOn,
    fn findArgument(): CandidateArg? {
        if (_.kind != .HandedOn) return null;
        return CandidateArg{ operand: _.operand, callee: _.callee };
    }
}

pub struct NamedPath {
    operand: ExprId = 0, callee: ExprId? = null, path: Atom = 0,
    is_passed_to_package: bool = false, needed_on_disk: DiskUse? = null,
}

pub struct Passes { awaited_imports: bool = true, wrappers: bool = true, variables_assigned_once: bool = false }
pub struct DotInfo { obj: ExprId = 0, name: Atom = 0 }
pub struct AssignInfo { has_op: bool = false, value: ExprId = 0 }
pub struct BinaryInfo { op: BinOp = .Other, left: ExprId = 0 }
pub struct CallInfo { callee: ExprId = 0, args: ListRange = 0 }
pub struct MemberKeyName { obj: ExprId = 0, name: Atom = 0 }
pub struct ModuleReads { paths: []const Atom = [], open_parameters: []const SymbolId = [] }

pub union(enum) ExprKind {
    Call: CallId, New: CallId, TaggedTemplate: CallId, Dot: DotInfo, Index: ExprId, Ident: Atom,
    Template: ListRange, Binary: BinaryInfo, Object: void, Array: void, Spread: void,
    Assign: AssignInfo, Cond: void, Await: ExprId, ImportMeta: void, Other: void,
}

pub union(enum) Parent { Expr: ExprId, VarInit: VarDeclId, Stmt: StmtId, Prop: PropId, None: void, Other: void }
pub union(enum) Binding { Symbol: SymbolId, Other: void }
pub union(enum) BindingInitializer { Expression: ExprId, PatternProperty: ExprId, Other: void }

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn pushByte(*_, b: u8) { let one: [1]u8 = [ b ]; _.extendSlice(one[0..1]); }
    fn extendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
            while (nc < needed) nc *= 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val..needed], data); }
        _.len_val = needed;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct CandidateVec {
    ptr: ([*]Candidate!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const Candidate { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Candidate = undefined; return e[0..0]; }
    fn push(*_, item: Candidate) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(Candidate, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct NamedPathVec {
    ptr: ([*]NamedPath!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const NamedPath { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]NamedPath = undefined; return e[0..0]; }
    fn push(*_, item: NamedPath) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(NamedPath, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct U32Vec {
    ptr: ([*]u32!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn contains(v: u32): bool { for (it of _.slice()) { if (it == v) return true; } return false; }
    fn push(*_, item: u32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn pushUnique(*_, item: u32): bool { if (_.contains(item)) return false; _.push(item); return true; }
    fn pop(*_): u32? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn sortAsc(*_) {
        if (_.len_val < 2) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            const key = unsafe { _.ptr.?[i] };
            let j: usize = i;
            while (j > 0 && unsafe { _.ptr.?[j - 1] } > key) : (j -= 1) { unsafe { _.ptr.?[j] = _.ptr.?[j - 1]; } }
            unsafe { _.ptr.?[j] = key; }
        }
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct SliceVec {
    ptr: ([*][]const u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0][]const u8 = undefined; return e[0..0]; }
    fn push(*_, item: []const u8) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc([]const u8, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct FuncCallPair { function: SymbolId = 0, call: CallId = 0 }

pub struct FuncCallVec {
    ptr: ([*]FuncCallPair!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const FuncCallPair { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]FuncCallPair = undefined; return e[0..0]; }
    fn push(*_, item: FuncCallPair) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(FuncCallPair, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub type OptAtom = Atom?;
pub type OptExprId = ExprId?;
pub type OptMemberKeyName = MemberKeyName?;
pub type OptAtomSlice = ([]const Atom)?;
pub type OptSymbolId = SymbolId?;

pub const ExprCountFn = *const fn (*const void!) u32;
pub const ExprKindFn = *const fn (*const void!, ExprId) ExprKind;
pub const CallInfoFn = *const fn (*const void!, CallId) CallInfo;
pub const RangeExprsFn = *const fn (*const void!, ListRange) []const ExprId;
pub const TemplateFirstTextFn = *const fn (*const void!, ListRange) OptAtom;
pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const TypeAssertOperandFn = *const fn (*const void!, ExprId) OptExprId;
pub const SkipToCalledFn = *const fn (*const void!, ExprId) ExprId;
pub const ParentOfExprFn = *const fn (*const void!, ExprId) Parent;
pub const IsVarDeclExportedFn = *const fn (*const void!, VarDeclId) bool;
pub const IsStmtReturnFn = *const fn (*const void!, StmtId) bool;
pub const PropKeyNameFn = *const fn (*const void!, PropId) OptAtom;
pub const MemberKeyNameFn = *const fn (*const void!, ExprId) OptMemberKeyName;
pub const BindingFn = *const fn (*const void!, ExprId) Binding;
pub const BindingInitFn = *const fn (*const void!, SymbolId) BindingInitializer;
pub const FollowInitFn = *const fn (*const void!, ExprId, ExprId) ExprId;
pub const IsFreeCjsFn = *const fn (*const void!, ExprId, CommonJsVariable) bool;
pub const IsFreeNameFn = *const fn (*const void!, ExprId, Atom) bool;
pub const NamesOwnUrlFn = *const fn (*const void!, ExprId) bool;
pub const OpensReadOnlyFn = *const fn (*const void!, ExprId?) bool;
pub const IsBunFuncFn = *const fn (*const void!, ExprId, []const []const u8) bool;
pub const IsFsFuncFn = *const fn (*const void!, ExprId, []const []const u8) bool;
pub const ConstantStringFn = *const fn (*const void!, ExprId) OptAtom;
pub const AtomsBytesFn = *const fn (*const void!, Atom) []const u8;
pub const AtomsInternFn = *const fn (*const void!, []const u8) Atom;
pub const FindMembersBelowModFn = *const fn (*const void!, ExprId, []const []const u8, bool, Passes) OptAtomSlice;

pub struct ScanInputs {
    ctx: *const void!,
    expr_count: ExprCountFn, expr_kind: ExprKindFn, call_info: CallInfoFn, range_exprs: RangeExprsFn,
    template_first_text: TemplateFirstTextFn, skip_type_assertions: SkipTypeAssertFn,
    type_assertion_operand: TypeAssertOperandFn, skip_to_called: SkipToCalledFn, parent_of_expr: ParentOfExprFn,
    is_var_decl_exported: IsVarDeclExportedFn, is_stmt_return: IsStmtReturnFn, prop_key_name: PropKeyNameFn,
    member_key_name: MemberKeyNameFn, binding: BindingFn, binding_initializer: BindingInitFn,
    follow_initialized_bindings: FollowInitFn, is_free_cjs: IsFreeCjsFn, is_free_name: IsFreeNameFn,
    names_own_url: NamesOwnUrlFn, opens_for_reading_only: OpensReadOnlyFn, is_bun_function: IsBunFuncFn,
    is_fs_function: IsFsFuncFn, constant_string: ConstantStringFn, atoms_bytes: AtomsBytesFn,
    atoms_intern: AtomsInternFn, find_members_below_module: FindMembersBelowModFn,
}

pub const FindModuleReadsFn = *const fn (*const void!, ExprId) ModuleReads;
pub const FindFilesNamedFn = *const fn (*const void!, ExprId) []const Atom;
pub const FindFunctionOfFn = *const fn (*const void!, SymbolId) OptSymbolId;

pub struct TextsOfFile {
    ctx: *const void!,
    find_module_relative_reads: FindModuleReadsFn,
    find_files_named: FindFilesNamedFn,
    find_function_of: FindFunctionOfFn,
}

pub fn collectCandidates(inputs: ScanInputs, e: ExprId, candidates: *CandidateVec, created: *U32Vec) {
    const kind = inputs.expr_kind(inputs.ctx, e);
    let call_id: CallId = 0;
    let is_new = false;
    switch (kind) {
        .Call => |cid| { call_id = cid; },
        .New => |cid| { call_id = cid; is_new = true; },
        .TaggedTemplate => |cid| {
            const tcall = inputs.call_info(inputs.ctx, cid);
            const tcallee = inputs.skip_to_called(inputs.ctx, tcall.callee);
            const targs = inputs.range_exprs(inputs.ctx, tcall.args);
            let has_own = false;
            for (arg of targs) {
                if (leadsToOwnFolder(inputs, arg, LONGEST_CHAIN)) { has_own = true; break; }
            }
            if (has_own && isShell(inputs, tcallee)) addOperandsNeededOnDisk(inputs, tcallee, targs, candidates);
            return;
        },
        .Dot => |dot| {
            if (!isOwnPathName(dot.name)) return;
            if (isHandedOn(inputs, e) && leadsToOwnFolder(inputs, e, LONGEST_CHAIN)) {
                candidates.push(Candidate{ operand: e, callee: null, kind: .HandedOn });
            }
            return;
        },
        .Ident, .Template => {
            if (isHandedOn(inputs, e) && leadsToOwnFolder(inputs, e, LONGEST_CHAIN)) {
                candidates.push(Candidate{ operand: e, callee: null, kind: .HandedOn });
            }
            return;
        },
        .Binary => |bin| {
            if (bin.op == .Add && isHandedOn(inputs, e) && leadsToOwnFolder(inputs, e, LONGEST_CHAIN)) {
                candidates.push(Candidate{ operand: e, callee: null, kind: .HandedOn });
            }
            return;
        },
        else => { return; },
    }

    const call = inputs.call_info(inputs.ctx, call_id);
    const args = inputs.range_exprs(inputs.ctx, call.args);
    let names_own_folder = false;
    for (arg of args) { if (leadsToOwnFolder(inputs, arg, LONGEST_CHAIN)) names_own_folder = true; }
    if (!names_own_folder && !leadsToOwnFolder(inputs, e, LONGEST_CHAIN)) return;

    const callee = inputs.skip_to_called(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, call.callee));
    if (isPathFunction(inputs, callee)) {
        if (isHandedOn(inputs, e)) candidates.push(Candidate{ operand: e, callee: null, kind: .HandedOn });
        return;
    }
    if (needsPathsOnDisk(inputs, callee)) {
        let rest_start: usize = 0;
        if (startsProgram(inputs, callee) && args.len > 0) {
            if (leadsToOwnFolder(inputs, args[0], LONGEST_CHAIN)) {
                candidates.push(Candidate{ operand: args[0], callee: callee, kind: .Started });
            }
            rest_start = 1;
        }
        addOperandsNeededOnDisk(inputs, callee, args[rest_start..], candidates);
        return;
    }
    const second_arg: ExprId? = if (args.len > 1) args[1] else null;
    const node_sqlite: [1][]const u8 = [ "node:sqlite" ];
    if (is_new && namesFunctionOf(inputs, callee, node_sqlite[0..1]) && inputs.opens_for_reading_only(inputs.ctx, second_arg)) {
        const first_slice = if (args.len > 0) args[0..1] else args[0..0];
        addOperandsNeededOnDisk(inputs, callee, first_slice, candidates);
        return;
    }
    const db_mods: [2][]const u8 = [ "bun:sqlite", "node:sqlite" ];
    if (is_new && namesFunctionOf(inputs, callee, db_mods[0..2]) && !inputs.opens_for_reading_only(inputs.ctx, second_arg)) {
        if (args.len > 0) created.push(args[0]);
    }
    for (arg of args) {
        if (leadsToOwnFolder(inputs, arg, LONGEST_CHAIN)) {
            candidates.push(Candidate{ operand: arg, callee: callee, kind: .HandedOn });
        }
    }
    if (names_own_folder) {
        candidates.push(Candidate{ operand: e, callee: callee, kind: .NamedByArguments });
    }
}

pub fn isPathKeptForLater(inputs: ScanInputs, e: ExprId): bool {
    const cid = switch (inputs.expr_kind(inputs.ctx, e)) { .Call => |c| c, else => return false };
    const is_kept = switch (inputs.parent_of_expr(inputs.ctx, e)) {
        .Expr => |above| switch (inputs.expr_kind(inputs.ctx, above)) { .Object, .Array => true, else => false },
        .VarInit => !isHandedOn(inputs, e),
        .None => false,
        else => true,
    };
    if (!is_kept) return false;
    const call = inputs.call_info(inputs.ctx, cid);
    return isPathFunction(inputs, inputs.skip_to_called(inputs.ctx, call.callee))
        && leadsToOwnFolder(inputs, e, LONGEST_CHAIN);
}

fn isOwnPathName(name: Atom): bool {
    return name == KNOWN_META_DIR || name == KNOWN_META_DIRNAME || name == KNOWN_META_FILENAME
        || name == KNOWN_PATH || name == KNOWN_URL;
}

fn addOperandsNeededOnDisk(inputs: ScanInputs, callee: ExprId, operands: []const ExprId, candidates: *CandidateVec) {
    for (op of operands) {
        if (leadsToOwnFolder(inputs, op, LONGEST_CHAIN)) {
            candidates.push(Candidate{ operand: op, callee: callee, kind: .NeededOnDisk });
        }
    }
}

pub fn findDatabaseRead(inputs: ScanInputs, e: ExprId): ExprId? {
    const cid = switch (inputs.expr_kind(inputs.ctx, e)) { .New => |c| c, else => return null };
    const call = inputs.call_info(inputs.ctx, cid);
    const args = inputs.range_exprs(inputs.ctx, call.args);
    if (args.len == 0) return null;
    const second_arg: ExprId? = if (args.len > 1) args[1] else null;
    const reads_alone = inputs.opens_for_reading_only(inputs.ctx, second_arg);
    const callee = inputs.skip_type_assertions(inputs.ctx, call.callee);
    const bun_sqlite: [1][]const u8 = [ "bun:sqlite" ];
    if (reads_alone && namesFunctionOf(inputs, callee, bun_sqlite[0..1])) return args[0];
    return null;
}

fn isHandedOn(inputs: ScanInputs, start: ExprId): bool {
    let e = start;
    let step: usize = 0;
    while (step < LONGEST_CHAIN) : (step += 1) {
        const above = switch (inputs.parent_of_expr(inputs.ctx, e)) {
            .Expr => |a| a,
            .VarInit => |decl| return inputs.is_var_decl_exported(inputs.ctx, decl),
            .Stmt => |stmt| return inputs.is_stmt_return(inputs.ctx, stmt),
            .None => return false,
            else => return true,
        };
        switch (inputs.expr_kind(inputs.ctx, above)) {
            .Array => { return true; },
            .Assign => |a| { return !a.has_op && a.value == e; },
            .Cond => { e = above; },
            .Binary => |bin| {
                if (bin.op == .Or || bin.op == .And || bin.op == .Nullish) { e = above; } else return false;
            },
            else => {
                if (inputs.type_assertion_operand(inputs.ctx, above) != null) { e = above; } else return false;
            },
        }
    }
    return true;
}

pub fn findNamedPaths(inputs: ScanInputs, texts: TextsOfFile, candidate: Candidate, named: *NamedPathVec) {
    const receiver: ExprId? = switch (candidate.kind) {
        .NamedByArguments, .Started => null,
        .HandedOn, .NeededOnDisk => findReceiver(inputs, candidate),
    };
    const is_passed_to_package = if (r := receiver) comesFromPackage(inputs, r, LONGEST_CHAIN) else false;
    const disk_needed = candidate.kind == .NeededOnDisk
        || (if (r := receiver) needsPathsOnDisk(inputs, r) else false);
    let needed_on_disk: DiskUse? = null;
    if (disk_needed) {
        needed_on_disk = if (becomesWorkingFolder(inputs, candidate)) .WorkingFolder else .Path;
    } else if (candidate.kind == .Started) {
        needed_on_disk = .Program;
    }
    if (candidate.kind != .NamedByArguments) {
        const paths = if (needed_on_disk == .WorkingFolder)
            texts.find_module_relative_reads(texts.ctx, candidate.operand).paths
        else
            texts.find_files_named(texts.ctx, candidate.operand);
        for (p of paths) {
            named.push(NamedPath{
                operand: candidate.operand, callee: candidate.callee, path: p,
                is_passed_to_package: is_passed_to_package, needed_on_disk: needed_on_disk,
            });
        }
        return;
    }
    const cid = switch (inputs.expr_kind(inputs.ctx, candidate.operand)) { .Call => |c| c, .New => |c| c, else => return };
    const call = inputs.call_info(inputs.ctx, cid);
    const args = inputs.range_exprs(inputs.ctx, call.args);
    let folders = SliceVec{};
    let below = ByteBuf{};
    for (raw_arg of args) {
        const arg = inputs.skip_type_assertions(inputs.ctx, raw_arg);
        switch (inputs.expr_kind(inputs.ctx, arg)) { .Spread => { return; }, else => {} }
        if (text := findText(inputs, arg)) {
            if (!isRelativePath(text) || below.len() + text.len > LONGEST_PATH) continue;
            if (below.len() > 0) below.pushByte('/');
            below.extendSlice(text);
        } else if (folders.len_val == 0 && leadsToOwnFolder(inputs, arg, LONGEST_CHAIN)) {
            const source = inputs.follow_initialized_bindings(inputs.ctx, arg, arg);
            if (inputs.names_own_url(inputs.ctx, source)) {
                folders.push(".");
            } else {
                const reads = texts.find_module_relative_reads(texts.ctx, arg);
                for (fp of reads.paths) folders.push(inputs.atoms_bytes(inputs.ctx, fp));
            }
        }
    }
    if (below.len() == 0) return;
    for (folder of folders.slice()) {
        let joined = ByteBuf{};
        joined.extendSlice(folder);
        joined.pushByte('/');
        joined.extendSlice(below.slice());
        const interned = inputs.atoms_intern(inputs.ctx, joined.slice());
        named.push(NamedPath{
            operand: candidate.operand, callee: candidate.callee, path: interned,
            is_passed_to_package: is_passed_to_package, needed_on_disk: needed_on_disk,
        });
    }
}

pub fn addForwardingFunctions(inputs: ScanInputs, texts: TextsOfFile, reading: *U32Vec) {
    let calls = FuncCallVec{};
    const total = inputs.expr_count(inputs.ctx);
    let expr: u32 = 0;
    while (expr < total) : (expr += 1) {
        const cid = switch (inputs.expr_kind(inputs.ctx, expr)) { .Call => |c| c, else => continue };
        const cinfo = inputs.call_info(inputs.ctx, cid);
        const callee = inputs.skip_type_assertions(inputs.ctx, cinfo.callee);
        switch (inputs.expr_kind(inputs.ctx, callee)) {
            .Ident => {
                switch (inputs.binding(inputs.ctx, callee)) {
                    .Symbol => |func| calls.push(FuncCallPair{ function: func, call: cid }),
                    .Other => {},
                }
            },
            else => {},
        }
    }
    let known = U32Vec{};
    let pending = U32Vec{};
    for (sym of reading.slice()) { if (known.pushUnique(sym)) pending.push(sym); }
    while (func := pending.pop()) {
        for (pair of calls.slice()) {
            if (pair.function != func) continue;
            const pinfo = inputs.call_info(inputs.ctx, pair.call);
            for (arg of inputs.range_exprs(inputs.ctx, pinfo.args)) {
                const open = texts.find_module_relative_reads(texts.ctx, arg).open_parameters;
                for (param of open) {
                    if (owner := texts.find_function_of(texts.ctx, param)) {
                        if (known.pushUnique(owner)) pending.push(owner);
                    }
                }
            }
        }
    }
    known.sortAsc();
    reading.len_val = 0;
    for (sym of known.slice()) reading.push(sym);
}

fn findText(inputs: ScanInputs, e: ExprId): ([]const u8)? {
    if (atom := inputs.constant_string(inputs.ctx, e)) return inputs.atoms_bytes(inputs.ctx, atom);
    return null;
}

pub fn isRelativePath(text: []const u8): bool {
    if (text.len == 0 || text[0] == '/') return false;
    if (std.mem.indexOf(u8, text, "://") != null) return false;
    for (b of text) {
        if (b < ' ' || b == '*' || b == '?' || b == '#' || b == '<' || b == '>' || b == '|' || b == '"') return false;
    }
    return true;
}

pub fn findPathsCreated(inputs: ScanInputs, texts: TextsOfFile, operand: ExprId, created: *U32Vec) {
    if (!leadsToOwnFolder(inputs, operand, LONGEST_CHAIN)) return;
    const paths = texts.find_files_named(texts.ctx, operand);
    if (paths.len > 0) { for (p of paths) created.push(p); return; }
    const written = inputs.follow_initialized_bindings(inputs.ctx, operand, operand);
    const cid = switch (inputs.expr_kind(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, written))) {
        .Call => |c| c,
        else => { return; },
    };
    const cinfo = inputs.call_info(inputs.ctx, cid);
    const cargs = inputs.range_exprs(inputs.ctx, cinfo.args);
    if (cargs.len == 0) return;
    const first = cargs[0];
    let segs = SliceVec{};
    let i: usize = 1;
    while (i < cargs.len) : (i += 1) {
        const text_opt = findText(inputs, inputs.skip_type_assertions(inputs.ctx, cargs[i]));
        if (text_opt == null) break;
        if (isRelativePath(text_opt.?)) segs.push(text_opt.?);
    }
    const reads = texts.find_module_relative_reads(texts.ctx, first);
    for (folder_atom of reads.paths) {
        const folder = inputs.atoms_bytes(inputs.ctx, folder_atom);
        if (!std.mem.eql(u8, folder, ".") || segs.len_val > 0) {
            let joined = ByteBuf{};
            joined.extendSlice(folder);
            for (seg of segs.slice()) { joined.pushByte('/'); joined.extendSlice(seg); }
            created.push(inputs.atoms_intern(inputs.ctx, joined.slice()));
        }
    }
}

fn findReceiver(inputs: ScanInputs, candidate: Candidate): ExprId? {
    if (candidate.callee != null) return candidate.callee;
    let e = candidate.operand;
    let step: usize = 0;
    while (step < LONGEST_CHAIN) : (step += 1) {
        e = switch (inputs.parent_of_expr(inputs.ctx, e)) { .Expr => |above| above, else => return null };
        switch (inputs.expr_kind(inputs.ctx, e)) {
            .Call => |cid| { return inputs.call_info(inputs.ctx, cid).callee; },
            .New => |cid| { return inputs.call_info(inputs.ctx, cid).callee; },
            .Object, .Array, .Spread, .Cond => {},
            .Binary => |bin| { if (bin.op != .Or && bin.op != .And && bin.op != .Nullish) return null; },
            else => { if (inputs.type_assertion_operand(inputs.ctx, e) == null) return null; },
        }
    }
    return null;
}

fn startsProcess(inputs: ScanInputs, raw_callee: ExprId): bool {
    const proc_mods: [2][]const u8 = [ "child_process", "node:child_process" ];
    const bun_spawns: [2][]const u8 = [ "spawn", "spawnSync" ];
    const callee = inputs.skip_to_called(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, raw_callee));
    if (namesFunctionOf(inputs, callee, proc_mods[0..2]) || inputs.is_bun_function(inputs.ctx, callee, bun_spawns[0..2])) {
        return true;
    }
    const made = inputs.follow_initialized_bindings(inputs.ctx, callee, callee);
    const cid = switch (inputs.expr_kind(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, made))) {
        .Call => |c| c,
        else => return false,
    };
    const call = inputs.call_info(inputs.ctx, cid);
    const maker = inputs.skip_to_called(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, call.callee));
    const prom_mods: [2][]const u8 = [ "util", "node:util" ];
    if (!namesFunctionOf(inputs, maker, prom_mods[0..2])) return false;
    const args = inputs.range_exprs(inputs.ctx, call.args);
    return args.len > 0 && namesFunctionOf(inputs, args[0], proc_mods[0..2]);
}

fn startsProgram(inputs: ScanInputs, raw_callee: ExprId): bool {
    const proc_mods: [2][]const u8 = [ "child_process", "node:child_process" ];
    const callee = inputs.skip_to_called(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, raw_callee));
    const passes = Passes{ awaited_imports: true, wrappers: true, variables_assigned_once: false };
    const names_opt = inputs.find_members_below_module(inputs.ctx, callee, proc_mods[0..2], false, passes);
    if (names := names_opt) {
        for (a of names) {
            const s = inputs.atoms_bytes(inputs.ctx, a);
            if (std.mem.eql(u8, s, "execFile") || std.mem.eql(u8, s, "execFileSync")
                || std.mem.eql(u8, s, "spawn") || std.mem.eql(u8, s, "spawnSync")) return true;
        }
    }
    return false;
}

fn becomesWorkingFolder(inputs: ScanInputs, candidate: Candidate): bool {
    if (callee := candidate.callee) return findShellCommand(inputs, callee) != null;
    let e = candidate.operand;
    let step: usize = 0;
    while (step < LONGEST_CHAIN) : (step += 1) {
        e = switch (inputs.parent_of_expr(inputs.ctx, e)) {
            .Expr => |above| above,
            .Prop => |prop| {
                if (name := inputs.prop_key_name(inputs.ctx, prop)) return std.mem.eql(u8, inputs.atoms_bytes(inputs.ctx, name), "cwd");
                return false;
            },
            else => return false,
        };
        switch (inputs.expr_kind(inputs.ctx, e)) { .Array, .Call, .New => { return false; }, else => {} }
    }
    return false;
}

fn isShell(inputs: ScanInputs, callee: ExprId): bool {
    const dollar: [1][]const u8 = [ "$" ];
    return inputs.is_bun_function(inputs.ctx, callee, dollar[0..1]);
}

fn findShellCommand(inputs: ScanInputs, callee: ExprId): ExprId? {
    const mk_opt = inputs.member_key_name(inputs.ctx, callee);
    if (mk_opt == null) return null;
    const mk = mk_opt.?;
    const command = inputs.skip_type_assertions(inputs.ctx, mk.obj);
    const cid = switch (inputs.expr_kind(inputs.ctx, command)) { .TaggedTemplate => |c| c, else => return null };
    const call = inputs.call_info(inputs.ctx, cid);
    if (std.mem.eql(u8, inputs.atoms_bytes(inputs.ctx, mk.name), "cwd")
        && isShell(inputs, inputs.skip_to_called(inputs.ctx, call.callee))) return command;
    return null;
}

fn needsPathsOnDisk(inputs: ScanInputs, callee: ExprId): bool {
    const called = inputs.skip_to_called(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, callee));
    const build_arr: [1][]const u8 = [ "build" ];
    const watch_arr: [1][]const u8 = [ "watch" ];
    return startsProcess(inputs, callee)
        || inputs.is_bun_function(inputs.ctx, called, build_arr[0..1])
        || inputs.is_fs_function(inputs.ctx, called, watch_arr[0..1])
        || findShellCommand(inputs, called) != null;
}

fn comesFromPackage(inputs: ScanInputs, raw_e: ExprId, steps_left: usize): bool {
    if (steps_left == 0) return false;
    const next_steps = steps_left - 1;
    const e = inputs.skip_to_called(inputs.ctx, inputs.skip_type_assertions(inputs.ctx, raw_e));
    const passes = Passes{ awaited_imports: true, wrappers: true, variables_assigned_once: false };
    let empty_mods: [0][]const u8 = undefined;
    if (inputs.find_members_below_module(inputs.ctx, e, empty_mods[0..0], true, passes) != null) return true;
    return switch (inputs.expr_kind(inputs.ctx, e)) {
        .Dot => |dot| comesFromPackage(inputs, dot.obj, next_steps),
        .Index => |obj| comesFromPackage(inputs, obj, next_steps),
        .Call => |cid| comesFromPackage(inputs, inputs.call_info(inputs.ctx, cid).callee, next_steps),
        .New => |cid| comesFromPackage(inputs, inputs.call_info(inputs.ctx, cid).callee, next_steps),
        .Await => |awaited| comesFromPackage(inputs, awaited, next_steps),
        .Ident => switch (inputs.binding(inputs.ctx, e)) {
            .Symbol => |sym| switch (inputs.binding_initializer(inputs.ctx, sym)) {
                .Expression => |src| comesFromPackage(inputs, src, next_steps),
                .PatternProperty => |src| comesFromPackage(inputs, src, next_steps),
                .Other => false,
            },
            .Other => false,
        },
        else => false,
    };
}

pub fn namesPackage(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    const first = specifier[0];
    if (first == '.' || first == '/' || first == '#') return false;
    if (std.mem.indexOfScalar(u8, specifier, ':') != null) return false;
    const slash = std.mem.indexOfScalar(u8, specifier, '/');
    const pkg = if (slash != null) specifier[0..slash.?] else specifier;
    return !isBuiltinModule(pkg);
}

pub fn isBuiltinModule(name: []const u8): bool {
    const builtins: [40][]const u8 = [
        "assert", "async_hooks", "buffer", "bun", "child_process", "cluster", "console", "constants",
        "crypto", "dgram", "diagnostics_channel", "dns", "domain", "events", "fs", "http",
        "http2", "https", "inspector", "module", "net", "os", "path", "perf_hooks",
        "process", "punycode", "querystring", "readline", "repl", "stream", "string_decoder", "timers",
        "tls", "tty", "url", "util", "v8", "vm", "worker_threads", "zlib",
    ];
    for (b of builtins) { if (std.mem.eql(u8, name, b)) return true; }
    return false;
}

fn isPathFunction(inputs: ScanInputs, callee: ExprId): bool {
    const path_mods: [6][]const u8 = [ "path", "node:path", "path/posix", "node:path/posix", "url", "node:url" ];
    return inputs.is_free_name(inputs.ctx, callee, KNOWN_GLOBAL_URL) || namesFunctionOf(inputs, callee, path_mods[0..6]);
}

fn namesFunctionOf(inputs: ScanInputs, callee: ExprId, modules: []const []const u8): bool {
    const passes = Passes{ awaited_imports: true, wrappers: true, variables_assigned_once: false };
    return inputs.find_members_below_module(inputs.ctx, callee, modules, false, passes) != null;
}

pub fn mayLeadToOwnFolder(inputs: ScanInputs, e: ExprId): bool { return leadsToOwnFolder(inputs, e, LONGEST_CHAIN); }

fn leadsToOwnFolder(inputs: ScanInputs, raw_e: ExprId, steps_left: usize): bool {
    if (steps_left == 0) return false;
    const next_steps = steps_left - 1;
    const e = inputs.skip_type_assertions(inputs.ctx, raw_e);
    return switch (inputs.expr_kind(inputs.ctx, e)) {
        .Ident => inputs.is_free_cjs(inputs.ctx, e, .Dirname)
            || inputs.is_free_cjs(inputs.ctx, e, .Filename)
            || switch (inputs.binding(inputs.ctx, e)) {
                .Symbol => |sym| switch (inputs.binding_initializer(inputs.ctx, sym)) {
                    .Expression => |src| leadsToOwnFolder(inputs, src, next_steps),
                    else => false,
                },
                .Other => false,
            },
        .Dot => |dot| {
            const obj = inputs.skip_type_assertions(inputs.ctx, dot.obj);
            return switch (inputs.expr_kind(inputs.ctx, obj)) {
                .ImportMeta => true,
                else => inputs.is_free_cjs(inputs.ctx, obj, .Module),
            };
        },
        .Call => |cid| {
            const args = inputs.range_exprs(inputs.ctx, inputs.call_info(inputs.ctx, cid).args);
            return args.len > 0 && leadsToOwnFolder(inputs, args[0], next_steps);
        },
        .New => |cid| {
            const args = inputs.range_exprs(inputs.ctx, inputs.call_info(inputs.ctx, cid).args);
            return args.len > 1 && leadsToOwnFolder(inputs, args[1], next_steps);
        },
        .Template => |exprs| {
            const first_txt = inputs.template_first_text(inputs.ctx, exprs);
            if (first_txt != null && inputs.atoms_bytes(inputs.ctx, first_txt.?).len > 0) return false;
            const items = inputs.range_exprs(inputs.ctx, exprs);
            return items.len > 0 && leadsToOwnFolder(inputs, items[0], next_steps);
        },
        .Binary => |bin| bin.op == .Add && leadsToOwnFolder(inputs, bin.left, next_steps),
        else => false,
    };
}
