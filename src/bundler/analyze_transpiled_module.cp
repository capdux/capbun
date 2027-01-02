// Source: bun-v1.5.0 src/bundler/analyze_transpiled_module.rs | Eco: decouple
import bun from "bun";
import std from "std";
import analyze_jsc from "../bundler_jsc/analyze_jsc.zig";

const ArrayListUnmanaged = unsafe { std.ArrayListUnmanaged };
const ArrayHashMapUnmanaged = unsafe { std.ArrayHashMapUnmanaged };
const AutoArrayHashMapUnmanaged = unsafe { std.AutoArrayHashMapUnmanaged };

/// Wire format version for serialized module info bodies (Bun 1.5.0).
pub const BODY_VERSION: u8 = 1;

pub const RequestedTag = struct {
    phase: u8,
    fetch_kind: u8,
};

pub fn requestedTag(tag: u8): RequestedTag! {
    const phase = tag & 0b11;
    if (phase > 2) return error.BadModuleInfo;
    return RequestedTag{
        phase: phase,
        fetch_kind: tag >> 2,
    };
}

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() { unsafe { _.ptr.deinit(); } }
}

struct ErrFreeGuard<T> {
    gpa: std.mem.Allocator,
    slice: T?,
    ~init() { if (s := _.slice) unsafe { _.gpa.free(s); } }
}

struct ErrDestroyGuard<T> {
    gpa: std.mem.Allocator,
    ptr: (*T!)?,
    ~init() { if (p := _.ptr) unsafe { _.gpa.destroy(p); } }
}

pub enum RecordKind: u8 {
    /// var_name
    declared_variable,
    /// let_name
    lexical_variable,
    /// module_name, import_name, local_name
    import_info_single,
    /// module_name, import_name, local_name
    import_info_single_type_script,
    /// module_name, import_name = '*', local_name
    import_info_namespace,
    /// export_name, import_name, module_name
    export_info_indirect,
    /// export_name, local_name, padding (for local => indirect conversion)
    export_info_local,
    /// export_name, module_name
    export_info_namespace,
    /// module_name
    export_info_star,
    _,

    fn len(): !usize {
        return switch (_) {
            .declared_variable, .lexical_variable => 1,
            .import_info_single => 3,
            .import_info_single_type_script => 3,
            .import_info_namespace => 3,
            .export_info_indirect => 3,
            .export_info_local => 3,
            .export_info_namespace => 2,
            .export_info_star => 1,
            else => return error.InvalidRecordKind,
        };
    }
}

@packed(u8) pub struct Flags {
    contains_import_meta: bool = false,
    is_typescript: bool = false,
    has_tla: bool = false,
    _padding: u5 = 0,
}

pub struct AllocatedSlice {
    slice: []const u8,
    allocator: std.mem.Allocator,
}

pub union(enum) Owner {
    module_info: void,
    allocated_slice: AllocatedSlice,
}

struct RemReader {
    rem: []const u8,

    inline fn eat(*_, len: usize): []const u8! {
        if (_.rem.len < len) return error.BadModuleInfo;
        const res = _.rem[0..len];
        _.rem = _.rem[len..];
        return res;
    }

    inline fn eatC(*_, comptime len: usize): (*const [len]u8)! {
        if (_.rem.len < len) return error.BadModuleInfo;
        const res = _.rem[0..len];
        _.rem = _.rem[len..];
        return res;
    }
}

inline fn intWidth(max_value: u32): u8 {
    if (max_value <= std.math.maxInt(u8)) return 1;
    if (max_value <= std.math.maxInt(u16)) return 2;
    return 4;
}

inline fn writeUintLE(writer: auto, width: u8, value: u32)! {
    switch (width) {
        1 => writer.writeByte(@as(u8, @truncate(value)))?,
        2 => writer.writeInt(u16, @as(u16, @truncate(value)), .little)?,
        else => writer.writeInt(u32, value, .little)?,
    }
}

inline fn readUintLE(reader: *RemReader, width: u8): u32! {
    switch (width) {
        1 => {
            const b = reader.eatC(1)?;
            return b[0];
        },
        2 => {
            const b = reader.eatC(2)?;
            return std.mem.readInt(u16, b, .little);
        },
        4 => {
            const b = reader.eatC(4)?;
            return std.mem.readInt(u32, b, .little);
        },
        else => return error.BadModuleInfo,
    }
}

inline fn readUintAt(bytes: []const u8, idx: usize, width: u8): u32 {
    const off = idx * @as(usize, width);
    switch (width) {
        1 => {
            const v = bytes[off];
            return v;
        },
        2 => return std.mem.readInt(u16, bytes[off..][0..2], .little),
        else => return std.mem.readInt(u32, bytes[off..][0..4], .little),
    }
}

inline fn fetchKind(fp: ModuleInfo.FetchParameters): u8 {
    return switch (fp) {
        .none => 0,
        .javascript => 1,
        .webassembly => 2,
        .json => 3,
        else => 4,
    };
}

inline fn writeId(writer: auto, width: u8, table_count: u32, sid: StringID)! {
    const raw: u32 = switch (sid) {
        .star_namespace => table_count,
        .star_default => table_count + 1,
        .star_source => table_count + 2,
        else => @intFromEnum(sid),
    };
    writeUintLE(writer, width, raw)?;
}

const INVALID_STRING_ID: StringID = @enumFromInt(std.math.maxInt(u32) - 4);

inline fn decodeStringId(raw: u32, table_count: u32): StringID {
    if (raw >= table_count) return INVALID_STRING_ID;
    return @enumFromInt(raw);
}

inline fn decodeIdOrSentinel(raw: u32, table_count: u32): StringID {
    if (raw < table_count) return @enumFromInt(raw);
    if (raw == table_count) return .star_namespace;
    if (raw == table_count + 1) return .star_default;
    if (raw == table_count + 2) return .star_source;
    return INVALID_STRING_ID;
}

pub struct ModuleInfoDeserialized {
    strings_buf: []const u8,
    strings_lens: []align(1) const u32,
    requested_modules_keys: []align(1) const StringID,
    requested_modules_values: []align(1) const ModuleInfo.FetchParameters,
    buffer: []align(1) const StringID,
    record_kinds: []align(1) const RecordKind,
    flags: Flags,
    owner: Owner,

    fn deinit(*_) {
        switch (_.owner) {
            .module_info => {
                const mi: *ModuleInfo = @fieldParentPtr("_deserialized", _);
                mi.destroy();
            },
            .allocated_slice alloc_slice => {
                unsafe {
                    alloc_slice.allocator.free(alloc_slice.slice);
                    alloc_slice.allocator.destroy(_);
                }
            },
        }
    }

    static fn create(source: []const u8, gpa: std.mem.Allocator): (*ModuleInfoDeserialized)! {
        let reader = RemReader{ rem: source };

        // String table header: [offset_width, 0, 0, 0], count: u32, offsets, optional pad, blob.
        const st_hdr = reader.eatC(4)?;
        const offset_width = st_hdr[0];
        if ((offset_width != 1 && offset_width != 2 && offset_width != 4) || st_hdr[1] != 0 || st_hdr[2] != 0 || st_hdr[3] != 0) {
            return error.BadModuleInfo;
        }
        const table_count = std.mem.readInt(u32, reader.eatC(4)?, .little);
        * = std.math.add(u32, table_count, 5) catch return error.BadModuleInfo;
        const offsets_count = std.math.add(usize, @as(usize, table_count), 1) catch return error.BadModuleInfo;
        const offsets_bytes_len = std.math.mul(usize, offsets_count, @as(usize, offset_width)) catch return error.BadModuleInfo;
        const offsets_bytes = reader.eat(offsets_bytes_len)?;
        if (offsets_bytes_len % 2 != 0) {
            * = reader.eat(1)?;
        }
        const blob_len = readUintAt(offsets_bytes, @as(usize, table_count), offset_width);
        const blob = reader.eat(blob_len)?;

        let total_strings_bytes: usize = 0;
        let si: usize = 0;
        while (si < @as(usize, table_count)) : (si += 1) {
            const off_i = readUintAt(offsets_bytes, si, offset_width);
            const off_next = readUintAt(offsets_bytes, si + 1, offset_width);
            if (off_i > off_next || off_next > blob_len) return error.BadModuleInfo;
            const entry_len = off_next - off_i;
            if (entry_len < 1 || blob[off_i] != 1) return error.BadModuleInfo;
            total_strings_bytes = std.math.add(usize, total_strings_bytes, entry_len - 1) catch return error.BadModuleInfo;
        }

        // Body header: [flags_byte, id_width, BODY_VERSION, 0], requested_len: u32, record_kinds_len: u32.
        const body_hdr = reader.eatC(4)?;
        const flags: Flags = @bitCast(body_hdr[0]);
        const id_width = body_hdr[1];
        if ((id_width != 1 && id_width != 2 && id_width != 4) || body_hdr[2] != BODY_VERSION || body_hdr[3] != 0) {
            return error.BadModuleInfo;
        }
        const requested_len = std.mem.readInt(u32, reader.eatC(4)?, .little);
        const record_kinds_len = std.mem.readInt(u32, reader.eatC(4)?, .little);
        const record_tags = reader.eat(@as(usize, record_kinds_len))?;
        const requested_tags = reader.eat(@as(usize, requested_len))?;

        let buffer_len: usize = 0;
        for (tag of record_tags) {
            const kind_raw = tag & 0x0f;
            if (kind_raw > 8 || ((tag >> 4) & 0x07) > 4) return error.BadModuleInfo;
            const k: RecordKind = @enumFromInt(kind_raw);
            const klen = k.len() catch return error.BadModuleInfo;
            buffer_len = std.math.add(usize, buffer_len, klen) catch return error.BadModuleInfo;
        }
        for (rtag of requested_tags) {
            const rt = requestedTag(rtag)?;
            if (rt.fetch_kind > 4) return error.BadModuleInfo;
        }

        // Single contiguous backing allocation matching Owner.allocated_slice.
        const strings_lens_bytes = std.math.mul(usize, @as(usize, table_count), 4) catch return error.BadModuleInfo;
        const req_keys_bytes = std.math.mul(usize, @as(usize, requested_len), 4) catch return error.BadModuleInfo;
        const req_vals_bytes = req_keys_bytes;
        const buffer_bytes = std.math.mul(usize, buffer_len, 4) catch return error.BadModuleInfo;
        const kinds_bytes = @as(usize, record_kinds_len);
        let total_alloc: usize = strings_lens_bytes;
        total_alloc = std.math.add(usize, total_alloc, req_keys_bytes) catch return error.BadModuleInfo;
        total_alloc = std.math.add(usize, total_alloc, req_vals_bytes) catch return error.BadModuleInfo;
        total_alloc = std.math.add(usize, total_alloc, buffer_bytes) catch return error.BadModuleInfo;
        total_alloc = std.math.add(usize, total_alloc, kinds_bytes) catch return error.BadModuleInfo;
        total_alloc = std.math.add(usize, total_alloc, total_strings_bytes) catch return error.BadModuleInfo;

        const backing = unsafe { gpa.alloc(u8, total_alloc)? };
        let backing_guard = ErrFreeGuard<[]u8>{ gpa: gpa, slice: backing };
        const res = unsafe { gpa.create(ModuleInfoDeserialized)? };
        let res_guard = ErrDestroyGuard<ModuleInfoDeserialized>{ gpa: gpa, ptr: unsafe { res } };

        let cur: usize = 0;
        let strings_lens_mut = std.mem.bytesAsSlice(u32, backing[cur..][0..strings_lens_bytes]);
        cur += strings_lens_bytes;
        let req_keys_mut = std.mem.bytesAsSlice(StringID, backing[cur..][0..req_keys_bytes]);
        cur += req_keys_bytes;
        let req_vals_mut = std.mem.bytesAsSlice(ModuleInfo.FetchParameters, backing[cur..][0..req_vals_bytes]);
        cur += req_vals_bytes;
        let buffer_mut = std.mem.bytesAsSlice(StringID, backing[cur..][0..buffer_bytes]);
        cur += buffer_bytes;
        let record_kinds_mut = std.mem.bytesAsSlice(RecordKind, backing[cur..][0..kinds_bytes]);
        cur += kinds_bytes;
        let strings_buf_mut = backing[cur..][0..total_strings_bytes];

        let s_off: usize = 0;
        si = 0;
        while (si < @as(usize, table_count)) : (si += 1) {
            const off_i = readUintAt(offsets_bytes, si, offset_width);
            const off_next = readUintAt(offsets_bytes, si + 1, offset_width);
            const slen: usize = off_next - off_i - 1;
            strings_lens_mut[si] = @as(u32, @truncate(slen));
            @memcpy(strings_buf_mut[s_off..][0..slen], blob[off_i + 1 ..][0..slen]);
            s_off += slen;
        }

        let rqi: usize = 0;
        while (rqi < @as(usize, requested_len)) : (rqi += 1) {
            const rt = requestedTag(requested_tags[rqi])?;
            const spec = decodeStringId(readUintLE(&reader, id_width)?, table_count);
            req_keys_mut[rqi] = spec;
            req_vals_mut[rqi] = switch (rt.fetch_kind) {
                0 => .none,
                1 => .javascript,
                2 => .webassembly,
                3 => .json,
                4 => ModuleInfo.FetchParameters.hostDefined(decodeStringId(readUintLE(&reader, id_width)?, table_count)),
                else => return error.BadModuleInfo,
            };
        }

        let bi: usize = 0;
        let ri: usize = 0;
        while (ri < @as(usize, record_kinds_len)) : (ri += 1) {
            const tag = record_tags[ri];
            const k: RecordKind = @enumFromInt(tag & 0x0f);
            const fk = (tag >> 4) & 0x07;
            const same_name = (tag >> 7) != 0;
            record_kinds_mut[ri] = k;
            switch (k) {
                .declared_variable, .lexical_variable => {
                    buffer_mut[bi] = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    bi += 1;
                },
                .import_info_single, .import_info_single_type_script => {
                    const mod_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    const imp_name = decodeIdOrSentinel(readUintLE(&reader, id_width)?, table_count);
                    const loc_name = if (same_name) imp_name else decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    buffer_mut[bi] = mod_name;
                    buffer_mut[bi + 1] = imp_name;
                    buffer_mut[bi + 2] = loc_name;
                    bi += 3;
                },
                .import_info_namespace => {
                    const mod_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    const loc_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    buffer_mut[bi] = mod_name;
                    buffer_mut[bi + 1] = .star_namespace;
                    buffer_mut[bi + 2] = loc_name;
                    bi += 3;
                },
                .export_info_indirect => {
                    const exp_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    const imp_name = decodeIdOrSentinel(readUintLE(&reader, id_width)?, table_count);
                    const mod_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    buffer_mut[bi] = exp_name;
                    buffer_mut[bi + 1] = imp_name;
                    buffer_mut[bi + 2] = mod_name;
                    bi += 3;
                },
                .export_info_local => {
                    const exp_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    const loc_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    buffer_mut[bi] = exp_name;
                    buffer_mut[bi + 1] = loc_name;
                    buffer_mut[bi + 2] = @enumFromInt(std.math.maxInt(u32));
                    bi += 3;
                },
                .export_info_namespace => {
                    const exp_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    const mod_name = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    buffer_mut[bi] = exp_name;
                    buffer_mut[bi + 1] = mod_name;
                    bi += 2;
                },
                .export_info_star => {
                    buffer_mut[bi] = decodeStringId(readUintLE(&reader, id_width)?, table_count);
                    bi += 1;
                },
                else => return error.BadModuleInfo,
            }
            if (fk == 4) {
                * = decodeStringId(readUintLE(&reader, id_width)?, table_count);
            }
        }
        if (reader.rem.len != 0) return error.BadModuleInfo;

        res.* = .{
            .strings_buf = strings_buf_mut,
            .strings_lens = strings_lens_mut,
            .requested_modules_keys = req_keys_mut,
            .requested_modules_values = req_vals_mut,
            .buffer = buffer_mut,
            .record_kinds = record_kinds_mut,
            .flags = flags,
            .owner = .{ .allocated_slice = .{
                .slice = backing,
                .allocator = gpa,
            } },
        };
        backing_guard.slice = null;
        res_guard.ptr = null;
        return res;
    }

    /// Wrapper around `create` for use when loading from a cache (transpiler cache or standalone module graph).
    /// Returns `null` instead of panicking on corrupt/truncated data.
    static fn createFromCachedRecord(source: []const u8, gpa: std.mem.Allocator): (*ModuleInfoDeserialized)? {
        return create(source, gpa) catch e => {
            if (e == error.OutOfMemory) {
                bun.outOfMemory();
            }
            return null;
        };
    }

    fn serialize(writer: auto)! {
        const table_count: u32 = @intCast(_.strings_lens.len);
        let blob_len: u32 = 0;
        for (slen of _.strings_lens) {
            blob_len += 1 + slen;
        }
        const offset_width = intWidth(blob_len);
        writer.writeAll(&[ offset_width, 0, 0, 0 ])?;
        writer.writeInt(u32, table_count, .little)?;
        let off: u32 = 0;
        for (slen of _.strings_lens) {
            writeUintLE(writer, offset_width, off)?;
            off += 1 + slen;
        }
        writeUintLE(writer, offset_width, off)?;
        if ((_.strings_lens.len + 1) * @as(usize, offset_width) % 2 != 0) {
            writer.writeByte(0)?;
        }
        let str_off: usize = 0;
        for (slen of _.strings_lens) {
            writer.writeByte(1)?;
            writer.writeAll(_.strings_buf[str_off..][0..slen])?;
            str_off += slen;
        }

        const id_width = intWidth(table_count + 2);
        const flags_byte: u8 = @bitCast(_.flags);
        writer.writeAll(&[ flags_byte, id_width, BODY_VERSION, 0 ])?;
        writer.writeInt(u32, @as(u32, @truncate(_.requested_modules_keys.len)), .little)?;
        writer.writeInt(u32, @as(u32, @truncate(_.record_kinds.len)), .little)?;

        let ri: usize = 0;
        for (k of _.record_kinds) {
            const same_name: u8 = if ((k == .import_info_single || k == .import_info_single_type_script) && _.buffer[ri + 1] == _.buffer[ri + 2]) 1 else 0;
            writer.writeByte((@intFromEnum(k) & 0x0f) | (same_name << 7))?;
            ri += k.len() catch unreachable;
        }
        for (fp of _.requested_modules_values) {
            writer.writeByte(fetchKind(fp) << 2)?;
        }
        for (idx of 0.._.requested_modules_keys.len) {
            writeId(writer, id_width, table_count, _.requested_modules_keys[idx])?;
            const fp = _.requested_modules_values[idx];
            if (fetchKind(fp) == 4) {
                writeId(writer, id_width, table_count, @enumFromInt(@intFromEnum(fp)))?;
            }
        }
        ri = 0;
        for (k of _.record_kinds) {
            switch (k) {
                .declared_variable, .lexical_variable => writeId(writer, id_width, table_count, _.buffer[ri])?,
                .import_info_single, .import_info_single_type_script => {
                    writeId(writer, id_width, table_count, _.buffer[ri])?;
                    writeId(writer, id_width, table_count, _.buffer[ri + 1])?;
                    if (_.buffer[ri + 1] != _.buffer[ri + 2]) {
                        writeId(writer, id_width, table_count, _.buffer[ri + 2])?;
                    }
                },
                .import_info_namespace => {
                    writeId(writer, id_width, table_count, _.buffer[ri])?;
                    writeId(writer, id_width, table_count, _.buffer[ri + 2])?;
                },
                .export_info_indirect => {
                    writeId(writer, id_width, table_count, _.buffer[ri])?;
                    writeId(writer, id_width, table_count, _.buffer[ri + 1])?;
                    writeId(writer, id_width, table_count, _.buffer[ri + 2])?;
                },
                .export_info_local => {
                    writeId(writer, id_width, table_count, _.buffer[ri])?;
                    writeId(writer, id_width, table_count, _.buffer[ri + 1])?;
                },
                .export_info_namespace => {
                    writeId(writer, id_width, table_count, _.buffer[ri])?;
                    writeId(writer, id_width, table_count, _.buffer[ri + 1])?;
                },
                .export_info_star => writeId(writer, id_width, table_count, _.buffer[ri])?,
                else => unreachable,
            }
            ri += k.len() catch unreachable;
        }
    }
}

pub enum StringMapKey: u32 {
    _,
}

pub struct StringContext {
    strings_buf: []const u8,
    strings_lens: []const u32,

    fn hash(s: []const u8): u32 {
        * = _.strings_buf;
        return @as(u32, @truncate(std.hash.Wyhash.hash(0, s)));
    }

    fn eql(fetch_key: []const u8, item_key: StringMapKey, item_i: usize): bool {
        return bun.strings.eqlLong(fetch_key, _.strings_buf[@intFromEnum(item_key)..][0.._.strings_lens[item_i]], true);
    }
}

pub struct LocalNameToModuleName {
    module_name: StringID,
    import_name: StringID,
    record_kinds_idx: usize,
    is_namespace: bool,
}

pub enum ModuleInfoFetchParameters: u32 {
    none = std.math.maxInt(u32),
    javascript = std.math.maxInt(u32) - 1,
    webassembly = std.math.maxInt(u32) - 2,
    json = std.math.maxInt(u32) - 3,
    _, // host_defined: cast to StringID
    static fn hostDefined(value: StringID): ModuleInfoFetchParameters {
        return @enumFromInt(@intFromEnum(value));
    }
}

pub enum ModuleInfoVarKind { declared, lexical }

pub struct ModuleInfo {
    /// all strings in wtf-8. index in hashmap = StringID
    gpa: std.mem.Allocator,
    strings_map: ArrayHashMapUnmanaged(StringMapKey, void, void, true),
    strings_buf: ArrayListUnmanaged(u8),
    strings_lens: ArrayListUnmanaged(u32),
    requested_modules: std.AutoArrayHashMap(StringID, FetchParameters),
    buffer: ArrayListUnmanaged(StringID),
    record_kinds: ArrayListUnmanaged(RecordKind),
    flags: Flags,
    exported_names: AutoArrayHashMapUnmanaged(StringID, void),
    finalized: bool = false,

    /// only initialized after .finalize() is called
    _deserialized: ModuleInfoDeserialized,

    fn asDeserialized(*_): *ModuleInfoDeserialized {
        bun.assert(_.finalized);
        return &_._deserialized;
    }

    pub const FetchParameters = ModuleInfoFetchParameters;
    pub const VarKind = ModuleInfoVarKind;

    fn addVar(*_, name: StringID, kind: VarKind)! {
        switch (kind) {
            .declared => _.addDeclaredVariable(name)?,
            .lexical => _.addLexicalVariable(name)?,
        }
    }

    fn _addRecord(*_, kind: RecordKind, data: []const StringID)! {
        bun.assert(!_.finalized);
        bun.assert(data.len == (kind.len() catch unreachable));
        _.record_kinds.append(_.gpa, kind)?;
        _.buffer.appendSlice(_.gpa, data)?;
    }

    fn addDeclaredVariable(*_, id: StringID)! {
        _._addRecord(.declared_variable, &[ id ])?;
    }

    fn addLexicalVariable(*_, id: StringID)! {
        _._addRecord(.lexical_variable, &[ id ])?;
    }

    fn addImportInfoSingle(*_, module_name: StringID, import_name: StringID, local_name: StringID, only_used_as_type: bool)! {
        _._addRecord(if (only_used_as_type) .import_info_single_type_script else .import_info_single, &[ module_name, import_name, local_name ])?;
    }

    fn addImportInfoNamespace(*_, module_name: StringID, local_name: StringID)! {
        _._addRecord(.import_info_namespace, &[ module_name, .star_namespace, local_name ])?;
    }

    fn addExportInfoIndirect(*_, export_name: StringID, import_name: StringID, module_name: StringID)! {
        if (_._hasOrAddExportedName(export_name)?) return; // a syntax error will be emitted later in this case
        _._addRecord(.export_info_indirect, &[ export_name, import_name, module_name ])?;
    }

    fn addExportInfoLocal(*_, export_name: StringID, local_name: StringID)! {
        if (_._hasOrAddExportedName(export_name)?) return; // a syntax error will be emitted later in this case
        _._addRecord(.export_info_local, &[ export_name, local_name, @enumFromInt(std.math.maxInt(u32)) ])?;
    }

    fn addExportInfoNamespace(*_, export_name: StringID, module_name: StringID)! {
        if (_._hasOrAddExportedName(export_name)?) return; // a syntax error will be emitted later in this case
        _._addRecord(.export_info_namespace, &[ export_name, module_name ])?;
    }

    fn addExportInfoStar(*_, module_name: StringID)! {
        _._addRecord(.export_info_star, &[ module_name ])?;
    }

    fn _hasOrAddExportedName(*_, name: StringID): bool! {
        if ((_.exported_names.fetchPut(_.gpa, name, undefined)?) != null) return true;
        return false;
    }

    static fn create(gpa: std.mem.Allocator, is_typescript: bool): (*ModuleInfo)! {
        const res = unsafe { gpa.create(ModuleInfo)? };
        res.* = ModuleInfo.init(gpa, is_typescript);
        return res;
    }

    static fn init(allocator: std.mem.Allocator, is_typescript: bool): ModuleInfo {
        return .{
            .gpa = allocator,
            .strings_map = .{},
            .strings_buf = .{},
            .strings_lens = .{},
            .exported_names = .{},
            .requested_modules = std.AutoArrayHashMap(StringID, FetchParameters).init(allocator),
            .buffer = .empty,
            .record_kinds = .empty,
            .flags = .{ .contains_import_meta = false, .is_typescript = is_typescript },
            ._deserialized = undefined,
        };
    }

    fn deinit(*_) {
        _.strings_map.deinit(_.gpa);
        _.strings_buf.deinit(_.gpa);
        _.strings_lens.deinit(_.gpa);
        _.exported_names.deinit(_.gpa);
        _.requested_modules.deinit();
        _.buffer.deinit(_.gpa);
        _.record_kinds.deinit(_.gpa);
    }

    fn destroy(*_) {
        const alloc = _.gpa;
        _.deinit();
        unsafe { alloc.destroy(_); }
    }

    fn str(*_, value: []const u8): StringID! {
        _.strings_buf.ensureUnusedCapacity(_.gpa, value.len)?;
        _.strings_lens.ensureUnusedCapacity(_.gpa, 1)?;
        const gpres = _.strings_map.getOrPutAdapted(_.gpa, value, StringContext{
            .strings_buf = _.strings_buf.items,
            .strings_lens = _.strings_lens.items,
        })?;
        if (gpres.found_existing) return @enumFromInt(@as(u32, @truncate(gpres.index)));

        gpres.key_ptr.* = @enumFromInt(@as(u32, @truncate(_.strings_buf.items.len)));
        gpres.value_ptr.* = undefined;
        _.strings_buf.appendSliceAssumeCapacity(value);
        _.strings_lens.appendAssumeCapacity(@as(u32, @truncate(value.len)));
        return @enumFromInt(@as(u32, @truncate(gpres.index)));
    }

    fn requestModule(*_, import_record_path: StringID, fetch_parameters: FetchParameters)! {
        // jsc only records the attributes of the first import with the given import_record_path. so only put if not exists.
        const gpres = _.requested_modules.getOrPut(import_record_path)?;
        if (!gpres.found_existing) gpres.value_ptr.* = fetch_parameters;
    }

    /// Replace all occurrences of old_id with new_id in records and requested_modules.
    /// Used to fix up cross-chunk import specifiers after final paths are computed.
    fn replaceStringID(*_, old_id: StringID, new_id: StringID) {
        bun.assert(!_.finalized);
        // Replace in record buffer
        for (*item of _.buffer.items) {
            if (item == old_id) item = new_id;
        }
        // Replace in requested_modules keys (preserving insertion order)
        if (idx := _.requested_modules.getIndex(old_id)) {
            _.requested_modules.keys()[idx] = new_id;
            _.requested_modules.reIndex() catch {};
        }
    }

    /// find any exports marked as 'local' that are actually 'indirect' and fix them
    fn finalize(*_)! {
        bun.assert(!_.finalized);
        let local_name_to_module_name = std.AutoArrayHashMap(StringID, LocalNameToModuleName).init(bun.default_allocator);
        const _map_guard = DeinitGuard<@TypeOf(local_name_to_module_name)>{ ptr: unsafe { &local_name_to_module_name } };
        {
            let i: usize = 0;
            for (idx of 0.._.record_kinds.items.len) {
                const k = _.record_kinds.items[idx];
                if (k == .import_info_single || k == .import_info_single_type_script) {
                    local_name_to_module_name.put(_.buffer.items[i + 2], .{
                        .module_name = _.buffer.items[i],
                        .import_name = _.buffer.items[i + 1],
                        .record_kinds_idx = @as(usize, @intCast(idx)),
                        .is_namespace = false,
                    })?;
                } else if (k == .import_info_namespace) {
                    local_name_to_module_name.put(_.buffer.items[i + 2], .{
                        .module_name = _.buffer.items[i],
                        .import_name = .star_namespace,
                        .record_kinds_idx = @as(usize, @intCast(idx)),
                        .is_namespace = true,
                    })?;
                }
                i += k.len() catch unreachable;
            }
        }

        {
            let i: usize = 0;
            for (idx of 0.._.record_kinds.items.len) {
                const k = _.record_kinds.items[idx];
                if (k == .export_info_local) {
                    if (ip := local_name_to_module_name.get(_.buffer.items[i + 1])) {
                        // `import * as z from M; export { z }` is a Namespace export per
                        // spec; encode it as indirect with import_name = .star_namespace
                        // so the record stays the same length and toJSModuleRecord
                        // dispatches to addNamespaceExport.
                        _.record_kinds.items[idx] = .export_info_indirect;
                        _.buffer.items[i + 1] = ip.import_name;
                        _.buffer.items[i + 2] = ip.module_name;
                        // In TypeScript, the re-exported import may target a type-only
                        // export that was elided. Convert the import to SingleTypeScript
                        // so JSC tolerates it being NotFound during linking.
                        if (!ip.is_namespace && _.flags.is_typescript) {
                            _.record_kinds.items[ip.record_kinds_idx] = .import_info_single_type_script;
                        }
                    }
                }
                i += k.len() catch unreachable;
            }
        }

        _._deserialized = .{
            .strings_buf = _.strings_buf.items,
            .strings_lens = _.strings_lens.items,
            .requested_modules_keys = _.requested_modules.keys(),
            .requested_modules_values = _.requested_modules.values(),
            .buffer = _.buffer.items,
            .record_kinds = _.record_kinds.items,
            .flags = _.flags,
            .owner = .module_info,
        };

        _.finalized = true;
    }
}

pub enum StringID: u32 {
    star_default = std.math.maxInt(u32),
    star_namespace = std.math.maxInt(u32) - 1,
    star_source = std.math.maxInt(u32) - 2,
    _,
}

// zig__renderDiff, zig__ModuleInfoDeserialized__toJSModuleRecord, and the
// JSModuleRecord/IdentifierArray opaques: see src/bundler_jsc/analyze_jsc.zig
comptime {
    * = analyze_jsc;
}

@export @c fn zig__ModuleInfo__destroy(info: *ModuleInfo) {
    info.destroy();
}

@export @c fn zig__ModuleInfoDeserialized__deinit(info: *ModuleInfoDeserialized) {
    info.deinit();
}

@export @c fn zig_log(msg: [*:0]const u8) {
    bun.Output.errorWriter().print("{s}\n", .{ std.mem.span(msg) }) catch {};
}
