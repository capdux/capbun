// Source: bun-v1.5.0 src/bundler/aot/defines.rs | Eco: decouple
//! Conversion of bundler `--define`, `--drop`, and feature flags into sorted AOT FoldOptions.

import ism from "../input_source_map.cp";
import dv from "./data_values.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type Atom = dv.Atom;
pub type Interner = dv.Interner;
pub type DataArena = dv.DataArena;
pub type DataValue = dv.DataValue;
pub type DataLog = dv.DataLog;
pub type ExprStore = dv.ExprStore;

pub const NAME_OF_IMPORT_META: []const u8 = "import.meta";
pub const FLAG_ONLY_MATCHES_PLAIN_DOT: u8 = 1;

pub enum DefineExprKind: u8 { None = 0, Constant = 1, Injected = 2, Parts = 3 }

pub struct DefineExpr {
    kind: DefineExprKind = .None,
    expr_idx: usize = 0,
    parts: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),

    static fn makeConstant(idx: usize): DefineExpr { return DefineExpr{ kind: .Constant, expr_idx: idx }; }
    static fn makeInjected(idx: usize): DefineExpr { return DefineExpr{ kind: .Injected, expr_idx: idx }; }
    static fn makeParts(segments: []const []const u8): DefineExpr {
        let list = OwnedList<OwnedBytes>.init();
        for (seg of segments) { list.append(OwnedBytes.fromSlice(seg)); }
        return DefineExpr{ kind: .Parts, parts: move list };
    }

    fn clone(): DefineExpr {
        let list = OwnedList<OwnedBytes>.init();
        for (p of _.parts.slice()) { list.append(OwnedBytes.fromSlice(p.slice())); }
        return DefineExpr{ kind: _.kind, expr_idx: _.expr_idx, parts: move list };
    }

    ~init() {
        for (*p of _.parts.sliceMut()) { p.~init(); }
        _.parts.~init();
    }
}

pub struct DefineTableEntry {
    key_parts: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    expr: DefineExpr = DefineExpr{},
    flags: u8 = 0,

    ~init() {
        for (*k of _.key_parts.sliceMut()) { k.~init(); }
        _.key_parts.~init();
        _.expr.~init();
    }
}

pub struct DefineTable {
    entries: OwnedList<DefineTableEntry> = OwnedList<DefineTableEntry>.init(),

    static fn init(): DefineTable { return DefineTable{}; }

    fn insert(*_, parts: []const []const u8, move expr: DefineExpr, flags: u8) {
        let kp = OwnedList<OwnedBytes>.init();
        for (p of parts) { kp.append(OwnedBytes.fromSlice(p)); }
        _.entries.append(DefineTableEntry{ key_parts: move kp, expr: move expr, flags: flags });
    }

    ~init() {
        for (*e of _.entries.sliceMut()) { e.~init(); }
        _.entries.~init();
    }
}

pub enum DefineRootKind: u8 { Global = 0, ImportMeta = 1 }

pub struct DefineRoot {
    kind: DefineRootKind = .Global,
    atom: Atom = 0,

    static fn makeGlobal(a: Atom): DefineRoot { return DefineRoot{ kind: .Global, atom: a }; }
    static fn makeImportMeta(): DefineRoot { return DefineRoot{ kind: .ImportMeta, atom: 0 }; }

    fn eql(other: DefineRoot): bool {
        return _.kind == other.kind && (_.kind == .ImportMeta || _.atom == other.atom);
    }
}

pub struct DefinePath {
    root: DefineRoot = DefineRoot{},
    members: OwnedList<Atom> = OwnedList<Atom>.init(),

    fn clone(): DefinePath {
        let m = OwnedList<Atom>.init();
        for (a of _.members.slice()) { m.append(a); }
        return DefinePath{ root: _.root, members: move m };
    }

    fn eql(other: DefinePath): bool {
        if (!_.root.eql(other.root)) return false;
        const a = _.members.slice();
        const b = other.members.slice();
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
        return true;
    }

    ~init() { _.members.~init(); }
}

pub enum ConstantKind: u8 { Undefined = 0, Null = 1, Boolean = 2, Number = 3, String = 4, BigInt = 5 }

pub struct ConstantValue {
    kind: ConstantKind = .Undefined,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    atom_val: Atom = 0,

    fn eql(other: ConstantValue): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Undefined, .Null => return true,
            .Boolean => return _.bool_val == other.bool_val,
            .Number => return (std.math.isNan(_.num_val) && std.math.isNan(other.num_val)) || _.num_val == other.num_val,
            .String, .BigInt => return _.atom_val == other.atom_val,
        }
    }
}

pub enum DefineValueKind: u8 { Constant = 0, Data = 1, Syntax = 2, GlobalPath = 3 }

pub struct DefineValue {
    kind: DefineValueKind = .Constant,
    constant: ConstantValue = ConstantValue{},
    data: DataValue = DataValue.makeUndefined(),
    atoms: OwnedList<Atom> = OwnedList<Atom>.init(),

    static fn makeConstant(c: ConstantValue): DefineValue {
        return DefineValue{ kind: .Constant, constant: c };
    }
    static fn makeData(v: DataValue): DefineValue {
        return DefineValue{ kind: .Data, data: v };
    }
    static fn makeSyntax(move list: OwnedList<Atom>): DefineValue {
        return DefineValue{ kind: .Syntax, atoms: move list };
    }
    static fn makeGlobalPath(move list: OwnedList<Atom>): DefineValue {
        return DefineValue{ kind: .GlobalPath, atoms: move list };
    }

    fn eql(arena: DataArena, other: DefineValue): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Constant => return _.constant.eql(other.constant),
            .Data => return dv.dataValueEql(arena, _.data, other.data),
            .Syntax, .GlobalPath => {
                const a = _.atoms.slice();
                const b = other.atoms.slice();
                if (a.len != b.len) return false;
                let i: usize = 0;
                while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
                return true;
            },
        }
    }

    ~init() { _.atoms.~init(); }
}

pub struct Define {
    path: DefinePath = DefinePath{},
    value: DefineValue = DefineValue{},
    ~init() { _.path.~init(); _.value.~init(); }
}

pub struct DefineOfParser {
    path: DefinePath = DefinePath{},
    matches_every_form: bool = true,
    ~init() { _.path.~init(); }
}

pub struct FoldOptions {
    defines: OwnedList<Define> = OwnedList<Define>.init(),
    of_parser: OwnedList<DefineOfParser> = OwnedList<DefineOfParser>.init(),
    user_defined: OwnedList<DefinePath> = OwnedList<DefinePath>.init(),
    dropped_calls: OwnedList<DefinePath> = OwnedList<DefinePath>.init(),
    dropped_labels: OwnedList<Atom> = OwnedList<Atom>.init(),
    features: OwnedList<Atom> = OwnedList<Atom>.init(),
    preserves_unused_imports: bool = false,
    minifies_syntax: bool = false,

    static fn init(): FoldOptions { return FoldOptions{}; }

    ~init() {
        for (*d of _.defines.sliceMut()) { d.~init(); }
        _.defines.~init();
        for (*p of _.of_parser.sliceMut()) { p.~init(); }
        _.of_parser.~init();
        for (*u of _.user_defined.sliceMut()) { u.~init(); }
        _.user_defined.~init();
        for (*c of _.dropped_calls.sliceMut()) { c.~init(); }
        _.dropped_calls.~init();
        _.dropped_labels.~init();
        _.features.~init();
    }
}

pub struct BundleDefineOptions {
    drop: []const []const u8 = [],
    drop_labels: []const []const u8 = [],
    feature_flags: []const []const u8 = [],
    trim_unused_imports: bool? = null,
    minify_syntax: bool = false,
    is_library: bool = false,
}

fn joinPartsWithDot(parts: []const OwnedBytes): OwnedBytes {
    let out = OwnedBytes.init();
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (i > 0) out.push('.');
        out.appendSlice(parts[i].slice());
    }
    return move out;
}

fn compareBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn comparePartLists(a: []const OwnedBytes, b: []const OwnedBytes): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const cmp = compareBytes(a[i].slice(), b[i].slice());
        if (cmp != 0) return cmp;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

pub fn isWholePath(path: DefinePath, atoms: Interner): bool {
    if (path.root.kind != .Global) return false;
    return std.mem.indexOfScalar(u8, atoms.bytes(path.root.atom), '.') != null;
}

pub fn parseGlobalName(raw: []const u8): OwnedList<OwnedBytes>? {
    if (raw.len == 0) return null;
    let parts = OwnedList<OwnedBytes>.init();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= raw.len) : (i += 1) {
        if (i == raw.len || raw[i] == '.') {
            if (i == start) return null;
            parts.append(OwnedBytes.fromSlice(raw[start..i]));
            start = i + 1;
        }
    }
    return move parts;
}

pub fn definePath(parts: []const OwnedBytes, atoms: *Interner): DefinePath {
    if (parts.len == 0) @panic("a define path has at least one part");
    let root = DefineRoot.makeGlobal(0);
    let member_start: usize = 1;
    if (parts.len >= 2 && std.mem.eql(u8, parts[0].slice(), "import") && std.mem.eql(u8, parts[1].slice(), "meta")) {
        root = DefineRoot.makeImportMeta();
        member_start = 2;
    } else {
        root = DefineRoot.makeGlobal(atoms.intern(parts[0].slice()));
    }
    let members = OwnedList<Atom>.init();
    let i = member_start;
    while (i < parts.len) : (i += 1) {
        members.append(atoms.intern(parts[i].slice()));
    }
    return DefinePath{ root: root, members: move members };
}

pub fn defineValueFromData(val: DataValue): DefineValue {
    switch (val.kind) {
        .Undefined => return DefineValue.makeConstant(ConstantValue{ kind: .Undefined }),
        .Null => return DefineValue.makeConstant(ConstantValue{ kind: .Null }),
        .Boolean => return DefineValue.makeConstant(ConstantValue{ kind: .Boolean, bool_val: val.bool_val }),
        .Number => return DefineValue.makeConstant(ConstantValue{ kind: .Number, num_val: val.num_val }),
        .String => return DefineValue.makeConstant(ConstantValue{ kind: .String, atom_val: val.atom_a }),
        .BigInt => return DefineValue.makeConstant(ConstantValue{ kind: .BigInt, atom_val: val.atom_a }),
        .Array, .Object => return DefineValue.makeData(val),
        .Temporal => @panic("only the parser of TOML makes one"),
    }
}

pub fn defineValue(
    expr: DefineExpr, store: ExprStore, arena: *DataArena, atoms: *Interner,
): DefineValue!dv.NotDataError {
    if (expr.kind == .Constant || expr.kind == .Injected) {
        const val = dv.dataValueFromExpr(store, expr.expr_idx, arena, atoms)?;
        return defineValueFromData(val);
    }
    let parts = OwnedList<OwnedBytes>.init();
    const raw = expr.parts.slice();
    if (raw.len >= 2 && std.mem.eql(u8, raw[0].slice(), "import") && std.mem.eql(u8, raw[1].slice(), "meta")) {
        parts.append(OwnedBytes.fromSlice(NAME_OF_IMPORT_META));
        let i: usize = 2;
        while (i < raw.len) : (i += 1) { parts.append(OwnedBytes.fromSlice(raw[i].slice())); }
    } else {
        for (p of raw) { parts.append(OwnedBytes.fromSlice(p.slice())); }
    }

    const ps = parts.slice();
    let result = DefineValue{};
    if (ps.len == 1) {
        const single = ps[0].slice();
        if (std.mem.eql(u8, single, "NaN")) {
            result = DefineValue.makeConstant(ConstantValue{ kind: .Number, num_val: std.math.nan(f64) });
        } else if (std.mem.eql(u8, single, "Infinity")) {
            result = DefineValue.makeConstant(ConstantValue{ kind: .Number, num_val: std.math.inf(f64) });
        } else if (std.mem.eql(u8, single, "null")) {
            result = DefineValue.makeConstant(ConstantValue{ kind: .Null });
        } else if (std.mem.eql(u8, single, "undefined")) {
            result = DefineValue.makeConstant(ConstantValue{ kind: .Undefined });
        } else if (std.mem.eql(u8, single, "this") || std.mem.eql(u8, single, NAME_OF_IMPORT_META)) {
            let list = OwnedList<Atom>.init();
            list.append(atoms.intern(single));
            result = DefineValue.makeSyntax(move list);
        } else {
            let list = OwnedList<Atom>.init();
            list.append(atoms.intern(single));
            result = DefineValue.makeGlobalPath(move list);
        }
    } else {
        let list = OwnedList<Atom>.init();
        for (p of ps) { list.append(atoms.intern(p.slice())); }
        result = DefineValue.makeGlobalPath(move list);
    }
    for (*p of parts.sliceMut()) { p.~init(); }
    parts.~init();
    return move result;
}

struct SortableEntry {
    key_parts: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    expr: DefineExpr = DefineExpr{},
    flags: u8 = 0,
    ~init() {
        for (*k of _.key_parts.sliceMut()) { k.~init(); }
        _.key_parts.~init();
        _.expr.~init();
    }
}

fn cloneParts(src: []const OwnedBytes): OwnedList<OwnedBytes> {
    let out = OwnedList<OwnedBytes>.init();
    for (p of src) { out.append(OwnedBytes.fromSlice(p.slice())); }
    return move out;
}

fn sortEntries(items: []SortableEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && comparePartLists(items[j - 1].key_parts.slice(), items[j].key_parts.slice()) > 0) : (j -= 1) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
        }
    }
}

fn convertDefines(
    table: DefineTable, store: ExprStore, arena: *DataArena, atoms: *Interner,
    log: *DataLog, out_defines: *OwnedList<Define>, out_parser: *OwnedList<DefineOfParser>,
) {
    let entries = OwnedList<SortableEntry>.init();
    for (e of table.entries.slice()) {
        if (e.expr.kind == .None) continue;
        entries.append(SortableEntry{
            key_parts: cloneParts(e.key_parts.slice()),
            expr: e.expr.clone(),
            flags: e.flags,
        });
        if (e.expr.kind == .Parts && e.expr.parts.len() > 1) {
            let single = OwnedList<OwnedBytes>.init();
            single.append(joinPartsWithDot(e.expr.parts.slice()));
            entries.append(SortableEntry{
                key_parts: move single,
                expr: e.expr.clone(),
                flags: e.flags,
            });
        }
    }
    sortEntries(entries.sliceMut());

    const es = entries.slice();
    let i: usize = 0;
    while (i < es.len) : (i += 1) {
        if (i > 0 && comparePartLists(es[i - 1].key_parts.slice(), es[i].key_parts.slice()) == 0) continue;
        const val = defineValue(es[i].expr, store, arena, atoms) catch |e| {
            const joined = joinPartsWithDot(es[i].key_parts.slice());
            dv.reportNotData(log, joined.slice(), "the --define value", dv.notDataFromError(e));
            continue;
        };
        const path = definePath(es[i].key_parts.slice(), atoms);
        const whole = isWholePath(path, atoms.*);
        if (!whole) {
            out_parser.append(DefineOfParser{
                path: path.clone(),
                matches_every_form: (es[i].flags & FLAG_ONLY_MATCHES_PLAIN_DOT) == 0,
            });
        }
        out_defines.append(Define{ path: move path, value: move val });
    }
    for (*en of entries.sliceMut()) { en.~init(); }
    entries.~init();
}

pub fn pathsOfNames(names: []const []const u8, atoms: *Interner): OwnedList<DefinePath> {
    let parsed = OwnedList<OwnedList<OwnedBytes>>.init();
    for (name of names) {
        if (parts := parseGlobalName(name)) {
            parsed.append(move parts);
        }
    }
    let ps = parsed.sliceMut();
    let i: usize = 1;
    while (i < ps.len) : (i += 1) {
        let j = i;
        while (j > 0 && comparePartLists(ps[j - 1].slice(), ps[j].slice()) > 0) : (j -= 1) {
            const tmp = ps[j - 1];
            ps[j - 1] = ps[j];
            ps[j] = tmp;
        }
    }
    let out = OwnedList<DefinePath>.init();
    let k: usize = 0;
    while (k < ps.len) : (k += 1) {
        if (k > 0 && comparePartLists(ps[k - 1].slice(), ps[k].slice()) == 0) continue;
        out.append(definePath(ps[k].slice(), atoms));
    }
    for (*list of parsed.sliceMut()) {
        for (*b of list.sliceMut()) { b.~init(); }
        list.~init();
    }
    parsed.~init();
    return move out;
}

pub fn featureAtoms(flags: []const []const u8, atoms: *Interner): OwnedList<Atom> {
    let sorted = OwnedList<[]const u8>.init();
    for (f of flags) { sorted.append(f); }
    let s = sorted.sliceMut();
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        let j = i;
        while (j > 0 && compareBytes(s[j - 1], s[j]) > 0) : (j -= 1) {
            const tmp = s[j - 1];
            s[j - 1] = s[j];
            s[j] = tmp;
        }
    }
    let out = OwnedList<Atom>.init();
    for (name of s) { out.append(atoms.intern(name)); }
    return move out;
}

pub fn foldOptions(
    table: DefineTable, opts: BundleDefineOptions, user_defined_names: []const []const u8,
    store: ExprStore, arena: *DataArena, atoms: *Interner, log: *DataLog,
): FoldOptions {
    let out = FoldOptions.init();
    convertDefines(table, store, arena, atoms, log, *out.defines, *out.of_parser);
    out.user_defined = pathsOfNames(user_defined_names, atoms);
    for (d of out.defines.slice()) {
        if (isWholePath(d.path, atoms.*)) {
            out.user_defined.append(d.path.clone());
        }
    }
    out.dropped_calls = pathsOfNames(opts.drop, atoms);
    for (lbl of opts.drop_labels) { out.dropped_labels.append(atoms.intern(lbl)); }
    out.features = featureAtoms(opts.feature_flags, atoms);
    out.preserves_unused_imports = if (t := opts.trim_unused_imports) !t else false;
    out.minifies_syntax = opts.minify_syntax && !opts.is_library;
    return move out;
}

pub fn verifyDefines(): bool {
    let store = ExprStore.init();
    let arena = DataArena.init();
    let atoms = Interner.init();
    let log = DataLog{};
    let table = DefineTable.init();

    const k_level = ["LEVEL"];
    table.insert(k_level[0..], DefineExpr.makeConstant(store.addNumber(41.0)), 0);
    const k_a = ["a"];
    const p_bc = ["b", "c"];
    table.insert(k_a[0..], DefineExpr.makeParts(p_bc[0..]), 0);
    const k_bad = ["config", "BAD"];
    table.insert(k_bad[0..], DefineExpr.makeConstant(store.addOther()), 0);
    const k_meta = ["import", "meta", "env", "X"];
    table.insert(k_meta[0..], DefineExpr.makeConstant(store.addNumber(1.0)), 0);

    const drop_list = ["tools.trace", "console", "debugger"];
    const feat_list = ["SECOND", "FIRST"];
    const opts = BundleDefineOptions{
        drop: drop_list[0..], feature_flags: feat_list[0..], trim_unused_imports: false, minify_syntax: true,
    };
    const empty_names: [0][]const u8 = undefined;
    const folded = foldOptions(table, opts, empty_names[0..0], store, *arena, *atoms, *log);
    if (log.errors != 1) return false;
    if (!std.mem.eql(u8, log.lastMessage(), "the --define value of \"config.BAD\" is not a plain value")) return false;
    if (!folded.preserves_unused_imports || !folded.minifies_syntax) return false;
    if (folded.features.len() != 2) return false;
    if (!std.mem.eql(u8, atoms.bytes(folded.features.slice()[0]), "FIRST")) return false;
    if (folded.dropped_calls.len() != 3) return false;
    if (!std.mem.eql(u8, atoms.bytes(folded.dropped_calls.slice()[0].root.atom), "console")) return false;
    if (folded.defines.len() != 4) return false;
    return true;
}
