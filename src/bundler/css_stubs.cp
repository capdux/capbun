// Source: bun-v1.5.0 src/bundler/css_stubs.rs | Eco: decouple
//! JS stub generation and cross-chunk copying for CSS imports in the bundler.
import input_source_map from "./input_source_map.cp";

pub const OwnedList = input_source_map.OwnedList;
pub const IndexInt = u32;
pub const INVALID_INDEX: IndexInt = std.math.maxInt(IndexInt);
pub const NAMESPACE_EXPORT_PART_INDEX: u32 = 1;

pub enum Format: u8 { Esm = 0, Cjs = 1, Iife = 2, InternalBakeDev = 3 }
pub enum Loader: u8 { Js = 0, Css = 1, Html = 2, Other = 3 }
pub enum Target: u8 { Browser = 0, Bun = 1, Node = 2 }
pub enum WrapKind: u8 { None = 0, Cjs = 1, Esm = 2 }
pub enum SymbolKind: u8 { Unbound = 0, Hoisted = 1, Other = 2 }
pub enum ScopeKind: u8 { Block = 0, Entry = 1 }
pub enum EntryPointKind: u8 { None = 0, UserSpecified = 1, Generated = 2, fn isEntryPoint(): bool { return _ != .None; } }

pub struct Index {
    raw: IndexInt = INVALID_INDEX,
    static fn init(v: IndexInt): Index { return Index{ raw: v }; }
    fn get(): IndexInt { return _.raw; }
    fn isInvalid(): bool { return _.raw == INVALID_INDEX; }
}

pub struct Ref {
    inner_index: u32 = 0, source_index: u32 = 0,
    static fn init(inner: u32, src: u32): Ref { return Ref{ inner_index: inner, source_index: src }; }
}

pub struct DynamicBitSet {
    words: OwnedList<u64>, bit_len: usize = 0,
    static fn init(): DynamicBitSet { return DynamicBitSet{ words: OwnedList<u64>.init(), bit_len: 0 }; }
    static fn initEmpty(bits: usize): DynamicBitSet {
        let bs = DynamicBitSet.init();
        const word_count = (bits + 63) / 64;
        bs.words.reserve(word_count);
        let i: usize = 0;
        while (i < word_count) : (i += 1) { bs.words.append(0); }
        bs.bit_len = bits;
        return move bs;
    }
    fn bitLength(): usize { return _.bit_len; }
    fn isSet(index: usize): bool {
        return index < _.bit_len && (_.words.slice()[index >> 6] & (@as(u64, 1) << @as(u6, @intCast(index & 63)))) != 0;
    }
    fn isSetAllowOutOfBound(index: usize, fallback: bool): bool { return if (index >= _.bit_len) fallback else _.isSet(index); }
    fn set(*_, index: usize) { if (index < _.bit_len) _.words.sliceMut()[index >> 6] |= (@as(u64, 1) << @as(u6, @intCast(index & 63))); }
    fn unset(*_, index: usize) { if (index < _.bit_len) _.words.sliceMut()[index >> 6] &= ~(@as(u64, 1) << @as(u6, @intCast(index & 63))); }
    fn count(): usize { let total: usize = 0; for (w of _.words.slice()) { total += @as(usize, @popCount(w)); } return total; }
    fn eql(other: *const DynamicBitSet): bool { return _.bit_len == other.bit_len && std.mem.eql(u64, _.words.slice(), other.words.slice()); }
    ~init() { _.words.~init(); }
}

pub struct Symbol { kind: SymbolKind = .Other, original_name: []const u8 = "" }
pub struct ScopeMember { name: []const u8, ref_val: Ref }
pub struct PartDependency { source_index: Index }
pub struct ImportRecord { source_index: Index = Index{}, was_originally_bare_import: bool = false }
pub struct StubKeyEntry { css_index: IndexInt, target: u8, stub_index: Index }
pub struct AstPart {
    can_be_removed_if_unused: bool = false, has_lazy_null_export: bool = false, dependencies: OwnedList<PartDependency>,
    static fn init(): AstPart { return AstPart{ dependencies: OwnedList<PartDependency>.init() }; }
    ~init() { _.dependencies.~init(); }
}
pub struct InputFile {
    path_text: []const u8 = "", source_index: Index = Index{}, is_unread_css_stub: bool = false,
    loader: Loader = .Js, css_source_index: Index? = null, entry_point_kind: EntryPointKind = .None,
}

pub struct LazyExportAst {
    has_lazy_export: bool = false, target: Target = .Browser, module_scope_kind: ScopeKind = .Block,
    exports_ref: Ref = Ref{}, module_ref: Ref = Ref{}, wrapper_ref: Ref = Ref{}, scope_uses_tracked: bool = false,
    scope_use_indices: OwnedList<u32>, symbols: OwnedList<Symbol>, scope_members: OwnedList<ScopeMember>,
    parts: OwnedList<AstPart>, import_records: OwnedList<ImportRecord>, export_part_indices: OwnedList<u32>,
    ~init() {
        _.scope_use_indices.~init(); _.symbols.~init(); _.scope_members.~init();
        for (*p of _.parts.sliceMut()) { p.~init(); }
        _.parts.~init(); _.import_records.~init(); _.export_part_indices.~init();
    }
}

fn declareSymbol(ast: *LazyExportAst, source_index: IndexInt, kind: SymbolKind, name: []const u8, is_stub: bool): Ref {
    const r = Ref.init(@as(u32, @intCast(ast.symbols.len())), source_index);
    ast.symbols.append(Symbol{ kind: kind, original_name: name });
    if (is_stub && kind != .Other) ast.scope_members.append(ScopeMember{ name: name, ref_val: r });
    return r;
}

/// Builds a lazy export AST for a CSS stub without invoking the JS parser.
pub fn lazyExportAst(source_index: IndexInt, is_stub: bool): LazyExportAst {
    let ast = LazyExportAst{
        has_lazy_export: true, module_scope_kind: .Entry,
        scope_use_indices: OwnedList<u32>.init(), symbols: OwnedList<Symbol>.init(),
        scope_members: OwnedList<ScopeMember>.init(), parts: OwnedList<AstPart>.init(),
        import_records: OwnedList<ImportRecord>.init(), export_part_indices: OwnedList<u32>.init(),
    };
    ast.symbols.reserve(if (is_stub) 8 else 3);
    ast.exports_ref = declareSymbol(&ast, source_index, .Hoisted, "exports", is_stub);
    ast.module_ref = declareSymbol(&ast, source_index, .Hoisted, "module", is_stub);
    if (is_stub) {
        * = declareSymbol(&ast, source_index, .Unbound, "require", true);
        * = declareSymbol(&ast, source_index, .Unbound, "__dirname", true);
        * = declareSymbol(&ast, source_index, .Unbound, "__filename", true);
        ast.scope_use_indices.append(ast.exports_ref.inner_index);
        ast.scope_use_indices.append(ast.module_ref.inner_index);
        ast.scope_uses_tracked = true;
    }
    ast.wrapper_ref = declareSymbol(&ast, source_index, .Other, "require_css", is_stub);
    let p0 = AstPart.init(); p0.can_be_removed_if_unused = true;
    let p1 = AstPart.init(); p1.has_lazy_null_export = true;
    ast.parts.append(p0); ast.parts.append(p1);
    ast.export_part_indices.append(NAMESPACE_EXPORT_PART_INDEX);
    return move ast;
}

pub struct BundleGraph {
    css_file_count: u32 = 0, asts: OwnedList<LazyExportAst>, input_files: OwnedList<InputFile>, has_css_ast: OwnedList<bool>,

    /// Redirects JS imports of CSS files to generated JS stubs so JS only imports JS.
    fn generateJsStubsForCss(*_, output_format: Format) {
        if (_.css_file_count == 0 || output_format == .InternalBakeDev) return;
        let stubs = OwnedList<StubKeyEntry>.init();
        const initial_count = _.asts.len();
        let importer: usize = 0;
        while (importer < initial_count) : (importer += 1) {
            if (_.has_css_ast.slice()[importer] || _.input_files.slice()[importer].loader == .Html) continue;
            const target = _.asts.slice()[importer].target;
            const rec_count = _.asts.slice()[importer].import_records.len();
            let rec_idx: usize = 0;
            while (rec_idx < rec_count) : (rec_idx += 1) {
                const other = _.asts.slice()[importer].import_records.slice()[rec_idx].source_index;
                if (other.isInvalid() || !_.has_css_ast.slice()[@as(usize, other.get())]) continue;
                if (stubs.len() == 0) {
                    const count = @as(usize, _.css_file_count);
                    stubs.reserve(count); _.asts.reserve(count); _.input_files.reserve(count);
                }
                let found_stub: Index? = null;
                for (e of stubs.slice()) {
                    if (e.css_index == other.get() && e.target == @intFromEnum(target)) { found_stub = e.stub_index; break; }
                }
                const stub_idx = found_stub ?? blk: {
                    const created = _.appendJsStubForCss(other, target);
                    stubs.append(StubKeyEntry{ css_index: other.get(), target: @intFromEnum(target), stub_index: created });
                    break :blk created;
                };
                const rec = &_.asts.sliceMut()[importer].import_records.sliceMut()[rec_idx];
                rec.source_index = stub_idx;
                if (!rec.was_originally_bare_import) _.input_files.sliceMut()[@as(usize, stub_idx.get())].is_unread_css_stub = false;
            }
        }
    }

    fn appendJsStubForCss(*_, css: Index, target: Target): Index {
        const css_file = _.input_files.slice()[@as(usize, css.get())];
        const next_idx = Index.init(@as(IndexInt, @intCast(_.input_files.len())));
        let ast = lazyExportAst(next_idx.get(), true);
        ast.target = target;
        _.asts.append(ast); _.has_css_ast.append(false);
        _.input_files.append(InputFile{
            path_text: css_file.path_text, source_index: next_idx, is_unread_css_stub: true,
            loader: css_file.loader, css_source_index: css,
        });
        return next_idx;
    }

    ~init() { for (*a of _.asts.sliceMut()) { a.~init(); } _.asts.~init(); _.input_files.~init(); _.has_css_ast.~init(); }
}

pub struct LinkerStubContext {
    code_splitting: bool = false, files: []const InputFile, asts: []const LazyExportAst, wraps: []const WrapKind,
    parts_live: []const DynamicBitSet, entry_bits: []const DynamicBitSet, files_live: *const DynamicBitSet,
    reachable_files: []const Index, entry_points: []const IndexInt, entry_point_part_indices: []const u32,
    stable_source_indices: []const u32, copied_css_stubs: DynamicBitSet,

    fn canBeCopied(file: IndexInt): bool {
        const idx = @as(usize, file);
        const f = _.files[idx];
        return f.css_source_index != null && !f.is_unread_css_stub && _.wraps[idx] == .None
            && !_.parts_live[idx].isSet(@as(usize, NAMESPACE_EXPORT_PART_INDEX)) && !f.entry_point_kind.isEntryPoint();
    }

    /// Finds CSS stubs imported across chunk boundaries so each reader prints a local copy.
    fn findCopiedCssStubs(): DynamicBitSet {
        if (!_.code_splitting) return DynamicBitSet.init();
        let any_copyable = false;
        for (rf of _.reachable_files) {
            const f = rf.get();
            if (_.files_live.isSet(@as(usize, f)) && _.canBeCopied(f)) { any_copyable = true; break; }
        }
        if (!any_copyable) return DynamicBitSet.init();
        let copied = DynamicBitSet.initEmpty(_.files.len);
        let deps = OwnedList<IndexInt>.init();
        for (rf of _.reachable_files) {
            const file = rf.get();
            if (!_.files_live.isSet(@as(usize, file))) continue;
            deps.len_val = 0;
            _.collectFilesReadBy(file, &deps);
            for (other of deps.slice()) {
                if (_.canBeCopied(other) && !_.entry_bits[@as(usize, file)].eql(&_.entry_bits[@as(usize, other)])) copied.set(@as(usize, other));
            }
        }
        for (entry of _.entry_points) {
            const part_idx = @as(usize, _.entry_point_part_indices[@as(usize, entry)]);
            const parts = _.asts[@as(usize, entry)].parts.slice();
            if (part_idx < parts.len) {
                for (dep of parts[part_idx].dependencies.slice()) { copied.unset(@as(usize, dep.source_index.get())); }
            }
        }
        return if (copied.count() == 0) DynamicBitSet.init() else move copied;
    }

    fn isCopiedCssStub(file: IndexInt): bool { return _.copied_css_stubs.isSetAllowOutOfBound(@as(usize, file), false); }

    fn cssStubsCopiedInto(chunk_files: []const IndexInt): OwnedList<IndexInt> {
        if (_.copied_css_stubs.bitLength() == 0) return OwnedList<IndexInt>.init();
        let stubs = OwnedList<IndexInt>.init();
        let deps = OwnedList<IndexInt>.init();
        for (file of chunk_files) {
            deps.len_val = 0;
            _.collectFilesReadBy(file, &deps);
            for (other of deps.slice()) { if (_.isCopiedCssStub(other)) stubs.append(other); }
        }
        let items = stubs.sliceMut();
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            const key_ord = _.stable_source_indices[@as(usize, key)];
            let j: usize = i;
            while (j > 0 && _.stable_source_indices[@as(usize, items[j - 1])] > key_ord) : (j -= 1) { items[j] = items[j - 1]; }
            items[j] = key;
        }
        if (items.len > 1) {
            let write_idx: usize = 1; let read_idx: usize = 1;
            while (read_idx < items.len) : (read_idx += 1) {
                if (items[read_idx] != items[write_idx - 1]) { items[write_idx] = items[read_idx]; write_idx += 1; }
            }
            stubs.len_val = write_idx;
        }
        return move stubs;
    }

    fn collectFilesReadBy(file: IndexInt, out: *OwnedList<IndexInt>) {
        const idx = @as(usize, file);
        const parts = _.asts[idx].parts.slice();
        let p: usize = 0;
        while (p < parts.len) : (p += 1) {
            if (!_.parts_live[idx].isSet(p)) continue;
            for (dep of parts[p].dependencies.slice()) { out.append(dep.source_index.get()); }
        }
    }

    ~init() { _.copied_css_stubs.~init(); }
}
