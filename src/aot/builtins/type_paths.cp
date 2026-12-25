// Source: bun-v1.5.0 src/aot/builtins/type_paths.rs | Eco: standalone

import table from "./table.cp";

pub const BuiltinClass = table.BuiltinClass;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const ClassData = table.ClassData;
pub const Platforms = table.Platforms;
pub const TypeName = table.TypeName;

pub type StaticNames = []const string;

pub struct BuiltinClassIndex { raw: u32 }
pub struct BuiltinValueIndex { raw: u32 }
pub struct BuiltinTypeClass { cls: BuiltinClassIndex, type_name: u32 }
pub enum Denotation: u8 { Exact, View }

pub struct BuiltinTypePath {
    cls: BuiltinClassIndex,
    type_name: u32,
    module: string?,
    names: StaticNames,
    denotation: Denotation,
}

pub struct BuiltinValuePath { value: BuiltinValueIndex, module: string?, names: []const string }
struct SplitModuleResult { module: string?, rest: StaticNames }

fn split_module(path: StaticNames): SplitModuleResult {
    if (path.len > 0 && table.module_by_specifier(path[0]) != null) {
        return SplitModuleResult{ module: path[0], rest: path[1..] };
    }
    return SplitModuleResult{ module: null, rest: path };
}

fn declared_denotation(data: *const ClassData, name: *const TypeName): Denotation {
    return if (data.has_instance_test && !name.is_view) .Exact else .View;
}

pub fn builtin_type_paths(allocator: std.mem.Allocator): std.array_list.Managed(BuiltinTypePath)! {
    let paths = std.array_list.Managed(BuiltinTypePath).init(allocator);
    errdefer paths.deinit();
    for (cls of BuiltinClass.ALL) {
        const data = table.class_data(cls);
        let type_name: u32 = 0;
        for (name of data.type_names) {
            const split = split_module(name.path);
            paths.append(BuiltinTypePath{
                cls: BuiltinClassIndex{ raw: cls.to_wire() },
                type_name: type_name,
                module: split.module,
                names: split.rest,
                denotation: declared_denotation(data, &name),
            })?;
            type_name += 1;
        }
    }
    return paths;
}

pub fn builtin_class_of(index: BuiltinClassIndex): BuiltinClass? { return BuiltinClass.from_wire(index.raw); }
pub fn builtin_value_of(index: BuiltinValueIndex): BuiltinId? { return BuiltinId.from_wire(index.raw); }

pub fn type_name_of(target: BuiltinTypeClass): (*const TypeName)? {
    const cls = builtin_class_of(target.cls);
    if (cls == null) return null;
    const data = table.class_data(cls.?);
    const idx = usize(target.type_name);
    return if (idx < data.type_names.len) &data.type_names[idx] else null;
}

struct ValueSpan { id: BuiltinId, module: string?, first_name: u32, name_count: u32 }

fn can_have_call_signatures(kind: BuiltinKind): bool {
    return switch (kind) { .Namespace, .Prototype, .Constant, .NativeBinding => false, else => true };
}

struct PublishedPath {
    module: string?,
    reversed_names: [8]string,
    len: usize = 0,

    fn push(*_, name: string) {
        if (_.len < _.reversed_names.len) {
            _.reversed_names[_.len] = name;
            _.len += 1;
        }
    }
}

fn find_published_path(id: BuiltinId): PublishedPath? {
    let result = PublishedPath{ module: null, reversed_names: undefined, len: 0 };
    let member = id;
    while (true) {
        const item = table.entry(member);
        const holder = item.holder;
        if (holder == null) {
            const mod_id = item.module;
            if (mod_id == null) return null;
            result.module = table.module_data(mod_id.?).specifier;
            return result;
        }
        if (table.is_symbol_name(item.name) || table.entry(holder.?).kind == .Prototype) return null;
        const text = table.text_of_name(item.name);
        if (!std.unicode.utf8ValidateSlice(text)) return null;
        result.push(text);
        if (holder.? == .GlobalThis) {
            result.module = null;
            return result;
        }
        member = holder.?;
    }
}

fn valueSpanLessThan(ctx: void, lhs: ValueSpan, rhs: ValueSpan): bool {
    * = ctx;
    return lhs.id.to_wire() < rhs.id.to_wire();
}

pub struct BuiltinValuePaths {
    names: std.array_list.Managed(string),
    values: std.array_list.Managed(ValueSpan),

    ~init() {
        _.names.deinit();
        _.values.deinit();
    }

    static fn collect(allocator: std.mem.Allocator, platform: Platforms): BuiltinValuePaths! {
        let out = BuiltinValuePaths{
            names: std.array_list.Managed(string).init(allocator),
            values: std.array_list.Managed(ValueSpan).init(allocator),
        };
        errdefer out.names.deinit();
        errdefer out.values.deinit();
        for (id of BuiltinId.ALL) {
            if (!can_have_call_signatures(table.entry(id).kind) || !table.exists_on(id, platform)) continue;
            const pub_path = find_published_path(id);
            if (pub_path == null) continue;
            const found = pub_path.?;
            if (found.len == 0) continue;
            out.values.append(ValueSpan{
                id: id, module: found.module,
                first_name: u32(out.names.items.len), name_count: u32(found.len),
            })?;
            let i: usize = found.len;
            while (i > 0) {
                i -= 1;
                out.names.append(found.reversed_names[i])?;
            }
        }
        out.add_members_under_second_names(platform)?;
        const empty_ctx: void = undefined;
        std.mem.sort(ValueSpan, out.values.items, empty_ctx, valueSpanLessThan);
        return out;
    }

    fn add_members_under_second_names(*_, platform: Platforms)! {
        for (second_name of BuiltinId.ALL) {
            const object = table.entry(second_name).same_object_as;
            if (object == null || !table.exists_on(second_name, platform)) continue;
            const pub_path = find_published_path(second_name);
            if (pub_path == null) continue;
            const found = pub_path.?;
            for (m of table.members(object.?)) {
                const item = table.entry(m);
                if (!can_have_call_signatures(item.kind) || !table.exists_on(m, platform) || table.is_symbol_name(item.name)) continue;
                const text = table.text_of_name(item.name);
                if (!std.unicode.utf8ValidateSlice(text)) continue;
                _.values.append(ValueSpan{
                    id: m, module: found.module,
                    first_name: u32(_.names.items.len), name_count: u32(found.len + 1),
                })?;
                let i: usize = found.len;
                while (i > 0) {
                    i -= 1;
                    _.names.append(found.reversed_names[i])?;
                }
                _.names.append(text)?;
            }
        }
    }

    fn paths(allocator: std.mem.Allocator): std.array_list.Managed(BuiltinValuePath)! {
        let list = std.array_list.Managed(BuiltinValuePath).init(allocator);
        errdefer list.deinit();
        for (val of _.values.items) {
            const start = usize(val.first_name);
            const count = usize(val.name_count);
            list.append(BuiltinValuePath{
                value: BuiltinValueIndex{ raw: val.id.to_wire() },
                module: val.module,
                names: _.names.items[start .. start + count],
            })?;
        }
        return list;
    }
}
