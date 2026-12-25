// Source: bun-v1.5.0 src/sql/mysql/Session.rs | Eco: decouple
//! What a MySQL connection does with each packet. No socket and no JS: bytes go to `out`, the rest is an event.

import AuthMethodMod from "./AuthMethod.cp";
import Capabilities from "./Capabilities.cp";
import MySQLQueryResult from "./MySQLQueryResult.cp";
import MySQLTypes from "./MySQLTypes.cp";
import SSLModeMod from "./SSLMode.cp";
import StatusFlagsMod from "./StatusFlags.cp";
import EncodeInt from "./protocol/EncodeInt.cp";
import PacketHeader from "./protocol/PacketHeader.cp";
import PacketTypeMod from "./protocol/PacketType.cp";
import PacketWriterMod from "./protocol/PacketWriter.cp";

const AuthMethod = AuthMethodMod.AuthMethod;
const MariaDBCapabilities = Capabilities.MariaDBCapabilities;
const FieldType = MySQLTypes.FieldType;
const SSLMode = SSLModeMod.SSLMode;
const StatusFlag = StatusFlagsMod.StatusFlag;
const StatusFlags = StatusFlagsMod.StatusFlags;
const PacketType = PacketTypeMod.PacketType;
const ByteBuf = PacketWriterMod.ByteBuf;
const PacketWriter = PacketWriterMod.PacketWriter;

const FAST_AUTH_SUCCESS: u8 = 3;
const PERFORM_FULL_AUTHENTICATION: u8 = 4;
const PUBLIC_KEY_REQUEST: u8 = 2;
const NONCE_LEN: usize = 20;

pub err SessionError {
    UnexpectedPacket, MalformedPacket, AuthenticationFailed, PublicKeyRetrievalNotAllowed,
    OutOfMemory, Overflow, ShortRead, InvalidOKPacket, InvalidEOFPacket,
    InvalidErrorPacket, InvalidPrepareOKPacket, InvalidAuthSwitchRequest,
}

pub enum Transport: u8 { Plain, Tls }
pub enum Command: u8 { Prepare, Execute }
pub enum ColumnChanged: u8 { Nothing, Description, Name }
pub enum Event: u8 { None, Flush, Connected }

pub struct Login {
    user: ByteBuf,
    password: ByteBuf,
    database: ByteBuf,
    ssl_mode: SSLMode,
    allow_public_key_retrieval: bool,
    found_rows: bool,

    ~init() { _.user.~init(); _.password.~init(); _.database.~init(); }
}

pub struct Plugin {
    method: AuthMethod,
    full_authentication_requested: bool,
}

pub struct Auth {
    plugin: Plugin?,
    nonce: [NONCE_LEN]u8,
    switches: u8,
}

pub union(enum) Reply {
    First,
    Definitions: struct { params: u16, columns: u16 },
    NextResult,
    Columns: struct { received: usize },
    Rows: struct { count: u64, columns_eof_due: bool },
}

/// Named for what the session waits for.
pub union(enum) State {
    Dial,
    Greeting,
    TlsHandshake: Auth,
    Verdict: Auth,
    PublicKey: Auth,
    SessionSetup,
    Ready: Reply,
    Failed,
}

pub struct ColumnDef {
    name: ByteBuf = ByteBuf{},
    column_type: FieldType = .MYSQL_TYPE_VAR_STRING,
    flags: u16 = 0,
    decimals: u8 = 0,
    character_set: u16 = 0,
    is_json: bool = false,

    ~init() { _.name.~init(); }

    fn decode(*_, reader: *PacketReader, extended_type_info: bool): ColumnChanged! {
        * = reader.readLenEncodedString()?;
        * = reader.readLenEncodedString()?;
        * = reader.readLenEncodedString()?;
        * = reader.readLenEncodedString()?;
        const new_name = reader.readLenEncodedString()?;
        * = reader.readLenEncodedString()?;
        let is_json = false;
        if (extended_type_info) {
            const ext = reader.readLenEncodedString()?;
            if (ext.len >= 2 && ext[0] == 1) {
                const rest = ext[1..];
                if (res := EncodeInt.decodeLengthInt(rest)) {
                    const end = res.bytes_read + @as(usize, @intCast(res.value));
                    if (end <= rest.len && std.mem.eql(u8, rest[res.bytes_read..end], "json")) is_json = true;
                }
            }
        }
        * = reader.encodedLenInt()?;
        const charset = reader.readU16LE()?;
        * = reader.readU32LE()?;
        const raw_type = reader.byte()?;
        const flags = reader.readU16LE()?;
        const decimals = reader.byte()?;
        if (reader.remaining() >= 2) reader.skip(2);

        const col_type: FieldType = @enumFromInt(raw_type);
        const desc_changed = _.column_type != col_type || _.flags != flags ||
            _.decimals != decimals || _.character_set != charset || _.is_json != is_json;
        const name_changed = !std.mem.eql(u8, _.name.slice(), new_name);
        _.column_type = col_type;
        _.flags = flags;
        _.decimals = decimals;
        _.character_set = charset;
        _.is_json = is_json;
        if (name_changed) {
            _.name.~init();
            _.name = ByteBuf.fromSlice(new_name)?;
        }
        if (desc_changed) return .Description;
        if (name_changed) return .Name;
        return .Nothing;
    }
}

/// RAII dynamic list of `FieldType`.
pub struct FieldTypeList {
    ptr: [*]FieldType!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn withCapacity(cap: usize): FieldTypeList! {
        if (cap == 0) return FieldTypeList{};
        unsafe { const mem = std.heap.c_allocator.alloc(FieldType, cap)?; return FieldTypeList{ ptr: mem.ptr, len: 0, cap: cap }; }
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn push(*_, item: FieldType)! {
        if (_.len == _.cap) {
            const next_cap = if (_.cap == 0) @as(usize, 8) else _.cap * 2;
            unsafe {
                const mem = std.heap.c_allocator.alloc(FieldType, next_cap)?;
                if (p := _.ptr) { if (_.len > 0) @memcpy(mem[0.._.len], p[0.._.len]); std.heap.c_allocator.free(p[0.._.cap]); }
                _.ptr = mem.ptr; _.cap = next_cap;
            }
        }
        if (p := _.ptr) { let q = p; unsafe { q[_.len] = item; } _.len += 1; }
    }
}

/// RAII dynamic list of `ColumnDef`.
pub struct ColumnList {
    ptr: [*]ColumnDef!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn withDefaults(count: usize): ColumnList! {
        if (count == 0) return ColumnList{};
        unsafe {
            let mem = std.heap.c_allocator.alloc(ColumnDef, count)?;
            let i: usize = 0;
            while (i < count) : (i += 1) mem[i] = ColumnDef{};
            return ColumnList{ ptr: mem.ptr, len: count, cap: count };
        }
    }
    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) unsafe { p[i].~init(); }
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null; _.len = 0; _.cap = 0;
        }
    }
    fn getMut(*_, index: usize): (*ColumnDef!)? {
        if (index >= _.len) return null;
        if (p := _.ptr) return unsafe { &p[index] };
        return null;
    }
}

/// What the server said about a prepared or ad-hoc statement.
pub struct Statement {
    id: u32 = 0,
    params: FieldTypeList = FieldTypeList{},
    columns: ColumnList = ColumnList{},
    static fn init(): Statement { return Statement{}; }
    ~init() { _.params.~init(); _.columns.~init(); }
}

pub struct PacketReader {
    data: []const u8,
    cursor: usize,
    static fn init(data: []const u8): PacketReader { return PacketReader{ data: data, cursor: 0 }; }
    fn remaining(): usize { return if (_.cursor >= _.data.len) @as(usize, 0) else _.data.len - _.cursor; }
    fn peek(): []const u8 { return if (_.cursor >= _.data.len) "" else _.data[_.cursor..]; }
    fn skip(*_, n: usize) { _.cursor = @min(_.data.len, _.cursor + n); }
    fn byte(*_): u8! { if (_.cursor >= _.data.len) return error.ShortRead; const b = _.data[_.cursor]; _.cursor += 1; return b; }
    fn readFixed(*_, n: usize): ([]const u8)! {
        if (_.remaining() < n) return error.ShortRead;
        const out = _.data[_.cursor .. _.cursor + n]; _.cursor += n; return out;
    }
    fn readU16LE(*_): u16! { const s = _.readFixed(2)?; return @as(u16, s[0]) | (@as(u16, s[1]) << 8); }
    fn readU32LE(*_): u32! {
        const s = _.readFixed(4)?;
        return @as(u32, s[0]) | (@as(u32, s[1]) << 8) | (@as(u32, s[2]) << 16) | (@as(u32, s[3]) << 24);
    }
    fn encodedLenInt(*_): u64! {
        if (res := EncodeInt.decodeLengthInt(_.peek())) { _.cursor += res.bytes_read; return res.value; }
        return error.MalformedPacket;
    }
    fn readLenEncodedString(*_): ([]const u8)! { return _.readFixed(@intCast(_.encodedLenInt()?)); }
    fn readNullTerminated(*_): ([]const u8)! {
        const rest = _.peek();
        if (idx := std.mem.indexOfScalar(u8, rest, 0)) { _.cursor += idx + 1; return rest[0..idx]; }
        return error.ShortRead;
    }
}

pub struct OKPacketInfo { affected_rows: u64 = 0, last_insert_id: u64 = 0, status_flags: StatusFlags = StatusFlags{}, warnings: u16 = 0 }
pub struct ErrorPacketInfo { error_code: u16 = 0, sql_state: [5]u8 = [0, 0, 0, 0, 0], has_sql_state: bool = false, message: []const u8 = "" }

pub union(enum) PacketPayload {
    Borrowed: []const u8,
    Owned: ByteBuf,

    ~init() { switch (_) { .Owned => |*b| b.~init(), .Borrowed => {} } }
    fn slice(): []const u8 { switch (_) { .Borrowed => |s| return s, .Owned => |b| return b.slice() } }
}

/// One whole payload, so nothing reads into the next one.
pub struct Packet {
    payload: PacketPayload,
    sequence_id: u8,
    next_sequence_id: u8,

    ~init() { _.payload.~init(); }
    fn reader(): PacketReader { return PacketReader.init(_.payload.slice()); }

    fn kind(): PacketType? {
        const s = _.payload.slice();
        if (s.len == 0) return null;
        return @enumFromInt(s[0]);
    }

    /// A row starts with 0xFE only for a value of 16 MB or more.
    fn isTerminator(): bool {
        if (k := _.kind()) return k == .EOF && _.payload.slice().len < PacketHeader.MAX_PAYLOAD_LENGTH;
        return false;
    }

    fn ok(): OKPacketInfo! {
        let r = _.reader();
        const header = r.byte()?;
        if (header != 0x00 && header != 0xfe) return error.InvalidOKPacket;
        const affected = r.encodedLenInt()?;
        const last_id = r.encodedLenInt()?;
        const flags = if (r.remaining() >= 2) StatusFlags.fromInt(r.readU16LE()?) else StatusFlags{};
        const warnings = if (r.remaining() >= 2) r.readU16LE()? else @as(u16, 0);
        return OKPacketInfo{ affected_rows: affected, last_insert_id: last_id, status_flags: flags, warnings: warnings };
    }

    fn eof(): StatusFlags! {
        let r = _.reader();
        if (r.byte()? != 0xfe) return error.InvalidEOFPacket;
        if (r.remaining() < 4) return StatusFlags{};
        * = r.readU16LE()?;
        return StatusFlags.fromInt(r.readU16LE()?);
    }

    fn errPacket(): ErrorPacketInfo! {
        let r = _.reader();
        if (r.byte()? != 0xff) return error.InvalidErrorPacket;
        let info = ErrorPacketInfo{ error_code: r.readU16LE()? };
        if (r.remaining() >= 6 && r.peek()[0] == '#') {
            r.skip(1);
            @memcpy(&info.sql_state, r.readFixed(5)?);
            info.has_sql_state = true;
        }
        info.message = r.peek();
        return info;
    }

    /// An ERR says why the server drops the connection (KILL, wait_timeout, host refused).
    fn unasked(): Failure {
        if (k := _.kind()) { if (k != .ERROR) return Failure{ Protocol: error.UnexpectedPacket }; } else { return Failure{ Protocol: error.UnexpectedPacket }; }
        const info = _.errPacket() catch return Failure{ Protocol: error.InvalidErrorPacket };
        return Failure{ Server: info };
    }
}

pub union(enum) Failure { Protocol: anyerror, Server: ErrorPacketInfo, UnsupportedPlugin: []const u8 }
pub union(enum) EventOutcome { Ok: Event, Fail: Failure }
pub union(enum) ReplyOutcome { Ok: ReplyEvent, Fail: Failure }

pub union(enum) ReplyEvent {
    None, Prepared, Refused: ErrorPacketInfo, ColumnsReplaced, ColumnRedescribed,
    ColumnRenamed: usize, Row: PacketReader, Result: SessionQueryResult,
}

pub struct SessionQueryResult {
    result_count: u64,
    has_columns: bool,
    last_insert_id: u64,
    affected_rows: u64,
    is_last_result: bool,

    fn toBase(): MySQLQueryResult {
        return MySQLQueryResult{ result_count: _.result_count, last_insert_id: _.last_insert_id, affected_rows: _.affected_rows, is_last_result: _.is_last_result };
    }
}

pub union(enum) AuthResponse {
    Scramble: []const u8,
    Password: []const u8,
    PublicKeyRequest: u8,

    fn write(writer: *PacketWriter)! {
        switch (_) {
            .Scramble => |data| writer.write(data)?,
            .Password => |pw| writer.writeZ(pw)?,
            .PublicKeyRequest => |code| writer.int1(code)?,
        }
    }
}

fn evFail(e: anyerror): EventOutcome { return EventOutcome{ Fail: Failure{ Protocol: e } }; }
fn repFail(e: anyerror): ReplyOutcome { return ReplyOutcome{ Fail: Failure{ Protocol: e } }; }

fn pluginNamed(name: []const u8): AuthMethod? {
    if (std.mem.eql(u8, name, "mysql_native_password")) return .mysql_native_password;
    if (std.mem.eql(u8, name, "caching_sha2_password")) return .caching_sha2_password;
    if (std.mem.eql(u8, name, "sha256_password")) return .sha256_password;
    return null;
}

fn pluginNameBytes(method: AuthMethod): []const u8 {
    return switch (method) {
        .mysql_native_password => "mysql_native_password",
        .caching_sha2_password => "caching_sha2_password",
        .sha256_password => "sha256_password",
    };
}

fn firstAuthResponse(method: AuthMethod, password: []const u8, nonce: []const u8, transport: Transport, scramble_buf: *[32]u8): AuthResponse {
    if (password.len == 0) return AuthResponse{ Scramble: "" };
    if (method == .sha256_password) {
        return if (transport == .Tls) AuthResponse{ Password: password } else AuthResponse{ PublicKeyRequest: 0x01 };
    }
    const scrambled = method.scramble(password, nonce, scramble_buf) catch return AuthResponse{ Scramble: "" };
    return AuthResponse{ Scramble: scrambled };
}

fn fullAuthResponse(method: AuthMethod, password: []const u8, transport: Transport): AuthResponse {
    if (transport == .Tls) return AuthResponse{ Password: password };
    return AuthResponse{ PublicKeyRequest: if (method == .sha256_password) @as(u8, 0x01) else PUBLIC_KEY_REQUEST };
}

fn writeSslRequestPacket(caps: Capabilities, mariadb_caps: MariaDBCapabilities, out: *ByteBuf)! {
    let pw = PacketWriter.start(out, 1)?;
    pw.int4(@bitCast(caps))?;
    pw.int4(0x0100_0000)?;
    pw.int1(45)?;
    let filler: [23]u8 = undefined;
    @memset(&filler, 0);
    if (!caps.CLIENT_MYSQL) std.mem.writeInt(u32, filler[19..23], @bitCast(mariadb_caps), .little);
    pw.write(&filler)?;
    pw.end()?;
}

fn writeQueryPacket(sql: []const u8, out: *ByteBuf)! {
    let pw = PacketWriter.start(out, 0)?;
    pw.int1(0x03)?;
    pw.write(sql)?;
    pw.end()?;
}

fn writeHandshakeResponsePacket(
    caps: Capabilities, mariadb_caps: MariaDBCapabilities, username: []const u8, database: []const u8,
    plugin_name: []const u8, auth_response: AuthResponse, sequence_id: u8, out: *ByteBuf,
)! {
    let pw = PacketWriter.start(out, sequence_id)?;
    pw.int4(@bitCast(caps))?;
    pw.int4(0x0100_0000)?;
    pw.int1(45)?;
    let filler: [23]u8 = undefined;
    @memset(&filler, 0);
    if (!caps.CLIENT_MYSQL) std.mem.writeInt(u32, filler[19..23], @bitCast(mariadb_caps), .little);
    pw.write(&filler)?;
    pw.writeZ(username)?;
    let auth_bytes: []const u8 = "";
    switch (auth_response) { .Scramble => |s| auth_bytes = s, .Password => |p| auth_bytes = p, .PublicKeyRequest => {} }
    if (caps.CLIENT_PLUGIN_AUTH_LENENC_CLIENT_DATA) {
        pw.writeLengthEncodedString(auth_bytes)?;
    } else if (caps.CLIENT_SECURE_CONNECTION) {
        pw.int1(@intCast(auth_bytes.len))?;
        pw.write(auth_bytes)?;
    } else {
        pw.writeZ(auth_bytes)?;
    }
    if (caps.CLIENT_CONNECT_WITH_DB) pw.writeZ(database)?;
    if (caps.CLIENT_PLUGIN_AUTH) pw.writeZ(plugin_name)?;
    if (caps.CLIENT_CONNECT_ATTRS) pw.writeLengthEncodedInt(0)?;
    pw.end()?;
}

pub struct Session {
    state: State,
    login: Login,
    transport: Transport,
    sequence_id: u8,
    capabilities: Capabilities,
    mariadb_capabilities: MariaDBCapabilities,
    status_flags: StatusFlags,

    static fn init(move login: Login, transport: Transport): Session {
        let caps = Capabilities.getDefaultCapabilities(login.ssl_mode != .disable, !login.database.isEmpty());
        if (login.found_rows) caps.CLIENT_FOUND_ROWS = true;
        return Session{
            state: .Dial, login: move login, transport: transport, sequence_id: 0,
            capabilities: caps, mariadb_capabilities: MariaDBCapabilities.getDefaultCapabilities(), status_flags: StatusFlags{},
        };
    }

    ~init() { _.login.~init(); }

    @inline fn getState(): State { return _.state; }
    fn getTransport(): Transport { return _.transport; }
    fn sslMode(): SSLMode { return _.login.ssl_mode; }
    fn isInTransaction(): bool { return _.status_flags.has(.SERVER_STATUS_IN_TRANS); }
    fn fail(*_) { _.state = .Failed; }
    fn onOpen(*_) { switch (_.state) { .Dial => _.state = .Greeting, else => {} } }
    fn onIdentityAccepted(*_, out: *ByteBuf)! {
        let auth: Auth = undefined;
        switch (_.state) { .TlsHandshake => |a| auth = a, else => { return; } }
        _.sequence_id +%= 1; _.transport = .Tls; _.sendHandshakeResponse(auth, out)?;
    }

    /// Takes a packet off the front of `buffer`. Returns null if it has not all arrived.
    @inline fn nextPacket(buffer: *[]const u8): (Packet?)! {
        // Plaintext behind the SSLRequest can be an injection (CVE-2021-23222 class).
        switch (_.state) { .TlsHandshake => { if (buffer.*.len > 0) return error.UnexpectedPacket; }, else => {} }
        const header = PacketHeader.decode(buffer.*) ?? return null;
        const body_start: usize = PacketHeader.size;
        const payload_len: usize = @intCast(header.length);
        if (buffer.*.len < body_start + payload_len) return null;
        const payload = buffer.*[body_start .. body_start + payload_len];
        const rest = buffer.*[body_start + payload_len ..];
        if (payload.len == PacketHeader.MAX_PAYLOAD_LENGTH) return _.joinPackets(buffer, header.sequence_id);
        buffer.* = rest;
        return Packet{ payload: PacketPayload{ Borrowed: payload }, sequence_id: header.sequence_id, next_sequence_id: header.sequence_id +% 1 };
    }

    fn joinPackets(buffer: *[]const u8, sequence_id: u8): (Packet?)! {
        switch (_.state) { .Ready => {}, else => { return error.UnexpectedPacket; } }
        let next_seq = sequence_id;
        let wire_length: usize = 0;
        let payload_length: usize = 0;
        let rest = buffer.*;
        while (true) {
            const header = PacketHeader.decode(rest) ?? return null;
            if (header.sequence_id != next_seq) return error.UnexpectedPacket;
            next_seq +%= 1;
            const part_len: usize = @intCast(header.length);
            wire_length += PacketHeader.size + part_len;
            payload_length += part_len;
            if (wire_length > std.math.maxInt(u32)) return error.Overflow;
            if (rest.len < PacketHeader.size + part_len) return null;
            rest = rest[PacketHeader.size + part_len ..];
            if (part_len < PacketHeader.MAX_PAYLOAD_LENGTH) break;
        }
        let joined = ByteBuf.init();
        joined.ensure(payload_length)?;
        let parts = buffer.*;
        buffer.* = rest;
        while (joined.len < payload_length) {
            const header = PacketHeader.decode(parts) ?? break;
            const part_len: usize = @intCast(header.length);
            if (parts.len < PacketHeader.size + part_len) break;
            joined.append(parts[PacketHeader.size .. PacketHeader.size + part_len])?;
            parts = parts[PacketHeader.size + part_len ..];
        }
        return Packet{ payload: PacketPayload{ Owned: move joined }, sequence_id: sequence_id, next_sequence_id: next_seq };
    }

    /// For a packet that no command waits for.
    fn onPacket(*_, packet: *const Packet, out: *ByteBuf): EventOutcome {
        _.sequence_id = packet.next_sequence_id;
        let reader = packet.reader();
        const kind = packet.kind() ?? return evFail(error.MalformedPacket);

        switch (_.state) {
            .Dial, .TlsHandshake, .Failed => return evFail(error.UnexpectedPacket),
            .Ready => return EventOutcome{ Fail: packet.unasked() },
            .Greeting => {
                if (kind == .ERROR) return EventOutcome{ Fail: packet.unasked() };
                return _.onGreeting(&reader, out);
            },
            .Verdict => |auth| {
                if (kind == .ERROR) return EventOutcome{ Fail: packet.unasked() };
                if (kind == .OK) {
                    const ok_info = packet.ok() catch |e| return evFail(e);
                    _.status_flags = ok_info.status_flags;
                    _.state = .SessionSetup;
                    // The Date codec is UTC; align session time_zone (#40435).
                    writeQueryPacket("SET time_zone = '+00:00'", out) catch |e| return evFail(e);
                    return EventOutcome{ Ok: .Flush };
                }
                if (kind == .MORE_DATA) return _.onFastAuthStatus(auth, &reader, out);
                if (@intFromEnum(kind) == PacketType.AUTH_SWITCH) return _.onAuthSwitch(auth, &reader, out);
                return evFail(error.UnexpectedPacket);
            },
            .PublicKey => |auth| {
                if (kind == .ERROR) return EventOutcome{ Fail: packet.unasked() };
                if (kind == .OK) {
                    const ok_info = packet.ok() catch |e| return evFail(e);
                    _.status_flags = ok_info.status_flags;
                    _.state = .SessionSetup;
                    writeQueryPacket("SET time_zone = '+00:00'", out) catch |e| return evFail(e);
                    return EventOutcome{ Ok: .Flush };
                }
                if (kind == .MORE_DATA) {
                    _.state = State{ Verdict: auth };
                    reader.skip(1);
                    let pw = PacketWriter.start(out, _.sequence_id) catch |e| return evFail(e);
                    pw.writeZ(_.login.password.slice()) catch |e| return evFail(e);
                    pw.end() catch |e| return evFail(e);
                    return EventOutcome{ Ok: .Flush };
                }
                if (@intFromEnum(kind) == PacketType.AUTH_SWITCH) return _.onAuthSwitch(auth, &reader, out);
                return evFail(error.UnexpectedPacket);
            },
            .SessionSetup => {
                if (kind == .ERROR) return EventOutcome{ Fail: packet.unasked() };
                if (kind == .OK) {
                    const ok_info = packet.ok() catch |e| return evFail(e);
                    _.status_flags = ok_info.status_flags;
                    _.state = State{ Ready: .First };
                    return EventOutcome{ Ok: .Connected };
                }
                return evFail(error.UnexpectedPacket);
            },
        }
    }

    fn onGreeting(*_, reader: *PacketReader, out: *ByteBuf): EventOutcome {
        const proto = reader.byte() catch |e| return evFail(e);
        if (proto != 0x0a) return evFail(error.MalformedPacket);
        * = reader.readNullTerminated() catch |e| return evFail(e);
        * = reader.readU32LE() catch |e| return evFail(e);
        const part1 = reader.readFixed(8) catch |e| return evFail(e);
        reader.skip(1);
        const cap_low = reader.readU16LE() catch |e| return evFail(e);
        let cap_high: u16 = 0;
        let status_raw: u16 = 0;
        let auth_data_len: u8 = 0;
        let mariadb_raw: u32 = 0;
        if (reader.remaining() >= 1) {
            reader.skip(1);
            status_raw = reader.readU16LE() catch |e| return evFail(e);
            cap_high = reader.readU16LE() catch |e| return evFail(e);
            auth_data_len = reader.byte() catch |e| return evFail(e);
            const reserved = reader.readFixed(10) catch |e| return evFail(e);
            mariadb_raw = std.mem.readInt(u32, reserved[6..10], .little);
        }
        const server_caps_int: u32 = @as(u32, cap_low) | (@as(u32, cap_high) << 16);
        const server_caps: Capabilities = @bitCast(server_caps_int);

        let nonce: [NONCE_LEN]u8 = undefined;
        @memset(&nonce, 0);
        @memcpy(nonce[0..8], part1);
        if (server_caps.CLIENT_SECURE_CONNECTION) {
            const part2_len = @max(@as(usize, 13), if (auth_data_len > 8) @as(usize, auth_data_len - 8) else @as(usize, 0));
            const part2 = reader.readFixed(part2_len) catch |e| return evFail(e);
            const copy_len = @min(@as(usize, 12), part2.len);
            @memcpy(nonce[8 .. 8 + copy_len], part2[0..copy_len]);
        }

        let plugin: Plugin? = null;
        if (server_caps.CLIENT_PLUGIN_AUTH && reader.remaining() > 0) {
            const plugin_name = reader.readNullTerminated() catch reader.peek();
            if (plugin_name.len > 0) {
                if (m := pluginNamed(plugin_name)) {
                    plugin = Plugin{ method: m, full_authentication_requested: false };
                } else {
                    return EventOutcome{ Fail: Failure{ UnsupportedPlugin: plugin_name } };
                }
            }
        }

        const my_caps_int: u32 = @bitCast(_.capabilities);
        _.capabilities = @bitCast(my_caps_int & server_caps_int);
        // Always sent, offered or not.
        _.capabilities.CLIENT_CONNECT_ATTRS = true;
        const my_maria_int: u32 = @bitCast(_.mariadb_capabilities);
        _.mariadb_capabilities = @bitCast(my_maria_int & mariadb_raw);
        _.status_flags = StatusFlags.fromInt(status_raw);

        const auth = Auth{ plugin: plugin, nonce: nonce, switches: 0 };
        if (_.capabilities.CLIENT_SSL) {
            writeSslRequestPacket(_.capabilities, _.mariadb_capabilities, out) catch |e| return evFail(e);
            _.state = State{ TlsHandshake: auth };
            return EventOutcome{ Ok: .Flush };
        }
        switch (_.login.ssl_mode) {
            .require, .verify_ca, .verify_full => return evFail(error.AuthenticationFailed),
            .prefer, .disable => {
                _.sendHandshakeResponse(auth, out) catch |e| return evFail(e);
                return EventOutcome{ Ok: .Flush };
            },
        }
    }

    fn onFastAuthStatus(*_, auth_in: Auth, reader: *PacketReader, out: *ByteBuf): EventOutcome {
        let auth = auth_in;
        let plugin = auth.plugin ?? return evFail(error.UnexpectedPacket);
        if (plugin.method != .sha256_password && plugin.method != .caching_sha2_password) return evFail(error.UnexpectedPacket);
        reader.skip(1);
        const status = reader.byte() catch |e| return evFail(e);
        if (status == FAST_AUTH_SUCCESS) return EventOutcome{ Ok: .None };
        if (status == PERFORM_FULL_AUTHENTICATION) {
            if (plugin.full_authentication_requested) return evFail(error.UnexpectedPacket);
            plugin.full_authentication_requested = true;
            auth.plugin = plugin;
            const response = fullAuthResponse(plugin.method, _.login.password.slice(), _.transport);
            _.state = _.sendAuthResponse(auth, response, out) catch |e| return evFail(e);
            return EventOutcome{ Ok: .Flush };
        }
        return evFail(error.AuthenticationFailed);
    }

    fn onAuthSwitch(*_, auth_in: Auth, reader: *PacketReader, out: *ByteBuf): EventOutcome {
        let auth = auth_in;
        reader.skip(1);
        const plugin_name = reader.readNullTerminated() catch |e| return evFail(e);
        const plugin_data = reader.peek();
        const method = pluginNamed(plugin_name) ?? return EventOutcome{ Fail: Failure{ UnsupportedPlugin: plugin_name } };
        const previous = auth.plugin;
        // Bound a server's auth ping-pong.
        if (auth.switches >= 2) return evFail(error.UnexpectedPacket);
        if (auth.switches > 0) {
            if (prev := previous) { if (prev.method == method) return evFail(error.UnexpectedPacket); }
        }
        auth.switches += 1;
        let had_full = false;
        if (prev := previous) had_full = prev.full_authentication_requested;
        auth.plugin = Plugin{ method: method, full_authentication_requested: had_full };
        if (plugin_data.len < NONCE_LEN) return evFail(error.InvalidAuthSwitchRequest);
        @memcpy(&auth.nonce, plugin_data[0..NONCE_LEN]);

        let scramble_buf: [32]u8 = undefined;
        const response = firstAuthResponse(method, _.login.password.slice(), &auth.nonce, _.transport, &scramble_buf);
        _.state = _.sendAuthResponse(auth, response, out) catch |e| return evFail(e);
        return EventOutcome{ Ok: .Flush };
    }

    fn sendHandshakeResponse(*_, auth: Auth, out: *ByteBuf)! {
        let scramble_buf: [32]u8 = undefined;
        let auth_response = AuthResponse{ Scramble: "" };
        let plugin_name: []const u8 = "";
        if (plugin := auth.plugin) {
            auth_response = firstAuthResponse(plugin.method, _.login.password.slice(), &auth.nonce, _.transport, &scramble_buf);
            plugin_name = pluginNameBytes(plugin.method);
        }
        _.state = _.stateAfter(auth, auth_response)?;
        writeHandshakeResponsePacket(_.capabilities, _.mariadb_capabilities, _.login.user.slice(), _.login.database.slice(), plugin_name, auth_response, _.sequence_id, out)?;
    }

    fn sendAuthResponse(auth: Auth, response: AuthResponse, out: *ByteBuf): State! {
        const next_state = _.stateAfter(auth, response)?;
        let packet = PacketWriter.start(out, _.sequence_id)?;
        response.write(&packet)?;
        packet.end()?;
        return next_state;
    }

    fn stateAfter(auth: Auth, response: AuthResponse): State! {
        switch (response) {
            .Scramble, .Password => return State{ Verdict: auth },
            .PublicKeyRequest => {
                if (_.login.allow_public_key_retrieval) return State{ PublicKey: auth };
                return error.PublicKeyRetrievalNotAllowed;
            },
        }
    }

    /// For a packet of the reply to `command`, the oldest one that is written and not answered.
    @inline fn onReply(*_, packet: *const Packet, command: Command, statement: *Statement): ReplyOutcome {
        const expected = _.sequence_id;
        _.sequence_id = packet.next_sequence_id;
        let reply: Reply = undefined;
        switch (_.state) { .Ready => |r| reply = r, else => { return repFail(error.UnexpectedPacket); } }
        let is_first = false;
        let is_defs = false;
        switch (reply) { .First => is_first = true, .Definitions => is_defs = true, else => {} }
        if (!is_first && packet.sequence_id != expected) return ReplyOutcome{ Fail: packet.unasked() };
        const kind = packet.kind() ?? return repFail(error.MalformedPacket);
        // A prepare is refused by its first packet only.
        if (kind == .ERROR && !is_defs) {
            _.state = State{ Ready: .First };
            const err_info = packet.errPacket() catch |e| return repFail(e);
            return ReplyOutcome{ Ok: ReplyEvent{ Refused: err_info } };
        }

        let reader = packet.reader();
        const has_eof_packets = !_.capabilities.CLIENT_DEPRECATE_EOF;
        const extended_type_info = _.mariadb_capabilities.MARIADB_CLIENT_EXTENDED_TYPE_INFO;
        let ok_info = OKPacketInfo{};
        let rows_opt: u64? = null;

        switch (reply) {
            .Rows => |r| {
                if (!packet.isTerminator()) {
                    _.state = State{ Ready: Reply{ Rows: .{ count: r.count + 1, columns_eof_due: r.columns_eof_due } } };
                    return ReplyOutcome{ Ok: ReplyEvent{ Row: reader } };
                }
                if (r.columns_eof_due) {
                    * = packet.eof() catch |e| return repFail(e);
                    _.state = State{ Ready: Reply{ Rows: .{ count: r.count, columns_eof_due: false } } };
                    return ReplyOutcome{ Ok: .None };
                }
                if (has_eof_packets) {
                    ok_info = OKPacketInfo{ status_flags: packet.eof() catch |e| return repFail(e) };
                } else {
                    ok_info = packet.ok() catch |e| return repFail(e);
                }
                rows_opt = r.count;
            },
            .Columns => |c| {
                const index = c.received;
                const col_ptr = statement.columns.getMut(index) ?? return repFail(error.UnexpectedPacket);
                const changed = unsafe { col_ptr.decode(&reader, extended_type_info) } catch |e| return repFail(e);
                const next_recv = index + 1;
                _.state = if (next_recv == statement.columns.len)
                    State{ Ready: Reply{ Rows: .{ count: 0, columns_eof_due: has_eof_packets } } }
                else
                    State{ Ready: Reply{ Columns: .{ received: next_recv } } };
                return switch (changed) {
                    .Nothing => ReplyOutcome{ Ok: .None },
                    .Description => ReplyOutcome{ Ok: .ColumnRedescribed },
                    .Name => ReplyOutcome{ Ok: ReplyEvent{ ColumnRenamed: index } },
                };
            },
            .Definitions => |d| {
                let params = d.params;
                let columns = d.columns;
                const is_eof = has_eof_packets && packet.isTerminator();
                if (is_eof) {
                    * = packet.eof() catch |e| return repFail(e);
                } else if (params > 0) {
                    let def = ColumnDef{};
                    * = def.decode(&reader, extended_type_info) catch |e| return repFail(e);
                    statement.params.push(def.column_type) catch |e| return repFail(e);
                    params -= 1;
                } else if (columns > 0) {
                    let def = ColumnDef{};
                    * = def.decode(&reader, extended_type_info) catch |e| return repFail(e);
                    columns -= 1;
                }
                if (params > 0 || columns > 0 || (has_eof_packets && !is_eof)) {
                    _.state = State{ Ready: Reply{ Definitions: .{ params: params, columns: columns } } };
                    return ReplyOutcome{ Ok: .None };
                }
                _.state = State{ Ready: .First };
                return ReplyOutcome{ Ok: .Prepared };
            },
            .First, .NextResult => {
                if (is_first && command == .Prepare) {
                    if (kind != .OK) return repFail(error.UnexpectedPacket);
                    * = reader.byte() catch |e| return repFail(e);
                    const stmt_id = reader.readU32LE() catch |e| return repFail(e);
                    const num_columns = reader.readU16LE() catch |e| return repFail(e);
                    const num_params = reader.readU16LE() catch |e| return repFail(e);
                    let new_params = FieldTypeList.withCapacity(num_params) catch |e| return repFail(e);
                    let new_cols = ColumnList.withDefaults(num_columns) catch |e| return repFail(e);
                    statement.~init();
                    statement.* = Statement{ id: stmt_id, params: move new_params, columns: move new_cols };
                    if (num_params == 0 && num_columns == 0) return ReplyOutcome{ Ok: .Prepared };
                    _.state = State{ Ready: Reply{ Definitions: .{ params: num_params, columns: num_columns } } };
                    return ReplyOutcome{ Ok: .None };
                }
                if (kind == .OK) {
                    ok_info = packet.ok() catch |e| return repFail(e);
                } else {
                    if (kind == .LOCAL_INFILE) return repFail(error.UnexpectedPacket);
                    // MySQL's MAX_FIELDS. The count sizes an allocation.
                    const col_count_u64 = reader.encodedLenInt() catch |e| return repFail(e);
                    if (col_count_u64 < 1 || col_count_u64 > 4096) return repFail(error.UnexpectedPacket);
                    const column_count: usize = @intCast(col_count_u64);
                    _.state = State{ Ready: Reply{ Columns: .{ received: 0 } } };
                    if (statement.columns.len == column_count) return ReplyOutcome{ Ok: .None };
                    let replaced = ColumnList.withDefaults(column_count) catch return repFail(error.OutOfMemory);
                    statement.columns.~init();
                    statement.columns = move replaced;
                    return ReplyOutcome{ Ok: .ColumnsReplaced };
                }
            },
        }

        _.status_flags = ok_info.status_flags;
        const is_last_result = !ok_info.status_flags.has(.SERVER_MORE_RESULTS_EXISTS);
        _.state = State{ Ready: if (is_last_result) .First else .NextResult };
        return ReplyOutcome{
            Ok: ReplyEvent{
                Result: SessionQueryResult{
                    result_count: rows_opt ?? 0, has_columns: rows_opt != null,
                    last_insert_id: ok_info.last_insert_id, affected_rows: ok_info.affected_rows,
                    is_last_result: is_last_result,
                },
            },
        };
    }
}
