// Source: bun-v1.5.0 src/aot/compile/program_reach/functions.rs | Eco: decouple

pub const TOP_LEVEL: u32 = 0;
pub const FileId = u32;
pub const FnId = u32;
pub const ClassId = u32;
pub const MemberId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const PrivateNameId = u32;
pub const SyntheticExportId = u32;

pub enum ModuleKind { SourceText, CommonJs, Data, Other }
pub enum MemberKind { Method, Getter, Setter, Field, Other }
pub enum VarKind { Var, Let, Const, Other }
pub enum BinOp { Instanceof, Other }
pub enum UnOp { Typeof, Other }

pub struct TextSpan { start: u32, end: u32 }
pub union(enum) ModuleRef { File: FileId, Facade: FileId, Inner: FileId, Check: FileId, Runtime: u16, External: u32 }
pub union(enum) FnOwner { Stmt: StmtId, Expr: ExprId, Member: MemberId, Type, None }
pub union(enum) ClassOwner { Stmt: StmtId, Expr: ExprId }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, VarInit: u32, ClassExtends: ClassId, FnBody: FnId, File, None }
pub union(enum) Part { Declarator: u32, Class: ClassId, Statement: StmtId, Bodies, ClassBodies: ClassId, InnerModule: u32 }
pub struct DefinedSym { file: FileId, id: SymbolId }

pub union(enum) Interest {
    Unit: u32,
    Piece: u32,
    Binding: DefinedSym,
    TestedBinding: DefinedSym,
    CalledBinding: DefinedSym,
    CalledOffNamespace: DefinedSym,
    KnownMember: DefinedSym,
    KnownVariable: DefinedSym,
    Lookup: DefinedSym,
    HandedOnObject: DefinedSym,
    Name: struct { export_id: SyntheticExportId, accessed: ModuleRef },
    CalledName: struct { export_id: SyntheticExportId, accessed: ModuleRef },
    LinkedName: struct { export_id: SyntheticExportId, accessed: ModuleRef },
    Export: ModuleRef,
    CalledExport: ModuleRef,
    BoundExport: ModuleRef,
    CalledBoundExport: ModuleRef,
    NamespaceExport: ModuleRef,
    EveryExport: ModuleRef,
    Other,
}

pub struct HeritageSplit { unit: u32, interest: Interest? }
pub struct UnitPlaced { unit: u32, position: u32 }
pub struct PieceEntry { span: TextSpan, unit: u32 }
pub struct FnMeta { has_body: bool, is_ambient: bool, owner: FnOwner }
pub struct UnitRecord {
    part: Part,
    region_around: u32,
    functions: std.array_list.Managed(FnId),
    ~init() { _.functions.deinit(); }
}

pub struct ClassMeta {
    is_ambient: bool,
    has_scope: bool,
    text_start: u32,
    owner: ClassOwner,
    declared_sym: SymbolId,
    members: []const MemberId,
}

pub struct MemberMeta {
    func: FnId?,
    kind: MemberKind,
    is_private: bool,
    private_name: PrivateNameId?,
    span: TextSpan,
}

pub struct ExprMeta {
    span: TextSpan,
    parent: Parent,
    is_instanceof_right: ExprId?,
    is_typeof: bool,
    private_access_name: PrivateNameId?,
}

pub struct StmtMeta {
    span: TextSpan,
    parent: Parent,
    declared_fn: FnId?,
}

pub struct VarDeclMeta {
    kind: VarKind,
    is_ident_pat: bool,
    is_ambient: bool,
    init_symbol: SymbolId?,
}

pub struct ModuleBodyEntry {
    region: u32,
    module: ModuleRef,
    kind: ModuleKind,
    runs_body_once: bool,
    may_be_reevaluated: bool,
}

pub struct FunctionUnitScan {
    allocator: std.mem.Allocator,
    file: FileId,
    has_compiled_components: bool,
    fns: []const FnMeta,
    classes: []const ClassMeta,
    members: []const MemberMeta,
    exprs: []const ExprMeta,
    stmts: []const StmtMeta,
    var_decls: []const VarDeclMeta,
    annex_b_fns: []const FnId,
    stable_symbols: []const bool,
    exported_value_symbols: []const SymbolId,
    fn_declared_symbols: []const SymbolId,
    synthetic_export_owners: []const ModuleRef,
    module_bodies: []const ModuleBodyEntry,
    units: std.array_list.Managed(UnitRecord),
    pieces: std.array_list.Managed(PieceEntry),
    units_placed_by_text: std.array_list.Managed(UnitPlaced),
    unit_of_function: std.AutoHashMap(FnId, u32),
    unit_of_class: std.AutoHashMap(ClassId, u32),
    unit_of_symbol: std.AutoHashMap(SymbolId, u32),
    inner_modules: std.AutoHashMap(FnId, u32),
    units_of_private_names: std.AutoHashMap(PrivateNameId, u32),
    added_interests: std.array_list.Managed(Interest),

    ~init() {
        for (*u of _.units.items) u.~init();
        _.units.deinit();
        _.pieces.deinit();
        _.units_placed_by_text.deinit();
        _.unit_of_function.deinit();
        _.unit_of_class.deinit();
        _.unit_of_symbol.deinit();
        _.inner_modules.deinit();
        _.units_of_private_names.deinit();
        _.added_interests.deinit();
    }

    fn collect_function_units(*_, has_decorators: bool)! {
        let places_of_several = _.find_places_of_several_functions()?;
        defer places_of_several.deinit();
        if (!has_decorators) {
            let cid: usize = 0;
            while (cid < _.classes.len) : (cid += 1) {
                _.add_units_of_class(@intCast(cid), &places_of_several)?;
            }
        }
        let hoisted = std.AutoHashMap(FnId, void).init(_.allocator);
        defer hoisted.deinit();
        for (f of _.annex_b_fns) hoisted.put(f, {})?;

        let fid: usize = 0;
        while (fid < _.fns.len) : (fid += 1) {
            const function: FnId = @intCast(fid);
            const func = _.fns[fid];
            if (!func.has_body
                || func.is_ambient
                || _.unit_of_function.contains(function)
                || _.inner_modules.contains(function))
            {
                continue;
            }
            if (place := _.find_place_of_function(function)) {
                if (places_of_several.contains(place)) continue;
            }
            switch (func.owner) {
                .Stmt => |stmt| {
                    if (!hoisted.contains(function)) _.add_declared_function(function, stmt)?;
                },
                .Expr => |expr| _.add_function_expression(function, expr)?,
                .Member, .Type, .None => {},
            }
        }
    }

    fn find_place_of_function(function: FnId): TextSpan? {
        return switch (_.fns[function].owner) {
            .Expr => |e| _.exprs[e].span,
            .Stmt => |s| _.stmts[s].span,
            .Member => |m| _.members[m].span,
            .Type, .None => null,
        };
    }

    fn find_places_of_several_functions(): (std.AutoHashMap(TextSpan, void))! {
        let seen = std.AutoHashMap(TextSpan, void).init(_.allocator);
        defer seen.deinit();
        let multi = std.AutoHashMap(TextSpan, void).init(_.allocator);
        errdefer multi.deinit();
        let fid: usize = 0;
        while (fid < _.fns.len) : (fid += 1) {
            if (place := _.find_place_of_function(@intCast(fid))) {
                const gop = seen.getOrPut(place)?;
                if (gop.found_existing) multi.put(place, {})?;
            }
        }
        return multi;
    }

    fn place_units(*_) {
        for (placed of _.units_placed_by_text.items) {
            let parent: Parent = .None;
            const funcs = _.units.items[placed.unit].functions.items;
            if (funcs.len > 0 && _.has_compiled_components) {
                switch (_.fns[funcs[0]].owner) {
                    .Expr => |written| parent = _.exprs[written].parent,
                    .Stmt => |declared| parent = _.stmts[declared].parent,
                    else => {},
                }
            }
            const around = _.region_below_position(parent, placed.position, placed.unit);
            _.units.items[placed.unit].region_around = around;
        }
        _.units_placed_by_text.clearRetainingCapacity();
    }

    fn region_below_position(parent: Parent, position: u32, exclude_unit: u32): u32 {
        * = parent;
        let best: u32 = TOP_LEVEL;
        for (p of _.pieces.items) {
            if (p.unit != exclude_unit && p.span.start <= position && position < p.span.end) {
                best = p.unit + 1;
            }
        }
        return best;
    }

    fn add_function(*_, function: FnId, written_at: TextSpan, around: u32?): u32! {
        let fn_list = std.array_list.Managed(FnId).init(_.allocator);
        errdefer fn_list.deinit();
        fn_list.append(function)?;
        const unit: u32 = @intCast(_.units.items.len);
        _.units.append(UnitRecord{
            part: .Bodies,
            region_around: around ?? TOP_LEVEL,
            functions: move fn_list,
        })?;
        _.unit_of_function.put(function, unit)?;
        if (around == null) {
            _.units_placed_by_text.append(UnitPlaced{ unit: unit, position: written_at.start })?;
        }
        _.pieces.append(PieceEntry{ span: written_at, unit: unit })?;
        return unit;
    }

    fn is_in_variable_alone(symbol: SymbolId): bool {
        return _.stable_symbols[symbol] && _.exported_value_symbols[symbol] == symbol;
    }

    fn find_variable_initialized_with(value: ExprId): SymbolId? {
        const parent = _.exprs[value].parent;
        if (parent != .VarInit) return null;
        const node = _.var_decls[parent.VarInit];
        const is_plain = (node.kind == .Var || node.kind == .Let || node.kind == .Const)
            && node.is_ident_pat && !node.is_ambient;
        const sym = node.init_symbol ?? return null;
        if (is_plain && _.stable_symbols[sym]) return sym;
        return null;
    }

    fn find_variable_of_class(class_id: ClassId): SymbolId? {
        const cls = _.classes[class_id];
        return switch (cls.owner) {
            .Stmt => if (_.is_in_variable_alone(cls.declared_sym)) cls.declared_sym else null,
            .Expr => |e| _.find_variable_initialized_with(e),
        };
    }

    fn find_private_name_of_function(member: MemberId): PrivateNameId? {
        const node = _.members[member];
        const fid = node.func ?? return null;
        if (!_.fns[fid].has_body || !node.is_private) return null;
        if (node.kind == .Method || node.kind == .Getter || node.kind == .Setter) {
            return node.private_name;
        }
        return null;
    }

    fn add_units_of_class(*_, class_id: ClassId, places_of_several: *const std.AutoHashMap(TextSpan, void))! {
        const cls = _.classes[class_id];
        if (cls.is_ambient || !cls.has_scope) return;
        if (!_.unit_of_class.contains(class_id)) {
            if (variable := _.find_variable_of_class(class_id)) {
                if (!_.unit_of_symbol.contains(variable)) {
                    const unit: u32 = @intCast(_.units.items.len);
                    _.units.append(UnitRecord{
                        part: Part{ ClassBodies: class_id },
                        region_around: TOP_LEVEL,
                        functions: std.array_list.Managed(FnId).init(_.allocator),
                    })?;
                    _.unit_of_class.put(class_id, unit)?;
                    _.unit_of_symbol.put(variable, unit)?;
                    _.units_placed_by_text.append(UnitPlaced{ unit: unit, position: cls.text_start })?;
                }
            }
        }
        let around: u32? = null;
        if (cu := _.unit_of_class.get(class_id)) around = cu + 1;
        for (mid of cls.members) {
            const pname = _.find_private_name_of_function(mid) ?? continue;
            const node = _.members[mid];
            const fid = node.func ?? continue;
            if (places_of_several.contains(node.span)) continue;
            if (unit := _.units_of_private_names.get(pname)) {
                _.units.items[unit].functions.append(fid)?;
                _.unit_of_function.put(fid, unit)?;
                _.pieces.append(PieceEntry{ span: node.span, unit: unit })?;
            } else {
                const unit = _.add_function(fid, node.span, around)?;
                _.units_of_private_names.put(pname, unit)?;
            }
        }
    }

    fn add_declared_function(*_, function: FnId, statement: StmtId)! {
        const symbol = _.fn_declared_symbols[function];
        const is_decl = _.stmts[statement].declared_fn != null && _.stmts[statement].declared_fn.? == function;
        if (is_decl && _.is_in_variable_alone(symbol) && !_.unit_of_symbol.contains(symbol)) {
            * = _.add_function(function, _.stmts[statement].span, null)?;
        }
    }

    fn add_function_expression(*_, function: FnId, expression: ExprId)! {
        if (variable := _.find_variable_initialized_with(expression)) {
            if (!_.unit_of_symbol.contains(variable)) {
                * = _.add_function(function, _.exprs[expression].span, null)?;
            }
        }
    }

    fn is_only_compared(reference: ExprId, may_test_instances_itself: bool): bool {
        const parent = _.exprs[reference].parent;
        if (parent != .Expr) return false;
        const pnode = _.exprs[parent.Expr];
        if (right := pnode.is_instanceof_right) {
            return right == reference && !may_test_instances_itself;
        }
        return pnode.is_typeof;
    }

    fn split_interest_of_heritage(reference: ExprId, interest: Interest): HeritageSplit? {
        const parent = _.exprs[reference].parent;
        if (parent != .ClassExtends) return null;
        const unit = _.unit_of_class.get(parent.ClassExtends) ?? return null;
        return switch (interest) {
            .Unit => |extended| if (_.units.items[extended].part == .ClassBodies)
                HeritageSplit{ unit: unit, interest: null }
            else
                null,
            .Binding => |def| HeritageSplit{ unit: unit, interest: Interest{ TestedBinding: def } },
            else => null,
        };
    }

    fn holds_code_of(module: ModuleRef): bool {
        return switch (module) {
            .File, .Facade, .Inner => |f| f == _.file,
            .Check, .Runtime, .External => false,
        };
    }

    fn keeps_declaration_of_file(interest: Interest): bool {
        return switch (interest) {
            .Unit, .Piece => |u| switch (_.units.items[u].part) {
                .Bodies, .ClassBodies => false,
                .Declarator, .Class, .Statement, .InnerModule => true,
            },
            .Binding, .TestedBinding, .CalledBinding, .CalledOffNamespace,
            .KnownMember, .KnownVariable, .Lookup, .HandedOnObject => |def| def.file == _.file,
            .Name, .CalledName, .LinkedName => |n| {
                const owner = _.synthetic_export_owners[n.export_id];
                return _.holds_code_of(owner) || _.holds_code_of(n.accessed);
            },
            .Export, .CalledExport, .BoundExport, .CalledBoundExport,
            .NamespaceExport, .EveryExport => |m| _.holds_code_of(m),
            .Other => false,
        };
    }

    fn closures_hold_variables_of(entry: ModuleBodyEntry): bool {
        return switch (entry.module) {
            .File => switch (entry.kind) {
                .CommonJs => !entry.runs_body_once,
                .SourceText => entry.may_be_reevaluated,
                else => false,
            },
            .Inner => !entry.runs_body_once || entry.may_be_reevaluated,
            else => false,
        };
    }

    fn waits_in_body(unit: *const UnitRecord): bool {
        if (unit.part != .Bodies && unit.part != .ClassBodies) return true;
        if (unit.functions.items.len == 0) return false;
        const owner = _.fns[unit.functions.items[0]].owner;
        if (owner != .Stmt) return false;
        return switch (_.stmts[owner.Stmt].parent) {
            .File => true,
            .FnBody => |body| _.inner_modules.contains(body),
            else => false,
        };
    }

    fn region_below_body(initial: u32): u32 {
        let region = initial;
        while (region != TOP_LEVEL) {
            const unit = &_.units.items[region - 1];
            const around = unit.region_around;
            for (mb of _.module_bodies) {
                if (mb.region == around) {
                    if (_.closures_hold_variables_of(mb) && !_.waits_in_body(unit)) return around;
                    return region;
                }
            }
            region = around;
        }
        return region;
    }

    fn add_private_name_of_access(*_, access: ExprId)! {
        if (pname := _.exprs[access].private_access_name) {
            if (unit := _.units_of_private_names.get(pname)) {
                _.added_interests.append(Interest{ Unit: unit })?;
            }
        }
    }
}
