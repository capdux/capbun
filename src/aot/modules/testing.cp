// Source: bun-v1.5.0 src/aot/modules/testing.rs | Eco: decouple

pub const PROJECT_ROOT: []const u8 = "/project/";

pub enum ModuleKind: u8 {
    SourceText,
    CommonJs,
    RuntimeSource,

    fn name(): []const u8 {
        if (_ == .SourceText) return "SourceText";
        if (_ == .CommonJs) return "CommonJs";
        return "RuntimeSource";
    }
}

pub enum ExportRule: u8 {
    None,
    CommonJs,
    RuntimeModule,

    fn name(): []const u8 {
        if (_ == .None) return "None";
        if (_ == .CommonJs) return "CommonJs";
        return "RuntimeModule";
    }
}

pub enum RequireResult: u8 {
    Namespace,
    ModuleExports,
    DefaultExport,

    fn name(): []const u8 {
        if (_ == .Namespace) return "Namespace";
        if (_ == .ModuleExports) return "ModuleExports";
        return "DefaultExport";
    }
}

pub enum ModuleRequestKind: u8 { Import, Require }
pub enum ImportPhase: u8 { Evaluation, Defer }

pub enum RuntimeModule: u8 {
    NodeFs,
    NodePath,

    fn name(): []const u8 {
        if (_ == .NodeFs) return "NodeFs";
        return "NodePath";
    }
}

pub enum ModuleRefTag: u8 { File, Inner, Facade, Check, Runtime, External }

pub struct ModuleRef {
    tag: ModuleRefTag,
    path: []const u8,
    callback: u32,
    runtime: RuntimeModule,
    specifier: []const u8,
}

pub struct ModuleInterop {
    kind: ModuleKind,
    export_rule: ExportRule,
    require_result: RequireResult,
    loader_returns_namespace: bool,
}

pub struct ModuleRequest {
    target: ModuleRef,
    kind: ModuleRequestKind,
    completes: bool,
    phase: ImportPhase,
    is_dynamic_star: bool,
    is_hoisted: bool,
}

pub enum ExportBindingTag: u8 { Variable, Synthetic, Namespace, Indirect }

pub struct ExportBinding {
    tag: ExportBindingTag,
    file_path: []const u8,
    symbol_name: []const u8,
    module: ModuleRef,
    export_name: []const u8,
    phase: ImportPhase,
}

pub struct ModuleExport {
    name: []const u8,
    binding: ExportBinding,
    is_star: bool,
    can_be_ambiguous: bool,
}

pub struct RequiredName {
    module: ModuleRef,
    name: []const u8,
}

pub struct ModuleDesc {
    interop: ModuleInterop,
    has_top_level_await: bool,
    has_dynamic_names: bool,
    requests: []const ModuleRequest,
    exports: []const ModuleExport,
    required_names: []const RequiredName,
}

pub fn stripProjectRoot(path: []const u8): []const u8 {
    if (std.mem.startsWith(u8, path, PROJECT_ROOT)) {
        return path[PROJECT_ROOT.len..];
    }
    return path;
}

pub fn writeModuleRef(out: *std.array_list.Managed(u8), mod: ModuleRef)! {
    const clean = stripProjectRoot(mod.path);
    let buf: [256]u8 = undefined;
    if (mod.tag == .File) {
        out.appendSlice(clean)?;
        return;
    }
    if (mod.tag == .Inner) {
        out.appendSlice(std.fmt.bufPrint(buf[0..], "{s}#{d}", .{ clean, mod.callback })?)?;
        return;
    }
    if (mod.tag == .Facade) {
        out.appendSlice(std.fmt.bufPrint(buf[0..], "facade:{s}", .{ clean })?)?;
        return;
    }
    if (mod.tag == .Check) {
        out.appendSlice(std.fmt.bufPrint(buf[0..], "check:{s}", .{ clean })?)?;
        return;
    }
    if (mod.tag == .Runtime) {
        out.appendSlice(std.fmt.bufPrint(buf[0..], "runtime:{s}", .{ mod.runtime.name() })?)?;
        return;
    }
    out.appendSlice(std.fmt.bufPrint(buf[0..], "external:{s}", .{ mod.specifier })?)?;
}

pub fn writeRequest(out: *std.array_list.Managed(u8), req: ModuleRequest)! {
    out.appendSlice("request ")?;
    writeModuleRef(out, req.target)?;
    if (req.kind == .Require) out.appendSlice(" require")?;
    if (req.kind == .Require && !req.completes) out.appendSlice(" may-be-half-done")?;
    if (req.phase == .Defer) out.appendSlice(" defer")?;
    if (req.is_dynamic_star) out.appendSlice(" dynamic-star")?;
    if (req.kind == .Import && req.is_hoisted) out.appendSlice(" hoisted")?;
}

pub fn writeBinding(out: *std.array_list.Managed(u8), binding: ExportBinding)! {
    if (binding.tag == .Variable) {
        out.appendSlice(stripProjectRoot(binding.file_path))?;
        out.append('#')?;
        out.appendSlice(binding.symbol_name)?;
        return;
    }
    if (binding.tag == .Synthetic) {
        out.appendSlice("synthetic ")?;
        writeModuleRef(out, binding.module)?;
        out.append(' ')?;
        out.appendSlice(binding.export_name)?;
        return;
    }
    if (binding.tag == .Namespace) {
        out.appendSlice("namespace ")?;
        writeModuleRef(out, binding.module)?;
        if (binding.phase == .Defer) out.appendSlice(" defer")?;
        return;
    }
    out.appendSlice("indirect ")?;
    writeModuleRef(out, binding.module)?;
    out.append(' ')?;
    out.appendSlice(binding.export_name)?;
}

pub fn writeExport(out: *std.array_list.Managed(u8), exp: ModuleExport)! {
    out.appendSlice("export ")?;
    out.appendSlice(exp.name)?;
    out.appendSlice(" = ")?;
    writeBinding(out, exp.binding)?;
    if (exp.is_star) {
        out.appendSlice(" star")?;
        if (exp.can_be_ambiguous) out.appendSlice(" can-be-ambiguous")?;
    }
}

pub fn describeModule(allocator: std.mem.Allocator, desc: ModuleDesc): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [256]u8 = undefined;
    const head = std.fmt.bufPrint(buf[0..], "kind {s} {s} {s}\n", .{
        desc.interop.kind.name(),
        desc.interop.export_rule.name(),
        desc.interop.require_result.name(),
    })?;
    out.appendSlice(head)?;
    if (desc.interop.loader_returns_namespace) out.appendSlice("namespace for the loader\n")?;
    if (desc.has_top_level_await) out.appendSlice("await\n")?;
    if (desc.has_dynamic_names) out.appendSlice("dynamic\n")?;
    for (req of desc.requests) {
        writeRequest(&out, req)?;
        out.append('\n')?;
    }
    for (exp of desc.exports) {
        writeExport(&out, exp)?;
        out.append('\n')?;
    }
    for (rq of desc.required_names) {
        out.appendSlice("required ")?;
        writeModuleRef(&out, rq.module)?;
        out.append(' ')?;
        out.appendSlice(rq.name)?;
        out.append('\n')?;
    }
    return out;
}

fn fileRef(path: []const u8): ModuleRef {
    return ModuleRef{ tag: .File, path: path, callback: 0, runtime: .NodeFs, specifier: "" };
}

pub fn testDescribesRequestsAndExports()! {
    const allocator = std.testing.allocator;
    const reqs: [2]ModuleRequest = [
        ModuleRequest{ target: fileRef("/project/a.ts"), kind: .Import, completes: true, phase: .Evaluation, is_dynamic_star: false, is_hoisted: false },
        ModuleRequest{ target: fileRef("/project/legacy.cjs"), kind: .Import, completes: true, phase: .Evaluation, is_dynamic_star: true, is_hoisted: false },
    ];
    const exps: [3]ModuleExport = [
        ModuleExport{
            name: "all",
            binding: ExportBinding{ tag: .Namespace, file_path: "", symbol_name: "", module: fileRef("a.ts"), export_name: "", phase: .Evaluation },
            is_star: false,
            can_be_ambiguous: false,
        },
        ModuleExport{
            name: "named",
            binding: ExportBinding{ tag: .Synthetic, file_path: "", symbol_name: "", module: fileRef("legacy.cjs"), export_name: "named", phase: .Evaluation },
            is_star: false,
            can_be_ambiguous: false,
        },
        ModuleExport{
            name: "own",
            binding: ExportBinding{ tag: .Variable, file_path: "/project/main.ts", symbol_name: "own", module: fileRef(""), export_name: "", phase: .Evaluation },
            is_star: false,
            can_be_ambiguous: false,
        },
    ];
    const empty_req: [0]RequiredName = undefined;
    const main = describeModule(allocator, ModuleDesc{
        interop: ModuleInterop{ kind: .SourceText, export_rule: .None, require_result: .Namespace, loader_returns_namespace: false },
        has_top_level_await: false,
        has_dynamic_names: true,
        requests: reqs[0..],
        exports: exps[0..],
        required_names: empty_req[0..],
    })?;
    defer main.deinit();
    std.testing.expectEqualStrings(
        "kind SourceText None Namespace\ndynamic\nrequest a.ts\nrequest legacy.cjs dynamic-star\nexport all = namespace a.ts\nexport named = synthetic legacy.cjs named\nexport own = main.ts#own\n",
        main.items,
    )?;
}

pub fn testDescribesAwaitStarAndDeferred()! {
    const allocator = std.testing.allocator;
    const reqs: [1]ModuleRequest = [
        ModuleRequest{ target: fileRef("barrel.js"), kind: .Import, completes: true, phase: .Evaluation, is_dynamic_star: false, is_hoisted: false },
    ];
    const req_names: [1]RequiredName = [RequiredName{ module: fileRef("barrel.js"), name: "x" }];
    const empty_exp: [0]ModuleExport = undefined;
    const await_desc = describeModule(allocator, ModuleDesc{
        interop: ModuleInterop{ kind: .SourceText, export_rule: .None, require_result: .Namespace, loader_returns_namespace: false },
        has_top_level_await: true,
        has_dynamic_names: false,
        requests: reqs[0..],
        exports: empty_exp[0..],
        required_names: req_names[0..],
    })?;
    defer await_desc.deinit();
    std.testing.expectEqualStrings("kind SourceText None Namespace\nawait\nrequest barrel.js\nrequired barrel.js x\n", await_desc.items)?;

    const defer_req: [1]ModuleRequest = [
        ModuleRequest{ target: fileRef("later.js"), kind: .Import, completes: true, phase: .Defer, is_dynamic_star: false, is_hoisted: false },
    ];
    const defer_exp: [1]ModuleExport = [
        ModuleExport{
            name: "later",
            binding: ExportBinding{ tag: .Namespace, file_path: "", symbol_name: "", module: fileRef("later.js"), export_name: "", phase: .Defer },
            is_star: false,
            can_be_ambiguous: false,
        },
    ];
    const empty_rn: [0]RequiredName = undefined;
    const defer_desc = describeModule(allocator, ModuleDesc{
        interop: ModuleInterop{ kind: .SourceText, export_rule: .None, require_result: .Namespace, loader_returns_namespace: false },
        has_top_level_await: false,
        has_dynamic_names: false,
        requests: defer_req[0..],
        exports: defer_exp[0..],
        required_names: empty_rn[0..],
    })?;
    defer defer_desc.deinit();
    std.testing.expectEqualStrings("kind SourceText None Namespace\nrequest later.js defer\nexport later = namespace later.js defer\n", defer_desc.items)?;
}

pub fn testDescribesIndirectAndModuleVariants()! {
    const allocator = std.testing.allocator;
    const ext = ModuleRef{ tag: .External, path: "", callback: 0, runtime: .NodeFs, specifier: "left-pad" };
    let ind = std.array_list.Managed(u8).init(allocator);
    defer ind.deinit();
    writeBinding(&ind, ExportBinding{
        tag: .Indirect,
        file_path: "",
        symbol_name: "",
        module: ext,
        export_name: "pad",
        phase: .Evaluation,
    })?;
    std.testing.expectEqualStrings("indirect external:left-pad pad", ind.items)?;

    let f_desc = std.array_list.Managed(u8).init(allocator);
    defer f_desc.deinit();
    writeModuleRef(&f_desc, fileRef("/project/directory/other.js"))?;
    std.testing.expectEqualStrings("directory/other.js", f_desc.items)?;

    let rt_desc = std.array_list.Managed(u8).init(allocator);
    defer rt_desc.deinit();
    writeModuleRef(&rt_desc, ModuleRef{ tag: .Runtime, path: "", callback: 0, runtime: .NodeFs, specifier: "" })?;
    std.testing.expectEqualStrings("runtime:NodeFs", rt_desc.items)?;

    let ext_desc = std.array_list.Managed(u8).init(allocator);
    defer ext_desc.deinit();
    writeModuleRef(&ext_desc, ext)?;
    std.testing.expectEqualStrings("external:left-pad", ext_desc.items)?;

    const empty_reqs: [0]ModuleRequest = undefined;
    const empty_exps: [0]ModuleExport = undefined;
    const empty_rn: [0]RequiredName = undefined;
    const rt_mod = describeModule(allocator, ModuleDesc{
        interop: ModuleInterop{ kind: .RuntimeSource, export_rule: .RuntimeModule, require_result: .DefaultExport, loader_returns_namespace: false },
        has_top_level_await: false,
        has_dynamic_names: true,
        requests: empty_reqs[0..],
        exports: empty_exps[0..],
        required_names: empty_rn[0..],
    })?;
    defer rt_mod.deinit();
    std.testing.expectEqualStrings("kind RuntimeSource RuntimeModule DefaultExport\ndynamic\n", rt_mod.items)?;
}
