// Source: bun-v1.5.0 src/aot/lower/context/shown_names.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const StringId = ir_ids.StringId;
pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const PrivateNameId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;

/// In front of the name that a minified build shows for a function, in the list of an obfuscated build, which shows none.
pub const MARK_OF_MINIFIED_NAME: u8 = 1;

const FIRST_CHARACTERS: string = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$";
const LATER_CHARACTERS: string = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$0123456789";

pub struct PrivateNameEntry { file: FileId, private_name: PrivateNameId, shown: StringId }
pub struct ShortFnNameEntry { symbol: SymbolId, name: StringId? }
pub struct CopiedFactorySymbolEntry { written_pos: u32, symbol: SymbolId }

pub struct ShownNames {
    shortens_bindings: bool,
    leaves_out_unread_names: bool,
    scopes_around_evals: std.array_list.Managed(ScopeId),
    short_binding_names: [54]StringId?,
    has_short_function_names: bool,
    short_function_names: std.array_list.Managed(ShortFnNameEntry),
    has_copied_factory_symbols: bool,
    symbols_of_copied_factories: std.array_list.Managed(CopiedFactorySymbolEntry),
    written_function_names: std.array_list.Managed(u8),
    private_names: std.array_list.Managed(PrivateNameEntry),
    hidden_constants_initialized: bool,
    hidden_constants: [3]bool,

    static fn init_default(allocator: std.mem.Allocator): ShownNames {
        let short_names: [54]StringId? = undefined;
        let idx: usize = 0;
        while (idx < 54) : (idx += 1) { short_names[idx] = null; }
        return ShownNames{
            shortens_bindings: false,
            leaves_out_unread_names: false,
            scopes_around_evals: std.array_list.Managed(ScopeId).init(allocator),
            short_binding_names: short_names,
            has_short_function_names: false,
            short_function_names: std.array_list.Managed(ShortFnNameEntry).init(allocator),
            has_copied_factory_symbols: false,
            symbols_of_copied_factories: std.array_list.Managed(CopiedFactorySymbolEntry).init(allocator),
            written_function_names: std.array_list.Managed(u8).init(allocator),
            private_names: std.array_list.Managed(PrivateNameEntry).init(allocator),
            hidden_constants_initialized: false,
            hidden_constants: [false, false, false],
        };
    }

    ~init() {
        _.scopes_around_evals.deinit();
        _.short_function_names.deinit();
        _.symbols_of_copied_factories.deinit();
        _.written_function_names.deinit();
        _.private_names.deinit();
    }

    static fn init(allocator: std.mem.Allocator, options: auto, is_program_source: bool, hir: auto, bound: auto): ShownNames! {
        const shortens_bindings = options.minifies_identifiers || options.obfuscates;
        const leaves_out_unread_names = options.removable.leaves_out_unread_names();
        if (!(shortens_bindings || leaves_out_unread_names) || !is_program_source) {
            return ShownNames.init_default(allocator);
        }
        for (scope of bound.scopes) {
            switch (scope.kind) { .With => return ShownNames.init_default(allocator), else => {} }
        }
        let result = ShownNames.init_default(allocator);
        errdefer result.~init();
        result.shortens_bindings = shortens_bindings;
        result.leaves_out_unread_names = leaves_out_unread_names;
        result.has_short_function_names = options.minifies_identifiers;
        for (eval_entry of bound.runtime.eval_scopes()) {
            let cur_opt = eval_entry.scope.some();
            while (cur := cur_opt) {
                result.scopes_around_evals.append(cur)?;
                cur_opt = bound.runtime_parent_scope(hir, cur).some();
            }
        }
        sort_and_dedup_scopes(*result.scopes_around_evals);
        return result;
    }

    fn take_written_function_names(*_, allocator: std.mem.Allocator): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.written_function_names.items)?;
        _.written_function_names.clearRetainingCapacity();
        return out;
    }

    fn find_short_function_name(symbol: SymbolId): (StringId?)? {
        for (entry of _.short_function_names.items) {
            if (entry.symbol == symbol) return entry.name;
        }
        return null;
    }

    fn insert_short_function_name(*_, symbol: SymbolId, name: StringId?)! {
        for (*entry of _.short_function_names.items) {
            if (entry.symbol == symbol) {
                entry.name = name;
                return;
            }
        }
        _.short_function_names.append(ShortFnNameEntry{ symbol: symbol, name: name })?;
    }

    fn find_copied_factory_symbol(written_pos: u32): SymbolId? {
        for (entry of _.symbols_of_copied_factories.items) {
            if (entry.written_pos == written_pos) return entry.symbol;
        }
        return null;
    }
}

fn scope_less_than(ctx: void, a: ScopeId, b: ScopeId): bool { * = ctx; return a < b; }

fn sort_and_dedup_scopes(list: *std.array_list.Managed(ScopeId)) {
    if (list.items.len <= 1) return;
    const empty_ctx: void = undefined;
    std.mem.sort(ScopeId, list.items, empty_ctx, scope_less_than);
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < list.items.len) : (read_idx += 1) {
        if (list.items[read_idx] != list.items[write_idx - 1]) {
            list.items[write_idx] = list.items[read_idx];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn binary_search_scope(list: []const ScopeId, target: ScopeId): bool {
    let low: usize = 0;
    let high: usize = list.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const val = list[mid];
        if (val == target) return true;
        if (val < target) low = mid + 1 else high = mid;
    }
    return false;
}

pub fn append_number(number_in: usize, text: *std.array_list.Managed(u8))! {
    let number = number_in;
    text.append(FIRST_CHARACTERS[number % FIRST_CHARACTERS.len])?;
    number /= FIRST_CHARACTERS.len;
    while (number > 0) {
        number -= 1;
        text.append(LATER_CHARACTERS[number % LATER_CHARACTERS.len])?;
        number /= LATER_CHARACTERS.len;
    }
}

pub fn take_written_function_names(allocator: std.mem.Allocator, file: auto): std.array_list.Managed(u8)! {
    return file.shown_names.take_written_function_names(allocator);
}

pub fn add_written_function_names(file: auto, of_part: []const u8)! {
    file.shown_names.written_function_names.appendSlice(of_part)?;
}

pub fn list_written_name(file: auto, shown: []const u8, written: []const u8)! {
    file.shown_names.written_function_names.appendSlice(shown)?;
    file.shown_names.written_function_names.append(0)?;
    file.shown_names.written_function_names.appendSlice(written)?;
    file.shown_names.written_function_names.append(0)?;
}

pub fn names_functions_by_keys(file: auto): bool {
    return !file.inputs.options.obfuscates || !file.is_program_source();
}

/// The program evaluates a text as it is.
fn is_declared_in_known_evaluation(file: auto, symbol: SymbolId): bool {
    const hir = file.hir;
    if (hir.known_evaluations.len == 0) return false;
    for (decl of file.bound.symbol(symbol).decls) {
        const in_eval = switch (decl) {
            .Var pat => hir.is_in_known_evaluation(hir.patAt(pat).pos),
            .Param pat => hir.is_in_known_evaluation(hir.patAt(pat).pos),
            .Require pat => hir.is_in_known_evaluation(hir.patAt(pat).pos),
            .Fn func_id => hir.is_in_known_evaluation(hir.fnAt(func_id).start),
            .Class cls_id => hir.is_in_known_evaluation(hir.classAt(cls_id).start),
            else => false,
        };
        if (in_eval) return true;
    }
    return false;
}

fn find_shortened_symbol(file: auto, binding: auto): SymbolId? {
    const symbol = switch (binding) { .Symbol s => s, else => return null };
    const names = file.shown_names;
    if (!names.shortens_bindings || !file.bound.is_some_symbol(symbol) || !file.bound.has_runtime_value(symbol)) {
        return null;
    }
    if (names.scopes_around_evals.items.len > 0) {
        const scope = file.bound.symbol_scope(symbol);
        if (!file.bound.is_some_scope(scope) || binary_search_scope(names.scopes_around_evals.items, scope)) {
            return null;
        }
    }
    if (is_declared_in_known_evaluation(file, symbol)) return null;
    return symbol;
}

pub fn short_binding_name(file: auto, binding: auto): StringId? {
    const symbol_opt = find_shortened_symbol(file, binding);
    if (symbol_opt == null) return null;
    return intern_short_name(file, symbol_opt.?);
}

fn intern_short_name(file: auto, symbol: SymbolId): StringId {
    const number = usize(symbol) % FIRST_CHARACTERS.len;
    if (cached := file.shown_names.short_binding_names[number]) return cached;
    const byte_buf: [1]u8 = [FIRST_CHARACTERS[number]];
    const name = file.intern_bytes(byte_buf[0..]);
    file.shown_names.short_binding_names[number] = name;
    return name;
}

/// The name of a variable of another file, for the error where nothing has set it yet.
pub fn intern_name_of_variable(file: auto, variable: auto, written: Atom): StringId {
    if (file.shown_names.shortens_bindings) return intern_short_name(file, variable.id);
    return file.intern_atom(written);
}

pub fn append_short_binding_name(file: auto, binding: auto, text: *std.array_list.Managed(u8)): bool! {
    if (symbol := find_shortened_symbol(file, binding)) {
        text.append(FIRST_CHARACTERS[usize(symbol) % FIRST_CHARACTERS.len])?;
        return true;
    }
    return false;
}

/// `names.f`, where `names` is the object of a module. It's a variable, and a bundle gives it a short name.
pub fn append_short_name_of_export(file: auto, access: ExprId, text: *std.array_list.Managed(u8)): bool! {
    if (b := file.inputs.modules.member_binding(file.file, access)) {
        switch (b) {
            .Variable variable => {
                if (file.shown_names.shortens_bindings) {
                    text.append(FIRST_CHARACTERS[usize(variable.id) % FIRST_CHARACTERS.len])?;
                    return true;
                }
            }
            else => {}
        }
    }
    return false;
}

pub fn default_export_name(file: auto): StringId? {
    return file.intern_atom(file.known_default_atom());
}

pub fn intern_function_name(allocator: std.mem.Allocator, file: auto, binding: auto, written: Atom): StringId! {
    if (name := short_function_name(allocator, file, binding)?) return name;
    return file.intern_written_name(written);
}

pub fn intern_variable_name(allocator: std.mem.Allocator, file: auto, symbol: SymbolId): StringId! {
    if (name := short_function_name(allocator, file, file.make_symbol_binding(symbol))?) return name;
    return file.intern_atom(file.bound.symbol(symbol).name);
}

/// `value` is a function or a class that reads the name that it is written with.
fn reads_own_name(allocator: std.mem.Allocator, file: auto, value: ExprId, own_name: SymbolId): bool! {
    const cls_id = switch (file.hir.exprAt(value).kind) {
        .Fn func_id => return file.bound.function_flags(func_id).mentions_own_name(),
        .Class c => c,
        else => return false,
    };
    return file.bound.class_reads_own_name(allocator, file.hir, cls_id, own_name);
}

pub fn leaves_out_own_name(allocator: std.mem.Allocator, file: auto, value: ExprId, own_binding: auto): bool! {
    const options = file.inputs.options;
    const own_name = switch (own_binding) { .Symbol s => s, else => return false };
    if (!file.shown_names.leaves_out_unread_names || options.obfuscates) return false;
    if (options.lists_names_in_map && !is_value_of_key(file, value)) return false;
    if (!file.bound.is_some_symbol(own_name) || !file.bound.has_runtime_value(own_name)) return false;
    if (is_exported_as_default(file, value)) return false;
    if (stands_around_eval(file, own_name)) return false;
    if (is_declared_in_known_evaluation(file, own_name)) return false;
    return !reads_own_name(allocator, file, value, own_name)?;
}

/// Whether the code around the function or class expression that declares `own_name` calls `eval()` directly.
fn stands_around_eval(file: auto, own_name: SymbolId): bool {
    const around_evals = file.shown_names.scopes_around_evals.items;
    if (around_evals.len == 0) return false;
    const own = file.bound.symbol_scope(own_name);
    if (!file.bound.is_some_scope(own) || binary_search_scope(around_evals, own)) return true;
    const outer = file.bound.runtime_parent_scope(file.hir, own);
    return !file.bound.is_some_scope(outer) || binary_search_scope(around_evals, outer);
}

/// `export default (function f() {})`: the bundler calls the variable that holds the function `f`.
fn is_exported_as_default(file: auto, value_in: ExprId): bool {
    const hir = file.hir;
    let value = value_in;
    while (true) {
        switch (file.bound.parent_of_expr(value)) {
            .Expr above => {
                if (hir.skip_type_assertions(above) != above) { value = above; } else { return false; }
            }
            .Stmt statement => return switch (hir.stmtAt(statement).kind) { .ExportDefault => true, else => false },
            else => return false,
        }
    }
}

fn is_value_of_key(file: auto, value: ExprId): bool {
    const prop_id = switch (file.bound.parent_of_expr(value)) { .Prop p => p, else => return false };
    const property = file.hir.propAt(prop_id);
    if (property.kind != .Init) return false;
    return switch (property.key) { .Name key => key != file.known_proto_atom(), else => false };
}

fn find_position_of_declaration(file: auto, symbol: SymbolId): u32? {
    const hir = file.hir;
    for (decl of file.bound.symbol(symbol).decls) {
        switch (decl) {
            .Var pat => return hir.patAt(pat).pos,
            .Param pat => return hir.patAt(pat).pos,
            .Require pat => return hir.patAt(pat).pos,
            .Fn func_id => return hir.fnAt(func_id).start,
            .Class cls_id => return hir.classAt(cls_id).start,
            else => {}
        }
    }
    return null;
}

/// What is declared in a copy of a factory has the name that it has in the factory.
fn find_symbol_outside_copies(file: auto, symbol: SymbolId): SymbolId! {
    const hir = file.hir;
    if (hir.copied_factories.len == 0) return symbol;
    const pos_opt = find_position_of_declaration(file, symbol);
    if (pos_opt == null) return symbol;
    const position = pos_opt.?;
    const written = hir.written_position(position);
    if (written == position) return symbol;
    if (!file.shown_names.has_copied_factory_symbols) {
        file.shown_names.has_copied_factory_symbols = true;
        let sym_idx: u32 = 0;
        const sym_count = u32(file.bound.symbols.len);
        while (sym_idx < sym_count) : (sym_idx += 1) {
            if (decl_pos := find_position_of_declaration(file, sym_idx)) {
                if (hir.is_in_factory_with_copies(decl_pos)) {
                    file.shown_names.symbols_of_copied_factories.append(CopiedFactorySymbolEntry{
                        written_pos: decl_pos,
                        symbol: sym_idx,
                    })?;
                }
            }
        }
    }
    if (found := file.shown_names.find_copied_factory_symbol(written)) return found;
    return symbol;
}

/// Whether a variable of the file may hide `undefined`, `NaN` or `Infinity`.
pub fn may_hide_constant(file: auto, name: Atom): bool {
    const names_of_constants: [3]Atom = [
        file.known_undefined_atom(),
        file.known_nan_atom(),
        file.known_infinity_atom(),
    ];
    if (!file.shown_names.hidden_constants_initialized) {
        file.shown_names.hidden_constants_initialized = true;
        for (sym of file.bound.symbols) {
            let idx: usize = 0;
            while (idx < 3) : (idx += 1) {
                if (sym.name == names_of_constants[idx]) file.shown_names.hidden_constants[idx] = true;
            }
        }
    }
    let idx: usize = 0;
    while (idx < 3) : (idx += 1) {
        if (names_of_constants[idx] == name) return file.shown_names.hidden_constants[idx];
    }
    return false;
}

pub fn short_function_name(allocator: std.mem.Allocator, file: auto, binding: auto): (StringId?)! {
    if (!file.shown_names.has_short_function_names) return null;
    const symbol_opt = find_shortened_symbol(file, binding);
    if (symbol_opt == null) return null;
    const symbol = symbol_opt.?;
    if (cached := file.shown_names.find_short_function_name(symbol)) return cached;
    const written_symbol = find_symbol_outside_copies(file, symbol)?;
    if (written_symbol != symbol) {
        const name = short_function_name(allocator, file, file.make_symbol_binding(written_symbol))?;
        file.shown_names.insert_short_function_name(symbol, name)?;
        return name;
    }
    const shows_names = !file.inputs.options.obfuscates;
    let text = std.array_list.Managed(u8).init(allocator);
    defer text.deinit();
    if (!shows_names) text.append(MARK_OF_MINIFIED_NAME)?;
    append_number(usize(symbol) * file.inputs.files.len + usize(file.file), *text)?;
    const name: StringId? = if (shows_names) file.intern_bytes(text.items) else null;
    const written = file.queries.atom_bytes(file.bound.symbol(symbol).name);
    list_written_name(file, text.items, file.written_name_of_local(written))?;
    file.shown_names.insert_short_function_name(symbol, name)?;
    return name;
}
