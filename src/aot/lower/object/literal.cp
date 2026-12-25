// Source: bun-v1.5.0 src/aot/lower/object/literal.rs | Eco: decouple
import builtins_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import builder_mod from "./builder.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const LimitId = ir_generated.LimitId;
pub const ValueId = ir_ids.ValueId;
pub const ObjectBuilder = builder_mod.ObjectBuilder;
pub const PropertyName = builder_mod.PropertyName;

pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PropId = u32;
pub const SymbolId = u32;

/// A literal that begins with a spread of unknown names and writes this many names itself has a layout of its own:
/// its own names are read faster, and the spread's other names are copied more slowly.
pub const MIN_NAMES_FOR_OWN_LAYOUT: usize = 5;

pub const IndexKey = enum(u8) {
    String,
    Number,
    Symbol,
    Pattern,
};

pub struct PositionTypes {
    written: CheckerTypeId,
    read: CheckerTypeId,
}

pub struct IndexSignature {
    key: IndexKey,
    types: PositionTypes,
}

pub struct Dictionary {
    ty: CheckerTypeId,
}

pub enum Step: u8 {
    Enter,
    Leave,
}

pub enum ListsInside: u8 {
    None,
    IsListOfLeaves,
    Some,
}

pub struct DepthEntry {
    expr: ExprId,
    depth: u64,
}

pub struct LevelNode {
    literal: ExprId,
    outer: usize,
    levels: u64,
}

pub struct StepEntry {
    expr: ExprId,
    step: Step,
}

pub enum BuiltinMatcher: u8 {
    MapOfDescriptors,
    WrittenDescriptor,
}

fn matches_builtin_kind(matcher: BuiltinMatcher, builtin: BuiltinId): bool {
    switch (matcher) {
        .MapOfDescriptors => return builtin == .ObjectDefineProperties || builtin == .ObjectCreate,
        .WrittenDescriptor => return builtin == .ObjectDefineProperty || builtin == .ReflectDefineProperty,
    }
}

pub fn is_keyed_by_symbols_alone(file: auto, dictionary: CheckerTypeId): bool {
    const signatures_res = file.queries.index_signatures(dictionary);
    if (signatures_res == null) return false;
    const signatures = signatures_res.?;
    for (signature of signatures) {
        if (signature.key != .Symbol) return false;
    }
    return true;
}

pub fn find_dictionary(file: auto, literal: ExprId): Dictionary? {
    switch (file.hir.exprAt(literal).kind) {
        .Object properties => { if (properties.len == 0) return null; }
        else => {}
    }
    if (ctx_ty_opt := file.queries.contextual_type(literal)) {
        if (ty := ctx_ty_opt) {
            if (file.is_dictionary_type(ty)) {
                return Dictionary{ ty: ty };
            }
            if (file.object_type_layout(ty) != null) return null;
        }
    }
    if (ty := file.queries.expression_type(literal)) {
        if (file.is_dictionary_type(ty)) {
            return Dictionary{ ty: ty };
        }
    }
    return null;
}

pub fn is_operand_of_builtin(file: auto, literal: ExprId, position: usize, matcher: BuiltinMatcher): bool {
    const hir = file.hir;
    let cur = literal;
    while (true) {
        const parent_node = file.bound.parent_of_expr(cur);
        switch (parent_node) {
            .Expr parent => {
                if (assertion_op := hir.type_assertion_operand(parent)) {
                    if (assertion_op == cur) {
                        cur = parent;
                        continue;
                    }
                }
                switch (hir.exprAt(parent).kind) {
                    .Call call => {
                        const call_data = hir.callAt(call);
                        const callee = file.skip_type_syntax(call_data.callee);
                        const args = hir.ids(call_data.args);
                        if (position >= args.len or args[position] != cur) return false;
                        if (builtin := file.builtins.builtin_of_expression(callee)) return matches_builtin_kind(matcher, builtin);
                        return false;
                    }
                    else => return false,
                }
            }
            else => break,
        }
    }
    return false;
}

pub fn is_map_of_descriptors(file: auto, literal: ExprId): bool {
    return is_operand_of_builtin(file, literal, 1, .MapOfDescriptors);
}

pub fn is_written_descriptor(file: auto, literal: ExprId): bool {
    return is_operand_of_builtin(file, literal, 2, .WrittenDescriptor);
}

pub fn has_names_known_only_at_run_time(allocator: std.mem.Allocator, file: auto, source: ExprId): bool! {
    if (ty := file.queries.expression_type(source)) {
        if (shape := file.queries.type_shape(ty)) {
            switch (shape.kind) {
                .TypeVariable, .Anything, .AnyObject, .ConstructorFunctionInstance => return true,
                else => {}
            }
        }
        if (file.is_dictionary_type(ty)) return true;
        if (is_dictionary_with_optional_members(file, ty)) {
            const is_builtin = may_be_builtin(allocator, file, source)?;
            if (!is_builtin) return true;
        }
    }
    return false;
}

pub fn may_be_builtin(allocator: std.mem.Allocator, file: auto, value: ExprId): bool! {
    const hir = file.hir;
    let pending = std.array_list.Managed(ExprId).init(allocator);
    defer pending.deinit();
    pending.append(value)?;
    while (pending.items.len > 0) {
        const current = pending.pop().?;
        const skipped = file.skip_type_syntax(current);
        if (file.builtins.builtin_of_expression(skipped) != null) return true;
        switch (hir.exprAt(skipped).kind) {
            .Binary bin => {
                if (bin.op == .And || bin.op == .Or || bin.op == .Nullish) {
                    pending.append(bin.left)?;
                    pending.append(bin.right)?;
                }
            }
            .Cond cond => {
                const branches = hir.branches(cond.branches);
                pending.append(branches.yes)?;
                pending.append(branches.no)?;
            }
            else => {}
        }
    }
    return false;
}

pub fn is_dictionary_with_optional_members(file: auto, ty: CheckerTypeId): bool {
    const shape = file.queries.type_shape(ty) ?? return false;
    if (shape.kind != .Object) return false;
    const signatures = file.queries.index_signatures(ty) ?? return false;
    if (find_signature(signatures, .String) == null) return false;
    const members = file.queries.member_presence(ty) ?? return false;
    for (member of members) {
        if (!member.is_optional) return false;
    }
    return true;
}

pub fn begins_as_copy(allocator: std.mem.Allocator, file: auto, literal: ExprId): bool! {
    const hir = file.hir;
    const properties = switch (hir.exprAt(literal).kind) {
        .Object props => props,
        else => return false,
    };
    if (properties.len == 0) return false;
    const first_id = properties.at(0);
    const first = hir.propAt(first_id);
    if (first.kind != .Spread || file.find_names_of_namespace_spread(first.value) != null) return false;
    let named_count: usize = 0;
    let all_spread = true;
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const prop_id = properties.at(idx);
        const prop = hir.propAt(prop_id);
        if (prop.kind != .Spread) all_spread = false;
        if (prop.kind == .Init || prop.kind == .Shorthand) {
            switch (hir.runtime_property_key(prop_id)) {
                .Name => named_count += 1,
                else => {}
            }
        }
    }
    if (named_count >= MIN_NAMES_FOR_OWN_LAYOUT) return false;
    if (file.adds_names_to_literal_expected_of_parameter(literal)) return false;
    if (has_names_known_only_at_run_time(allocator, file, first.value)?) return true;
    if (properties.len > 1 && all_spread) return false;
    let has_object_type = false;
    if (expr_ty := file.queries.expression_type(literal)) {
        if (shape := file.queries.type_shape(expr_ty)) has_object_type = (shape.kind == .Object);
    }
    if (has_object_type) return false;
    if (file.queries.is_written_under_type_variable(literal) ?? false) return true;
    if (ctx_opt := file.queries.contextual_type(literal)) {
        if (written := ctx_opt) return file.object_type_layout(written) == null;
    }
    return true;
}

pub fn is_stored_as_prototype_object(allocator: std.mem.Allocator, file: auto, literal: ExprId, known_prototype: Atom): bool! {
    const hir = file.hir;
    switch (hir.exprAt(literal).kind) {
        .Object => {}
        else => return false,
    }
    if (file.lists.literals_named_as_prototype_objects == null) {
        file.lists.literals_named_as_prototype_objects = find_literals_named_as_prototype_objects(
            allocator,
            file,
            known_prototype,
        )?;
    }
    if (named_set := file.lists.literals_named_as_prototype_objects) {
        if (named_set.contains(literal)) return true;
    }
    if (file.variable_of_prototype_literal(literal) != null) return true;
    let cur = literal;
    while (true) {
        switch (file.bound.parent_of_expr(cur)) {
            .Expr parent => {
                if (assertion_op := hir.type_assertion_operand(parent)) {
                    if (assertion_op == cur) {
                        cur = parent;
                        continue;
                    }
                }
                switch (hir.exprAt(parent).kind) {
                    .Assign assign => {
                        if (assign.op != null || assign.value != cur) return false;
                        if (member_key := hir.member_key(assign.target)) {
                            switch (member_key.key) {
                                .Name name => return name == known_prototype,
                                else => return false,
                            }
                        }
                        return false;
                    }
                    else => return false,
                }
            }
            else => break,
        }
    }
    return false;
}

pub fn find_literals_named_as_prototype_objects(allocator: std.mem.Allocator, file: auto, known_prototype: Atom): std.AutoHashMap(ExprId, void)! {
    const hir = file.hir;
    const bound = file.bound;
    let names = std.AutoHashMap(SymbolId, void).init(allocator);
    defer names.deinit();
    for (expression of hir.exprs) {
        switch (expression.kind) {
            .Assign assign => {
                if (assign.op != null) continue;
                const value = hir.skip_type_assertions(assign.value);
                const member_key = hir.member_key(assign.target);
                if (member_key == null) continue;
                let is_proto_name = false;
                switch (member_key.?.key) {
                    .Name name => is_proto_name = (name == known_prototype),
                    else => {}
                }
                if (!is_proto_name) continue;
                switch (hir.exprAt(value).kind) {
                    .Ident => {
                        switch (bound.binding(value)) {
                            .Symbol sym => names.put(sym, undefined)?,
                            else => {}
                        }
                    }
                    else => {}
                }
            }
            else => {}
        }
    }
    let result = std.AutoHashMap(ExprId, void).init(allocator);
    errdefer result.deinit();
    for (decl of hir.var_decls) {
        if (decl.kind != .Const || decl.init == hir.EXPR_NONE) continue;
        switch (hir.patAt(decl.pat).kind) {
            .Ident => {}
            else => continue,
        }
        switch (bound.initialized_binding(decl.pat)) {
            .Symbol sym => { if (!names.contains(sym)) continue; }
            else => continue,
        }
        const value = hir.skip_type_assertions(decl.init);
        switch (hir.exprAt(value).kind) {
            .Object => result.put(value, undefined)?,
            else => {}
        }
    }
    return result;
}

pub fn is_built_by_code(allocator: std.mem.Allocator, file: auto, root: ExprId, known_prototype: Atom): bool! {
    std.debug.assert(file.decisions().is_data_literal(root));
    if (is_stored_as_prototype_object(allocator, file, root, known_prototype)?) return true;
    if (is_written_descriptor(file, root)) return true;
    const hir = file.hir;
    const deepest = file.inputs.limits.get(.MaxDataNestingDepth);
    const skipped_root = hir.skip_type_assertions(root);
    if (levels := file.levels_of_literals_inside_built_ones.get(skipped_root)) return levels > deepest;
    let pending = std.array_list.Managed(DepthEntry).init(allocator);
    defer pending.deinit();
    pending.append(DepthEntry{ expr: root, depth: 1 })?;
    while (pending.items.len > 0) {
        const entry = pending.pop().?;
        const literal = hir.skip_type_assertions(entry.expr);
        switch (hir.exprAt(literal).kind) {
            .Array items => {
                if (entry.depth > deepest) {
                    count_levels_of_literals_inside(allocator, file, root)?;
                    return true;
                }
                for (part of hir.ids(items)) {
                    if (is_literal(hir, part)) {
                        pending.append(DepthEntry{ expr: part, depth: entry.depth + 1 })?;
                    }
                }
            }
            .Object properties => {
                if (entry.depth > deepest) {
                    count_levels_of_literals_inside(allocator, file, root)?;
                    return true;
                }
                if (find_dictionary(file, literal) != null) {
                    count_levels_of_literals_inside(allocator, file, root)?;
                    return true;
                }
                let idx: u32 = 0;
                while (idx < properties.len) : (idx += 1) {
                    const prop_id = properties.at(idx);
                    const part = hir.propAt(prop_id).value;
                    if (is_literal(hir, part)) {
                        pending.append(DepthEntry{ expr: part, depth: entry.depth + 1 })?;
                    }
                }
            }
            else => {}
        }
    }
    return false;
}

fn count_levels_of_literals_inside(allocator: std.mem.Allocator, file: auto, root: ExprId)! {
    const hir = file.hir;
    let found = std.array_list.Managed(LevelNode).init(allocator);
    defer found.deinit();
    found.append(LevelNode{ literal: hir.skip_type_assertions(root), outer: 0, levels: 1 })?;
    let index: usize = 0;
    while (index < found.items.len) : (index += 1) {
        const literal = found.items[index].literal;
        switch (hir.exprAt(literal).kind) {
            .Array items => {
                for (part of hir.ids(items)) {
                    if (is_literal(hir, part)) {
                        found.append(LevelNode{ literal: hir.skip_type_assertions(part), outer: index, levels: 1 })?;
                    }
                }
            }
            .Object properties => {
                if (find_dictionary(file, literal) != null) {
                    found.items[index].levels = std.math.maxInt(u64);
                } else {
                    let p_idx: u32 = 0;
                    while (p_idx < properties.len) : (p_idx += 1) {
                        const part = hir.propAt(properties.at(p_idx)).value;
                        if (is_literal(hir, part)) {
                            found.append(LevelNode{ literal: hir.skip_type_assertions(part), outer: index, levels: 1 })?;
                        }
                    }
                }
            }
            else => {}
        }
    }
    let rev = found.items.len;
    while (rev > 0) {
        rev -= 1;
        const node = found.items[rev];
        if (rev > 0) {
            const added = node.levels +| 1;
            if (added > found.items[node.outer].levels) found.items[node.outer].levels = added;
        }
        if (node.levels > 1) file.levels_of_literals_inside_built_ones.put(node.literal, node.levels)?;
    }
}

pub fn find_types_under_name(file: auto, dictionary: CheckerTypeId, name: Atom): PositionTypes? {
    const lookup = file.queries.find_member(dictionary, name);
    if (lookup == null) return null;
    switch (lookup.?) {
        .Index signature => return signature.types,
        .Member, .Absent => return null,
    }
}

pub fn find_key_kind(file: auto, key: ExprId): IndexKey? {
    const ty = file.queries.expression_type(key) ?? return null;
    const shape = file.queries.type_shape(ty) ?? return null;
    switch (shape.kind) {
        .String, .StringLiteral, .TemplateLiteral => return .String,
        .Number, .NumberLiteral, .NumericEnumMember => return .Number,
        .Symbol => return .Symbol,
        else => return null,
    }
}

pub fn find_types_under_key_kind(file: auto, dictionary: CheckerTypeId, key: IndexKey): PositionTypes? {
    const signatures = file.queries.index_signatures(dictionary) ?? return null;
    if (find_signature(signatures, .Pattern) != null) return null;
    const found = switch (key) {
        .Number => find_signature(signatures, .Number) ?? find_signature(signatures, .String),
        .String, .Pattern => find_signature(signatures, .String),
        .Symbol => find_signature(signatures, .Symbol),
    };
    if (sig := found) return sig.types;
    return null;
}

pub fn has_only_computed_values(hir: auto, literal: ExprId): bool {
    const properties = switch (hir.exprAt(literal).kind) {
        .Object props => props,
        else => return false,
    };
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const prop_id = properties.at(idx);
        const prop = hir.propAt(prop_id);
        if (prop.kind != .Init) return false;
        switch (hir.runtime_property_key(prop_id)) {
            .Name => return false,
            else => {}
        }
    }
    return true;
}

pub fn has_only_named_values(hir: auto, literal: ExprId, allows_methods: bool): bool {
    const properties = switch (hir.exprAt(literal).kind) {
        .Object props => props,
        else => return false,
    };
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const prop_id = properties.at(idx);
        const prop = hir.propAt(prop_id);
        const is_value = switch (prop.kind) {
            .Init, .Shorthand => true,
            .Method => allows_methods,
            .Spread, .Getter, .Setter => false,
        };
        if (!is_value || hir.is_proto_setter(&prop)) return false;
        switch (hir.runtime_property_key(prop_id)) {
            .Name => {}
            else => return false,
        }
    }
    return true;
}

pub fn convert_dictionary_member(lowering: auto, dictionary: Dictionary?, key: auto, value: ValueId, source: ExprId): ValueId {
    const dict = dictionary ?? return value;
    const types = switch (key) {
        .Name name => find_types_under_name(lowering.file, dict.ty, name),
        .Computed key_expr => blk: {
            if (kind := find_key_kind(lowering.file, key_expr)) break :blk find_types_under_key_kind(lowering.file, dict.ty, kind);
            break :blk null;
        },
        .Private, .None => null,
    };
    if (t := types) {
        if (pos := lowering.file.find_int32_position(t, t.written, false)) return lowering.convert_initializer(value, pos, source);
    }
    return value;
}

pub fn lower_spread(lowering: auto, object: *ObjectBuilder, dictionary: Dictionary?, source: ExprId, position: u32, captures_mod: auto) {
    const hir = lowering.file.hir;
    if (names := lowering.file.find_names_of_namespace_spread(source)) {
        for (entry of names) {
            lowering.set_position(position);
            const variable_name = lowering.file.bound.symbol(entry.variable).name;
            const value = lowering.get_binding(.{ .Symbol = entry.variable }, variable_name);
            const key = PropertyName{ Constant: lowering.file.name_key(entry.name) };
            lowering.add_property(object, key, value, null);
        }
        return;
    }
    if (!ends_in_literal_of_plain_members(lowering.file, source)) {
        const value = lowering.lower_expression(source);
        lowering.set_position(position);
        lowering.add_spread(object, value);
        return;
    }
    switch (hir.exprAt(source).kind) {
        .Object properties => {
            let idx: u32 = 0;
            while (idx < properties.len) : (idx += 1) {
                lower_property_definition(lowering, object, dictionary, properties.at(idx), captures_mod);
            }
        }
        .Binary bin => {
            lowering.finish_head(object);
            const if_true = lowering.create_block();
            const join = lowering.create_block();
            lowering.lower_condition(bin.left, if_true, join);
            lowering.continue_in(if_true);
            lower_spread(lowering, object, dictionary, bin.right, position, captures_mod);
            lowering.define_waiting_elements(object);
            lowering.jump(join);
            lowering.continue_in(join);
        }
        .Cond cond => {
            const branches = hir.branches(cond.branches);
            lowering.finish_head(object);
            const if_true = lowering.create_block();
            const if_false = lowering.create_block();
            const join = lowering.create_block();
            lowering.lower_condition(cond.test_expr, if_true, if_false);
            lowering.continue_in(if_true);
            lower_spread(lowering, object, dictionary, branches.yes, position, captures_mod);
            lowering.define_waiting_elements(object);
            lowering.jump(join);
            lowering.continue_in(if_false);
            lower_spread(lowering, object, dictionary, branches.no, position, captures_mod);
            lowering.define_waiting_elements(object);
            lowering.jump(join);
            lowering.continue_in(join);
        }
        else => unreachable,
    }
}

pub fn lower_property_of_written_literal(lowering: auto, object: *ObjectBuilder, property: PropId, captures_mod: auto) {
    lower_property_definition(lowering, object, null, property, captures_mod);
}

pub fn lower_property_definition(lowering: auto, object: *ObjectBuilder, dictionary: Dictionary?, property: PropId, captures_mod: auto) {
    const hir = lowering.file.hir;
    const prop = hir.propAt(property);
    const key = hir.runtime_property_key(property);
    lowering.set_position(prop.pos);
    switch (prop.kind) {
        .Spread => lower_spread(lowering, object, dictionary, prop.value, prop.pos, captures_mod),
        .Init => {
            if (hir.is_proto_setter(&prop)) {
                const prototype = lowering.lower_expression(prop.value);
                lowering.set_position(prop.pos);
                builder_mod.set_prototype(lowering, object, prototype);
                return;
            }
            const name_opt = try_lower_property_name(lowering, key);
            if (name_opt == null) {
                lowering.lower_taken_value_for_effect(prop.value);
                return;
            }
            const name = name_opt.?;
            const given = lowering.name_under_property(&prop, key, name);
            const raw_value = lowering.lower_named_evaluation(prop.value, given);
            lowering.set_position(prop.pos);
            const value = convert_dictionary_member(lowering, dictionary, key, raw_value, prop.value);
            lowering.add_property(object, name, value, prop.value);
        }
        .Shorthand => {
            const name_opt = try_lower_property_name(lowering, key);
            if (name_opt == null) {
                lowering.lower_taken_value_for_effect(prop.value);
                return;
            }
            const name = name_opt.?;
            const given = lowering.name_under_property(&prop, key, name);
            const raw_value = lowering.lower_named_evaluation(prop.value, given);
            lowering.set_position(prop.pos);
            const value = convert_dictionary_member(lowering, dictionary, key, raw_value, prop.value);
            lowering.add_property(object, name, value, prop.value);
        }
        .Method => {
            const name_opt = try_lower_property_name(lowering, key);
            if (name_opt == null) return;
            const name = name_opt.?;
            lowering.set_position(prop.pos);
            const function = get_method_function(hir, &prop);
            const function_key = lowering.file.scopes.function_key(.{ .Function = function });
            const captures_home = captures_mod.captures_home_object(lowering.file, function_key);
            const home: ValueId? = if (captures_home) lowering.open_head(object) else null;
            const given = lowering.name_under_property(&prop, key, name);
            const raw_closure = lowering.create_named_closure(function, given, home);
            const closure = convert_dictionary_member(lowering, dictionary, key, raw_closure, prop.value);
            lowering.add_property(object, name, closure, prop.value);
        }
        .Getter, .Setter => {
            const name_opt = try_lower_property_name(lowering, key);
            if (name_opt == null) return;
            const name = name_opt.?;
            lowering.set_position(prop.pos);
            lowering.define_waiting_elements(object);
            const head = lowering.open_head(object);
            const function = get_method_function(hir, &prop);
            const given = lowering.name_under_property(&prop, key, name);
            const closure = lowering.lower_method(function, given, head);
            const operands = name.key_operands();
            if (constant_key := operands.constant_key) lowering.file.fragment.note_write(constant_key);
            if (prop.kind == .Getter) {
                lowering.builder.define_getter(head, closure, operands.computed_key, operands.constant_key);
            } else {
                lowering.builder.define_setter(head, closure, operands.computed_key, operands.constant_key);
            }
        }
    }
}

fn try_lower_property_name(lowering: auto, key: auto): PropertyName? {
    switch (key) {
        .Name, .Computed => return lowering.lower_property_name(key),
        .Private, .None => return null,
    }
}

fn get_method_function(hir: auto, prop: auto): FnId {
    switch (hir.exprAt(prop.value).kind) {
        .Fn function => return function,
        else => unreachable,
    }
}

pub fn is_born_level_by_level(allocator: std.mem.Allocator, lowering: auto, literal_raw: ExprId): bool! {
    if (lowering.is_module_body() && !lowering.stands_in_loop()) return false;
    const hir = lowering.file.hir;
    const literal = hir.skip_type_assertions(literal_raw);
    if (only_arg := lowering.only_argument_of_construction) {
        if (only_arg == literal) return false;
    }
    if (!lowering.lists_inside_literals.contains(literal)) {
        if (is_laid_out_in_line_by_the_walk(allocator, hir, literal)?) lowering.lists_inside_literals.put(literal, .None)?;
    }
    let pending = std.array_list.Managed(StepEntry).init(allocator);
    defer pending.deinit();
    pending.append(StepEntry{ expr: literal, step: .Enter })?;
    let inside = std.array_list.Managed(ExprId).init(allocator);
    defer inside.deinit();
    while (pending.items.len > 0) {
        const entry = pending.pop().?;
        if (lowering.lists_inside_literals.contains(entry.expr)) continue;
        inside.clearRetainingCapacity();
        collect_literals_inside(hir, entry.expr, &inside)?;
        if (entry.step == .Enter && inside.items.len > 0) {
            pending.append(StepEntry{ expr: entry.expr, step: .Leave })?;
            for (inner of inside.items) {
                pending.append(StepEntry{ expr: inner, step: .Enter })?;
            }
            continue;
        }
        let is_filled_list = false;
        switch (hir.exprAt(entry.expr).kind) {
            .Array items => is_filled_list = (items.len != 0),
            else => {}
        }
        let any_non_none = false;
        for (inner of inside.items) {
            if (state := lowering.lists_inside_literals.get(inner)) {
                if (state != .None) {
                    any_non_none = true;
                    break;
                }
            }
        }
        const lists: ListsInside = if (any_non_none)
            .Some
        else if (inside.items.len == 0 && is_filled_list)
            .IsListOfLeaves
        else
            .None;
        lowering.lists_inside_literals.put(entry.expr, lists)?;
    }
    if (final_state := lowering.lists_inside_literals.get(literal)) return final_state == .Some;
    return false;
}

fn is_laid_out_in_line_by_the_walk(allocator: std.mem.Allocator, hir: auto, literal: ExprId): bool! {
    const MOST_NODES_OF_EXPANDED_DATA: usize = 16;
    let number_of_nodes: usize = 1;
    let pending = std.array_list.Managed(ExprId).init(allocator);
    defer pending.deinit();
    pending.append(literal)?;
    let inner_buf = std.array_list.Managed(ExprId).init(allocator);
    defer inner_buf.deinit();
    while (pending.items.len > 0) {
        const list = pending.pop().?;
        switch (hir.exprAt(list).kind) {
            .Array items => {
                number_of_nodes += items.len;
                if (number_of_nodes > MOST_NODES_OF_EXPANDED_DATA) return false;
                inner_buf.clearRetainingCapacity();
                collect_literals_inside(hir, list, &inner_buf)?;
                for (child_lit of inner_buf.items) {
                    pending.append(child_lit)?;
                }
            }
            else => return false,
        }
    }
    return true;
}

fn collect_literals_inside(hir: auto, literal: ExprId, out: *std.array_list.Managed(ExprId))! {
    switch (hir.exprAt(literal).kind) {
        .Array items => {
            for (expr of hir.ids(items)) {
                const skipped = hir.skip_type_assertions(expr);
                if (is_literal(hir, skipped)) out.append(skipped)?;
            }
        }
        .Object properties => {
            let idx: u32 = 0;
            while (idx < properties.len) : (idx += 1) {
                const val = hir.propAt(properties.at(idx)).value;
                const skipped = hir.skip_type_assertions(val);
                if (is_literal(hir, skipped)) out.append(skipped)?;
            }
        }
        else => {}
    }
}

fn is_literal(hir: auto, expression: ExprId): bool {
    const skipped = hir.skip_type_assertions(expression);
    switch (hir.exprAt(skipped).kind) {
        .Array, .Object => return true,
        else => return false,
    }
}

fn find_signature(signatures: []const IndexSignature, key: IndexKey): IndexSignature? {
    for (signature of signatures) {
        if (signature.key == key) return signature;
    }
    return null;
}

pub fn is_empty_without_prototype(hir: auto, literal: ExprId): bool {
    const props = switch (hir.exprAt(literal).kind) {
        .Object p => p,
        else => return false,
    };
    if (props.len != 1) return false;
    const prop = hir.propAt(props.at(0));
    if (prop.kind != .Init || !hir.is_proto_setter(&prop)) return false;
    const skipped = hir.skip_type_assertions(prop.value);
    return hir.exprAt(skipped).kind == .Null;
}

pub fn lower_object_literal(
    allocator: std.mem.Allocator,
    lowering: auto,
    literal: ExprId,
    props: auto,
    known_prototype: Atom,
    captures_mod: auto,
    object_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    if (is_empty_without_prototype(hir, literal)) {
        lowering.set_position(hir.exprAt(literal).pos);
        if (made := lowering.lower_literal_below_null_for_maker(literal)) return made;
        const null_val = lowering.builder.null_val();
        const null_args: [1]ValueId = [null_val];
        return lowering.emit_builtin_call(.ObjectCreate, null_args[0..1]);
    }
    if (made := lowering.try_lower_literal_with_prototype(literal)) return made;
    if (lowering.file.decisions().is_data_literal(literal)) {
        const level_by_level = is_born_level_by_level(allocator, lowering, literal)?;
        if (!level_by_level) {
            const built = is_built_by_code(allocator, lowering.file, literal, known_prototype)?;
            if (!built) return lowering.lower_decided_data(literal);
        }
    }
    const is_prototype_object = is_stored_as_prototype_object(
        allocator,
        lowering.file,
        literal,
        known_prototype,
    )?;
    const is_copy = if (is_prototype_object) false else begins_as_copy(allocator, lowering.file, literal)?;
    const dictionary: Dictionary? = if (is_copy) null else find_dictionary(lowering.file, literal);
    let prop_index: u32 = 0;
    let object = blk: {
        if (found := dictionary) {
            if (has_only_named_values(hir, literal, true) && !is_map_of_descriptors(lowering.file, literal)) {
                const layout = lowering.file.literal_layout(literal);
                lowering.file.fragment.note_literal_under_dictionary_type(layout);
                let obj = lowering.begin_object(layout);
                lowering.open_head(&obj);
                break :blk obj;
            }
            if (is_keyed_by_symbols_alone(lowering.file, found.ty) || has_only_computed_values(hir, literal)) {
                const layout = lowering.file.literal_layout(literal);
                break :blk lowering.begin_object(layout);
            }
            break :blk lowering.begin_dictionary();
        }
        if (is_prototype_object) break :blk lowering.begin_dictionary();
        if (is_copy) {
            std.debug.assert(props.len > 0);
            const first = hir.propAt(props.at(0));
            prop_index = 1;
            lowering.set_position(first.pos);
            const source = lowering.lower_expression(first.value);
            lowering.set_position(hir.exprAt(literal).pos);
            break :blk lowering.begin_copy(source);
        }
        const layout = lowering.file.literal_layout(literal);
        let obj = lowering.begin_object(layout);
        if (lowering.file.is_opened_at_once(literal)) lowering.open_head(&obj);
        break :blk obj;
    };
    while (prop_index < props.len) : (prop_index += 1) {
        lower_property_definition(lowering, &object, dictionary, props.at(prop_index), captures_mod);
    }
    lowering.set_position(hir.exprAt(literal).pos);
    const made = object_mod.finish_object(lowering, move object);
    if (variable := lowering.file.variable_of_prototype_literal(literal)) return lowering.emit_prototype_of_maker(variable, made);
    return made;
}

pub fn ends_in_literal_of_plain_members(file: auto, source: ExprId): bool {
    const hir = file.hir;
    if (file.is_statically_resolved(source) || file.is_simplified(source)) return false;
    const decs = file.decisions();
    switch (hir.exprAt(source).kind) {
        .Object => return has_only_named_values(hir, source, false),
        .Binary bin => {
            if (bin.op != .And) return false;
            return !decs.is_dead_expr(bin.right) && ends_in_literal_of_plain_members(file, bin.right);
        }
        .Cond cond => {
            const branches = hir.branches(cond.branches);
            if (decs.is_dead_expr(branches.yes) || decs.is_dead_expr(branches.no)) return false;
            return ends_in_literal_of_plain_members(file, branches.yes)
                || ends_in_literal_of_plain_members(file, branches.no);
        }
        else => return false,
    }
}
