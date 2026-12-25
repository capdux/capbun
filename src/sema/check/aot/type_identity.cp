// Source: bun-v1.5.0 src/sema/check/aot/type_identity.rs | Eco: standalone
//! Stable 128-bit identity for AOT object layouts and their source origins.

import lanes from "./type_identity/lanes.cp";

pub const Lanes = lanes.Lanes;
pub const FileId = u32;
pub const ExprId = u32;
pub const TypeNodeId = u32;
pub const Sym = u32;

pub enum ObjectMemberKind: u8 { Property, Method, Getter, Setter }
pub struct UntypedMember { name: []const u8, kind: ObjectMemberKind }

pub struct TypeIdentity {
    pair: [2]u64,

    static fn of_untyped_members(members: []const UntypedMember): TypeIdentity {
        let h = Lanes.start();
        for (m of members) {
            h.add(@as(u64, @intFromEnum(m.kind)));
            h.write(m.name);
        }
        return TypeIdentity{ pair: h.lanes };
    }

    /// Breaks ties by file order without hashing the file id into the digest.
    fn in_file(file: FileId): TypeIdentity {
        const second = ((@as(u64, file) + 1) << 32) | (_.pair[1] & @as(u64, 0xFFFF_FFFF));
        return TypeIdentity{ pair: [_.pair[0], second] };
    }
}

pub struct NodeOrigin { file: FileId, node: TypeNodeId }
pub struct ExprOrigin { file: FileId, expression: ExprId }

pub union(enum) ObjectOrigin {
    Symbol: Sym,
    TypeLiteral: NodeOrigin,
    MappedType: NodeOrigin,
    ObjectLiteral: ExprOrigin,
    Computed,
}
