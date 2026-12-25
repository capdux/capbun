// Source: bun-v1.5.0 src/aot/builtins/resolve/evaluated_text.rs | Eco: decouple

import resolver_mod from "./resolver.cp";
import resolve_mod from "../resolve.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const Resolver = resolver_mod.Resolver;
pub const EvaluatedText = resolve_mod.EvaluatedText;
pub const EvaluatedTextForm = resolve_mod.EvaluatedTextForm;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const Atom = names_mod.Atom;
pub const CallId = resolve_mod.CallId;
pub const ExprId = resolve_mod.ExprId;

fn evaluated_text_form(id: BuiltinId): EvaluatedTextForm? {
    std.debug.assert(
        table.has_flag(BuiltinId.Function, BuiltinFlags.EVALUATES_TEXT) &&
        table.has_flag(BuiltinId.Eval, BuiltinFlags.EVALUATES_TEXT),
    );
    return switch (id) {
        .Function => .FunctionBody,
        .Eval => .Script,
        else => null,
    };
}

pub fn constant_text(r: *const Resolver, argument: ExprId): Atom? {
    const input = r.input;
    const cval: resolve_mod.Constant = switch (input.decisions.constant(input.hir, argument)) {
        .Constant val => val,
        .ConstantOutsideDeadZone val => val,
        .Unknown => return null,
    };
    return switch (cval) {
        .String text => text,
        else => null,
    };
}

fn constant_texts(
    r: *const Resolver,
    allocator: std.mem.Allocator,
    form: EvaluatedTextForm,
    call: CallId,
): (std.array_list.Managed(Atom)?)! {
    const args = r.input.hir.ids(r.input.hir.written_args(call));
    let out = std.array_list.Managed(Atom).init(allocator);
    errdefer out.deinit();
    switch (form) {
        .FunctionBody => {
            for (argument of args) {
                if (text := constant_text(r, argument)) out.append(text)?
                else { out.deinit(); return null; }
            }
            return out;
        },
        .Script => {
            if (args.len > 0) {
                if (text := constant_text(r, args[0])) { out.append(text)?; return out; }
            }
            out.deinit();
            return null;
        },
    }
}

fn find_evaluated_text(r: *const Resolver, expr: ExprId): (EvaluatedText?)! {
    const input = r.input;
    switch (r.state(expr)) {
        .NotEvaluated => return null,
        .Unvisited, .InProgress, .Unresolved, .Builtin, .Held, .DynamicGlobal, .Intrinsic => {},
    }
    let call: CallId = undefined;
    let invocation: resolve_mod.SignatureKind = undefined;
    switch (input.hir.expr(expr).kind) {
        .Call c => { call = c; invocation = .Call; },
        .New c => { call = c; invocation = .Construct; },
        else => return null,
    }
    const callee_opt = r.value_of(input.hir.call(call).callee);
    if (callee_opt == null) return null;
    const form_opt = evaluated_text_form(callee_opt.?.path.id);
    if (form_opt == null) return null;
    const is_direct_eval = input.bound.eval_scope(expr) != null || input.hir.is_settled_eval(call);
    if (is_direct_eval || (form_opt.? == .Script && invocation == .Construct)) return null;
    const texts_opt = constant_texts(r, r.allocator, form_opt.?, call)?;
    if (texts_opt == null) return null;
    return EvaluatedText{ call: expr, form: form_opt.?, callee: callee_opt.?.path, texts: texts_opt.? };
}

pub fn collect_evaluated_texts(r: *Resolver)! {
    for (call of r.evaluated_calls()) {
        if (ev := find_evaluated_text(r, call)?) r.output.evaluated_texts.append(ev)?;
    }
}
