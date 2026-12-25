// Source: bun-v1.5.0 src/aot/load/known_evaluations/values.rs | Eco: decouple

pub type FnId = u32;
pub type ObjectId = usize;
pub type EnvironmentId = usize;

pub enum Global: u8 {
    Object, ObjectPrototype, HasOwnProperty, Array, ArrayPrototype, Date, DatePrototype,
    Number, NumberPrototype, String, StringPrototype, RegExp, Url, UrlModule,
    Require, RequireResolve, ImportMeta, FileSystem, ReadFileSync,
    Path, PathDirname, PathJoin, FileUrlToPath,

    static fn of_module(specifier: []const u8): Global? {
        const stripped = if (std.mem.startsWith(u8, specifier, "node:")) specifier[5..] else specifier;
        if (std.mem.eql(u8, stripped, "fs")) return .FileSystem;
        if (std.mem.eql(u8, stripped, "path")) return .Path;
        if (std.mem.eql(u8, stripped, "url")) return .UrlModule;
        return null;
    }

    fn is_prototype_of_class(): bool {
        return switch (_) {
            .ArrayPrototype, .DatePrototype, .NumberPrototype, .StringPrototype => true,
            else => false,
        };
    }

    fn is_function(): bool {
        const non_fn = switch (_) {
            .ObjectPrototype, .ImportMeta, .FileSystem, .Path, .UrlModule => true,
            else => false,
        };
        return !non_fn && !_.is_prototype_of_class();
    }

    fn takes_properties(): bool {
        const is_cls = switch (_) { .Array, .Date, .Number, .String => true, else => false };
        return is_cls || _.is_prototype_of_class();
    }

    fn property(key: []const u8): Global? {
        switch (_) {
            .Object => { if (std.mem.eql(u8, key, "prototype")) return .ObjectPrototype; }
            .ObjectPrototype => { if (std.mem.eql(u8, key, "hasOwnProperty")) return .HasOwnProperty; }
            .Array => { if (std.mem.eql(u8, key, "prototype")) return .ArrayPrototype; }
            .Date => { if (std.mem.eql(u8, key, "prototype")) return .DatePrototype; }
            .Number => { if (std.mem.eql(u8, key, "prototype")) return .NumberPrototype; }
            .String => { if (std.mem.eql(u8, key, "prototype")) return .StringPrototype; }
            .ImportMeta => { if (std.mem.eql(u8, key, "require")) return .Require; }
            .Require => { if (std.mem.eql(u8, key, "resolve")) return .RequireResolve; }
            .FileSystem => {
                if (std.mem.eql(u8, key, "default")) return .FileSystem;
                if (std.mem.eql(u8, key, "readFileSync")) return .ReadFileSync;
            }
            .Path => {
                if (std.mem.eql(u8, key, "default") || std.mem.eql(u8, key, "posix")) return .Path;
                if (std.mem.eql(u8, key, "dirname")) return .PathDirname;
                if (std.mem.eql(u8, key, "join") || std.mem.eql(u8, key, "resolve")) return .PathJoin;
            }
            .UrlModule => {
                if (std.mem.eql(u8, key, "default")) return .UrlModule;
                if (std.mem.eql(u8, key, "URL")) return .Url;
                if (std.mem.eql(u8, key, "fileURLToPath")) return .FileUrlToPath;
            }
            else => {},
        }
        return null;
    }
}

pub struct Pattern {
    literal: std.array_list.Managed(u8),
    is_global: bool,

    static fn clone_from(allocator: std.mem.Allocator, src: Pattern): Pattern! {
        let lit = std.array_list.Managed(u8).init(allocator);
        errdefer lit.deinit();
        lit.appendSlice(src.literal.items)?;
        return Pattern{ literal: lit, is_global: src.is_global };
    }

    fn eql(other: Pattern): bool {
        return _.is_global == other.is_global && std.mem.eql(u8, _.literal.items, other.literal.items);
    }

    ~init() { _.literal.deinit(); }
}

pub struct CharacterPattern {
    characters: std.array_list.Managed(u8),
    is_captured: bool,
    is_global: bool,

    static fn clone_from(allocator: std.mem.Allocator, src: CharacterPattern): CharacterPattern! {
        let chars = std.array_list.Managed(u8).init(allocator);
        errdefer chars.deinit();
        chars.appendSlice(src.characters.items)?;
        return CharacterPattern{ characters: chars, is_captured: src.is_captured, is_global: src.is_global };
    }

    fn eql(other: CharacterPattern): bool {
        return _.is_captured == other.is_captured && _.is_global == other.is_global &&
            std.mem.eql(u8, _.characters.items, other.characters.items);
    }

    ~init() { _.characters.deinit(); }
}

pub union(enum) Matcher {
    Start: std.array_list.Managed(u8), End: std.array_list.Managed(u8),
    Blanks: void, Characters: CharacterPattern,

    static fn clone_from(allocator: std.mem.Allocator, src: Matcher): Matcher! {
        switch (src) {
            .Start s => { let b = std.array_list.Managed(u8).init(allocator); errdefer b.deinit(); b.appendSlice(s.items)?; return Matcher{ Start: b }; }
            .End s => { let b = std.array_list.Managed(u8).init(allocator); errdefer b.deinit(); b.appendSlice(s.items)?; return Matcher{ End: b }; }
            .Blanks => return .Blanks,
            .Characters cp => return Matcher{ Characters: CharacterPattern.clone_from(allocator, cp)? },
        }
    }

    fn eql(other: Matcher): bool {
        switch (_) {
            .Start a => { return switch (other) { .Start b => std.mem.eql(u8, a.items, b.items), else => false }; }
            .End a => { return switch (other) { .End b => std.mem.eql(u8, a.items, b.items), else => false }; }
            .Blanks => { return switch (other) { .Blanks => true, else => false }; }
            .Characters a => { return switch (other) { .Characters b => a.eql(b), else => false }; }
        }
    }

    ~init() { switch (_) { .Start s => s.deinit(), .End s => s.deinit(), .Blanks => {}, .Characters cp => cp.~init() } }
}

pub struct FunctionRef { fn_id: FnId, env_id: EnvironmentId }

pub union(enum) Value {
    Unknown: void, Undefined: void, Null: void, Boolean: bool, Number: f64,
    String: std.array_list.Managed(u8), Object: ObjectId, Pattern: Pattern,
    Matcher: Matcher, Path: std.array_list.Managed(u8), Contents: std.array_list.Managed(u8),
    Function: FunctionRef, Evaluated: void, Prototype: FnId, Global: Global,

    ~init() {
        switch (_) {
            .String s => s.deinit(), .Pattern p => p.~init(), .Matcher m => m.~init(),
            .Path p => p.deinit(), .Contents c => c.deinit(), else => {},
        }
    }

    static fn string(allocator: std.mem.Allocator, text: []const u8): Value! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return Value{ String: buf };
    }

    fn clone(allocator: std.mem.Allocator): Value! {
        switch (_) {
            .Unknown => return .Unknown, .Undefined => return .Undefined, .Null => return .Null,
            .Boolean b => return Value{ Boolean: b }, .Number n => return Value{ Number: n },
            .String s => return Value.string(allocator, s.items), .Object id => return Value{ Object: id },
            .Pattern p => return Value{ Pattern: Pattern.clone_from(allocator, p)? },
            .Matcher m => return Value{ Matcher: Matcher.clone_from(allocator, m)? },
            .Path p => {
                let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
                buf.appendSlice(p.items)?; return Value{ Path: buf };
            }
            .Contents c => {
                let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
                buf.appendSlice(c.items)?; return Value{ Contents: buf };
            }
            .Function f => return Value{ Function: f }, .Evaluated => return .Evaluated,
            .Prototype id => return Value{ Prototype: id }, .Global g => return Value{ Global: g },
        }
    }

    fn is_known(): bool { return switch (_) { .Unknown => false, else => true }; }

    fn to_boolean(): bool? {
        return switch (_) {
            .Unknown => null,
            .Undefined, .Null => false,
            .Boolean value => value,
            .Number number => number != 0.0 && !std.math.isNan(number),
            .String text => text.items.len != 0,
            else => true,
        };
    }

    fn as_number(): f64? { return switch (_) { .Number number => number, else => null }; }
    fn as_string(): ([]const u8)? { return switch (_) { .String text => text.items, else => null }; }

    fn to_text(allocator: std.mem.Allocator): (std.array_list.Managed(u8)?)! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        switch (_) {
            .String text => { buf.appendSlice(text.items)?; return buf; }
            .Contents text => { buf.appendSlice(text.items)?; return buf; }
            .Number number => {
                let tmp: [64]u8 = undefined;
                const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{number}) catch return null;
                buf.appendSlice(formatted)?;
                return buf;
            }
            .Boolean b => { buf.appendSlice(if (b) "true" else "false")?; return buf; }
            .Undefined => { buf.appendSlice("undefined")?; return buf; }
            .Null => { buf.appendSlice("null")?; return buf; }
            else => { buf.deinit(); return null; }
        }
    }

    fn eql(other: Value): bool {
        switch (_) {
            .Unknown => { return switch (other) { .Unknown => true, else => false }; }
            .Undefined => { return switch (other) { .Undefined => true, else => false }; }
            .Null => { return switch (other) { .Null => true, else => false }; }
            .Boolean a => { return switch (other) { .Boolean b => a == b, else => false }; }
            .Number a => { return switch (other) { .Number b => a == b, else => false }; }
            .String a => { return switch (other) { .String b => std.mem.eql(u8, a.items, b.items), else => false }; }
            .Object a => { return switch (other) { .Object b => a == b, else => false }; }
            .Pattern a => { return switch (other) { .Pattern b => a.eql(b), else => false }; }
            .Matcher a => { return switch (other) { .Matcher b => a.eql(b), else => false }; }
            .Path a => { return switch (other) { .Path b => std.mem.eql(u8, a.items, b.items), else => false }; }
            .Contents a => { return switch (other) { .Contents b => std.mem.eql(u8, a.items, b.items), else => false }; }
            .Function a => { return switch (other) { .Function b => a.fn_id == b.fn_id && a.env_id == b.env_id, else => false }; }
            .Evaluated => { return switch (other) { .Evaluated => true, else => false }; }
            .Prototype a => { return switch (other) { .Prototype b => a == b, else => false }; }
            .Global a => { return switch (other) { .Global b => a == b, else => false }; }
        }
    }

    fn is_identical(other: Value): bool? {
        if (!_.is_known() || !other.is_known()) return null;
        return _.eql(other);
    }
}

pub union(enum) ObjectKind {
    Plain: void, Array: void, Unseen: void, Instance: FnId,
    fn eql(other: ObjectKind): bool {
        switch (_) {
            .Plain => { return switch (other) { .Plain => true, else => false }; }
            .Array => { return switch (other) { .Array => true, else => false }; }
            .Unseen => { return switch (other) { .Unseen => true, else => false }; }
            .Instance a => { return switch (other) { .Instance b => a == b, else => false }; }
        }
    }
}

pub struct ObjectProperty {
    key: std.array_list.Managed(u8),
    value: Value,
    ~init() { _.key.deinit(); _.value.~init(); }
}

fn is_in_object_prototype(key: []const u8): bool {
    const names: [12][]const u8 = [
        "constructor", "hasOwnProperty", "isPrototypeOf", "propertyIsEnumerable",
        "toLocaleString", "toString", "valueOf", "__proto__",
        "__defineGetter__", "__defineSetter__", "__lookupGetter__", "__lookupSetter__",
    ];
    for (n of names) { if (std.mem.eql(u8, key, n)) return true; }
    return false;
}

pub fn is_array_index(key: []const u8): bool {
    if (key.len == 0) return false;
    if (!std.mem.eql(u8, key, "0") && key[0] == '0') return false;
    for (b of key) { if (b < '0' || b > '9') return false; }
    if (key.len < 10) return true;
    if (key.len == 10) return std.mem.order(u8, key, "4294967294") != .gt;
    return false;
}

pub struct EvalObject {
    allocator: std.mem.Allocator,
    kind: ObjectKind = .Plain,
    is_open: bool = false,
    parent: ObjectId? = null,
    elements: std.array_list.Managed(Value),
    properties: std.array_list.Managed(ObjectProperty),

    static fn init(allocator: std.mem.Allocator, kind: ObjectKind): EvalObject {
        return EvalObject{
            allocator: allocator, kind: kind,
            elements: std.array_list.Managed(Value).init(allocator),
            properties: std.array_list.Managed(ObjectProperty).init(allocator),
        };
    }

    static fn array(allocator: std.mem.Allocator): EvalObject { return EvalObject.init(allocator, .Array); }
    static fn unseen(allocator: std.mem.Allocator): EvalObject { return EvalObject.init(allocator, .Unseen); }
    static fn instance(allocator: std.mem.Allocator, constructor: FnId): EvalObject { return EvalObject.init(allocator, ObjectKind{ Instance: constructor }); }

    ~init() {
        for (*elem of _.elements.items) elem.~init(); _.elements.deinit();
        for (*prop of _.properties.items) prop.~init(); _.properties.deinit();
    }

    fn property_at_idx(index: usize, key: []const u8): usize? {
        if (index < _.properties.items.len && std.mem.eql(u8, _.properties.items[index].key.items, key)) return index;
        let i: usize = 0;
        while (i < _.properties.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.properties.items[i].key.items, key)) return i;
        }
        return null;
    }

    fn merge(allocator: std.mem.Allocator, other: EvalObject): EvalObject! {
        let ctor_id: FnId? = null;
        switch (_.kind) { .Instance c => { ctor_id = c; } else => {} }
        if (ctor_id == null || _.is_open || other.is_open || !other.kind.eql(_.kind)) {
            const fb: ObjectKind = switch (_.kind) { .Instance => .Plain, else => _.kind };
            let merged = EvalObject.init(allocator, fb);
            merged.is_open = true;
            merged.parent = _.parent;
            return merged;
        }
        let merged = EvalObject.instance(allocator, ctor_id.?);
        errdefer merged.~init();
        let i: usize = 0;
        while (i < _.properties.items.len) : (i += 1) {
            const key_bytes = _.properties.items[i].key.items;
            let key_copy = std.array_list.Managed(u8).init(allocator);
            errdefer key_copy.deinit();
            key_copy.appendSlice(key_bytes)?;
            let val: Value = .Unknown;
            if (other_idx := other.property_at_idx(i, key_bytes)) {
                if (other.properties.items[other_idx].value.eql(_.properties.items[i].value)) {
                    val = _.properties.items[i].value.clone(allocator)?;
                }
            }
            merged.properties.append(ObjectProperty{ key: key_copy, value: val })?;
        }
        let j: usize = 0;
        while (j < other.properties.items.len) : (j += 1) {
            const key_bytes = other.properties.items[j].key.items;
            if (_.property_at_idx(j, key_bytes) == null) {
                let key_copy = std.array_list.Managed(u8).init(allocator);
                errdefer key_copy.deinit();
                key_copy.appendSlice(key_bytes)?;
                merged.properties.append(ObjectProperty{ key: key_copy, value: .Unknown })?;
            }
        }
        return merged;
    }

    fn size(): usize { return _.elements.items.len + _.properties.items.len; }

    static fn index_of_key(key: []const u8): usize? {
        if (key.len == 0 || key.len >= 10) return null;
        if (key.len >= 2 && key[0] == '0') return null;
        for (b of key) { if (b < '0' || b > '9') return null; }
        return std.fmt.parseInt(usize, key, 10) catch null;
    }

    fn get(allocator: std.mem.Allocator, key: []const u8): Value! {
        if (_.is_open) return .Unknown;
        if (_.kind.eql(.Array)) {
            if (std.mem.eql(u8, key, "length")) return Value{ Number: @floatFromInt(_.elements.items.len) };
            if (idx := EvalObject.index_of_key(key)) {
                return if (idx < _.elements.items.len) _.elements.items[idx].clone(allocator)? else .Undefined;
            }
            return .Unknown;
        }
        for (prop of _.properties.items) {
            if (std.mem.eql(u8, prop.key.items, key)) return prop.value.clone(allocator);
        }
        if (_.kind.eql(.Unseen) || is_in_object_prototype(key)) return .Unknown;
        return .Undefined;
    }

    fn set(*_, key: []const u8, move value: Value)! {
        if (_.kind.eql(.Array)) {
            if (idx := EvalObject.index_of_key(key)) {
                if (idx < _.elements.items.len) {
                    _.elements.items[idx].~init();
                    _.elements.items[idx] = move value;
                } else if (idx == _.elements.items.len) {
                    _.elements.append(move value)?;
                } else {
                    drop(move value);
                    _.is_open = true;
                }
            } else {
                drop(move value);
                _.is_open = true;
            }
        } else {
            let found_idx: usize? = null;
            let i: usize = 0;
            while (i < _.properties.items.len) : (i += 1) {
                if (std.mem.eql(u8, _.properties.items[i].key.items, key)) { found_idx = i; break; }
            }
            if (idx := found_idx) {
                _.properties.items[idx].value.~init();
                _.properties.items[idx].value = move value;
            } else {
                let key_copy = std.array_list.Managed(u8).init(_.allocator);
                errdefer key_copy.deinit();
                key_copy.appendSlice(key)?;
                _.properties.append(ObjectProperty{ key: key_copy, value: move value })?;
            }
        }
    }

    fn keys(allocator: std.mem.Allocator): (std.array_list.Managed(std.array_list.Managed(u8))?)! {
        if (_.is_open || _.kind.eql(.Unseen)) return null;
        let out = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        errdefer { for (*k of out.items) k.deinit(); out.deinit(); }
        if (_.kind.eql(.Array)) {
            let i: usize = 0;
            while (i < _.elements.items.len) : (i += 1) {
                let buf = std.array_list.Managed(u8).init(allocator);
                errdefer buf.deinit();
                let tmp: [32]u8 = undefined;
                const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{i}) catch return null;
                buf.appendSlice(formatted)?;
                out.append(buf)?;
            }
            return out;
        }
        for (prop of _.properties.items) {
            if (is_array_index(prop.key.items)) {
                for (*k of out.items) k.deinit();
                out.deinit();
                return null;
            }
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice(prop.key.items)?;
            out.append(buf)?;
        }
        return out;
    }
}
