// Source: bun-v1.5.0 src/format/conformance/settled.rs | Eco: standalone

pub enum Verdict: u8 { Kept, Changed, GaveUp, Rejected }

pub struct OwnedBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedBuf { return OwnedBuf{ ptr: null, len_val: 0, cap: 0 }; }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        const needed = _.len_val + s.len;
        if (needed > _.cap) {
            let nc: usize = if (_.cap == 0) 64 else _.cap * 2;
            while (nc < needed) { nc *= 2; }
            unsafe {
                let mem = std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
                _.ptr = mem.ptr; _.cap = nc;
            }
        }
        if (*p := _.ptr) { unsafe { @memcpy(p[_.len_val.._.len_val + s.len], s); } _.len_val += s.len; }
    }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; }
    }
}

pub struct Comparison {
    verdict: Verdict,
    printed: OwnedBuf?,
    formatted: OwnedBuf?,

    ~init() {
        if (*p := _.printed) { p.~init(); }
        if (*f := _.formatted) { f.~init(); }
    }
}

pub struct SettledOptions {
    tailwind_enabled: bool = false,
    tailwind_follows_plugin: bool = false,
    sort_imports_enabled: bool = false,
    line_width: u16 = 80,
    use_tabs: bool = false,
    single_quote: bool = false,
    semicolons: bool = true,
}

/// Shorter classes come first; one without `-` is unknown (`null`).
pub fn rankByLength(class_name: []const u8): u32? {
    if (std.mem.indexOfScalar(u8, class_name, '-') == null) return null;
    return @intCast(class_name.len);
}

/// Parses a tab-separated `options` file (`name\tvalue` per line) for settled conformance tests.
pub fn parseOptions(text: []const u8): SettledOptions? {
    let opts = SettledOptions{};
    let pos: usize = 0;
    while (pos < text.len) {
        const nl = std.mem.indexOfScalarPos(u8, text, pos, '\n') ?? text.len;
        const line = text[pos..nl];
        pos = if (nl < text.len) nl + 1 else text.len;
        if (line.len == 0) continue;
        const tab = std.mem.indexOfScalar(u8, line, '\t') ?? return null;
        const name = line[0..tab];
        const value = line[tab + 1..];
        if (std.mem.eql(u8, name, "tailwind")) {
            opts.tailwind_enabled = true;
            opts.tailwind_follows_plugin = std.mem.eql(u8, value, "plugin");
        } else if (std.mem.eql(u8, name, "sortImports")) {
            opts.sort_imports_enabled = std.mem.eql(u8, value, "true");
        } else if (std.mem.eql(u8, name, "useTabs")) {
            opts.use_tabs = std.mem.eql(u8, value, "true");
        } else if (std.mem.eql(u8, name, "singleQuote")) {
            opts.single_quote = std.mem.eql(u8, value, "true");
        } else if (std.mem.eql(u8, name, "semi")) {
            opts.semicolons = std.mem.eql(u8, value, "true");
        } else if (std.mem.eql(u8, name, "printWidth")) {
            opts.line_width = std.fmt.parseInt(u16, value, 10) catch return null;
        }
    }
    return opts;
}

pub fn formatComparisonSummary(
    path: []const u8,
    original: []const u8,
    comp: Comparison,
    out: *OwnedBuf,
): bool {
    const formatter: []const u8 = if (f := comp.formatted)
        (if (std.mem.eql(u8, f.slice(), original)) "keeps" else "changes")
    else
        "rejects";
    let agrees = false;
    if (p := comp.printed) {
        if (f := comp.formatted) { agrees = std.mem.eql(u8, p.slice(), f.slice()); }
    } else {
        agrees = comp.formatted == null;
    }
    const agreement: []const u8 = if (agrees) "agree" else "DIFFER";
    out.appendSlice(formatter);
    out.appendSlice(" ");
    out.appendSlice(agreement);
    out.appendSlice(" ");
    out.appendSlice(path);
    out.appendSlice("\n");
    return agrees;
}
