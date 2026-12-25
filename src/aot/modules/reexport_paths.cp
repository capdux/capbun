// Source: bun-v1.5.0 src/aot/modules/reexport_paths.rs | Eco: decouple

import load_proj from "../load/project.cp";

pub const FileId = load_proj.FileId;
pub const Atom = u32;

pub struct ReexportPath { raw: u32 }
pub struct ReexportChain { raw: u32 }
pub struct Request {
    file: FileId,
    name: Atom,
    fn eql(other: Request): bool { return _.file.raw == other.file.raw && _.name == other.name; }
}
pub struct PathStep { file: FileId, rest: ReexportPath?, target: FileId }
struct ChainLink { request: Request, first: Request?, rest: ReexportChain? }
struct ChainCacheKey { file: u32, name: Atom, has_end: bool, end_file: u32 }
struct PathInternKey { file: u32, has_rest: bool, rest_raw: u32 }
struct ChainPathKey { chain_raw: u32, has_last: bool, last_file: u32 }
struct Visit {
    request: Request,
    reexports: std.array_list.Managed(Request),
    next: usize,
    lowest: usize,
    is_open: bool,
    ~init() { _.reexports.deinit(); }
}
pub struct TreeRange { enter: usize, leave: usize }
enum WalkStep: u8 { Enter = 0, Leave = 1 }
struct WalkItem { node: usize, step: WalkStep }

pub struct ReexportGraphView {
    ctx: *!?,
    reexports_of_name_fn: *const fn (*!?, std.mem.Allocator, FileId, Atom): (std.array_list.Managed(Request)) ! std.mem.Allocator.Error,
    has_instances_fn: *const fn (*!?, FileId): bool,
}

pub struct RequestPredicate {
    ctx: *!?,
    call_fn: *const fn (*!?, Request): bool,
    fn matches(req: Request): bool { return _.call_fn(_.ctx, req); }
}

fn makeChainKey(req: Request, end: FileId?): ChainCacheKey {
    return ChainCacheKey{
        file: req.file.raw,
        name: req.name,
        has_end: end != null,
        end_file: if (e := end) e.raw else 0,
    };
}

fn makePathKey(file: FileId, rest: ReexportPath?): PathInternKey {
    return PathInternKey{
        file: file.raw,
        has_rest: rest != null,
        rest_raw: if (r := rest) r.raw else 0,
    };
}

fn makeChainPathKey(chain_raw: u32, last: FileId?): ChainPathKey {
    return ChainPathKey{
        chain_raw: chain_raw,
        has_last: last != null,
        last_file: if (l := last) l.raw else 0,
    };
}

pub struct ReexportPaths {
    allocator: std.mem.Allocator,
    links: std.array_list.Managed(ChainLink),
    chains: std.AutoHashMap(ChainCacheKey, ReexportChain?),
    steps: std.array_list.Managed(PathStep),
    paths: std.AutoHashMap(PathInternKey, ReexportPath),
    paths_of_chains: std.AutoHashMap(ChainPathKey, ReexportPath?),

    static fn init(allocator: std.mem.Allocator): ReexportPaths {
        return ReexportPaths{
            allocator: allocator,
            links: std.array_list.Managed(ChainLink).init(allocator),
            chains: std.AutoHashMap(ChainCacheKey, ReexportChain?).init(allocator),
            steps: std.array_list.Managed(PathStep).init(allocator),
            paths: std.AutoHashMap(PathInternKey, ReexportPath).init(allocator),
            paths_of_chains: std.AutoHashMap(ChainPathKey, ReexportPath?).init(allocator),
        };
    }

    ~init() {
        _.links.deinit();
        _.chains.deinit();
        _.steps.deinit();
        _.paths.deinit();
        _.paths_of_chains.deinit();
    }

    fn findChain(*_, graph: *const ReexportGraphView, root: Request, end: FileId?): (ReexportChain?)! {
        const root_key = makeChainKey(root, end);
        if (known := _.chains.get(root_key)) return known;

        let indexes = std.AutoHashMap(Request, usize).init(_.allocator);
        defer indexes.deinit();
        let visits = std.array_list.Managed(Visit).init(_.allocator);
        defer {
            for (*v of visits.items) v.~init();
            visits.deinit();
        }
        let path = std.array_list.Managed(usize).init(_.allocator);
        defer path.deinit();
        let open = std.array_list.Managed(usize).init(_.allocator);
        defer open.deinit();

        const root_reexports = graph.reexports_of_name_fn(graph.ctx, _.allocator, root.file, root.name)?;
        visits.append(Visit{ request: root, reexports: root_reexports, next: 0, lowest: 0, is_open: true })?;
        path.append(0)?;
        open.append(0)?;
        indexes.put(root, 0)?;

        while (path.items.len > 0) {
            const index = path.items[path.items.len - 1];
            if (visits.items[index].next < visits.items[index].reexports.items.len) {
                const next = visits.items[index].reexports.items[visits.items[index].next];
                visits.items[index].next += 1;
                if (_.chains.contains(makeChainKey(next, end))) continue;
                if (met := indexes.get(next)) {
                    if (visits.items[met].is_open && met < visits.items[index].lowest) {
                        visits.items[index].lowest = met;
                    }
                } else {
                    const met = visits.items.len;
                    indexes.put(next, met)?;
                    const next_re = graph.reexports_of_name_fn(graph.ctx, _.allocator, next.file, next.name)?;
                    visits.append(Visit{ request: next, reexports: next_re, next: 0, lowest: met, is_open: true })?;
                    path.append(met)?;
                    open.append(met)?;
                }
                continue;
            }
            * = path.pop();
            const lowest = visits.items[index].lowest;
            if (path.items.len > 0) {
                const before = path.items[path.items.len - 1];
                if (lowest < visits.items[before].lowest) visits.items[before].lowest = lowest;
            }
            if (lowest == index) {
                let first: usize = 0;
                let oi = open.items.len;
                while (oi > 0) {
                    oi -= 1;
                    if (open.items[oi] == index) { first = oi; break; }
                }
                const comp_slice = open.items[first..];
                for (member of comp_slice) visits.items[member].is_open = false;
                _.settle(visits.items, &indexes, comp_slice, end)?;
                open.items.len = first;
            }
        }
        return _.chains.get(root_key) ?? null;
    }

    fn settle(
        *_,
        visits: []const Visit,
        indexes: *const std.AutoHashMap(Request, usize),
        component: []const usize,
        end: FileId?,
    )! {
        let places = std.AutoHashMap(usize, usize).init(_.allocator);
        defer places.deinit();
        let place: usize = 0;
        while (place < component.len) : (place += 1) places.put(component[place], place)?;

        let exits = std.array_list.Managed(ReexportChain?).init(_.allocator);
        defer exits.deinit();
        exits.ensureTotalCapacity(component.len)?;
        let entered_from = std.array_list.Managed(std.array_list.Managed(usize)).init(_.allocator);
        defer { for (*e of entered_from.items) e.deinit(); entered_from.deinit(); }
        place = 0;
        while (place < component.len) : (place += 1) {
            entered_from.append(std.array_list.Managed(usize).init(_.allocator))?;
        }
        let reached = std.array_list.Managed(usize).init(_.allocator);
        defer reached.deinit();

        place = 0;
        while (place < component.len) : (place += 1) {
            const visit = visits[component[place]];
            let exit_opt: ReexportChain? = null;
            for (it of visit.reexports.items) {
                if (kc := _.chains.get(makeChainKey(it, end))) {
                    if (c := kc) { exit_opt = c; break; }
                }
            }
            exits.appendAssumeCapacity(exit_opt);
            const is_end = visit.reexports.items.len == 0 && (if (e := end) e.raw == visit.request.file.raw else true);
            if (exit_opt != null || is_end) reached.append(place)?;
            for (it of visit.reexports.items) {
                if (idx := indexes.get(it)) {
                    if (target := places.get(idx)) entered_from.items[target].append(place)?;
                }
            }
        }

        let distances = std.array_list.Managed(u32?).init(_.allocator);
        defer distances.deinit();
        distances.resize(component.len)?;
        for (*d of distances.items) d.* = null;
        for (p of reached.items) distances.items[p] = 0;

        let next_idx: usize = 0;
        while (next_idx < reached.items.len) : (next_idx += 1) {
            const p = reached.items[next_idx];
            let dist: u32? = null;
            if (d := distances.items[p]) dist = d + 1;
            for (before of entered_from.items[p].items) {
                if (distances.items[before] == null) {
                    distances.items[before] = dist;
                    reached.append(before)?;
                }
            }
        }

        let comp_chains = std.array_list.Managed(ReexportChain?).init(_.allocator);
        defer comp_chains.deinit();
        comp_chains.resize(component.len)?;
        let closer = std.array_list.Managed(usize?).init(_.allocator);
        defer closer.deinit();
        closer.resize(component.len)?;
        place = 0;
        while (place < component.len) : (place += 1) {
            comp_chains.items[place] = null;
            closer.items[place] = null;
        }

        for (p of reached.items) {
            const visit = visits[component[p]];
            if (distances.items[p] != 0) {
                const cur_d = distances.items[p] ?? 0;
                for (it of visit.reexports.items) {
                    if (idx := indexes.get(it)) {
                        if (tp := places.get(idx)) {
                            if (td := distances.items[tp]) {
                                if (td < cur_d) { closer.items[p] = tp; break; }
                            }
                        }
                    }
                }
            }
            let rest: ReexportChain? = exits.items[p];
            if (rest == null) {
                if (cp := closer.items[p]) rest = comp_chains.items[cp];
            }
            const chain = ReexportChain{ raw: u32(_.links.items.len) };
            const first_req: Request? = if (r := rest) _.link(r).request else null;
            _.links.append(ChainLink{ request: visit.request, first: first_req, rest: rest })?;
            comp_chains.items[p] = chain;
        }
        if (component.len > 1) {
            _.findFirstRequests(visits, indexes, &places, component, comp_chains.items, closer.items)?;
        }
        place = 0;
        while (place < component.len) : (place += 1) {
            const request = visits[component[place]].request;
            _.chains.put(makeChainKey(request, end), comp_chains.items[place])?;
        }
    }

    fn findFirstRequests(
        *_,
        visits: []const Visit,
        indexes: *const std.AutoHashMap(Request, usize),
        places: *const std.AutoHashMap(usize, usize),
        component: []const usize,
        comp_chains: []const ReexportChain?,
        closer: []const usize?,
    )! {
        let ranges = numberTree(_.allocator, closer)?;
        defer ranges.deinit();
        let seen = std.array_list.Managed(usize).init(_.allocator);
        defer seen.deinit();
        seen.resize(component.len)?;
        for (*s of seen.items) s.* = std.math.maxInt(usize);
        let work = std.array_list.Managed(usize).init(_.allocator);
        defer work.deinit();

        let place: usize = 0;
        while (place < component.len) : (place += 1) {
            const chain = comp_chains[place] ?? continue;
            const member = component[place];
            for (next of visits[member].reexports.items) {
                const target_opt: usize? = if (idx := indexes.get(next)) places.get(idx) else null;
                const target = target_opt ?? {
                    if (r := _.link(chain).rest) {
                        if (_.link(r).request.eql(next)) {
                            _.links.items[@as(usize, chain.raw)].first = next;
                            break;
                        }
                    }
                    continue;
                };
                if (comp_chains[target] != null && !treePasses(ranges.items, target, place)) {
                    _.links.items[@as(usize, chain.raw)].first = next;
                    break;
                }
                seen.items[place] = place;
                work.clearRetainingCapacity();
                if (seen.items[target] != place) {
                    seen.items[target] = place;
                    work.append(target)?;
                }
                let leads_to_end = false;
                while (at := work.pop()) {
                    const leaves_comp = if (c := comp_chains[at]) blk: {
                        const r_opt = _.link(c).rest;
                        if (r := r_opt) {
                            const r_req = _.link(r).request;
                            const r_place: usize? = if (r_idx := indexes.get(r_req)) places.get(r_idx) else null;
                            break :blk r_place == null;
                        }
                        break :blk true;
                    } else false;
                    if (leaves_comp || (comp_chains[at] != null && !treePasses(ranges.items, at, place))) {
                        leads_to_end = true;
                        break;
                    }
                    const re = visits[component[at]].reexports.items;
                    let ri = re.len;
                    while (ri > 0) {
                        ri -= 1;
                        if (idx := indexes.get(re[ri])) {
                            if (t := places.get(idx)) {
                                if (seen.items[t] != place) {
                                    seen.items[t] = place;
                                    work.append(t)?;
                                }
                            }
                        }
                    }
                }
                if (leads_to_end) {
                    _.links.items[@as(usize, chain.raw)].first = next;
                    break;
                }
            }
        }
    }

    fn link(chain: ReexportChain): ChainLink { return _.links.items[@as(usize, chain.raw)]; }
    fn step(path: ReexportPath): PathStep { return _.steps.items[@as(usize, path.raw)]; }

    fn intern(*_, file: FileId, rest: ReexportPath?): ReexportPath! {
        const target = if (r := rest) _.step(r).target else file;
        const gop = _.paths.getOrPut(makePathKey(file, rest))?;
        if (!gop.found_existing) {
            const id = ReexportPath{ raw: u32(_.steps.items.len) };
            _.steps.append(PathStep{ file: file, rest: rest, target: target })?;
            gop.value_ptr.* = id;
        }
        return gop.value_ptr.*;
    }

    fn pathOfChain(*_, graph: *const ReexportGraphView, start_chain: ReexportChain, last: FileId?): (ReexportPath?)! {
        let passed = std.array_list.Managed(ReexportChain).init(_.allocator);
        defer passed.deinit();
        let at: ReexportChain? = start_chain;
        let path: ReexportPath? = null;
        let is_known = false;
        while (chain := at) {
            if (known := _.paths_of_chains.get(makeChainPathKey(chain.raw, last))) {
                path = known;
                is_known = true;
                break;
            }
            passed.append(chain)?;
            at = _.link(chain).rest;
        }
        if (!is_known) {
            if (l := last) path = _.intern(l, null)?;
        }
        while (chain := passed.pop()) {
            const file = _.link(chain).request.file;
            if (graph.has_instances_fn(graph.ctx, file)) {
                path = _.intern(file, path)?;
            }
            _.paths_of_chains.put(makeChainPathKey(chain.raw, last), path)?;
        }
        return path;
    }

    fn findChainIn(*_, graph: *const ReexportGraphView, request: Request, ends: []const FileId?): (ReexportChain?)! {
        for (end of ends) {
            if (c := _.findChain(graph, request, end)?) return c;
        }
        return null;
    }

    fn findReexportPassed(*_, graph: *const ReexportGraphView, request: Request, ends: []const FileId?, pred: RequestPredicate): (Request?)! {
        const chain = _.findChainIn(graph, request, ends)? ?? return null;
        const first = _.link(chain).first ?? return null;
        let at = _.findChainIn(graph, first, ends)?;
        while (c := at) {
            const req = _.link(c).request;
            if (pred.matches(req)) return req;
            at = _.link(c).rest;
        }
        return null;
    }

    fn findPathBehind(*_, graph: *const ReexportGraphView, request: Request, ends: []const FileId?, last: FileId?): (ReexportPath?)! {
        const chain = _.findChainIn(graph, request, ends)? ?? return null;
        const rest = _.link(chain).rest ?? return null;
        return _.pathOfChain(graph, rest, last);
    }

    fn internPath(*_, files: []const FileId): (ReexportPath?)! {
        let path: ReexportPath? = null;
        let i = files.len;
        while (i > 0) {
            i -= 1;
            path = _.intern(files[i], path)?;
        }
        return path;
    }

    fn filesOfPath(allocator: std.mem.Allocator, start: ReexportPath): (std.array_list.Managed(FileId))! {
        let files = std.array_list.Managed(FileId).init(allocator);
        errdefer files.deinit();
        let at: ReexportPath? = start;
        while (p := at) {
            const st = _.step(p);
            files.append(st.file)?;
            at = st.rest;
        }
        return move files;
    }
}

fn treePasses(ranges: []const TreeRange, src_node: usize, place: usize): bool {
    return ranges[place].enter <= ranges[src_node].enter && ranges[src_node].enter < ranges[place].leave;
}

pub fn numberTree(allocator: std.mem.Allocator, parents: []const usize?): (std.array_list.Managed(TreeRange))! {
    let children = std.array_list.Managed(std.array_list.Managed(usize)).init(allocator);
    defer { for (*c of children.items) c.deinit(); children.deinit(); }
    let i: usize = 0;
    while (i < parents.len) : (i += 1) children.append(std.array_list.Managed(usize).init(allocator))?;
    let work = std.array_list.Managed(WalkItem).init(allocator);
    defer work.deinit();
    i = 0;
    while (i < parents.len) : (i += 1) {
        if (parent := parents[i]) {
            children.items[parent].append(i)?;
        } else {
            work.append(WalkItem{ node: i, step: .Enter })?;
        }
    }
    let ranges = std.array_list.Managed(TreeRange).init(allocator);
    errdefer ranges.deinit();
    ranges.resize(parents.len)?;
    for (*r of ranges.items) r.* = TreeRange{ enter: 0, leave: 0 };
    let next: usize = 0;
    while (item := work.pop()) {
        switch (item.step) {
            .Enter => {
                ranges.items[item.node].enter = next;
                next += 1;
                work.append(WalkItem{ node: item.node, step: .Leave })?;
                for (child of children.items[item.node].items) {
                    work.append(WalkItem{ node: child, step: .Enter })?;
                }
            },
            .Leave => ranges.items[item.node].leave = next,
        }
    }
    return move ranges;
}
