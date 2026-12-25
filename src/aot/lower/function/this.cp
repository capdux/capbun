// Source: bun-v1.5.0 src/aot/lower/function/this.rs | Eco: decouple

pub const FnId = u32;
pub const ScopeId = u32;
pub const ValueId = u32;

pub enum HomeObjectKind: u8 {
    Object,
    Class,
}

pub struct HomeObjectResult {
    kind: HomeObjectKind,
    value: ValueId,
}

pub struct FunctionOwner {
    scope: ScopeId,
    func_id: FnId,
}

pub union(enum) LexicalOwner {
    Generated: void,
    File: ScopeId,
    Function: FunctionOwner,
    FieldInitializer: ScopeId,
}

pub fn is_code_of_constructor(file: auto, scope_id: ScopeId): bool {
    const member = switch (file.bound.scopes[scope_id.idx()].kind) {
        .FieldInitializer m => m,
        else => return false,
    };
    const cls_opt = file.bound.member_class(member);
    if (cls_opt == null) return false;
    const plan = file.class_plan(cls_opt.?);
    for (elem of plan.injected_elements) {
        switch (elem) {
            .AssignedField m => {
                if (m == member) return true;
            }
            else => {}
        }
    }
    return false;
}

pub fn find_scope_of_evaluating_constructor(file: auto, scope_id: ScopeId): ScopeId? {
    const ctor = file.bound.constructor_of_field_value(file.hir, scope_id) ?? return null;
    if (is_code_of_constructor(file, scope_id)) {
        return file.bound.fns[ctor.idx()].scope;
    }
    return null;
}

fn find_lexical_owner(lowering: auto): LexicalOwner {
    const innermost = lowering.innermost_scope();
    if (innermost.is_none()) {
        return LexicalOwner{ Generated: undefined };
    }
    const owner = lowering.file.scopes.lexical_owner(innermost);
    switch (lowering.file.bound.scopes[owner.idx()].kind) {
        .File => return LexicalOwner{ File: owner },
        .Fn func_id => return LexicalOwner{ Function: FunctionOwner{ scope: owner, func_id: func_id } },
        .FieldInitializer => return LexicalOwner{ FieldInitializer: owner },
        else => {
            std.debug.assert(false);
            return LexicalOwner{ Generated: undefined };
        }
    }
}

pub fn get_entry_this(lowering: auto): ValueId {
    if (bound_this := lowering.scopes.entry_this) {
        return bound_this;
    }
    if (builder_this := lowering.builder.this_value()) {
        return builder_this;
    }
    return lowering.builder.undefined_val();
}

fn is_in_value_of_field(lowering: auto): bool {
    const scopes = lowering.file.bound.scopes;
    let cur: ScopeId? = lowering.innermost_scope().some();
    while (scope_id := cur) {
        switch (scopes[scope_id.idx()].kind) {
            .FieldInitializer => return true,
            else => {}
        }
        cur = scopes[scope_id.idx()].parent.some();
    }
    return false;
}

pub fn lower_this_expression(lowering: auto, hir_mod: auto, fmt_mod: auto): ValueId {
    switch (find_lexical_owner(lowering)) {
        .File => {
            if (lowering.file.compiled.analysis.has_esm_syntax
                && !is_in_value_of_field(lowering)
                && hir_mod.find_transpiled_mark(lowering.file.hir.text) == null)
            {
                return lowering.builder.undefined_val();
            }
            return get_this(lowering, fmt_mod);
        }
        else => return get_this(lowering, fmt_mod),
    }
}

fn judges_say_that_this_is_read(lowering: auto, fmt_mod: auto): bool {
    const func_id = switch (find_lexical_owner(lowering)) {
        .Function info => info.func_id,
        else => return true,
    };
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const kind = hir.runtime_function_kind(func_id);
    if (kind != .Decl && kind != .Expr) return true;
    if (bound.fns[func_id.idx()].contains_this) return true;
    if (bound.function_flags(func_id).contains(.HAS_DIRECT_EVAL)) return true;
    return fmt_mod.evaluates_own_this(hir, func_id, lowering.file.compiled.analysis.jsx_takes_this());
}

pub fn get_this(lowering: auto, fmt_mod: auto): ValueId {
    std.debug.assert(judges_say_that_this_is_read(lowering, fmt_mod));
    std.debug.assert(lowering.birth == null);
    switch (find_lexical_owner(lowering)) {
        .Generated => return get_entry_this(lowering),
        .File scope_id => {
            if (lowering.file.inputs.modules.kind(lowering.file.file) == .CommonJs) {
                return lowering.get_slot(scope_id, .This);
            }
            return lowering.builder.undefined_val();
        }
        .Function info => return get_this_of(lowering, info.scope),
        .FieldInitializer scope_id => return get_this_of(lowering, scope_id),
    }
}

fn get_this_of(lowering: auto, owner: ScopeId): ValueId {
    switch (lowering.file.bound.scopes[owner.idx()].kind) {
        .Fn func_id => {
            if (lowering.file.is_derived_constructor(func_id)) {
                return get_derived_constructor_this(lowering, owner);
            }
            return lowering.get_slot(owner, .This);
        }
        else => return lowering.get_slot(owner, .This),
    }
}

pub fn get_captured_this(lowering: auto, owner: ScopeId, fmt_mod: auto): ValueId {
    if (lowering.innermost_scope().is_none()) {
        return get_this(lowering, fmt_mod);
    }
    return get_this_of(lowering, owner);
}

pub fn is_this_of_module(lowering: auto): bool {
    switch (find_lexical_owner(lowering)) {
        .File => return true,
        else => return false,
    }
}

pub fn is_this_of_derived_constructor(lowering: auto): bool {
    switch (find_lexical_owner(lowering)) {
        .Function info => return lowering.file.is_derived_constructor(info.func_id),
        else => return false,
    }
}

fn contains_value(list: []const ValueId, needle: ValueId): bool {
    for (item of list) {
        if (item == needle) return true;
    }
    return false;
}

fn get_derived_constructor_this(lowering: auto, owner: ScopeId): ValueId {
    const val = lowering.get_slot(owner, .This);
    if (contains_value(lowering.scopes.initialized_this.items, val)) {
        return val;
    }
    const split = lowering.split_on_absent(val);
    lowering.builder.switch_to(split.taken);
    lowering.emit_throw_runtime_error(.UninitializedThis, null);
    lowering.builder.switch_to(split.not_taken);
    if (local := lowering.scopes.find_slot_local(owner, .This)) {
        lowering.builder.write_variable(local.variable, split.not_taken_value);
        lowering.scopes.initialized_this.append(split.not_taken_value) catch unreachable;
    }
    return split.not_taken_value;
}

pub fn bind_this(lowering: auto, value: ValueId) {
    const owner: ScopeId = switch (find_lexical_owner(lowering)) {
        .File scope_id => scope_id,
        .Function info => info.scope,
        .FieldInitializer scope_id => scope_id,
        .Generated => {
            lowering.scopes.entry_this = value;
            return;
        }
    };
    const old = lowering.get_slot(owner, .This);
    if (!lowering.builder.is_absent(old)) {
        const split = lowering.split_on_absent(old);
        lowering.builder.switch_to(split.not_taken);
        lowering.emit_throw_runtime_error(.ThisAlreadyBound, null);
        lowering.builder.switch_to(split.taken);
    }
    lowering.set_slot(owner, .This, value);
    lowering.scopes.initialized_this.append(value) catch unreachable;
}

pub fn get_new_target(lowering: auto): ValueId {
    switch (find_lexical_owner(lowering)) {
        .Function info => {
            switch (lowering.file.hir.runtime_function_kind(info.func_id)) {
                .Decl, .Expr, .Constructor => return lowering.get_slot(info.scope, .NewTarget),
                else => return lowering.builder.undefined_val(),
            }
        }
        .FieldInitializer scope_id => {
            if (is_code_of_constructor(lowering.file, scope_id)) {
                return lowering.get_slot(scope_id, .NewTarget);
            }
            return lowering.builder.undefined_val();
        }
        .Generated, .File => return lowering.builder.undefined_val(),
    }
}

pub fn get_home_object(lowering: auto): HomeObjectResult {
    switch (find_lexical_owner(lowering)) {
        .Function info => {
            switch (lowering.file.bound.fns[info.func_id.idx()].owner) {
                .Expr => {
                    const home = switch (lowering.file.hir.fnAt(info.func_id).kind) {
                        .Method, .Getter, .Setter => lowering.get_slot(info.scope, .HomeObject),
                        else => lowering.builder.undefined_val(),
                    };
                    return HomeObjectResult{ kind: .Object, value: home };
                }
                .Member => return lowering.get_class_home(),
                .None, .Stmt, .Type => {
                    return HomeObjectResult{ kind: .Object, value: lowering.builder.undefined_val() };
                }
            }
        }
        .FieldInitializer => return lowering.get_class_home(),
        .Generated, .File => {
            return HomeObjectResult{ kind: .Object, value: lowering.builder.undefined_val() };
        }
    }
}
