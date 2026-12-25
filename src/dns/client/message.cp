// Source: bun-v1.5.0 src/dns/client/message.rs | Eco: standalone
// Queries and replies on the wire (RFC 1035 §4).

pub const RecordType = enum(u16) {
    a = 1, ns = 2, cname = 5, soa = 6, ptr = 12, mx = 15, txt = 16,
    aaaa = 28, srv = 33, naptr = 35, tlsa = 52, any_type = 255, caa = 257,

    static fn fromRepr(raw: u16): RecordType? {
        return switch (raw) {
            1 => .a, 2 => .ns, 5 => .cname, 6 => .soa, 12 => .ptr, 15 => .mx, 16 => .txt,
            28 => .aaaa, 33 => .srv, 35 => .naptr, 52 => .tlsa, 255 => .any_type, 257 => .caa,
            else => null,
        };
    }

    fn isReadIn(qclass: u16): bool {
        return qclass == CLASS_IN || (qclass == CLASS_CHAOS && (_ == .txt || _ == .caa));
    }

    fn bit(): u16 {
        const idx: u4 = switch (_) {
            .a => 0, .ns => 1, .cname => 2, .soa => 3, .ptr => 4, .mx => 5, .txt => 6,
            .aaaa => 7, .srv => 8, .naptr => 9, .tlsa => 10, .any_type => 11, .caa => 12,
        };
        return @as(u16, 1) << idx;
    }
};

pub const Transport = enum(u8) { udp = 0, tcp = 1 };
pub const IpAddr = union(enum) { v4: [4]u8, v6: [16]u8 };

pub const DnsFault = enum(i32) {
    enodata = 1, eformerr = 2, eservfail = 3, enotfound = 4, enotimp = 5, erefused = 6,
    ebadquery = 7, ebadname = 8, ebadfamily = 9, ebadresp = 10, econnrefused = 11, etimeout = 12,
    enomem = 15, edestruction = 16, ebadstr = 17, ebadflags = 18, ebadhints = 20, ecancelled = 24,
    eservice = 25, enoserver = 26, eai_again = -3001,
};

const CLASS_IN: u16 = 1;
const CLASS_CHAOS: u16 = 3;
const HEADER_LEN: usize = 12;
const FLAG_RESPONSE: u16 = 0x8000;
const FLAG_TRUNCATED: u16 = 0x0200;
const FLAG_RECURSION_DESIRED: u16 = 0x0100;
const OPCODE_MASK: u16 = 0x7800;
const RCODE_MASK: u16 = 0x000f;
const NOERROR: u16 = 0;
const FORMERR: u16 = 1;
const NXDOMAIN: u16 = 3;
const NOTIMP: u16 = 4;
const REFUSED: u16 = 5;

const MAX_NAME_LEN: usize = 255;
const MAX_LABEL_LEN: u8 = 63;
const MAX_POINTERS: usize = 128;
const POINTER_BYTE: u8 = 0xc0;

let next_shared_id: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

// Owned byte buffer with identity tag to distinguish clones from detached copies.
pub struct SharedBytes {
    buf: std.array_list.Managed(u8),
    identity: u64,

    static fn fromSlice(allocator: std.mem.Allocator, data: []const u8): SharedBytes! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(data)?;
        return SharedBytes{ buf: move buf, identity: next_shared_id.fetchAdd(1, .monotonic) };
    }

    ~init() { _.buf.deinit(); }

    fn clone(allocator: std.mem.Allocator): SharedBytes! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(_.buf.items)?;
        return SharedBytes{ buf: move buf, identity: _.identity };
    }

    fn detached(allocator: std.mem.Allocator): SharedBytes! { return SharedBytes.fromSlice(allocator, _.buf.items); }
    fn ptrEq(other: SharedBytes): bool { return _.identity == other.identity; }
    fn slice(): []const u8 { return _.buf.items; }
}

fn isHostnameByte(b: u8): bool {
    return std.ascii.isAlphanumeric(b) || b == '-' || b == '.' || b == '_' || b == '/' || b == '*';
}

fn encodeWireName(text: []const u8, wire: *[MAX_NAME_LEN]u8): ([]const u8)? {
    const src = if (std.mem.eql(u8, text, ".")) "" else text;
    let label_pos: usize = 0;
    let write_pos: usize = 1;
    wire[0] = 0;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let b = src[i];
        if (b == '.' && wire[label_pos] > 0) {
            if (write_pos >= MAX_NAME_LEN) return null;
            label_pos = write_pos;
            wire[label_pos] = 0;
            write_pos += 1;
            continue;
        }
        if (b == '.' || wire[label_pos] == MAX_LABEL_LEN) return null;
        if (b == '\\') {
            i += 1;
            if (i >= src.len) return null;
            b = src[i];
            if (std.ascii.isDigit(b)) {
                if (i + 2 >= src.len || !std.ascii.isDigit(src[i + 1]) || !std.ascii.isDigit(src[i + 2])) return null;
                const val: u16 = @as(u16, b - '0') * 100 + @as(u16, src[i + 1] - '0') * 10 + @as(u16, src[i + 2] - '0');
                if (val > 255) return null;
                b = @intCast(val);
                i += 2;
            }
        }
        if (!isHostnameByte(b) || write_pos >= MAX_NAME_LEN) return null;
        wire[write_pos] = b;
        write_pos += 1;
        wire[label_pos] += 1;
    }
    if (wire[label_pos] > 0) {
        if (write_pos >= MAX_NAME_LEN) return null;
        wire[write_pos] = 0;
        write_pos += 1;
    }
    return wire[0..write_pos];
}

fn isOnionWire(wire: []const u8): bool {
    if (wire.len < 8) return false;
    const tail = wire[wire.len - 7 ..];
    return (tail[0] == 5 || tail[0] == '.') && std.ascii.eqlIgnoreCase(tail[1..], "onion\x00");
}

fn lenInPlace(bytes: []const u8): usize? {
    let pos: usize = 0;
    while (true) {
        if (pos >= bytes.len) return null;
        const b = bytes[pos];
        if (b == 0) return pos + 1;
        if (b >= 1 && b <= MAX_LABEL_LEN) { pos += 1 + @as(usize, b); } else if (b >= POINTER_BYTE) { return pos + 2; } else return null;
    }
}

pub struct Name {
    message: []const u8,
    start: usize,

    fn validateWith(check_mode: u8): bool {
        let at = _.start;
        let lowest = _.start;
        let total_len: usize = 1;
        let pointers: usize = 0;
        let is_first = true;
        while (true) {
            if (at >= _.message.len) return false;
            const b = _.message[at];
            if (b == 0) return true;
            if (b >= 1 && b <= MAX_LABEL_LEN) {
                const next = at + 1 + @as(usize, b);
                total_len += next - at;
                if (total_len > MAX_NAME_LEN || next > _.message.len) return false;
                const label = _.message[at + 1 .. next];
                if (check_mode != 0) {
                    if (is_first && label.len > 0 && label[0] == '-') return false;
                    for (ch of label) {
                        if (check_mode == 1) {
                            if (!(std.ascii.isAlphanumeric(ch) || ch == '-' || ch == '_')) return false;
                        } else if (!(isHostnameByte(ch) && ch != '.')) return false;
                    }
                }
                is_first = false;
                at = next;
            } else if (b >= POINTER_BYTE) {
                if (at + 1 >= _.message.len) return false;
                const target: usize = (@as(usize, b & ~POINTER_BYTE) << 8) | @as(usize, _.message[at + 1]);
                pointers += 1;
                if (target < HEADER_LEN || target >= lowest || pointers > MAX_POINTERS) return false;
                at = target;
                lowest = target;
            } else return false;
        }
    }

    fn isValid(): bool { return _.validateWith(0); }
    fn isHostname(): bool { return _.validateWith(1); }
    fn isAliasTarget(): bool { return _.validateWith(2); }
}

pub const QuestionResult = union(enum) { ok: Question, fault: DnsFault };

// The name in lower case, the type and the class, as on the wire.
pub struct Question {
    bytes: SharedBytes,
    kind: RecordType,
    hash: u64,

    ~init() { _.bytes.~init(); }

    static fn create(allocator: std.mem.Allocator, text: []const u8, kind: RecordType, seed: u64): QuestionResult {
        let wire_buf: [MAX_NAME_LEN]u8 = undefined;
        const encoded = encodeWireName(text, &wire_buf) ?? return QuestionResult{ fault: .ebadname };
        if (isOnionWire(encoded)) return QuestionResult{ fault: .enotfound };
        let raw = std.array_list.Managed(u8).init(allocator);
        defer raw.deinit();
        raw.ensureTotalCapacity(encoded.len + 4) catch return QuestionResult{ fault: .enomem };
        for (b of encoded) raw.appendAssumeCapacity(std.ascii.toLower(b));
        let tail: [4]u8 = undefined;
        std.mem.writeInt(u16, tail[0..2], @intFromEnum(kind), .big);
        std.mem.writeInt(u16, tail[2..4], CLASS_IN, .big);
        raw.appendSliceAssumeCapacity(&tail);
        let shared = SharedBytes.fromSlice(allocator, raw.items) catch return QuestionResult{ fault: .enomem };
        const hash = std.hash.Wyhash.hash(seed, shared.slice());
        return QuestionResult{ ok: Question{ bytes: move shared, kind: kind, hash: hash } };
    }

    fn clone(allocator: std.mem.Allocator): Question! {
        let b = _.bytes.clone(allocator)?;
        return Question{ bytes: move b, kind: _.kind, hash: _.hash };
    }

    fn detached(allocator: std.mem.Allocator): Question! {
        let b = _.bytes.detached(allocator)?;
        return Question{ bytes: move b, kind: _.kind, hash: _.hash };
    }

    fn is(other: Question): bool { return _.bytes.ptrEq(other.bytes); }
    fn slice(): []const u8 { return _.bytes.slice(); }
    fn matches(wire: []const u8): bool { return std.ascii.eqlIgnoreCase(_.bytes.slice(), wire); }

    // Appends the message, for TCP behind its length.
    fn writeQuery(id: u16, transport: Transport, to: *std.array_list.Managed(u8))! {
        const qbytes = _.bytes.slice();
        const msg_len = HEADER_LEN + qbytes.len;
        to.ensureUnusedCapacity(2 + msg_len)?;
        if (transport == .tcp) {
            let len_be: [2]u8 = undefined;
            std.mem.writeInt(u16, &len_be, @intCast(msg_len), .big);
            to.appendSliceAssumeCapacity(&len_be);
        }
        let header: [12]u8 = undefined;
        std.mem.writeInt(u16, header[0..2], id, .big);
        std.mem.writeInt(u16, header[2..4], FLAG_RECURSION_DESIRED, .big);
        std.mem.writeInt(u16, header[4..6], 1, .big);
        @memset(header[6..12], 0);
        to.appendSliceAssumeCapacity(&header);
        to.appendSliceAssumeCapacity(qbytes);
    }
}

pub fn takeFrame(bytes: *[]const u8): ([]const u8)? {
    if (bytes.*.len < 2) return null;
    const frame_len: usize = std.mem.readInt(u16, bytes.*[0..2], .big);
    if (bytes.*.len - 2 < frame_len) return null;
    const msg = bytes.*[2 .. 2 + frame_len];
    bytes.* = bytes.*[2 + frame_len ..];
    return msg;
}

pub fn idOf(message: []const u8): u16? {
    if (message.len < 2) return null;
    return std.mem.readInt(u16, message[0..2], .big);
}

pub struct Strings {
    rest: []const u8,

    fn next(*_): ([]const u8)? {
        if (_.rest.len == 0) return null;
        const slen: usize = _.rest[0];
        if (_.rest.len - 1 < slen) return null;
        const item = _.rest[1 .. 1 + slen];
        _.rest = _.rest[1 + slen ..];
        return item;
    }
}

pub struct Reader {
    message: []const u8,
    at: usize,
    rest: []const u8,

    static fn init(message: []const u8, at: usize): Reader {
        return Reader{ message: message, at: at, rest: if (at <= message.len) message[at..] else "" };
    }

    fn readBytes(*_, len: usize): ([]const u8)? {
        if (_.rest.len < len) return null;
        const out = _.rest[0..len];
        _.rest = _.rest[len..];
        _.at += len;
        return out;
    }

    fn readU8(*_): u8? { const b = _.readBytes(1) ?? return null; return b[0]; }
    fn readU16(*_): u16? { const b = _.readBytes(2) ?? return null; return std.mem.readInt(u16, b[0..2], .big); }
    fn readU32(*_): u32? { const b = _.readBytes(4) ?? return null; return std.mem.readInt(u32, b[0..4], .big); }

    fn readName(*_): Name? {
        const start = _.at;
        const nlen = lenInPlace(_.rest) ?? return null;
        * = _.readBytes(nlen) ?? return null;
        return Name{ message: _.message, start: start };
    }

    fn readText(*_): ([]const u8)? {
        const slen: usize = _.readU8() ?? return null;
        const text = _.readBytes(slen) ?? return null;
        for (b of text) { if (std.ascii.isControl(b)) return null; }
        return text;
    }

    fn readAscii(*_): ([]const u8)? {
        const text = _.readText() ?? return null;
        for (b of text) { if (!std.ascii.isAscii(b)) return null; }
        return text;
    }

    fn readStrings(): Strings? {
        let probe = Strings{ rest: _.rest };
        let total: usize = 0;
        while (s := probe.next()) total += 1 + s.len;
        return if (total > 0 && total == _.rest.len) Strings{ rest: _.rest } else null;
    }

    fn readResource(*_): Resource? {
        * = _.readName() ?? return null;
        const kind = _.readU16() ?? return null;
        const qclass = _.readU16() ?? return null;
        const raw_ttl = _.readU32() ?? return null;
        const rlen: usize = _.readU16() ?? return null;
        const data_at = _.at;
        const rdata = _.readBytes(rlen) ?? return null;
        return Resource{
            kind: kind,
            qclass: qclass,
            ttl: @min(raw_ttl, @as(u32, std.math.maxInt(i32))),
            data: Reader{ message: _.message, at: data_at, rest: rdata },
        };
    }
}

pub struct Resource {
    kind: u16,
    qclass: u16,
    ttl: u32,
    data: Reader,

    fn is(kind: RecordType): bool { return _.kind == @intFromEnum(kind) && kind.isReadIn(_.qclass); }
}

pub struct DnsAddress {
    ip: IpAddr,
    ttl: u32,

    static fn read(kind: RecordType, ttl: u32, data: []const u8): DnsAddress? {
        if (kind == .a) {
            if (data.len != 4) return null;
            let addr: [4]u8 = undefined;
            @memcpy(addr[0..4], data);
            return DnsAddress{ ip: IpAddr{ v4: addr }, ttl: ttl };
        }
        if (data.len != 16) return null;
        let addr: [16]u8 = undefined;
        @memcpy(addr[0..16], data);
        return DnsAddress{ ip: IpAddr{ v6: addr }, ttl: ttl };
    }
}

pub struct MxRecord { preference: u16, exchange: Name }
pub struct SrvRecord { priority: u16, weight: u16, port: u16, target: Name }
pub struct NaptrRecord { order: u16, preference: u16, flags: []const u8, services: []const u8, regexp: []const u8, replacement: Name }
pub struct SoaRecord { mname: Name, rname: Name, serial: u32, refresh: u32, retry: u32, expire: u32, minimum: u32 }
pub struct TlsaRecord { cert_usage: u8, selector: u8, matching_type: u8, data: []const u8 }
pub struct CaaRecord { flags: u8, tag: []const u8, value: []const u8 }

pub const Record = union(enum) {
    address: DnsAddress,
    name: Name,
    mx: MxRecord,
    txt: Strings,
    srv: SrvRecord,
    naptr: NaptrRecord,
    soa: SoaRecord,
    tlsa: TlsaRecord,
    caa: CaaRecord,

    static fn read(kind: RecordType, ttl: u32, data_in: Reader): Record? {
        let data = Reader{ message: data_in.message, at: data_in.at, rest: data_in.rest };
        return switch (kind) {
            .a, .aaaa => Record{ address: DnsAddress.read(kind, ttl, data.rest) ?? return null },
            .cname, .ns, .ptr => Record{ name: data.readName() ?? return null },
            .mx => Record{ mx: MxRecord{ preference: data.readU16() ?? return null, exchange: data.readName() ?? return null } },
            .txt => Record{ txt: data.readStrings() ?? return null },
            .srv => Record{
                srv: SrvRecord{
                    priority: data.readU16() ?? return null,
                    weight: data.readU16() ?? return null,
                    port: data.readU16() ?? return null,
                    target: data.readName() ?? return null,
                },
            },
            .naptr => Record{
                naptr: NaptrRecord{
                    order: data.readU16() ?? return null,
                    preference: data.readU16() ?? return null,
                    flags: data.readAscii() ?? return null,
                    services: data.readAscii() ?? return null,
                    regexp: data.readText() ?? return null,
                    replacement: data.readName() ?? return null,
                },
            },
            .soa => Record{
                soa: SoaRecord{
                    mname: data.readName() ?? return null,
                    rname: data.readName() ?? return null,
                    serial: data.readU32() ?? return null,
                    refresh: data.readU32() ?? return null,
                    retry: data.readU32() ?? return null,
                    expire: data.readU32() ?? return null,
                    minimum: data.readU32() ?? return null,
                },
            },
            .tlsa => {
                const cu = data.readU8() ?? return null;
                const sel = data.readU8() ?? return null;
                const mt = data.readU8() ?? return null;
                if (data.rest.len == 0) return null;
                return Record{ tlsa: TlsaRecord{ cert_usage: cu, selector: sel, matching_type: mt, data: data.rest } };
            },
            .caa => {
                const flags = data.readU8() ?? return null;
                const tag = data.readAscii() ?? return null;
                if (tag.len == 0) return null;
                return Record{ caa: CaaRecord{ flags: flags, tag: tag, value: data.rest } };
            },
            .any_type => null,
        };
    }

    fn hasValidNames(): bool {
        return switch (_) {
            .address, .txt, .tlsa, .caa => true,
            .soa s => s.mname.isValid() && s.rname.isValid(),
            .name n => n.isValid(),
            .mx m => m.exchange.isValid(),
            .srv s => s.target.isValid(),
            .naptr n => n.replacement.isValid(),
        };
    }

    // One that points to a host has to have the name of a host. A PTR can point to a service.
    fn isUsable(kind: RecordType): bool {
        return switch (_) {
            .name n => if (kind == .ptr) true else if (kind == .cname) n.isAliasTarget() else n.isHostname(),
            .mx m => m.exchange.isHostname(),
            .srv s => s.target.isHostname(),
            else => true,
        };
    }
};

pub const Received = union(enum) { reply: Message, truncated: void, malformed: void };
pub const IntoRecordsResult = union(enum) { ok: Records, fault: DnsFault };

// A reply in which what was asked for is well formed.
pub struct Message {
    bytes: SharedBytes,
    asked: RecordType,
    answers_at: usize,
    answer_count: u16,
    answer_types: u16,
    rcode: u16,
    has_unusable: bool,
    cname_ttl: u32,
    lifetime: u32,
    age: u32,

    ~init() { _.bytes.~init(); }

    static fn receive(allocator: std.mem.Allocator, bytes: []const u8, question: Question, transport: Transport): Received? {
        let reader = Reader.init(bytes, 0);
        const hdr = reader.readBytes(HEADER_LEN) ?? return null;
        const flags = std.mem.readInt(u16, hdr[2..4], .big);
        const questions = std.mem.readInt(u16, hdr[4..6], .big);
        const answers = std.mem.readInt(u16, hdr[6..8], .big);
        const authorities = std.mem.readInt(u16, hdr[8..10], .big);
        if ((flags & (FLAG_RESPONSE | OPCODE_MASK)) != FLAG_RESPONSE) return null;
        if (questions != 0) {
            const qwire = reader.readBytes(question.slice().len) ?? return null;
            if (!question.matches(qwire)) return null;
        }
        if (questions != 1) return Received.malformed;
        if ((flags & FLAG_TRUNCATED) != 0 && transport == .udp) return Received.truncated;
        if (msg := Message.parse(allocator, reader, question.kind, flags, answers, authorities)) {
            return Received{ reply: move msg };
        }
        return Received.malformed;
    }

    static fn parse(allocator: std.mem.Allocator, reader_in: Reader, asked: RecordType, flags: u16, answer_count: u16, authority_count: u16): Message? {
        let reader = Reader{ message: reader_in.message, at: reader_in.at, rest: reader_in.rest };
        const answers_at = reader.at;
        let answer_types: u16 = 0;
        let has_unusable = false;
        let cname_ttl: u32 = std.math.maxInt(u32);
        let lifetime: u32 = std.math.maxInt(u32);
        let i: u16 = 0;
        while (i < answer_count) : (i += 1) {
            const resource = reader.readResource() ?? return null;
            lifetime = @min(lifetime, resource.ttl);
            if (resource.is(.cname)) cname_ttl = @min(cname_ttl, resource.ttl);
            const kind_opt: RecordType? = if (asked == .any_type) RecordType.fromRepr(resource.kind) else asked;
            if (kind := kind_opt) {
                if (resource.is(kind)) {
                    const rec = Record.read(kind, resource.ttl, resource.data) ?? return null;
                    if (!rec.hasValidNames()) return null;
                    if (rec.isUsable(kind) && !(has_unusable && kind == .cname)) {
                        answer_types |= kind.bit();
                    } else {
                        has_unusable = true;
                    }
                }
            }
        }
        const rcode = flags & RCODE_MASK;
        if ((flags & FLAG_TRUNCATED) != 0 || (rcode != NOERROR && rcode != NXDOMAIN)) {
            lifetime = 0;
        } else if (rcode == NXDOMAIN || answer_types == 0) {
            lifetime = @min(lifetime, negativeTtl(reader, authority_count) ?? 0);
        }
        let shared = SharedBytes.fromSlice(allocator, reader.message) catch return null;
        return Message{
            bytes: move shared, asked: asked, answers_at: answers_at, answer_count: answer_count,
            answer_types: answer_types, rcode: rcode, has_unusable: has_unusable,
            cname_ttl: cname_ttl, lifetime: lifetime, age: 0,
        };
    }

    fn len(): usize { return _.bytes.slice().len; }

    fn question(): []const u8 {
        const s = _.bytes.slice();
        return if (HEADER_LEN <= _.answers_at && _.answers_at <= s.len) s[HEADER_LEN.._.answers_at] else "";
    }

    fn rcodeError(): DnsFault? {
        return switch (_.rcode) {
            NOERROR, NXDOMAIN => null,
            FORMERR => .eformerr,
            NOTIMP => .enotimp,
            REFUSED => .erefused,
            else => .eservfail,
        };
    }

    fn hasAnswers(): bool { return _.answer_count > 0; }
    fn isRefusal(): bool { return _.rcode == REFUSED; }

    fn intoRecords(move _): IntoRecordsResult {
        let is_ok = false;
        let fault: DnsFault = .enodata;
        if (_.rcode == NOERROR) {
            if (_.answer_count == 0) {
                fault = .enodata;
            } else if (_.answer_types != 0) {
                is_ok = true;
            } else if ((_.asked == .a || _.asked == .aaaa) && _.cname_ttl != std.math.maxInt(u32)) {
                is_ok = true;
            } else if ((_.asked == .mx || _.asked == .srv || _.asked == .ns || _.asked == .cname) && _.has_unusable) {
                fault = .ebadresp;
            } else if (_.asked == .mx || _.asked == .txt || _.asked == .srv || _.asked == .naptr || _.asked == .tlsa || _.asked == .any_type || _.asked == .caa) {
                is_ok = true;
            } else if (_.asked == .soa) {
                fault = .ebadresp;
            } else {
                fault = .enodata;
            }
        } else {
            fault = _.rcodeError() ?? .enotfound;
        }
        if (is_ok) return IntoRecordsResult{ ok: Records{ msg: move _ } };
        return IntoRecordsResult{ fault: fault };
    }
}

// RFC 2308 §5
fn negativeTtl(authorities_in: Reader, count: u16): u32? {
    let authorities = Reader{ message: authorities_in.message, at: authorities_in.at, rest: authorities_in.rest };
    let i: u16 = 0;
    while (i < count) : (i += 1) {
        const resource = authorities.readResource() ?? return null;
        if (resource.is(.soa)) {
            let soa_data = Reader{ message: resource.data.message, at: resource.data.at, rest: resource.data.rest };
            * = soa_data.readName() ?? return null;
            * = soa_data.readName() ?? return null;
            * = soa_data.readBytes(16) ?? return null;
            const minimum = soa_data.readU32() ?? return null;
            return @min(minimum, resource.ttl);
        }
    }
    return null;
}

pub struct RecordIter {
    reader: Reader,
    remaining: u16,
    kind: RecordType,
    cname_ttl: u32,
    age: u32,
    has_unusable: bool,

    fn next(*_): Record? {
        while (_.remaining > 0) {
            _.remaining -= 1;
            const res_opt = _.reader.readResource();
            if (res_opt == null) { _.remaining = 0; return null; }
            const res = res_opt.?;
            if (!res.is(_.kind)) continue;
            const ttl = @min(res.ttl, _.cname_ttl) -| _.age;
            if (rec := Record.read(_.kind, ttl, res.data)) {
                if (!_.has_unusable || rec.isUsable(_.kind)) return rec;
            }
        }
        return null;
    }
}

pub struct AddressIter {
    reader: Reader,
    remaining: u16,
    kind: RecordType,
    cname_ttl: u32,
    age: u32,

    fn next(*_): DnsAddress? {
        while (_.remaining > 0) {
            _.remaining -= 1;
            const res_opt = _.reader.readResource();
            if (res_opt == null) { _.remaining = 0; return null; }
            const res = res_opt.?;
            if (!res.is(_.kind)) continue;
            const ttl = @min(res.ttl, _.cname_ttl) -| _.age;
            if (addr := DnsAddress.read(_.kind, ttl, res.data.rest)) return addr;
        }
        return null;
    }
}

// The answer section of a reply.
pub struct Records {
    msg: Message,

    ~init() { _.msg.~init(); }
    fn asked(): RecordType { return _.msg.asked; }

    fn of(kind: RecordType): RecordIter {
        const count = if ((_.msg.answer_types & kind.bit()) != 0) _.msg.answer_count else 0;
        return RecordIter{
            reader: Reader.init(_.msg.bytes.slice(), _.msg.answers_at),
            remaining: count, kind: kind, cname_ttl: _.msg.cname_ttl,
            age: _.msg.age, has_unusable: _.msg.has_unusable,
        };
    }

    fn addresses(): AddressIter {
        const kind = _.msg.asked;
        const count = if ((_.msg.answer_types & kind.bit()) != 0) _.msg.answer_count else 0;
        return AddressIter{
            reader: Reader.init(_.msg.bytes.slice(), _.msg.answers_at),
            remaining: count, kind: kind, cname_ttl: _.msg.cname_ttl, age: _.msg.age,
        };
    }
}
