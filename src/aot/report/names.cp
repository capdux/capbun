// Source: bun-v1.5.0 src/aot/report/names.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";
import ir_ids from "../ir/ids.cp";
import used_features from "../engine/used_features.cp";

pub const ModuleId = engine_records.ModuleId;
pub const ModuleOrigin = engine_records.ModuleOrigin;
pub const Position = engine_records.Position;
pub const TextRange = used_features.TextRange;
pub const ABSENT_WORD = ir_ids.ABSENT_WORD;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;

pub struct FunctionNameRecord {
    function: u32,
    module: u32,
    name: TextRange,

    fn moduleId(): ModuleId? {
        if (_.module == ABSENT_WORD) return null;
        return ModuleId{ raw: _.module };
    }
}

pub struct LayoutNameRecord {
    layout: u32,
    name: TextRange,
}

pub struct MemberInfo {
    name_start: u32,
    name_end: u32,
    is_called: bool,
}

pub struct MemberAtResult {
    name: []const u8,
    is_called: bool,
}

fn isIdentifierPartByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') ||
        (b >= 'A' && b <= 'Z') ||
        (b >= '0' && b <= '9') ||
        b == '_' ||
        b == '$' ||
        b >= 0x80;
}

pub fn firstWord(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) {
            if (!isIdentifierPartByte(b)) break;
            i += 1;
        } else {
            const seq_len = std.unicode.utf8ByteSequenceLength(b) catch break;
            if (i + seq_len > text.len) break;
            const cp = std.unicode.utf8Decode(text[i .. i + seq_len]) catch break;
            if (cp == 0x200C || cp == 0x200D || cp >= 0x80) {
                i += seq_len;
            } else {
                break;
            }
        }
    }
    return text[0..i];
}

pub struct EngineNameSlice {
    text_buf: []const u8,
    function_names: []const FunctionNameRecord,
    layout_names: []const LayoutNameRecord,

    fn text(range: TextRange): []const u8 {
        const start = @as(usize, range.offset);
        const end = start + @as(usize, range.length);
        if (end > _.text_buf.len) return "";
        return _.text_buf[start..end];
    }
}

pub struct ModuleMeta {
    path: []const u8,
    text_opt: ([]const u8)?,
    origin: ModuleOrigin,
    package_name: ([]const u8)?,
}

pub struct ClassOriginEntry {
    name: []const u8,
    origin: ModuleOrigin?,
}

pub struct NamesView {
    engine: EngineNameSlice,
    modules: []const ModuleMeta?,
    module_bodies: []const u32,
    layout_origins: []const ModuleOrigin?,
    class_origins: []const ClassOriginEntry,
    field_names: []const []const u8,

    static fn init(
        engine: EngineNameSlice,
        modules: []const ModuleMeta?,
        module_bodies: []const u32,
        layout_origins: []const ModuleOrigin?,
        class_origins: []const ClassOriginEntry,
        field_names: []const []const u8,
    ): NamesView {
        // Verify sorted order in debug builds
        if (engine.function_names.len > 1) {
            let i: usize = 1;
            while (i < engine.function_names.len) : (i += 1) {
                std.debug.assert(engine.function_names[i - 1].function < engine.function_names[i].function);
            }
        }
        if (engine.layout_names.len > 1) {
            let i: usize = 1;
            while (i < engine.layout_names.len) : (i += 1) {
                std.debug.assert(engine.layout_names[i - 1].layout < engine.layout_names[i].layout);
            }
        }
        return NamesView{
            engine: engine,
            modules: modules,
            module_bodies: module_bodies,
            layout_origins: layout_origins,
            class_origins: class_origins,
            field_names: field_names,
        };
    }

    fn functionRecord(function: FunctionId): FunctionNameRecord? {
        const key = function.toWord();
        const records = _.engine.function_names;
        let lo: usize = 0;
        let hi: usize = records.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = records[mid].function;
            if (cur == key) return records[mid];
            if (cur < key) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn functionName(function: FunctionId): []const u8 {
        if (rec := _.functionRecord(function)) {
            return _.engine.text(rec.name);
        }
        return "";
    }

    fn functionModule(function: FunctionId): ModuleId? {
        if (rec := _.functionRecord(function)) {
            return rec.moduleId();
        }
        return null;
    }

    fn isModuleBody(function: FunctionId): bool {
        const key = function.toWord();
        let lo: usize = 0;
        let hi: usize = _.module_bodies.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.module_bodies[mid];
            if (cur == key) return true;
            if (cur < key) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return false;
    }

    fn rangeOfLayoutName(layout: LayoutId): TextRange? {
        const key = layout.toWord();
        const records = _.engine.layout_names;
        let lo: usize = 0;
        let hi: usize = records.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = records[mid].layout;
            if (cur == key) return records[mid].name;
            if (cur < key) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn layoutName(layout: LayoutId): []const u8 {
        if (range := _.rangeOfLayoutName(layout)) {
            return _.engine.text(range);
        }
        return "";
    }

    fn layoutOrigin(layout: LayoutId): ModuleOrigin? {
        const idx = layout.index();
        if (idx >= _.layout_origins.len) return null;
        return _.layout_origins[idx];
    }

    fn classOriginByName(name: []const u8): ModuleOrigin? {
        for (entry of _.class_origins) {
            if (std.mem.eql(u8, entry.name, name)) {
                return entry.origin;
            }
        }
        return null;
    }

    /// The layout that an operation expects tells classes of one name apart.
    fn classOrigin(name: []const u8, expected: LayoutId?): ModuleOrigin? {
        if (layout := expected) {
            if (std.mem.eql(u8, _.layoutName(layout), name)) {
                return _.layoutOrigin(layout);
            }
        }
        return _.classOriginByName(name);
    }

    fn isFieldName(name: []const u8): bool {
        for (f of _.field_names) {
            if (std.mem.eql(u8, f, name)) return true;
        }
        return false;
    }

    fn text(range: TextRange): []const u8 {
        return _.engine.text(range);
    }

    fn getModule(module: ModuleId): ModuleMeta? {
        const idx = @as(usize, module.raw);
        if (idx >= _.modules.len) return null;
        return _.modules[idx];
    }

    fn modulePath(module: ModuleId): []const u8 {
        if (m := _.getModule(module)) {
            return m.path;
        }
        return "";
    }

    fn packageName(module: ModuleId): ([]const u8)? {
        if (m := _.getModule(module)) {
            return m.package_name;
        }
        return null;
    }

    fn moduleOrigin(module: ModuleId): ModuleOrigin {
        if (m := _.getModule(module)) {
            return m.origin;
        }
        return .Runtime;
    }

    fn isWrittenAt(name: []const u8, position: Position): bool {
        const m = _.getModule(position.module);
        if (m == null) return false;
        const txt_opt = m.?.text_opt;
        if (txt_opt == null) return false;
        const txt = txt_opt.?;
        const off = @as(usize, position.offset);
        if (off > txt.len) return false;
        const rest = txt[off..txt.len];
        if (!std.mem.startsWith(u8, rest, name)) return false;
        const behind = rest[name.len..rest.len];
        return firstWord(behind).len == 0;
    }

    fn wordAt(position: Position): []const u8 {
        const m = _.getModule(position.module);
        if (m == null) return "";
        const txt_opt = m.?.text_opt;
        if (txt_opt == null) return "";
        const txt = txt_opt.?;
        const off = @as(usize, position.offset);
        if (off > txt.len) return "";
        return firstWord(txt[off..txt.len]);
    }

    fn memberFromInfo(module: ModuleId, info: MemberInfo): MemberAtResult? {
        const m = _.getModule(module);
        if (m == null) return null;
        const txt_opt = m.?.text_opt;
        if (txt_opt == null) return null;
        const txt = txt_opt.?;
        const start = @as(usize, info.name_start);
        const end = @as(usize, info.name_end);
        if (start > end || end > txt.len) return null;
        return MemberAtResult{
            name: txt[start..end],
            is_called: info.is_called,
        };
    }
}

pub fn testNamesLookup() {
    const text_buf: []const u8 = "double readFile Item Order";
    const funcs: [4]FunctionNameRecord = [
        FunctionNameRecord{ function: 2, module: 0, name: TextRange{ offset: 0, length: 6 } },
        FunctionNameRecord{ function: 5, module: 2, name: TextRange{ offset: 7, length: 8 } },
        FunctionNameRecord{ function: 6, module: 1, name: TextRange{ offset: 0, length: 0 } },
        FunctionNameRecord{ function: 40, module: ABSENT_WORD, name: TextRange{ offset: 0, length: 6 } },
    ];
    const layouts: [3]LayoutNameRecord = [
        LayoutNameRecord{ layout: 1, name: TextRange{ offset: 16, length: 4 } },
        LayoutNameRecord{ layout: 7, name: TextRange{ offset: 0, length: 0 } },
        LayoutNameRecord{ layout: 8, name: TextRange{ offset: 21, length: 5 } },
    ];
    const mods: [3]ModuleMeta? = [
        ModuleMeta{ path: "src/a.ts", text_opt: "a();", origin: .Program, package_name: null },
        ModuleMeta{ path: "node_modules/b/b.js", text_opt: "b();", origin: .Dependency, package_name: "b" },
        null,
    ];
    const empty_u32: [0]u32 = [];
    const empty_lo: [0]ModuleOrigin? = [];
    const empty_co: [0]ClassOriginEntry = [];
    const empty_fn: [0][]const u8 = [];
    const view = NamesView.init(
        EngineNameSlice{ text_buf: text_buf, function_names: funcs[0..4], layout_names: layouts[0..3] },
        mods[0..3],
        empty_u32[0..0],
        empty_lo[0..0],
        empty_co[0..0],
        empty_fn[0..0],
    );
    std.debug.assert(std.mem.eql(u8, view.functionName(FunctionId.fromWord(2)), "double"));
    std.debug.assert(view.functionModule(FunctionId.fromWord(2)).?.raw == 0);
    std.debug.assert(std.mem.eql(u8, view.functionName(FunctionId.fromWord(6)), ""));
    std.debug.assert(view.functionModule(FunctionId.fromWord(40)) == null);
    std.debug.assert(std.mem.eql(u8, view.layoutName(LayoutId.fromWord(1)), "Item"));
    std.debug.assert(std.mem.eql(u8, view.layoutName(LayoutId.fromWord(8)), "Order"));
    std.debug.assert(std.mem.eql(u8, view.layoutName(LayoutId.fromWord(99)), ""));
    std.debug.assert(view.moduleOrigin(ModuleId{ raw: 0 }) == .Program);
    std.debug.assert(view.moduleOrigin(ModuleId{ raw: 1 }) == .Dependency);
    std.debug.assert(view.moduleOrigin(ModuleId{ raw: 2 }) == .Runtime);
    std.debug.assert(view.moduleOrigin(ModuleId{ raw: 9 }) == .Runtime);
    std.debug.assert(std.mem.eql(u8, view.modulePath(ModuleId{ raw: 0 }), "src/a.ts"));
    std.debug.assert(view.modulePath(ModuleId{ raw: 2 }).len == 0);
}
