// Source: bun-v1.5.0 src/aot/test_runs/texts.rs | Eco: decouple

import builtins_table from "../builtins/table.cp";
import changed_on_disk from "../test_run_loads/changed_on_disk.cp";

pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type SymbolId = u32;
pub type VarDeclId = u32;
pub type BuiltinId = builtins_table.BuiltinId;

pub const NODE_NONE: u32 = 0xFFFF_FFFF;
pub const MAX_FOLDED_STRING_BYTES: usize = 256;
pub const PATH_OF_TEXT: []const u8 = "/text.ts";
pub const IMPORT_OF_NAMES_OF_TEST_RUNNER: []const u8 = "import { jest, spyOn, vi } from \"bun:test\";\n";
pub const MODULE_THAT_NOBODY_KNOWS: []const u8 = "?";
pub const VALUE_THAT_NOBODY_KNOWS: []const u8 = "valueThatNobodyKnows";

const WAYS_TO_TEST_RUNNER: [8][]const u8 = [
    "spyOn", "mock", "jest", "vi", "vitest", "bun:test", "Bun", "globalThis",
];

pub enum LeftOpenByText: u8 {
    Nothing = 0,
    SpiesUnderAnyName = 1,
    MocksOfAnyModule = 2,
}

pub fn maxLeftOpen(a: LeftOpenByText, b: LeftOpenByText): LeftOpenByText {
    return if (@intFromEnum(a) >= @intFromEnum(b)) a else b;
}

pub struct AtomPair {
    first: Atom,
    second: Atom,
}

pub struct BuiltinAtomPair {
    holder: BuiltinId,
    name: Atom,
}

pub struct FoundInTexts {
    names_spied: std.array_list.Managed(Atom),
    modules_replaced: std.array_list.Managed(Atom),
    exports_spied: std.array_list.Managed(AtomPair),
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    names_added: std.array_list.Managed(BuiltinAtomPair),
    left_open: LeftOpenByText = .Nothing,

    static fn init(allocator: std.mem.Allocator): FoundInTexts {
        return FoundInTexts{
            names_spied: std.array_list.Managed(Atom).init(allocator),
            modules_replaced: std.array_list.Managed(Atom).init(allocator),
            exports_spied: std.array_list.Managed(AtomPair).init(allocator),
            replaced_members: std.array_list.Managed(BuiltinId).init(allocator),
            opened_holders: std.array_list.Managed(BuiltinId).init(allocator),
            names_added: std.array_list.Managed(BuiltinAtomPair).init(allocator),
        };
    }

    ~init() {
        _.names_spied.deinit();
        _.modules_replaced.deinit();
        _.exports_spied.deinit();
        _.replaced_members.deinit();
        _.opened_holders.deinit();
        _.names_added.deinit();
    }
}

pub struct FoundInTextsPair {
    written: FoundInTexts,
    handed_on: FoundInTexts,

    static fn init(allocator: std.mem.Allocator): FoundInTextsPair {
        return FoundInTextsPair{
            written: FoundInTexts.init(allocator),
            handed_on: FoundInTexts.init(allocator),
        };
    }

    ~init() {
        _.written.~init();
        _.handed_on.~init();
    }
}

pub fn withoutExtension(path: []const u8): []const u8 {
    const extensions: [8][]const u8 = [ ".ts", ".tsx", ".js", ".jsx", ".mts", ".mjs", ".cts", ".cjs" ];
    const has_dot3 = path.len >= 3 && path[path.len - 3] == '.';
    const has_dot4 = path.len >= 4 && path[path.len - 4] == '.';
    if (!has_dot3 && !has_dot4) return path;
    for (end of extensions) {
        if (std.mem.endsWith(u8, path, end)) return path[0 .. path.len - end.len];
    }
    return path;
}

fn endsInPath(path: []const u8, tail: []const u8): bool {
    if (!std.mem.endsWith(u8, path, tail)) return false;
    const folder = path[0 .. path.len - tail.len];
    return folder.len == 0 || std.mem.endsWith(u8, folder, "/");
}

pub fn endsWithModuleInText(path: []const u8, written: []const u8): bool {
    let tail = written;
    while (true) {
        if (std.mem.startsWith(u8, tail, "../")) {
            tail = tail[3..];
        } else if (std.mem.startsWith(u8, tail, "./")) {
            tail = tail[2..];
        } else if (std.mem.startsWith(u8, tail, "/")) {
            tail = tail[1..];
        } else {
            break;
        }
    }
    tail = withoutExtension(tail);
    if (tail.len == 0) return false;
    const clean_path = withoutExtension(path);
    if (endsInPath(clean_path, tail)) return true;
    if (std.mem.endsWith(u8, clean_path, "/index")) {
        return endsInPath(clean_path[0 .. clean_path.len - 6], tail);
    }
    return false;
}

fn trimAsciiEnd(slice: []const u8): []const u8 {
    let end = slice.len;
    while (end > 0) {
        const b = slice[end - 1];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c) {
            end -= 1;
        } else {
            break;
        }
    }
    return slice[0..end];
}

fn trimEndOfCode(code: []const u8): []const u8 {
    let cur = trimAsciiEnd(code);
    while (std.mem.endsWith(u8, cur, "*/")) {
        const inner = cur[0 .. cur.len - 2];
        if (start := std.mem.lastIndexOf(u8, inner, "/*")) {
            cur = trimAsciiEnd(inner[0..start]);
        } else {
            break;
        }
    }
    return cur;
}

fn namesModule(before: []const u8): bool {
    const trimmed = trimEndOfCode(before);
    return std.mem.endsWith(u8, trimmed, "from") ||
        std.mem.endsWith(u8, trimmed, "import(") ||
        std.mem.endsWith(u8, trimmed, "require(");
}

enum PlaceInCodeKind: u8 {
    Code = 0,
    String = 1,
    LineComment = 2,
    BlockComment = 3,
}

struct PlaceInCode {
    kind: PlaceInCodeKind = .Code,
    open: usize = 0,

    fn pass(*_, text: []const u8, start_at: usize) {
        let at = start_at;
        while (at < text.len) : (at += 1) {
            const b = text[at];
            switch (_.kind) {
                .LineComment => { if (b == '\n') _.kind = .Code; },
                .BlockComment => {
                    if (std.mem.startsWith(u8, text[at..], "*/")) {
                        _.kind = .Code;
                        at += 1;
                    }
                },
                .String => {
                    if (b == '\\') {
                        at += 1;
                    } else if (b == text[_.open] || b == '\n') {
                        _.kind = .Code;
                    }
                },
                .Code => {
                    if (b == '"' || b == '\'' || b == '`') {
                        _.kind = .String;
                        _.open = at;
                    } else if (std.mem.startsWith(u8, text[at..], "//")) {
                        _.kind = .LineComment;
                        at += 1;
                    } else if (std.mem.startsWith(u8, text[at..], "/*")) {
                        _.kind = .BlockComment;
                        at += 1;
                    }
                },
            }
        }
    }
}

struct EndOfStringPos {
    parts_passed: usize,
    end: usize,
}

fn findEndOfString(parts: []const []const u8, quote_ch: u8): EndOfStringPos? {
    let idx: usize = 0;
    for (part of parts) {
        let at: usize = 0;
        while (at < part.len) : (at += 1) {
            const b = part[at];
            if (b == '\\') {
                at += 1;
            } else if (b == '\n') {
                return null;
            } else if (b == quote_ch) {
                return EndOfStringPos{ parts_passed: idx, end: at };
            }
        }
        idx += 1;
    }
    return null;
}

enum StringsWithHoles: u8 {
    AreUnknown = 0,
    HoldFiller = 1,
}

fn appendUnknownModule(buf: *std.array_list.Managed(u8))! {
    buf.append('"')?;
    buf.appendSlice(MODULE_THAT_NOBODY_KNOWS)?;
    buf.append('"')?;
}

fn joinTexts(
    allocator: std.mem.Allocator,
    texts: []const []const u8,
    filler: []const u8,
    strings_with_holes: StringsWithHoles,
): std.array_list.Managed(u8)! {
    let text = std.array_list.Managed(u8).init(allocator);
    let place = PlaceInCode{};
    let string_without_end: usize? = null;
    let index: usize = 0;
    let start: usize = 0;
    while (index < texts.len) {
        const part = texts[index][start..];
        const passed = text.items.len;
        text.appendSlice(part)?;
        index += 1;
        start = 0;
        if (index == texts.len) break;
        if (strings_with_holes == .AreUnknown) {
            place.pass(text.items, passed);
            if (place.kind == .String) {
                const is_same = string_without_end != null && string_without_end.? == place.open;
                if (!is_same) {
                    if (pos := findEndOfString(texts[index..], text.items[place.open])) {
                        text.items.len = place.open;
                        place.kind = .Code;
                        if (namesModule(text.items) || std.mem.endsWith(u8, trimEndOfCode(text.items), "import")) {
                            appendUnknownModule(*text)?;
                        } else {
                            text.appendSlice(VALUE_THAT_NOBODY_KNOWS)?;
                        }
                        index += pos.parts_passed;
                        start = pos.end + 1;
                        continue;
                    }
                    string_without_end = place.open;
                }
            }
        }
        if (namesModule(part)) appendUnknownModule(*text)? else text.appendSlice(filler)?;
    }
    return move text;
}

struct MarksOfCode {
    has_member: bool,
    has_action: bool,
}

fn findMarksOfCode(texts: []const []const u8): MarksOfCode {
    let has_member = false;
    let has_action = false;
    for (t of texts) {
        if (!has_member) {
            if (std.mem.indexOfScalar(u8, t, '.') != null ||
                std.mem.indexOfScalar(u8, t, '[') != null ||
                std.mem.indexOf(u8, t, "bun:test") != null) has_member = true;
        }
        if (!has_action) {
            if (std.mem.indexOfScalar(u8, t, '=') != null ||
                std.mem.indexOfScalar(u8, t, '(') != null ||
                std.mem.indexOf(u8, t, "delete ") != null) has_action = true;
        }
    }
    return MarksOfCode{ has_member: has_member, has_action: has_action };
}

fn mayHoldCodeTogether(texts: []const []const u8): bool {
    const m = findMarksOfCode(texts);
    return m.has_member && m.has_action;
}

fn mayHoldCode(text: []const u8): bool {
    const single: [1][]const u8 = [ text ];
    return mayHoldCodeTogether(single[0..1]);
}

fn isPartOfName(b: u8): bool {
    return std.ascii.isAlphanumeric(b) || b == '_' || b == '$' || b >= 0x80;
}

fn spellsName(text: []const u8, name: []const u8): bool {
    let pos: usize = 0;
    while (pos <= text.len) {
        const found = std.mem.indexOf(u8, text[pos..], name) ?? return false;
        const start = pos + found;
        const end = start + name.len;
        const begins = start == 0 || !isPartOfName(text[start - 1]);
        const ends = end >= text.len || !isPartOfName(text[end]);
        if (begins && ends) return true;
        pos = start + 1;
    }
    return false;
}

fn mayReachTestRunner(texts: []const []const u8): bool {
    for (t of texts) {
        if (std.mem.indexOf(u8, t, "\\u") != null) return true;
        for (way of WAYS_TO_TEST_RUNNER) {
            if (spellsName(t, way)) return true;
        }
    }
    return false;
}

fn textNamesGlobal(text: []const u8): bool {
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len && !isPartOfName(text[i])) : (i += 1) {}
        const start = i;
        while (i < text.len && isPartOfName(text[i])) : (i += 1) {}
        if (i > start) {
            if (bn := builtins_table.find_name(text[start..i])) {
                if (builtins_table.global(bn) != null) return true;
            }
        }
    }
    return false;
}

fn textWritesBuiltins(text: []const u8): bool {
    if (std.mem.indexOfScalar(u8, text, '=') != null) return true;
    const marks: [3][]const u8 = [ "++", "--", "__define" ];
    for (mk of marks) { if (std.mem.indexOf(u8, text, mk) != null) return true; }
    const names: [3][]const u8 = [ "delete", "Object", "Reflect" ];
    for (nm of names) { if (spellsName(text, nm)) return true; }
    return false;
}

fn mayWriteOnBuiltins(texts: []const []const u8): bool {
    let any_global = false;
    let any_write = false;
    for (t of texts) {
        if (!any_global && textNamesGlobal(t)) any_global = true;
        if (!any_write && textWritesBuiltins(t)) any_write = true;
    }
    return any_global && any_write;
}

fn mayBeCodeThatCounts(texts: []const []const u8): bool {
    let holds = false;
    for (t of texts) { if (mayHoldCode(t)) { holds = true; break; } }
    if (!holds) return false;
    return mayReachTestRunner(texts) || mayWriteOnBuiltins(texts);
}

fn quoteBytes(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    let quoted = std.array_list.Managed(u8).init(allocator);
    quoted.append('"')?;
    for (b of text) {
        if (b == '"' || b == '\\') {
            quoted.append('\\')?;
            quoted.append(b)?;
        } else if (b == '\n') {
            quoted.appendSlice("\\n")?;
        } else if (b == '\r') {
            quoted.appendSlice("\\r")?;
        } else {
            quoted.append(b)?;
        }
    }
    quoted.append('"')?;
    return move quoted;
}

pub struct BytesPair {
    first: std.array_list.Managed(u8),
    second: std.array_list.Managed(u8),
    ~init() { _.first.deinit(); _.second.deinit(); }
}

pub struct BuiltinBytesPair {
    holder: BuiltinId,
    name: std.array_list.Managed(u8),
    ~init() { _.name.deinit(); }
}

fn cloneBytes(allocator: std.mem.Allocator, src: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(src)?;
    return move out;
}

pub struct FoundInCode {
    allocator: std.mem.Allocator,
    names_spied: std.array_list.Managed(std.array_list.Managed(u8)),
    modules_replaced: std.array_list.Managed(std.array_list.Managed(u8)),
    exports_spied: std.array_list.Managed(BytesPair),
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    names_added: std.array_list.Managed(BuiltinBytesPair),
    left_open: LeftOpenByText = .Nothing,

    static fn init(allocator: std.mem.Allocator): FoundInCode {
        return FoundInCode{
            allocator: allocator,
            names_spied: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            modules_replaced: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            exports_spied: std.array_list.Managed(BytesPair).init(allocator),
            replaced_members: std.array_list.Managed(BuiltinId).init(allocator),
            opened_holders: std.array_list.Managed(BuiltinId).init(allocator),
            names_added: std.array_list.Managed(BuiltinBytesPair).init(allocator),
        };
    }

    ~init() {
        for (*s of _.names_spied.items) s.deinit();
        _.names_spied.deinit();
        for (*s of _.modules_replaced.items) s.deinit();
        _.modules_replaced.deinit();
        for (*p of _.exports_spied.items) p.~init();
        _.exports_spied.deinit();
        _.replaced_members.deinit();
        _.opened_holders.deinit();
        for (*n of _.names_added.items) n.~init();
        _.names_added.deinit();
    }

    fn leavesNothingOpen(): bool {
        return _.left_open == .Nothing &&
            _.names_spied.items.len == 0 &&
            _.modules_replaced.items.len == 0 &&
            _.exports_spied.items.len == 0 &&
            _.replaced_members.items.len == 0 &&
            _.opened_holders.items.len == 0 &&
            _.names_added.items.len == 0;
    }

    fn appendFrom(*_, other: *FoundInCode)! {
        for (s of other.names_spied.items) _.names_spied.append(cloneBytes(_.allocator, s.items)?)?;
        for (s of other.modules_replaced.items) _.modules_replaced.append(cloneBytes(_.allocator, s.items)?)?;
        for (p of other.exports_spied.items) {
            _.exports_spied.append(BytesPair{
                first: cloneBytes(_.allocator, p.first.items)?,
                second: cloneBytes(_.allocator, p.second.items)?,
            })?;
        }
        _.replaced_members.appendSlice(other.replaced_members.items)?;
        _.opened_holders.appendSlice(other.opened_holders.items)?;
        for (n of other.names_added.items) {
            _.names_added.append(BuiltinBytesPair{
                holder: n.holder,
                name: cloneBytes(_.allocator, n.name.items)?,
            })?;
        }
        _.left_open = maxLeftOpen(_.left_open, other.left_open);
    }

    fn takeWhatCodeInTextDoes(*_, inner: *ReadAsCode)! {
        for (s of inner.names_spied.items) _.names_spied.append(cloneBytes(_.allocator, s.items)?)?;
        for (p of inner.exports_spied.items) {
            if (std.mem.eql(u8, p.first.items, MODULE_THAT_NOBODY_KNOWS)) {
                _.names_spied.append(cloneBytes(_.allocator, p.second.items)?)?;
            } else {
                _.exports_spied.append(BytesPair{
                    first: cloneBytes(_.allocator, p.first.items)?,
                    second: cloneBytes(_.allocator, p.second.items)?,
                })?;
            }
        }
        _.replaced_members.appendSlice(inner.replaced_members.items)?;
        _.opened_holders.appendSlice(inner.opened_holders.items)?;
        for (n of inner.names_added.items) {
            _.names_added.append(BuiltinBytesPair{ holder: n.holder, name: cloneBytes(_.allocator, n.name.items)? })?;
        }
        const by_itself: LeftOpenByText = if (inner.mocks_any_module) .MocksOfAnyModule
            else if (inner.spies_under_any_name) .SpiesUnderAnyName
            else .Nothing;
        _.left_open = maxLeftOpen(_.left_open, by_itself);
        for (m of inner.modules.items) {
            if (std.mem.eql(u8, m.items, MODULE_THAT_NOBODY_KNOWS)) {
                _.left_open = .MocksOfAnyModule;
            } else {
                _.modules_replaced.append(cloneBytes(_.allocator, m.items)?)?;
            }
        }
        _.appendFrom(*inner.in_texts)?;
    }
}

pub struct ReadAsCode {
    has_syntax_error: bool = false,
    names_spied: std.array_list.Managed(std.array_list.Managed(u8)),
    modules: std.array_list.Managed(std.array_list.Managed(u8)),
    exports_spied: std.array_list.Managed(BytesPair),
    spies_under_any_name: bool = false,
    mocks_any_module: bool = false,
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    names_added: std.array_list.Managed(BuiltinBytesPair),
    in_texts: FoundInCode,

    static fn init(allocator: std.mem.Allocator): ReadAsCode {
        return ReadAsCode{
            names_spied: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            modules: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            exports_spied: std.array_list.Managed(BytesPair).init(allocator),
            replaced_members: std.array_list.Managed(BuiltinId).init(allocator),
            opened_holders: std.array_list.Managed(BuiltinId).init(allocator),
            names_added: std.array_list.Managed(BuiltinBytesPair).init(allocator),
            in_texts: FoundInCode.init(allocator),
        };
    }

    ~init() {
        for (*s of _.names_spied.items) s.deinit();
        _.names_spied.deinit();
        for (*s of _.modules.items) s.deinit();
        _.modules.deinit();
        for (*p of _.exports_spied.items) p.~init();
        _.exports_spied.deinit();
        _.replaced_members.deinit();
        _.opened_holders.deinit();
        for (*n of _.names_added.items) n.~init();
        _.names_added.deinit();
        _.in_texts.~init();
    }
}

pub struct InternerTable {
    entries: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): InternerTable {
        return InternerTable{ entries: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }

    ~init() {
        for (*e of _.entries.items) e.deinit();
        _.entries.deinit();
    }

    fn bytes(atom: Atom): []const u8 {
        return if (atom < _.entries.items.len) _.entries.items[atom].items else "";
    }

    fn intern(*_, allocator: std.mem.Allocator, text: []const u8): Atom! {
        let idx: usize = 0;
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.items, text)) return @intCast(idx);
            idx += 1;
        }
        const id: Atom = @intCast(_.entries.items.len);
        _.entries.append(cloneBytes(allocator, text)?)?;
        return id;
    }
}

fn bytesLessThan(_: void, a: std.array_list.Managed(u8), b: std.array_list.Managed(u8)): bool {
    return std.mem.order(u8, a.items, b.items) == .lt;
}

fn bytesPairLessThan(_: void, a: BytesPair, b: BytesPair): bool {
    const ord = std.mem.order(u8, a.first.items, b.first.items);
    return if (ord != .eq) ord == .lt else std.mem.order(u8, a.second.items, b.second.items) == .lt;
}

pub fn internFoundInCode(
    allocator: std.mem.Allocator,
    code: *FoundInCode,
    atoms: *InternerTable,
): FoundInTexts! {
    let out = FoundInTexts.init(allocator);
    std.mem.sort(std.array_list.Managed(u8), code.names_spied.items, {}, bytesLessThan);
    std.mem.sort(std.array_list.Managed(u8), code.modules_replaced.items, {}, bytesLessThan);
    std.mem.sort(BytesPair, code.exports_spied.items, {}, bytesPairLessThan);
    let prev_name: ([]const u8)? = null;
    for (s of code.names_spied.items) {
        if (p := prev_name) { if (std.mem.eql(u8, p, s.items)) continue; }
        prev_name = s.items;
        out.names_spied.append(atoms.intern(allocator, s.items)?)?;
    }
    let prev_mod: ([]const u8)? = null;
    for (s of code.modules_replaced.items) {
        if (p := prev_mod) { if (std.mem.eql(u8, p, s.items)) continue; }
        prev_mod = s.items;
        out.modules_replaced.append(atoms.intern(allocator, s.items)?)?;
    }
    let prev_exp_a: ([]const u8)? = null;
    let prev_exp_b: ([]const u8)? = null;
    for (p of code.exports_spied.items) {
        if (pa := prev_exp_a) {
            if (pb := prev_exp_b) {
                if (std.mem.eql(u8, pa, p.first.items) && std.mem.eql(u8, pb, p.second.items)) continue;
            }
        }
        prev_exp_a = p.first.items;
        prev_exp_b = p.second.items;
        out.exports_spied.append(AtomPair{
            first: atoms.intern(allocator, p.first.items)?,
            second: atoms.intern(allocator, p.second.items)?,
        })?;
    }
    out.replaced_members.appendSlice(code.replaced_members.items)?;
    out.opened_holders.appendSlice(code.opened_holders.items)?;
    for (n of code.names_added.items) {
        out.names_added.append(BuiltinAtomPair{
            holder: n.holder,
            name: atoms.intern(allocator, n.name.items)?,
        })?;
    }
    out.left_open = code.left_open;
    return move out;
}

pub enum ExprKind: u8 {
    Other = 0,
    String = 1,
    BinaryAdd = 2,
    Template = 3,
    Call = 4,
    New = 5,
    Dot = 6,
    Await = 7,
    Ident = 8,
    TypeAssertion = 9,
}

pub enum ParentKind: u8 {
    Other = 0,
    Expr = 1,
    Stmt = 2,
    VarInit = 3,
}

pub struct ParentRef {
    kind: ParentKind = .Other,
    id: u32 = NODE_NONE,
}

pub struct HirExpr {
    kind: ExprKind = .Other,
    left: ExprId = NODE_NONE,
    right: ExprId = NODE_NONE,
    text_atom: Atom = 0,
    args: []const ExprId = "",
    template_quasis: []const Atom = "",
}

pub enum FoundPathKind: u8 {
    None = 0,
    FromOwnDirectory = 1,
    Written = 2,
}

pub struct FoundPathInfo {
    kind: FoundPathKind = .None,
    text: Atom = 0,
}

pub struct VarInitInfo {
    is_ident_pat: bool = false,
    is_exported: bool = false,
    holder_symbol: SymbolId = NODE_NONE,
    is_stable: bool = false,
    is_visible_to_eval: bool = false,
    mentions: []const ExprId = "",
}

pub struct TreeView {
    exprs: []const HirExpr = "",
    expr_parents: []const ParentRef = "",
    var_inits: []const VarInitInfo = "",
    dead_exprs: []const bool = "",
    const_strings: []const Atom = "",
    expr_builtins: []const BuiltinId? = "",
    writes_second_into_file: []const bool = "",
    found_paths: []const FoundPathInfo = "",
    atom_bytes: []const []const u8 = "",
    folder: ([]const u8)? = null,

    fn textOf(atom: Atom): []const u8 {
        return if (atom < _.atom_bytes.len) _.atom_bytes[atom] else "";
    }

    fn isDead(expr: ExprId): bool {
        return expr < _.dead_exprs.len && _.dead_exprs[expr];
    }

    fn skipTypeAssertions(value: ExprId): ExprId {
        let cur = value;
        while (cur < _.exprs.len && _.exprs[cur].kind == .TypeAssertion) {
            const next = _.exprs[cur].left;
            if (next == cur || next == NODE_NONE) break;
            cur = next;
        }
        return cur;
    }

    fn parentOfExpr(expr: ExprId): ParentRef {
        return if (expr < _.expr_parents.len) _.expr_parents[expr] else ParentRef{};
    }

    fn builtinOf(expr: ExprId): BuiltinId? {
        return if (expr < _.expr_builtins.len) _.expr_builtins[expr] else null;
    }

    fn writesSecondOperandIntoFile(callee: ExprId): bool {
        return callee < _.writes_second_into_file.len && _.writes_second_into_file[callee];
    }

    fn findPath(expr: ExprId): FoundPathInfo {
        return if (expr < _.found_paths.len) _.found_paths[expr] else FoundPathInfo{};
    }

    fn constString(expr: ExprId): Atom? {
        return if (expr < _.const_strings.len && _.const_strings[expr] != 0) _.const_strings[expr] else null;
    }
}

pub enum WhereTextGoes: u8 {
    IntoMessages = 0,
    IntoFiles = 1,
    Anywhere = 2,
}

fn makesError(ctor: BuiltinId): bool {
    const err_class = builtins_table.entry(.Error).class;
    let cur = builtins_table.entry(builtins_table.canonical_id(ctor)).class;
    while (made := cur) {
        if (err_class != null && made == err_class.?) return true;
        cur = builtins_table.class_data(made).parent;
    }
    return false;
}

fn takesMessages(tree: TreeView, callee: ExprId): bool {
    const c = tree.builtinOf(callee) ?? return false;
    if (makesError(c)) return true;
    if (holder := builtins_table.entry(builtins_table.canonical_id(c)).holder) {
        return builtins_table.canonical_id(holder) == .Console;
    }
    return false;
}

pub fn findWhereTextGoes(tree: TreeView, text_expr: ExprId, variables_left: usize): WhereTextGoes {
    let value = text_expr;
    while (true) {
        const p = tree.parentOfExpr(value);
        if (p.kind != .Expr || p.id >= tree.exprs.len) break;
        const pn = tree.exprs[p.id];
        if ((pn.kind == .TypeAssertion && pn.left == value) || pn.kind == .BinaryAdd || pn.kind == .Template) {
            value = p.id;
        } else {
            break;
        }
    }
    const parent = tree.parentOfExpr(value);
    if (parent.kind == .Expr && parent.id < tree.exprs.len) {
        const user = tree.exprs[parent.id];
        if (user.kind == .Call && tree.writesSecondOperandIntoFile(user.left) && user.args.len >= 2 && user.args[1] == value) {
            return .IntoFiles;
        }
        if ((user.kind == .Call || user.kind == .New) && user.left != value && takesMessages(tree, user.left)) {
            return .IntoMessages;
        }
        if (user.kind == .Dot && user.left == value && std.mem.eql(u8, tree.textOf(user.text_atom), "length")) {
            return .IntoFiles;
        }
        return .Anywhere;
    }
    if (parent.kind == .VarInit && variables_left > 0 && parent.id < tree.var_inits.len) {
        const vi = tree.var_inits[parent.id];
        if (!vi.is_ident_pat || vi.is_exported || vi.holder_symbol == NODE_NONE || !vi.is_stable || vi.is_visible_to_eval) {
            return .Anywhere;
        }
        let best: WhereTextGoes = .IntoFiles;
        let has_any = false;
        for (m of vi.mentions) {
            const w = findWhereTextGoes(tree, m, variables_left - 1);
            if (!has_any || @intFromEnum(w) > @intFromEnum(best)) best = w;
            has_any = true;
        }
        return best;
    }
    if (parent.kind == .Stmt) return .IntoFiles;
    return .Anywhere;
}

pub struct FileInputsSpec {
    is_library: bool = false,
    own_name: []const u8 = "text.ts",
}

pub fn inputsOfFileThatNobodyDescribes(): FileInputsSpec {
    return FileInputsSpec{ is_library: false, own_name: "text.ts" };
}

enum PartTag: u8 {
    Bytes = 0,
    Expr = 1,
}

struct TextPart {
    tag: PartTag = .Bytes,
    bytes: []const u8 = "",
    expr: ExprId = NODE_NONE,
}

pub struct CandidateText {
    written_at: ExprId,
    parts: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator, written_at: ExprId): CandidateText {
        return CandidateText{
            written_at: written_at,
            parts: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*p of _.parts.items) p.deinit();
        _.parts.deinit();
    }
}

pub struct TextReader {
    allocator: std.mem.Allocator,
    tree: TreeView,
    candidates: std.array_list.Managed(CandidateText),

    static fn init(allocator: std.mem.Allocator, tree: TreeView): TextReader {
        return TextReader{
            allocator: allocator,
            tree: tree,
            candidates: std.array_list.Managed(CandidateText).init(allocator),
        };
    }

    ~init() {
        for (*c of _.candidates.items) c.~init();
        _.candidates.deinit();
    }

    fn findTextOf(part: ExprId): (std.array_list.Managed(u8)?)! {
        const resolved = _.tree.skipTypeAssertions(part);
        let quoted_arg: ExprId? = null;
        if (resolved < _.tree.exprs.len) {
            const node = _.tree.exprs[resolved];
            if (node.kind == .Call && node.args.len == 1) {
                if (cb := _.tree.builtinOf(node.left)) {
                    if (builtins_table.canonical_id(cb) == builtins_table.canonical_id(.JSONStringify)) {
                        quoted_arg = node.args[0];
                    }
                }
            }
        }
        const value = _.tree.skipTypeAssertions(quoted_arg ?? resolved);
        const fp = _.tree.findPath(value);
        if (fp.kind == .None) return null;
        let text = if (fp.kind == .FromOwnDirectory) blk: {
            const folder = _.tree.folder ?? return null;
            break :blk changed_on_disk.joinNormalizedPath(_.allocator, folder, _.tree.textOf(fp.text))?;
        } else cloneBytes(_.allocator, _.tree.textOf(fp.text))?;
        if (quoted_arg != null) {
            defer text.deinit();
            return quoteBytes(_.allocator, text.items)?;
        }
        return move text;
    }

    fn joinWhatIsKnown(parts: []const TextPart): std.array_list.Managed(std.array_list.Managed(u8))! {
        let texts = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        let last = std.array_list.Managed(u8).init(_.allocator);
        for (p of parts) {
            if (p.tag == .Bytes) {
                last.appendSlice(p.bytes)?;
            } else {
                const known_opt = _.findTextOf(p.expr)?;
                if (k := known_opt) {
                    let kb = k;
                    defer kb.deinit();
                    last.appendSlice(kb.items)?;
                } else {
                    texts.append(cloneBytes(_.allocator, last.items)?)?;
                    last.clearRetainingCapacity();
                }
            }
        }
        texts.append(move last)?;
        return move texts;
    }

    fn joinWhatMayHoldCode(parts: []const TextPart): (std.array_list.Managed(std.array_list.Managed(u8))?)! {
        let written = std.array_list.Managed([]const u8).init(_.allocator);
        defer written.deinit();
        for (p of parts) {
            if (p.tag == .Bytes) written.append(p.bytes)?;
        }
        const marks = findMarksOfCode(written.items);
        if (!marks.has_member && !marks.has_action) return null;
        let texts = _.joinWhatIsKnown(parts)?;
        if (!marks.has_member || !marks.has_action) {
            let slices = std.array_list.Managed([]const u8).init(_.allocator);
            defer slices.deinit();
            for (t of texts.items) slices.append(t.items)?;
            if (!mayHoldCodeTogether(slices.items)) {
                for (*t of texts.items) t.deinit();
                texts.deinit();
                return null;
            }
        }
        return move texts;
    }

    fn isLeftOfSum(expression: ExprId): bool {
        const p = _.tree.parentOfExpr(expression);
        return p.kind == .Expr && p.id < _.tree.exprs.len &&
            _.tree.exprs[p.id].kind == .BinaryAdd && _.tree.exprs[p.id].left == expression;
    }

    fn joinSum(sum_start: ExprId): (std.array_list.Managed(std.array_list.Managed(u8))?)! {
        let parts = std.array_list.Managed(TextPart).init(_.allocator);
        defer parts.deinit();
        let cur = sum_start;
        while (cur < _.tree.exprs.len && _.tree.exprs[cur].kind == .BinaryAdd) {
            parts.append(TextPart{ tag: .Expr, expr: _.tree.exprs[cur].right })?;
            cur = _.tree.exprs[cur].left;
        }
        parts.append(TextPart{ tag: .Expr, expr: cur })?;
        std.mem.reverse(TextPart, parts.items);
        for (*p of parts.items) {
            if (p.tag == .Expr && p.expr < _.tree.exprs.len && _.tree.exprs[p.expr].kind == .String) {
                p.tag = .Bytes;
                p.bytes = _.tree.textOf(_.tree.exprs[p.expr].text_atom);
            }
        }
        const texts_opt = _.joinWhatMayHoldCode(parts.items)?;
        let texts = texts_opt ?? return null;
        if (texts.items.len != 1) {
            for (*t of texts.items) t.deinit();
            texts.deinit();
            return null;
        }
        return move texts;
    }

    fn isPieceOfSumReadWhole(piece: ExprId): bool! {
        let sum = piece;
        while (true) {
            const p = _.tree.parentOfExpr(sum);
            if (p.kind == .Expr && p.id < _.tree.exprs.len && _.tree.exprs[p.id].kind == .BinaryAdd) {
                sum = p.id;
            } else break;
        }
        if (sum == piece) return false;
        const opt = _.joinSum(sum)?;
        if (t := opt) {
            let tb = t;
            for (*s of tb.items) s.deinit();
            tb.deinit();
            return true;
        }
        return false;
    }

    fn keep(*_, written_at: ExprId, texts: *std.array_list.Managed(std.array_list.Managed(u8)))! {
        let slices = std.array_list.Managed([]const u8).init(_.allocator);
        defer slices.deinit();
        for (t of texts.items) slices.append(t.items)?;
        if (mayBeCodeThatCounts(slices.items)) {
            let cand = CandidateText.init(_.allocator, written_at);
            for (t of texts.items) cand.parts.append(cloneBytes(_.allocator, t.items)?)?;
            _.candidates.append(move cand)?;
        }
    }

    fn keepWhole(*_, written_at: ExprId, text: []const u8)! {
        const single: [1][]const u8 = [ text ];
        if (mayBeCodeThatCounts(single[0..1])) {
            let cand = CandidateText.init(_.allocator, written_at);
            cand.parts.append(cloneBytes(_.allocator, text)?)?;
            _.candidates.append(move cand)?;
        }
    }

    fn lookAt(*_, expression: ExprId, kind: ExprKind)! {
        if (expression >= _.tree.exprs.len) return;
        const node = _.tree.exprs[expression];
        switch (kind) {
            .String => {
                const text = _.tree.textOf(node.text_atom);
                const single: [1][]const u8 = [ text ];
                if (mayBeCodeThatCounts(single[0..1]) && !(_.isPieceOfSumReadWhole(expression)?)) {
                    let cand = CandidateText.init(_.allocator, expression);
                    cand.parts.append(cloneBytes(_.allocator, text)?)?;
                    _.candidates.append(move cand)?;
                }
            },
            .BinaryAdd => {
                if (!_.isLeftOfSum(expression)) {
                    if (opt := _.joinSum(expression)?) {
                        let texts = opt;
                        _.keep(expression, *texts)?;
                        for (*t of texts.items) t.deinit();
                        texts.deinit();
                    }
                }
            },
            .Template => {
                let parts = std.array_list.Managed(TextPart).init(_.allocator);
                defer parts.deinit();
                if (node.template_quasis.len > 0) {
                    parts.append(TextPart{ tag: .Bytes, bytes: _.tree.textOf(node.template_quasis[0]) })?;
                }
                let i: usize = 0;
                while (i < node.args.len) : (i += 1) {
                    parts.append(TextPart{ tag: .Expr, expr: node.args[i] })?;
                    if (i + 1 < node.template_quasis.len) {
                        parts.append(TextPart{ tag: .Bytes, bytes: _.tree.textOf(node.template_quasis[i + 1]) })?;
                    }
                }
                if (opt := _.joinWhatMayHoldCode(parts.items)?) {
                    let texts = opt;
                    _.keep(expression, *texts)?;
                    for (*t of texts.items) t.deinit();
                    texts.deinit();
                }
            },
            .Call => {
                if (text_atom := _.tree.constString(expression)) {
                    _.keepWhole(expression, _.tree.textOf(text_atom))?;
                }
            },
            else => {},
        }
    }

    fn scanCodeInText(text: []const u8): ReadAsCode! {
        let read = ReadAsCode.init(_.allocator);
        if (spellsName(text, "spyOn") && std.mem.indexOf(u8, text, "(") != null) {
            if (std.mem.indexOf(u8, text, ",") == null) read.spies_under_any_name = true;
        }
        if (std.mem.indexOf(u8, text, "mock.module(") != null || std.mem.indexOf(u8, text, "vi.mock(") != null) {
            if (std.mem.indexOf(u8, text, MODULE_THAT_NOBODY_KNOWS) != null) read.mocks_any_module = true;
        }
        return move read;
    }

    fn lookAtCodeInTexts(texts: []const []const u8): FoundInCode! {
        let holds = false;
        for (t of texts) { if (mayHoldCode(t)) { holds = true; break; } }
        if (!holds) return FoundInCode.init(_.allocator);
        let found = FoundInCode.init(_.allocator);
        const single_fillers: [1][]const u8 = [ "" ];
        const multi_fillers: [3][]const u8 = [ VALUE_THAT_NOBODY_KNOWS, "", "0" ];
        const fillers: []const []const u8 = if (texts.len == 1) single_fillers[0..1] else multi_fillers[0..3];
        for (filler of fillers) {
            let unknown = joinTexts(_.allocator, texts, filler, .AreUnknown)?;
            defer unknown.deinit();
            let filled = joinTexts(_.allocator, texts, filler, .HoldFiller)?;
            defer filled.deinit();
            let inner = _.scanCodeInText(unknown.items)?;
            if (!inner.has_syntax_error) {
                found.takeWhatCodeInTextDoes(*inner)?;
                break;
            }
            if (!std.mem.eql(u8, filled.items, unknown.items)) {
                let inner2 = _.scanCodeInText(filled.items)?;
                if (!inner2.has_syntax_error) {
                    found.takeWhatCodeInTextDoes(*inner2)?;
                    break;
                }
            }
        }
        return move found;
    }

    fn finish(*_, atoms: *InternerTable): FoundInTextsPair! {
        if (_.candidates.items.len == 0) return FoundInTextsPair.init(_.allocator);
        let written = FoundInCode.init(_.allocator);
        let handed_on = FoundInCode.init(_.allocator);
        let slices = std.array_list.Managed([]const u8).init(_.allocator);
        defer slices.deinit();
        for (cand of _.candidates.items) {
            slices.clearRetainingCapacity();
            for (p of cand.parts.items) slices.append(p.items)?;
            let of_text = _.lookAtCodeInTexts(slices.items)?;
            if (of_text.leavesNothingOpen()) continue;
            switch (findWhereTextGoes(_.tree, cand.written_at, 2)) {
                .IntoMessages => {},
                .IntoFiles => written.appendFrom(*of_text)?,
                .Anywhere => handed_on.appendFrom(*of_text)?,
            }
        }
        return FoundInTextsPair{
            written: internFoundInCode(_.allocator, *written, atoms)?,
            handed_on: internFoundInCode(_.allocator, *handed_on, atoms)?,
        };
    }
}
