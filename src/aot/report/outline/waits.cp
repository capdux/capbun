// Source: bun-v1.5.0 src/aot/report/outline/waits.rs | Eco: decouple

pub const MAX_JUMPS_LOOKED_AT: usize = 32;
pub const CONSOLE_METHODS_THAT_PRINT: [8][]const u8 = [ "debug", "dir", "error", "info", "log", "table", "trace", "warn" ];

pub struct TextSpan {
    start: u32,
    end: u32,
    fn contains(offset: u32): bool { return offset >= _.start && offset < _.end; }
}

pub struct Scope {
    index: u32,
    fn eql(other: Scope): bool { return _.index == other.index; }
}

/// Code that only runs together with an `await` or with I/O in the same loop or function.
pub struct Wait { scope: Scope?, range: TextSpan }

pub enum JumpKind: u8 { Break, Continue, Return, Throw, Other }

pub struct JumpStmt {
    start: u32,
    end: u32,
    kind: JumpKind,
    has_catching_block: bool,
    target_range: TextSpan?,
    function_scope: Scope?,
}

pub struct WaitSite {
    pos: u32,
    reaching_range: TextSpan,
    scope: Scope?,
    scope_start: u32?,
    function_scope: Scope?,
}

pub fn isConsolePrintMethod(name: []const u8): bool {
    for (m of CONSOLE_METHODS_THAT_PRINT) { if (std.mem.eql(u8, m, name)) return true; }
    return false;
}

pub fn isStandardStreamWrite(object_global: []const u8, stream_name: []const u8, method_name: []const u8): bool {
    return std.mem.eql(u8, method_name, "write") && std.mem.eql(u8, object_global, "process") &&
        (std.mem.eql(u8, stream_name, "stdout") || std.mem.eql(u8, stream_name, "stderr"));
}
fn scopeLess(a: Scope?, b: Scope?): bool {
    if (av := a) { if (bv := b) return av.index < bv.index; return false; }
    return b != null;
}
fn scopeEql(a: Scope?, b: Scope?): bool {
    if (av := a) { if (bv := b) return av.index == bv.index; return false; }
    return b == null;
}

struct WaitSortCtx {}
fn waitLess(_ctx: WaitSortCtx, a: Wait, b: Wait): bool {
    if (!scopeEql(a.scope, b.scope)) return scopeLess(a.scope, b.scope);
    return a.range.start < b.range.start;
}

struct JumpSortCtx {}
fn jumpLess(_ctx: JumpSortCtx, a: JumpStmt, b: JumpStmt): bool { return a.end < b.end; }

pub fn buildWaits(
    allocator: std.mem.Allocator,
    sites: []const WaitSite,
    for_await_waits: []const Wait,
    all_jumps: []const JumpStmt,
): std.array_list.Managed(Wait)! {
    let jumps = std.array_list.Managed(JumpStmt).init(allocator);
    defer jumps.deinit();
    for (j of all_jumps) {
        const keep = switch (j.kind) { .Break, .Continue, .Return => true, .Throw => j.has_catching_block, .Other => false };
        if (keep) jumps.append(j)?;
    }
    std.sort.pdq(JumpStmt, jumps.items, JumpSortCtx{}, jumpLess);

    let waits = std.array_list.Managed(Wait).init(allocator);
    errdefer waits.deinit();
    for (site of sites) {
        let range = site.reaching_range;
        if (ss := site.scope_start) { if (ss > range.start) range.start = ss; }
        let lo: usize = 0;
        let hi: usize = jumps.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (jumps.items[mid].end <= site.pos) { lo = mid + 1; } else { hi = mid; }
        }
        let looked: usize = 0;
        let idx = lo;
        while (idx > 0) {
            idx -= 1;
            const jump = jumps.items[idx];
            if (jump.start < range.start) break;
            const passes = if (tr := jump.target_range) tr.contains(site.pos) else scopeEql(jump.function_scope, site.function_scope);
            if (looked == MAX_JUMPS_LOOKED_AT || passes) { range.start = jump.end; break; }
            looked += 1;
        }
        waits.append(Wait{ scope: site.scope, range: range })?;
    }
    for (fw of for_await_waits) waits.append(fw)?;

    std.sort.pdq(Wait, waits.items, WaitSortCtx{}, waitLess);
    if (waits.items.len > 1) {
        let w: usize = 0;
        let r: usize = 1;
        while (r < waits.items.len) : (r += 1) {
            const later = waits.items[r];
            const earlier = waits.items[w];
            if (scopeEql(later.scope, earlier.scope) && later.range.start <= earlier.range.end) {
                if (later.range.end > waits.items[w].range.end) waits.items[w].range.end = later.range.end;
            } else {
                w += 1;
                waits.items[w] = later;
            }
        }
        waits.shrinkRetainingCapacity(w + 1);
    }
    return move waits;
}

pub fn isBesideWait(waits: []const Wait, scope: Scope?, offset: u32): bool {
    let lo: usize = 0;
    let hi: usize = waits.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const it = waits[mid];
        const le = if (!scopeEql(it.scope, scope)) scopeLess(it.scope, scope) else it.range.start <= offset;
        if (le) { lo = mid + 1; } else { hi = mid; }
    }
    if (lo == 0) return false;
    const last = waits[lo - 1];
    return scopeEql(last.scope, scope) && last.range.contains(offset);
}
