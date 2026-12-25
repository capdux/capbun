// Source: bun-v1.5.0 src/sema/program/earlier_outputs.rs | Eco: standalone
//! Tracks files written by earlier builds so checking ignores their duplicate global declarations.

pub type FileId = u32;
pub type Atom = u32;

pub const WRITTEN_BY_BUILD: []const u8 = "// Written by bun build";
pub const WRITTEN_WITH_BUNDLE: []const u8 = "// Written by bun build, like the JavaScript beside it,";

pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn from_slice(src: []const u8): ByteBuf { let out = ByteBuf{}; out.append(src); return out; }
    fn bytes(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn append(*_, src: []const u8) {
        if (src.len == 0) return;
        const need = _.len_val + src.len;
        if (need > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
            while (nc < need) nc *= 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; @memcpy(p[_.len_val..need], src); } }
        _.len_val = need;
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct FileIdVec {
    ptr: ([*]FileId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const FileId {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]FileId = undefined;
        return empty[0..0];
    }
    fn contains(id: FileId): bool { for (it of _.slice()) if (it == id) return true; return false; }
    fn push(*_, id: FileId) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(FileId, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = id; } }
        _.len_val += 1;
    }
    fn insert_unique(*_, id: FileId) { if (!_.contains(id)) _.push(id); }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct BuildFiles {
    output_directories: []const []const u8 = [],
    inputs: []const []const u8 = [],
    packages: []const []const u8 = [],
    publishes_types: bool = false,
}

pub struct PackageAround {
    directory: []const u8,
    name: ByteBuf,
    ~init() { _.name.~init(); }
}

pub fn written_by_build(package: []const u8, source: []const u8, is_beside_bundle: bool): ByteBuf {
    let raw = ByteBuf.from_slice(if (is_beside_bundle) WRITTEN_WITH_BUNDLE else WRITTEN_BY_BUILD);
    if (package.len > 0) raw.append(" for ");
    raw.append(package); raw.append(" from "); raw.append(source);
    let out = ByteBuf{};
    const s = raw.bytes();
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\r' || s[i] == '\n') { out.append("?"); i += 1; }
        else if (i + 2 < s.len && s[i] == 0xE2 && s[i + 1] == 0x80 && (s[i + 2] == 0xA8 || s[i + 2] == 0xA9)) { out.append("?"); i += 3; }
        else { out.append(s[i .. i + 1]); i += 1; }
    }
    return out;
}

pub struct EarlierHost {
    ctx: *!? = null,
    is_file: *const fn (*!?, []const u8) bool,
    read_package_name: *const fn (*!?, []const u8) ByteBuf,
    by_path: *const fn (*!?, []const u8) FileId?,
    file_name: *const fn (*!?, FileId) []const u8,
    hir_text: *const fn (*!?, FileId) []const u8,
    is_lib: *const fn (*!?, FileId) bool,
    is_js: *const fn (*!?, FileId) bool,
    is_declaration: *const fn (*!?, FileId) bool,
    is_root_or_referenced: *const fn (*!?, []const u8) bool,
    has_shared_script_value: *const fn (*!?, FileId, FileId?, []const FileId) bool,
}

fn parent_dir(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return if (i == 0) "/" else path[0..i];
    }
    return "";
}

fn join_inside(dir: []const u8, name: []const u8): ByteBuf {
    let out = ByteBuf{};
    if (dir.len > 0 && !std.mem.eql(u8, dir, ".")) {
        out.append(dir);
        if (dir[dir.len - 1] != '/') out.append("/");
    }
    out.append(name);
    return out;
}

pub fn package_around(host: EarlierHost, path: []const u8): PackageAround? {
    let dir = parent_dir(path);
    while (dir.len > 0) {
        const pkg = join_inside(dir, "package.json");
        if (host.is_file(host.ctx, pkg.bytes())) {
            const name = host.read_package_name(host.ctx, pkg.bytes());
            return PackageAround{ directory: dir, name: move name };
        }
        const next = parent_dir(dir);
        if (next.len == dir.len) break;
        dir = next;
    }
    return null;
}

pub struct EarlierOutputs {
    build_files: BuildFiles = BuildFiles{},
    current_directory: []const u8 = "",
    earlier_outputs: FileIdVec = FileIdVec{},

    fn is_earlier_output(file: FileId): bool { return _.earlier_outputs.contains(file); }
    fn code_of(host: EarlierHost, source: []const u8): FileId? {
        if (std.mem.endsWith(u8, source, ".d.ts")) {
            let js = ByteBuf.from_slice(source[0 .. source.len - 5]);
            js.append(".js");
            return host.by_path(host.ctx, js.bytes());
        }
        return host.by_path(host.ctx, source);
    }
    fn is_in_node_modules(path: []const u8): bool {
        const cwd = _.current_directory;
        const below = if (cwd.len > 0 && std.mem.startsWith(u8, path, cwd)) path[cwd.len..] else path;
        return std.mem.indexOf(u8, below, "/node_modules/") != null;
    }
    fn is_among_outputs(path: []const u8): bool {
        for (dir of _.build_files.output_directories) if (std.mem.startsWith(u8, path, dir)) return true;
        return false;
    }
    fn last_line(host: EarlierHost, file: FileId): []const u8 {
        const text = std.mem.trimRight(u8, host.hir_text(host.ctx, file), "\r\n");
        if (idx := std.mem.lastIndexOfScalar(u8, text, '\n')) return text[idx + 1 ..];
        return text;
    }
    fn source_in_this_project(host: EarlierHost, file: FileId, declaring: []const FileId): ByteBuf? {
        const line = _.last_line(host, file);
        let rest: []const u8 = "";
        if (std.mem.startsWith(u8, line, WRITTEN_WITH_BUNDLE)) rest = line[WRITTEN_WITH_BUNDLE.len..]
        else if (std.mem.startsWith(u8, line, WRITTEN_BY_BUILD)) rest = line[WRITTEN_BY_BUILD.len..]
        else return null;
        const sep = std.mem.indexOf(u8, rest, " from ");
        if (sep == null) return null;
        let pkg = rest[0..sep.?];
        if (std.mem.startsWith(u8, pkg, " for ")) pkg = pkg[5..];
        const path = host.file_name(host.ctx, file);
        let source = join_inside(parent_dir(path), rest[sep.? + 6 ..]);
        const loaded = host.by_path(host.ctx, source.bytes());
        if (loaded != null && loaded.? == file) return null;
        const in_proj = loaded != null || host.is_root_or_referenced(host.ctx, source.bytes());
        const among = _.is_among_outputs(path);
        if (in_proj && among) return source;
        if (in_proj && !among) {
            if (around := package_around(host, source.bytes())) {
                if (!std.mem.eql(u8, around.name.bytes(), pkg)) return null;
            } else if (pkg.len > 0) return null;
            if (pkg.len == 0) {
                if (loaded == null) return null;
                let found = false;
                for (d of declaring) if (d == loaded.?) { found = true; break; }
                if (!found) return null;
            }
            return source;
        }
        if (!in_proj && among) {
            for (p of _.build_files.packages) {
                if (std.mem.eql(u8, p, pkg) && (!host.is_declaration(host.ctx, file) || !host.is_file(host.ctx, source.bytes()))) {
                    return source;
                }
            }
        }
        return null;
    }
    fn set_earlier_outputs_aside(*_, host: EarlierHost, declaring: *FileIdVec) {
        if (_.build_files.output_directories.len == 0) return;
        let inputs = FileIdVec{};
        for (inp of _.build_files.inputs) if (id := host.by_path(host.ctx, inp)) inputs.insert_unique(id);
        let scripts = FileIdVec{};
        let typed = FileIdVec{};
        for (file of declaring.slice()) {
            if (host.is_lib(host.ctx, file) || _.is_in_node_modules(host.file_name(host.ctx, file))) continue;
            if (host.is_js(host.ctx, file)) scripts.push(file) else typed.push(file);
        }
        for (file of typed.slice()) {
            if (inputs.contains(file)) continue;
            if (src := _.source_in_this_project(host, file, declaring.slice())) {
                const code = _.code_of(host, src.bytes());
                const has_types = (code != null || !std.mem.endsWith(u8, src.bytes(), ".d.ts")) &&
                    host.has_shared_script_value(host.ctx, file, code, scripts.slice());
                if (!has_types) _.earlier_outputs.insert_unique(file);
            }
        }
        let w: usize = 0;
        for (file of declaring.slice()) {
            if (!_.is_earlier_output(file)) {
                unsafe { if (declaring.ptr != null) { let p = declaring.ptr.?; p[w] = file; } }
                w += 1;
            }
        }
        declaring.len_val = w;
    }
    ~init() { _.earlier_outputs.~init(); }
}
