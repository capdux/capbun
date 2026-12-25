// Source: bun-v1.5.0 src/aot/builtins/names.rs | Eco: standalone

import runtime_uses from "./runtime_uses.cp";
import table from "./table.cp";

pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const Intrinsic = table.Intrinsic;
pub const IntrinsicPosition = table.IntrinsicPosition;

pub struct Atom {
    raw: u32 = 0,
    fn eql(other: Atom): bool { return _.raw == other.raw; }
}

pub struct Interner {
    intern_fn: *const fn (ctx: *const void, bytes: []const u8) Atom,
    ctx: *const void,
    fn intern(bytes: []const u8): Atom { return _.intern_fn(_.ctx, bytes); }
}

const PRIVATE_PREFIX: string = "$";
const SYMBOL_KEY_PREFIX: string = "$$";

fn is_symbol_key(name: BuiltinName): bool {
    if (intr := table.intrinsic_of(name, .Member)) {
        return switch (intr) { .SymbolKey => true, else => false };
    }
    return false;
}

fn intern_text_name(atoms: *const Interner, name: BuiltinName): Atom? {
    return if (table.is_symbol_name(name)) null else atoms.intern(table.text_of_name(name));
}

fn intern_with_prefix(allocator: std.mem.Allocator, atoms: *const Interner, prefix: string, name: BuiltinName): Atom! {
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    buf.appendSlice(prefix)?;
    buf.appendSlice(table.text_of_name(name))?;
    return atoms.intern(buf.items);
}

fn appendByAtom(list: *std.array_list.Managed(BuiltinName?), atom: Atom, name: BuiltinName)! {
    const index = usize(atom.raw);
    if (list.items.len <= index) {
        const old_len = list.items.len;
        list.resize(index + 1)?;
        let i: usize = old_len;
        while (i <= index) : (i += 1) { list.items[i] = null; }
    }
    list.items[index] = name;
}

fn containsAtom(items: []const Atom, needle: Atom): bool {
    for (item of items) { if (item.eql(needle)) return true; }
    return false;
}

pub struct BuiltinNames {
    allocator: std.mem.Allocator,
    by_atom: std.array_list.Managed(BuiltinName?),
    by_private_atom: std.AutoHashMap(u32, BuiltinName),
    by_symbol_key_atom: std.AutoHashMap(u32, BuiltinName),
    texts_of_symbols_that_host_looks_for: std.array_list.Managed(Atom),
    names_of_language_members: std.array_list.Managed(BuiltinName?),
    language_members_initialized: bool = false,
    names_leading_to_hook_of_instanceof: std.array_list.Managed(Atom),
    names_of_methods_that_hand_out_global_object: std.array_list.Managed(Atom),
    atoms: std.array_list.Managed(Atom?),

    ~init() {
        _.by_atom.deinit();
        _.by_private_atom.deinit();
        _.by_symbol_key_atom.deinit();
        _.texts_of_symbols_that_host_looks_for.deinit();
        _.names_of_language_members.deinit();
        _.names_leading_to_hook_of_instanceof.deinit();
        _.names_of_methods_that_hand_out_global_object.deinit();
        _.atoms.deinit();
    }

    static fn new(allocator: std.mem.Allocator, atoms: *const Interner): BuiltinNames! {
        let name_atoms = std.array_list.Managed(Atom?).init(allocator);
        errdefer name_atoms.deinit();
        let by_atom = std.array_list.Managed(BuiltinName?).init(allocator);
        errdefer by_atom.deinit();
        let raw_idx: u32 = 0;
        while (raw_idx < BuiltinName.COUNT) : (raw_idx += 1) {
            const name = BuiltinName{ raw: raw_idx };
            const interned = intern_text_name(atoms, name);
            name_atoms.append(interned)?;
            if (atom := interned) { appendByAtom(&by_atom, atom, name)?; }
        }
        let by_private_atom = std.AutoHashMap(u32, BuiltinName).init(allocator);
        errdefer by_private_atom.deinit();
        let by_symbol_key_atom = std.AutoHashMap(u32, BuiltinName).init(allocator);
        errdefer by_symbol_key_atom.deinit();
        let intr_iter = table.intrinsic_names();
        while (name := intr_iter.next()) {
            const priv_atom = intern_with_prefix(allocator, atoms, PRIVATE_PREFIX, name)?;
            by_private_atom.put(priv_atom.raw, name)?;
            if (is_symbol_key(name)) {
                const sym = intern_with_prefix(allocator, atoms, SYMBOL_KEY_PREFIX, name)?;
                by_symbol_key_atom.put(sym.raw, name)?;
            }
        }
        let leading = std.array_list.Managed(Atom).init(allocator);
        errdefer leading.deinit();
        for (id of runtime_uses.ENTRIES_LEADING_TO_HOOK_OF_INSTANCEOF) {
            if (atom := name_atoms.items[usize(table.entry(id).name.raw)]) leading.append(atom)?;
        }
        let global_methods = std.array_list.Managed(Atom).init(allocator);
        errdefer global_methods.deinit();
        for (id of table.ENTRIES_THAT_HAND_OUT_THE_GLOBAL_OBJECT) {
            if (holder := table.entry(id).holder) {
                if (table.entry(holder).kind == .Prototype) {
                    if (atom := name_atoms.items[usize(table.entry(id).name.raw)]) global_methods.append(atom)?;
                }
            }
        }
        let host_symbols = std.array_list.Managed(Atom).init(allocator);
        errdefer host_symbols.deinit();
        for (name of table.NAMES_OF_METHODS_CALLING_STARTUP_LOADS) {
            host_symbols.append(atoms.intern(table.text_of_name(name)))?;
        }
        return BuiltinNames{
            allocator: allocator,
            by_atom: by_atom,
            by_private_atom: by_private_atom,
            by_symbol_key_atom: by_symbol_key_atom,
            texts_of_symbols_that_host_looks_for: host_symbols,
            names_of_language_members: std.array_list.Managed(BuiltinName?).init(allocator),
            language_members_initialized: false,
            names_leading_to_hook_of_instanceof: leading,
            names_of_methods_that_hand_out_global_object: global_methods,
            atoms: name_atoms,
        };
    }

    fn get(atom: Atom): BuiltinName? {
        const idx = usize(atom.raw);
        return if (idx < _.by_atom.items.len) _.by_atom.items[idx] else null;
    }

    fn get_private(atom: Atom): BuiltinName? { return _.by_private_atom.get(atom.raw); }
    fn get_symbol_key(atom: Atom): BuiltinName? { return _.by_symbol_key_atom.get(atom.raw); }
    fn leads_to_hook_of_instanceof(atom: Atom): bool { return containsAtom(_.names_leading_to_hook_of_instanceof.items, atom); }

    fn find_name_of_language_member(*_, atom: Atom): (BuiltinName?)! {
        if (!_.language_members_initialized) {
            let raw_idx: u32 = 0;
            while (raw_idx < BuiltinName.COUNT) : (raw_idx += 1) {
                const name = BuiltinName{ raw: raw_idx };
                if (!runtime_uses.is_name_of_language_member_with_code(name)) continue;
                if (a := _.atoms.items[usize(raw_idx)]) appendByAtom(&_.names_of_language_members, a, name)?;
            }
            _.language_members_initialized = true;
        }
        const idx = usize(atom.raw);
        return if (idx < _.names_of_language_members.items.len) _.names_of_language_members.items[idx] else null;
    }

    fn is_text_of_symbol_that_host_looks_for(text: Atom): bool { return containsAtom(_.texts_of_symbols_that_host_looks_for.items, text); }
    fn is_name_of_method_that_hands_out_global_object(text: Atom): bool { return containsAtom(_.names_of_methods_that_hand_out_global_object.items, text); }
    fn atom_of(name: BuiltinName): Atom? {
        const idx = usize(name.raw);
        return if (idx < _.atoms.items.len) _.atoms.items[idx] else null;
    }
}
