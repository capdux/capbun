// Source: bun-v1.5.0 src/sys/windows/rescle.rs | Eco: decouple
//! Sets the icon and the version information of what `bun build --compile` writes.

import icon from "../windows_format/icon.cp";
import version_info from "../windows_format/version_info.cp";
import wtf16 from "../windows_format/wtf16.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;
pub type HMODULE = *!?;
pub type HRSRC = *!?;
pub type HGLOBAL = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;
pub type U8Vec = version_info.U8Vec;
pub type U16Vec = version_info.U16Vec;
pub type VersionInfo = version_info.VersionInfo;

pub const FALSE: BOOL = 0;
pub const TRUE: BOOL = 1;
pub const ERROR_SUCCESS: DWORD = 0;
pub const GENERIC_READ: DWORD = 0x8000_0000;
pub const FILE_SHARE_READ: DWORD = 0x0000_0001;
pub const OPEN_EXISTING: DWORD = 3;
pub const FILE_ATTRIBUTE_NORMAL: DWORD = 0x80;
pub const PAGE_READONLY: DWORD = 0x02;
pub const PAGE_WRITECOPY: DWORD = 0x08;

const RT_ICON: u16 = 3;
const RT_GROUP_ICON: u16 = 14;
const RT_VERSION: u16 = 16;
const VS_VERSION_INFO: u16 = 1;
const DEFAULT_ICON_GROUP: u16 = 1;

@c struct MEMORY_BASIC_INFORMATION {
    base_address: *!? = null,
    allocation_base: *!? = null,
    allocation_protect: DWORD = 0,
    partition_id: u16 = 0,
    region_size: usize = 0,
    state: DWORD = 0,
    protect: DWORD = 0,
    region_type: DWORD = 0,
}

@c struct OVERLAPPED {
    internal: usize = 0,
    internal_high: usize = 0,
    offset: DWORD = 0,
    offset_high: DWORD = 0,
    h_event: HANDLE = null,
}

pub const EnumResNameProcW = *const fn (HMODULE, LPCWSTR, LPCWSTR, *!?) callconv(.c) BOOL;
pub const EnumResLangProcW = *const fn (HMODULE, LPCWSTR, LPCWSTR, u16, *!?) callconv(.c) BOOL;

@c {
    fn LoadLibraryExW(lpLibFileName: LPCWSTR, hFile: HANDLE, dwFlags: DWORD): HMODULE;
    fn FreeLibrary(hLibModule: HMODULE): BOOL;
    fn GetFullPathNameW(lpFileName: LPCWSTR, nBufferLength: DWORD, lpBuffer: ([*]u16!)?, lpFilePart: (*([*]u16!)?!)?): DWORD;
    fn VirtualQuery(lpAddress: (*const void!)?, lpBuffer: *MEMORY_BASIC_INFORMATION!, dwLength: usize): usize;
    fn EnumResourceNamesW(hModule: HMODULE, lpType: LPCWSTR, lpEnumFunc: EnumResNameProcW, lParam: *!?): BOOL;
    fn EnumResourceLanguagesW(hModule: HMODULE, lpType: LPCWSTR, lpName: LPCWSTR, lpEnumFunc: EnumResLangProcW, lParam: *!?): BOOL;
    fn FindResourceExW(hModule: HMODULE, lpType: LPCWSTR, lpName: LPCWSTR, wLanguage: u16): HRSRC;
    fn LoadResource(hModule: HMODULE, hResInfo: HRSRC): HGLOBAL;
    fn LockResource(hResData: HGLOBAL): *!?;
    fn SizeofResource(hModule: HMODULE, hResInfo: HRSRC): DWORD;
    fn BeginUpdateResourceW(pFileName: LPCWSTR, bDeleteExistingResources: BOOL): HANDLE;
    fn UpdateResourceW(hUpdate: HANDLE, lpType: LPCWSTR, lpName: LPCWSTR, wLanguage: u16, lpData: (*const void!)?, cb: DWORD): BOOL;
    fn EndUpdateResourceW(hUpdate: HANDLE, fDiscard: BOOL): BOOL;
    fn CreateFileW(lpFileName: LPCWSTR, dwDesiredAccess: DWORD, dwShareMode: DWORD, lpSecurityAttributes: *!?, dwCreationDisposition: DWORD, dwFlagsAndAttributes: DWORD, hTemplateFile: HANDLE): HANDLE;
    fn ReadFile(hFile: HANDLE, lpBuffer: *!?, nNumberOfBytesToRead: DWORD, lpNumberOfBytesRead: *DWORD!, lpOverlapped: (*OVERLAPPED!)?): BOOL;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn GetLastError(): DWORD;
}

pub struct Win32Error {
    code: DWORD = 0,
    static fn get(): Win32Error { return Win32Error{ code: unsafe { GetLastError() } }; }
    fn isOk(): bool { return _.code == ERROR_SUCCESS; }
}

pub enum RescleErrorKind: u8 {
    ok = 0,
    invalid_version_format = 1,
    failed_to_load_executable = 2,
    invalid_version_info = 3,
    failed_to_set_icon = 4,
    version_info_too_large = 5,
    failed_to_commit = 6,
    utf16_error = 7,
}

pub struct RescleError {
    kind: RescleErrorKind = .ok,
    win32: Win32Error = Win32Error{},
    message: []const u8 = "",
    fn isOk(): bool { return _.kind == .ok; }
}

fn check(rc: BOOL): Win32Error? { if (rc == 0) return Win32Error.get(); return null; }
fn invalidHandleValue(): HANDLE { return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) }; }
fn isValidHandle(h: HANDLE): bool { return h != null && h != invalidHandleValue(); }
/// `MAKEINTRESOURCEW`
fn intResource(id: u16): LPCWSTR { return unsafe { @ptrFromInt(@as(usize, id)) }; }

/// All zero if Windows does not tell.
fn regionAt(address: (*const void!)?): MEMORY_BASIC_INFORMATION {
    let region = MEMORY_BASIC_INFORMATION{};
    * = unsafe { VirtualQuery(address, &region, @sizeOf(MEMORY_BASIC_INFORMATION)) };
    return region;
}

fn wstrUnits(p: LPCWSTR): []const u16 {
    const raw = p ?? return U16Vec.init().slice();
    let len: usize = 0;
    while (unsafe { raw[len] } != 0) : (len += 1) {}
    return unsafe { raw[0..len] };
}

fn untilNul(text: []const u16): []const u16 {
    let i: usize = 0;
    while (i < text.len && text[i] != 0) : (i += 1) {}
    return text[0..i];
}

struct Name {
    is_id: bool = true,
    id_val: u16 = 0,
    str_val: U16Vec = U16Vec.init(),

    static fn fromId(id_in: u16): Name { return Name{ is_id: true, id_val: id_in }; }
    static fn fromNulTerminated(units: []const u16): Name {
        let buf = U16Vec.init();
        buf.appendSlice(units);
        buf.push(0);
        return Name{ is_id: false, str_val: move buf };
    }
    fn asPtr(): ([*:0]const u16!)? {
        if (_.is_id) return intResource(_.id_val);
        const s = _.str_val.slice();
        if (s.len == 0) return null;
        return unsafe { @ptrCast(s.ptr) };
    }
    fn id(): u16? { return if (_.is_id) _.id_val else null; }
    fn deinit(*_) { _.str_val.deinit(); }
    ~init() { _.deinit(); }
}

struct NameList {
    items: version_info.OwnedVec<Name> = version_info.OwnedVec<Name>.init(),
    fn push(*_, move item: Name) { _.items.push(move item); }
    ~init() { for (*n of _.items.sliceMut()) n.deinit(); _.items.deinit(); }
}

struct VersionEntry {
    language: u16 = 0,
    info: VersionInfo = VersionInfo.initDefault(),
    fn deinit(*_) { _.info.deinit(); }
    ~init() { _.deinit(); }
}

/// Ordered-by-language map of `VersionInfo` (mirrors `BTreeMap<u16, VersionInfo>`).
struct VersionMap {
    entries: version_info.OwnedVec<VersionEntry> = version_info.OwnedVec<VersionEntry>.init(),

    fn insert(*_, language: u16, move info: VersionInfo) {
        let found: usize? = null;
        let idx: usize = 0;
        for (e of _.entries.slice()) {
            if (e.language == language) { found = idx; break; }
            idx += 1;
        }
        if (fi := found) {
            let slice = _.entries.sliceMut();
            slice[fi].info.deinit();
            slice[fi].info = move info;
        } else {
            _.entries.push(VersionEntry{ language: language, info: move info });
            let i = _.entries.len() - 1;
            let s = _.entries.sliceMut();
            while (i > 0 && s[i - 1].language > s[i].language) : (i -= 1) {
                std.mem.swap(VersionEntry, &s[i - 1], &s[i]);
            }
        }
    }

    fn firstLanguageOrDefault(): u16 {
        const s = _.entries.slice();
        return if (s.len > 0) s[0].language else version_info.LANG_EN_US;
    }

    fn getOrInsertDefault(*_, language: u16): *VersionInfo {
        let found: usize? = null;
        let idx: usize = 0;
        for (e of _.entries.slice()) {
            if (e.language == language) { found = idx; break; }
            idx += 1;
        }
        if (found == null) {
            _.insert(language, VersionInfo.initDefault());
            idx = 0;
            for (e of _.entries.slice()) {
                if (e.language == language) { found = idx; break; }
                idx += 1;
            }
        }
        return &_.entries.sliceMut()[found.?].info;
    }

    ~init() { for (*e of _.entries.sliceMut()) e.deinit(); _.entries.deinit(); }
}

struct SerializedVersion {
    language: u16 = 0,
    bytes: U8Vec = U8Vec.init(),
    fn deinit(*_) { _.bytes.deinit(); }
    ~init() { _.deinit(); }
}

struct SerializedVersionList {
    items: version_info.OwnedVec<SerializedVersion> = version_info.OwnedVec<SerializedVersion>.init(),
    ~init() { for (*it of _.items.sliceMut()) it.deinit(); _.items.deinit(); }
}

fn enumNamesCb(_m: HMODULE, _t: LPCWSTR, name: LPCWSTR, param: *!?) callconv(.c): BOOL {
    const addr: usize = if (n := name) unsafe { @intFromPtr(n) } else 0;
    const item = if (addr <= 0xFFFF) Name.fromId(@intCast(addr)) else Name.fromNulTerminated(wstrUnits(name));
    if (p := param) {
        const list: *NameList! = unsafe { @ptrCast(@alignCast(p)) };
        unsafe { list.push(move item); }
    }
    return TRUE;
}

fn enumLangsCb(_m: HMODULE, _t: LPCWSTR, _n: LPCWSTR, language: u16, param: *!?) callconv(.c): BOOL {
    if (p := param) {
        const list: *U16Vec! = unsafe { @ptrCast(@alignCast(p)) };
        unsafe { list.push(language); }
    }
    return TRUE;
}

/// The groups to replace or add.
struct IconGroups {
    id: u16 = DEFAULT_ICON_GROUP,
    named: Name? = null,
    language: u16 = version_info.LANG_EN_US,
    ~init() { if (_.named != null) { _.named.?.deinit(); _.named = null; } }
}

/// An executable that is mapped for reading its resources.
struct Module {
    handle: HMODULE = null,

    static fn load(path: LPCWSTR): Module? {
        const MAX_PATH: usize = 260;
        const DONT_RESOLVE_DLL_REFERENCES: DWORD = 1;
        const LOAD_LIBRARY_AS_DATAFILE: DWORD = 2;
        let full_buf: [261]u16 = std.mem.zeroes([261]u16);
        const full_len: usize = @intCast(unsafe { GetFullPathNameW(path, @intCast(MAX_PATH), &full_buf[0], null) });
        let load_path = path;
        if (full_len > 0 && full_len < MAX_PATH) {
            full_buf[full_len] = 0;
            load_path = unsafe { @ptrCast(&full_buf[0]) };
        }
        const m = unsafe { LoadLibraryExW(load_path, null, DONT_RESOLVE_DLL_REFERENCES | LOAD_LIBRARY_AS_DATAFILE) };
        if (m == null) return null;
        return Module{ handle: m };
    }

    fn names(kind: u16): NameList {
        let list = NameList{};
        * = unsafe { EnumResourceNamesW(_.handle, intResource(kind), enumNamesCb, @ptrCast(&list)) };
        return move list;
    }

    fn ids(kind: u16): U16Vec {
        const all = _.names(kind);
        let out = U16Vec.init();
        for (n of all.items.slice()) { if (id := n.id()) out.push(id); }
        return move out;
    }

    fn languages(kind: u16, name: Name): U16Vec {
        let langs = U16Vec.init();
        * = unsafe { EnumResourceLanguagesW(_.handle, intResource(kind), name.asPtr(), enumLangsCb, @ptrCast(&langs)) };
        return move langs;
    }

    /// `null` if the resource is missing or empty. What is outside of its file is cut off.
    fn data(kind: u16, id: u16, language: u16): ([]const u8)? {
        const info = unsafe { FindResourceExW(_.handle, intResource(kind), intResource(id), language) } ?? return null;
        const global = unsafe { LoadResource(_.handle, info) } ?? return null;
        const raw = unsafe { LockResource(global) } ?? return null;
        const size: usize = @intCast(unsafe { SizeofResource(_.handle, info) });
        if (size == 0) return null;

        const region = regionAt(raw);
        if (region.allocation_base != regionAt(info).allocation_base ||
            (region.protect != PAGE_READONLY && region.protect != PAGE_WRITECOPY))
        {
            return "";
        }
        const base_addr = if (b := region.base_address) unsafe { @intFromPtr(b) } else 0;
        const mapped = (base_addr + region.region_size) -| unsafe { @intFromPtr(raw) };
        const bytes_ptr: [*]const u8! = unsafe { @ptrCast(raw) };
        return unsafe { bytes_ptr[0..@min(mapped, size)] };
    }

    fn versions(out_map: *VersionMap): RescleError? {
        for (id of _.ids(RT_VERSION).slice()) {
            for (lang of _.languages(RT_VERSION, Name.fromId(id)).slice()) {
                const raw = _.data(RT_VERSION, VS_VERSION_INFO, lang) ?? break;
                const parsed = VersionInfo.parse(raw) ?? return RescleError{ kind: .invalid_version_info };
                out_map.insert(lang, move parsed);
            }
        }
        return null;
    }

    fn iconGroups(): IconGroups {
        let has_group = false;
        let min_group_lang: u16 = 0;
        let min_group_id: u16 = 0;
        for (id of _.ids(RT_GROUP_ICON).slice()) {
            for (lang of _.languages(RT_GROUP_ICON, Name.fromId(id)).slice()) {
                if (!has_group || lang < min_group_lang || (lang == min_group_lang && id < min_group_id)) {
                    has_group = true;
                    min_group_lang = lang;
                    min_group_id = id;
                }
            }
        }
        let has_lang = has_group;
        let language: u16 = if (has_group) min_group_lang else version_info.LANG_EN_US;
        for (id of _.ids(RT_ICON).slice()) {
            for (lang of _.languages(RT_ICON, Name.fromId(id)).slice()) {
                if (!has_lang || lang < language) { has_lang = true; language = lang; }
            }
        }
        const chosen_id: u16 = if (has_group && min_group_lang == language) min_group_id else DEFAULT_ICON_GROUP;
        let named_opt: Name? = null;
        const group_names = _.names(RT_GROUP_ICON);
        const gn_slice = group_names.items.slice();
        if (gn_slice.len > 0 && gn_slice[0].id() == null) {
            for (l of _.languages(RT_GROUP_ICON, gn_slice[0]).slice()) {
                if (l == language) {
                    named_opt = Name.fromNulTerminated(untilNul(gn_slice[0].str_val.slice()));
                    break;
                }
            }
        }
        return IconGroups{ id: chosen_id, named: move named_opt, language: language };
    }

    ~init() {
        if (_.handle != null) { * = unsafe { FreeLibrary(_.handle) }; _.handle = null; }
    }
}

/// Changes to the resources of a file. Dropping it discards them via `EndUpdateResourceW(..., TRUE)`.
struct Update {
    handle: HANDLE = null,

    static fn begin(path: LPCWSTR): Update? {
        const h = unsafe { BeginUpdateResourceW(path, FALSE) };
        if (h == null) return null;
        return Update{ handle: h };
    }

    /// Empty `data` deletes the resource.
    fn set(kind: u16, name: Name, language: u16, data: []const u8): Win32Error? {
        const ptr: (*const void!)? = if (data.len == 0) null else unsafe { @ptrCast(data.ptr) };
        return check(unsafe { UpdateResourceW(_.handle, intResource(kind), name.asPtr(), language, ptr, @intCast(data.len)) });
    }

    fn commit(*_): Win32Error? {
        const h = _.handle;
        _.handle = null;
        return check(unsafe { EndUpdateResourceW(h, FALSE) });
    }

    ~init() {
        if (_.handle != null) { * = unsafe { EndUpdateResourceW(_.handle, TRUE) }; _.handle = null; }
    }
}

/// RAII Win32 file handle for icon reading.
struct OwnedFile {
    handle: HANDLE = null,

    static fn openRead(path: LPCWSTR): OwnedFile? {
        const h = unsafe { CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, null, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, null) };
        if (!isValidHandle(h)) return null;
        return OwnedFile{ handle: h };
    }

    /// Reads at `offset`; bytes past EOF remain zero.
    fn preadAll(buf: []u8, offset_in: u64): bool {
        let pos: usize = 0;
        let off: u64 = offset_in;
        while (pos < buf.len) {
            let ov = OVERLAPPED{ offset: @intCast(off & 0xFFFF_FFFF), offset_high: @intCast(off >> 32) };
            let n_read: DWORD = 0;
            const rc = unsafe { ReadFile(_.handle, @ptrCast(&buf[pos]), @intCast(buf.len - pos), &n_read, &ov) };
            if (rc == 0) return Win32Error.get().code == 38; // ERROR_HANDLE_EOF
            if (n_read == 0) return true;
            pos += @as(usize, n_read);
            off += @as(u64, n_read);
        }
        return true;
    }

    ~init() {
        if (isValidHandle(_.handle)) * = unsafe { CloseHandle(_.handle) };
        _.handle = null;
    }
}

struct ImageList {
    items: version_info.OwnedVec<U8Vec> = version_info.OwnedVec<U8Vec>.init(),
    ~init() { for (*img of _.items.sliceMut()) img.deinit(); _.items.deinit(); }
}

struct Icon { group: icon.GroupBytes = icon.GroupBytes.init(), images: ImageList = ImageList{} }
struct IconReadResult { value: Icon? = null, err_msg: []const u8 = "" }

fn readIcon(path: LPCWSTR): IconReadResult {
    const file = OwnedFile.openRead(path) ?? return IconReadResult{ err_msg: "Cannot open icon file" };
    let header_bytes: [icon.HEADER_SIZE]u8 = std.mem.zeroes([icon.HEADER_SIZE]u8);
    if (!file.preadAll(header_bytes[0..icon.HEADER_SIZE], 0)) return IconReadResult{ err_msg: "Cannot read icon header for" };
    const header = icon.readHeader(header_bytes[0..icon.HEADER_SIZE]) ?? return IconReadResult{ err_msg: "Cannot read icon header for" };
    if (!header.isIcon()) return IconReadResult{ err_msg: "Reserved header is not 0 or image type is not icon for" };

    const entry_count: usize = header.count;
    let entries = version_info.OwnedVec<icon.Entry>.init();
    entries.resizeFill(entry_count, icon.Entry{});
    if (entry_count > 0) {
        if (!file.preadAll(std.mem.sliceAsBytes(entries.sliceMut()), icon.HEADER_SIZE)) {
            return IconReadResult{ err_msg: "Cannot read icon metadata for" };
        }
    }
    let images = ImageList{};
    for (entry of entries.slice()) {
        let img = U8Vec.init();
        img.resizeFill(@as(usize, entry.bytes_in_res), 0);
        if (!file.preadAll(img.sliceMut(), @as(u64, entry.image_offset))) return IconReadResult{ err_msg: "Cannot read icon data for" };
        images.items.push(move img);
    }
    return IconReadResult{ value: Icon{ group: icon.encodeGroup(header, entries.slice()), images: move images } };
}

fn commitResources(exe_path: LPCWSTR, versions: SerializedVersionList, icon_groups: IconGroups?, icon_data: Icon?): Win32Error? {
    let update = Update.begin(exe_path) ?? return Win32Error.get();
    for (v of versions.items.slice()) {
        if (e := update.set(RT_VERSION, Name.fromId(VS_VERSION_INFO), v.language, v.bytes.slice())) return e;
    }
    if (groups := icon_groups) {
        if (ic := icon_data) {
            const lang = groups.language;
            if (e := update.set(RT_GROUP_ICON, Name.fromId(groups.id), lang, ic.group.slice())) return e;
            if (ic.images.items.len() > 0) {
                if (named := groups.named) {
                    if (e := update.set(RT_GROUP_ICON, named, lang, ic.group.slice())) return e;
                }
            }
            let ids = icon.imageIds();
            for (img of ic.images.items.slice()) {
                const id = ids.next() ?? break;
                if (e := update.set(RT_ICON, Name.fromId(id), lang, img.slice())) return e;
            }
        }
    }
    return update.commit();
}

fn encodeUtf16Alloc(utf8: []const u8): U16Vec? {
    let buf = U16Vec.init();
    buf.resizeFill(utf8.len + 1, 0);
    const enc = wtf16.encode(utf8, buf.sliceMut());
    if (enc.err != null) return null;
    buf.len_val = enc.len + 1;
    return move buf;
}

fn normalizeIconPath(raw: []const u8): U16Vec? {
    let end = raw.len;
    while (end > 0 && (raw[end - 1] == '/' || raw[end - 1] == '\\')) : (end -= 1) {}
    let wide = encodeUtf16Alloc(raw[0..end]) ?? return null;
    for (*u of wide.sliceMut()) { if (u.* == '/') u.* = '\\'; }
    return move wide;
}

fn setAsciiKeyString(info: *VersionInfo, ascii_key: []const u8, value: []const u16) {
    let key_buf: [32]u16 = std.mem.zeroes([32]u16);
    const n = @min(ascii_key.len, 32);
    let i: usize = 0;
    while (i < n) : (i += 1) key_buf[i] = ascii_key[i];
    info.setString(key_buf[0..n], value);
}

pub fn setWindowsMetadata(
    exe_path: LPCWSTR,
    icon_opt: ([]const u8)?,
    title_opt: ([]const u8)?,
    publisher_opt: ([]const u8)?,
    version_opt: ([]const u8)?,
    description_opt: ([]const u8)?,
    copyright_opt: ([]const u8)?,
): RescleError {
    let parsed_version: ([4]u16)? = null;
    if (v_bytes := version_opt) {
        parsed_version = version_info.parseVersion(v_bytes) ?? return RescleError{ kind: .invalid_version_format };
    }
    let icon_path_w: U16Vec? = null;
    if (ic_bytes := icon_opt) icon_path_w = normalizeIconPath(ic_bytes);

    let module = Module.load(exe_path) ?? return RescleError{ kind: .failed_to_load_executable, win32: Win32Error.get() };
    let versions = VersionMap{};
    if (e := module.versions(&versions)) return e;

    let icon_groups: IconGroups? = null;
    let icon_data: Icon? = null;
    if (p_vec := icon_path_w) {
        if (untilNul(p_vec.slice()).len > 0) {
            let res = readIcon(unsafe { @ptrCast(p_vec.slice().ptr) });
            if (ic := res.value) {
                icon_groups = module.iconGroups();
                icon_data = move ic;
            } else {
                return RescleError{ kind: .failed_to_set_icon, message: res.err_msg };
            }
        }
    }
    // The file cannot be written while it is mapped.
    drop(module);

    const info = versions.getOrInsertDefault(versions.firstLanguageOrDefault());
    const fields: [4][]const u8 = ["ProductName", "CompanyName", "FileDescription", "LegalCopyright"];
    const values: [4]([]const u8)? = [title_opt, publisher_opt, description_opt, copyright_opt];
    let fi: usize = 0;
    while (fi < 4) : (fi += 1) {
        const v_bytes = values[fi] ?? continue;
        const wide = encodeUtf16Alloc(v_bytes) ?? return RescleError{ kind: .utf16_error };
        const val = untilNul(wide.slice());
        if (val.len > 0) setAsciiKeyString(info, fields[fi], val);
    }
    if (ver := parsed_version) info.setVersion(ver);
    // Otherwise it says "bun.exe".
    let empty_u16: [0]u16 = undefined;
    setAsciiKeyString(info, "OriginalFilename", empty_u16[0..0]);

    let serialized = SerializedVersionList{};
    for (e of versions.entries.slice()) {
        const bytes = e.info.serialize() ?? return RescleError{ kind: .version_info_too_large };
        serialized.items.push(SerializedVersion{ language: e.language, bytes: move bytes });
    }
    if (e := commitResources(exe_path, serialized, icon_groups, icon_data)) {
        return RescleError{ kind: .failed_to_commit, win32: e };
    }
    return RescleError{};
}
