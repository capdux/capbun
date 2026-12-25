// Source: bun-v1.5.0 src/aot/report/source_texts.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";
import ir_ids from "../ir/ids.cp";
import outline_mod from "./outline.cp";

pub const ModuleOrigin = engine_records.ModuleOrigin;
pub const ModuleId = engine_records.ModuleId;
pub const Position = engine_records.Position;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const Outline = outline_mod.Outline;

pub struct ByteRange {
    start: usize,
    end: usize,

    fn len(): usize {
        return if (_.end > _.start) _.end - _.start else 0;
    }
}

pub struct AppendedText {
    start: u32,
    call_at: u32,
}

pub struct SourcePosition {
    path: std.array_list.Managed(u8),
    line: u32,
    column: u32,

    ~init() {
        _.path.deinit();
    }
}

pub struct LineAndColumn {
    line: u32,
    column: u32,

    fn eql(other: LineAndColumn): bool {
        return _.line == other.line && _.column == other.column;
    }
}

pub struct PackedTypeRanges {
    ranges: std.array_list.Managed(ByteRange),
    replacement: std.array_list.Managed(u8),
    has_replacement: bool,

    static fn initDefault(allocator: std.mem.Allocator): PackedTypeRanges {
        return PackedTypeRanges{
            ranges: std.array_list.Managed(ByteRange).init(allocator),
            replacement: std.array_list.Managed(u8).init(allocator),
            has_replacement: false,
        };
    }

    ~init() {
        _.ranges.deinit();
        _.replacement.deinit();
    }

    fn keptLen(total_len: usize): usize {
        if (_.has_replacement) return _.replacement.items.len;
        let removed: usize = 0;
        for (r of _.ranges.items) {
            removed += r.len();
        }
        return if (total_len >= removed) total_len - removed else 0;
    }

    fn replacementText(): ([]const u8)? {
        if (_.has_replacement) return _.replacement.items;
        return null;
    }

    fn removeFrom(text: []const u8, destination: []u8) {
        let src_pos: usize = 0;
        let dst_pos: usize = 0;
        for (r of _.ranges.items) {
            const seg_end = if (r.start <= text.len) r.start else text.len;
            if (seg_end > src_pos) {
                const n = seg_end - src_pos;
                @memcpy(destination[dst_pos .. dst_pos + n], text[src_pos..seg_end]);
                dst_pos += n;
            }
            src_pos = if (r.end <= text.len) r.end else text.len;
        }
        if (src_pos < text.len) {
            const n = text.len - src_pos;
            @memcpy(destination[dst_pos .. dst_pos + n], text[src_pos..text.len]);
        }
    }
}

pub fn hashText(bytes: []const u8): u64 {
    return std.hash.Wyhash.hash(0, bytes);
}

pub enum TextStorageKind: u8 {
    Kept,
    OnDisk,
}

pub struct ModuleSource {
    allocator: std.mem.Allocator,
    path: std.array_list.Managed(u8),
    storage_kind: TextStorageKind,
    kept_text: std.array_list.Managed(u8),
    path_on_disk: std.array_list.Managed(u8),
    on_disk_len: usize,
    on_disk_hash: u64,
    read_again_attempted: bool,
    read_again_ok: bool,
    read_again_bytes: std.array_list.Managed(u8),
    has_erased_types: bool,
    erased_type_ranges: PackedTypeRanges,
    function_source: ByteRange?,
    origin_val: ModuleOrigin,
    has_package_name: bool,
    package_name_buf: std.array_list.Managed(u8),
    appended_texts: std.array_list.Managed(AppendedText),

    static fn init(allocator: std.mem.Allocator, path_in: []const u8, text_in: []const u8): ModuleSource! {
        let path_buf = std.array_list.Managed(u8).init(allocator);
        errdefer path_buf.deinit();
        path_buf.appendSlice(path_in)?;
        let text_buf = std.array_list.Managed(u8).init(allocator);
        errdefer text_buf.deinit();
        text_buf.appendSlice(text_in)?;
        return ModuleSource{
            allocator: allocator,
            path: move path_buf,
            storage_kind: .Kept,
            kept_text: move text_buf,
            path_on_disk: std.array_list.Managed(u8).init(allocator),
            on_disk_len: 0,
            on_disk_hash: 0,
            read_again_attempted: false,
            read_again_ok: false,
            read_again_bytes: std.array_list.Managed(u8).init(allocator),
            has_erased_types: false,
            erased_type_ranges: PackedTypeRanges.initDefault(allocator),
            function_source: null,
            origin_val: .Program,
            has_package_name: false,
            package_name_buf: std.array_list.Managed(u8).init(allocator),
            appended_texts: std.array_list.Managed(AppendedText).init(allocator),
        };
    }

    static fn initOnDisk(allocator: std.mem.Allocator, path_in: []const u8, path_on_disk_in: []const u8, text_in: []const u8): ModuleSource! {
        let src = ModuleSource.init(allocator, path_in, "")?;
        errdefer src.~init();
        src.storage_kind = .OnDisk;
        src.path_on_disk.appendSlice(path_on_disk_in)?;
        src.on_disk_len = text_in.len;
        src.on_disk_hash = hashText(text_in);
        return move src;
    }

    ~init() {
        _.path.deinit();
        _.kept_text.deinit();
        _.path_on_disk.deinit();
        _.read_again_bytes.deinit();
        _.erased_type_ranges.~init();
        _.package_name_buf.deinit();
        _.appended_texts.deinit();
    }

    fn setOrigin(*_, origin_in: ModuleOrigin) {
        _.origin_val = origin_in;
    }

    fn setFunctionSource(*_, move ranges: PackedTypeRanges) {
        _.erased_type_ranges.~init();
        _.erased_type_ranges = move ranges;
        _.has_erased_types = true;
    }

    fn setFunctionSourceAt(*_, part: ByteRange) {
        std.debug.assert(part.len() == _.functionSourceLen());
        _.function_source = part;
    }

    fn setPackageName(*_, name: ([]const u8)?)! {
        _.package_name_buf.clearRetainingCapacity();
        if (n := name) {
            _.package_name_buf.appendSlice(n)?;
            _.has_package_name = true;
        } else {
            _.has_package_name = false;
        }
    }

    fn origin(): ModuleOrigin {
        return _.origin_val;
    }

    fn len(): usize {
        return switch (_.storage_kind) {
            .Kept => _.kept_text.items.len,
            .OnDisk => _.on_disk_len,
        };
    }

    fn keptLen(): usize {
        return switch (_.storage_kind) {
            .Kept => _.kept_text.items.len,
            .OnDisk => if (_.read_again_ok) _.read_again_bytes.items.len else 0,
        };
    }

    fn functionSourceLen(): usize {
        if (!_.has_erased_types) return 0;
        return _.erased_type_ranges.keptLen(_.len());
    }

    fn removeTypesFrom(text_in: []const u8, destination: []u8) {
        if (_.has_erased_types) {
            _.erased_type_ranges.removeFrom(text_in, destination);
        }
    }

    fn text(*_): ([]const u8)? {
        switch (_.storage_kind) {
            .Kept => return _.kept_text.items,
            .OnDisk => {
                if (!_.read_again_attempted) {
                    _.read_again_attempted = true;
                    const file_opt: std.fs.File? = std.fs.cwd().openFile(_.path_on_disk.items, .{}) catch null;
                    if (file := file_opt) {
                        defer file.close();
                        let tmp = std.array_list.Managed(u8).init(_.allocator);
                        defer tmp.deinit();
                        let chunk: [4096]u8 = undefined;
                        let read_ok = true;
                        while (true) {
                            const n_opt: usize? = file.read(chunk[0..4096]) catch null;
                            if (n := n_opt) {
                                if (n == 0) break;
                                tmp.appendSlice(chunk[0..n]) catch {
                                    read_ok = false;
                                    break;
                                };
                            } else {
                                read_ok = false;
                                break;
                            }
                        }
                        if (read_ok && tmp.items.len == _.on_disk_len && hashText(tmp.items) == _.on_disk_hash) {
                            _.read_again_bytes.appendSlice(tmp.items) catch {};
                            if (_.read_again_bytes.items.len == _.on_disk_len) {
                                _.read_again_ok = true;
                            }
                        }
                    }
                }
                if (_.read_again_ok) return _.read_again_bytes.items;
                return null;
            },
        }
    }

    fn copyFunctionSourceTo(*_, destination: []u8) {
        if (!_.has_erased_types) return;
        if (rep := _.erased_type_ranges.replacementText()) {
            @memcpy(destination[0..rep.len], rep);
            return;
        }
        if (txt := _.text()) {
            _.removeTypesFrom(txt, destination);
        }
    }

    fn packageName(): ([]const u8)? {
        if (_.has_package_name) return _.package_name_buf.items;
        return null;
    }
}

pub struct ClassOriginSlot {
    name: std.array_list.Managed(u8),
    origin: ModuleOrigin?,

    ~init() {
        _.name.deinit();
    }
}

pub struct WrittenNamePair {
    key: []const u8,
    value: []const u8,
}

pub struct SourceTexts {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(ModuleSource?),
    function_sources: std.array_list.Managed(u8),
    written_names_buf: std.array_list.Managed(u8),
    module_bodies: std.array_list.Managed(u32),
    outlines: std.array_list.Managed(Outline?),
    layout_origins: std.array_list.Managed(ModuleOrigin?),
    class_origins: std.array_list.Managed(ClassOriginSlot),
    field_names: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn initDefault(allocator: std.mem.Allocator): SourceTexts {
        return SourceTexts{
            allocator: allocator,
            modules: std.array_list.Managed(ModuleSource?).init(allocator),
            function_sources: std.array_list.Managed(u8).init(allocator),
            written_names_buf: std.array_list.Managed(u8).init(allocator),
            module_bodies: std.array_list.Managed(u32).init(allocator),
            outlines: std.array_list.Managed(Outline?).init(allocator),
            layout_origins: std.array_list.Managed(ModuleOrigin?).init(allocator),
            class_origins: std.array_list.Managed(ClassOriginSlot).init(allocator),
            field_names: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*slot of _.modules.items) {
            if (*m := slot) m.~init();
        }
        _.modules.deinit();
        _.function_sources.deinit();
        _.written_names_buf.deinit();
        _.module_bodies.deinit();
        for (*slot of _.outlines.items) {
            if (*o := slot) o.~init();
        }
        _.outlines.deinit();
        _.layout_origins.deinit();
        for (*c of _.class_origins.items) c.~init();
        _.class_origins.deinit();
        for (*f of _.field_names.items) f.deinit();
        _.field_names.deinit();
    }

    fn pushModule(*_, move source: ModuleSource?)! {
        _.modules.append(move source)?;
    }

    fn setFunctionSources(*_, bytes: []const u8)! {
        _.function_sources.clearRetainingCapacity();
        _.function_sources.appendSlice(bytes)?;
    }

    fn heldFunctionSource(source: *const ModuleSource): ([]const u8)? {
        if (part := source.function_source) {
            if (part.end <= _.function_sources.items.len && part.start <= part.end) {
                return _.function_sources.items[part.start..part.end];
            }
        }
        return null;
    }

    fn copyFunctionSourceTo(source: *ModuleSource, destination: []u8) {
        if (held := _.heldFunctionSource(source)) {
            @memcpy(destination[0..held.len], held);
        } else {
            source.copyFunctionSourceTo(destination);
        }
    }

    fn releaseFunctionSources(*_) {
        _.function_sources.clearAndFree();
    }

    fn setWrittenNames(*_, names: []const u8)! {
        _.written_names_buf.clearRetainingCapacity();
        _.written_names_buf.appendSlice(names)?;
    }

    fn writtenNamePairs(allocator: std.mem.Allocator): std.array_list.Managed(WrittenNamePair)! {
        let out = std.array_list.Managed(WrittenNamePair).init(allocator);
        errdefer out.deinit();
        let it = std.mem.splitScalar(u8, _.written_names_buf.items, 0);
        while (true) {
            const k = it.next();
            if (k == null) break;
            const v = it.next();
            if (v == null) break;
            out.append(WrittenNamePair{ key: k.?, value: v.? })?;
        }
        return move out;
    }

    fn setModuleBodies(*_, bodies: []const u32)! {
        if (bodies.len > 1) {
            let i: usize = 1;
            while (i < bodies.len) : (i += 1) {
                std.debug.assert(bodies[i - 1] <= bodies[i]);
            }
        }
        _.module_bodies.clearRetainingCapacity();
        _.module_bodies.appendSlice(bodies)?;
    }

    fn isModuleBody(function: FunctionId): bool {
        const key = function.toWord();
        let lo: usize = 0;
        let hi: usize = _.module_bodies.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.module_bodies.items[mid];
            if (cur == key) return true;
            if (cur < key) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }

    fn setAppendedTexts(*_, module: ModuleId, texts: []const AppendedText)! {
        const idx = @as(usize, module.raw);
        if (idx < _.modules.items.len) {
            if (*src := _.modules.items[idx]) {
                src.appended_texts.clearRetainingCapacity();
                src.appended_texts.appendSlice(texts)?;
            }
        }
    }

    /// Where the file has what the compiler has read at `position`.
    fn writtenPosition(position: Position): Position {
        const idx = @as(usize, position.module.raw);
        if (idx >= _.modules.items.len) return position;
        if (_.modules.items[idx] == null) return position;
        const texts = _.modules.items[idx].?.appended_texts.items;
        let offset = position.offset;
        let end_idx = texts.len;
        while (true) {
            let lo: usize = 0;
            let hi: usize = end_idx;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (texts[mid].start <= offset) { lo = mid + 1; } else { hi = mid; }
            }
            if (lo == 0) break;
            end_idx = lo - 1;
            offset = texts[end_idx].call_at;
        }
        return Position{ module: position.module, offset: offset };
    }

    fn addLayout(*_, name: []const u8, module: ModuleId?, fields: []const []const u8)! {
        const origin_opt: ModuleOrigin? = if (m := module) _.origin(m) else null;
        _.layout_origins.append(origin_opt)?;
        if (name.len > 0) {
            let found = false;
            for (*slot of _.class_origins.items) {
                if (std.mem.eql(u8, slot.name.items, name)) {
                    let same = false;
                    if (a := slot.origin) {
                        if (b := origin_opt) {
                            same = a == b;
                        }
                    } else {
                        same = origin_opt == null;
                    }
                    if (!same) slot.origin = null;
                    found = true;
                    break;
                }
            }
            if (!found) {
                let nb = std.array_list.Managed(u8).init(_.allocator);
                errdefer nb.deinit();
                nb.appendSlice(name)?;
                _.class_origins.append(ClassOriginSlot{ name: move nb, origin: origin_opt })?;
            }
        }
        if (orig := origin_opt) {
            if (orig != .Runtime) {
                for (f of fields) {
                    if (!_.isFieldName(f)) {
                        let fb = std.array_list.Managed(u8).init(_.allocator);
                        errdefer fb.deinit();
                        fb.appendSlice(f)?;
                        _.field_names.append(move fb)?;
                    }
                }
            }
        }
    }

    fn layoutOrigin(layout: LayoutId): ModuleOrigin? {
        const idx = layout.index();
        if (idx >= _.layout_origins.items.len) return null;
        return _.layout_origins.items[idx];
    }

    fn classOrigin(name: []const u8): ModuleOrigin? {
        for (slot of _.class_origins.items) {
            if (std.mem.eql(u8, slot.name.items, name)) return slot.origin;
        }
        return null;
    }

    fn isFieldName(name: []const u8): bool {
        for (f of _.field_names.items) {
            if (std.mem.eql(u8, f.items, name)) return true;
        }
        return false;
    }

    fn sizeOfTexts(): usize {
        let total: usize = 0;
        for (slot of _.modules.items) {
            if (m := slot) total += m.keptLen();
        }
        return total + _.function_sources.items.len;
    }

    fn origin(module: ModuleId): ModuleOrigin {
        const idx = @as(usize, module.raw);
        if (idx < _.modules.items.len) {
            if (m := _.modules.items[idx]) return m.origin();
        }
        return .Runtime;
    }

    fn path(module: ModuleId): []const u8 {
        const idx = @as(usize, module.raw);
        if (idx < _.modules.items.len) {
            if (_.modules.items[idx] != null) return _.modules.items[idx].?.path.items;
        }
        return "";
    }

    fn packageName(module: ModuleId): ([]const u8)? {
        const idx = @as(usize, module.raw);
        if (idx < _.modules.items.len) {
            if (_.modules.items[idx] != null) {
                const m = _.modules.items[idx].?;
                if (m.has_package_name) return _.modules.items[idx].?.package_name_buf.items;
            }
        }
        return null;
    }
}

pub struct LineIndex {
    line_starts: std.array_list.Managed(u32),

    static fn build(allocator: std.mem.Allocator, text: []const u8): LineIndex! {
        let starts = std.array_list.Managed(u32).init(allocator);
        errdefer starts.deinit();
        starts.append(0)?;
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            if (text[i] == '\n') {
                starts.append(@as(u32, @intCast(i + 1)))?;
            }
        }
        return LineIndex{ line_starts: move starts };
    }

    ~init() {
        _.line_starts.deinit();
    }

    fn lineOf(offset: u32): u32 {
        let lo: usize = 0;
        let hi: usize = _.line_starts.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.line_starts.items[mid] <= offset) { lo = mid + 1; } else { hi = mid; }
        }
        return if (lo > 0) @as(u32, @intCast(lo)) else 1;
    }

    fn lineAndColumn(text: []const u8, offset: u32): LineAndColumn {
        const line_num = _.lineOf(offset);
        const line_start = @as(usize, _.line_starts.items[@as(usize, line_num - 1)]);
        const clamped = if (@as(usize, offset) <= text.len) @as(usize, offset) else text.len;
        let col: u32 = 1;
        let i = line_start;
        while (i < clamped) {
            const b = text[i];
            if (b < 0x80) {
                col += 1;
                i += 1;
            } else {
                const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 1;
                const end_i = if (i + seq_len <= clamped) i + seq_len else clamped;
                const cp = std.unicode.utf8Decode(text[i..end_i]) catch 0xFFFD;
                col += if (cp >= 0x10000) @as(u32, 2) else @as(u32, 1);
                i = end_i;
            }
        }
        return LineAndColumn{ line: line_num, column: col };
    }

    fn sourceLine(text: []const u8, offset: u32): []const u8 {
        const line_num = _.lineOf(offset);
        const line_idx = @as(usize, line_num - 1);
        const start = @as(usize, _.line_starts.items[line_idx]);
        let end = if (line_idx + 1 < _.line_starts.items.len) @as(usize, _.line_starts.items[line_idx + 1]) else text.len;
        if (end > start && text[end - 1] == '\n') end -= 1;
        if (end > start && text[end - 1] == '\r') end -= 1;
        return text[start..end];
    }
}

pub struct ModuleLocator {
    allocator: std.mem.Allocator,
    indices: std.array_list.Managed(LineIndex?),
    keeps_to_written_text: bool,

    static fn init(allocator: std.mem.Allocator): ModuleLocator {
        return ModuleLocator{
            allocator: allocator,
            indices: std.array_list.Managed(LineIndex?).init(allocator),
            keeps_to_written_text: true,
        };
    }

    static fn ofCompiledText(allocator: std.mem.Allocator): ModuleLocator {
        let loc = ModuleLocator.init(allocator);
        loc.keeps_to_written_text = false;
        return move loc;
    }

    ~init() {
        for (*slot of _.indices.items) {
            if (*li := slot) li.~init();
        }
        _.indices.deinit();
    }

    fn shown(texts: *const SourceTexts, position: Position): Position {
        return if (_.keeps_to_written_text) texts.writtenPosition(position) else position;
    }

    fn ensureIndex(*_, texts: *SourceTexts, module: ModuleId): usize?! {
        const idx = @as(usize, module.raw);
        if (idx >= texts.modules.items.len) return null;
        if (texts.modules.items[idx] == null) return null;
        const txt = texts.modules.items[idx].?.text();
        if (txt == null) return null;
        while (_.indices.items.len <= idx) {
            _.indices.append(null)?;
        }
        if (_.indices.items[idx] == null) {
            _.indices.items[idx] = LineIndex.build(_.allocator, txt.?)?;
        }
        return idx;
    }

    fn lineAndColumn(*_, texts: *SourceTexts, position: Position): LineAndColumn?! {
        const pos = _.shown(texts, position);
        const idx_opt = _.ensureIndex(texts, pos.module)?;
        if (idx := idx_opt) {
            const txt = texts.modules.items[idx].?.text().?;
            return _.indices.items[idx].?.lineAndColumn(txt, pos.offset);
        }
        return null;
    }

    fn line(*_, texts: *SourceTexts, position: Position): u32?! {
        const pos = _.shown(texts, position);
        const idx_opt = _.ensureIndex(texts, pos.module)?;
        if (idx := idx_opt) {
            return _.indices.items[idx].?.lineOf(pos.offset);
        }
        return null;
    }

    fn positionOf(*_, texts: *SourceTexts, position: Position): SourcePosition?! {
        const lc_opt = _.lineAndColumn(texts, position)?;
        if (lc := lc_opt) {
            const path_slice = texts.path(position.module);
            let pb = std.array_list.Managed(u8).init(_.allocator);
            errdefer pb.deinit();
            pb.appendSlice(path_slice)?;
            return SourcePosition{ path: move pb, line: lc.line, column: lc.column };
        }
        return null;
    }

    fn sourceLine(*_, texts: *SourceTexts, position: Position): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(_.allocator);
        errdefer out.deinit();
        const pos = _.shown(texts, position);
        const idx_opt = _.ensureIndex(texts, pos.module)?;
        if (idx := idx_opt) {
            const txt = texts.modules.items[idx].?.text().?;
            const slice = _.indices.items[idx].?.sourceLine(txt, pos.offset);
            out.appendSlice(slice)?;
        }
        return move out;
    }
}

pub fn testSourceTextsAndLocator(allocator: std.mem.Allocator)! {
    let texts = SourceTexts.initDefault(allocator);
    defer texts.~init();
    let m0 = ModuleSource.init(allocator, "/p/a.ts", "let a;\nconst \xc3\xa9 = call();\n")?;
    texts.pushModule(move m0)?;
    texts.pushModule(null)?;
    let m2 = ModuleSource.init(allocator, "/p/b.ts", "b();")?;
    texts.pushModule(move m2)?;

    std.debug.assert(texts.origin(ModuleId{ raw: 0 }) == .Program);
    std.debug.assert(texts.origin(ModuleId{ raw: 1 }) == .Runtime);
    std.debug.assert(std.mem.eql(u8, texts.path(ModuleId{ raw: 0 }), "/p/a.ts"));
    std.debug.assert(texts.path(ModuleId{ raw: 1 }).len == 0);

    let loc = ModuleLocator.init(allocator);
    defer loc.~init();
    const lc0 = (loc.lineAndColumn(*texts, Position{ module: ModuleId{ raw: 0 }, offset: 0 })?).?;
    std.debug.assert(lc0.eql(LineAndColumn{ line: 1, column: 1 }));
    const lc1 = (loc.lineAndColumn(*texts, Position{ module: ModuleId{ raw: 0 }, offset: 7 })?).?;
    std.debug.assert(lc1.eql(LineAndColumn{ line: 2, column: 1 }));
    const lc2 = (loc.lineAndColumn(*texts, Position{ module: ModuleId{ raw: 0 }, offset: 18 })?).?;
    std.debug.assert(lc2.eql(LineAndColumn{ line: 2, column: 11 }));

    let sl = loc.sourceLine(*texts, Position{ module: ModuleId{ raw: 0 }, offset: 2 })?;
    defer sl.deinit();
    std.debug.assert(std.mem.eql(u8, sl.items, "let a;"));
}
