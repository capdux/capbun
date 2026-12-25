// Source: bun-v1.5.0 src/bundler/aot/css_modules.rs | Eco: decouple
//! CSS module export extraction bridge for AOT compilation.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub err CssModuleError { Failed, OutOfMemory }
pub enum CssModuleFailure: u8 { None = 0, Path = 1, StackOverflow = 2 }

pub fn isModule(path: []const u8): bool { return std.mem.endsWith(u8, path, ".module.css"); }

pub struct SourceFileView { path: []const u8 = "", contents: []const u8 = "", loader: u8 = 0 }
pub struct CssExportPair {
    name: OwnedBytes, value: OwnedBytes,
    ~init() { _.name.~init(); _.value.~init(); }
}
pub struct InternedExport { name_atom: u32 = 0, value_atom: u32 = 0 }

pub struct CssModuleLog {
    errors: usize = 0, last_message: OwnedBytes = OwnedBytes.init(),
    fn addError(*_, msg: []const u8) {
        _.errors += 1; _.last_message.~init(); _.last_message = OwnedBytes.fromSlice(msg);
    }
    ~init() { _.last_message.~init(); }
}

pub const NoteReadFn = *const fn (*!?, []const u8, usize) void;
pub const LoadExportsFn = *const fn (*CssModuleHost, []const u8, u8, []const u8, *OwnedList<CssExportPair>) CssModuleFailure;
pub const InternAtomFn = *const fn (*!?, []const u8) u32;

pub struct CssModuleHost {
    transpiler_ptr: *!? = null, note_ctx: *!? = null, note_fn: NoteReadFn? = null,
    fn transpiler(*_): *!? { return _.transpiler_ptr; }
    fn noteRead(*_, path: []const u8, size: usize) { if (cb := _.note_fn) cb(_.note_ctx, path, size); }
}

pub fn withoutBom(contents: []const u8): []const u8 {
    if (contents.len >= 3 && contents[0] == 0xEF && contents[1] == 0xBB && contents[2] == 0xBF) return contents[3..];
    return contents;
}

pub fn exportedNames(
    transpiler_ptr: *!?, file: SourceFileView, intern_ctx: *!?, intern_fn: InternAtomFn,
    log: *CssModuleLog, note_ctx: *!?, note_fn: NoteReadFn?, load_fn: LoadExportsFn,
): OwnedList<InternedExport>!CssModuleError {
    const contents = withoutBom(file.contents);
    let host = CssModuleHost{ transpiler_ptr: transpiler_ptr, note_ctx: note_ctx, note_fn: note_fn };
    let raw_exports = OwnedList<CssExportPair>.init();
    const status = load_fn(*host, file.path, file.loader, contents, *raw_exports);
    if (status == .Path) return error.OutOfMemory;
    if (status == .StackOverflow) {
        log.addError("The CSS module nests too deeply");
        return error.Failed;
    }
    let out = OwnedList<InternedExport>.init();
    for (entry of raw_exports.slice()) {
        out.append(InternedExport{
            name_atom: intern_fn(intern_ctx, entry.name.slice()),
            value_atom: intern_fn(intern_ctx, entry.value.slice()),
        });
    }
    return move out;
}
