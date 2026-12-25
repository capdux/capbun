// Source: bun-v1.5.0 src/sema/check/aot/diagnostic_subject.rs | Eco: standalone

pub type Atom = u32;
pub type FileId = u32;
pub type TypeId = u32;
pub type DeclId = u32;
pub type SymFlags = u32;

pub const SYM_FLAG_NAMESPACE: SymFlags = 1 << 9;
pub const KNOWN_IMPORT_META: Atom = 1;

pub struct Sym { file: FileId = 0, id: u32 = 0 }
pub type AtomOpt = Atom?;
pub type SymOpt = Sym?;
pub struct DeclSite { file: FileId = 0, decl: DeclId = 0 }

pub union(enum) DiagnosticSubject {
    None: void,
    ModuleSpecifier: Atom,
    MemberContainer: Sym,

    fn or_else(other: DiagnosticSubject): DiagnosticSubject {
        switch (_) {
            .None => return other,
            .ModuleSpecifier => return _,
            .MemberContainer => return _,
        }
    }
}

pub union(enum) PropSource { Symbol: Sym, Other: void }
pub struct Prop { source: PropSource = .Other }
pub union(enum) TypeOrigin { Module: Sym, Namespace: Sym, Function: Sym, Other: void }
pub union(enum) TypeData { Ref: Sym, Anon: TypeOrigin, Other: void }

pub const LookupAtomFn = *const fn (*!?, []const u8) AtomOpt;
pub const AtomToSymFn = *const fn (*!?, Atom) SymOpt;
pub const GlobalSymFn = *const fn (*!?, Atom, SymFlags) SymOpt;
pub const CanonicalSymFn = *const fn (*!?, Sym) Sym;
pub const DeclsOfFn = *const fn (*!?, Sym) []const DeclSite;
pub const IsBroughtFn = *const fn (*!?, FileId) bool;
pub const KeepTreeFn = *const fn (*!?, FileId) void;
pub const TypeDataFn = *const fn (*!?, TypeId) TypeData;

pub struct FilesView {
    ctx: *!? = null,
    lookup_atom: LookupAtomFn,
    try_find_ambient_module: AtomToSymFn,
    global_type_symbol: AtomToSymFn,
    global: GlobalSymFn,
    canonical: CanonicalSymFn,
    decls_of: DeclsOfFn,
    is_brought: IsBroughtFn,
    keep_tree: KeepTreeFn,
}

pub struct BunTypeContainers { items: [4]SymOpt = [null, null, null, null] }

pub fn containers_completed_by_bun_types(files: FilesView): BunTypeContainers {
    let bun_module: Sym? = null;
    if (spec := files.lookup_atom(files.ctx, "bun")) {
        bun_module = files.try_find_ambient_module(files.ctx, spec);
    }
    let import_meta: Sym? = null;
    if (sym := files.global_type_symbol(files.ctx, KNOWN_IMPORT_META)) {
        import_meta = files.canonical(files.ctx, sym);
    }
    let error_constructor: Sym? = null;
    if (name := files.lookup_atom(files.ctx, "ErrorConstructor")) {
        if (sym := files.global_type_symbol(files.ctx, name)) {
            error_constructor = files.canonical(files.ctx, sym);
        }
    }
    let node_namespace: Sym? = null;
    if (name := files.lookup_atom(files.ctx, "NodeJS")) {
        if (sym := files.global(files.ctx, name, SYM_FLAG_NAMESPACE)) {
            node_namespace = files.canonical(files.ctx, sym);
        }
    }
    return BunTypeContainers{
        items: [bun_module, import_meta, error_constructor, node_namespace],
    };
}

pub struct SubjectChecker {
    files: FilesView,
    type_data: TypeDataFn,

    fn is_prop_brought(prop: Prop): bool {
        let sym: Sym = Sym{};
        switch (prop.source) {
            .Symbol s => sym = s,
            .Other => return false,
        }
        const canon = _.files.canonical(_.files.ctx, sym);
        const decls = _.files.decls_of(_.files.ctx, canon);
        if (decls.len == 0) return false;
        for (d of decls) {
            if (!_.files.is_brought(_.files.ctx, d.file)) return false;
        }
        return true;
    }

    fn member_container(symbol: Sym): DiagnosticSubject {
        const container = _.files.canonical(_.files.ctx, symbol);
        _.files.keep_tree(_.files.ctx, container.file);
        return DiagnosticSubject{ MemberContainer: container };
    }

    fn member_container_of_type(ty: TypeId): DiagnosticSubject {
        switch (_.type_data(_.files.ctx, ty)) {
            .Ref target => return _.member_container(target),
            .Anon origin => {
                switch (origin) {
                    .Module m => return _.member_container(m),
                    .Namespace m => return _.member_container(m),
                    .Function m => return _.member_container(m),
                    .Other => return .None,
                }
            },
            .Other => return .None,
        }
    }
}
