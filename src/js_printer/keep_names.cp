// Source: bun-v1.5.0 src/js_printer/keep_names.rs | Eco: decouple
//! `--keep-names`: sets `.name` on each function and class that renaming would give another one.
//!
//! No function or class calls a helper that is declared outside of it, preserving `fn.toString()`.

import kv from "../ast/known_value.cp";
import ll from "./line_limit.cp";
import lf from "./late_fold.cp";

pub const Ref = kv.Ref;
pub const LineLimit = ll.LineLimit;
pub const OwnedVec = lf.OwnedBuf;

pub const NAMING_GLOBALS: [2][]const u8 = [ "Object", "Reflect" ];
/// Does not throw. See `printFunctionName`.
pub const HELPER: []const u8 = "(f,value)=>(Reflect.defineProperty(Object(f),\"name\",{value}),f)";
pub const HELPER_DECLARATION_LEN: usize = "var n=;".len + HELPER.len;
pub const HELPER_CALL_LEN: usize = "n(ab,\"\");".len;
pub const INLINE_CALL_LEN: usize = "Object.defineProperty(ab,\"name\",{value:\"\"});".len;
pub const MINIFIED_NAME_LEN: usize = "ab".len;
/// A script can declare them, and a module cannot.
pub const SCRIPT_ONLY_NAMES: [3][]const u8 = [ "arguments", "await", "eval" ];
/// The printer writes these without a symbol, and `compute_initial_reserved_names` may not have them.
pub const PRINTED_GLOBALS: [4][]const u8 = [ "Error", "globalThis", "module", "require" ];
pub const PLUGIN_FRAME: []const u8 = "plugin";

pub enum Level { lowest, comma, assign, ternary, conditional, postfix, call, new_expr, member, primary }
pub enum StrictModeKind { sloppy_mode, explicit_strict_mode, implicit_strict_mode }
pub enum PropertyKind { normal, get, set, class_static_block, auto_accessor }
pub enum SymbolKind { unbound, func, class_sym, other }

pub struct ExprFlag { static const DID_KEEP_NAME: u16 = 1 << 0; static const IS_NEW_TARGET: u16 = 1 << 1; }
pub struct ExprFlagSet {
    bits: u16 = 0,
    static fn fromFlag(mask: u16): ExprFlagSet { return ExprFlagSet{ bits: mask }; }
    fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
}
pub struct PropertyFlags {
    bits: u16 = 0,
    static const IS_STATIC: u16 = 1 << 0;
    static const IS_COMPUTED: u16 = 1 << 1;
    fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    fn isSuperset(mask: u16): bool { return (_.bits & mask) == mask; }
}

pub struct Symbol {
    original_name: []const u8 = "",
    kind: SymbolKind = .other,
    use_count_estimate: u32 = 0,
    has_link: bool = false,
    names_its_value: bool = false,
    has_nested_scope_slot: bool = false,
    must_not_be_renamed: bool = false,
    is_default_export_name: bool = false,
    has_been_assigned_to: bool = false,
    fn isFunction(): bool { return _.kind == .func; }
}

pub struct SymbolSlot { count: u32 = 0 }
pub struct ScopeMember { name: []const u8, ref_: Ref }
pub struct Scope {
    members: []const ScopeMember = [],
    children: []const *const Scope! = [],
    contains_direct_eval: bool = false,
    contains_with: bool = false,
    strict_mode: StrictModeKind = .sloppy_mode,
    fn findMember(name: []const u8): Ref? {
        for (m of _.members) if (std.mem.eql(u8, m.name, name)) return m.ref_;
        return null;
    }
}

pub struct EString { bytes: []const u8 = "", fn eqlComptime(other: []const u8): bool { return std.mem.eql(u8, _.bytes, other); } }
pub struct FuncNode { name: Ref? = null }
pub struct Property { kind: PropertyKind = .normal, flags: PropertyFlags = PropertyFlags{}, key: Expr? = null, value: Expr? = null }
pub struct ClassNode { class_name: Ref? = null, properties: []const Property = [] }
pub union(enum) ExprData {
    e_identifier: Ref, e_private_identifier: Ref, e_function: FuncNode, e_class: *const ClassNode!,
    e_string: EString, e_inlined_enum: *const Expr!, e_anonymous_named: void, e_other: void,
}
pub struct Expr {
    data: ExprData = .e_other,
    fn isAnonymousNamed(): bool { switch (_.data) { .e_anonymous_named => return true, else => return false } }
    fn unwrapInlined(): Expr { switch (_.data) { .e_inlined_enum p => return unsafe { p.* }, else => return _ } }
}
pub union(enum) Binding { b_identifier: Ref, b_other: void }
pub union(enum) StmtOrExpr { stmt: *const Stmt!, expr: Expr }
pub union(enum) StmtData { s_directive: void, s_comment: void, s_function: FuncNode, s_export_default: StmtOrExpr, s_other: void }
pub struct Stmt { data: StmtData = .s_other }
pub struct Part { stmts: []const Stmt = [] }
pub struct Case { body: []const Stmt = [] }
pub struct Ast { module_scope: Scope, parts: []const Part = [] }
pub struct RenamedFunc { ref_: Ref, name: []const u8 }

pub struct SymbolMap {
    ctx: *!,
    get_const_fn: *const fn (*!, Ref) Symbol?,
    follow_fn: *const fn (*!, Ref) Ref,
    fn getConst(r: Ref): Symbol? { return _.get_const_fn(_.ctx, r); }
    fn follow(r: Ref): Ref { return _.follow_fn(_.ctx, r); }
}

fn containsSlice(haystack: []const []const u8, needle: []const u8): bool {
    for (item of haystack) if (std.mem.eql(u8, item, needle)) return true;
    return false;
}

pub fn isHelperShorter(calls: usize): bool { return HELPER_DECLARATION_LEN + calls * HELPER_CALL_LEN < calls * INLINE_CALL_LEN; }
pub fn givesName(sym: Symbol): bool { return sym.isFunction() || sym.kind == .class_sym || sym.names_its_value; }
pub fn isStaticInitializer(property: Property): bool {
    return property.kind == .class_static_block || (property.flags.contains(PropertyFlags.IS_STATIC) && property.value == null);
}

/// The first method of a class, if it comes after the member at `index` and can go before it.
pub fn methodToMoveBefore(properties: []const Property, index: usize): usize? {
    let first_opt: usize? = null;
    let i: usize = 0;
    while (i < properties.len) : (i += 1) if (properties[i].value != null) { first_opt = i; break; }
    if (first_opt == null) return null;
    const first = first_opt.?;
    if (index > first || first >= properties.len) return null;
    if (!properties[first].flags.contains(PropertyFlags.IS_COMPUTED)) return first;
    let j = index;
    while (j < first) : (j += 1) if (properties[j].flags.contains(PropertyFlags.IS_COMPUTED)) return null;
    return first;
}

/// The function declarations of a scope share one helper. The minifier needs the shortest names for itself.
pub fn isBetterUnrenamed(sym: Symbol, functions_in_scope: usize): bool {
    const len = sym.original_name.len;
    const sharers: usize = if (sym.isFunction()) functions_in_scope
        else if (sym.kind == .class_sym) 1
        else return len >= MINIFIED_NAME_LEN;
    if (sharers == 0) return false;
    return len > MINIFIED_NAME_LEN
        && (usize(sym.use_count_estimate) + 1) * (len - MINIFIED_NAME_LEN)
            <= len + HELPER_CALL_LEN + HELPER_DECLARATION_LEN / sharers;
}

pub struct KeptNames {
    unrenamed: OwnedVec<Ref>,
    helper_slot: usize = 0,
    has_top_level_helper: bool = false,
    static fn init(): KeptNames { return KeptNames{ unrenamed: OwnedVec<Ref>.init(), helper_slot: 0, has_top_level_helper: false }; }
    ~init() { _.unrenamed.~init(); }
    fn containsRef(ref_: Ref): bool {
        for (r of _.unrenamed.slice()) if (r.eql(ref_)) return true;
        return false;
    }
    fn insert(*_, ref_: Ref) { if (!_.containsRef(ref_)) _.unrenamed.push(ref_); }
    fn isUnrenamed(ref_: Ref, sym: Symbol): bool { return givesName(sym) && _.containsRef(ref_); }
}

struct PendingScope { scope: *const Scope!, depth: usize }
struct CandidateSym { ref_: Ref, sym: Symbol }

pub struct MinifyRenamer {
    top_level_refs: OwnedVec<Ref>,
    reserved_names: OwnedVec<[]const u8>,
    slots: OwnedVec<SymbolSlot>,
    kept_names: KeptNames? = null,

    static fn init(): MinifyRenamer {
        return MinifyRenamer{
            top_level_refs: OwnedVec<Ref>.init(), reserved_names: OwnedVec<[]const u8>.init(),
            slots: OwnedVec<SymbolSlot>.init(), kept_names: null,
        };
    }
    ~init() {
        _.top_level_refs.~init();
        _.reserved_names.~init();
        _.slots.~init();
        if (*k := _.kept_names) k.~init();
    }
    fn hasTopLevelRef(ref_: Ref): bool {
        for (r of _.top_level_refs.slice()) if (r.eql(ref_)) return true;
        return false;
    }
    fn hasReservedName(name: []const u8): bool { return containsSlice(_.reserved_names.slice(), name); }

    /// Picks the locals that are not renamed, and adds a slot for the helper that names the rest.
    fn keepNames(*_, symbols: SymbolMap, files: []const *const Scope!) {
        let kept = KeptNames.init();
        let names = OwnedVec<[]const u8>.init();
        let top_level_calls: usize = 0;
        let local_calls: usize = 0;
        let enclosing = OwnedVec<*const Scope!>.init();
        let pending = OwnedVec<PendingScope>.init();
        for (file of files) pending.push(PendingScope{ scope: file, depth: 0 });

        while (item := pending.pop()) {
            enclosing.truncate(item.depth);
            const scope = unsafe { item.scope.* };
            let candidates = OwnedVec<CandidateSym>.init();
            let functions: usize = 0;
            for (m of scope.members) {
                if (sym := symbols.getConst(m.ref_)) {
                    if (givesName(sym) && !sym.has_link) {
                        if (sym.isFunction()) functions += 1;
                        candidates.push(CandidateSym{ ref_: m.ref_, sym: sym });
                    }
                }
            }
            for (cand of candidates.slice()) {
                const name = cand.sym.original_name;
                if (enclosing.len() == 0) {
                    if (_.hasTopLevelRef(cand.ref_)) top_level_calls += 1;
                } else {
                    let taken = false;
                    for (enc_ptr of enclosing.slice()) {
                        const enc = unsafe { enc_ptr.* };
                        if (r := enc.findMember(name)) {
                            if (kept.containsRef(symbols.follow(r))) { taken = true; break; }
                        }
                    }
                    if (cand.sym.has_nested_scope_slot && isBetterUnrenamed(cand.sym, functions)
                        && !std.mem.eql(u8, name, PLUGIN_FRAME) && !containsSlice(SCRIPT_ONLY_NAMES[0..], name)
                        && !containsSlice(PRINTED_GLOBALS[0..], name) && !_.hasReservedName(name) && !taken)
                    {
                        kept.insert(cand.ref_);
                        names.push(name);
                    } else {
                        local_calls += 1;
                    }
                }
            }
            enclosing.push(item.scope);
            for (child of scope.children) pending.push(PendingScope{ scope: child, depth: item.depth + 1 });
        }
        for (name of names.slice()) if (!_.hasReservedName(name)) _.reserved_names.push(name);
        kept.helper_slot = _.slots.len();
        kept.has_top_level_helper = isHelperShorter(top_level_calls);
        if (*old := _.kept_names) old.~init();
        _.kept_names = move kept;
        _.slots.push(SymbolSlot{ count: u32(top_level_calls + local_calls) });
    }
}

pub struct NameHelper {
    name: []const u8,
    is_at_top_level: bool = false,
    fn declaration(): OwnedVec<u8> {
        let out = OwnedVec<u8>.init();
        out.appendSlice("var ");
        out.appendSlice(_.name);
        out.appendSlice("=");
        out.appendSlice(HELPER);
        out.appendSlice(";");
        return out;
    }
}

/// The line that has to come before the code of an output file.
pub fn topLevelHelper(helper_opt: NameHelper?): OwnedVec<u8>? {
    if (helper_opt == null) return null;
    const helper = helper_opt.?;
    if (!helper.is_at_top_level) return null;
    let out = helper.declaration();
    out.appendSlice("\n");
    return out;
}

fn hasDeclaredNamingGlobal(scope: Scope, symbols: SymbolMap, require_pinned: bool): bool {
    for (gname of NAMING_GLOBALS) {
        if (ref_ := scope.findMember(gname)) {
            if (sym := symbols.getConst(ref_)) {
                if (sym.kind != .unbound && (!require_pinned || sym.must_not_be_renamed)) return true;
            }
        }
    }
    return false;
}

/// Whether `scope` declares an `Object` or a `Reflect` that the renamer cannot move out of the way.
pub fn pinsNamingGlobal(scope: Scope, symbols: SymbolMap): bool {
    return (scope.contains_direct_eval || scope.contains_with) && hasDeclaredNamingGlobal(scope, symbols, true);
}

/// Whether `with` or a direct `eval` can give `Object` or `Reflect` another meaning in the file.
pub fn mayCaptureNamingGlobal(file: *const Scope!, symbols: SymbolMap, is_output_strict: bool): bool {
    const root = unsafe { file.* };
    if (!root.contains_direct_eval || root.contains_with) return root.contains_with;
    // The evaluated code can declare them.
    if (!is_output_strict) return true;
    let scopes = OwnedVec<*const Scope!>.init();
    scopes.push(file);
    while (sp := scopes.pop()) {
        const sc = unsafe { sp.* };
        if (pinsNamingGlobal(sc, symbols)) return true;
        for (child of sc.children) if (unsafe { child.contains_direct_eval }) scopes.push(child);
    }
    return false;
}

/// fastify-plugin searches the stack with this pattern.
pub fn searchesForPluginFrame(source: []const u8): bool {
    return std.mem.indexOf(u8, source, "(?:.*\\.)?plugin\\s") != null;
}

pub struct KeepNamesOptions {
    keep_names: bool = false,
    minify_whitespace: bool = false,
    minify_restructure: bool = false,
    line_limit: LineLimit = LineLimit{},
    hides_plugin_frames_fn: (*const fn (*!) bool)? = null,
    hides_plugin_frames_ctx: *!? = null,
}

pub struct KeepNamesSink {
    ctx: *!,
    symbols: SymbolMap,
    name_helper_fn: *const fn (*!) NameHelper?,
    name_for_symbol_fn: *const fn (*!, Ref) []const u8,
    writer_slice_fn: *const fn (*!) []const u8,
    print_fn: *const fn (*!, []const u8) void,
    print_space_before_ident_fn: *const fn (*!) void,
    print_string_literal_utf8_fn: *const fn (*!, []const u8, bool) void,
    print_pure_fn: *const fn (*!) void,
    print_expr_fn: *const fn (*!, Expr, Level, ExprFlagSet) void,
    print_stmt_fn: *const fn (*!, Stmt) void,
    print_symbol_fn: *const fn (*!, Ref) void,
    print_semicolon_if_needed_fn: *const fn (*!) void,
    print_semicolon_after_stmt_fn: *const fn (*!) void,
    print_indent_fn: *const fn (*!) void,
    print_newline_fn: *const fn (*!) void,
    print_newline_past_limit_fn: *const fn (*!) void,
    print_newline_past_fn: *const fn (*!, usize) void,
    print_ws_fn: *const fn (*!, []const u8) void,
}

union(enum) NameTarget { expr_target: Expr, this_target: void, func_ref: Ref }

pub struct KeepNamesPrinter {
    sink: KeepNamesSink,
    options: KeepNamesOptions = KeepNamesOptions{},
    name_to_keep: ([]const u8)? = null,
    is_in_function: bool = false,
    is_in_class: bool = false,
    shadows_naming_global: bool = false,
    method_body_start: usize? = null,

    fn keepsNames(): bool { return _.options.keep_names; }

    /// The name in the source, unless the symbol is printed with that name.
    fn lostName(ref_: Ref): ([]const u8)? {
        const sym_opt = _.sink.symbols.getConst(ref_);
        if (sym_opt == null) return null;
        const sym = sym_opt.?;
        if (sym.is_default_export_name) return "default";
        const name = sym.original_name;
        if (std.mem.eql(u8, name, _.sink.name_for_symbol_fn(_.sink.ctx, ref_))) return null;
        if (std.mem.eql(u8, name, PLUGIN_FRAME)) {
            if (hfn := _.options.hides_plugin_frames_fn) {
                if (hctx := _.options.hides_plugin_frames_ctx) {
                    if (hfn(hctx)) return null;
                }
            }
        }
        return name;
    }

    fn propagateName(*_, ref_: Ref, value: Expr) { if (value.isAnonymousNamed()) _.name_to_keep = _.lostName(ref_); }

    /// Call right before printing `value`, in a place that names an anonymous function or class.
    fn propagateNameOfBinding(*_, binding: Binding, value: Expr) {
        if (!_.keepsNames()) return;
        switch (binding) { .b_identifier ref_ => _.propagateName(ref_, value), else => {} }
    }

    fn propagateNameOfTarget(*_, target: Expr, value: Expr) {
        if (!_.keepsNames()) return;
        switch (target.data) {
            .e_identifier ref_ => _.propagateName(ref_, value),
            .e_private_identifier ref_ => _.propagateName(ref_, value),
            else => {},
        }
    }

    /// Sets no names in a pattern of a function, which libraries parse in `fn.toString()`.
    fn printPatternDefault(*_, cb_ctx: *!, print_cb: *const fn (*KeepNamesPrinter, *!) void) {
        const saved = _.options.keep_names;
        _.options.keep_names = saved && (_.options.minify_restructure || !_.is_in_function);
        print_cb(_, cb_ctx);
        _.options.keep_names = saved;
    }

    fn printGlobal(global: []const u8) {
        _.sink.print_space_before_ident_fn(_.sink.ctx);
        if (_.shadows_naming_global) _.sink.print_fn(_.sink.ctx, "globalThis.");
        _.sink.print_fn(_.sink.ctx, global);
    }

    fn nameHelper(): NameHelper? {
        if (_.shadows_naming_global) return null;
        return _.sink.name_helper_fn(_.sink.ctx);
    }

    fn helperInReach(): NameHelper? {
        const h_opt = _.nameHelper();
        if (h_opt == null) return null;
        const h = h_opt.?;
        return if (h.is_at_top_level && !_.is_in_function && !_.is_in_class) h else null;
    }

    /// Without spaces, which would split a word of `fn.toString()`.
    fn printNameCall(helper: NameHelper?, global: []const u8, name: []const u8, target: NameTarget) {
        let before_name: []const u8 = ",\"name\",{value:";
        let after_name: []const u8 = "})";
        if (h := helper) {
            _.sink.print_space_before_ident_fn(_.sink.ctx);
            _.sink.print_fn(_.sink.ctx, h.name);
            before_name = ",";
            after_name = ")";
        } else {
            _.printGlobal(global);
            _.sink.print_fn(_.sink.ctx, ".defineProperty");
        }
        _.sink.print_fn(_.sink.ctx, "(");
        switch (target) {
            .expr_target expr => _.sink.print_expr_fn(_.sink.ctx, expr, .comma, ExprFlagSet.fromFlag(ExprFlag.DID_KEEP_NAME)),
            .this_target => _.sink.print_fn(_.sink.ctx, "this"),
            .func_ref ref_ => {
                const sym = _.sink.symbols.getConst(_.sink.symbols.follow(ref_));
                const assigned = if (sym != null) sym.?.has_been_assigned_to else false;
                if (helper == null && assigned) {
                    _.printGlobal("Object");
                    _.sink.print_fn(_.sink.ctx, "(");
                    _.sink.print_symbol_fn(_.sink.ctx, ref_);
                    _.sink.print_fn(_.sink.ctx, ")");
                } else {
                    _.sink.print_symbol_fn(_.sink.ctx, ref_);
                }
            },
        }
        _.sink.print_fn(_.sink.ctx, before_name);
        _.sink.print_string_literal_utf8_fn(_.sink.ctx, name, false);
        _.sink.print_fn(_.sink.ctx, after_name);
    }

    /// Prints the function or class `expr` inside a call that names it. Returns false if it needs none.
    fn keepExprSymbolName(*_, expr: Expr, level: Level, flags: ExprFlagSet): bool {
        if (flags.contains(ExprFlag.DID_KEEP_NAME)) return false;
        let own_name: Ref? = null;
        switch (expr.data) {
            .e_function f => own_name = f.name,
            .e_class cls_ptr => {
                const cls = unsafe { cls_ptr.* };
                if (_.isNamedFromInside(cls)) return false;
                own_name = cls.class_name;
            },
            else => {},
        }
        let name_opt = _.name_to_keep;
        _.name_to_keep = null;
        if (name_opt == null) {
            if (own_ref := own_name) name_opt = _.lostName(own_ref);
        }
        if (name_opt == null) return false;
        const wrap = @intFromEnum(level) >= @intFromEnum(Level.postfix) || flags.contains(ExprFlag.IS_NEW_TARGET);
        if (wrap) _.sink.print_fn(_.sink.ctx, "(");
        _.sink.print_pure_fn(_.sink.ctx);
        _.printNameCall(_.helperInReach(), "Object", name_opt.?, .{ .expr_target = expr });
        if (wrap) _.sink.print_fn(_.sink.ctx, ")");
        return true;
    }

    /// A static member can read or replace the name before the class is complete.
    fn isNamedFromInside(cls: ClassNode): bool {
        if (_.is_in_function || _.is_in_class) return true;
        for (prop of cls.properties) {
            if (prop.kind == .class_static_block || prop.flags.contains(PropertyFlags.IS_STATIC)) return true;
        }
        return false;
    }

    fn printNameAfterClass(cls: ClassNode) {
        if (_.isNamedFromInside(cls) || cls.class_name == null) return;
        const own_ref = cls.class_name.?;
        if (name := _.lostName(own_ref)) _.printNameStatement(_.helperInReach(), own_ref, name);
    }

    fn classNameToKeep(*_, cls: ClassNode): ([]const u8)? {
        if (!_.isNamedFromInside(cls)) return null;
        let name_opt = _.name_to_keep;
        _.name_to_keep = null;
        if (name_opt == null) {
            if (own_ref := cls.class_name) name_opt = _.lostName(own_ref);
        }
        if (name_opt == null) return null;
        // Libraries end the parameters of a method at the last ")" of its first line.
        if (_.options.minify_whitespace && !_.options.minify_restructure) {
            if (start := _.method_body_start) {
                const out = _.sink.writer_slice_fn(_.sink.ctx);
                if (start <= out.len && std.mem.indexOfScalar(u8, out[start..], ')') == null) {
                    let all_none = true;
                    for (p of cls.properties) if (p.value != null) { all_none = false; break; }
                    if (all_none) return null;
                }
            }
        }
        // A static method or accessor is defined before the first static block runs.
        for (prop of cls.properties) {
            if (prop.flags.contains(PropertyFlags.IS_STATIC) && (prop.value != null || prop.kind == .auto_accessor)) {
                if (k := prop.key) {
                    switch (k.unwrapInlined().data) {
                        .e_string s => { if (s.eqlComptime("name")) return null; },
                        else => {},
                    }
                }
            }
        }
        return name_opt;
    }

    /// Goes before the static initializers, which can see the name, and no earlier.
    fn printClassNameBlock(cls: ClassNode, name: []const u8) {
        _.sink.print_semicolon_if_needed_fn(_.sink.ctx);
        _.sink.print_indent_fn(_.sink.ctx);
        _.sink.print_ws_fn(_.sink.ctx, "static { ");
        let may_define = false;
        for (prop of cls.properties) {
            if (prop.value != null && prop.flags.isSuperset(PropertyFlags.IS_STATIC | PropertyFlags.IS_COMPUTED)) {
                may_define = true;
                break;
            }
        }
        if (may_define) {
            _.printGlobal("Object");
            _.sink.print_ws_fn(_.sink.ctx, ".getOwnPropertyDescriptor(this, \"name\").writable === false && ");
        }
        _.printNameCall(null, "Object", name, .this_target);
        _.sink.print_ws_fn(_.sink.ctx, " }");
        _.sink.print_newline_fn(_.sink.ctx);
    }

    /// Prints the start of `stmts`, then names the functions that it declares, since those are hoisted.
    fn printPrologueAndFunctionNames(stmts: []const Stmt): []const Stmt {
        if (!_.keepsNames()) return stmts;
        let idx: usize = 0;
        while (idx < stmts.len) : (idx += 1) {
            const is_prologue = switch (stmts[idx].data) { .s_directive, .s_comment, .s_function => true, else => false };
            if (!is_prologue) break;
            _.sink.print_semicolon_if_needed_fn(_.sink.ctx);
            _.sink.print_stmt_fn(_.sink.ctx, stmts[idx]);
        }
        _.printFunctionNames(stmts);
        _.sink.print_semicolon_if_needed_fn(_.sink.ctx);
        return stmts[idx..];
    }

    /// Starts a file that is not bundled.
    fn printTopLevelFunctionNames(*_, tree: Ast) {
        const is_strict = tree.module_scope.strict_mode != .sloppy_mode;
        const scope_copy = tree.module_scope;
        if (mayCaptureNamingGlobal(unsafe { &scope_copy }, _.sink.symbols, is_strict)) {
            _.options.keep_names = false;
            return;
        }
        _.shadows_naming_global = hasDeclaredNamingGlobal(tree.module_scope, _.sink.symbols, false);
        if (helper := _.helperInReach()) _.printHelper(helper);
        _.printFunctionNamesOfParts(tree.parts);
    }

    fn printFunctionNamesOfParts(parts: []const Part) {
        for (part of parts) _.printFunctionNames(part.stmts);
        _.sink.print_semicolon_if_needed_fn(_.sink.ctx);
        if (_.options.line_limit.bytes > 0) _.sink.print_newline_past_fn(_.sink.ctx, 1);
    }

    /// Starts the first test of a `switch`, which runs whichever case is taken.
    fn printFunctionNamesOfCases(cases: []const Case) {
        for (c of cases) {
            for (stmt of c.body) {
                if (rf := _.renamedFunction(stmt)) {
                    _.printFunctionName(_.helperInReach(), rf.ref_, rf.name);
                    _.sink.print_ws_fn(_.sink.ctx, ", ");
                }
            }
        }
    }

    fn printFunctionNames(stmts: []const Stmt) {
        let functions = OwnedVec<RenamedFunc>.init();
        for (stmt of stmts) if (rf := _.renamedFunction(stmt)) functions.push(rf);
        const own_helper: NameHelper? = if (_.is_in_function && isHelperShorter(functions.len())) _.nameHelper() else null;
        if (h := own_helper) _.printHelper(h);
        const helper = own_helper ?? _.helperInReach();
        for (rf of functions.slice()) _.printNameStatement(helper, rf.ref_, rf.name);
    }

    fn printHelper(helper: NameHelper) {
        _.sink.print_semicolon_if_needed_fn(_.sink.ctx);
        _.sink.print_indent_fn(_.sink.ctx);
        const decl = helper.declaration();
        _.sink.print_fn(_.sink.ctx, decl.slice());
        _.sink.print_newline_fn(_.sink.ctx);
    }

    fn printNameStatement(helper: NameHelper?, ref_: Ref, name: []const u8) {
        _.sink.print_semicolon_if_needed_fn(_.sink.ctx);
        _.sink.print_newline_past_limit_fn(_.sink.ctx);
        _.sink.print_indent_fn(_.sink.ctx);
        _.printFunctionName(helper, ref_, name);
        _.sink.print_semicolon_after_stmt_fn(_.sink.ctx);
    }

    fn renamedFunction(stmt_in: Stmt): RenamedFunc? {
        let stmt = stmt_in;
        switch (stmt.data) {
            .s_export_default exp => switch (exp) { .stmt s_ptr => stmt = unsafe { s_ptr.* }, else => {} },
            else => {},
        }
        const func = switch (stmt.data) { .s_function f => f, else => return null };
        if (func.name == null) return null;
        const ref_ = func.name.?;
        const name_opt = _.lostName(ref_);
        if (name_opt == null) return null;
        return RenamedFunc{ ref_: ref_, name: name_opt.? };
    }

    /// Does not throw: in an import cycle, another output file can freeze or replace the function first.
    fn printFunctionName(helper: NameHelper?, ref_: Ref, name: []const u8) {
        _.printNameCall(helper, "Reflect", name, .{ .func_ref = ref_ });
    }
}
