// Source: bun-v1.5.0 src/aot/compile/order_names.rs | Eco: decouple

pub const MARK_OF_MINIFIED_NAME: u8 = 0x01;
const WORDS_IN_FRONT_OF_NAME: usize = 6;

pub struct SourceTexts {
    written_names_buf: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): SourceTexts {
        return SourceTexts{ written_names_buf: std.array_list.Managed(u8).init(allocator) };
    }

    ~init() { _.written_names_buf.deinit(); }

    fn set_written_names(*_, bytes: []const u8)! {
        _.written_names_buf.clearRetainingCapacity();
        _.written_names_buf.appendSlice(bytes)?;
    }

    fn written_names(allocator: std.mem.Allocator): (std.StringHashMap([]const u8))! {
        let map = std.StringHashMap([]const u8).init(allocator);
        errdefer map.deinit();
        const data = _.written_names_buf.items;
        let pos: usize = 0;
        while (pos < data.len) {
            const first_nul = std.mem.indexOfScalarPos(u8, data, pos, 0) ?? break;
            const short_name = data[pos..first_nul];
            const next_pos = first_nul + 1;
            if (next_pos > data.len) break;
            const second_nul = std.mem.indexOfScalarPos(u8, data, next_pos, 0) ?? break;
            map.put(short_name, data[next_pos..second_nul])?;
            pos = second_nul + 1;
        }
        return map;
    }
}

/// `F <file> <number> <kind> <hash> <position> <name>`
pub fn find_name_in_line(line: []const u8): usize? {
    if (!std.mem.startsWith(u8, line, "F ")) return null;
    let name: usize = 0;
    let step: usize = 0;
    while (step < WORDS_IN_FRONT_OF_NAME) : (step += 1) {
        if (idx := std.mem.indexOfScalarPos(u8, line, name, ' ')) {
            name = idx + 1;
        } else {
            return null;
        }
    }
    return name;
}

pub fn rename_functions(
    allocator: std.mem.Allocator,
    order_files: []const u8,
    written: *const std.StringHashMap([]const u8),
    listed: *const std.StringHashMap([]const u8),
): (std.array_list.Managed(u8))! {
    let renamed = std.array_list.Managed(u8).init(allocator);
    errdefer renamed.deinit();
    renamed.ensureTotalCapacity(order_files.len)?;
    let it = std.mem.splitScalar(u8, order_files, '\n');
    let index: usize = 0;
    while (line := it.next()) : (index += 1) {
        if (index > 0) renamed.append('\n')?;
        const place = find_name_in_line(line) ?? line.len;
        const name = line[place..];
        renamed.appendSlice(line[0..place])?;
        let replacement: ([]const u8)? = null;
        if (written_name := written.get(name)) {
            if (std.mem.eql(u8, written_name, name)) replacement = listed.get(name);
        } else {
            replacement = listed.get(name);
        }
        renamed.appendSlice(replacement ?? name)?;
    }
    return renamed;
}

/// The order files with the names that this build lists its functions under: the short ones where
/// it shows those, and the written ones of the identifiers that it hides.
pub fn put_listed_names(
    allocator: std.mem.Allocator,
    order_files: []const u8,
    texts: *const SourceTexts,
): (std.array_list.Managed(u8))! {
    let written = texts.written_names(allocator)?;
    defer written.deinit();
    let listed = std.StringHashMap([]const u8).init(allocator);
    defer listed.deinit();
    let it = written.iterator();
    while (entry := it.next()) {
        const short_name = entry.key_ptr.*;
        const written_name = entry.value_ptr.*;
        let recorded = written_name;
        let listed_name = short_name;
        if (short_name.len > 0 && short_name[0] == MARK_OF_MINIFIED_NAME) {
            recorded = short_name[1..];
            listed_name = written_name;
        }
        const gop = listed.getOrPut(recorded)?;
        if (!gop.found_existing) {
            gop.value_ptr.* = listed_name;
        } else if (!std.mem.eql(u8, gop.value_ptr.*, listed_name)) {
            gop.value_ptr.* = "";
        }
    }
    return rename_functions(allocator, order_files, &written, &listed);
}
