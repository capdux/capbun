// Source: bun-v1.5.0 src/aot/lower/context/function_table.rs | Eco: decouple

pub const FunctionId = u32;
pub const FileId = u32;

pub struct SourceRange {
    start: u32,
    end: u32,
    static fn empty(): SourceRange { return SourceRange{ start: 0, end: 0 }; }
}

pub struct FunctionHeader {
    position: u32,
    source_range: SourceRange,
    has_body_code: bool,
    static fn empty(): FunctionHeader {
        return FunctionHeader{ position: 0, source_range: SourceRange.empty(), has_body_code: false };
    }
}

pub struct Places {
    generation: u32,
    slots: std.AutoHashMap(u32, usize),
    next_place: usize,

    static fn init(allocator: std.mem.Allocator): Places {
        return Places{
            generation: 0,
            slots: std.AutoHashMap(u32, usize).init(allocator),
            next_place: 0,
        };
    }
    ~init() { _.slots.deinit(); }
    fn begin_file(*_) {
        _.generation += 1;
        _.slots.clearRetainingCapacity();
        _.next_place = 0;
    }
    fn find(index: u32): usize? { return _.slots.get(index); }
    fn place(*_, index: u32): usize! {
        if (existing := _.slots.get(index)) return existing;
        const slot = _.next_place;
        _.next_place += 1;
        _.slots.put(index, slot)?;
        return slot;
    }
}

pub struct FunctionTable {
    places: Places,
    headers: std.array_list.Managed(FunctionHeader?),
    queue: std.array_list.Managed(FunctionId),
    queue_head: usize,

    static fn init(allocator: std.mem.Allocator, move places: Places): FunctionTable {
        return FunctionTable{
            places: move places,
            headers: std.array_list.Managed(FunctionHeader?).init(allocator),
            queue: std.array_list.Managed(FunctionId).init(allocator),
            queue_head: 0,
        };
    }

    ~init() {
        _.places.~init();
        _.headers.deinit();
        _.queue.deinit();
    }

    fn into_places(move _): Places {
        _.headers.deinit();
        _.queue.deinit();
        return move _.places;
    }

    fn header(func_id: FunctionId): (*const FunctionHeader)? {
        const place = _.places.find(func_id) ?? return null;
        if (place >= _.headers.items.len || _.headers.items[place] == null) return null;
        return &_.headers.items[place].?;
    }

    fn header_mut(*_, func_id: FunctionId): (*FunctionHeader)? {
        const place = _.places.find(func_id) ?? return null;
        if (place >= _.headers.items.len || _.headers.items[place] == null) return null;
        return &_.headers.items[place].?;
    }

    fn add(*_, func_id: FunctionId, hdr: FunctionHeader)! {
        _.add_header(func_id, hdr)?;
        _.queue.append(func_id)?;
    }

    fn add_header(*_, func_id: FunctionId, hdr: FunctionHeader)! {
        const place = _.places.place(func_id)?;
        while (_.headers.items.len <= place) _.headers.append(null)?;
        _.headers.items[place] = hdr;
    }

    fn forget(*_, func_id: FunctionId) {
        if (place := _.places.find(func_id)) {
            if (place < _.headers.items.len) _.headers.items[place] = null;
        }
    }

    fn pop_next(*_): FunctionId? {
        if (_.queue_head >= _.queue.items.len) return null;
        const next_id = _.queue.items[_.queue_head];
        _.queue_head += 1;
        if (_.queue_head == _.queue.items.len) {
            _.queue.clearRetainingCapacity();
            _.queue_head = 0;
        }
        return next_id;
    }
}

pub fn declare_function(file: auto, key: auto, create_header: auto): FunctionId! {
    std.debug.assert(key.home_file() == file.file);
    const func_id = file.fragment.declare_function(key);
    if (file.functions.header(func_id) != null) return func_id;
    let hdr = create_header(file);
    if (file.functions.header(func_id) != null) return func_id;
    std.debug.assert(!hdr.has_body_code);
    if (!file.inputs.options.embeds_function_source) hdr.source_range = SourceRange.empty();
    place_declared_records(file, key, hdr.position);
    if (file.is_key_of_other_part(key)) {
        file.request_function(key, &hdr);
        file.functions.add_header(func_id, hdr)?;
    } else {
        file.functions.add(func_id, hdr)?;
    }
    return func_id;
}

pub fn function_header_mut(file: auto, func_id: FunctionId): *FunctionHeader {
    return file.functions.header_mut(func_id).?;
}

pub fn add_header_of_missing_function(file: auto, key: auto, hdr: FunctionHeader): FunctionId! {
    const func_id = file.fragment.declare_function(key);
    file.functions.add_header(func_id, hdr)?;
    return func_id;
}

pub fn forget_header(file: auto, key: auto) {
    file.functions.forget(file.fragment.declare_function(key));
}

fn place_declared_records(file: auto, key: auto, position: u32) {
    const source_fn = key.source_function() ?? return;
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    let items = file.declared_records_without_position.items;
    while (read_idx < items.len) : (read_idx += 1) {
        let entry = items[read_idx];
        if (entry.function == source_fn) {
            entry.declared.position = position;
            file.fragment.add_declared_record(entry.declared);
        } else {
            items[write_idx] = entry;
            write_idx += 1;
        }
    }
    file.declared_records_without_position.shrinkRetainingCapacity(write_idx);
}

pub fn reference_function(file: auto, key: auto): FunctionId { return file.fragment.declare_function(key); }
pub fn function_key(file: auto, func_id: FunctionId): u32 { return file.fragment.function_key(func_id); }
pub fn function_header(file: auto, func_id: FunctionId): *const FunctionHeader { return file.functions.header(func_id).?; }
pub fn take_next_function(file: auto): FunctionId? { return file.functions.pop_next(); }
