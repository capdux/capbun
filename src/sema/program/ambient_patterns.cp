// Source: bun-v1.5.0 src/sema/program/ambient_patterns.rs | Eco: standalone
//! Pattern ambient modules (`declare module "*.css" with { type: "css" } {}`), merging, attribute subtyping, and resolution.

pub type Atom = u32;
pub type FileId = u32;
pub type ExprId = u32;
pub type TypeNodeId = u32;
pub type PropId = u32;
pub type MemberId = u32;
pub type ModuleId = u32;
pub type AliasId = u32;
pub type SymbolId = u32;

pub const ATOM_NONE: Atom = 0;
pub const TYPE_NODE_NONE: TypeNodeId = 0xFFFF_FFFF;

pub enum Keyword: u8 { String, Unknown, Any, Other }
pub enum MemberKind: u8 { Property, Method, Other }

pub struct Sym {
    file: FileId = 0,
    id: SymbolId = 0,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub struct ModuleAttribute { name: Atom, values: []const Atom, wide: Keyword? }
pub struct AmbientPattern { prefix: []const u8, suffix: []const u8, symbol: Sym, attributes: []const ModuleAttribute }
pub struct PatternAugmentation { merged: Sym, target: Sym }
pub struct ImportAttribute { name: Atom, value: Atom? }
pub struct Span { start: u32 = 0, len: u32 = 0 }
pub union(enum) ExprKind { Object: Span, String: Atom, Other: void }
pub struct TypeRefData { name_len: u32, first_name: Atom, args_empty: bool }
pub union(enum) TypeNodeKind { Object: Span, StringLit: Atom, Keyword: Keyword, Union: []const TypeNodeId, Ref: TypeRefData, Other: void }
pub union(enum) Decl { Module: ModuleId, Alias: AliasId, Other: void }
pub struct DeclSite { file: FileId, decl: Decl }
pub struct FileTypeNode { file: FileId, node: TypeNodeId }
pub struct AliasInfo { type_params_empty: bool, ty: TypeNodeId }
pub struct PatternDeclEntry { name: Atom, id: SymbolId }

pub struct DynList<T> {
    ptr: ([*]T)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn asSlice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const next_cap = if (_.cap == 0) usize(4) else _.cap * 2;
            const next = unsafe { std.heap.page_allocator.alloc(T, next_cap) catch return };
            unsafe {
                if (old := _.ptr) { @memcpy(next[0.._.len], old[0.._.len]); std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = next.ptr;
            _.cap = next_cap;
        }
        if (_.ptr != null) { let p = _.ptr.?; unsafe { p[_.len] = item; } _.len += 1; }
    }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub type ImportAttributes = DynList<ImportAttribute>;

fn retainImportAttrNotName(attrs: *ImportAttributes, name: Atom) {
    if (attrs.ptr == null) return;
    let p = attrs.ptr.?;
    let write: usize = 0;
    let i: usize = 0;
    while (i < attrs.len) : (i += 1) {
        const item = unsafe { p[i] };
        if (item.name != name) { unsafe { p[write] = item; } write += 1; }
    }
    attrs.len = write;
}

fn sortAndDedupAtoms(list: *DynList<Atom>) {
    if (list.len <= 1 || list.ptr == null) return;
    let p = list.ptr.?;
    let items = unsafe { p[0..list.len] };
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
    let write: usize = 1;
    let k: usize = 1;
    while (k < items.len) : (k += 1) {
        if (items[k] != items[write - 1]) { items[write] = items[k]; write += 1; }
    }
    list.len = write;
}

fn containsAtom(haystack: []const Atom, needle: Atom): bool {
    for (v of haystack) { if (v == needle) return true; }
    return false;
}

fn attrsEqual(a: []const ModuleAttribute, b: []const ModuleAttribute): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i].name != b[i].name || a[i].wide != b[i].wide || !std.mem.eql(Atom, a[i].values, b[i].values)) return false;
    }
    return true;
}

pub fn isAssignable(import_attrs: []const ImportAttribute, module_attrs: []const ModuleAttribute): bool {
    for (expected of module_attrs) {
        let matched = false;
        for (given of import_attrs) {
            if (given.name == expected.name) {
                if (val := given.value) matched = expected.wide != null || containsAtom(expected.values, val);
                break;
            }
        }
        if (!matched) return false;
    }
    return true;
}

pub fn isProperSubtype(source: []const ModuleAttribute, target: []const ModuleAttribute): bool {
    if (attrsEqual(source, target)) return false;
    for (expected of target) {
        let found: ModuleAttribute? = null;
        for (given of source) {
            if (given.name == expected.name) { found = given; break; }
        }
        const g = found ?? return false;
        if (gw := g.wide) {
            const ew = expected.wide ?? return false;
            if (gw != ew && gw != .String) return false;
        } else if (expected.wide == null) {
            for (v of g.values) { if (!containsAtom(expected.values, v)) return false; }
        }
    }
    return true;
}

fn wideRank(kw: Keyword): u8 { return switch (kw) { .String => 0, .Unknown => 1, .Any => 2, .Other => 0 }; }

pub type AssignablePredicate = *const fn (*!?, *const AmbientPattern!) bool;

pub struct AmbientHost {
    ctx: *!? = null,
    expr_kind: *const fn (*!?, FileId, ExprId) ExprKind,
    prop_name: *const fn (*!?, FileId, PropId) Atom?,
    prop_value: *const fn (*!?, FileId, PropId) ExprId,
    decls_of: *const fn (*!?, Sym) []const DeclSite,
    module_is_string_name: *const fn (*!?, FileId, ModuleId) bool,
    module_attributes: *const fn (*!?, FileId, ModuleId) TypeNodeId,
    canonical: *const fn (*!?, Sym) Sym,
    merge_symbol: *const fn (*!?, Sym, Sym, bool) Sym,
    type_node_kind: *const fn (*!?, FileId, TypeNodeId) TypeNodeKind,
    member_name: *const fn (*!?, FileId, MemberId) Atom?,
    member_kind: *const fn (*!?, FileId, MemberId) MemberKind,
    member_ty: *const fn (*!?, FileId, MemberId) TypeNodeId,
    global_symbol: *const fn (*!?, Atom) Sym?,
    alias_info: *const fn (*!?, FileId, AliasId) AliasInfo,
    pattern_ambient_decls: *const fn (*!?, FileId) []const PatternDeclEntry,
    symbol_decls: *const fn (*!?, FileId, SymbolId) []const Decl,
    atom_bytes: *const fn (*!?, Atom) []const u8,
    arena_copy_bytes: *const fn (*!?, []const u8) []const u8,
    arena_copy_atoms: *const fn (*!?, []const Atom) []const Atom,
    arena_copy_attrs: *const fn (*!?, []const ModuleAttribute) []const ModuleAttribute,
    arena_copy_u32s: *const fn (*!?, []const u32) []const u32,
    pattern_augmentation: *const fn (*!?, Atom) PatternAugmentation?,
}

pub struct AmbientFiles {
    host: AmbientHost,
    ambient_patterns: DynList<AmbientPattern> = DynList<AmbientPattern>{},
    by_end: [257][]const u32 = [ [] ; 257 ],
    has_by_end: bool = false,

    fn importAttributes(file: FileId, object_opt: ExprId?): ImportAttributes {
        const ctx = _.host.ctx;
        let attrs = ImportAttributes{};
        const obj = object_opt ?? return attrs;
        const props = switch (_.host.expr_kind(ctx, file, obj)) { .Object sp => sp, else => return attrs };
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const p: PropId = props.start + i;
            const name = _.host.prop_name(ctx, file, p) ?? continue;
            const val: Atom? = switch (_.host.expr_kind(ctx, file, _.host.prop_value(ctx, file, p))) {
                .String text => text,
                else => null,
            };
            retainImportAttrNotName(*attrs, name);
            attrs.push(ImportAttribute{ name: name, value: val });
        }
        return attrs;
    }

    fn attributesTypeLiteralOfModule(module: Sym): FileTypeNode? {
        const ctx = _.host.ctx;
        for (site of _.host.decls_of(ctx, module)) {
            switch (site.decl) {
                .Module m => {
                    if (_.host.module_is_string_name(ctx, site.file, m)) {
                        const attr_node = _.host.module_attributes(ctx, site.file, m);
                        return if (attr_node != TYPE_NODE_NONE) FileTypeNode{ file: site.file, node: attr_node } else null;
                    }
                }
                else => {}
            }
        }
        return null;
    }

    fn attributesOfModule(module: Sym): []const ModuleAttribute {
        const ctx = _.host.ctx;
        const lit = _.attributesTypeLiteralOfModule(module) ?? return [];
        const canon = _.host.canonical(ctx, module);
        for (pat of _.ambient_patterns.asSlice()) {
            if (_.host.canonical(ctx, pat.symbol).eql(canon)) return pat.attributes;
        }
        return _.attributesOfTypeLiteral(lit.file, lit.node);
    }

    fn attributesOfTypeLiteral(file: FileId, attributes: TypeNodeId): []const ModuleAttribute {
        const ctx = _.host.ctx;
        if (attributes == TYPE_NODE_NONE) return [];
        const members = switch (_.host.type_node_kind(ctx, file, attributes)) { .Object sp => sp, else => return [] };
        if (members.len == 0) return [];
        let found = unsafe { std.heap.page_allocator.alloc(ModuleAttribute, usize(members.len)) catch return [] };
        defer unsafe { std.heap.page_allocator.free(found); }
        let found_len: usize = 0;
        let i: u32 = 0;
        while (i < members.len) : (i += 1) {
            const m: MemberId = members.start + i;
            const name = _.host.member_name(ctx, file, m) ?? continue;
            let dup = false;
            for (prev of found[0..found_len]) { if (prev.name == name) { dup = true; break; } }
            if (dup) continue;
            let values = DynList<Atom>{};
            let wide: Keyword? = null;
            const ok = _.host.member_kind(ctx, file, m) == .Property && _.stringLiteralsOfType(file, _.host.member_ty(ctx, file, m), 0, *values, *wide);
            if (!ok) wide = null;
            if (!ok || wide != null) values.len = 0;
            sortAndDedupAtoms(*values);
            found[found_len] = ModuleAttribute{ name: name, values: _.host.arena_copy_atoms(ctx, values.asSlice()), wide: wide };
            found_len += 1;
        }
        let a: usize = 1;
        while (a < found_len) : (a += 1) {
            const key = found[a];
            let b = a;
            while (b > 0 && found[b - 1].name > key.name) : (b -= 1) found[b] = found[b - 1];
            found[b] = key;
        }
        return _.host.arena_copy_attrs(ctx, found[0..found_len]);
    }

    fn stringLiteralsOfType(file: FileId, node: TypeNodeId, depth: u32, values: *DynList<Atom>, wide: *Keyword?): bool {
        if (node == TYPE_NODE_NONE || depth > 8) return false;
        const ctx = _.host.ctx;
        switch (_.host.type_node_kind(ctx, file, node)) {
            .StringLit text => { values.push(text); return true; }
            .Keyword kw => {
                if (kw == .Other) return false;
                if (cur := wide.*) { if (wideRank(cur) < wideRank(kw)) wide.* = kw; } else wide.* = kw;
                return true;
            }
            .Union types => {
                for (t of types) { if (!_.stringLiteralsOfType(file, t, depth + 1, values, wide)) return false; }
                return true;
            }
            .Ref r => {
                if (r.name_len != 1 || !r.args_empty) return false;
                const sym = _.host.global_symbol(ctx, r.first_name) ?? return false;
                for (site of _.host.decls_of(ctx, sym)) {
                    switch (site.decl) {
                        .Alias a => {
                            const info = _.host.alias_info(ctx, site.file, a);
                            return info.type_params_empty && _.stringLiteralsOfType(site.file, info.ty, depth + 1, values, wide);
                        }
                        else => {}
                    }
                }
                return false;
            }
            else => return false,
        }
    }

    fn addPatternAmbientModules(*_, file: FileId) {
        const ctx = _.host.ctx;
        for (entry of _.host.pattern_ambient_decls(ctx, file)) {
            const text = _.host.atom_bytes(ctx, entry.name);
            const star = std.mem.indexOfScalar(u8, text, '*') ?? continue;
            let attr_node: TypeNodeId = TYPE_NODE_NONE;
            for (d of _.host.symbol_decls(ctx, file, entry.id)) {
                switch (d) { .Module m => { attr_node = _.host.module_attributes(ctx, file, m); break; } else => {} }
            }
            _.ambient_patterns.push(AmbientPattern{
                prefix: _.host.arena_copy_bytes(ctx, text[0..star]),
                suffix: _.host.arena_copy_bytes(ctx, text[star + 1..]),
                symbol: Sym{ file: file, id: entry.id },
                attributes: _.attributesOfTypeLiteral(file, attr_node),
            });
        }
    }

    fn mergePatternAmbientModules(*_) {
        if (_.ambient_patterns.len == 0) return;
        const ctx = _.host.ctx;
        const orig = _.ambient_patterns.asSlice();
        let grouped = unsafe { std.heap.page_allocator.alloc(AmbientPattern, orig.len) catch return };
        defer unsafe { std.heap.page_allocator.free(grouped); }
        let grouped_len: usize = 0;
        for (pat of orig) {
            let merged_idx: usize? = null;
            let g: usize = 0;
            while (g < grouped_len) : (g += 1) {
                if (std.mem.eql(u8, grouped[g].prefix, pat.prefix) && std.mem.eql(u8, grouped[g].suffix, pat.suffix) && attrsEqual(grouped[g].attributes, pat.attributes)) { merged_idx = g; break; }
            }
            if (idx := merged_idx) {
                const target = _.host.canonical(ctx, grouped[idx].symbol);
                if (!target.eql(_.host.canonical(ctx, pat.symbol))) grouped[idx].symbol = _.host.merge_symbol(ctx, target, pat.symbol, false);
            } else { grouped[grouped_len] = pat; grouped_len += 1; }
        }
        if (_.ambient_patterns.ptr != null) {
            let p = _.ambient_patterns.ptr.?;
            unsafe { @memcpy(p[0..grouped_len], grouped[0..grouped_len]); }
            _.ambient_patterns.len = grouped_len;
        }
        let counts: [257]usize = [ 0 ; 257 ];
        for (gp of grouped[0..grouped_len]) counts[if (gp.suffix.len == 0) 256 else usize(gp.suffix[gp.suffix.len - 1])] += 1;
        let b: usize = 0;
        while (b < 257) : (b += 1) {
            if (counts[b] == 0) { _.by_end[b] = []; continue; }
            let tmp = unsafe { std.heap.page_allocator.alloc(u32, counts[b]) catch continue };
            defer unsafe { std.heap.page_allocator.free(tmp); }
            let pos: usize = 0;
            let k: usize = 0;
            while (k < grouped_len) : (k += 1) {
                const suf = grouped[k].suffix;
                if ((if (suf.len == 0) 256 else usize(suf[suf.len - 1])) == b) { tmp[pos] = u32(k); pos += 1; }
            }
            _.by_end[b] = _.host.arena_copy_u32s(ctx, tmp[0..pos]);
        }
        _.has_by_end = true;
    }

    fn isPatternAmbientModule(module: Sym): bool {
        const ctx = _.host.ctx;
        const canon = _.host.canonical(ctx, module);
        for (pat of _.ambient_patterns.asSlice()) { if (_.host.canonical(ctx, pat.symbol).eql(canon)) return true; }
        return false;
    }

    fn patternAmbientModule(spec: Atom, is_assignable_fn: AssignablePredicate, pred_ctx: *!?): Sym? {
        const ctx = _.host.ctx;
        const text = _.host.atom_bytes(ctx, spec);
        const pats = _.ambient_patterns.asSlice();
        if (pats.len == 0) return null;
        let cands = unsafe { std.heap.page_allocator.alloc(u32, pats.len) catch return null };
        defer unsafe { std.heap.page_allocator.free(cands); }
        let clen: usize = 0;
        if (_.has_by_end) {
            if (text.len > 0) {
                for (at of _.by_end[usize(text[text.len - 1])]) { if (matchesPattern(text, unsafe { &pats[usize(at)] }, is_assignable_fn, pred_ctx)) { cands[clen] = at; clen += 1; } }
            }
            for (at of _.by_end[256]) { if (matchesPattern(text, unsafe { &pats[usize(at)] }, is_assignable_fn, pred_ctx)) { cands[clen] = at; clen += 1; } }
        } else {
            let idx: usize = 0;
            while (idx < pats.len) : (idx += 1) { if (matchesPattern(text, unsafe { &pats[idx] }, is_assignable_fn, pred_ctx)) { cands[clen] = u32(idx); clen += 1; } }
        }
        if (clen == 0) return null;
        let has_attrs = false;
        for (at of cands[0..clen]) { if (pats[usize(at)].attributes.len > 0) { has_attrs = true; break; } }
        if (has_attrs) {
            let kept = unsafe { std.heap.page_allocator.alloc(u32, clen) catch return null };
            defer unsafe { std.heap.page_allocator.free(kept); }
            let klen: usize = 0;
            for (ca_idx of cands[0..clen]) {
                const ca = pats[usize(ca_idx)].attributes;
                let dominated = false;
                for (cb_idx of cands[0..clen]) { if (isProperSubtype(pats[usize(cb_idx)].attributes, ca)) { dominated = true; break; } }
                if (!dominated) { kept[klen] = ca_idx; klen += 1; }
            }
            @memcpy(cands[0..klen], kept[0..klen]);
            clen = klen;
            if (clen == 0) return null;
        }
        let best_at = cands[0];
        let best_prefix = pats[usize(best_at)].prefix.len;
        for (at of cands[1..clen]) {
            const plen = pats[usize(at)].prefix.len;
            if (plen > best_prefix || (plen == best_prefix && at < best_at)) { best_at = at; best_prefix = plen; }
        }
        const best = _.host.canonical(ctx, pats[usize(best_at)].symbol);
        if (aug := _.host.pattern_augmentation(ctx, spec)) { if (_.host.canonical(ctx, aug.target).eql(best)) return _.host.canonical(ctx, aug.merged); }
        return best;
    }
}

fn matchesPattern(text: []const u8, pat: *const AmbientPattern!, pred: AssignablePredicate, pred_ctx: *!?): bool {
    return unsafe { text.len >= pat.prefix.len + pat.suffix.len && std.mem.startsWith(u8, text, pat.prefix) && std.mem.endsWith(u8, text, pat.suffix) && pred(pred_ctx, pat) };
}
