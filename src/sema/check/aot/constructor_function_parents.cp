// Source: bun-v1.5.0 src/sema/check/aot/constructor_function_parents.rs | Eco: standalone
//! Constructor-function parent inference, Tarjan SCC parameter-link closure, and shape completion.
pub type FileId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type ModuleId = u32;
pub type NodeId = u32;
pub type MemberId = u32;
pub type ParamId = u32;
pub type PropId = u32;
pub type Atom = u32;
pub type Sym = u64;
pub type TypeId = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const ATOM_PROTO: Atom = 1;
pub const TYPE_ANY: TypeId = 0;
pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const SYM_CLASS: u64 = 1 << 0;
pub const SYM_TYPE: u64 = 1 << 1;

pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) p[_.len_val + i] = s[i];
        }
        _.len_val += s.len;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub enum FileKind: u8 { Declaration, Code }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum ClassSide: u8 { Instance, Static }
pub enum ObjectMemberKind: u8 { Field, Method }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum QueryLimit: u8 { ConstructorParentsFollowed, FunctionsGivenThis }
pub enum UnknownParent: u8 { Parameter, Value }
pub enum GaveUp: u8 { Unresolved, Limit }
pub enum MemberForm: u8 { Normal, Accessor }

pub struct MemberName {
    atom: Atom = ATOM_NONE,
    fn eql(other: MemberName): bool { return _.atom == other.atom; }
}

pub struct CheckedType { ok: bool = true, ty: TypeId = TYPE_ANY, gave_up: GaveUp = .Unresolved, }

pub struct PositionTypes {
    checked: CheckedType = CheckedType{},
    written: bool = false,
    static fn unwritten(c: CheckedType): PositionTypes {
        return PositionTypes{ checked: c, written: false };
    }
}

pub struct FunctionRef {
    file: FileId = 0, function: FnId = 0,
    fn eql(other: FunctionRef): bool { return _.file == other.file && _.function == other.function; }
}

pub struct ClassRef {
    file: FileId = 0, class_id: ClassId = 0,
    fn eql(other: ClassRef): bool { return _.file == other.file && _.class_id == other.class_id; }
}

pub enum ClassDeclKind: u8 { Function, Class }

pub struct ClassDeclaration {
    kind: ClassDeclKind = .Function,
    func_ref: FunctionRef = FunctionRef{},
    class_ref: ClassRef = ClassRef{},
    static fn fromFunc(f: FunctionRef): ClassDeclaration {
        return ClassDeclaration{ kind: .Function, func_ref: f };
    }
    static fn fromClass(c: ClassRef): ClassDeclaration {
        return ClassDeclaration{ kind: .Class, class_ref: c };
    }
    fn eql(other: ClassDeclaration): bool {
        if (_.kind != other.kind) return false;
        return if (_.kind == .Function) _.func_ref.eql(other.func_ref) else _.class_ref.eql(other.class_ref);
    }
}

pub enum ClassParentKind: u8 { Declared, Library }

pub struct ClassParent {
    kind: ClassParentKind = .Declared,
    decl: ClassDeclaration = ClassDeclaration{},
    static fn declared(d: ClassDeclaration): ClassParent {
        return ClassParent{ kind: .Declared, decl: d };
    }
    static fn library(d: ClassDeclaration): ClassParent {
        return ClassParent{ kind: .Library, decl: d };
    }
    fn eql(other: ClassParent): bool { return _.kind == other.kind && _.decl.eql(other.decl); }
}

pub enum LinkEndKind: u8 { Declaration, LibraryDeclaration, Parameter, Value }

pub struct LinkEnd {
    kind: LinkEndKind = .Value,
    decl: ClassDeclaration = ClassDeclaration{},
    param_fn: FnId = 0, param_idx: u32 = 0,
    static fn declaration(d: ClassDeclaration): LinkEnd {
        return LinkEnd{ kind: .Declaration, decl: d };
    }
    static fn libraryDeclaration(d: ClassDeclaration): LinkEnd {
        return LinkEnd{ kind: .LibraryDeclaration, decl: d };
    }
    static fn parameter(fn_id: FnId, index: u32): LinkEnd {
        return LinkEnd{ kind: .Parameter, param_fn: fn_id, param_idx: index };
    }
    static fn valueEnd(): LinkEnd { return LinkEnd{ kind: .Value }; }
    fn eql(other: LinkEnd): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .Declaration || _.kind == .LibraryDeclaration) return _.decl.eql(other.decl);
        if (_.kind == .Parameter) return _.param_fn == other.param_fn && _.param_idx == other.param_idx;
        return true;
    }
    fn asParent(): ClassParent? {
        if (_.kind == .Declaration) return ClassParent.declared(_.decl);
        if (_.kind == .LibraryDeclaration) return ClassParent.library(_.decl);
        return null;
    }
}

pub enum LinkParentKind: u8 { Named, Unknown, PlainLiteral }

pub struct LinkParent {
    kind: LinkParentKind = .Unknown,
    end: LinkEnd = LinkEnd{},
    static fn named(end: LinkEnd): LinkParent { return LinkParent{ kind: .Named, end: end }; }
    static fn unknown(): LinkParent { return LinkParent{ kind: .Unknown }; }
    static fn plainLiteral(): LinkParent { return LinkParent{ kind: .PlainLiteral }; }
    fn getNamed(): LinkEnd? { return if (_.kind == .Named) _.end else null; }
    fn eql(other: LinkParent): bool {
        if (_.kind != other.kind) return false;
        return if (_.kind == .Named) _.end.eql(other.end) else true;
    }
}

pub struct PrototypeLink {
    target: LinkEnd = LinkEnd{},
    parent: LinkParent = LinkParent{},
    fn eql(other: PrototypeLink): bool { return _.target.eql(other.target) && _.parent.eql(other.parent); }
}

pub struct FunctionCall {
    call_expr: ExprId = ID_NONE,
    callee: FunctionRef = FunctionRef{},
}

pub struct FnCallPair {
    owner: FnId = 0,
    call: FunctionCall = FunctionCall{},
}

pub struct FnLinkPair {
    owner: FnId = 0,
    link: PrototypeLink = PrototypeLink{},
}

pub struct FnExprPair { owner: FnId = 0, expr: ExprId = ID_NONE, }

pub struct FnCallerPair { target: FnId = 0, caller: FnId = 0, }

pub struct EndsOfArguments {
    param_count: usize = 0,
    ends: [16]LinkEnd? = [null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null],
    fn resolveEnd(end: LinkEnd): LinkEnd? {
        if (end.kind != .Parameter) return end;
        const idx = @as(usize, end.param_idx);
        if (idx >= _.param_count || idx >= 16) return null;
        return _.ends[idx];
    }
    fn applyTo(link: PrototypeLink): PrototypeLink? {
        const new_target = _.resolveEnd(link.target);
        if (new_target == null) return null;
        let new_parent = link.parent;
        if (np := link.parent.getNamed()) {
            if (np.kind == .Parameter) {
                if (resolved := _.resolveEnd(np)) {
                    new_parent = LinkParent.named(resolved);
                } else { new_parent = LinkParent.unknown(); }
            }
        }
        return PrototypeLink{ target: new_target.?, parent: new_parent };
    }
}

pub enum ClassMemberSourceKind: u8 { Member, ParameterProperty, ThisStore, PrototypeStore, StaticStore }

pub struct ClassMemberSource { kind: ClassMemberSourceKind = .Member, id: u32 = 0, may_be_defined_above: bool = false, }

pub struct ClassMember {
    name: MemberName = MemberName{},
    kind: ObjectMemberKind = .Field,
    source: ClassMemberSource = ClassMemberSource{},
    is_made_at_birth: bool = false,
    types: PositionTypes = PositionTypes{},
    side: ClassSide = .Instance, is_optional: bool = false, form: MemberForm = .Normal,
}

pub struct ClassShape {
    declaration: ClassDeclaration = ClassDeclaration{},
    members: List<ClassMember> = List<ClassMember>{},
    names_stored_in_prototype: List<MemberName> = List<MemberName>{},
    has_computed_instance_name: bool = false,
    ~init() {}
}

pub struct FunctionLink {
    target: FnId = 0, parent: ClassParent? = null, unknown_parent: UnknownParent? = null,
    fn eql(other: FunctionLink): bool {
        if (_.target != other.target) return false;
        let p_eq = other.parent == null;
        if (a := _.parent) {
            if (b := other.parent) { p_eq = a.eql(b); } else { p_eq = false; }
        }
        if (!p_eq) return false;
        if (a := _.unknown_parent) {
            if (b := other.unknown_parent) return a == b;
            return false;
        }
        return other.unknown_parent == null;
    }
}

pub struct LinkedFunctions {
    links: List<FunctionLink> = List<FunctionLink>{},
    ends: List<FnId> = List<FnId>{},
    static fn build(file: FileId, raw_links: []const PrototypeLink): LinkedFunctions {
        let out = LinkedFunctions{};
        for (link of raw_links) {
            if (pn := link.parent.getNamed()) {
                if (pn.kind == .Declaration && pn.decl.kind == .Function && pn.decl.func_ref.file == file) {
                    out.ends.push(pn.decl.func_ref.function);
                }
            }
            if (!(link.target.kind == .Declaration && link.target.decl.kind == .Function && link.target.decl.func_ref.file == file)) {
                continue;
            }
            const target_fn = link.target.decl.func_ref.function;
            out.ends.push(target_fn);
            if (link.parent.kind == .PlainLiteral) continue;
            let parent: ClassParent? = null;
            let unknown_parent: UnknownParent? = null;
            if (pn := link.parent.getNamed()) {
                parent = pn.asParent();
                if (pn.kind == .Parameter) {
                    unknown_parent = .Parameter;
                } else if (pn.kind == .Value) { unknown_parent = .Value; }
            }
            out.links.push(FunctionLink{ target: target_fn, parent: parent, unknown_parent: unknown_parent, });
        }
        // Stable sort `links` by target FnId
        let ls = out.links.sliceMut();
        let i: usize = 1;
        while (i < ls.len) : (i += 1) {
            const cur = ls[i];
            let j: usize = i;
            while (j > 0 && cur.target < ls[j - 1].target) : (j -= 1) { ls[j] = ls[j - 1]; }
            ls[j] = cur;
        }
        // Sort & dedup `ends`
        let es = out.ends.sliceMut();
        let ei: usize = 1;
        while (ei < es.len) : (ei += 1) {
            const cur = es[ei];
            let j: usize = ei;
            while (j > 0 && cur < es[j - 1]) : (j -= 1) { es[j] = es[j - 1]; }
            es[j] = cur;
        }
        let w: usize = 0;
        let k: usize = 0;
        while (k < es.len) : (k += 1) {
            if (w == 0 || es[w - 1] != es[k]) { es[w] = es[k]; w += 1; }
        }
        out.ends.len_val = w;
        return out;
    }
    fn linksOf(function: FnId): []const FunctionLink {
        const s = _.links.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid].target < function) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        let end = start;
        while (end < s.len && s[end].target == function) : (end += 1) {}
        return s[start..end];
    }
    fn findOnlyParent(function: FnId): ClassParent? {
        const s = _.linksOf(function);
        if (s.len == 0) return null;
        const first = s[0].parent;
        if (first == null) return null;
        let i: usize = 1;
        while (i < s.len) : (i += 1) {
            if (p := s[i].parent) {
                if (!p.eql(first.?)) return null;
            } else { return null; }
        }
        return first;
    }
    fn isEnd(function: FnId): bool {
        const s = _.ends.slice();
        let lo: usize = 0;
        let hi: usize = s.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (s[mid] == function) return true;
            if (s[mid] < function) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    ~init() {}
}

pub struct ParentsOfParameter {
    target: LinkEnd = LinkEnd{},
    is_unknown: bool = false, declared: LinkEnd? = null, parameter: LinkEnd? = null,
}

pub struct LinksOfParameters {
    links: List<PrototypeLink> = List<PrototypeLink>{},
    parents: List<ParentsOfParameter> = List<ParentsOfParameter>{},
    fn findParentIdx(target: LinkEnd): usize? {
        const s = _.parents.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].target.eql(target)) return i; }
        return null;
    }
    fn add(*_, link: PrototypeLink): bool {
        if (link.parent.kind == .PlainLiteral) {
            for (existing of _.links.slice()) { if (existing.eql(link)) return false; }
            _.links.push(link);
            return true;
        }
        let p_idx: usize = 0;
        if (idx := _.findParentIdx(link.target)) {
            p_idx = idx;
        } else {
            p_idx = _.parents.len_val;
            _.parents.push(ParentsOfParameter{ target: link.target });
        }
        let ps = _.parents.sliceMut();
        if (ps[p_idx].is_unknown) return false;
        const named = link.parent.getNamed();
        const is_param = named != null && named.?.kind == .Parameter;
        const kept = if (is_param) ps[p_idx].parameter else ps[p_idx].declared;
        if (named != null && kept != null && kept.?.eql(named.?)) return false;
        let new_parent = LinkParent.unknown();
        if (named != null && kept == null) {
            if (is_param) { ps[p_idx].parameter = named; } else { ps[p_idx].declared = named; }
            new_parent = LinkParent.named(named.?);
        } else {
            ps[p_idx].is_unknown = true;
            new_parent = LinkParent.unknown();
        }
        _.links.push(PrototypeLink{ target: link.target, parent: new_parent });
        return true;
    }
    fn list(): List<PrototypeLink> {
        let out = List<PrototypeLink>{};
        for (link of _.links.slice()) {
            if (link.parent.getNamed() == null) {
                out.push(link);
            } else if (idx := _.findParentIdx(link.target)) { if (!_.parents.slice()[idx].is_unknown) out.push(link); }
        }
        return out;
    }
    ~init() {}
}

pub struct CallOfHelperClosedWithIt {
    caller: usize = 0,
    call: FunctionCall = FunctionCall{},
    arguments: EndsOfArguments? = null, links_taken: usize = 0,
}

pub fn addLinksAppliedTo(
    arguments: EndsOfArguments, caller: FunctionRef, of_callee: []const PrototypeLink, links: *LinksOfParameters,
): bool {
    let says_more = false;
    for (link of of_callee) {
        if (applied := arguments.applyTo(link)) {
            if (applied.target.kind == .Parameter && applied.target.param_fn == caller.function) {
                if (links.add(applied)) says_more = true;
            }
        }
    }
    return says_more;
}

pub struct HelperOnTheWay {
    function: FunctionRef = FunctionRef{},
    calls: []const FnCallPair = [], next_call: usize = 0, number: u32 = 0, lowest_number_led_back_to: u32 = 0,
}

pub struct HirFunc { kind: FnKind = .Decl, flags: u32 = 0, }

pub fn canBeConstructorFunction(func: HirFunc): bool {
    return (func.kind == .Decl || func.kind == .Expr) && (func.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
}

pub struct HirProp {
    kind: PropKind = .Init, name_atom: Atom = ATOM_NONE, is_named_key: bool = false, value: ExprId = ID_NONE,
    value_pos: u32 = 0, value_is_non_arrow_fn: bool = false,
}

pub struct PositionMember {
    position: u32 = 0,
    member: ClassMember = ClassMember{},
}

pub struct MembersByPosition {
    instance_names: List<MemberName> = List<MemberName>{},
    by_position: List<PositionMember> = List<PositionMember>{},
    names_stored_in_prototype: List<MemberName> = List<MemberName>{},
    fn hasInstanceName(name: MemberName): bool {
        for (n of _.instance_names.slice()) { if (n.eql(name)) return true; }
        return false;
    }
    fn add(*_, position: u32, member: ClassMember) {
        if (!_.hasInstanceName(member.name)) {
            _.instance_names.push(member.name);
            _.by_position.push(PositionMember{ position: position, member: member });
        }
    }
    ~init() {}
}

pub struct DeclEntry { file: FileId = 0, is_class_decl: bool = false, class_id: ClassId = ID_NONE, }

pub struct NodeParentInfo { parent: NodeId = ID_NONE, ambient_module_name: Atom? = null, }

pub struct HelperNumberEntry {
    function: FunctionRef = FunctionRef{},
    number: u32 = 0,
}

// Host callbacks bridging Queries / Checker / PrototypeLinks / Hir
pub struct ParentsHost {
    ctx: *!? = null, current_file: FileId = 0,
    limit_fn: *const fn (*!?, QueryLimit) u64,
    note_walk_ended_fn: *const fn (*!?, QueryLimit) void,
    class_extends_fn: *const fn (*!?, ClassRef) ExprId?,
    find_end_fn: *const fn (*!?, FileId, ExprId) LinkEnd?,
    is_parameter_expr_fn: *const fn (*!?, FileId, ExprId) bool,
    find_value_expr_fn: *const fn (*!?, FileId, ExprId) bool,
    find_only_end_passed_fn: *const fn (*!?, FileId, LinkEnd) LinkEnd?,
    find_class_passed_to_mixin_fn: *const fn (*!?, FunctionRef, u32) ClassDeclaration?,
    intersection_parts_fn: *const fn (*!?, TypeId) []const TypeId,
    class_ctor_shape_fn: *const fn (*!?, TypeId) ClassRef?,
    object_origin_sym_fn: *const fn (*!?, TypeId) Sym?,
    sym_flags_fn: *const fn (*!?, Sym) u64,
    sym_name_fn: *const fn (*!?, Sym) Atom,
    decls_of_fn: *const fn (*!?, Sym) []const DeclEntry,
    file_kind_fn: *const fn (*!?, FileId) FileKind,
    class_node_fn: *const fn (*!?, FileId, ClassId) NodeId,
    node_parent_info_fn: *const fn (*!?, FileId, NodeId) NodeParentInfo,
    try_find_ambient_module_fn: *const fn (*!?, Atom) Sym?,
    resolve_exported_type_fn: *const fn (*!?, Sym, Atom) Sym?,
    canonical_sym_fn: *const fn (*!?, Sym) Sym,
    find_library_export_fn: *const fn (*!?, Atom, Atom) ClassDeclaration?,
    links_of_declarations_fn: *const fn (*!?, FileId) []const PrototypeLink,
    file_calls_fn: *const fn (*!?, FileId) []const FunctionCall,
    find_ends_of_arguments_fn: *const fn (*!?, FileId, FunctionCall) EndsOfArguments,
    links_of_parameters_of_fn: *const fn (*!?, FileId, FnId) []const FnLinkPair,
    calls_passing_parameters_of_fn: *const fn (*!?, FileId, FnId) []const FnCallPair,
    links_of_params_followed_fn: *const fn (*!?, FileId, FnId) ([]const PrototypeLink)?,
    keep_links_of_params_followed_fn: *const fn (*!?, FileId, FnId, []const PrototypeLink) void,
    receivers_passed_to_fn: *const fn (*!?, FileId, FnId) []const FnCallerPair,
    receivers_passed_by_name_fn: *const fn (*!?, FileId, Atom) []const FnCallerPair,
    calls_passing_this_of_fn: *const fn (*!?, FileId, FnId) []const FnCallPair,
    copied_literals_of_fn: *const fn (*!?, FileId, FnId) []const FnExprPair,
    shares_prototype_object_fn: *const fn (*!?, FileId, FnId) bool,
    hir_func_fn: *const fn (*!?, FileId, FnId) HirFunc,
    hir_expr_pos_fn: *const fn (*!?, FileId, ExprId) u32,
    hir_member_pos_fn: *const fn (*!?, FileId, ClassMemberSource) u32,
    hir_object_props_fn: *const fn (*!?, FileId, ExprId) []const HirProp,
    own_ctor_shape_members_fn: *const fn (*!?, FunctionRef) ([]const ClassMember)?,
    own_ctor_shape_proto_names_fn: *const fn (*!?, FunctionRef) []const MemberName,
    own_ctor_has_computed_fn: *const fn (*!?, FunctionRef) bool,
    is_used_like_constructor_fn: *const fn (*!?, FunctionRef) bool,
    hands_this_on_fn: *const fn (*!?, FunctionRef) bool,
    is_held_by_name_or_returned_fn: *const fn (*!?, FunctionRef) bool,
    is_eval_every_ctor_fn: *const fn (*!?, FunctionRef, ExprId) bool,
    is_eval_before_returns_fn: *const fn (*!?, FunctionRef, ExprId) bool,
    type_of_expr_resolved_fn: *const fn (*!?, FileId, ExprId) CheckedType,
}

pub fn findStoreIntoThis(member: ClassMember): ExprId? {
    if (member.source.kind == .ThisStore && member.side == .Instance) return member.source.id;
    return null;
}

pub struct CachedLinkedFile {
    file: FileId = 0,
    linked: LinkedFunctions = LinkedFunctions{},
    ~init() {}
}

pub struct ConstructorParentQueries {
    host: ParentsHost,
    linked_files_idx: List<FileId> = List<FileId>{},
    linked_links: List<FunctionLink> = List<FunctionLink>{},
    linked_links_start: List<usize> = List<usize>{},
    linked_links_len: List<usize> = List<usize>{},
    linked_ends: List<FnId> = List<FnId>{},
    linked_ends_start: List<usize> = List<usize>{},
    linked_ends_len: List<usize> = List<usize>{},
    fn findAmbientModuleAround(file: FileId, class_id: ClassId): Atom? {
        let specifier: Atom? = null;
        let node = _.host.node_parent_info_fn(_.host.ctx, file, _.host.class_node_fn(_.host.ctx, file, class_id));
        while (node.parent != ID_NONE) {
            if (name := node.ambient_module_name) specifier = name;
            node = _.host.node_parent_info_fn(_.host.ctx, file, node.parent);
        }
        if (name := node.ambient_module_name) specifier = name;
        return specifier;
    }
    fn constructorFunctionParent(*_, function: FunctionRef): ClassParent? {
        const opt_parent = _.findLinkedParent(function);
        if (opt_parent == null) return null;
        const parent = opt_parent.?;
        let ancestor = parent;
        const limit = _.host.limit_fn(_.host.ctx, .ConstructorParentsFollowed);
        let step: u64 = 0;
        while (step < limit) : (step += 1) {
            let above: ClassParent? = null;
            if (ancestor.kind == .Declared) {
                if (ancestor.decl.kind == .Function) {
                    above = _.findLinkedParent(ancestor.decl.func_ref);
                } else { above = _.classParent(ancestor.decl.class_ref); }
            }
            if (a := above) {
                ancestor = a;
            } else { return parent; }
        }
        _.host.note_walk_ended_fn(_.host.ctx, .ConstructorParentsFollowed);
        return null;
    }
    fn unknownParentOfFunction(*_, function: FunctionRef): UnknownParent? {
        const cache_idx = _.ensureLinkedFunctions(function.file);
        const start = _.linked_links_start.slice()[cache_idx];
        const len = _.linked_links_len.slice()[cache_idx];
        const links = _.linked_links.slice()[start..start + len];
        for (link of links) {
            if (link.target == function.function) { if (up := link.unknown_parent) return up; }
        }
        return null;
    }
    fn unknownParentOfClass(*_, class_ref: ClassRef): UnknownParent? {
        const opt_heritage = _.host.class_extends_fn(_.host.ctx, class_ref);
        if (opt_heritage == null) return null;
        const heritage = opt_heritage.?;
        if (end := _.host.find_end_fn(_.host.ctx, class_ref.file, heritage)) {
            if (end.kind == .Parameter) { return if (_.findEndPassed(class_ref.file, end) == null) .Parameter else null; }
            return null;
        }
        if (_.host.is_parameter_expr_fn(_.host.ctx, class_ref.file, heritage)) return .Parameter;
        if (_.host.find_value_expr_fn(_.host.ctx, class_ref.file, heritage)) return .Value;
        return null;
    }
    fn findEndPassed(*_, file: FileId, parameter: LinkEnd): LinkEnd? {
        if (passed := _.host.find_only_end_passed_fn(_.host.ctx, file, parameter)) return passed;
        if (parameter.kind != .Parameter) return null;
        const mixin = FunctionRef{ file: file, function: parameter.param_fn };
        if (cls := _.host.find_class_passed_to_mixin_fn(_.host.ctx, mixin, parameter.param_idx)) { return LinkEnd.declaration(cls); }
        return null;
    }
    fn classParent(*_, class_ref: ClassRef): ClassParent? {
        const opt_heritage = _.host.class_extends_fn(_.host.ctx, class_ref);
        if (opt_heritage == null) return null;
        const opt_end = _.host.find_end_fn(_.host.ctx, class_ref.file, opt_heritage.?);
        if (opt_end == null) return null;
        let end = opt_end.?;
        if (end.kind == .Parameter) {
            const passed = _.findEndPassed(class_ref.file, end);
            if (passed == null) return null;
            end = passed.?;
        }
        const opt_parent = end.asParent();
        if (opt_parent == null) return null;
        const parent = opt_parent.?;
        const self_parent = ClassParent.declared(ClassDeclaration.fromClass(class_ref));
        return if (!parent.eql(self_parent)) parent else null;
    }
    fn nearestClassJoinedIn(ty: TypeId): ClassRef? {
        const parts = _.host.intersection_parts_fn(_.host.ctx, ty);
        if (parts.len == 0) return null;
        return _.host.class_ctor_shape_fn(_.host.ctx, parts[0]);
    }
    fn libraryDeclarationsOfType(ty: TypeId): List<ClassDeclaration> {
        let out = List<ClassDeclaration>{};
        const parts = _.host.intersection_parts_fn(_.host.ctx, ty);
        if (parts.len > 0) {
            for (part of parts) {
                if (sym := _.host.object_origin_sym_fn(_.host.ctx, part)) { if (d := _.findLibraryDeclarationOfClass(sym)) out.push(d); }
            }
        } else {
            if (sym := _.host.object_origin_sym_fn(_.host.ctx, ty)) { if (d := _.findLibraryDeclarationOfClass(sym)) out.push(d); }
        }
        return out;
    }
    fn findLibraryDeclarationOfClass(cls_sym: Sym): ClassDeclaration? {
        if ((_.host.sym_flags_fn(_.host.ctx, cls_sym) & SYM_CLASS) == 0) return null;
        const decls = _.host.decls_of_fn(_.host.ctx, cls_sym);
        for (d of decls) { if (_.host.file_kind_fn(_.host.ctx, d.file) != .Declaration) return null; }
        let specifier: Atom? = null;
        for (d of decls) {
            if (!d.is_class_decl) continue;
            if (sp := _.findAmbientModuleAround(d.file, d.class_id)) {
                specifier = sp;
                break;
            }
        }
        if (specifier == null) return null;
        const name = _.host.sym_name_fn(_.host.ctx, cls_sym);
        const mod_sym = _.host.try_find_ambient_module_fn(_.host.ctx, specifier.?);
        if (mod_sym == null) return null;
        const exported = _.host.resolve_exported_type_fn(_.host.ctx, mod_sym.?, name);
        if (exported == null) return null;
        if (_.host.canonical_sym_fn(_.host.ctx, exported.?) != _.host.canonical_sym_fn(_.host.ctx, cls_sym)) { return null; }
        return _.host.find_library_export_fn(_.host.ctx, specifier.?, name);
    }
    fn isPrototypeObjectUsed(*_, function: FunctionRef): bool {
        if (shape := _.completeConstructorFunctionShape(function)) {
            return !shape.names_stored_in_prototype.isEmpty() || _.isEndOfPrototypeLink(function);
        }
        return false;
    }
    fn storesIntoInstancesOrPrototypeObject(*_, function: FunctionRef): bool {
        if (shape := _.completeConstructorFunctionShape(function)) { if (!shape.members.isEmpty()) return true; }
        return _.isPrototypeObjectUsed(function);
    }
    fn isEndOfPrototypeLink(*_, function: FunctionRef): bool {
        const cache_idx = _.ensureLinkedFunctions(function.file);
        const start = _.linked_ends_start.slice()[cache_idx];
        const len = _.linked_ends_len.slice()[cache_idx];
        const ends = _.linked_ends.slice()[start..start + len];
        let lo: usize = 0;
        let hi: usize = ends.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (ends[mid] == function.function) return true;
            if (ends[mid] < function.function) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    fn findLinkedParent(*_, function: FunctionRef): ClassParent? {
        const cache_idx = _.ensureLinkedFunctions(function.file);
        const start = _.linked_links_start.slice()[cache_idx];
        const len = _.linked_links_len.slice()[cache_idx];
        const links = _.linked_links.slice()[start..start + len];
        let lo: usize = 0;
        let hi: usize = links.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (links[mid].target < function.function) { lo = mid + 1; } else { hi = mid; }
        }
        let end = lo;
        while (end < links.len && links[end].target == function.function) : (end += 1) {}
        if (lo == end) return null;
        const first = links[lo].parent;
        if (first == null) return null;
        let i = lo + 1;
        while (i < end) : (i += 1) {
            if (p := links[i].parent) {
                if (!p.eql(first.?)) return null;
            } else { return null; }
        }
        return first;
    }
    fn ensureLinkedFunctions(*_, file: FileId): usize {
        const files = _.linked_files_idx.slice();
        let i: usize = 0;
        while (i < files.len) : (i += 1) { if (files[i] == file) return i; }
        let built = _.computeLinkedFunctions(file);
        const idx = _.linked_files_idx.len_val;
        _.linked_files_idx.push(file);
        _.linked_links_start.push(_.linked_links.len_val);
        _.linked_links_len.push(built.links.len_val);
        _.linked_links.appendSlice(built.links.slice());
        _.linked_ends_start.push(_.linked_ends.len_val);
        _.linked_ends_len.push(built.ends.len_val);
        _.linked_ends.appendSlice(built.ends.slice());
        return idx;
    }
    fn computeLinkedFunctions(*_, file: FileId): LinkedFunctions {
        let links = List<PrototypeLink>{};
        links.appendSlice(_.host.links_of_declarations_fn(_.host.ctx, file));
        const calls = _.host.file_calls_fn(_.host.ctx, file);
        for (call of calls) {
            const opt_params = _.findLinksOfParameters(call.callee);
            if (opt_params == null || opt_params.?.len == 0) continue;
            const arguments = _.host.find_ends_of_arguments_fn(_.host.ctx, file, call);
            for (plink of opt_params.?) {
                if (applied := arguments.applyTo(plink)) { if (applied.target.kind == .Declaration) links.push(applied); }
            }
        }
        let ls = links.sliceMut();
        let i: usize = 0;
        while (i < ls.len) : (i += 1) {
            if (pn := ls[i].parent.getNamed()) {
                if (pn.kind == .Parameter) {
                    if (passed := _.host.find_only_end_passed_fn(_.host.ctx, file, pn)) { ls[i].parent = LinkParent.named(passed); }
                }
            }
        }
        return LinkedFunctions.build(file, links.slice());
    }
    fn linksOrHandsOnItsParameters(function: FunctionRef): bool {
        return _.host.links_of_parameters_of_fn(_.host.ctx, function.file, function.function).len > 0
            || _.host.calls_passing_parameters_of_fn(_.host.ctx, function.file, function.function).len > 0;
    }
    fn linksOfParametersFound(function: FunctionRef): ([]const PrototypeLink)? {
        return _.host.links_of_params_followed_fn(_.host.ctx, function.file, function.function);
    }
    /// Tarjan SCC traversal to close mutually-recursive prototype-linking helper functions.
    fn findLinksOfParameters(*_, asked: FunctionRef): ([]const PrototypeLink)? {
        if (!_.linksOrHandsOnItsParameters(asked)) return null;
        if (found := _.linksOfParametersFound(asked)) return found;
        let numbers = List<HelperNumberEntry>{};
        let open = List<FunctionRef>{};
        let way = List<HelperOnTheWay>{};
        let entered: FunctionRef? = asked;
        while (true) {
            if (func := entered) {
                entered = null;
                const number = @as(u32, @intCast(numbers.len_val));
                numbers.push(HelperNumberEntry{ function: func, number: number });
                open.push(func);
                way.push(HelperOnTheWay{
                    function: func,
                    calls: _.host.calls_passing_parameters_of_fn(_.host.ctx, func.file, func.function),
                    next_call: 0, number: number, lowest_number_led_back_to: number,
                });
            }
            if (way.isEmpty()) break;
            const top_idx = way.len_val - 1;
            const next_idx = way.slice()[top_idx].next_call;
            if (next_idx < way.slice()[top_idx].calls.len) {
                const call = way.slice()[top_idx].calls[next_idx].call;
                way.sliceMut()[top_idx].next_call = next_idx + 1;
                let callee_num: u32? = null;
                for (entry of numbers.slice()) {
                    if (entry.function.eql(call.callee)) { callee_num = entry.number; break; }
                }
                if (num := callee_num) {
                    if (_.linksOfParametersFound(call.callee) == null) {
                        if (num < way.slice()[top_idx].lowest_number_led_back_to) {
                            way.sliceMut()[top_idx].lowest_number_led_back_to = num;
                        }
                    }
                } else if (_.linksOrHandsOnItsParameters(call.callee) && _.linksOfParametersFound(call.callee) == null) {
                    entered = call.callee;
                }
                continue;
            }
            const left = way.pop().?;
            if (!way.isEmpty()) {
                const ci = way.len_val - 1;
                if (left.lowest_number_led_back_to < way.slice()[ci].lowest_number_led_back_to) {
                    way.sliceMut()[ci].lowest_number_led_back_to = left.lowest_number_led_back_to;
                }
            }
            if (left.lowest_number_led_back_to == left.number) {
                let first: usize = open.len_val;
                while (first > 0) {
                    first -= 1;
                    if (open.slice()[first].eql(left.function)) break;
                }
                const scc = open.slice()[first..];
                _.closeHelpersThatLeadBackToOneAnother(scc);
                open.len_val = first;
            }
        }
        return _.linksOfParametersFound(asked);
    }
    fn addLinksOfCallee(
        caller: FunctionRef, call: FunctionCall, of_callee: []const PrototypeLink, links: *LinksOfParameters,
    ) {
        if (of_callee.len > 0) {
            const arguments = _.host.find_ends_of_arguments_fn(_.host.ctx, caller.file, call);
            * = addLinksAppliedTo(arguments, caller, of_callee, links);
        }
    }
    fn closeHelpersThatLeadBackToOneAnother(*_, together: []const FunctionRef) {
        const n = together.len;
        if (n == 0) return;
        // Allocate per-helper LinksOfParameters via flat indexable storage
        let links_of = List<LinksOfParameters>{};
        let i: usize = 0;
        while (i < n) : (i += 1) links_of.push(LinksOfParameters{});
        defer {
            let di: usize = 0;
            while (di < links_of.len_val) : (di += 1) links_of.sliceMut()[di].~init();
        }
        let all_calls = List<CallOfHelperClosedWithIt>{};
        let call_callee = List<usize>{};
        let has_callers = List<bool>{};
        let is_waiting = List<bool>{};
        let waiting = List<usize>{};
        let ci: usize = 0;
        while (ci < n) : (ci += 1) {
            has_callers.push(false);
            is_waiting.push(false);
        }
        let place: usize = 0;
        while (place < n) : (place += 1) {
            const func = together[place];
            const param_links = _.host.links_of_parameters_of_fn(_.host.ctx, func.file, func.function);
            for (pl of param_links) { * = links_of.sliceMut()[place].add(pl.link); }
            const calls = _.host.calls_passing_parameters_of_fn(_.host.ctx, func.file, func.function);
            for (cp of calls) {
                let found_callee: usize? = null;
                let ti: usize = 0;
                while (ti < n) : (ti += 1) {
                    if (together[ti].eql(cp.call.callee)) { found_callee = ti; break; }
                }
                if (callee_idx := found_callee) {
                    all_calls.push(CallOfHelperClosedWithIt{ caller: place, call: cp.call, arguments: null, links_taken: 0, });
                    call_callee.push(callee_idx);
                    has_callers.sliceMut()[callee_idx] = true;
                } else if (of_callee := _.linksOfParametersFound(cp.call.callee)) {
                    _.addLinksOfCallee(func, cp.call, of_callee, &links_of.sliceMut()[place]);
                }
            }
        }
        let wi: usize = 0;
        while (wi < n) : (wi += 1) {
            if (has_callers.slice()[wi]) {
                is_waiting.sliceMut()[wi] = true;
                waiting.push(wi);
            }
        }
        let temp_new = List<PrototypeLink>{};
        while (callee := waiting.pop()) {
            is_waiting.sliceMut()[callee] = false;
            let k: usize = 0;
            while (k < all_calls.len_val) : (k += 1) {
                if (call_callee.slice()[k] != callee) continue;
                const taken = all_calls.slice()[k].links_taken;
                const callee_links = links_of.slice()[callee].links.slice();
                if (taken >= callee_links.len) continue;
                temp_new.clear();
                temp_new.appendSlice(callee_links[taken..]);
                all_calls.sliceMut()[k].links_taken += temp_new.len_val;
                const caller_idx = all_calls.slice()[k].caller;
                const caller = together[caller_idx];
                if (all_calls.slice()[k].arguments == null) {
                    all_calls.sliceMut()[k].arguments = _.host.find_ends_of_arguments_fn(_.host.ctx, caller.file, all_calls.slice()[k].call);
                }
                const says_more = addLinksAppliedTo(
                    all_calls.slice()[k].arguments.?,
                    caller,
                    temp_new.slice(),
                    &links_of.sliceMut()[caller_idx],
                );
                if (says_more && has_callers.slice()[caller_idx] && !is_waiting.slice()[caller_idx]) {
                    is_waiting.sliceMut()[caller_idx] = true;
                    waiting.push(caller_idx);
                }
            }
        }
        let fi: usize = 0;
        while (fi < n) : (fi += 1) {
            const func = together[fi];
            let finalized = links_of.slice()[fi].list();
            _.host.keep_links_of_params_followed_fn(_.host.ctx, func.file, func.function, finalized.slice());
        }
    }
    fn functionsPassingReceiver(function: FunctionRef, name: Atom?): List<FnId> {
        let callers = List<FnId>{};
        for (p of _.host.receivers_passed_to_fn(_.host.ctx, function.file, function.function)) { callers.push(p.caller); }
        if (nm := name) {
            for (p of _.host.receivers_passed_by_name_fn(_.host.ctx, function.file, nm)) { callers.push(p.caller); }
        }
        return callers;
    }
    fn passesThisOnInFrontOf(function: FunctionRef, source: ClassMemberSource): bool {
        const calls = _.host.calls_passing_this_of_fn(_.host.ctx, function.file, function.function);
        const position = _.host.hir_member_pos_fn(_.host.ctx, function.file, source);
        for (cp of calls) { if (_.host.hir_expr_pos_fn(_.host.ctx, function.file, cp.call.call_expr) < position) return true; }
        return false;
    }
    fn completeConstructorFunctionShape(*_, function: FunctionRef): ClassShape? {
        if (_.host.shares_prototype_object_fn(_.host.ctx, function.file, function.function)) return null;
        const own_members_opt = _.host.own_ctor_shape_members_fn(_.host.ctx, function);
        const own_proto_names = _.host.own_ctor_shape_proto_names_fn(_.host.ctx, function);
        const calls = _.host.calls_passing_this_of_fn(_.host.ctx, function.file, function.function);
        const literals = _.host.copied_literals_of_fn(_.host.ctx, function.file, function.function);
        const stores_into_this_only = own_members_opt != null && own_proto_names.len == 0 && literals.len == 0;
        if (stores_into_this_only && !_.isEndOfPrototypeLink(function) && !_.host.is_used_like_constructor_fn(_.host.ctx, function)) {
            return null;
        }
        if (own_members_opt == null) {
            if (!canBeConstructorFunction(_.host.hir_func_fn(_.host.ctx, function.file, function.function))) return null;
            const proto_used = literals.len > 0 || _.isEndOfPrototypeLink(function);
            if (!proto_used && !(_.host.hands_this_on_fn(_.host.ctx, function)
                && _.host.is_held_by_name_or_returned_fn(_.host.ctx, function)
                && _.host.is_used_like_constructor_fn(_.host.ctx, function)))
            { return null; }
        }
        let members = MembersByPosition{};
        if (own_members := own_members_opt) {
            for (m of own_members) {
                if (m.side == .Instance) members.instance_names.push(m.name);
                members.by_position.push(PositionMember{
                    position: _.host.hir_member_pos_fn(_.host.ctx, function.file, m.source),
                    member: m,
                });
            }
            members.names_stored_in_prototype.appendSlice(own_proto_names);
        }
        let given_this = List<FunctionRef>{};
        given_this.push(function);
        let fields = List<ClassMember>{};
        for (cp of calls) {
            fields.clear();
            const is_uncond = _.host.is_eval_every_ctor_fn(_.host.ctx, function, cp.call.call_expr);
            _.addFieldsStoredBy(cp.call.callee, is_uncond, *given_this, *fields);
            const call_pos = _.host.hir_expr_pos_fn(_.host.ctx, function.file, cp.call.call_expr);
            for (field of fields.slice()) {
                let updated = field;
                updated.source = ClassMemberSource{
                    kind: .ThisStore, id: cp.call.call_expr, may_be_defined_above: field.source.may_be_defined_above,
                };
                members.add(call_pos, updated);
            }
        }
        for (lit of literals) { _.addCopiedMembers(function.file, lit.expr, *members); }
        // Stable sort by position
        let ms = members.by_position.sliceMut();
        let i: usize = 1;
        while (i < ms.len) : (i += 1) {
            const cur = ms[i];
            let j: usize = i;
            while (j > 0 && cur.position < ms[j - 1].position) : (j -= 1) { ms[j] = ms[j - 1]; }
            ms[j] = cur;
        }
        let shape = ClassShape{
            declaration: ClassDeclaration.fromFunc(function),
            has_computed_instance_name: own_members_opt != null && _.host.own_ctor_has_computed_fn(_.host.ctx, function),
        };
        for (pm of members.by_position.slice()) shape.members.push(pm.member);
        shape.names_stored_in_prototype.appendSlice(members.names_stored_in_prototype.slice());
        return shape;
    }
    fn addFieldsStoredBy(
        *_,
        function: FunctionRef, is_unconditional: bool, given_this: *List<FunctionRef>, fields: *List<ClassMember>,
    ) {
        for (seen of given_this.slice()) { if (seen.eql(function)) return; }
        if (@as(u64, given_this.len_val) >= _.host.limit_fn(_.host.ctx, .FunctionsGivenThis)) {
            _.host.note_walk_ended_fn(_.host.ctx, .FunctionsGivenThis);
            return;
        }
        given_this.push(function);
        const own_members = _.host.own_ctor_shape_members_fn(_.host.ctx, function);
        const calls = _.host.calls_passing_this_of_fn(_.host.ctx, function.file, function.function);
        let call_idx: usize = 0;
        if (members := own_members) {
            for (member of members) {
                const opt_store = findStoreIntoThis(member);
                if (opt_store == null) continue;
                const store = opt_store.?;
                const store_pos = _.host.hir_expr_pos_fn(_.host.ctx, function.file, store);
                while (call_idx < calls.len) {
                    const call = calls[call_idx].call;
                    if (_.host.hir_expr_pos_fn(_.host.ctx, function.file, call.call_expr) >= store_pos) break;
                    call_idx += 1;
                    const uncond = is_unconditional && _.host.is_eval_before_returns_fn(_.host.ctx, function, call.call_expr);
                    _.addFieldsStoredBy(call.callee, uncond, given_this, fields);
                }
                const is_stored = !member.is_optional
                    && is_unconditional
                    && _.host.is_eval_before_returns_fn(_.host.ctx, function, store);
                let out_member = member;
                out_member.is_optional = !is_stored;
                fields.push(out_member);
            }
        }
        while (call_idx < calls.len) : (call_idx += 1) {
            const call = calls[call_idx].call;
            const uncond = is_unconditional && _.host.is_eval_before_returns_fn(_.host.ctx, function, call.call_expr);
            _.addFieldsStoredBy(call.callee, uncond, given_this, fields);
        }
    }
    fn typeOfStoredValue(file: FileId, value: ExprId): CheckedType {
        if (file == _.host.current_file) return _.host.type_of_expr_resolved_fn(_.host.ctx, file, value);
        return CheckedType{ ok: false, gave_up: .Unresolved };
    }
    fn addCopiedMembers(file: FileId, literal: ExprId, members: *MembersByPosition) {
        const props = _.host.hir_object_props_fn(_.host.ctx, file, literal);
        for (prop of props) {
            if (!prop.is_named_key || prop.name_atom == ATOM_PROTO) continue;
            const name = MemberName{ atom: prop.name_atom };
            if (prop.kind != .Spread) members.names_stored_in_prototype.push(name);
            if (members.hasInstanceName(name)) continue;
            if (prop.kind == .Spread) continue;
            let kind = ObjectMemberKind.Field;
            let is_stored_value = true;
            if (prop.kind == .Getter || prop.kind == .Setter) {
                kind = .Field;
                is_stored_value = false;
            } else if (prop.kind == .Method || ((prop.kind == .Init || prop.kind == .Shorthand) && prop.value_is_non_arrow_fn)) {
                kind = .Method;
                is_stored_value = true;
            }
            const checked = if (is_stored_value) _.typeOfStoredValue(file, prop.value) else CheckedType{ ok: true, ty: TYPE_ANY };
            members.add(prop.value_pos, ClassMember{
                name: name, kind: kind,
                source: ClassMemberSource{ kind: .PrototypeStore, id: prop.value },
                is_made_at_birth: false, types: PositionTypes.unwritten(checked), side: .Instance, is_optional: true,
                form: .Normal,
            });
        }
    }
    ~init() {}
}

// Self-tests mirroring `mod tests` in constructor_function_parents.rs
const TEST_FILE: FileId = 3;
fn testFuncIn(file: FileId, func: u32): ClassDeclaration {
    return ClassDeclaration.fromFunc(FunctionRef{ file: file, function: func });
}
fn testFuncEnd(func: u32): LinkEnd { return LinkEnd.declaration(testFuncIn(TEST_FILE, func)); }
fn testLink(target: LinkEnd, parent: LinkEnd?): PrototypeLink {
    return PrototypeLink{ target: target, parent: if (p := parent) LinkParent.named(p) else LinkParent.unknown(), };
}
fn testParam(index: u32): LinkEnd { return LinkEnd.parameter(9, index); }
fn linksEq(a: []const PrototypeLink, b: []const PrototypeLink): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}

pub fn testTwoDeclaredParentsBecomeUnknown(): bool {
    let links = LinksOfParameters{};
    if (!links.add(testLink(testParam(0), testFuncEnd(1)))) return false;
    if (links.add(testLink(testParam(0), testFuncEnd(1)))) return false;
    if (!links.add(testLink(testParam(3), testFuncEnd(2)))) return false;
    if (!links.add(testLink(testParam(0), testFuncEnd(2)))) return false;
    const kept: [2]PrototypeLink = [
        testLink(testParam(3), testFuncEnd(2)),
        testLink(testParam(0), null),
    ];
    let listed = links.list();
    if (!linksEq(listed.slice(), kept[0..])) return false;
    const more: [4]LinkEnd? = [ testFuncEnd(1), testFuncEnd(5), testParam(2), null ];
    for (p of more) { if (links.add(testLink(testParam(0), p))) return false; }
    let listed2 = links.list();
    return linksEq(listed2.slice(), kept[0..]);
}

pub fn testParameterParentStandsBesideDeclared(): bool {
    let links = LinksOfParameters{};
    if (!links.add(testLink(testParam(0), testParam(1)))) return false;
    if (!links.add(testLink(testParam(0), testFuncEnd(1)))) return false;
    if (links.add(testLink(testParam(0), testParam(1)))) return false;
    if (links.add(testLink(testParam(0), testFuncEnd(1)))) return false;
    const pair: [2]PrototypeLink = [
        testLink(testParam(0), testParam(1)),
        testLink(testParam(0), testFuncEnd(1)),
    ];
    let l1 = links.list();
    if (!linksEq(l1.slice(), pair[0..])) return false;
    if (!links.add(testLink(testParam(0), null))) return false;
    const unk: [1]PrototypeLink = [ testLink(testParam(0), null) ];
    let l2 = links.list();
    return linksEq(l2.slice(), unk[0..]);
}

pub fn testTwoParameterParentsBecomeUnknown(): bool {
    let links = LinksOfParameters{};
    if (!links.add(testLink(testParam(0), testParam(1)))) return false;
    if (!links.add(testLink(testParam(1), testParam(2)))) return false;
    if (!links.add(testLink(testParam(0), testParam(2)))) return false;
    const kept: [2]PrototypeLink = [
        testLink(testParam(1), testParam(2)),
        testLink(testParam(0), null),
    ];
    let l1 = links.list();
    if (!linksEq(l1.slice(), kept[0..])) return false;
    if (links.add(testLink(testParam(0), testParam(1)))) return false;
    let l2 = links.list();
    return linksEq(l2.slice(), kept[0..]);
}

pub fn testOneParentIsTheParent(): bool {
    const raw: [3]PrototypeLink = [
        testLink(testFuncEnd(7), testFuncEnd(1)),
        testLink(testFuncEnd(2), testFuncEnd(1)),
        testLink(testFuncEnd(7), testFuncEnd(1)),
    ];
    let linked = LinkedFunctions.build(TEST_FILE, raw[0..]);
    const expected = ClassParent.declared(testFuncIn(TEST_FILE, 1));
    const p7 = linked.findOnlyParent(7);
    const p2 = linked.findOnlyParent(2);
    if (p7 == null || !p7.?.eql(expected)) return false;
    if (p2 == null || !p2.?.eql(expected)) return false;
    if (linked.findOnlyParent(1) != null) return false;
    return linked.ends.len_val == 3 && linked.ends.slice()[0] == 1 && linked.ends.slice()[1] == 2 && linked.ends.slice()[2] == 7;
}

pub fn testTwoParentsAreNoParent(): bool {
    const raw: [6]PrototypeLink = [
        testLink(testFuncEnd(4), testFuncEnd(1)),
        testLink(testFuncEnd(4), testFuncEnd(2)),
        testLink(testFuncEnd(5), testFuncEnd(1)),
        testLink(testFuncEnd(5), null),
        testLink(testFuncEnd(6), null),
        testLink(testFuncEnd(6), testFuncEnd(1)),
    ];
    let linked = LinkedFunctions.build(TEST_FILE, raw[0..]);
    const ids: [3]FnId = [ 4, 5, 6 ];
    for (id of ids) { if (linked.findOnlyParent(id) != null || !linked.isEnd(id)) return false; }
    return true;
}

pub fn testUnreplacedParameterNamesNoParent(): bool {
    const param = LinkEnd.parameter(9, 1);
    const raw: [2]PrototypeLink = [
        testLink(testFuncEnd(4), param),
        testLink(param, testFuncEnd(1)),
    ];
    let linked = LinkedFunctions.build(TEST_FILE, raw[0..]);
    const l4 = linked.linksOf(4);
    if (l4.len != 1) return false;
    const expected = FunctionLink{ target: 4, parent: null, unknown_parent: .Parameter };
    return l4[0].eql(expected) && !linked.isEnd(9) && linked.isEnd(1);
}

pub fn testDeclarationsOfOtherFilesAndLibrary(): bool {
    const other: FileId = 8;
    const cls = ClassDeclaration.fromClass(ClassRef{ file: other, class_id: 0 });
    const raw: [3]PrototypeLink = [
        testLink(testFuncEnd(4), LinkEnd.declaration(testFuncIn(other, 4))),
        testLink(testFuncEnd(5), LinkEnd.declaration(cls)),
        testLink(LinkEnd.declaration(testFuncIn(other, 6)), testFuncEnd(1)),
    ];
    let linked = LinkedFunctions.build(TEST_FILE, raw[0..]);
    const p4 = linked.findOnlyParent(4);
    const p5 = linked.findOnlyParent(5);
    if (p4 == null || !p4.?.eql(ClassParent.declared(testFuncIn(other, 4)))) return false;
    if (p5 == null || !p5.?.eql(ClassParent.declared(cls))) return false;
    if (linked.findOnlyParent(6) != null) return false;
    const lib_decl = testFuncIn(TEST_FILE, 1);
    const lib_raw: [2]PrototypeLink = [
        testLink(testFuncEnd(4), LinkEnd.libraryDeclaration(lib_decl)),
        testLink(LinkEnd.libraryDeclaration(lib_decl), testFuncEnd(5)),
    ];
    let lib_linked = LinkedFunctions.build(TEST_FILE, lib_raw[0..]);
    const lp4 = lib_linked.findOnlyParent(4);
    return lp4 != null && lp4.?.eql(ClassParent.library(lib_decl)) && lib_linked.findOnlyParent(1) == null;
}
