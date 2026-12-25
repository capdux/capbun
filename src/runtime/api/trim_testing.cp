// Source: bun-v1.5.0 src/runtime/api/trim_testing.rs | Eco: bun-only

//! Internal testing hooks for executable trimming (`trimExecutable` / `readTrimTable`).

pub type JsScopeHandle = *!?;
pub type JSGlobalObjectPtr = *!?;
pub type ByteVecHandle = *!?;
pub type TrimSummaryHandle = *!?;
pub type TrimTableHandle = *!?;
pub type FeatureListHandle = *!?;

pub const EXEC_FORMAT_UNKNOWN: u8 = 0;
pub const EXEC_FORMAT_MACHO: u8 = 1;

pub err TrimTestError {
    JsException,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct FeatureEdgeC {
    from_index: u32,
    to_index: u32,
    strength_name: RawSlice,
    is_followed: bool,
}

@c pub struct RemovableRangeC {
    start: u64,
    end: u64,
    set_id: u32,
    is_code: bool,
    can_be_cut: bool,
    can_be_filled: bool,
}

@c pub struct IcuItemRunC {
    first_item: u32,
    item_count: u32,
    set_id: u32,
    has_locale_group: bool,
    locale_group: u32,
}

@c pub struct IcuPackageC {
    start: u64,
    end: u64,
    runs_len: usize,
}

@c pub struct IcuLanguageC {
    name: RawSlice,
    group: u32,
}

@c pub struct ModuleTextC {
    start: u64,
    end: u64,
    module_id: u32,
    set_id: u32,
    has_readers: bool,
    readers: u32,
    can_be_cut: bool,
    can_be_filled: bool,
}

@c pub struct EntryPointNeedsC {
    start: u64,
    end: u64,
    own_set: u32,
    has_always: bool,
    always_set: u32,
    has_sometimes: bool,
    sometimes_set: u32,
}

pub @c {
    fn Bun__TrimTest__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectPtr;
    fn Bun__TrimTest__throwMessage(global: JSGlobalObjectPtr, msg: RawSlice);
    fn Bun__TrimTest__throwUnknownFeature(global: JSGlobalObjectPtr, name: RawSlice);

    fn Bun__TrimTest__vecNew(): ByteVecHandle;
    fn Bun__TrimTest__vecDrop(v: ByteVecHandle);
    fn Bun__TrimTest__vecPushBytes(v: ByteVecHandle, data: RawSlice);
    fn Bun__TrimTest__vecPushByte(v: ByteVecHandle, b: u8);
    fn Bun__TrimTest__vecPushU64(v: ByteVecHandle, n: u64);
    fn Bun__TrimTest__vecPushJsonString(v: ByteVecHandle, data: RawSlice);
    fn Bun__TrimTest__vecSlice(v: ByteVecHandle, out: *RawSlice!);

    fn Bun__TrimTest__featureListNew(): FeatureListHandle;
    fn Bun__TrimTest__featureListDrop(list: FeatureListHandle);
    fn Bun__TrimTest__featureListParseAndPush(list: FeatureListHandle, name: RawSlice): bool;

    fn Bun__TrimTest__readExecutable(global: JSGlobalObjectPtr, path: RawSlice, out_vec: *ByteVecHandle!): bool;
    fn Bun__TrimTest__writeExecutable(global: JSGlobalObjectPtr, path: RawSlice, bytes: RawSlice): bool;
    fn Bun__TrimTest__signMacho(global: JSGlobalObjectPtr, bytes: RawSlice, out_signed: *ByteVecHandle!): bool;

    fn Bun__TrimTest__trimInMemory(
        global: JSGlobalObjectPtr,
        bytes: ByteVecHandle,
        features: FeatureListHandle,
        used_features: FeatureListHandle,
        out_summary: *TrimSummaryHandle!,
    ): bool;
    fn Bun__TrimTest__summaryDrop(summary: TrimSummaryHandle);
    fn Bun__TrimTest__summaryFormat(summary: TrimSummaryHandle): u8;
    fn Bun__TrimTest__summaryRemovedLen(summary: TrimSummaryHandle): usize;
    fn Bun__TrimTest__summaryRemovedName(summary: TrimSummaryHandle, idx: usize, out: *RawSlice!);
    fn Bun__TrimTest__summaryRemovedBytes(summary: TrimSummaryHandle): u64;
    fn Bun__TrimTest__summaryFileBytesSaved(summary: TrimSummaryHandle): u64;
    fn Bun__TrimTest__summaryUncutReason(summary: TrimSummaryHandle, out: *RawSlice!): bool;

    fn Bun__TrimTest__readTrimTable(
        global: JSGlobalObjectPtr,
        bytes: RawSlice,
        out_table: *TrimTableHandle!,
    ): bool;
    fn Bun__TrimTest__tableDrop(table: TrimTableHandle);
    fn Bun__TrimTest__tableFeaturesHash(table: TrimTableHandle): u64;
    fn Bun__TrimTest__tableBaseAddress(table: TrimTableHandle): u64;
    fn Bun__TrimTest__tableEdgesLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableEdgeGet(table: TrimTableHandle, idx: usize, out: *FeatureEdgeC!);
    fn Bun__TrimTest__tableSetsLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableSetMembersLen(table: TrimTableHandle, set_idx: usize): usize;
    fn Bun__TrimTest__tableSetMemberGet(table: TrimTableHandle, set_idx: usize, mem_idx: usize): u32;
    fn Bun__TrimTest__tableRangesLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableRangeGet(table: TrimTableHandle, idx: usize, out: *RemovableRangeC!);
    fn Bun__TrimTest__tableIcuPackagesLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableIcuPackageGet(table: TrimTableHandle, idx: usize, out: *IcuPackageC!);
    fn Bun__TrimTest__tableIcuPackageRunGet(
        table: TrimTableHandle,
        pkg_idx: usize,
        run_idx: usize,
        out: *IcuItemRunC!,
    );
    fn Bun__TrimTest__tableIcuLanguagesLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableIcuLanguageGet(table: TrimTableHandle, idx: usize, out: *IcuLanguageC!);
    fn Bun__TrimTest__tableModuleTextsLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableModuleTextGet(table: TrimTableHandle, idx: usize, out: *ModuleTextC!);
    fn Bun__TrimTest__tableEntryPointNeedsLen(table: TrimTableHandle): usize;
    fn Bun__TrimTest__tableEntryPointNeedsGet(table: TrimTableHandle, idx: usize, out: *EntryPointNeedsC!);
}

fn toRawSlice(s: string): RawSlice {
    return RawSlice{
        ptr: if (s.len == 0) null else s.ptr,
        len: s.len,
    };
}

/// RAII wrapper for a runtime-managed growable byte buffer.
pub struct ByteVec {
    handle: ByteVecHandle = null,

    static fn create(): ByteVec {
        return ByteVec{ handle: unsafe { Bun__TrimTest__vecNew() } };
    }

    fn pushBytes(s: string) {
        if (s.len > 0) {
            unsafe { Bun__TrimTest__vecPushBytes(_.handle, toRawSlice(s)); }
        }
    }

    fn pushByte(b: u8) {
        unsafe { Bun__TrimTest__vecPushByte(_.handle, b); }
    }

    fn pushU64(n: u64) {
        unsafe { Bun__TrimTest__vecPushU64(_.handle, n); }
    }

    fn pushBool(v: bool) {
        _.pushBytes(if (v) "true" else "false");
    }

    fn pushJsonStr(r: RawSlice) {
        unsafe { Bun__TrimTest__vecPushJsonString(_.handle, r); }
    }

    fn rawSlice(): RawSlice {
        let out = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__TrimTest__vecSlice(_.handle, &out); }
        return out;
    }

    fn replace(*_, new_handle: ByteVecHandle) {
        if (_.handle != null) {
            unsafe { Bun__TrimTest__vecDrop(_.handle); }
        }
        _.handle = new_handle;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TrimTest__vecDrop(h); }
        }
    }
}

struct FeatureListGuard {
    handle: FeatureListHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TrimTest__featureListDrop(h); }
        }
    }
}

struct SummaryGuard {
    handle: TrimSummaryHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TrimTest__summaryDrop(h); }
        }
    }
}

struct TableGuard {
    handle: TrimTableHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TrimTest__tableDrop(h); }
        }
    }
}

fn parse_feature_names(global: JSGlobalObjectPtr, names: string): FeatureListGuard!TrimTestError {
    let list = FeatureListGuard{ handle: unsafe { Bun__TrimTest__featureListNew() } };
    let start: usize = 0;
    const total = names.len;
    while (start <= total) {
        let end = start;
        while (end < total && names[end] != '\n') : (end += 1) {}
        if (end > start) {
            const seg = names[start..end];
            if (!unsafe { Bun__TrimTest__featureListParseAndPush(list.handle, toRawSlice(seg)) }) {
                unsafe { Bun__TrimTest__throwUnknownFeature(global, toRawSlice(seg)); }
                return TrimTestError.JsException;
            }
        }
        if (end >= total) break;
        start = end + 1;
    }
    return list;
}

pub fn trim_executable(
    cx: JsScopeHandle,
    path: string,
    out_path: string,
    feature_names: string,
    used_feature_names: string,
): ByteVec!TrimTestError {
    const global = unsafe { Bun__TrimTest__scopeGlobal(cx) };
    const features = parse_feature_names(global, feature_names)?;
    const used_features = parse_feature_names(global, used_feature_names)?;

    let bytes_handle: ByteVecHandle = null;
    if (!unsafe { Bun__TrimTest__readExecutable(global, toRawSlice(path), &bytes_handle) }) {
        return TrimTestError.JsException;
    }
    let bytes = ByteVec{ handle: bytes_handle };

    let summary_handle: TrimSummaryHandle = null;
    if (!unsafe {
        Bun__TrimTest__trimInMemory(
            global,
            bytes.handle,
            features.handle,
            used_features.handle,
            &summary_handle,
        )
    }) {
        return TrimTestError.JsException;
    }
    const summary = SummaryGuard{ handle: summary_handle };

    if (unsafe { Bun__TrimTest__summaryFormat(summary.handle) } == EXEC_FORMAT_MACHO) {
        let signed_handle: ByteVecHandle = null;
        if (!unsafe { Bun__TrimTest__signMacho(global, bytes.rawSlice(), &signed_handle) }) {
            return TrimTestError.JsException;
        }
        bytes.replace(signed_handle);
    }

    if (!unsafe { Bun__TrimTest__writeExecutable(global, toRawSlice(out_path), bytes.rawSlice()) }) {
        return TrimTestError.JsException;
    }

    return describe_summary(summary.handle);
}

pub fn read_trim_table(cx: JsScopeHandle, path: string): ByteVec!TrimTestError {
    const global = unsafe { Bun__TrimTest__scopeGlobal(cx) };
    let bytes_handle: ByteVecHandle = null;
    if (!unsafe { Bun__TrimTest__readExecutable(global, toRawSlice(path), &bytes_handle) }) {
        return TrimTestError.JsException;
    }
    const bytes = ByteVec{ handle: bytes_handle };

    let table_handle: TrimTableHandle = null;
    if (!unsafe { Bun__TrimTest__readTrimTable(global, bytes.rawSlice(), &table_handle) }) {
        return TrimTestError.JsException;
    }
    const table = TableGuard{ handle: table_handle };

    return describe_table(table.handle);
}

fn write_edge(out: *ByteVec, edge: FeatureEdgeC) {
    out.pushBytes("{\"from\":");
    out.pushU64(edge.from_index);
    out.pushBytes(",\"to\":");
    out.pushU64(edge.to_index);
    out.pushBytes(",\"strength\":");
    out.pushJsonStr(edge.strength_name);
    out.pushBytes(",\"isFollowed\":");
    out.pushBool(edge.is_followed);
    out.pushByte('}');
}

fn write_range(out: *ByteVec, range: RemovableRangeC) {
    out.pushBytes("{\"start\":");
    out.pushU64(range.start);
    out.pushBytes(",\"end\":");
    out.pushU64(range.end);
    out.pushBytes(",\"set\":");
    out.pushU64(range.set_id);
    out.pushBytes(",\"isCode\":");
    out.pushBool(range.is_code);
    out.pushBytes(",\"canBeCut\":");
    out.pushBool(range.can_be_cut);
    out.pushBytes(",\"canBeFilled\":");
    out.pushBool(range.can_be_filled);
    out.pushByte('}');
}

fn write_icu_run(out: *ByteVec, run: IcuItemRunC) {
    out.pushBytes("{\"firstItem\":");
    out.pushU64(run.first_item);
    out.pushBytes(",\"itemCount\":");
    out.pushU64(run.item_count);
    out.pushBytes(",\"set\":");
    out.pushU64(run.set_id);
    if (run.has_locale_group) {
        out.pushBytes(",\"localeGroup\":");
        out.pushU64(run.locale_group);
    }
    out.pushByte('}');
}

fn write_icu_package(out: *ByteVec, table: TrimTableHandle, pkg_idx: usize, pkg: IcuPackageC) {
    out.pushBytes("{\"start\":");
    out.pushU64(pkg.start);
    out.pushBytes(",\"end\":");
    out.pushU64(pkg.end);
    out.pushBytes(",\"runs\":[");
    let r: usize = 0;
    while (r < pkg.runs_len) : (r += 1) {
        if (r > 0) out.pushByte(',');
        let run = std.mem.zeroes(IcuItemRunC);
        unsafe { Bun__TrimTest__tableIcuPackageRunGet(table, pkg_idx, r, &run); }
        write_icu_run(out, run);
    }
    out.pushBytes("]}");
}

fn write_icu_language(out: *ByteVec, lang: IcuLanguageC) {
    out.pushBytes("{\"name\":");
    out.pushJsonStr(lang.name);
    out.pushBytes(",\"group\":");
    out.pushU64(lang.group);
    out.pushByte('}');
}

fn write_module_text(out: *ByteVec, text: ModuleTextC) {
    out.pushBytes("{\"start\":");
    out.pushU64(text.start);
    out.pushBytes(",\"end\":");
    out.pushU64(text.end);
    out.pushBytes(",\"module\":");
    out.pushU64(text.module_id);
    out.pushBytes(",\"set\":");
    out.pushU64(text.set_id);
    if (text.has_readers) {
        out.pushBytes(",\"readers\":");
        out.pushU64(text.readers);
    }
    out.pushBytes(",\"canBeCut\":");
    out.pushBool(text.can_be_cut);
    out.pushBytes(",\"canBeFilled\":");
    out.pushBool(text.can_be_filled);
    out.pushByte('}');
}

fn write_entry_point_needs(out: *ByteVec, entry: EntryPointNeedsC) {
    out.pushBytes("{\"start\":");
    out.pushU64(entry.start);
    out.pushBytes(",\"end\":");
    out.pushU64(entry.end);
    out.pushBytes(",\"own\":");
    out.pushU64(entry.own_set);
    if (entry.has_always) {
        out.pushBytes(",\"always\":");
        out.pushU64(entry.always_set);
    }
    if (entry.has_sometimes) {
        out.pushBytes(",\"sometimes\":");
        out.pushU64(entry.sometimes_set);
    }
    out.pushByte('}');
}

fn describe_summary(summary: TrimSummaryHandle): ByteVec {
    let out = ByteVec.create();
    out.pushBytes("{\"removed\":[");
    const removed_len = unsafe { Bun__TrimTest__summaryRemovedLen(summary) };
    let i: usize = 0;
    while (i < removed_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let name = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__TrimTest__summaryRemovedName(summary, i, &name); }
        out.pushJsonStr(name);
    }
    out.pushBytes("],\"removedBytes\":");
    out.pushU64(unsafe { Bun__TrimTest__summaryRemovedBytes(summary) });
    out.pushBytes(",\"fileBytesSaved\":");
    out.pushU64(unsafe { Bun__TrimTest__summaryFileBytesSaved(summary) });
    out.pushBytes(",\"uncutReason\":");
    let uncut_reason = RawSlice{ ptr: null, len: 0 };
    if (unsafe { Bun__TrimTest__summaryUncutReason(summary, &uncut_reason) }) {
        out.pushJsonStr(uncut_reason);
    } else {
        out.pushBytes("null");
    }
    out.pushByte('}');
    return out;
}

fn describe_table(table: TrimTableHandle): ByteVec {
    let out = ByteVec.create();
    out.pushBytes("{\"featuresHash\":\"");
    out.pushU64(unsafe { Bun__TrimTest__tableFeaturesHash(table) });
    out.pushBytes("\",\"baseAddress\":");
    out.pushU64(unsafe { Bun__TrimTest__tableBaseAddress(table) });

    out.pushBytes(",\"edges\":[");
    const edges_len = unsafe { Bun__TrimTest__tableEdgesLen(table) };
    let i: usize = 0;
    while (i < edges_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let edge = std.mem.zeroes(FeatureEdgeC);
        unsafe { Bun__TrimTest__tableEdgeGet(table, i, &edge); }
        write_edge(*out, edge);
    }

    out.pushBytes("],\"sets\":[");
    const sets_len = unsafe { Bun__TrimTest__tableSetsLen(table) };
    i = 0;
    while (i < sets_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        out.pushByte('[');
        const mem_len = unsafe { Bun__TrimTest__tableSetMembersLen(table, i) };
        let j: usize = 0;
        while (j < mem_len) : (j += 1) {
            if (j > 0) out.pushByte(',');
            const feat_idx = unsafe { Bun__TrimTest__tableSetMemberGet(table, i, j) };
            out.pushU64(feat_idx);
        }
        out.pushByte(']');
    }

    out.pushBytes("],\"ranges\":[");
    const ranges_len = unsafe { Bun__TrimTest__tableRangesLen(table) };
    i = 0;
    while (i < ranges_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let range = std.mem.zeroes(RemovableRangeC);
        unsafe { Bun__TrimTest__tableRangeGet(table, i, &range); }
        write_range(*out, range);
    }

    out.pushBytes("],\"icuPackages\":[");
    const pkgs_len = unsafe { Bun__TrimTest__tableIcuPackagesLen(table) };
    i = 0;
    while (i < pkgs_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let pkg = std.mem.zeroes(IcuPackageC);
        unsafe { Bun__TrimTest__tableIcuPackageGet(table, i, &pkg); }
        write_icu_package(*out, table, i, pkg);
    }

    out.pushBytes("],\"icuLanguages\":[");
    const langs_len = unsafe { Bun__TrimTest__tableIcuLanguagesLen(table) };
    i = 0;
    while (i < langs_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let lang = std.mem.zeroes(IcuLanguageC);
        unsafe { Bun__TrimTest__tableIcuLanguageGet(table, i, &lang); }
        write_icu_language(*out, lang);
    }

    out.pushBytes("],\"moduleTexts\":[");
    const texts_len = unsafe { Bun__TrimTest__tableModuleTextsLen(table) };
    i = 0;
    while (i < texts_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let mt = std.mem.zeroes(ModuleTextC);
        unsafe { Bun__TrimTest__tableModuleTextGet(table, i, &mt); }
        write_module_text(*out, mt);
    }

    out.pushBytes("],\"entryPointNeeds\":[");
    const needs_len = unsafe { Bun__TrimTest__tableEntryPointNeedsLen(table) };
    i = 0;
    while (i < needs_len) : (i += 1) {
        if (i > 0) out.pushByte(',');
        let ep = std.mem.zeroes(EntryPointNeedsC);
        unsafe { Bun__TrimTest__tableEntryPointNeedsGet(table, i, &ep); }
        write_entry_point_needs(*out, ep);
    }
    out.pushBytes("]}");
    return out;
}
