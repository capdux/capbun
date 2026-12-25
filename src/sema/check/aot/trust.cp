// Source: bun-v1.5.0 src/sema/check/aot/trust.rs | Eco: standalone

pub type FileId = u32; pub type Sym = u32; pub type ClassId = u32;
pub type TypeId = u32; pub type SigId = u32; pub type PropSym = u32; pub type Flags = u32;

pub const FLAGS_AMBIENT: Flags = 1 << 0;
pub enum FileRole: u8 { Checked, Inferred, TypesOnly }

pub enum Trust: u8 {
    Untrusted = 0,
    Trusted = 1,
    static fn default_trust(): Trust { return .Untrusted; }
    static fn of_role(role: FileRole): Trust {
        return switch (role) { .Checked => .Trusted, .Inferred, .TypesOnly => .Untrusted };
    }
    fn is_trusted(): bool { return _ == .Trusted; }
    fn strongest(other: Trust): Trust { return if (_ == .Trusted || other == .Trusted) .Trusted else .Untrusted; }
    fn weakest(other: Trust): Trust { return if (_ == .Trusted && other == .Trusted) .Trusted else .Untrusted; }
}

pub struct ClassRef { file: FileId, class_id: ClassId }
pub struct FileDecl { file: FileId, decl: Decl }
pub struct PropInfo { source: PropSource }
pub struct MembersShape { props: []const PropInfo, call: []const SigId, construct: []const SigId }
pub struct MemoEntry { key: usize, val: Trust }

pub union(enum) Decl { Class: ClassId, Other }
pub union(enum) DeclList {
    Empty, One: FileDecl, Many: []const FileDecl, Permanent: []const FileDecl,
    fn is_empty(): bool {
        return switch (_) { .Empty => true, .One => false, .Many => |s| s.len == 0, .Permanent => |s| s.len == 0 };
    }
}
pub union(enum) Origin {
    TypeLiteral: FileId, ObjectLiteral: FileId, WidenedLiteral: FileId, Mapped: FileId,
    ClassStatic: Sym, Function: Sym, EnumObject: Sym, Module: Sym, Namespace: Sym, GlobalThis,
}
pub union(enum) TypeData {
    Ref: Sym, Anon: Origin, Fns: []const FileDecl, Intersection: []const TypeId,
    Synth, ReverseMapped, Other,
}
pub union(enum) PropSource {
    Symbol: PropSym, Literal: FileId, Type, Parts: []const PropInfo, Mapped: []const PropInfo,
}

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn slice_mut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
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
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct VisitedTypes {
    inline_buf: [4]TypeId = [ 0, 0, 0, 0 ],
    len: usize = 0,
    overflow: VecBuf<TypeId> = VecBuf<TypeId>{},
    fn contains(ty: TypeId): bool {
        const inline_n = if (_.len < 4) _.len else 4;
        let i: usize = 0;
        while (i < inline_n) : (i += 1) { if (_.inline_buf[i] == ty) return true; }
        for (v of _.overflow.slice()) { if (v == ty) return true; }
        return false;
    }
    fn push(*_, ty: TypeId) {
        if (_.len < 4) { _.inline_buf[_.len] = ty; _.len += 1; }
        else { _.overflow.push(ty); _.len += 1; }
    }
}

pub struct TrustMemo {
    entries: VecBuf<MemoEntry> = VecBuf<MemoEntry>{},
    fn get(key: usize): Trust? {
        for (e of _.entries.slice()) { if (e.key == key) return e.val; }
        return null;
    }
    fn put(*_, key: usize, val: Trust) {
        for (*e of _.entries.slice_mut()) { if (e.key == key) { e.val = val; return; } }
        _.entries.push(MemoEntry{ key: key, val: val });
    }
}

pub struct TrustQueries {
    ctx: *!? = null, checked_elsewhere: []const FileId, memo: TrustMemo = TrustMemo{},
    role_of: *const fn (*!?, FileId) FileRole, runs_other_code: *const fn (*!?, FileId) bool,
    holds_code_that_never_runs: *const fn (*!?, FileId) bool, is_lib_file: *const fn (*!?, FileId) bool,
    decls_of: *const fn (*!?, Sym) DeclList, class_flags: *const fn (*!?, FileId, ClassId) Flags,
    is_compiled_file: *const fn (*!?, FileId) bool, int32_alias: *const fn (*!?) Sym?,
    is_stack_low: *const fn (*!?) bool, type_data: *const fn (*!?, TypeId) TypeData,
    mapped_modifiers_type: *const fn (*!?, TypeId) TypeId?, members_shape: *const fn (*!?, TypeId) MembersShape?,
    sig_decl_file: *const fn (*!?, SigId) FileId?, declarations_of_property: *const fn (*!?, PropSym) DeclList,

    fn file_trust(file: FileId): Trust {
        const trust = Trust.of_role(_.role_of(_.ctx, file));
        if (!trust.is_trusted() || _.runs_other_code(_.ctx, file)) return .Untrusted;
        if (_.checked_elsewhere.len > 0 && binary_search_file(_.checked_elsewhere, file)) return .Untrusted;
        return trust;
    }

    fn symbol_trust(symbol: Sym): Trust {
        return switch (_.decls_of(_.ctx, symbol)) {
            .Empty => .Untrusted,
            .One => |fd| _.file_trust(fd.file),
            .Many => |slice| _.strongest_decl_trust(slice),
            .Permanent => |slice| _.strongest_decl_trust(slice),
        };
    }

    fn strongest_decl_trust(decls: []const FileDecl): Trust {
        let trust: Trust = .Untrusted;
        for (fd of decls) trust = trust.strongest(_.file_trust(fd.file));
        return trust;
    }

    fn compiled_class(symbol: Sym): ClassRef? {
        let only_class: ClassRef? = null;
        switch (_.decls_of(_.ctx, symbol)) {
            .Empty => return null,
            .One => |fd| { switch (fd.decl) { .Class => |cid| { only_class = ClassRef{ file: fd.file, class_id: cid }; }, .Other => {} } },
            .Many => |slice| { only_class = find_unique_class(slice) ?? return null; },
            .Permanent => |slice| { only_class = find_unique_class(slice) ?? return null; },
        }
        const cls = only_class ?? return null;
        const is_ambient = (_.class_flags(_.ctx, cls.file, cls.class_id) & FLAGS_AMBIENT) != 0;
        const has_code = _.is_compiled_file(_.ctx, cls.file) || _.holds_code_that_never_runs(_.ctx, cls.file);
        return if (has_code && !is_ambient) cls else null;
    }

    fn member_trust(*_, declarations: DeclList): Trust {
        switch (declarations) {
            .Empty => return .Untrusted,
            .One => |fd| return _.file_trust(fd.file),
            .Many => |slice| return _.weakest_decl_trust(slice),
            .Permanent => |slice| {
                const key: usize? = if (slice.len > 4) unsafe { @intFromPtr(slice.ptr) } else null;
                if (k := key) { if (known := _.memo.get(k)) return known; }
                const trust = _.weakest_decl_trust(slice);
                if (k := key) _.memo.put(k, trust);
                return trust;
            },
        }
    }

    fn weakest_decl_trust(decls: []const FileDecl): Trust {
        if (decls.len == 0) return .Untrusted;
        let trust = _.file_trust(decls[0].file);
        let i: usize = 1;
        while (i < decls.len) : (i += 1) trust = trust.weakest(_.file_trust(decls[i].file));
        return trust;
    }

    fn is_type_function_file(file: FileId): bool {
        return _.file_trust(file).is_trusted() || _.is_lib_file(_.ctx, file);
    }

    fn is_transparent_alias(alias: Sym): bool {
        if (i32_sym := _.int32_alias(_.ctx)) { if (i32_sym == alias) return true; }
        return _.is_declared_in_type_function_files(alias);
    }

    fn is_declared_in_type_function_files(symbol: Sym): bool {
        const decls = _.decls_of(_.ctx, symbol);
        if (decls.is_empty()) return false;
        switch (decls) {
            .Empty => return false,
            .One => |fd| return _.is_type_function_file(fd.file),
            .Many => |slice| { for (fd of slice) { if (!_.is_type_function_file(fd.file)) return false; } return true; },
            .Permanent => |slice| { for (fd of slice) { if (!_.is_type_function_file(fd.file)) return false; } return true; },
        }
    }

    fn object_type_trust(*_, ty: TypeId): Trust {
        let visited = VisitedTypes{};
        return _.object_type_trust_within(ty, *visited);
    }

    fn object_type_trust_within(*_, ty: TypeId, visited: *VisitedTypes): Trust {
        if (visited.contains(ty) || _.is_stack_low(_.ctx)) return .Untrusted;
        visited.push(ty);
        return switch (_.type_data(_.ctx, ty)) {
            .Ref => |target| _.symbol_trust(target),
            .Anon => |origin| _.origin_trust(ty, origin, visited),
            .Fns => |decls| _.weakest_decl_trust(decls),
            .Intersection => |parts| {
                let trust: Trust = .Untrusted;
                for (part of parts) trust = trust.strongest(_.object_type_trust_within(part, visited));
                return trust;
            },
            .Synth, .ReverseMapped => _.members_trust(ty),
            .Other => .Untrusted,
        };
    }

    fn origin_trust(*_, ty: TypeId, origin: Origin, visited: *VisitedTypes): Trust {
        return switch (origin) {
            .TypeLiteral => |f| _.file_trust(f),
            .ObjectLiteral => |f| _.file_trust(f),
            .WidenedLiteral => |f| _.file_trust(f),
            .Mapped => |f| {
                if (mod_ty := _.mapped_modifiers_type(_.ctx, ty)) return _.object_type_trust_within(mod_ty, visited);
                return if (_.is_type_function_file(f)) .Trusted else .Untrusted;
            },
            .ClassStatic => |s| _.symbol_trust(s),
            .Function => |s| _.symbol_trust(s),
            .EnumObject => |s| _.symbol_trust(s),
            .Module => |s| _.symbol_trust(s),
            .Namespace => |s| _.symbol_trust(s),
            .GlobalThis => .Untrusted,
        };
    }

    fn members_trust(*_, ty: TypeId): Trust {
        const shape = _.members_shape(_.ctx, ty) ?? return .Untrusted;
        if (shape.props.len > 0) return _.strongest_prop_trust(shape.props);
        let has_any = false;
        let trust: Trust = .Trusted;
        for (sig of shape.call) {
            const f = _.sig_decl_file(_.ctx, sig) ?? return .Untrusted;
            trust = if (has_any) trust.weakest(_.file_trust(f)) else _.file_trust(f);
            has_any = true;
        }
        for (sig of shape.construct) {
            const f = _.sig_decl_file(_.ctx, sig) ?? return .Untrusted;
            trust = if (has_any) trust.weakest(_.file_trust(f)) else _.file_trust(f);
            has_any = true;
        }
        return if (has_any) trust else .Untrusted;
    }

    fn strongest_prop_trust(*_, props: []const PropInfo): Trust {
        let trust: Trust = .Untrusted;
        for (prop of props) {
            trust = trust.strongest(_.prop_trust(prop));
            if (trust.is_trusted()) break;
        }
        return trust;
    }

    fn prop_trust(*_, prop: PropInfo): Trust {
        if (_.is_stack_low(_.ctx)) return .Untrusted;
        return switch (prop.source) {
            .Symbol => |sym| _.member_trust(_.declarations_of_property(_.ctx, sym)),
            .Literal => |f| _.file_trust(f),
            .Type => .Untrusted,
            .Parts => |parts| _.strongest_prop_trust(parts),
            .Mapped => |parts| _.strongest_prop_trust(parts),
        };
    }
}

fn find_unique_class(slice: []const FileDecl): ClassRef? {
    let found: ClassRef? = null;
    for (fd of slice) {
        switch (fd.decl) {
            .Class => |cid| {
                if (found != null) return null;
                found = ClassRef{ file: fd.file, class_id: cid };
            },
            .Other => {},
        }
    }
    return found;
}

fn binary_search_file(sorted: []const FileId, target: FileId): bool {
    let lo: usize = 0; let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] < target) lo = mid + 1;
        else if (sorted[mid] > target) hi = mid;
        else return true;
    }
    return false;
}
