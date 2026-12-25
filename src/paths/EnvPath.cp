// Source: bun-v1.5.0 src/paths/EnvPath.rs | Eco: standalone
import bun from "bun";

const AbsPath = bun.AbsPath;
const OOM = bun.OOM;

pub struct EnvPathOptions {}

fn trimPathDelimiters(input: []const u8): []const u8 {
    let trimmed = input;
    while (trimmed.len > 0 && trimmed[0] == std.fs.path.delimiter) {
        trimmed = trimmed[1..];
    }
    while (trimmed.len > 0 && trimmed[trimmed.len - 1] == std.fs.path.delimiter) {
        trimmed = trimmed[0..trimmed.len - 1];
    }
    return trimmed;
}

/// Strip trailing path separator (`/` on POSIX, `/` or `\` on Windows),
/// matching bun-v1.5.0 `crate::without_trailing_sep`.
fn withoutTrailingSep(input: []const u8): []const u8 {
    let out = input;
    while (out.len > 1) {
        const last = out[out.len - 1];
        if (last == '/' || (bun.Environment.isWindows && last == '\\')) {
            out = out[0..out.len - 1];
        } else {
            break;
        }
    }
    return out;
}

fn PathComponentBuilder_(comptime opts: EnvPathOptions): type {
    return struct {
        env_path: *EnvPath(opts),
        path_buf: AbsPath(.{ .sep = .auto }),

        fn append(*_, component: string) {
            _.path_buf.append(component);
        }

        fn appendFmt(*_, comptime component_fmt: string, component_args: auto) {
            _.path_buf.appendFmt(component_fmt, component_args);
        }

        fn apply(*_): void ! OOM {
            _.env_path.append(&_.path_buf)?;
            _.path_buf.deinit();
        }
    };
}

pub fn EnvPath(comptime opts: EnvPathOptions): type {
    return struct {
        allocator: std.mem.Allocator,
        ptr: ([*]u8!)? = null,
        len: usize = 0,
        cap: usize = 0,

        static fn init(allocator: std.mem.Allocator): @This() {
            return .{ .allocator = allocator };
        }

        static fn initCapacity(allocator: std.mem.Allocator, capacity: usize): @This() ! OOM {
            if (capacity == 0) {
                return .{ .allocator = allocator };
            }
            const buf = unsafe { allocator.alloc(u8, capacity)? };
            return .{
                .allocator = allocator,
                .ptr = buf.ptr,
                .len = 0,
                .cap = buf.len,
            };
        }

        fn deinit(*_) {
            if (p := _.ptr) {
                if (_.cap > 0) {
                    unsafe { _.allocator.free(p[0.._.cap]); }
                }
                _.ptr = null;
                _.len = 0;
                _.cap = 0;
            }
        }

        ~init() {
            _.deinit();
        }

        fn slice(): string {
            if (p := _.ptr) {
                return unsafe { p[0.._.len] };
            }
            return "";
        }

        fn reserve(*_, additional: usize): void ! OOM {
            const needed = _.len + additional;
            if (needed <= _.cap) return;
            let new_cap = if (_.cap == 0) @max(needed, 64) else _.cap * 2;
            while (new_cap < needed) {
                new_cap *= 2;
            }
            const new_buf = unsafe { _.allocator.alloc(u8, new_cap)? };
            if (p := _.ptr) {
                if (_.len > 0) {
                    unsafe { @memcpy(new_buf[0.._.len], p[0.._.len]); }
                }
                if (_.cap > 0) {
                    unsafe { _.allocator.free(p[0.._.cap]); }
                }
            }
            _.ptr = new_buf.ptr;
            _.cap = new_buf.len;
        }

        /// Append raw bytes trimmed of outer PATH delimiters and trailing separators (bun-v1.5.0).
        fn appendBytes(*_, input: []const u8): void ! OOM {
            const trimmed = withoutTrailingSep(trimPathDelimiters(input));
            if (trimmed.len == 0) return;

            if (_.len != 0) {
                _.reserve(trimmed.len + 1)?;
                const p = _.ptr.?;
                unsafe {
                    p[_.len] = std.fs.path.delimiter;
                    @memcpy(p[_.len + 1 .. _.len + 1 + trimmed.len], trimmed);
                }
                _.len += 1 + trimmed.len;
            } else {
                _.reserve(trimmed.len)?;
                const p = _.ptr.?;
                unsafe {
                    @memcpy(p[0..trimmed.len], trimmed);
                }
                _.len = trimmed.len;
            }
        }

        fn append(*_, input: auto): void ! OOM {
            const trimmed: string = switch (@TypeOf(input)) {
                []u8, []const u8 => withoutTrailingSep(trimPathDelimiters(input)),
                else => input.slice(),
            };

            if (trimmed.len == 0) {
                return;
            }

            if (_.len != 0) {
                _.reserve(trimmed.len + 1)?;
                const p = _.ptr.?;
                unsafe {
                    p[_.len] = std.fs.path.delimiter;
                    @memcpy(p[_.len + 1 .. _.len + 1 + trimmed.len], trimmed);
                }
                _.len += 1 + trimmed.len;
            } else {
                _.reserve(trimmed.len)?;
                const p = _.ptr.?;
                unsafe {
                    @memcpy(p[0..trimmed.len], trimmed);
                }
                _.len = trimmed.len;
            }
        }

        const PathComponentBuilder = PathComponentBuilder_(opts);

        fn pathComponentBuilder(*_): PathComponentBuilder {
            return .{
                .env_path = _,
                .path_buf = .init(),
            };
        }
    };
}
