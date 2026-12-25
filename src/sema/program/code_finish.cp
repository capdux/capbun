// Source: bun-v1.5.0 src/sema/program/code_finish.rs | Eco: standalone
//! Finishes compiled code modules, resolves code answers, and orders code files in the dependency graph.

pub type FileId = u32;
pub type Atom = u32;
pub type HostModuleId = u32;
pub type HostPayloadId = u32;
pub type LoaderKind = u8;

pub enum FileRole: u8 { Normal, TypesOnly }
pub enum ExternalKind: u8 { Explicit, UncompiledCode }
pub enum ComputedUnknown: u8 { Dynamic, ExternalCandidate }

pub union(enum) ImportSpecifier { Constant: Atom, Pattern: u32, OneOf: u32, Unknown: void }
pub struct ImportSite { specifier: ImportSpecifier = .Unknown }
pub struct ExternalRes { specifier: []const u8 = "", kind: ExternalKind = .Explicit }

pub union(enum) CodeResolution {
    File: []const u8,
    HostModule: HostModuleId,
    External: ExternalRes,
    Erased: void,
    NotFound: u32,
}

pub union(enum) ComputedCandidate { File: []const u8, HostModule: HostModuleId }
pub struct ComputedSpelling { text: []const u8 = "", candidate: u32 = 0 }
pub struct ComputedCandidatesRes { candidates: []const ComputedCandidate = [], spellings: []const ComputedSpelling = [] }
pub struct ComputedAllRes { cause: ComputedUnknown = .Dynamic, host_modules: []const ComputedCandidate = [] }
pub union(enum) ComputedResolution { Candidates: ComputedCandidatesRes, All: ComputedAllRes }
pub union(enum) SiteResolution { Constant: CodeResolution, Computed: ComputedResolution }
pub union(enum) ComputedTarget { File: FileId, HostModule: HostModuleId }
pub struct SpellingEntry { atom: Atom = 0, target: ComputedTarget = .File(0) }

pub struct ComputedTargets {
    is_all: bool = false,
    cause: ComputedUnknown = .Dynamic,
    files: []const FileId = [],
    host_modules: []const HostModuleId = [],
    spellings: []const SpellingEntry = [],
}

pub struct ExternalAnswer { specifier: Atom = 0, kind: ExternalKind = .Explicit }

pub union(enum) CodeAnswer {
    File: FileId,
    HostModule: HostModuleId,
    External: ExternalAnswer,
    Erased: void,
    NotFound: u32,
    Computed: ComputedTargets,
}

pub struct U32List {
    ptr: ([*]u32!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn mutSlice(*_): []u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn push(*_, v: u32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = v; } }
        _.len_val += 1;
    }
    fn sortAndDedup(*_) {
        let items = _.mutSlice();
        if (items.len < 2) return;
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            let j = i;
            while (j > 0 && items[j - 1] > key) { items[j] = items[j - 1]; j -= 1; }
            items[j] = key;
        }
        let w: usize = 1;
        let r: usize = 1;
        while (r < items.len) : (r += 1) { if (items[r] != items[w - 1]) { items[w] = items[r]; w += 1; } }
        _.len_val = w;
    }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

pub struct AnswerList {
    ptr: ([*]CodeAnswer!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const CodeAnswer { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]CodeAnswer = undefined; return e[0..0]; }
    fn push(*_, item: CodeAnswer) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(CodeAnswer, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

pub struct InternerView {
    ctx: *!? = null,
    intern_fn: (*const fn (*!?, []const u8) Atom)? = null,
    fn intern(text: []const u8): Atom { if (f := _.intern_fn) return f(_.ctx, text); return 0; }
}

pub struct TargetFiles {
    targets: []const FileId? = [],
    cursor: usize = 0,
    fn nextFile(*_): FileId? {
        if (_.cursor >= _.targets.len) return null;
        const item = _.targets[_.cursor];
        _.cursor += 1;
        return item;
    }
    fn advance(*_, count: usize) {
        const next = _.cursor + count;
        _.cursor = if (next < _.targets.len) next else _.targets.len;
    }
    fn hasNullWithin(count: usize): bool {
        let k: usize = 0;
        while (k < count && _.cursor + k < _.targets.len) : (k += 1) {
            if (_.targets[_.cursor + k] == null) return true;
        }
        return false;
    }
    fn isExhausted(): bool { return _.cursor >= _.targets.len; }
}

pub struct CompiledModule {
    code_answers: AnswerList = AnswerList{},
    implied_answers: AnswerList = AnswerList{},
    host_module: HostModuleId? = null,
    loader: LoaderKind = 0,
    is_aot_source: bool = false,
    is_in_node_modules: bool = false,
    ~init() { _.code_answers.~init(); _.implied_answers.~init(); }
}

pub struct Module {
    path_text: []const u8 = "",
    file_name: []const u8 = "",
    role: FileRole = .Normal,
    is_lib: bool = false,
    is_in_types_program: bool = false,
    runs_other_code: bool = false,
    holds_code_that_never_runs: bool = false,
    edges: U32List = U32List{},
    code_edges: U32List = U32List{},
    compiled: CompiledModule? = null,

    fn edgeAt(index: usize): FileId? {
        const e = _.edges.slice();
        if (index < e.len) return e[index];
        const ce = _.code_edges.slice();
        const rem = index - e.len;
        if (rem < ce.len) return ce[rem];
        return null;
    }
    ~init() {
        _.edges.~init();
        _.code_edges.~init();
        if (_.compiled != null) { let c = move _.compiled.?; drop(c); _.compiled = null; }
    }
}

pub struct CodeEntry {
    file: FileId? = null,
    targets: []const u32 = [],
    host_module: HostModuleId? = null,
    host_payload: HostPayloadId? = null,
    loader: LoaderKind = 0,
    is_aot_source: bool = false,
}

pub struct LoadedCode {
    import_sites: []const ImportSite = [],
    resolutions: []const SiteResolution = [],
    implied: []const CodeResolution = [],
}

pub struct CodeGraph {
    is_compile_build: bool = false,
    entry_points: U32List = U32List{},
    compiled_files: U32List = U32List{},
    host_modules: U32List = U32List{},
    ~init() { _.entry_points.~init(); _.compiled_files.~init(); _.host_modules.~init(); }
}

pub struct AnswersPair {
    written: AnswerList = AnswerList{},
    implied: AnswerList = AnswerList{},
    ~init() { _.written.~init(); _.implied.~init(); }
}

fn countFilesInResolution(res: SiteResolution): usize {
    switch (res) {
        .Constant c => {
            switch (c) {
                .File _ => return 1,
                .HostModule _ => return 0,
                .External _ => return 0,
                .Erased => return 0,
                .NotFound _ => return 0,
            }
        }
        .Computed comp => {
            let list: []const ComputedCandidate = [];
            switch (comp) {
                .Candidates cc => { list = cc.candidates; }
                .All ca => { list = ca.host_modules; }
            }
            let count: usize = 0;
            for (cand of list) {
                switch (cand) {
                    .File _ => { count += 1; }
                    .HostModule _ => {}
                }
            }
            return count;
        }
    }
}

pub fn constantAnswer(atoms: InternerView, written: Atom?, resolution: CodeResolution, targets: *TargetFiles): CodeAnswer {
    switch (resolution) {
        .File path => {
            if (target := targets.nextFile()) return .File(target);
            let spec: Atom = 0;
            if (w := written) spec = w else spec = atoms.intern(path);
            return .External(ExternalAnswer{ specifier: spec, kind: .UncompiledCode });
        }
        .HostModule m => return .HostModule(m),
        .External ext => return .External(ExternalAnswer{ specifier: atoms.intern(ext.specifier), kind: ext.kind }),
        .Erased => return .Erased,
        .NotFound failure => return .NotFound(failure),
    }
}

pub fn answerOf(atoms: InternerView, written: ImportSpecifier, resolution: SiteResolution, targets: *TargetFiles): CodeAnswer {
    let cause: ComputedUnknown? = null;
    let candidates: []const ComputedCandidate = [];
    let spellings: []const ComputedSpelling = [];
    switch (resolution) {
        .Constant c => {
            let w: Atom? = null;
            switch (written) {
                .Constant spec => { w = spec; }
                .Pattern _ => {}
                .OneOf _ => {}
                .Unknown => {}
            }
            return constantAnswer(atoms, w, c, targets);
        }
        .Computed comp => {
            switch (comp) {
                .Candidates cc => { candidates = cc.candidates; spellings = cc.spellings; }
                .All ca => { cause = ca.cause; candidates = ca.host_modules; }
            }
        }
    }
    let has_missing = false;
    for (cand of candidates) {
        switch (cand) {
            .File _ => { if (targets.nextFile() == null) has_missing = true; }
            .HostModule _ => {}
        }
    }
    * = spellings;
    let effective_cause: ComputedUnknown? = cause;
    if (effective_cause == null && has_missing) effective_cause = .ExternalCandidate;
    if (ec := effective_cause) return .Computed(ComputedTargets{ is_all: true, cause: ec });
    return .Computed(ComputedTargets{ is_all: false });
}

pub fn findAnswersSoFar(atoms: InternerView, code: LoadedCode, target_files: []const FileId?): AnswersPair {
    let targets = TargetFiles{ targets: target_files, cursor: 0 };
    let written = AnswerList{};
    let i: usize = 0;
    while (i < code.import_sites.len && i < code.resolutions.len) : (i += 1) {
        const res = code.resolutions[i];
        const count = countFilesInResolution(res);
        if (!targets.hasNullWithin(count)) {
            written.push(answerOf(atoms, code.import_sites[i].specifier, res, *targets));
        } else {
            switch (res) {
                .Constant _ => written.push(.Erased),
                .Computed _ => written.push(.Computed(ComputedTargets{ is_all: true, cause: .ExternalCandidate })),
            }
            targets.advance(count);
        }
    }
    let implied = AnswerList{};
    for (res of code.implied) {
        let is_file = false;
        switch (res) { .File _ => { is_file = true; }, .HostModule _ => {}, .External _ => {}, .Erased => {}, .NotFound _ => {} }
        if (!(is_file && targets.hasNullWithin(1))) {
            implied.push(constantAnswer(atoms, null, res, *targets));
        } else {
            targets.advance(1);
            implied.push(.Erased);
        }
    }
    return AnswersPair{ written: move written, implied: move implied };
}

pub fn uniqueFiles(targets: []const FileId?): U32List {
    let out = U32List{};
    for (t of targets) {
        if (f := t) {
            let found = false;
            for (existing of out.slice()) { if (existing == f) { found = true; break; } }
            if (!found) out.push(f);
        }
    }
    return out;
}

pub fn removeCodeOnlyEdges(is_in_types_program: []const bool, module: *Module) {
    let all_in = true;
    for (edge of module.edges.slice()) {
        if (@as(usize, edge) >= is_in_types_program.len || !is_in_types_program[@as(usize, edge)]) { all_in = false; break; }
    }
    if (!all_in) {
        let kept = U32List{};
        for (edge of module.edges.slice()) {
            if (@as(usize, edge) < is_in_types_program.len && is_in_types_program[@as(usize, edge)]) kept.push(edge);
        }
        module.edges = move kept;
    }
}

pub fn compileModule(atoms: InternerView, entries: []const CodeEntry, entry: CodeEntry, code: LoadedCode, module: *Module) {
    let target_files: [128]FileId? = undefined;
    let tf_len: usize = 0;
    for (t of entry.targets) {
        if (tf_len < 128 && @as(usize, t) < entries.len) {
            target_files[tf_len] = entries[@as(usize, t)].file;
            tf_len += 1;
        }
    }
    let targets = TargetFiles{ targets: target_files[0..tf_len], cursor: 0 };
    let code_answers = AnswerList{};
    let i: usize = 0;
    while (i < code.import_sites.len && i < code.resolutions.len) : (i += 1) {
        code_answers.push(answerOf(atoms, code.import_sites[i].specifier, code.resolutions[i], *targets));
    }
    let implied_answers = AnswerList{};
    for (res of code.implied) implied_answers.push(constantAnswer(atoms, null, res, *targets));
    module.code_edges = uniqueFiles(target_files[0..tf_len]);
    module.compiled = CompiledModule{
        code_answers: move code_answers,
        implied_answers: move implied_answers,
        host_module: entry.host_module,
        loader: entry.loader,
        is_aot_source: entry.is_aot_source,
        is_in_node_modules: std.mem.indexOf(u8, module.file_name, "/node_modules/") != null,
    };
}

pub fn buildCodeGraph(entry_point_indices: []const u32, entries: []const CodeEntry, modules: []const Module): CodeGraph {
    let entry_points = U32List{};
    for (idx of entry_point_indices) {
        if (@as(usize, idx) < entries.len) { if (f := entries[@as(usize, idx)].file) entry_points.push(f); }
    }
    let compiled_files = U32List{};
    for (entry of entries) {
        if (f := entry.file) {
            if (@as(usize, f) < modules.len && modules[@as(usize, f)].compiled != null) compiled_files.push(f);
        }
    }
    let host_modules = U32List{};
    for (f of compiled_files.slice()) {
        if (comp := modules[@as(usize, f)].compiled) {
            for (ans of comp.code_answers.slice()) {
                switch (ans) { .HostModule m => host_modules.push(m), .File _ => {}, .External _ => {}, .Erased => {}, .NotFound _ => {}, .Computed _ => {} }
            }
            for (ans of comp.implied_answers.slice()) {
                switch (ans) { .HostModule m => host_modules.push(m), .File _ => {}, .External _ => {}, .Erased => {}, .NotFound _ => {}, .Computed _ => {} }
            }
        }
    }
    host_modules.sortAndDedup();
    return CodeGraph{ is_compile_build: true, entry_points: move entry_points, compiled_files: move compiled_files, host_modules: move host_modules };
}

struct OrderFrame { file: FileId = 0, next: usize = 0 }

fn pushFrame(ptr: *([*]OrderFrame!)?, len_val: *usize, cap_val: *usize, frame: OrderFrame) {
    if (len_val.* == cap_val.*) {
        const nc: usize = if (cap_val.* == 0) 16 else cap_val.* * 2;
        unsafe {
            const mem = if (ptr.* != null)
                std.heap.c_allocator.realloc(ptr.*.?[0..cap_val.*], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(OrderFrame, nc) catch @panic("OOM");
            ptr.* = mem.ptr;
            cap_val.* = mem.len;
        }
    }
    unsafe { if (ptr.* != null) { let p = ptr.*.?; p[len_val.*] = frame; } }
    len_val.* += 1;
}

pub fn orderCodeFiles(graph: *const CodeGraph!, modules: []const Module, seen: []bool, libs: *U32List, others: *U32List) {
    if (!unsafe { graph.is_compile_build }) return;
    let stack_ptr: ([*]OrderFrame!)? = null;
    let stack_len: usize = 0;
    let stack_cap: usize = 0;
    defer unsafe { if (p := stack_ptr) std.heap.c_allocator.free(p[0..stack_cap]); }
    const ep = unsafe { graph.entry_points.slice() };
    const total_roots = ep.len + modules.len;
    let r: usize = 0;
    while (r < total_roots) : (r += 1) {
        const root: FileId = if (r < ep.len) ep[r] else @as(FileId, @intCast(r - ep.len));
        if (@as(usize, root) < seen.len && !seen[@as(usize, root)]) {
            seen[@as(usize, root)] = true;
            pushFrame(*stack_ptr, *stack_len, *stack_cap, OrderFrame{ file: root, next: 0 });
        }
        while (stack_len > 0) {
            const top = unsafe { stack_ptr.?[stack_len - 1] };
            const mod = modules[@as(usize, top.file)];
            if (edge := mod.edgeAt(top.next)) {
                unsafe { stack_ptr.?[stack_len - 1].next = top.next + 1; }
                if (@as(usize, edge) < seen.len && !seen[@as(usize, edge)]) {
                    seen[@as(usize, edge)] = true;
                    pushFrame(*stack_ptr, *stack_len, *stack_cap, OrderFrame{ file: edge, next: 0 });
                }
            } else {
                if (mod.is_lib) libs.push(top.file) else others.push(top.file);
                stack_len -= 1;
            }
        }
    }
}
