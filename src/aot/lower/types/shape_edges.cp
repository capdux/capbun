// Source: bun-v1.5.0 src/aot/lower/types/shape_edges.rs | Eco: decouple

import builtins_type_paths from "../../builtins/type_paths.cp";

pub const CheckerTypeId = u32;

pub enum EdgeKind {
    Transparent,
    Contents,
}

pub struct TypeEdge {
    kind: EdgeKind,
    target: CheckerTypeId,
}

pub struct TypeEdges {
    items: std.array_list.Managed(TypeEdge),

    static fn init(allocator: std.mem.Allocator): TypeEdges {
        return TypeEdges{
            items: std.array_list.Managed(TypeEdge).init(allocator),
        };
    }

    ~init() {
        _.items.deinit();
    }

    fn push(*_, item: TypeEdge)! {
        _.items.append(item)?;
    }

    fn slice(): []const TypeEdge {
        return _.items.items;
    }

    fn len(): usize {
        return _.items.items.len;
    }
}

pub fn collect_edges(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
): TypeEdges! {
    let edges = TypeEdges.init(allocator);
    errdefer edges.~init();
    const shape = file.queries.type_shape(ty) catch return edges;
    switch (shape.kind) {
        .Union members => {
            for (member of members) {
                edges.push(edge(EdgeKind.Transparent, member))?;
            }
        }
        .TypeVariable tv => {
            if (constraint := tv.constraint) {
                edges.push(edge(EdgeKind.Transparent, constraint))?;
            }
        }
        .Array a => {
            edges.push(edge(EdgeKind.Contents, a.element))?;
        }
        .Tuple t => {
            for (element of t.elements) {
                switch (element.kind) {
                    .Required, .Optional, .Rest => {
                        edges.push(edge(EdgeKind.Contents, element.ty))?;
                    }
                    .Variadic => {}
                }
            }
        }
        .Builtin b => {
            if (type_name := builtins_type_paths.type_name_of(b.class_id)) {
                const limit = @min(type_name.type_arguments.len, b.arguments.len);
                let idx: usize = 0;
                while (idx < limit) : (idx += 1) {
                    if (type_name.type_arguments[idx] != null) {
                        edges.push(edge(EdgeKind.Contents, b.arguments[idx]))?;
                    }
                }
            }
        }
        .Anything,
        .Never,
        .Undefined,
        .Null,
        .Boolean,
        .BooleanLiteral,
        .Number,
        .NumberLiteral,
        .NumericEnumMember,
        .BigInt,
        .BigIntLiteral,
        .String,
        .StringLiteral,
        .TemplateLiteral,
        .Symbol,
        .Int32,
        .AnyObject,
        .Function,
        .ClassConstructor,
        .Class,
        .ConstructorFunctionInstance,
        .Object,
        => {}
    }
    return move edges;
}

fn edge(kind: EdgeKind, target: CheckerTypeId): TypeEdge {
    return TypeEdge{ kind: kind, target: target };
}

pub const INT32_DECLARATIONS: string = "declare module \"bun\" {\ntype int32 = number & { readonly \"bun.int32\"?: true };\n}\n";

pub fn is_int32_promise_flags(flags: u32, promise_bit: u32): bool {
    return (flags & promise_bit) != 0;
}
