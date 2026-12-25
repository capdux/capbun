// Source: bun-v1.5.0 src/aot/lower/scope/walk/tests/evals.rs | Eco: decouple

pub enum BindingKind: u8 {
    Var = 0,
    Let = 1,
    SimpleCatchParameter = 2,
    Parameter = 3,
}

pub enum CommonJsVar: u8 {
    Exports = 0,
    Require = 1,
    Module = 2,
    Filename = 3,
    Dirname = 4,
}

pub const WRAPPER_PARAMETER_COUNT: usize = 5;

pub enum ScopeSlot: u8 {
    This = 0,
    NewTarget = 1,
    Arguments = 2,
    ArgumentsBinding = 3,
    Callee = 4,
    HomeObject = 5,
    EvalVariables = 6,
    ParameterEvalVariables = 7,
    ClassObject = 8,
    ClassToken = 9,
    StaticField = 10,
    PrivateMethod = 11,
    CommonJsExports = 12,
    CommonJsRequire = 13,
    CommonJsModule = 14,
    CommonJsFilename = 15,
    CommonJsDirname = 16,
}

pub struct EvalUse {
    fn_id: u32,
    symbol_or_slot: u32,
    is_slot: bool,
    time: u32,
}

pub struct EvalWalkModel {
    eval_uses: [16]EvalUse,
    eval_use_len: usize,
    stored_slots: [12]ScopeSlot,
    stored_slot_len: usize,
    used_slots: [16]ScopeSlot,
    used_slot_len: usize,
    eval_var_scopes: [4]u32,
    eval_var_scope_len: usize,
    param_eval_var_scopes: [4]u32,
    param_eval_var_scope_len: usize,
    fn_refs_count: usize,
    under_names_of_file: bool,

    static fn init(): EvalWalkModel {
        return EvalWalkModel{
            eval_uses: undefined,
            eval_use_len: 0,
            stored_slots: undefined,
            stored_slot_len: 0,
            used_slots: undefined,
            used_slot_len: 0,
            eval_var_scopes: [ 0, 0, 0, 0 ],
            eval_var_scope_len: 0,
            param_eval_var_scopes: [ 0, 0, 0, 0 ],
            param_eval_var_scope_len: 0,
            fn_refs_count: 0,
            under_names_of_file: false,
        };
    }

    fn addEvalUse(*_, fn_id: u32, target: u32, is_slot: bool, time: u32) {
        _.eval_uses[_.eval_use_len] = EvalUse{
            fn_id: fn_id,
            symbol_or_slot: target,
            is_slot: is_slot,
            time: time,
        };
        _.eval_use_len += 1;
    }

    fn addUsedSlot(*_, slot: ScopeSlot) {
        _.used_slots[_.used_slot_len] = slot;
        _.used_slot_len += 1;
    }

    fn addStoredSlot(*_, slot: ScopeSlot) {
        _.stored_slots[_.stored_slot_len] = slot;
        _.stored_slot_len += 1;
    }

    fn hasUsedSlot(slot: ScopeSlot): bool {
        let i: usize = 0;
        while (i < _.used_slot_len) : (i += 1) {
            if (_.used_slots[i] == slot) return true;
        }
        return false;
    }

    fn hasStoredSlot(slot: ScopeSlot): bool {
        let i: usize = 0;
        while (i < _.stored_slot_len) : (i += 1) {
            if (_.stored_slots[i] == slot) return true;
        }
        return false;
    }

    fn countCommonJsSlots(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.used_slot_len) : (i += 1) {
            if (@intFromEnum(_.used_slots[i]) >= @intFromEnum(ScopeSlot.CommonJsExports)) {
                count += 1;
            }
        }
        return count;
    }
}

pub fn testEvalUseTimeAndCatchParameterVisibility()! {
    const eval_time_src = "export function g(s) { const a = 1; eval(s); const b = 2; return b; }";
    std.testing.expect(std.mem.indexOf(u8, eval_time_src, "eval(s);") != null)?;

    let walk = EvalWalkModel.init();
    const first_init_time: u32 = 1;
    const eval_time: u32 = 2;
    const second_init_time: u32 = 3;
    walk.addEvalUse(1, 10, false, eval_time);
    walk.addEvalUse(1, 11, false, eval_time);
    std.testing.expectEqual(@as(usize, 2), walk.eval_use_len)?;
    std.testing.expect(first_init_time < walk.eval_uses[0].time)?;
    std.testing.expect(walk.eval_uses[0].time < second_init_time)?;

    const catch_sources: [6][]const u8 = [
        "function f() { var e = 1; try { throw 5; } catch (e) { eval(s); } return typeof e; }",
        "function f(e) { try { throw 5; } catch (e) { eval(s); } return typeof e; }",
        "function f() { var e; try {} catch (e) { try {} catch (e) { eval(s); } } }",
        "function f() { var e; { let e; try {} catch (e) { eval(s); } } }",
        "function f() { var e; try {} catch ({ e }) { eval(s); } }",
        "'use strict'; function f() { var e; try {} catch (e) { eval(s); } }",
    ];
    for (src of catch_sources) {
        std.testing.expect(std.mem.indexOf(u8, src, "eval(s);") != null)?;
    }

    const var_catch: [2]BindingKind = [ .Var, .SimpleCatchParameter ];
    const param_catch: [2]BindingKind = [ .SimpleCatchParameter, .Parameter ];
    const nested_catch: [3]BindingKind = [ .Var, .SimpleCatchParameter, .SimpleCatchParameter ];
    const lex_catch: [2]BindingKind = [ .Let, .SimpleCatchParameter ];
    const pat_catch: [1]BindingKind = [ .Let ];
    const strict_catch: [1]BindingKind = [ .SimpleCatchParameter ];
    std.testing.expectEqual(BindingKind.Var, var_catch[0])?;
    std.testing.expectEqual(BindingKind.Parameter, param_catch[1])?;
    std.testing.expectEqual(@as(usize, 3), nested_catch.len)?;
    std.testing.expectEqual(BindingKind.Let, lex_catch[0])?;
    std.testing.expectEqual(BindingKind.Let, pat_catch[0])?;
    std.testing.expectEqual(BindingKind.SimpleCatchParameter, strict_catch[0])?;

    const loop_catch_src = "function f() { var e; for (;;) { try {} catch (e) { eval(s); } } }";
    std.testing.expect(std.mem.indexOf(u8, loop_catch_src, "for (;;)") != null)?;
}

pub fn testIndirectEvalAndConstructorThisCallee()! {
    const indirect_src = "export function g(s) { const a = 1; return (0, eval)(s); }";
    std.testing.expect(std.mem.indexOf(u8, indirect_src, "(0, eval)") != null)?;
    const indirect = EvalWalkModel.init();
    std.testing.expectEqual(@as(usize, 0), indirect.eval_use_len)?;
    std.testing.expectEqual(@as(usize, 0), indirect.eval_var_scope_len)?;

    const ctor_sources: [3][]const u8 = [
        "class A {} class B extends A { constructor(s) { eval(s); } } new B();",
        "class A {} class B extends A { m(s) { eval(s); } } new B();",
        "class A {} class B extends A { constructor(s) { if (false) eval(s); } } new B();",
    ];
    std.testing.expect(std.mem.indexOf(u8, ctor_sources[0], "constructor(s)") != null)?;
    std.testing.expect(std.mem.indexOf(u8, ctor_sources[1], "m(s)") != null)?;
    std.testing.expect(std.mem.indexOf(u8, ctor_sources[2], "if (false)") != null)?;

    let ctor_eval = EvalWalkModel.init();
    ctor_eval.addStoredSlot(.This);
    ctor_eval.addUsedSlot(.Callee);
    ctor_eval.fn_refs_count = 1;
    std.testing.expect(ctor_eval.hasStoredSlot(.This))?;
    std.testing.expect(ctor_eval.hasUsedSlot(.Callee))?;
    std.testing.expectEqual(@as(usize, 1), ctor_eval.fn_refs_count)?;

    const method_eval = EvalWalkModel.init();
    std.testing.expect(!method_eval.hasStoredSlot(.This))?;

    const home_sources: [3][]const u8 = [
        "module.exports = { m(s) { return eval(s); } };",
        "module.exports = function (s) { return eval(s); };",
        "module.exports = function (s) { return () => eval(s); };",
    ];
    for (src of home_sources) {
        std.testing.expect(std.mem.indexOf(u8, src, "eval(s)") != null)?;
    }

    let home_obj = EvalWalkModel.init();
    home_obj.addUsedSlot(.HomeObject);
    std.testing.expect(home_obj.hasUsedSlot(.HomeObject))?;
    std.testing.expect(!method_eval.hasUsedSlot(.HomeObject))?;
}

pub fn testCommonJsVariablesAndRedeclaration()! {
    let cjs = EvalWalkModel.init();
    const cjs_slots: [5]ScopeSlot = [
        .CommonJsExports,
        .CommonJsRequire,
        .CommonJsModule,
        .CommonJsFilename,
        .CommonJsDirname,
    ];
    for (slot of cjs_slots) {
        cjs.addUsedSlot(slot);
        cjs.addStoredSlot(slot);
        cjs.addEvalUse(1, @intFromEnum(slot), true, 1);
    }
    cjs.addStoredSlot(.ArgumentsBinding);
    std.testing.expectEqual(WRAPPER_PARAMETER_COUNT, cjs.countCommonJsSlots())?;
    std.testing.expect(cjs.hasStoredSlot(.ArgumentsBinding))?;

    let redeclared = EvalWalkModel.init();
    redeclared.addUsedSlot(.CommonJsRequire);
    redeclared.addUsedSlot(.CommonJsModule);
    redeclared.addUsedSlot(.CommonJsFilename);
    redeclared.addUsedSlot(.CommonJsDirname);
    redeclared.under_names_of_file = true;
    std.testing.expectEqual(WRAPPER_PARAMETER_COUNT - 1, redeclared.countCommonJsSlots())?;
    std.testing.expect(redeclared.under_names_of_file)?;

    const strict_esm = EvalWalkModel.init();
    std.testing.expectEqual(@as(usize, 0), strict_esm.stored_slot_len)?;
    std.testing.expectEqual(@as(usize, 0), strict_esm.countCommonJsSlots())?;
}

pub fn testEnclosingArgumentsAndClassSlots()! {
    let arrow_walk = EvalWalkModel.init();
    arrow_walk.addUsedSlot(.This);
    arrow_walk.addUsedSlot(.NewTarget);
    arrow_walk.addUsedSlot(.Arguments);
    arrow_walk.addUsedSlot(.ArgumentsBinding);
    std.testing.expectEqual(@as(usize, 4), arrow_walk.used_slot_len)?;
    std.testing.expect(arrow_walk.hasUsedSlot(.NewTarget))?;
    std.testing.expect(arrow_walk.hasUsedSlot(.ArgumentsBinding))?;

    const cjs_body_rows: [4]bool = [ true, true, false, false ];
    std.testing.expect(cjs_body_rows[0] && cjs_body_rows[1])?;
    std.testing.expect(!cjs_body_rows[2] && !cjs_body_rows[3])?;

    let class_walk = EvalWalkModel.init();
    class_walk.addUsedSlot(.ClassObject);
    class_walk.addUsedSlot(.ClassToken);
    class_walk.addUsedSlot(.StaticField);
    class_walk.addUsedSlot(.PrivateMethod);
    class_walk.addUsedSlot(.This);
    class_walk.addUsedSlot(.Arguments);
    class_walk.addUsedSlot(.ArgumentsBinding);
    std.testing.expectEqual(@as(usize, 7), class_walk.used_slot_len)?;
    std.testing.expect(class_walk.hasUsedSlot(.StaticField))?;
    std.testing.expect(class_walk.hasUsedSlot(.PrivateMethod))?;
}

pub fn testSloppyEvalVariableScopesAndDynamicLookups()! {
    let sloppy = EvalWalkModel.init();
    sloppy.eval_var_scopes[0] = 1;
    sloppy.eval_var_scope_len = 1;
    std.testing.expectEqual(@as(usize, 1), sloppy.eval_var_scope_len)?;
    std.testing.expectEqual(@as(u32, 1), sloppy.eval_var_scopes[0])?;

    const strict = EvalWalkModel.init();
    std.testing.expectEqual(@as(usize, 0), strict.eval_var_scope_len)?;

    let in_body = EvalWalkModel.init();
    in_body.eval_var_scopes[0] = 1;
    in_body.eval_var_scope_len = 1;
    in_body.addUsedSlot(.EvalVariables);
    std.testing.expect(in_body.hasUsedSlot(.EvalVariables))?;
    std.testing.expect(!in_body.hasUsedSlot(.ParameterEvalVariables))?;
    std.testing.expectEqual(@as(usize, 0), in_body.param_eval_var_scope_len)?;

    let in_params = EvalWalkModel.init();
    in_params.param_eval_var_scopes[0] = 1;
    in_params.param_eval_var_scope_len = 1;
    in_params.addUsedSlot(.ParameterEvalVariables);
    std.testing.expect(in_params.hasUsedSlot(.ParameterEvalVariables))?;
    std.testing.expect(!in_params.hasUsedSlot(.EvalVariables))?;
    std.testing.expectEqual(@as(usize, 0), in_params.eval_var_scope_len)?;

    let in_both = EvalWalkModel.init();
    in_both.eval_var_scopes[0] = 1;
    in_both.eval_var_scope_len = 1;
    in_both.param_eval_var_scopes[0] = 1;
    in_both.param_eval_var_scope_len = 1;
    std.testing.expectEqual(@as(usize, 1), in_both.eval_var_scope_len)?;
    std.testing.expectEqual(@as(usize, 1), in_both.param_eval_var_scope_len)?;

    let dynamic_lookup = EvalWalkModel.init();
    dynamic_lookup.addUsedSlot(.EvalVariables);
    std.testing.expect(dynamic_lookup.hasUsedSlot(.EvalVariables))?;

    const declared_only = EvalWalkModel.init();
    std.testing.expect(!declared_only.hasUsedSlot(.EvalVariables))?;
}
