// Source: bun-v1.5.0 src/sema/check/symbol_ids.rs | Eco: standalone
// `ast.GetSymbolId`: length of late-bound unique symbol property names (`\xFE@description`).

pub const DIGITS: usize = 15;
pub const SYMBOL_NAME_PREFIX: []const u8 = "\xfe";

pub const Atom = u32;

pub struct AtomSliceView {
    slices: []const []const u8,

    pub fn is_symbol_name(name: Atom): bool {
        const text = _.bytes(name);
        return text.len >= SYMBOL_NAME_PREFIX.len && text[0] == SYMBOL_NAME_PREFIX[0];
    }

    pub fn bytes(name: Atom): []const u8 {
        const idx: usize = @intCast(name);
        if (idx >= _.slices.len) return "";
        return _.slices[idx];
    }
}

fn last_index_of_char(text: []const u8, needle: u8): usize? {
    let i: usize = text.len;
    while (i > 0) {
        i -= 1;
        if (text[i] == needle) return i;
    }
    return null;
}

/// `name` without the id, if a `unique symbol` names the property: `\xFE@description`.
pub fn described(atoms: AtomSliceView, name: Atom): ([]const u8)? {
    if (!atoms.is_symbol_name(name)) return null;
    const text = atoms.bytes(name);
    if (at := last_index_of_char(text, '@')) {
        if (at >= SYMBOL_NAME_PREFIX.len) return text[0..at];
    }
    return text;
}

/// `len(symbol.Name)` for a property that a `unique symbol` names.
pub fn length_of_late_bound_name(atoms: AtomSliceView, name: Atom): usize? {
    if (desc := described(atoms, name)) {
        return desc.len + 1 + DIGITS;
    }
    return null;
}
