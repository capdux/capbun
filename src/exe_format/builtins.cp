// Source: bun-v1.5.0 src/exe_format/builtins.rs | Eco: standalone
//! Read-only view of a bun executable's builtin JS module sources (`__bun_builtins` / `.bun_builtins` / `.bunblt`).
//! Everything is bounds-checked up front in `Builtins.parse`; accessors cannot panic on a validated view.
import std from "std";
import bun from "bun";

const MAGIC: [8]u8 = [ 'B', 'U', 'N', 'B', 'L', 'T', 'N', 'S' ];
const FORMAT_VERSION: u32 = 2;
pub const HEADER_SIZE: usize = 48;
const RECORD_SIZE: usize = 6 * 4;

pub err BuiltinsError {
    /// Not an ELF, Mach-O or PE file we can read.
    UnrecognizedExecutable,
    /// The executable has no builtins section.
    MissingSection,
    /// The section is present but not in a recognized layout.
    Invalid,
    UnsupportedVersion,
    /// Sources were built for a different JSC version or set of private names.
    EngineMismatch,
}

pub fn errorName(e: BuiltinsError): []const u8 {
    if (e == error.UnrecognizedExecutable) return "UnrecognizedExecutable";
    if (e == error.MissingSection) return "MissingBuiltinsSection";
    if (e == error.Invalid) return "InvalidBuiltinsSection";
    if (e == error.UnsupportedVersion) return "UnsupportedBuiltinsVersion";
    return "BuiltinsEngineMismatch";
}

pub struct BuiltinModule {
    /// Registry specifier, e.g. `node:fs` or `internal:streams/readable`.
    name: []const u8,
    /// `builtin://node/fs`
    url: []const u8,
    /// Latin-1 module source.
    source: []const u8,
}

pub struct DepIter {
    deps: []const u8,
    cur: usize,
    end: usize,

    fn next(*_): u32? {
        if (_.cur >= _.end) return null;
        const val = u16At(_.deps, _.cur * 2);
        _.cur += 1;
        return @as(u32, val);
    }
}

/// A validated read-only view over one executable's builtins section.
pub struct Builtins {
    /// Identifies these sources to bytecode generated from them (`decodeBuiltinFunction` stamp).
    source_stamp: u32,
    /// Identifies the JavaScriptCore version and private names of the bun that wrote the section.
    engine_stamp: u32,
    count: u32,
    records: []const u8,
    dep_offsets: []const u8,
    deps: []const u8,
    data: []const u8,

    /// Parse a builtins section (header onward). Trailing bytes past the blob are ignored.
    static fn parse(section: []const u8): Builtins!BuiltinsError {
        if (section.len < HEADER_SIZE || !std.mem.eql(u8, section[0..8], MAGIC[0..8])) {
            return error.Invalid;
        }
        if (u32At(section, 8) != FORMAT_VERSION) {
            return error.UnsupportedVersion;
        }
        const source_stamp = u32At(section, 12);
        const count = u32At(section, 16);
        const modules_offset = @as(usize, u32At(section, 20));
        const dep_offsets_offset = @as(usize, u32At(section, 24));
        const deps_offset = @as(usize, u32At(section, 28));
        const data_offset = @as(usize, u32At(section, 32));
        const data_len = @as(usize, u32At(section, 36));
        const engine_stamp = u32At(section, 40);

        const n = @as(usize, count);
        const rec_mul = @mulWithOverflow(n, RECORD_SIZE);
        if (rec_mul[1] != 0) return error.Invalid;
        const records = subSlice(section, modules_offset, rec_mul[0])?;

        const dep_off_len = @mulWithOverflow(n +| 1, @as(usize, 2));
        if (dep_off_len[1] != 0) return error.Invalid;
        const dep_offsets = subSlice(section, dep_offsets_offset, dep_off_len[0])?;
        const deps_len = @as(usize, u16At(dep_offsets, n * 2));
        const deps = subSlice(section, deps_offset, deps_len * 2)?;
        const data = subSlice(section, data_offset, data_len)?;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const r = records[i * RECORD_SIZE .. i * RECORD_SIZE + RECORD_SIZE];
            let k: usize = 0;
            while (k < 3) : (k += 1) {
                * = subSlice(data, @as(usize, u32At(r, k * 8)), @as(usize, u32At(r, k * 8 + 4)))?;
            }
        }
        let prev: usize = 0;
        let di: usize = 0;
        while (di <= n) : (di += 1) {
            const off = @as(usize, u16At(dep_offsets, di * 2));
            if (off < prev || off > deps_len) return error.Invalid;
            prev = off;
        }
        let dj: usize = 0;
        while (dj < deps_len) : (dj += 1) {
            if (@as(u32, u16At(deps, dj * 2)) >= count) return error.Invalid;
        }

        return Builtins{
            source_stamp: source_stamp,
            engine_stamp: engine_stamp,
            count: count,
            records: records,
            dep_offsets: dep_offsets,
            deps: deps,
            data: data,
        };
    }

    /// Returns `_` if the bun that owns `host` can compile these sources.
    fn requireSameEngine(host: *const Builtins): Builtins!BuiltinsError {
        if (_.engine_stamp != 0 && _.engine_stamp == host.engine_stamp) {
            return _;
        }
        return error.EngineMismatch;
    }

    fn module(id: u32): BuiltinModule? {
        if (id >= _.count) return null;
        const base = @as(usize, id) * RECORD_SIZE;
        const r = _.records[base .. base + RECORD_SIZE];
        const n_off = @as(usize, u32At(r, 0));
        const n_len = @as(usize, u32At(r, 4));
        const u_off = @as(usize, u32At(r, 8));
        const u_len = @as(usize, u32At(r, 12));
        const s_off = @as(usize, u32At(r, 16));
        const s_len = @as(usize, u32At(r, 20));
        return BuiltinModule{
            name: _.data[n_off .. n_off + n_len],
            url: _.data[u_off .. u_off + u_len],
            source: _.data[s_off .. s_off + s_len],
        };
    }

    /// The id of the module whose registry specifier is exactly `name`.
    fn find(name: []const u8): u32? {
        let id: u32 = 0;
        while (id < _.count) : (id += 1) {
            if (m := _.module(id)) {
                if (std.mem.eql(u8, m.name, name)) return id;
            }
        }
        return null;
    }

    /// The modules `id` can require at evaluation or lazily.
    fn dependencies(id: u32): DepIter {
        if (id >= _.count) {
            return DepIter{ deps: _.deps, cur: 0, end: 0 };
        }
        const start = @as(usize, u16At(_.dep_offsets, @as(usize, id) * 2));
        const end = @as(usize, u16At(_.dep_offsets, @as(usize, id) * 2 + 2));
        return DepIter{ deps: _.deps, cur: start, end: end };
    }
}

pub fn u32At(bytes: []const u8, offset: usize): u32 {
    return std.mem.readInt(u32, bytes[offset .. offset + 4][0..4], .little);
}

fn u16At(bytes: []const u8, offset: usize): u16 {
    return std.mem.readInt(u16, bytes[offset .. offset + 2][0..2], .little);
}

fn subSlice(bytes: []const u8, offset: usize, len: usize): ([]const u8)!BuiltinsError {
    const end_ov = @addWithOverflow(offset, len);
    if (end_ov[1] != 0 || end_ov[0] > bytes.len) return error.Invalid;
    return bytes[offset..end_ov[0]];
}

pub struct ByteSpan {
    offset: usize,
    len: usize,
}

/// Owned byte buffer with RAII destructor for image reads.
pub struct ImageBytes {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,

    static fn allocZeroed(len: usize): ImageBytes {
        if (len == 0) return ImageBytes{ ptr: undefined, len_val: 0 };
        const buf = unsafe { bun.handleOom(bun.default_allocator.alloc(u8, len)) };
        @memset(buf, 0);
        return ImageBytes{ ptr: buf.ptr, len_val: buf.len };
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    ~init() {
        if (_.len_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.len_val]); }
            _.len_val = 0;
        }
    }
}

pub type ReadAtFn = *const fn (*!?, usize, []u8) bool;

/// Streaming read handle over an executable image of known length.
pub struct ImageReader {
    len: usize,
    ctx: *!?,
    read_fn: ReadAtFn,

    fn range(offset: usize, len: usize): ByteSpan!BuiltinsError {
        const end_ov = @addWithOverflow(offset, len);
        if (end_ov[1] != 0 || end_ov[0] > _.len) return error.Invalid;
        return ByteSpan{ offset: offset, len: len };
    }

    fn readBytes(*_, offset: usize, len: usize): ImageBytes!BuiltinsError {
        * = _.range(offset, len)?;
        let out = ImageBytes.allocZeroed(len);
        if (_.read_fn(_.ctx, offset, out.sliceMut())) {
            return move out;
        }
        return error.Invalid;
    }
}
