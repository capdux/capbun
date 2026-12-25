// Source: bun-v1.5.0 src/aot/known_helpers/table.rs | Eco: decouple

import canonical from "./canonical.cp";
import quiet from "./quiet.cp";

pub const Atom = quiet.Atom;
pub const Interner = quiet.Interner;
pub const ExprId = quiet.ExprId;
pub const StmtId = quiet.StmtId;
pub const FnId = quiet.FnId;
pub const Flags = quiet.Flags;
pub const FnKind = quiet.FnKind;
pub const HirFile = quiet.HirFile;
pub const Bound = quiet.Bound;
pub const Decisions = quiet.Decisions;
pub const ResolvedBuiltins = quiet.ResolvedBuiltins;
pub const CanonicalBody = canonical.CanonicalBody;
pub const CanonicalInput = canonical.CanonicalInput;
pub const FindInput = canonical.FindInput;
pub const OuterName = canonical.OuterName;
pub const canonical_body = canonical.canonical_body;
pub const canonical_function = canonical.canonical_function;
pub const canonical_statement = canonical.canonical_statement;

pub const MAX_PUBLISHED_BYTES: usize = 1 << 16;

/// The number of parameters, the number of statements, the kind, and what it begins with.
pub type Signature = [4]u8;

pub enum WrapperKind: u8 { CommonJs, Esm }
pub enum AfterThrow: u8 { ReturnsPartialExports, RunsBodyAgain, ThrowsAgain }
pub enum WrapperArgument: u8 { Undefined, Exports, Module }

pub struct Wrapper {
    kind: WrapperKind,
    takes_literal: bool,
    after_throw: AfterThrow,
    exports: Atom?,
    arguments: [3]WrapperArgument,

    fn eql(other: Wrapper): bool {
        if (_.kind != other.kind || _.takes_literal != other.takes_literal || _.after_throw != other.after_throw) return false;
        if (a := _.exports) { if (b := other.exports) { if (!a.eql(b)) return false; } else return false; }
        else if (other.exports != null) return false;
        return _.arguments[0] == other.arguments[0] && _.arguments[1] == other.arguments[1] && _.arguments[2] == other.arguments[2];
    }
}

pub union(enum) Reference {
    Global: []const ([]const u8),
    Helper: u32,
    fn eql(other: Reference): bool {
        return switch (_) {
            .Global a => switch (other) {
                .Global b => {
                    if (a.len != b.len) return false;
                    let i: usize = 0;
                    while (i < a.len) : (i += 1) { if (!std.mem.eql(u8, a[i], b[i])) return false; }
                    return true;
                },
                .Helper => false,
            },
            .Helper a => switch (other) { .Helper b => a == b, .Global => false },
        };
    }
}

pub union(enum) Shape {
    Wrapper: Wrapper,
    Helper: u32,
    fn eql(other: Shape): bool {
        return switch (_) {
            .Wrapper a => switch (other) { .Wrapper b => a.eql(b), .Helper => false },
            .Helper a => switch (other) { .Helper b => a == b, .Wrapper => false },
        };
    }
}

pub struct PublishedReference { name: []const u8, ref: Reference }
pub struct PublishedFunction { signature: Signature, text: []const u8, shape: Shape, references: []const PublishedReference }
pub const PUBLISHED_FUNCTIONS: [0]PublishedFunction = undefined;

pub struct TableEntry {
    shape: Shape,
    references: std.array_list.Managed(Reference),

    static fn initDefault(allocator: std.mem.Allocator, shape: Shape): TableEntry {
        return TableEntry{ shape: shape, references: std.array_list.Managed(Reference).init(allocator) };
    }

    ~init() { _.references.deinit(); }

    fn clone(allocator: std.mem.Allocator): TableEntry! {
        let out = TableEntry.initDefault(allocator, _.shape);
        errdefer out.~init();
        out.references.appendSlice(_.references.items)?;
        return out;
    }

    fn eql(other: *const TableEntry): bool {
        if (!_.shape.eql(other.shape) || _.references.items.len != other.references.items.len) return false;
        let i: usize = 0;
        while (i < _.references.items.len) : (i += 1) { if (!_.references.items[i].eql(other.references.items[i])) return false; }
        return true;
    }
}

pub struct TableRow {
    key: std.array_list.Managed(u8),
    entry: TableEntry,
    ~init() { _.key.deinit(); _.entry.~init(); }
}

pub struct Table {
    entries: std.array_list.Managed(TableRow),
    signatures: std.array_list.Managed(Signature),
    max_bytes: usize,
    /// The keys of `entries`, in ascending order.
    functions: std.array_list.Managed([]const u8),

    static fn initDefault(allocator: std.mem.Allocator): Table {
        return Table{
            entries: std.array_list.Managed(TableRow).init(allocator),
            signatures: std.array_list.Managed(Signature).init(allocator),
            max_bytes: 0,
            functions: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        for (*row of _.entries.items) row.~init();
        _.entries.deinit();
        _.signatures.deinit();
        _.functions.deinit();
    }

    fn contains_signature(sig: Signature): bool {
        for (s of _.signatures.items) { if (std.mem.eql(u8, &s, &sig)) return true; }
        return false;
    }

    fn find_entry_index(bytes: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { if (std.mem.eql(u8, _.entries.items[i].key.items, bytes)) return i; }
        return null;
    }

    fn rebuild_sorted_functions(*_)! {
        _.functions.clearRetainingCapacity();
        for (row of _.entries.items) _.functions.append(row.key.items)?;
        let i: usize = 1;
        while (i < _.functions.items.len) : (i += 1) {
            const cur = _.functions.items[i];
            let j = i;
            while (j > 0 && std.mem.order(u8, cur, _.functions.items[j - 1]) == .lt) : (j -= 1) {
                _.functions.items[j] = _.functions.items[j - 1];
            }
            _.functions.items[j] = cur;
        }
    }

    fn add(*_, allocator: std.mem.Allocator, other: *const Table)! {
        for (sig of other.signatures.items) { if (!_.contains_signature(sig)) _.signatures.append(sig)?; }
        if (other.max_bytes > _.max_bytes) _.max_bytes = other.max_bytes;
        for (row of other.entries.items) {
            if (_.find_entry_index(row.key.items) == null) {
                let k = std.array_list.Managed(u8).init(allocator);
                errdefer k.deinit();
                k.appendSlice(row.key.items)?;
                let cloned = row.entry.clone(allocator)?;
                errdefer cloned.~init();
                _.entries.append(TableRow{ key: move k, entry: move cloned })?;
            }
        }
        _.rebuild_sorted_functions()?;
    }

    static fn read(allocator: std.mem.Allocator, published_list: []const PublishedFunction, is_wanted: *const fn (Signature) bool, parsed_file: *const FindInput): ReadResult! {
        let table = Table.initDefault(allocator);
        errdefer table.~init();
        let rejected = std.array_list.Managed(usize).init(allocator);
        errdefer rejected.deinit();
        let selected = std.array_list.Managed(usize).init(allocator);
        defer selected.deinit();
        let idx: usize = 0;
        while (idx < published_list.len) : (idx += 1) {
            if (is_wanted(published_list[idx].signature)) selected.append(idx)?;
        }
        const hir = parsed_file.hir;
        const body_stmts = hir.stmt_slice(hir.body);
        if (hir.has_errors || hir.has_parse_diagnostics || body_stmts.len != selected.items.len) {
            rejected.appendSlice(selected.items)?;
        } else {
            let si: usize = 0;
            while (si < selected.items.len) : (si += 1) {
                const index = selected.items[si];
                const func_def = published_list[index];
                const statement = body_stmts[si];
                if (!table.contains_signature(func_def.signature)) table.signatures.append(func_def.signature)?;
                const root_opt = find_published_function(hir, statement);
                if (root_opt == null || !std.mem.eql(u8, &signature_of(hir, root_opt.?), &func_def.signature)) {
                    rejected.append(index)?;
                    continue;
                }
                const input = CanonicalInput{ file: parsed_file, max_bytes: MAX_PUBLISHED_BYTES, is_outer_name: always_false_outer, known: null };
                const canon_opt = canonical_function(allocator, &input, root_opt.?);
                if (canon_opt == null) { rejected.append(index)?; continue; }
                const canon = canon_opt.?;
                let refs = std.array_list.Managed(Reference).init(allocator);
                errdefer refs.deinit();
                let refs_ok = true;
                for (outer of canon.outer_names.items) {
                    switch (outer) {
                        .Free name => {
                            const name_bytes = parsed_file.atoms.bytes(name);
                            let matched: Reference? = null;
                            for (pr of func_def.references) { if (std.mem.eql(u8, pr.name, name_bytes)) { matched = pr.ref; break; } }
                            if (m := matched) { refs.append(m)?; } else { refs_ok = false; break; }
                        },
                        .Symbol => { refs_ok = false; break; },
                    }
                }
                if (!refs_ok || refs.items.len != func_def.references.len) {
                    refs.deinit();
                    rejected.append(index)?;
                    continue;
                }
                if (canon.bytes.items.len > table.max_bytes) table.max_bytes = canon.bytes.items.len;
                const entry = TableEntry{ shape: func_def.shape, references: move refs };
                if (prev_idx := table.find_entry_index(canon.bytes.items)) {
                    if (!table.entries.items[prev_idx].entry.eql(&entry)) { rejected.append(index)?; continue; }
                } else {
                    let key_copy = std.array_list.Managed(u8).init(allocator);
                    errdefer key_copy.deinit();
                    key_copy.appendSlice(canon.bytes.items)?;
                    table.entries.append(TableRow{ key: move key_copy, entry: move entry })?;
                }
            }
            table.rebuild_sorted_functions()?;
        }
        return ReadResult{ table: move table, rejected: move rejected };
    }
}

pub struct ReadResult {
    table: Table,
    rejected: std.array_list.Managed(usize),
    ~init() { _.table.~init(); _.rejected.deinit(); }
}

fn always_false_outer(name: Atom): bool { * = name; return false; }

pub struct SignatureEntry { signature: Signature, noted: std.atomic.Value(bool) }

/// The signatures of the published functions, each with whether a function of the program has it too.
pub struct Signatures {
    entries: std.array_list.Managed(SignatureEntry),

    static fn of_published_functions(allocator: std.mem.Allocator, published_list: []const PublishedFunction): Signatures! {
        let entries = std.array_list.Managed(SignatureEntry).init(allocator);
        errdefer entries.deinit();
        for (func of published_list) {
            entries.append(SignatureEntry{ signature: func.signature, noted: std.atomic.Value(bool).init(false) })?;
        }
        return Signatures{ entries: move entries };
    }

    ~init() { _.entries.deinit(); }

    /// Says that a function of the program has `signature`. True if a published function has it.
    fn note(*_, signature: Signature): bool {
        for (*ent of _.entries.items) {
            if (std.mem.eql(u8, &ent.signature, &signature)) { ent.noted.store(true, .monotonic); return true; }
        }
        return false;
    }

    fn is_noted(signature: Signature): bool {
        for (ent of _.entries.items) {
            if (std.mem.eql(u8, &ent.signature, &signature)) return ent.noted.load(.monotonic);
        }
        return false;
    }
}

pub fn find_published_function(hir: *const HirFile, statement: StmtId): FnId? {
    if (statement.is_none() || statement.idx() >= hir.stmts.len) return null;
    switch (hir.stmts[statement.idx()].kind) {
        .Var decls => {
            if (decls.len == 0) return null;
            const decl = hir.var_decls[usize(decls.start)];
            if (decl.init.is_none() || decl.init.idx() >= hir.exprs.len) return null;
            return switch (hir.exprs[decl.init.idx()].kind) { .Fn function => function, else => null };
        },
        else => return null,
    }
}

fn start_of_expression(hir: *const HirFile, expression: ExprId): u8 {
    const expr = hir.skip_type_assertions(expression);
    if (expr.is_none() || expr.idx() >= hir.exprs.len) return 0;
    return switch (hir.exprs[expr.idx()].kind) {
        .Call => 1, .New => 2, .Cond => 3, .Binary => 4, .Assign => 5,
        .Object => 6, .Array => 7, .Fn => 8, .Dot, .Index => 9, else => 0,
    };
}

fn start_of_statement(hir: *const HirFile, statement: StmtId): u8 {
    const stmt = canonical_statement(hir, statement);
    if (stmt.is_none() || stmt.idx() >= hir.stmts.len) return 0;
    return switch (hir.stmts[stmt.idx()].kind) {
        .Expr => 1, .Var => 2, .Return => 3, .If => 4, .For => 5, .ForIn => 6, .ForOf => 7,
        .While => 8, .DoWhile => 9, .Switch => 10, .Try => 11, .Throw => 12, .Fn => 13,
        .Block stmts => if (!stmts.is_empty()) 14 else 0,
        else => 0,
    };
}

pub fn signature_of(hir: *const HirFile, function: FnId): Signature {
    const record = hir.fns[function.idx()];
    let statement_count: u8 = 0;
    let start: u8 = 0;
    switch (canonical_body(hir, function)) {
        .Missing => {},
        .Expression body => { statement_count = 255; start = start_of_expression(hir, body); },
        .Statements stmts => {
            const slice = hir.stmt_slice(stmts);
            start = if (slice.len > 0) start_of_statement(hir, slice[0]) else 0;
            statement_count = u8(@min(slice.len, 254));
        },
    }
    const is_arrow: u8 = if (record.kind == .Arrow) 1 else 0;
    const is_async: u8 = if (record.flags.contains(Flags.ASYNC)) 1 else 0;
    const is_generator: u8 = if (record.flags.contains(Flags.GENERATOR)) 1 else 0;
    const parameter_count = u8(@min(usize(record.params.len), 255));
    const kind: u8 = is_arrow | (is_async << 1) | (is_generator << 2);
    return [parameter_count, statement_count, kind, start];
}
