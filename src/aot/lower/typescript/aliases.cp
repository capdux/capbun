// Source: bun-v1.5.0 src/aot/lower/typescript/aliases.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const ImportEqualsId = u32;
pub const NameId = u32;

pub fn lower_import_equals(lowering: auto, declaration: ImportEqualsId) {
    const data = lowering.file.hir.importEqualsAt(declaration);
    if (data.flags.contains(.TYPE_ONLY)) return;
    const symbol = lowering.file.bound.declared_symbol(.{ ImportEquals: declaration });
    std.debug.assert(symbol.is_some());
    const unused_symbols = lowering.file.compiled.analysis.unused_import_symbols;
    let value: ValueId? = null;
    switch (data.target) {
        .Require => value = lowering.lower_import_equals_require(declaration),
        .Entity names => {
            if (!is_unused_symbol(unused_symbols, symbol)) {
                value = lower_entity_name(lowering, declaration, names);
            }
        }
    }
    const resolved = value ?? return;
    if (lowering.file.inputs.modules.holder(lowering.file.file, symbol) != null) {
        lowering.initialize_converted_symbol(symbol, data.name, resolved);
    } else {
        lowering.initialize_binding(.{ Symbol: symbol }, data.name, resolved);
    }
}

pub fn lower_export_assignment(lowering: auto, expression: ExprId) {
    const position = lowering.position();
    if (lowering.file.body_form() == .Plain) {
        if (lowering.try_lower_export_assignment(expression)) return;
        const value = lowering.lower_expression(expression);
        lowering.set_position(position);
        lowering.set_own_exports(value);
        return;
    }
    const module_object = lowering.get_commonjs_variable(.Module);
    const value = lowering.lower_expression(expression);
    lowering.set_position(position);
    const exports_key = lowering.file.name_key_exports();
    lowering.emit_set(module_object, .{ Constant: exports_key }, value);
}

fn lower_entity_name(lowering: auto, declaration: ImportEqualsId, names: auto): ValueId? {
    const hir = lowering.file.hir;
    if (names.len == 0) return null;
    const root = hir.nameAt(names[0]);
    lowering.set_position(root.pos());
    const binding = lowering.file.bound.entity_root_binding(declaration);
    let value = lowering.get_binding_without_expression(binding, root.text);
    switch (binding) {
        .Symbol symbol => {
            if (loaded := hir.find_name_of_loaded_import(root.text)) {
                if (lowering.file.bound.symbol(symbol).name == loaded.variable && loaded.key.is_some()) {
                    const prop_key = lowering.file.name_key(loaded.key);
                    value = lowering.emit_get(value, .{ Constant: prop_key });
                }
            }
        }
        else => {}
    }
    let idx: usize = 1;
    while (idx < names.len) : (idx += 1) {
        const name = hir.nameAt(names[idx]);
        lowering.set_position(name.pos());
        const prop_key = lowering.file.name_key(name.text);
        value = lowering.emit_get(value, .{ Constant: prop_key });
    }
    return value;
}

fn is_unused_symbol(sorted: auto, target: auto): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return true;
        if (sorted[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}
