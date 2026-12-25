// Source: bun-v1.5.0 src/js_parser/visit/visit_jsx.rs | Eco: decouple
//! Visits and lowers JSX elements in classic, automatic, and preserve modes.

import kv from "../../ast/known_value.cp";
import simp from "../../ast/simplify.cp";

pub const Loc = kv.Loc; pub const Ref = kv.Ref; pub const AstStore = simp.AstStore; pub const OwnedBuf = simp.OwnedBuf;
pub const Expr = simp.Expr; pub const ExprData = simp.ExprData; pub const EString = simp.EString; pub const EObject = simp.EObject;
pub const EArray = simp.EArray; pub const ECall = simp.ECall; pub const EIdentifier = simp.EIdentifier;
pub const Property = simp.Property; pub const PropertyKind = simp.PropertyKind;

pub enum JSXRuntime { classic, automatic }
pub enum JSXImport { fragment, create_element, jsx, jsxs, jsx_dev }
pub enum UsedAs { value, call_target, template_tag }
pub enum SymbolKind { hoisted, import_sym, constant, other }
pub enum SlotNamespace { default_ns, other_ns }
pub struct LocRef { loc: Loc = Loc.EMPTY, ref_: Ref = Ref{} }
pub struct JSXElementFlags {
    bits: u8 = 0,
    static const EMPTY: JSXElementFlags = JSXElementFlags{ bits: 0 };
    static const IS_IN_DERIVED_CLASS_CTOR: u8 = 1;
    fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
}
pub struct EJSXElement {
    tag: Expr? = null, properties: OwnedBuf<Property>, children: OwnedBuf<Expr>,
    close_tag_loc: Loc = Loc.EMPTY, flags: JSXElementFlags = JSXElementFlags.EMPTY,
    static fn init(tag: Expr?, close_tag_loc: Loc, flags: JSXElementFlags): EJSXElement {
        return EJSXElement{ tag: tag, properties: OwnedBuf<Property>.init(), children: OwnedBuf<Expr>.init(), close_tag_loc: close_tag_loc, flags: flags };
    }
    ~init() {}
}
pub struct SymbolEntry {
    original_name: []const u8 = "", kind: SymbolKind = .other, slot_namespace: SlotNamespace = .default_ns,
    must_start_with_capital_letter_for_jsx: bool = false, link: Ref? = null,
}
pub struct JSXPragma {
    runtime: JSXRuntime = .classic, preserve: bool = false, development: bool = false, side_effects: bool = false,
    factory: []const []const u8 = [], fragment: []const []const u8 = [],
}
pub struct JSXOptions {
    jsx: JSXPragma = JSXPragma{}, bundle: bool = false, typescript: bool = false, should_mangle: bool = true,
    ignore_dce_annotations: bool = false, warns_about_weird_code: bool = true, will_use_renamer: bool = false,
}
pub const VisitExprFn = *const fn (*!?, *Expr!); pub const DeclareSymFn = *const fn (*!?, SymbolKind, []const u8) Ref;
pub const RecordUsageFn = *const fn (*!?, Ref); pub const FindSymFn = *const fn (*!?, Loc, []const u8) Ref;
pub const ConstCheckFn = *const fn (*!?, Ref) bool; pub const JsxImportFn = *const fn (*!?, JSXImport, Loc) Expr;
pub const JsxAutoImportFn = *const fn (*!?, Loc, bool) Expr; pub const InstantiateDefineFn = *const fn (*!?, Loc, []const []const u8, UsedAs) Expr;
pub const WarnFn = *const fn (*!?, Loc, []const u8);
pub struct JSXCallbacks {
    user_ctx: *!? = null, visit_expr: VisitExprFn? = null, declare_generated_symbol: DeclareSymFn? = null,
    record_usage: RecordUsageFn? = null, find_symbol: FindSymFn? = null, is_const_value: ConstCheckFn? = null,
    jsx_import: JsxImportFn? = null, jsx_import_automatic: JsxAutoImportFn? = null,
    instantiate_define_parts: InstantiateDefineFn? = null, add_warning: WarnFn? = null,
}

pub fn isKey(property: Property): bool {
    if (key := property.key) {
        switch (key.data) { .e_string => |name| return unsafe { name.*.eqlBytes("key") }, else => {} }
    }
    return false;
}

/// Where "props" is in "<div {...props} key={key} />"
pub fn spreadBeforeKey(properties: []const Property): Loc? {
    let seen_key = false;
    let i: usize = properties.len;
    while (i > 0) {
        i -= 1;
        const prop = properties[i];
        if (!seen_key) { if (isKey(prop)) seen_key = true; continue; }
        if (prop.kind == .spread) { if (val := prop.value) return val.loc; return null; }
    }
    return null;
}

/// "{ a }" in "<div {...{ a }} />"
pub fn onlySpreadObject(properties: []const Property): (*const EObject!)? {
    if (properties.len != 1) return null;
    const only = properties[0];
    if (only.kind != .spread) return null;
    const val = only.value ?? return null;
    switch (val.data) { .e_object => |obj| return obj, else => return null }
}

pub struct JSXVisitor {
    store: *AstStore!,
    options: JSXOptions = JSXOptions{},
    symbols: OwnedBuf<SymbolEntry>,
    relocated_top_level_vars: OwnedBuf<LocRef>,
    has_classic_runtime_warned: bool = false,
    callbacks: JSXCallbacks = JSXCallbacks{},

    static fn init(store: *AstStore!, options: JSXOptions, callbacks: JSXCallbacks): JSXVisitor {
        return JSXVisitor{
            store: store, options: options,
            symbols: OwnedBuf<SymbolEntry>.init(),
            relocated_top_level_vars: OwnedBuf<LocRef>.init(),
            has_classic_runtime_warned: false, callbacks: callbacks,
        };
    }
    ~init() {}

    fn eJsxElement(*_, e: *Expr, element: *EJSXElement) {
        let is_component = false;
        if (tag := element.tag) {
            is_component = !isStringExpr(tag);
            let mut_tag = tag;
            _.visitExpr(&mut_tag);
            element.tag = mut_tag;
        }
        let i: usize = 0;
        while (i < element.properties.len()) : (i += 1) {
            let prop = unsafe { element.properties.ptr[i] };
            if (val := prop.value) {
                let mut_val = val; _.visitExpr(&mut_val); prop.value = mut_val;
                unsafe { element.properties.ptr[i] = prop; }
            }
        }
        let j: usize = 0;
        while (j < element.children.len()) : (j += 1) {
            let child = unsafe { element.children.ptr[j] };
            _.visitExpr(&child); unsafe { element.children.ptr[j] = child; }
        }
        if (_.options.jsx.preserve) _.preserveJsxElement(e, element, is_component) else e.* = _.lowerJsxElement(e.loc, element);
    }

    fn preserveJsxElement(*_, e: *Expr, element: *EJSXElement, is_component: bool) {
        // Like tsc, keep the import of the factory for whatever compiles the element
        if (_.options.typescript && !_.options.bundle) {
            * = _.jsxClassicMemberExpression(e.loc, false);
            * = _.jsxClassicMemberExpression(e.loc, true);
        }
        // "const A = 'B'; <A />" => "(Tag = 'B', <Tag />)"
        if (is_component) {
            if (tag := element.tag) {
                if (!_.keepAsJsxTag(tag)) {
                    const loc = tag.loc;
                    const ref_ = _.declareGeneratedSymbol(.hoisted, "Tag");
                    _.relocated_top_level_vars.push(LocRef{ loc: loc, ref_: ref_ });
                    _.recordUsage(ref_);
                    const new_tag = Expr.init(.{ .e_identifier = EIdentifier{ ref_: ref_ } }, loc);
                    element.tag = new_tag;
                    * = _.keepAsJsxTag(new_tag);
                    e.* = simp.binary(_.store, .bin_comma, simp.binary(_.store, .bin_assign, new_tag, tag), e.*);
                }
            }
        }
    }

    /// False if a visited tag cannot be written as one, because something was inlined into it.
    fn keepAsJsxTag(*_, tag: Expr): bool {
        const root_ref = rootOfDotChain(tag) ?? return false;
        switch (tag.data) { .e_dot => { _.recordUsage(root_ref); return true; } else => {} }
        const followed = _.followSymbols(root_ref);
        const idx: usize = @as(usize, @intCast(followed.inner_index));
        if (idx >= _.symbols.len()) return false;
        let sym = unsafe { _.symbols.ptr[idx] };
        sym.must_start_with_capital_letter_for_jsx = true;
        unsafe { _.symbols.ptr[idx] = sym; }
        const starts_lower = sym.original_name.len > 0 && sym.original_name[0] >= 'a' && sym.original_name[0] <= 'z';
        return (_.options.will_use_renamer && sym.slot_namespace == .default_ns) || !starts_lower;
    }

    fn lowerJsxElement(*_, loc: Loc, element: *EJSXElement): Expr {
        const is_automatic = _.options.jsx.runtime == .automatic;
        retainNonMissing(&element.children);
        let tag: Expr = undefined;
        if (t := element.tag) { tag = t; }
        else if (is_automatic) { tag = _.jsxImport(.fragment, loc); }
        else { tag = _.jsxClassicMemberExpression(loc, true); }

        let target: Expr = undefined;
        let args = OwnedBuf<Expr>.init();
        if (!is_automatic) {
            target = _.jsxClassicMemberExpression(loc, false);
            args = _.createElementArgs(loc, tag, element);
        } else if (spread_loc := spreadBeforeKey(element.properties.slice())) {
            if (_.options.warns_about_weird_code && !_.has_classic_runtime_warned) {
                _.has_classic_runtime_warned = true;
                _.addWarning(spread_loc, "\"key\" prop after a {...spread} is deprecated in JSX. Falling back to classic runtime.");
            }
            target = _.jsxImport(.create_element, loc);
            args = _.createElementArgs(loc, tag, element);
        } else {
            // TypeScript considers spread children to be static
            const ch = element.children.slice();
            let is_static_children = ch.len > 1;
            if (ch.len == 1) { switch (ch[0].data) { .e_spread => is_static_children = true, else => {} } }
            target = _.jsxImportAutomatic(loc, is_static_children);
            args = _.jsxRuntimeArgs(loc, tag, element, is_static_children);
        }
        const is_pure = !_.options.ignore_dce_annotations && !_.options.jsx.side_effects;
        const call_args = _.store.allocSlice(Expr, args.slice());
        const call_node = _.store.allocNode(ECall, ECall{
            target: target, args: call_args,
            can_be_unwrapped_if_unused: if (is_pure) .if_unused else .never,
        });
        return Expr.init(.{ .e_call = call_node }, loc);
    }

    /// The factory or the fragment of the classic runtime, resolved from the current scope.
    fn jsxClassicMemberExpression(*_, loc: Loc, is_fragment: bool): Expr {
        const parts = if (is_fragment) _.options.jsx.fragment else _.options.jsx.factory;
        // With a second use, its initializer is not inlined into the pure call and "a.h()" keeps its "this"
        if (parts.len > 0) {
            const ref_ = _.findSymbol(loc, parts[0]);
            if (ref_.inner_index != 0 && !_.isConstValue(ref_)) {
                const idx: usize = @as(usize, @intCast(ref_.inner_index));
                if (idx < _.symbols.len() && unsafe { _.symbols.ptr[idx].kind } != .import_sym) _.recordUsage(ref_);
            }
        }
        return _.instantiateDefineParts(loc, parts, .value);
    }

    fn jsxProps(*_, loc: Loc, move properties: OwnedBuf<Property>): Expr {
        let props_slice = properties.slice();
        let has_spread = false;
        if (_.options.should_mangle) {
            for (p of props_slice) { if (p.kind == .spread) { has_spread = true; break; } }
        }
        props_slice = if (has_spread) simp.mangleObjectSpread(_.store, props_slice) else _.store.allocSlice(Property, props_slice);
        const obj_node = _.store.allocNode(EObject, EObject{ properties: props_slice });
        return Expr.init(.{ .e_object = obj_node }, loc);
    }

    /// "createElement(type, props, ...children)"
    fn createElementArgs(*_, loc: Loc, tag: Expr, element: *EJSXElement): OwnedBuf<Expr> {
        let args = OwnedBuf<Expr>.init();
        args.reserve(2 + element.children.len());
        args.push(tag);
        if (element.properties.isEmpty()) {
            args.push(Expr.init(.e_null, loc));
        } else {
            let taken = OwnedBuf<Property>.init();
            taken.appendSlice(element.properties.slice());
            element.properties.len_val = 0;
            args.push(_.jsxProps(loc, move taken));
        }
        args.appendSlice(element.children.slice());
        return move args;
    }

    /// "jsx(type, props, key)" or "jsxDEV(type, props, key, isStaticChildren, source, self)"
    fn jsxRuntimeArgs(*_, loc: Loc, tag: Expr, element: *EJSXElement, is_static_children: bool): OwnedBuf<Expr> {
        let properties = OwnedBuf<Property>.init();
        let key: Expr? = null;
        for (prop of element.properties.slice()) {
            if (isKey(prop)) { key = prop.value; } else { properties.push(prop); }
        }
        element.properties.len_val = 0;

        // Copied, because another expression can reference the same object (e.g. a macro result)
        let last_props: ([]const Property)? = null;
        let cur = onlySpreadObject(properties.slice());
        while (obj_ptr := cur) {
            const obj_props = unsafe { obj_ptr.*.properties };
            last_props = obj_props;
            cur = onlySpreadObject(obj_props);
        }
        if (obj_props := last_props) {
            properties.len_val = 0;
            properties.reserve(obj_props.len + (if (element.children.isEmpty()) @as(usize, 0) else @as(usize, 1)));
            properties.appendSlice(obj_props);
        }

        let children: Expr? = null;
        if (is_static_children) {
            const arr_items = _.store.allocSlice(Expr, element.children.slice());
            const is_single = element.children.len() < 2;
            element.children.len_val = 0;
            const arr_node = _.store.allocNode(EArray, EArray{ items: arr_items, is_single_line: is_single });
            children = Expr.init(.{ .e_array = arr_node }, element.close_tag_loc);
        } else if (!element.children.isEmpty()) {
            children = element.children.slice()[0];
        }
        if (children != null) {
            const ch_key = _.store.allocNode(EString, EString{ bytes: "children", is_utf8: true });
            properties.push(Property{ key: Expr.init(.{ .e_string = ch_key }, loc), value: children });
        }
        const props = _.jsxProps(loc, move properties);

        let args = OwnedBuf<Expr>.init();
        args.push(tag);
        args.push(props);
        if (!_.options.jsx.development) {
            if (k := key) args.push(k);
        } else {
            const undef = Expr.init(.e_undefined, loc);
            const is_static_expr = Expr.init(.{ .e_boolean = is_static_children }, loc);
            // "this" throws before "super()"
            const this_expr = if (element.flags.contains(JSXElementFlags.IS_IN_DERIVED_CLASS_CTOR)) undef else Expr.init(.e_this, loc);
            const key_expr = key ?? undef;
            args.push(key_expr);
            args.push(is_static_expr);
            args.push(undef);
            args.push(this_expr);
        }
        return move args;
    }

    fn followSymbols(ref_in: Ref): Ref {
        let cur = ref_in;
        let guard: usize = 0;
        while (guard < 64) : (guard += 1) {
            const idx: usize = @as(usize, @intCast(cur.inner_index));
            if (idx >= _.symbols.len()) return cur;
            if (next := unsafe { _.symbols.ptr[idx].link }) { if (next.eql(cur)) return cur; cur = next; } else return cur;
        }
        return cur;
    }

    fn visitExpr(e: *Expr!) { if (f := _.callbacks.visit_expr) f(_.callbacks.user_ctx, e); }
    fn declareGeneratedSymbol(kind: SymbolKind, name: []const u8): Ref { if (f := _.callbacks.declare_generated_symbol) return f(_.callbacks.user_ctx, kind, name); return Ref{}; }
    fn recordUsage(ref_: Ref) { if (f := _.callbacks.record_usage) f(_.callbacks.user_ctx, ref_); }
    fn findSymbol(loc: Loc, name: []const u8): Ref { if (f := _.callbacks.find_symbol) return f(_.callbacks.user_ctx, loc, name); return Ref{}; }
    fn isConstValue(ref_: Ref): bool { if (f := _.callbacks.is_const_value) return f(_.callbacks.user_ctx, ref_); return false; }
    fn jsxImport(kind: JSXImport, loc: Loc): Expr { if (f := _.callbacks.jsx_import) return f(_.callbacks.user_ctx, kind, loc); return Expr.init(.e_undefined, loc); }
    fn jsxImportAutomatic(loc: Loc, is_static: bool): Expr { if (f := _.callbacks.jsx_import_automatic) return f(_.callbacks.user_ctx, loc, is_static); return Expr.init(.e_undefined, loc); }
    fn instantiateDefineParts(loc: Loc, parts: []const []const u8, used_as: UsedAs): Expr { if (f := _.callbacks.instantiate_define_parts) return f(_.callbacks.user_ctx, loc, parts, used_as); return Expr.init(.e_undefined, loc); }
    fn addWarning(loc: Loc, msg: []const u8) { if (f := _.callbacks.add_warning) f(_.callbacks.user_ctx, loc, msg); }
}

fn isStringExpr(expr: Expr): bool { switch (expr.data) { .e_string => return true, else => return false } }
fn rootOfDotChain(expr_in: Expr): Ref? {
    let cur = expr_in;
    while (true) {
        switch (cur.data) { .e_identifier => |id| return id.ref_, .e_dot => |dot| cur = unsafe { dot.*.target }, else => return null }
    }
}
fn retainNonMissing(children: *OwnedBuf<Expr>) {
    let out: usize = 0;
    let i: usize = 0;
    while (i < children.len()) : (i += 1) {
        const ch = unsafe { children.ptr[i] };
        let missing = false;
        switch (ch.data) { .e_missing => missing = true, else => {} }
        if (!missing) { unsafe { children.ptr[out] = ch; } out += 1; }
    }
    children.len_val = out;
}
