// Source: bun-v1.5.0 src/jsc/bindgen.rs | Eco: bun-only
pub struct ManagedDeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

pub struct UnmanagedDeinitGuard<T> {
    ptr: *T!,
    allocator: std.mem.Allocator,
    ~init() {
        unsafe { _.ptr.deinit(_.allocator); }
    }
}

pub fn BindgenTrivial(comptime T: type): type {
    return struct {
        pub const ZigType = T;
        pub const ExternType = T;

        pub static fn convertFromExtern(extern_value: ExternType): ZigType {
            return extern_value;
        }
    };
}

pub const BindgenBool = BindgenTrivial(bool);
pub const BindgenU8 = BindgenTrivial(u8);
pub const BindgenI8 = BindgenTrivial(i8);
pub const BindgenU16 = BindgenTrivial(u16);
pub const BindgenI16 = BindgenTrivial(i16);
pub const BindgenU32 = BindgenTrivial(u32);
pub const BindgenI32 = BindgenTrivial(i32);
pub const BindgenU64 = BindgenTrivial(u64);
pub const BindgenI64 = BindgenTrivial(i64);
pub const BindgenF64 = BindgenTrivial(f64);
pub const BindgenRawAny = BindgenTrivial(jsc.JSValue);

pub struct BindgenStrongAny {
    pub const ZigType = jsc.Strong;
    pub const ExternType = (*jsc.Strong.Impl)?;
    pub const OptionalZigType = ZigType.Optional;
    pub const OptionalExternType = ExternType;

    static fn convertFromExtern(extern_value: ExternType): ZigType {
        return .{ @"impl": extern_value.? };
    }

    static fn convertOptionalFromExtern(extern_value: OptionalExternType): OptionalZigType {
        return .{ @"impl": extern_value };
    }
}

/// This represents both `IDLNull` and `IDLMonostateUndefined`.
pub struct BindgenNull {
    pub const ZigType = void;
    pub const ExternType = u8;

    static fn convertFromExtern(extern_value: ExternType): ZigType {
        * = extern_value;
    }
}

pub fn BindgenOptional(comptime Child: type): type {
    return struct {
        pub const ZigType = if (@hasDecl(Child, "OptionalZigType"))
            Child.OptionalZigType
        else
            ?Child.ZigType;

        pub const ExternType = if (@hasDecl(Child, "OptionalExternType"))
            Child.OptionalExternType
        else
            ExternTaggedUnion(&.{ u8, Child.ExternType });

        pub static fn convertFromExtern(extern_value: ExternType): ZigType {
            if (comptime @hasDecl(Child, "OptionalExternType")) {
                return Child.convertOptionalFromExtern(extern_value);
            }
            if (extern_value.tag == 0) {
                return @as(ZigType, null);
            }
            bun.assert_eql(extern_value.tag, 1);
            return Child.convertFromExtern(@field(extern_value.data, "1"));
        }
    };
}

pub struct BindgenString {
    pub const ZigType = bun.string.WTFString;
    pub const ExternType = bun.string.WTFStringImpl?;
    pub const OptionalZigType = ZigType.Optional;
    pub const OptionalExternType = ExternType;

    static fn convertFromExtern(extern_value: ExternType): ZigType {
        return .adopt(extern_value.?);
    }

    static fn convertOptionalFromExtern(extern_value: OptionalExternType): OptionalZigType {
        return .adopt(extern_value);
    }
}

pub fn BindgenUnion(comptime children: []const type): type {
    let tagged_field_types: [type; children.len] = undefined;
    let untagged_field_types: [type; children.len] = undefined;
    let i: usize = 0;
    while (i < children.len) : (i += 1) {
        tagged_field_types[i] = children[i].ZigType;
        untagged_field_types[i] = children[i].ExternType;
    }

    const tagged_field_types_const = tagged_field_types;
    const untagged_field_types_const = untagged_field_types;
    const zig_type = bun.@"meta".TaggedUnion(&tagged_field_types_const);
    const extern_type = ExternTaggedUnion(&untagged_field_types_const);
    const union_fields = @typeInfo(zig_type).@"union".fields;

    return struct {
        pub const ZigType = zig_type;
        pub const ExternType = extern_type;

        pub static fn convertFromExtern(extern_value: ExternType): ZigType {
            const tag: std.@"meta".Tag(ZigType) = @enumFromInt(extern_value.tag);
            return switch (tag) {
                inline else => |t| @unionInit(
                    ZigType,
                    union_fields[@intFromEnum(t)].name,
                    children[@intFromEnum(t)].convertFromExtern(
                        @field(extern_value.data, union_fields[@intFromEnum(t)].name),
                    ),
                ),
            };
        }
    };
}

pub fn ExternTaggedUnion(comptime field_types: []const type): type {
    if (field_types.len > std.math.maxInt(u8)) {
        @compileError("too many union fields");
    }
    return extern struct {
        data: ExternUnion(field_types),
        tag: u8,
    };
}

fn ExternUnion(comptime field_types: []const type): type {
    const info = @typeInfo(bun.@"meta".TaggedUnion(field_types));
    return @Type(.{
        .@"union" = .{
            .layout = .@"extern",
            .tag_type = null,
            .fields = info.@"union".fields,
            .decls = &.{},
        },
    });
}

pub fn BindgenArray(comptime Child: type): type {
    return struct {
        pub const ZigType = bun.collections.ArrayListDefault(Child.ZigType);
        pub const ExternType = ExternArrayList(Child.ExternType);

        pub static fn convertFromExtern(extern_value: ExternType): ZigType {
            const length: usize = extern_value.length;
            const capacity: usize = extern_value.capacity;

            if (extern_value.data == null) {
                return .init();
            }
            const data = extern_value.data.?;
            bun.assertf(
                length <= capacity,
                "length ({d}) should not exceed capacity ({d})",
                .{ length, capacity },
            );
            const raw_alloc = if (bun.use_mimalloc) bun.default_allocator else std.heap.raw_c_allocator;
            let managed = std.array_list.Managed(Child.ExternType){
                items: unsafe { data[0..length] },
                capacity: capacity,
                allocator: raw_alloc,
            };

            if (comptime !bun.use_mimalloc) {
                // Don't reuse memory in this case; it would be freed by the wrong allocator.
            } else if (comptime Child.ZigType == Child.ExternType) {
                return .fromUnmanaged(.{}, managed.moveToUnmanaged());
            } else if (comptime @sizeOf(Child.ZigType) <= @sizeOf(Child.ExternType) &&
                @alignOf(Child.ZigType) <= bun.allocators.mimalloc.MI_MAX_ALIGN_SIZE)
            {
                // We can reuse the allocation, but we still need to convert the elements.
                let storage: []u8 = unsafe { @ptrCast(managed.allocatedSlice()) };

                // Convert the elements.
                let i: usize = 0;
                while (i < length) : (i += 1) {
                    // Zig doesn't have a formal aliasing model, so we should be maximally
                    // pessimistic.
                    let old_elem: Child.ExternType = undefined;
                    @memcpy(
                        std.mem.asBytes(&old_elem),
                        storage[i * @sizeOf(Child.ExternType) ..][0..@sizeOf(Child.ExternType)],
                    );
                    const new_elem = Child.convertFromExtern(old_elem);
                    @memcpy(
                        storage[i * @sizeOf(Child.ZigType) ..][0..@sizeOf(Child.ZigType)],
                        std.mem.asBytes(&new_elem),
                    );
                }

                const new_size_is_multiple =
                    @sizeOf(Child.ExternType) % @sizeOf(Child.ZigType) == 0;
                const new_capacity = if (new_size_is_multiple)
                    capacity * (@sizeOf(Child.ExternType) / @sizeOf(Child.ZigType))
                else blk: {
                    const nc = storage.len / @sizeOf(Child.ZigType);
                    const new_alloc_size = nc * @sizeOf(Child.ZigType);
                    if (new_alloc_size != storage.len) {
                        // Allocation isn't a multiple of `@sizeOf(Child.ZigType)`; resize via Managed.
                        let byte_list = std.array_list.Managed(u8).fromOwnedSlice(bun.default_allocator, storage);
                        bun.handleOom(byte_list.resize(new_alloc_size));
                        storage = bun.handleOom(byte_list.toOwnedSlice());
                    }
                    break :blk nc;
                };

                const items_ptr: [*]Child.ZigType = unsafe { @ptrCast(@alignCast(storage.ptr)) };
                let new_managed = std.array_list.Managed(Child.ZigType){
                    items: unsafe { items_ptr[0..length] },
                    capacity: new_capacity,
                    allocator: bun.default_allocator,
                };
                return .fromUnmanaged(.{}, new_managed.moveToUnmanaged());
            }

            const _managed_guard = ManagedDeinitGuard<@TypeOf(managed)>{
                ptr: unsafe { &managed },
            };
            let result = bun.handleOom(ZigType.initCapacity(length));
            for (item of managed.items) {
                result.appendAssumeCapacity(Child.convertFromExtern(item));
            }
            return result;
        }
    };
}

fn ExternArrayList(comptime Child: type): type {
    return extern struct {
        data: [*]Child?,
        length: c_uint,
        capacity: c_uint,
    };
}

fn BindgenExternalShared(comptime T: type): type {
    return struct {
        pub const ZigType = bun.ptr.ExternalShared(T);
        pub const ExternType = (*T)?;
        pub const OptionalZigType = ZigType.Optional;
        pub const OptionalExternType = ExternType;

        pub static fn convertFromExtern(extern_value: ExternType): ZigType {
            return .adopt(extern_value.?);
        }

        pub static fn convertOptionalFromExtern(extern_value: OptionalExternType): OptionalZigType {
            return .adopt(extern_value);
        }
    };
}

pub const BindgenArrayBuffer = BindgenExternalShared(jsc.JSCArrayBuffer);
pub const BindgenBlob = BindgenExternalShared(webcore.Blob);

import bun from "bun";

const jsc = bun.bun_js.jsc;
const webcore = bun.bun_js.webcore;
