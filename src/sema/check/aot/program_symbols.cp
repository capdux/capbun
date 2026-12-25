// Source: bun-v1.5.0 src/sema/check/aot/program_symbols.rs | Eco: standalone
//! Resolves compiler-injected `bun` module symbols (`int32` alias and tag literal) for AOT checks.

pub const COMPILER_DECLARATIONS_PATH: []const u8 = "/$bun/types/compiler.d.ts";
pub const SYM_FLAG_TYPE_ALIAS: u32 = 1 << 19;

pub type FileId = u32;
pub type SymbolId = u32;
pub type TypeNodeId = u32;
pub type SigId = u32;
pub type Atom = u32;

pub struct Sym {
    file: FileId, id: SymbolId,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub struct TagLiteral {
    file: FileId, node: TypeNodeId,
    fn eql(other: TagLiteral): bool { return _.file == other.file && _.node == other.node; }
}

pub union(enum) Decl { alias: u32, other: u32 }
pub struct FileDecl { file: FileId, decl: Decl }
pub union(enum) TypeNodeKind { intersection: []const TypeNodeId, object, other }
pub union(enum) SigData { decl_file: FileId, other }

pub struct ProgramFiles {
    ctx: *!? = null, module_count: usize = 0,
    by_path_get_fn: *const fn (*!?, []const u8) FileId?,
    atom_lookup_fn: *const fn (*!?, []const u8) Atom?,
    try_find_ambient_module_fn: *const fn (*!?, Atom) Sym?,
    parts_fn: *const fn (*!?, Sym) []const Sym,
    export_of_fn: *const fn (*!?, Sym, Atom) Sym?,
    bound_lookup_export_fn: *const fn (*!?, FileId, SymbolId, Atom) SymbolId?,
    flags_fn: *const fn (*!?, Sym) u32,
    canonical_fn: *const fn (*!?, Sym) Sym,
    is_compile_build_fn: *const fn (*!?) bool,
    symbol_name_fn: *const fn (*!?, Sym) Atom,
    module_spells_name_fn: *const fn (*!?, usize, Atom) bool,
    decls_of_fn: *const fn (*!?, Sym) []const FileDecl,
    alias_type_node_fn: *const fn (*!?, FileId, u32) TypeNodeId,
    type_node_kind_fn: *const fn (*!?, FileId, TypeNodeId) TypeNodeKind,
}

pub struct ProgramSymbols {
    compiler_declarations: FileId? = null,
    bun_module_without_values: Sym? = null,
    int32: Sym? = null,
    int32_tag: TagLiteral? = null,
    is_int32_written: bool = false,

    /// Call before the first task: it reads the trees of every file.
    static fn resolve(files: ProgramFiles): ProgramSymbols {
        const declared_in = files.by_path_get_fn(files.ctx, COMPILER_DECLARATIONS_PATH);
        let symbols = ProgramSymbols{ compiler_declarations: declared_in };
        const opt_name = files.atom_lookup_fn(files.ctx, "bun");
        if (opt_name == null) return symbols;
        const opt_mod = files.try_find_ambient_module_fn(files.ctx, opt_name.?);
        if (opt_mod == null) return symbols;
        const bun_module = opt_mod.?;
        const parts = files.parts_fn(files.ctx, bun_module);
        let all_in_declared = parts.len == 0;
        if (decl_file := declared_in) {
            all_in_declared = true;
            for (part of parts) { if (part.file != decl_file) { all_in_declared = false; break; } }
        }
        if (all_in_declared) symbols.bun_module_without_values = bun_module;
        symbols.int32 = findTypeAlias(files, bun_module, "int32", declared_in);
        if (files.is_compile_build_fn(files.ctx)) {
            if (int32 := symbols.int32) symbols.is_int32_written = isSpelledBySomeFile(files, int32);
        }
        if (int32 := symbols.int32) symbols.int32_tag = findTagLiteral(files, int32);
        return symbols;
    }

    fn isBunModuleWithoutValues(module: Sym): bool {
        if (bm := _.bun_module_without_values) return bm.eql(module);
        return false;
    }
    fn int32Alias(): Sym? { return _.int32; }
    fn isInt32Written(): bool { return _.is_int32_written; }
    fn isInt32Tag(file: FileId, literal: TypeNodeId): bool {
        if (tag := _.int32_tag) return tag.eql(TagLiteral{ file: file, node: literal });
        return false;
    }
}

fn findExport(files: ProgramFiles, container: Sym, name_bytes: []const u8, declared_in: FileId?): Sym? {
    const opt_name = files.atom_lookup_fn(files.ctx, name_bytes);
    if (opt_name == null) return null;
    const name = opt_name.?;
    if (declared_in == null) return files.export_of_fn(files.ctx, container, name);
    const file = declared_in.?;
    for (part of files.parts_fn(files.ctx, container)) {
        if (part.file == file) {
            const opt_id = files.bound_lookup_export_fn(files.ctx, file, part.id, name);
            if (opt_id == null) return null;
            return Sym{ file: file, id: opt_id.? };
        }
    }
    return null;
}

fn findTypeAlias(files: ProgramFiles, container: Sym, name_bytes: []const u8, declared_in: FileId?): Sym? {
    const opt_alias = findExport(files, container, name_bytes, declared_in);
    if (opt_alias == null) return null;
    const alias = opt_alias.?;
    if ((files.flags_fn(files.ctx, alias) & SYM_FLAG_TYPE_ALIAS) != 0) return files.canonical_fn(files.ctx, alias);
    return null;
}

fn isSpelledBySomeFile(files: ProgramFiles, alias: Sym): bool {
    const name = files.symbol_name_fn(files.ctx, alias);
    let i: usize = 0;
    while (i < files.module_count) : (i += 1) { if (files.module_spells_name_fn(files.ctx, i, name)) return true; }
    return false;
}

fn findTagLiteral(files: ProgramFiles, int32: Sym): TagLiteral? {
    let found_file: FileId = 0;
    let found_alias: u32? = null;
    for (fd of files.decls_of_fn(files.ctx, int32)) {
        switch (fd.decl) { .alias a => { found_file = fd.file; found_alias = a; break; }, .other => {} }
    }
    if (found_alias == null) return null;
    const ty_node = files.alias_type_node_fn(files.ctx, found_file, found_alias.?);
    const parts: []const TypeNodeId = switch (files.type_node_kind_fn(files.ctx, found_file, ty_node)) {
        .intersection xs => xs, .object, .other => return null,
    };
    let literal: TypeNodeId? = null;
    for (part of parts) {
        if (files.type_node_kind_fn(files.ctx, found_file, part) == .object) {
            if (literal != null) return null;
            literal = part;
        }
    }
    if (lit := literal) return TagLiteral{ file: found_file, node: lit };
    return null;
}

fn isProgramSig(data: SigData, compiler_decls: FileId): bool {
    return switch (data) { .decl_file f => f != compiler_decls, .other => true };
}

pub fn removeCompilerSignatures(
    symbols: ProgramSymbols, sigs: []SigId, sig_len: *usize,
    sig_data_fn: *const fn (*!?, SigId) SigData, ctx: *!?,
) {
    if (symbols.compiler_declarations == null) return;
    const compiler_decls = symbols.compiler_declarations.?;
    let has_program_sig = false;
    let i: usize = 0;
    while (i < sig_len.*) : (i += 1) {
        if (isProgramSig(sig_data_fn(ctx, sigs[i]), compiler_decls)) { has_program_sig = true; break; }
    }
    if (!has_program_sig) return;
    let out: usize = 0;
    i = 0;
    while (i < sig_len.*) : (i += 1) {
        if (isProgramSig(sig_data_fn(ctx, sigs[i]), compiler_decls)) { sigs[out] = sigs[i]; out += 1; }
    }
    sig_len.* = out;
}
