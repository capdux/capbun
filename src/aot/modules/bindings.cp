// Source: bun-v1.5.0 src/aot/modules/bindings.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import failures_mod from "./failures.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const ImportPhase = ir_gen.ImportPhase;
pub const ModuleRequestKind = ir_gen.ModuleRequestKind;
pub const FileId = load_proj.FileId;
pub const ModuleFailureId = failures_mod.ModuleFailureId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ExportStatement = failures_mod.ExportStatement;
pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;

pub struct Sym {
    file: FileId,
    id: SymbolId,

    fn eql(other: Sym): bool {
        return _.file.raw == other.file.raw && _.id == other.id;
    }
}

pub struct SyntheticExportId {
    raw: u32,
}

pub enum View: u8 {
    Exports = 0,
    Namespace = 1,
    Default = 2,
}

pub enum ShownNames: u8 {
    Own = 0,
    OwnWithValue = 1,
    OwnEnumerableWithValue = 2,
}

pub struct CopiedExports {
    written: ExprId,
    shows: ShownNames,
    passes_marked_answer_on: bool,
    /// `{ default: answer }` in place of an answer without the marker, which is a function where its module has ended.
    wraps_unmarked_answer: bool,
    runs_once: bool,
    is_of_ordinary_object: bool,
    has_marker: bool,
    passes_over_marker: bool,
    reads_own_default: bool,
    may_hold_answer: bool,
    is_looked_at: bool,
    is_called_through: bool,
}

pub struct Holder {
    symbol: SymbolId,
    call: ExprId,
    view: View,
    is_needed_as_value: bool,
    copy: CopiedExports?,
}

pub struct AnswerMember {
    holder: SymbolId,
    name: Atom?,
}

pub struct AccessedModule {
    module: ModuleRef,
    name: Atom,
    /// `Import` only through an imported namespace.
    request_kind: ModuleRequestKind,
}

pub struct NamespaceBindingData {
    module: ModuleRef,
    phase: ImportPhase,
}

pub struct CapturedBuiltinData {
    member: BuiltinId,
    export_id: SyntheticExportId,
}

pub struct BuiltinMemberData {
    holder: BuiltinId,
    name: Atom,
}

pub struct ModuleNameData {
    module: ModuleRef,
    name: Atom,
}

pub union(enum) ImportBinding {
    Local: void,
    Unused: void,
    Unbound: void,
    Variable: Sym,
    Namespace: NamespaceBindingData,
    Builtin: BuiltinId,
    CapturedBuiltin: CapturedBuiltinData,
    BuiltinMember: BuiltinMemberData,
    Synthetic: SyntheticExportId,
    NamespaceRead: ModuleNameData,
    Exports: ModuleRef,
}

pub union(enum) ExportBinding {
    Variable: Sym,
    Synthetic: SyntheticExportId,
    Namespace: NamespaceBindingData,
    Indirect: ModuleNameData,
}

pub union(enum) ExportOrigin {
    Own: void,
    Star: bool,
}

pub struct ModuleExport {
    name: Atom,
    binding: ExportBinding,
    origin: ExportOrigin,
    is_read_from_object: bool,
}

pub enum ExportUse: u8 {
    None = 0,
    Bound = 1,
    ReadFromObject = 2,
}

pub union(enum) ExportLookup {
    Unknown: void,
    Absent: void,
    Found: ExportBinding,
}

pub struct SyntheticExport {
    module: ModuleRef,
    name: Atom,
    is_known_member: bool,
    is_replaceable: bool,
}

pub struct NamedAskingExport {
    statement: ExportStatement,
    drops_if_absent: bool,
}

pub union(enum) AskingExport {
    Named: NamedAskingExport,
    Star: ExportStatement,

    fn statement(): ExportStatement {
        return switch (_) {
            .Named n => n.statement,
            .Star s => s,
        };
    }
}

pub struct RequiredName {
    module: ModuleRef,
    name: Atom,
    asked_by: AskingExport?,
    is_found_unless_mocked: bool,

    static fn new(module: ModuleRef, name: Atom): RequiredName {
        return RequiredName{
            module: module,
            name: name,
            asked_by: null,
            is_found_unless_mocked: false,
        };
    }
}

pub enum StarExport: u8 {
    None = 0,
    Static = 1,
    Dynamic = 2,
}

pub union(enum) RequestForm {
    Import: bool,
    Require: bool,
}

pub struct ModuleRequest {
    target: ModuleRef,
    phase: ImportPhase,
    star_export: StarExport,
    form: RequestForm,
    star_place: u32,

    static fn importReq(target: ModuleRef): ModuleRequest {
        return ModuleRequest{
            target: target,
            phase: .Evaluation,
            star_export: .None,
            form: RequestForm{ Import: false },
            star_place: NO_STAR_PLACE,
        };
    }

    static fn hoistedImport(target: ModuleRef): ModuleRequest {
        let req = ModuleRequest.importReq(target);
        req.form = RequestForm{ Import: true };
        return req;
    }

    static fn requireReq(target: ModuleRef, completes: bool): ModuleRequest {
        let req = ModuleRequest.importReq(target);
        req.form = RequestForm{ Require: completes };
        return req;
    }

    fn kind(): ModuleRequestKind {
        return switch (_.form) {
            .Import => .Import,
            .Require => .Require,
        };
    }

    fn isStarExport(): bool { return _.star_export != .None; }
    fn isDynamicStarExport(): bool { return _.star_export == .Dynamic; }
}

pub const NO_STAR_PLACE: u32 = std.math.maxInt(u32);

fn lessStarPlace(_: void, a: ModuleRequest, b: ModuleRequest): bool {
    return a.star_place < b.star_place;
}

pub fn listInOrderOfStars(
    allocator: std.mem.Allocator,
    requests: []const ModuleRequest,
): (std.array_list.Managed(ModuleRequest))! {
    let stars = std.array_list.Managed(ModuleRequest).init(allocator);
    defer stars.deinit();
    for (req of requests) {
        if (req.star_place != NO_STAR_PLACE) stars.append(req)?;
    }
    std.mem.sort(ModuleRequest, stars.items, {}, lessStarPlace);
    let is_mentioned = std.array_list.Managed(bool).init(allocator);
    defer is_mentioned.deinit();
    is_mentioned.resize(stars.items.len)?;
    for (*m of is_mentioned.items) m.* = false;

    let listed = std.array_list.Managed(ModuleRequest).init(allocator);
    errdefer listed.deinit();
    listed.ensureTotalCapacity(requests.len + stars.items.len)?;
    let next: usize = 0;
    for (request of requests) {
        if (request.star_place == NO_STAR_PLACE) {
            listed.append(request)?;
            continue;
        }
        let lo: usize = 0;
        let hi: usize = stars.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (stars.items[mid].star_place < request.star_place) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        const rank = lo;
        is_mentioned.items[rank] = true;
        if (rank != next) {
            let plain = request;
            plain.star_export = .None;
            plain.star_place = NO_STAR_PLACE;
            listed.append(plain)?;
            continue;
        }
        while (next < stars.items.len && is_mentioned.items[next]) {
            listed.append(stars.items[next])?;
            next += 1;
        }
    }
    return move listed;
}

pub struct SpelledModule {
    spelling: Atom,
    module: ModuleRef,
    is_left_to_loader: bool,
}

pub union(enum) ImportSpecifier {
    Constant: Atom,
    Pattern: void,
    OneOf: void,
    Unknown: void,
}

fn lessU32(_: void, a: u32, b: u32): bool { return a < b; }

const EMPTY_SPELLED: [0]SpelledModule = [];

pub union(enum) Candidates {
    All: void,
    Modules: []const SpelledModule,

    fn spelledModules(): []const SpelledModule {
        return switch (_) {
            .All => EMPTY_SPELLED[0..0],
            .Modules slice => slice,
        };
    }

    fn holdEveryName(
        allocator: std.mem.Allocator,
        alternatives: []const ImportSpecifier,
    ): bool! {
        if (alternatives.len == 0) return false;
        const spelled = _.spelledModules();
        let spellings = std.array_list.Managed(u32).init(allocator);
        defer spellings.deinit();
        spellings.ensureTotalCapacity(spelled.len)?;
        for (it of spelled) spellings.appendAssumeCapacity(it.spelling);
        std.mem.sort(u32, spellings.items, {}, lessU32);
        for (alt of alternatives) {
            switch (alt) {
                .Constant text => {
                    let lo: usize = 0;
                    let hi: usize = spellings.items.len;
                    let found = false;
                    while (lo < hi) {
                        const mid = lo + (hi - lo) / 2;
                        if (spellings.items[mid] == text) {
                            found = true;
                            break;
                        } else if (spellings.items[mid] < text) {
                            lo = mid + 1;
                        } else {
                            hi = mid;
                        }
                    }
                    if (!found) return false;
                },
                .Pattern, .OneOf, .Unknown => return false,
            }
        }
        return true;
    }
}

pub union(enum) SiteAnswer {
    Module: ModuleRef,
    Computed: Candidates,
    Failed: ModuleFailureId,
    Erased: void,
}
