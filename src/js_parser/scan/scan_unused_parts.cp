// Source: bun-v1.5.0 src/js_parser/scan/scan_unused_parts.rs | Eco: decouple

pub enum StmtKind: u8 { Import, ExportClause, ExportDefault, ExportFrom, Local, Class, Function, Other }

pub struct StmtView { kind: StmtKind, is_export: bool }

pub struct SymbolView { link: u32? = null }

pub struct PartView {
    can_be_removed_if_unused: bool,
    has_import_or_export: bool,
    declared_symbols: []const u32,
    symbol_uses: []const u32,
    is_live: bool = false,
}

pub fn isImportOrExport(stmt: StmtView): bool {
    return switch (stmt.kind) {
        .Import, .ExportClause, .ExportDefault, .ExportFrom => true,
        .Local, .Class, .Function => stmt.is_export,
        .Other => false,
    };
}

pub fn followSymbols(symbols: []const SymbolView, start: u32): u32 {
    let cur = start;
    while (cur < symbols.len) {
        if (next := symbols[cur].link) {
            if (next == cur) break;
            cur = next;
        } else break;
    }
    return cur;
}

/// Tree shaking of one file for `bun build --no-bundle`.
/// Marks live parts in `parts` via `part.is_live` using iterative worklist propagation.
pub fn markLiveParts(symbols: []const SymbolView, parts: []PartView) {
    if (parts.len == 0) return;
    unsafe {
        let pending = std.heap.c_allocator.alloc(usize, parts.len) catch @panic("OOM");
        defer std.heap.c_allocator.free(pending);
        let pending_len: usize = 0;

        let idx: usize = 0;
        while (idx < parts.len) : (idx += 1) {
            parts[idx].is_live = false;
            if (!parts[idx].can_be_removed_if_unused || parts[idx].has_import_or_export) {
                pending[pending_len] = idx;
                pending_len += 1;
            }
        }

        while (pending_len > 0) {
            pending_len -= 1;
            const cur = pending[pending_len];
            if (parts[cur].is_live) continue;
            parts[cur].is_live = true;

            // Propagate liveness to every part declaring a symbol used or re-declared by `cur`.
            let other: usize = 0;
            while (other < parts.len) : (other += 1) {
                if (parts[other].is_live) continue;
                let needed = false;
                for (decl_ref of parts[other].declared_symbols) {
                    const target = followSymbols(symbols, decl_ref);
                    for (use_ref of parts[cur].symbol_uses) {
                        if (followSymbols(symbols, use_ref) == target) { needed = true; break; }
                    }
                    if (!needed) {
                        for (cur_decl of parts[cur].declared_symbols) {
                            if (followSymbols(symbols, cur_decl) == target) { needed = true; break; }
                        }
                    }
                    if (needed) break;
                }
                if (needed) { pending[pending_len] = other; pending_len += 1; }
            }
        }
    }
}
