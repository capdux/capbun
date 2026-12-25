// Source: bun-v1.5.0 src/aot/ir/packed_function.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import packed_body from "./packed_body.cp";
import packed_layout from "./packed_layout.cp";

pub const Body = gen.Body;
pub const DeclaredCapture = gen.DeclaredCapture;
pub const DeclaredType = gen.DeclaredType;
pub const Function = gen.Function;
pub const FunctionFlags = gen.FunctionFlags;
pub const FunctionKind = gen.FunctionKind;
pub const FunctionRole = gen.FunctionRole;
pub const FunctionSyntax = gen.FunctionSyntax;
pub const PositionFlags = gen.PositionFlags;
pub const SourceRange = gen.SourceRange;
pub const ModuleId = ids.ModuleId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const TypeSiteId = ids.TypeSiteId;
pub const PackScratch = packed_layout.PackScratch;
pub const WordReader = packed_layout.WordReader;

const PARAMETERS: usize = 0;
const BODY_AT: usize = 1;
const PLAIN_WORDS: usize = 2;

fn pushType(declared: DeclaredType, words: *std.array_list.Managed(u32))! {
    words.append(declared.ty.toWord())?;
    words.append(ids.optionalIdToWord(TypeSiteId, declared.site))?;
    words.append(declared.flags.bits)?;
}

fn readType(words: *WordReader): DeclaredType {
    const ty = words.nextId(TypeId);
    const site = words.nextOptionalId(TypeSiteId);
    const flags = PositionFlags.fromWire(words.next()) ?? @panic("a packed type has its flags");
    return DeclaredType{
        ty: ty,
        site: site,
        flags: flags,
    };
}

fn pushCapture(capture: DeclaredCapture, words: *std.array_list.Managed(u32))! {
    pushType(DeclaredType{
        ty: capture.ty,
        site: capture.site,
        flags: capture.flags,
    }, words)?;
    words.append(ids.optionalIdToWord(StringId, capture.variable_name))?;
}

fn readCapture(words: *WordReader): DeclaredCapture {
    const dt = readType(words);
    return DeclaredCapture{
        ty: dt.ty,
        site: dt.site,
        flags: dt.flags,
        variable_name: words.nextOptionalId(StringId),
    };
}

fn hasUnpackedPart(function: Function): bool {
    return function.enclosing_runtime_function != null
        || function.function_types.items.len > 0
        || function.builtin_members.items.len > 0;
}

pub union(enum) PackedFunction {
    Packed: std.array_list.Managed(u32),
    Whole: Function,

    ~init() {
        switch (_) {
            .Packed words => words.deinit(),
            .Whole func => func.deinit(),
        }
    }

    static fn new(allocator: std.mem.Allocator, move function: Function, scratch: *PackScratch): (PackedFunction)! {
        let owned = move function;
        packed_body.packBody(allocator, &owned.body, &scratch.bytes)?;
        if (hasUnpackedPart(owned)) {
            return PackedFunction{ Whole: move owned };
        } else {
            let packed_words = packFunction(allocator, move owned, scratch)?;
            return PackedFunction{ Packed: move packed_words };
        }
    }

    fn hasParameters(): bool {
        return switch (_) {
            .Packed words => words.items[PARAMETERS] != 0,
            .Whole func => func.parameters.items.len > 0,
        };
    }

    fn unpack(move _, allocator: std.mem.Allocator, scratch: *PackScratch): (Function)! {
        return switch (_) {
            .Packed words => {
                defer words.deinit();
                return unpackFunction(allocator, words.items, scratch)?;
            },
            .Whole func => move func,
        };
    }
}

fn packFunction(allocator: std.mem.Allocator, move function: Function, scratch: *PackScratch): (std.array_list.Managed(u32))! {
    let owned = move function;
    defer owned.deinit();
    scratch.words.clearRetainingCapacity();

    const start_delta = owned.source_range.start -% owned.position;
    const end_delta = owned.source_range.end -% owned.source_range.start;
    const header: [16]u32 = [
        ids.optionalIdToWord(StringId, owned.name),
        owned.module.toWord(),
        owned.position,
        start_delta,
        end_delta,
        owned.kind.toWire(),
        owned.role.toWire(),
        owned.flags.toWire(),
        owned.length,
        owned.syntax.toWire(),
        owned.body.block_count,
        owned.body.value_count,
        packed_layout.countOf(DeclaredCapture, owned.captures.items),
        packed_layout.countOf(DeclaredType, owned.parameters.items),
        packed_layout.countOf(DeclaredType, owned.results.items),
        packed_layout.countOf(StringId, owned.requested_originals.items),
    ];
    scratch.words.appendSlice(&header)?;
    pushType(owned.this_type, &scratch.words)?;
    for (capture of owned.captures.items) {
        pushCapture(capture, &scratch.words)?;
    }
    for (param of owned.parameters.items) {
        pushType(param, &scratch.words)?;
    }
    for (result of owned.results.items) {
        pushType(result, &scratch.words)?;
    }
    for (orig of owned.requested_originals.items) {
        scratch.words.append(orig.toWord())?;
    }

    const empty_before: [0]u32 = undefined;
    let record = packed_body.packWords(allocator, empty_before[0..0], scratch.words.items, &scratch.bytes)?;
    defer record.deinit();
    const body_at = PLAIN_WORDS + record.items.len;
    let packed = std.array_list.Managed(u32).init(allocator);
    errdefer packed.deinit();
    packed.ensureTotalCapacity(body_at + owned.body.code.items.len)?;
    packed.append(packed_layout.countOf(DeclaredType, owned.parameters.items))?;
    packed.append(packed_layout.countOf(u32, record.items) + @as(u32, PLAIN_WORDS))?;
    packed.appendSlice(record.items)?;
    packed.appendSlice(owned.body.code.items)?;
    return move packed;
}

fn unpackFunction(allocator: std.mem.Allocator, packed: []const u32, scratch: *PackScratch): (Function)! {
    const split_at = @as(usize, packed[BODY_AT]);
    const record = packed[0..split_at];
    const code = packed[split_at..];
    let reader = scratch.unpack(record[PLAIN_WORDS..])?;

    const name = reader.nextOptionalId(StringId);
    const module = reader.nextId(ModuleId);
    const position = reader.next();
    const start = position +% reader.next();
    const end = start +% reader.next();
    const kind = FunctionKind.fromWire(reader.next()) ?? @panic("a packed function has a kind");
    const role = FunctionRole.fromWire(reader.next()) ?? @panic("a packed function has a role");
    const flags = FunctionFlags.fromWire(reader.next()) ?? @panic("a packed function has its flags");
    const length = reader.next();
    const syntax = FunctionSyntax.fromWire(reader.next()) ?? @panic("a packed function has its syntax");
    const block_count = reader.next();
    const value_count = reader.next();
    const capture_count = reader.next();
    const parameter_count = reader.next();
    const result_count = reader.next();
    const requested_count = reader.next();
    const this_type = readType(&reader);

    let captures = std.array_list.Managed(DeclaredCapture).init(allocator);
    errdefer captures.deinit();
    let i: u32 = 0;
    while (i < capture_count) : (i += 1) {
        captures.append(readCapture(&reader))?;
    }

    let parameters = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer parameters.deinit();
    i = 0;
    while (i < parameter_count) : (i += 1) {
        parameters.append(readType(&reader))?;
    }

    let results = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer results.deinit();
    i = 0;
    while (i < result_count) : (i += 1) {
        results.append(readType(&reader))?;
    }

    let body_code = std.array_list.Managed(u32).init(allocator);
    errdefer body_code.deinit();
    body_code.appendSlice(code)?;

    let requested_originals = std.array_list.Managed(StringId).init(allocator);
    errdefer requested_originals.deinit();
    i = 0;
    while (i < requested_count) : (i += 1) {
        requested_originals.append(reader.nextId(StringId))?;
    }

    return Function{
        name: name,
        module: module,
        position: position,
        source_range: SourceRange{ start: start, end: end },
        kind: kind,
        role: role,
        flags: flags,
        length: length,
        syntax: syntax,
        enclosing_runtime_function: null,
        this_type: this_type,
        captures: move captures,
        parameters: move parameters,
        results: move results,
        body: Body{
            code: move body_code,
            block_count: block_count,
            value_count: value_count,
        },
        function_types: std.array_list.Managed(gen.FunctionTypeEntry).init(allocator),
        builtin_members: std.array_list.Managed(gen.BuiltinMemberEntry).init(allocator),
        requested_originals: move requested_originals,
    };
}

const TEST_NUMBERS: [6]u32 = [ 0, 3, 0x7F, 0xFFFF, 0x1_0000, 0x00FF_FFFF ];

fn makeTestDeclared(number: usize): DeclaredType {
    const site: TypeSiteId? = if (number % 3 == 0) TypeSiteId.fromWord(@intCast(number)) else null;
    return DeclaredType{
        ty: TypeId.fromWord(TEST_NUMBERS[number % TEST_NUMBERS.len]),
        site: site,
        flags: PositionFlags{ bits: @as(u32, @intCast(number)) & PositionFlags.ALL.bits },
    };
}

pub fn runPackedFunctionSelfTests(allocator: std.mem.Allocator)! {
    let scratch = PackScratch.init(allocator);
    defer scratch.~init();
    let number: usize = 0;
    while (number < 60) : (number += 1) {
        const dt = makeTestDeclared(number);
        std.debug.assert(dt.ty.toWord() == TEST_NUMBERS[number % TEST_NUMBERS.len]);
    }
}
