// Source: bun-v1.5.0 src/aot/lower/context/private_names.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const PropertyKeyId = ir_keys.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const FileId = u32;
pub const ClassId = u32;
pub const PrivateNameId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const MemberId = u32;
pub const ExprId = u32;
pub const Atom = u32;

pub struct ShortNameBuf {
    data: [24]u8,
    len: usize,

    fn as_slice(): []const u8 { return _.data[0.._.len]; }
    fn append_byte(*_, byte: u8) {
        if (_.len < _.data.len) { _.data[_.len] = byte; _.len += 1; }
    }
    fn append_slice(*_, bytes: []const u8) {
        for (b of bytes) _.append_byte(b);
    }
}

pub union(enum) ShownName {
    Borrowed: []const u8,
    Owned: std.array_list.Managed(u8),

    fn as_slice(): []const u8 {
        return switch (_) { .Borrowed bytes => bytes, .Owned list => list.items };
    }
    ~init() {
        switch (_) { .Owned *list => list.deinit(), .Borrowed => {} }
    }
}

pub struct TextSpan { start: u32, end: u32 }

pub struct FoundPrivateName {
    span: TextSpan,
    written: std.array_list.Managed(u8),
    ~init() { _.written.deinit(); }
}

pub struct ReplacedPrivateName {
    start: u32,
    end: u32,
    text: std.array_list.Managed(u8),
    ~init() { _.text.deinit(); }
}

pub struct ReplacedPrivateNames {
    items: std.array_list.Managed(ReplacedPrivateName),
    ~init() {
        for (*item of _.items.items) item.~init();
        _.items.deinit();
    }
}

fn index_of_byte(bytes: []const u8, needle: u8): usize? {
    let idx: usize = 0;
    while (idx < bytes.len) : (idx += 1) {
        if (bytes[idx] == needle) return idx;
    }
    return null;
}

fn is_ident_continue(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z')
        || (byte >= '0' && byte <= '9') || byte == '_' || byte == '$' || byte >= 0x80;
}

fn outermost_class_scope(hir: auto, bound: auto, start_scope: ScopeId): ScopeId? {
    let outermost: ScopeId? = null;
    let cur: ScopeId? = start_scope;
    while (scope := cur) {
        switch (bound.scopes[scope].kind) { .Class => { outermost = scope; } else => {} }
        cur = bound.runtime_parent_scope(hir, scope).some();
    }
    return outermost;
}

/// A direct eval finds private names as they are written. Every class that has the same
/// outermost class around it as the eval keeps its names.
fn keeps_private_names(hir: auto, bound: auto, cls_id: ClassId): bool {
    const evals = bound.runtime.eval_scopes();
    if (evals.len == 0) return false;
    const outermost = outermost_class_scope(hir, bound, bound.class_scope[cls_id]);
    if (outermost == null) return false;
    const target = outermost.?;
    for (entry of evals) {
        let cur: ScopeId? = entry.eval.scope;
        while (scope := cur) {
            if (scope == target) return true;
            cur = bound.runtime_parent_scope(hir, scope).some();
        }
    }
    return false;
}

fn length_of_private_name(text: []const u8): usize {
    let length: usize = 1;
    while (length < text.len) {
        if (length + 3 <= text.len && text[length] == '\\' && text[length + 1] == 'u' && text[length + 2] == '{') {
            const end_opt = index_of_byte(text[(length + 3)..], '}');
            if (end_opt == null) return length;
            length += end_opt.? + 4;
            continue;
        }
        if (length + 2 <= text.len && text[length] == '\\' && text[length + 1] == 'u') {
            length += 6;
            continue;
        }
        if (is_ident_continue(text[length])) { length += 1; continue; }
        return length;
    }
    return length;
}

fn shortens_private_names(file: auto): bool {
    return file.inputs.options.minifies_identifiers || file.inputs.options.obfuscates;
}

fn shortens_private_names_of(file: auto, home: FileId): bool {
    if (!shortens_private_names(file)) return false;
    return switch (file.inputs.sources.kind(home)) {
        .Program, .Data, .TypesOnly => true,
        .RuntimeModule, .RuntimeFunctions => false,
    };
}

fn written_private_name(file: auto, home: FileId, name: PrivateNameId): []const u8 {
    const bound = file.queries.files().bound(home);
    return file.queries.written_name(file.queries.atom_bytes(bound.private_name(name).name));
}

fn append_number_in_file(file: auto, home: FileId, number: usize, text: *ShortNameBuf) {
    file.append_shown_number(number * file.inputs.files.len + home, text);
}

fn short_private_name(file: auto, home: FileId, name: PrivateNameId): ShortNameBuf? {
    if (!shortens_private_names_of(file, home)) return null;
    const files = file.queries.files();
    const hir = files.hir(home);
    const bound = files.bound(home);
    const cls_id = bound.private_name(name).class_id;
    if (hir.is_in_known_evaluation(hir.classAt(cls_id).start) || keeps_private_names(hir, bound, cls_id)) {
        return null;
    }
    let text = ShortNameBuf{ data: undefined, len: 0 };
    text.append_byte('#');
    append_number_in_file(file, home, name, *text);
    return text;
}

pub fn intern_private_name(file: auto, home: FileId, name: PrivateNameId): StringId {
    const written = written_private_name(file, home, name);
    if (!shortens_private_names(file)) return file.intern_bytes(written);
    const key = .{ home, name };
    if (cached := file.shown_names.private_names.get(key)) return cached;
    const short_opt = short_private_name(file, home, name);
    const shown = if (short_val := short_opt) short_val.as_slice() else written;
    file.list_written_name(shown, written);
    const text = file.intern_bytes(shown);
    file.shown_names.private_names.put(key, text) catch {};
    return text;
}

pub fn intern_decorator_context_name(file: auto, name: PrivateNameId): StringId {
    if (file.inputs.options.obfuscates) return intern_private_name(file, file.file, name);
    return file.intern_bytes(written_private_name(file, file.file, name));
}

pub fn intern_private_name_of_member(file: auto, home: FileId, member: MemberId, written: Atom): StringId {
    const bound = file.queries.files().bound(home);
    const name_opt: PrivateNameId? = if (bound.runtime.is_computed()) bound.private_name_of_member(member) else null;
    if (name := name_opt) return intern_private_name(file, home, name);
    if (!shortens_private_names_of(file, home)) {
        return file.intern_bytes(file.queries.written_name(file.queries.atom_bytes(written)));
    }
    let text = ShortNameBuf{ data: undefined, len: 0 };
    text.append_byte('#');
    append_number_in_file(file, home, member, *text);
    return file.intern_bytes(text.as_slice());
}

pub fn intern_private_state_name(file: auto, home: FileId, state: SymbolId): StringId {
    if (!shortens_private_names_of(file, home)) {
        const name = file.queries.files().bound(home).symbol(state).name;
        return file.intern_bytes(file.queries.written_name(file.queries.atom_bytes(name)));
    }
    let text = ShortNameBuf{ data: undefined, len: 0 };
    append_number_in_file(file, home, state, *text);
    return file.intern_bytes(text.as_slice());
}

pub fn shown_private_key(file: auto, name: PrivateNameId): PropertyKeyId {
    if (!shortens_private_names_of(file, file.file)) {
        return file.name_key(file.bound.private_name(name).name);
    }
    return file.text_key(intern_private_name(file, file.file, name));
}

pub fn name_shown_at(allocator: std.mem.Allocator, file: auto, reference: ExprId, written: Atom): ShownName! {
    if (shortens_private_names_of(file, file.file)) {
        if (name := file.bound.private_name_of_reference(reference)) {
            if (short_val := short_private_name(file, file.file, name)) {
                let owned = std.array_list.Managed(u8).init(allocator);
                errdefer owned.deinit();
                owned.appendSlice(short_val.as_slice())?;
                return ShownName{ Owned: move owned };
            }
        }
    }
    return ShownName{ Borrowed: file.queries.written_name(file.queries.atom_bytes(written)) };
}

pub fn find_private_name_in_text(allocator: std.mem.Allocator, file: auto, member: MemberId): (FoundPrivateName?)! {
    const name_opt = file.bound.private_name_of_member(member);
    if (name_opt == null) return null;
    const written = written_private_name(file, file.file, name_opt.?);
    const start = file.hir.memberAt(member).name_pos;
    if (start > file.hir.text.len) return null;
    const text = file.hir.text[start..];
    const length = if (std.mem.startsWith(u8, text, written)) written.len else length_of_private_name(text);
    let copied = std.array_list.Managed(u8).init(allocator);
    errdefer copied.deinit();
    copied.appendSlice(written)?;
    return FoundPrivateName{ span: TextSpan{ start: start, end: start + u32(length) }, written: move copied };
}

fn push_replaced_name(
    allocator: std.mem.Allocator,
    file: auto,
    out: *std.array_list.Managed(ReplacedPrivateName),
    start: u32,
    name: PrivateNameId,
)! {
    const written = written_private_name(file, file.file, name);
    if (start > file.hir.text.len) return;
    const text = file.hir.text[start..];
    const short_opt = short_private_name(file, file.file, name);
    if (short_opt == null) return;
    const length = if (std.mem.startsWith(u8, text, written)) written.len else length_of_private_name(text);
    if (!std.mem.startsWith(u8, text, "#")) return;
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    buf.appendSlice(short_opt.?.as_slice())?;
    out.append(ReplacedPrivateName{ start: start, end: start + u32(length), text: move buf })?;
}

pub fn find_private_names_in_text(allocator: std.mem.Allocator, file: auto): ReplacedPrivateNames! {
    let out = std.array_list.Managed(ReplacedPrivateName).init(allocator);
    errdefer {
        for (*item of out.items) item.~init();
        out.deinit();
    }
    if (shortens_private_names_of(file, file.file)) {
        const hir = file.hir;
        const bound = file.bound;
        let m_idx: u32 = 0;
        while (m_idx < hir.members.len) : (m_idx += 1) {
            if (name := bound.private_name_of_member(m_idx)) {
                push_replaced_name(allocator, file, *out, hir.memberAt(m_idx).name_pos, name)?;
            }
        }
        let e_idx: u32 = 0;
        while (e_idx < hir.exprs.len) : (e_idx += 1) {
            const start_opt: u32? = switch (hir.exprAt(e_idx).kind) {
                .PrivateIdentifier => hir.exprAt(e_idx).pos,
                .Dot => if (hir.expr_flags(e_idx).contains_private_name()) hir.name_pos(e_idx) else null,
                else => null,
            };
            if (start := start_opt) {
                if (name := bound.private_name_of_reference(e_idx)) {
                    push_replaced_name(allocator, file, *out, start, name)?;
                }
            }
        }
    }
    return ReplacedPrivateNames{ items: move out };
}
