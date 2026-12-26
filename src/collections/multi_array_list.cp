// Source: bun-v1.5.0 src/collections/multi_array_list.rs | Eco: standalone
import builtin from "builtin";
import bun from "bun";
import std from "std";
import index_sort from "./index_sort.cp";

const assert = bun.assert;
const meta = std.meta;
const mem = std.mem;
const Allocator = mem.Allocator;

pub struct ErrDeinitAllocGuard<T> {
    ptr: *T!,
    gpa: Allocator,
    ~errinit() {
        unsafe { _.ptr.deinit(_.gpa); }
    }
}

fn MultiArrayListUnionElem(comptime T: type, comptime u: std.builtin.Type.Union): type {
    const empty_decls: []const std.builtin.Type.Declaration = [];
    const BareType = @Type(std.builtin.Type{
        @"union": {
            layout: u.layout,
            tag_type: null,
            fields: u.fields,
            decls: empty_decls,
        },
    });
    const TagType = u.tag_type ?? @compileError("MultiArrayList does not support untagged unions");

    return struct {
        const Self = @This();
        pub const Bare = BareType;
        pub const Tag = TagType;
        tags: Tag;
        data: Bare;

        pub static fn fromT(outer: T): Self {
            const tag = meta.activeTag(outer);
            return Self{
                tags: tag,
                data: switch (tag) {
                    inline else => |t| blk: {
                        const tv: Tag = t;
                        const name = @tagName(tv);
                        break :blk @unionInit(Bare, name, @field(outer, name));
                    },
                },
            };
        }
        pub static fn toT(tag: Tag, bare: Bare): T {
            return switch (tag) {
                inline else => |t| blk: {
                    const tv: Tag = t;
                    const name = @tagName(tv);
                    break :blk @unionInit(T, name, @field(bare, name));
                },
            };
        }
    };
}

fn MultiArrayListElem(comptime T: type): type {
    return switch (@typeInfo(T)) {
        .@"struct" => T,
        .@"union" u => MultiArrayListUnionElem(T, u),
        else => @compileError("MultiArrayList only supports structs and tagged unions"),
    };
}

fn PtrTo(comptime FieldT: type): type {
    return @FieldType(struct { p: *FieldT }, "p");
}

fn MultiArrayListSlice(
    comptime T: type,
    comptime ListSelf: type,
    comptime Elem: type,
    comptime Field: type,
    comptime Entry: type,
    comptime fields: auto,
    comptime sizes: auto,
): type {
    const PtrsArray = [fields.len][*]u8;

    return struct {
        const Slice = @This();

        /// This array is indexed by the field index which can be obtained
        /// by using @intFromEnum() on the Field enum
        ptrs: PtrsArray;
        len: usize;
        capacity: usize;

        pub static fn initEmpty(): Slice {
            return Slice{
                ptrs: undefined,
                len: 0,
                capacity: 0,
            };
        }

        pub const empty: Slice = initEmpty();

        pub static fn FieldType(comptime field: Field): type {
            return @FieldType(Elem, @tagName(field));
        }

        pub fn items(comptime field: Field): []FieldType(field) {
            const F = FieldType(field);
            if (_.capacity == 0) {
                let empty_arr: [0]F = undefined;
                return empty_arr[0..0];
            }
            const byte_ptr = _.ptrs[@intFromEnum(field)];
            unsafe {
                const casted_ptr: [*]F! = if (@sizeOf(F) == 0)
                    undefined
                else
                    @ptrCast(@alignCast(byte_ptr));
                return casted_ptr[0.._.len];
            }
        }

        pub fn set(*_, index: usize, elem: T) {
            const e = switch (@typeInfo(T)) {
                .@"struct" => elem,
                .@"union" => Elem.fromT(elem),
                else => unreachable,
            };
            inline for (i of 0..fields.len) {
                _.items(@as(Field, @enumFromInt(i)))[index] = @field(e, fields[i].name);
            }
        }

        pub fn get(index: usize): T {
            let result: Elem = undefined;
            inline for (i of 0..fields.len) {
                @field(result, fields[i].name) = _.items(@as(Field, @enumFromInt(i)))[index];
            }
            return switch (@typeInfo(T)) {
                .@"struct" => result,
                .@"union" => Elem.toT(result.tags, result.data),
                else => unreachable,
            };
        }

        pub fn toMultiArrayList(): ListSelf {
            if (_.ptrs.len == 0 || _.capacity == 0) {
                return ListSelf{};
            }
            const unaligned_ptr = _.ptrs[sizes.fields[0]];
            unsafe {
                const aligned_ptr: [*]align(@alignOf(Elem)) u8 = @alignCast(unaligned_ptr);
                return ListSelf{
                    bytes: aligned_ptr,
                    len: _.len,
                    capacity: _.capacity,
                };
            }
        }

        pub fn deinit(*_, gpa: Allocator) {
            let other = _.toMultiArrayList();
            other.deinit(gpa);
            _.* = undefined;
        }

        /// This function is used in the debugger pretty formatters in tools/ to fetch the
        /// child field order and entry type to facilitate fancy debug printing for this type.
        pub fn dbHelper(*_, child: *Elem, field: *Field, entry: *Entry) {
            const self_ref = _;
            * = self_ref;
            * = child;
            * = field;
            * = entry;
        }
    };
}

fn MultiArrayListSortContext(
    comptime Ctx: type,
    comptime Slice: type,
    comptime Field: type,
    comptime fields: auto,
): type {
    return struct {
        sub_ctx: Ctx;
        slice: Slice;

        pub fn swap(a_index: usize, b_index: usize) {
            inline for (i of 0..fields.len) {
                const field_info = fields[i];
                if (@sizeOf(field_info.type) != 0) {
                    const field: Field = @enumFromInt(i);
                    const ptr = _.slice.items(field);
                    mem.swap(field_info.type, &ptr[a_index], &ptr[b_index]);
                }
            }
        }

        pub fn lessThan(a_index: usize, b_index: usize): bool {
            return _.sub_ctx.lessThan(a_index, b_index);
        }
    };
}

struct SortCtx {}

struct SizeData {
    size: usize;
    size_index: usize;
    alignment: usize;

    pub static fn lessThan(context: SortCtx, lhs: SizeData, rhs: SizeData): bool {
        * = context;
        return lhs.alignment > rhs.alignment;
    }
}

fn MultiArrayListSizes(comptime N: usize): type {
    return struct {
        bytes: [N]usize;
        fields: [N]usize;
    };
}

/// Copy of `std.MultiArrayList` with `zero`, `memoryCost`, `columnBytes`, `sortByColumn`.
pub fn MultiArrayList(comptime T: type): type {
    const ElemType = MultiArrayListElem(T);
    const FieldEnum = meta.FieldEnum(ElemType);
    const elem_fields = meta.fields(ElemType);

    const computed_sizes = blk: {
        let data: [SizeData; elem_fields.len] = undefined;
        for (i of 0..elem_fields.len) {
            const field_info = elem_fields[i];
            data[i] = SizeData{
                size: @sizeOf(field_info.type),
                size_index: usize(i),
                alignment: if (@sizeOf(field_info.type) == 0) 1 else field_info.alignment,
            };
        }
        @setEvalBranchQuota(3 * elem_fields.len * std.math.log2(elem_fields.len));
        mem.sort(SizeData, &data, SortCtx{}, SizeData.lessThan);
        let sizes_bytes: [usize; elem_fields.len] = undefined;
        let field_indexes: [usize; elem_fields.len] = undefined;
        for (i of 0..data.len) {
            const elem = data[i];
            sizes_bytes[i] = elem.size;
            field_indexes[i] = elem.size_index;
        }
        const SizesT = MultiArrayListSizes(elem_fields.len);
        break :blk SizesT{
            bytes: sizes_bytes,
            fields: field_indexes,
        };
    };

    const EntryType = entry: {
        @setEvalBranchQuota(100000);
        let entry_fields: [std.builtin.Type.StructField; elem_fields.len] = undefined;
        for (idx of 0..computed_sizes.fields.len) {
            const i = computed_sizes.fields[idx];
            entry_fields[idx] = std.builtin.Type.StructField{
                name: std.fmt.comptimePrint("{s}_ptr", [elem_fields[i].name]),
                type: PtrTo(elem_fields[i].type),
                default_value_ptr: null,
                is_comptime: elem_fields[i].is_comptime,
                alignment: elem_fields[i].alignment,
            };
        }
        const empty_decls: []const std.builtin.Type.Declaration = [];
        break :entry @Type(std.builtin.Type{
            @"struct": {
                layout: .@"extern",
                fields: &entry_fields,
                decls: empty_decls,
                is_tuple: false,
            },
        });
    };

    const init_cap = init: {
        let max: usize = 1;
        for (field of elem_fields) max = @max(max, @sizeOf(field.type));
        break :init @as(usize, @max(1, std.atomic.cache_line / max));
    };

    const elem_bytes_sum: usize = blk: {
        let sum: usize = 0;
        for (size of computed_sizes.bytes) sum += size;
        break :blk sum;
    };

    return struct {
        bytes: [*]align(@alignOf(T)) u8 = undefined;
        len: usize = 0;
        capacity: usize = 0;
        #allocator: bun.safety.CheckedAllocator = bun.safety.CheckedAllocator{};

        const Self = @This();

        pub static fn initEmpty(): Self {
            return Self{
                bytes: undefined,
                len: 0,
                capacity: 0,
            };
        }

        pub const empty: Self = initEmpty();

        const Elem = ElemType;
        pub const Field = FieldEnum;
        const fields = elem_fields;
        const sizes = computed_sizes;
        const Entry = EntryType;
        const init_capacity = init_cap;

        /// A MultiArrayList.Slice contains cached start pointers for each field in the list.
        /// These pointers are not normally stored to reduce the size of the list in memory.
        /// If you are accessing multiple fields, call slice() first to compute the pointers,
        /// and then get the field arrays from the slice.
        pub const Slice = MultiArrayListSlice(T, Self, Elem, Field, Entry, fields, sizes);

        /// Release all allocated memory.
        pub fn deinit(*_, gpa: Allocator) {
            _.#allocator.assertEq(gpa);
            unsafe { gpa.free(_.allocatedBytes()); }
            _.* = undefined;
        }

        /// The caller owns the returned memory. Empties this MultiArrayList.
        pub fn toOwnedSlice(*_): Slice {
            const result = _.slice();
            _.* = Self{};
            return result;
        }

        /// Compute pointers to the start of each field of the array.
        /// If you need to access multiple fields, calling this may
        /// be more efficient than calling `items()` multiple times.
        pub fn slice(): Slice {
            let result: Slice = Slice{
                ptrs: undefined,
                len: _.len,
                capacity: _.capacity,
            };
            let ptr: [*]u8! = _.bytes;
            for (idx of 0..sizes.bytes.len) {
                const field_size = sizes.bytes[idx];
                const i = sizes.fields[idx];
                result.ptrs[i] = ptr;
                unsafe {
                    ptr += field_size * _.capacity;
                }
            }
            return result;
        }

        /// Get the slice of values for a specified field.
        /// If you need multiple fields, consider calling slice()
        /// instead.
        pub fn items(comptime field: Field): []FieldType(field) {
            return _.slice().items(field);
        }

        /// Raw byte view of column `field_index` (declaration order), for serializers.
        pub fn columnBytes(field_index: usize): []const u8 {
            const slices = _.slice();
            inline for (i of 0..fields.len) {
                if (i == field_index) unsafe { return slices.ptrs[i][0 .. _.len * @sizeOf(fields[i].type)]; }
            }
            unreachable;
        }
        /// Mutable raw byte view of column `field_index` (declaration order), for deserializers.
        pub fn columnBytesMut(*_, field_index: usize): []u8 {
            const slices = _.slice();
            inline for (i of 0..fields.len) {
                if (i == field_index) unsafe { return slices.ptrs[i][0 .. _.len * @sizeOf(fields[i].type)]; }
            }
            unreachable;
        }
        /// Swap two rows across all columns.
        pub fn swapRows(*_, a_index: usize, b_index: usize) {
            const slices = _.slice();
            inline for (i of 0..fields.len) {
                if (@sizeOf(fields[i].type) != 0) {
                    const ptr = slices.items(@as(Field, @enumFromInt(i)));
                    mem.swap(fields[i].type, &ptr[a_index], &ptr[b_index]);
                }
            }
        }

        /// Overwrite one array element with new data.
        pub fn set(*_, index: usize, elem: T) {
            let slices = _.slice();
            slices.set(index, elem);
        }

        /// Obtain all the data for one array element.
        pub fn get(index: usize): T {
            return _.slice().get(index);
        }

        /// Extend the list by 1 element. Allocates more memory as necessary.
        pub fn append(*_, gpa: Allocator, elem: T): ! {
            _.#allocator.set(gpa);
            _.ensureUnusedCapacity(gpa, 1)?;
            _.appendAssumeCapacity(elem);
        }

        /// Extend the list by 1 element, but asserting `self.capacity`
        /// is sufficient to hold an additional item.
        pub fn appendAssumeCapacity(*_, elem: T) {
            assert(_.len < _.capacity);
            _.len += 1;
            _.set(_.len - 1, elem);
        }

        /// Extend the list by 1 element, returning the newly reserved
        /// index with uninitialized data.
        /// Allocates more memory as necesasry.
        pub fn addOne(*_, allocator: Allocator): usize ! Allocator.Error {
            _.#allocator.set(allocator);
            _.ensureUnusedCapacity(allocator, 1)?;
            return _.addOneAssumeCapacity();
        }

        /// Extend the list by 1 element, asserting `self.capacity`
        /// is sufficient to hold an additional item.  Returns the
        /// newly reserved index with uninitialized data.
        pub fn addOneAssumeCapacity(*_): usize {
            assert(_.len < _.capacity);
            const index = _.len;
            _.len += 1;
            return index;
        }

        /// Remove and return the last element from the list, or return `null` if list is empty.
        /// Invalidates pointers to fields of the removed element.
        pub fn pop(*_): T? {
            if (_.len == 0) return null;
            const val = _.get(_.len - 1);
            _.len -= 1;
            return val;
        }

        /// Inserts an item into an ordered list.  Shifts all elements
        /// after and including the specified index back by one and
        /// sets the given index to the specified element.  May reallocate
        /// and invalidate iterators.
        pub fn insert(*_, gpa: Allocator, index: usize, elem: T): ! {
            _.#allocator.set(gpa);
            _.ensureUnusedCapacity(gpa, 1)?;
            _.insertAssumeCapacity(index, elem);
        }

        /// Inserts an item into an ordered list which has room for it.
        /// Shifts all elements after and including the specified index
        /// back by one and sets the given index to the specified element.
        /// Will not reallocate the array, does not invalidate iterators.
        pub fn insertAssumeCapacity(*_, index: usize, elem: T) {
            assert(_.len < _.capacity);
            assert(index <= _.len);
            _.len += 1;
            const entry = switch (@typeInfo(T)) {
                .@"struct" => elem,
                .@"union" => Elem.fromT(elem),
                else => unreachable,
            };
            const slices = _.slice();
            inline for (field_index of 0..fields.len) {
                const field_info = fields[field_index];
                let field_slice = slices.items(@as(Field, @enumFromInt(field_index)));
                let i: usize = _.len - 1;
                while (i > index) : (i -= 1) {
                    field_slice[i] = field_slice[i - 1];
                }
                field_slice[index] = @field(entry, field_info.name);
            }
        }

        pub fn appendListAssumeCapacity(*_, other: Self) {
            if (other.len == 0) return;
            const offset = _.len;
            _.len += other.len;
            const other_slice = other.slice();
            const this_slice = _.slice();
            inline for (i of 0..fields.len) {
                const field_info = fields[i];
                if (@sizeOf(field_info.type) != 0) {
                    const field = @as(Field, @enumFromInt(i));
                    const dst = this_slice.items(field)[offset..];
                    const src = other_slice.items(field);
                    if (dst.ptr != src.ptr) {
                        @memmove(dst, src);
                    }
                }
            }
        }

        /// Remove the specified item from the list, swapping the last
        /// item in the list into its position.  Fast, but does not
        /// retain list ordering.
        pub fn swapRemove(*_, index: usize) {
            const slices = _.slice();
            inline for (i of 0..fields.len) {
                let field_slice = slices.items(@as(Field, @enumFromInt(i)));
                field_slice[index] = field_slice[_.len - 1];
                field_slice[_.len - 1] = undefined;
            }
            _.len -= 1;
        }

        /// Remove the specified item from the list, shifting items
        /// after it to preserve order.
        pub fn orderedRemove(*_, index: usize) {
            const slices = _.slice();
            inline for (field_index of 0..fields.len) {
                let field_slice = slices.items(@as(Field, @enumFromInt(field_index)));
                let i = index;
                while (i < _.len - 1) : (i += 1) {
                    field_slice[i] = field_slice[i + 1];
                }
                field_slice[i] = undefined;
            }
            _.len -= 1;
        }

        /// Adjust the list's length to `new_len`.
        /// Does not initialize added items, if any.
        pub fn resize(*_, gpa: Allocator, new_len: usize): ! {
            _.#allocator.set(gpa);
            _.ensureTotalCapacity(gpa, new_len)?;
            _.len = new_len;
        }

        /// Attempt to reduce allocated capacity to `new_len`.
        /// If `new_len` is greater than zero, this may fail to reduce the capacity,
        /// but the data remains intact and the length is updated to new_len.
        pub fn shrinkAndFree(*_, gpa: Allocator, new_len: usize) {
            _.#allocator.set(gpa);
            if (new_len == 0) return _.clearAndFree(gpa);

            assert(new_len <= _.capacity);
            assert(new_len <= _.len);

            const other_bytes = unsafe {
                gpa.alignedAlloc(
                    u8,
                    .fromByteUnits(@alignOf(Elem)),
                    capacityInBytes(new_len),
                )
            } catch {
                const self_slice = _.slice();
                inline for (i of 0..fields.len) {
                    const field_info = fields[i];
                    if (@sizeOf(field_info.type) != 0) {
                        const field = @as(Field, @enumFromInt(i));
                        const dest_slice = self_slice.items(field)[new_len..];
                        // We use memset here for more efficient codegen in safety-checked,
                        // valgrind-enabled builds. Otherwise the valgrind client request
                        // will be repeated for every element.
                        @memset(dest_slice, undefined);
                    }
                }
                _.len = new_len;
                return;
            };
            let other = Self{
                bytes: other_bytes.ptr,
                capacity: new_len,
                len: new_len,
            };
            _.len = new_len;
            const self_slice = _.slice();
            const other_slice = other.slice();
            inline for (i of 0..fields.len) {
                const field_info = fields[i];
                if (@sizeOf(field_info.type) != 0) {
                    const field = @as(Field, @enumFromInt(i));
                    @memcpy(other_slice.items(field), self_slice.items(field));
                }
            }
            unsafe { gpa.free(_.allocatedBytes()); }
            _.* = other;
        }

        pub fn clearAndFree(*_, gpa: Allocator) {
            _.#allocator.set(gpa);
            unsafe { gpa.free(_.allocatedBytes()); }
            _.* = Self{};
        }

        /// Reduce length to `new_len`.
        /// Invalidates pointers to elements `items[new_len..]`.
        /// Keeps capacity the same.
        pub fn shrinkRetainingCapacity(*_, new_len: usize) {
            _.len = new_len;
        }

        /// Invalidates all element pointers.
        pub fn clearRetainingCapacity(*_) {
            _.len = 0;
        }

        /// Modify the array so that it can hold at least `new_capacity` items.
        /// Implements super-linear growth to achieve amortized O(1) append operations.
        /// Invalidates element pointers if additional memory is needed.
        pub fn ensureTotalCapacity(*_, gpa: Allocator, new_capacity: usize): void ! Allocator.Error {
            if (_.capacity >= new_capacity) return;
            return _.setCapacity(gpa, growCapacity(_.capacity, new_capacity));
        }

        /// Called when memory growth is necessary. Returns a capacity larger than
        /// minimum that grows super-linearly.
        pub static fn growCapacity(current: usize, minimum: usize): usize {
            let next_cap = current;
            while (true) {
                next_cap = next_cap +| (next_cap / 2 + init_capacity);
                if (next_cap >= minimum)
                    return next_cap;
            }
        }

        /// Modify the array so that it can hold at least `additional_count` **more** items.
        /// Invalidates pointers if additional memory is needed.
        pub fn ensureUnusedCapacity(*_, gpa: Allocator, additional_count: usize): ! {
            _.#allocator.set(gpa);
            return _.ensureTotalCapacity(gpa, _.len + additional_count);
        }

        /// Modify the array so that it can hold exactly `new_capacity` items.
        /// Invalidates pointers if additional memory is needed.
        /// `new_capacity` must be greater or equal to `len`.
        pub fn setCapacity(*_, gpa: Allocator, new_capacity: usize): ! {
            _.#allocator.set(gpa);
            assert(new_capacity >= _.len);
            const new_bytes = unsafe {
                gpa.alignedAlloc(
                    u8,
                    .fromByteUnits(@alignOf(Elem)),
                    capacityInBytes(new_capacity),
                )?
            };
            if (_.len == 0) {
                unsafe { gpa.free(_.allocatedBytes()); }
                _.bytes = new_bytes.ptr;
                _.capacity = new_capacity;
                return;
            }
            let other = Self{
                bytes: new_bytes.ptr,
                capacity: new_capacity,
                len: _.len,
            };
            const self_slice = _.slice();
            const other_slice = other.slice();
            inline for (i of 0..fields.len) {
                const field_info = fields[i];
                if (@sizeOf(field_info.type) != 0) {
                    const field = @as(Field, @enumFromInt(i));
                    @memcpy(other_slice.items(field), self_slice.items(field));
                }
            }
            unsafe { gpa.free(_.allocatedBytes()); }
            _.* = other;
        }

        /// Create a copy of this list with a new backing store,
        /// using the specified allocator.
        pub fn clone(gpa: Allocator): Self! {
            let result = Self{};
            const result_guard = ErrDeinitAllocGuard<Self>{ ptr: unsafe { &result }, gpa: gpa };
            * = result_guard;
            result.ensureTotalCapacity(gpa, _.len)?;
            result.len = _.len;
            const self_slice = _.slice();
            const result_slice = result.slice();
            inline for (i of 0..fields.len) {
                const field_info = fields[i];
                if (@sizeOf(field_info.type) != 0) {
                    const field = @as(Field, @enumFromInt(i));
                    @memcpy(result_slice.items(field), self_slice.items(field));
                }
            }
            return result;
        }

        /// `ctx` has the following method:
        /// `fn lessThan(ctx: @TypeOf(ctx), a_index: usize, b_index: usize) bool`
        fn sortInternal(a: usize, b: usize, ctx: auto, comptime mode: std.sort.Mode) {
            const SortContext = MultiArrayListSortContext(@TypeOf(ctx), Slice, Field, fields);
            const sort_context = SortContext{
                sub_ctx: ctx,
                slice: _.slice(),
            };

            switch (mode) {
                .stable => mem.sortContext(a, b, sort_context),
                .unstable => mem.sortUnstableContext(a, b, sort_context),
            }
        }

        pub fn sort(ctx: auto) { _.sortInternal(0, _.len, ctx, .stable); }
        pub fn sortSpan(a: usize, b: usize, ctx: auto) { _.sortInternal(a, b, ctx, .stable); }
        pub fn sortUnstable(ctx: auto) { _.sortInternal(0, _.len, ctx, .unstable); }
        pub fn sortSpanUnstable(a: usize, b: usize, ctx: auto) { _.sortInternal(a, b, ctx, .unstable); }

        /// Stable sort by a single column `field` using `index_sort` (1.5.0).
        pub fn sortByColumn(*_, gpa: Allocator, comptime field: Field, context: auto, comptime lessThan: auto): ! {
            if (_.len < 2) return;
            const col = _.items(field);
            const order = index_sort.identity(gpa, _.len)?;
            defer unsafe { gpa.free(order); }
            const ColCtx = struct {
                col: []const FieldType(field),
                inner: @TypeOf(context),
                static fn lt(ctx: @This(), a: u32, b: u32): bool { return lessThan(ctx.inner, ctx.col[a], ctx.col[b]); }
            };
            index_sort.sortIndices(order, ColCtx{ col: col, inner: context }, ColCtx.lt);
            let start: usize = 0;
            while (start < order.len) : (start += 1) {
                let place = start;
                while (true) {
                    const src_idx: usize = order[place];
                    order[place] = @intCast(place);
                    if (src_idx == start) break;
                    _.swapRows(place, src_idx);
                    place = src_idx;
                }
            }
        }

        pub static fn capacityInBytes(capacity: usize): usize {
            return elem_bytes_sum * capacity;
        }

        fn allocatedBytes(): []align(@alignOf(Elem)) u8 {
            unsafe {
                return _.bytes[0..capacityInBytes(_.capacity)];
            }
        }

        /// Returns the amount of memory used by this list, in bytes.
        pub fn memoryCost(): usize {
            return capacityInBytes(_.capacity);
        }

        /// Zero-initialize all allocated memory.
        pub fn zero() {
            @memset(_.allocatedBytes(), 0);
        }

        pub static fn FieldType(comptime field: Field): type {
            return @FieldType(Elem, @tagName(field));
        }

        /// This function is used in the debugger pretty formatters in tools/ to fetch the
        /// child field order and entry type to facilitate fancy debug printing for this type.
        fn dbHelper(*_, child: *Elem, field: *Field, entry: *Entry) {
            const self_ref = _;
            * = self_ref;
            * = child;
            * = field;
            * = entry;
            if (comptime (builtin.zig_backend == .stage2_llvm && !builtin.strip_debug_info)) {
                * = Slice.dbHelper;
            }
        }
    };
}
