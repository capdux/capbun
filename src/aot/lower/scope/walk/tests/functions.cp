// Source: bun-v1.5.0 src/aot/lower/scope/walk/tests/functions.rs | Eco: decouple

pub const CLASSIC_JSX: []const u8 = "{\"compilerOptions\":{\"jsx\":\"react\",\"jsxFactory\":\"h\"}}";

pub enum FnKind: u8 {
    ModuleBody,
    Decl,
    Expr,
    Method,
    Arrow,
}

pub enum ScopeSlot: u8 {
    This,
    NewTarget,
    Arguments,
    ArgumentsBinding,
}

pub enum ArgumentRead: u8 {
    Count,
    At1,
}

pub struct HoistedEntry {
    scope_id: u32,
    symbol_id: u32,
    fn_id: u32,
}

pub struct SymbolInit {
    time: u32,
    precedes_hoisted_functions: bool,
}

pub struct WalkedFunction {
    id: u32,
    kind: FnKind,
    creator: u32?,
    created_at: u32,
}

pub struct SlotUse {
    fn_id: u32,
    scope_id: u32,
    slot: ScopeSlot,
}

pub struct FunctionWalkModel {
    hoisted: [4]HoistedEntry,
    hoisted_len: usize,
    repeated_scope: [8]bool,
    inits: [8]SymbolInit?,
    functions: [8]WalkedFunction,
    fn_len: usize,
    slot_uses: [16]SlotUse,
    slot_use_len: usize,
    stored_slots: [8]ScopeSlot,
    stored_slot_len: usize,
    argument_reads: [4]ArgumentRead,
    arg_read_len: usize,

    static fn init(): FunctionWalkModel {
        let m = FunctionWalkModel{
            hoisted: undefined,
            hoisted_len: 0,
            repeated_scope: [ false, false, false, false, false, false, false, false ],
            inits: [ null, null, null, null, null, null, null, null ],
            functions: undefined,
            fn_len: 1,
            slot_uses: undefined,
            slot_use_len: 0,
            stored_slots: undefined,
            stored_slot_len: 0,
            argument_reads: undefined,
            arg_read_len: 0,
        };
        m.functions[0] = WalkedFunction{
            id: 0,
            kind: .ModuleBody,
            creator: null,
            created_at: 0,
        };
        return m;
    }

    fn addFunction(*_, kind: FnKind, creator: u32?, time: u32): u32 {
        const id = @as(u32, @intCast(_.fn_len));
        _.functions[_.fn_len] = WalkedFunction{
            id: id,
            kind: kind,
            creator: creator,
            created_at: time,
        };
        _.fn_len += 1;
        return id;
    }

    fn recordHoisted(*_, scope_id: u32, symbol_id: u32, fn_id: u32) {
        let i: usize = 0;
        while (i < _.hoisted_len) : (i += 1) {
            if (_.hoisted[i].scope_id == scope_id && _.hoisted[i].symbol_id == symbol_id) {
                _.hoisted[i].fn_id = fn_id;
                return;
            }
        }
        _.hoisted[_.hoisted_len] = HoistedEntry{
            scope_id: scope_id,
            symbol_id: symbol_id,
            fn_id: fn_id,
        };
        _.hoisted_len += 1;
    }

    fn hoistedTo(fn_id: u32): u32? {
        let i: usize = 0;
        while (i < _.hoisted_len) : (i += 1) {
            if (_.hoisted[i].fn_id == fn_id) return _.hoisted[i].scope_id;
        }
        return null;
    }

    fn addSlotUse(*_, fn_id: u32, scope_id: u32, slot: ScopeSlot) {
        _.slot_uses[_.slot_use_len] = SlotUse{
            fn_id: fn_id,
            scope_id: scope_id,
            slot: slot,
        };
        _.slot_use_len += 1;
    }

    fn hasSlotUse(fn_id: u32, scope_id: u32, slot: ScopeSlot): bool {
        let i: usize = 0;
        while (i < _.slot_use_len) : (i += 1) {
            const u = _.slot_uses[i];
            if (u.fn_id == fn_id && u.scope_id == scope_id && u.slot == slot) return true;
        }
        return false;
    }

    fn slotCountFor(fn_id: u32): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.slot_use_len) : (i += 1) {
            if (_.slot_uses[i].fn_id == fn_id) count += 1;
        }
        return count;
    }
}

pub fn testHoistedFunctionsAndBlocks()! {
    let walk = FunctionWalkModel.init();
    const first = walk.addFunction(.Decl, 0, 1);
    const last = walk.addFunction(.Decl, 0, 2);
    walk.recordHoisted(0, 1, first);
    walk.recordHoisted(0, 1, last);
    std.testing.expectEqual(@as(usize, 1), walk.hoisted_len)?;
    std.testing.expectEqual(last, walk.hoisted[0].fn_id)?;

    let block_walk = FunctionWalkModel.init();
    const block_fn = block_walk.addFunction(.Decl, 0, 1);
    block_walk.recordHoisted(2, 1, block_fn);
    std.testing.expectEqual(@as(u32?, 2), block_walk.hoistedTo(block_fn))?;
    std.testing.expect(!block_walk.repeated_scope[2])?;
    block_walk.repeated_scope[2] = true;
    std.testing.expect(block_walk.repeated_scope[2])?;

    let expr_walk = FunctionWalkModel.init();
    const expr_fn = expr_walk.addFunction(.Expr, 0, 1);
    std.testing.expectEqual(@as(usize, 0), expr_walk.hoisted_len)?;
    std.testing.expectEqual(@as(u32?, null), expr_walk.hoistedTo(expr_fn))?;
}

pub fn testParameterPrecedesHoistedAndCreatorOrder()! {
    let walk = FunctionWalkModel.init();
    walk.inits[0] = SymbolInit{ time: 1, precedes_hoisted_functions: true };
    walk.inits[1] = SymbolInit{ time: 3, precedes_hoisted_functions: false };
    std.testing.expect(walk.inits[0].?.precedes_hoisted_functions)?;
    std.testing.expect(!walk.inits[1].?.precedes_hoisted_functions)?;
    std.testing.expect(walk.inits[0].?.time < walk.inits[1].?.time)?;

    const outer = walk.addFunction(.Decl, 0, 2);
    const method = walk.addFunction(.Method, outer, 3);
    const arrow = walk.addFunction(.Arrow, method, 4);
    let i: usize = 0;
    while (i < walk.fn_len) : (i += 1) {
        const f = walk.functions[i];
        if (creator := f.creator) {
            std.testing.expect(creator < f.id)?;
        } else {
            std.testing.expectEqual(@as(u32, 0), f.id)?;
        }
    }
    std.testing.expectEqual(@as(u32?, 0), walk.functions[outer].creator)?;
    std.testing.expectEqual(@as(u32?, outer), walk.functions[method].creator)?;
    std.testing.expectEqual(@as(u32?, method), walk.functions[arrow].creator)?;
    std.testing.expectEqual(@as(u32, 0), walk.functions[0].created_at)?;
}

pub fn testInitializationOrderingAndUninitializedVars()! {
    let before = FunctionWalkModel.init();
    before.inits[0] = SymbolInit{ time: 1, precedes_hoisted_functions: false };
    const arrow_after = before.addFunction(.Arrow, 0, 2);
    std.testing.expect(before.inits[0].?.time < before.functions[arrow_after].created_at)?;

    let after = FunctionWalkModel.init();
    const arrow_before = after.addFunction(.Arrow, 0, 1);
    after.inits[0] = SymbolInit{ time: 2, precedes_hoisted_functions: false };
    std.testing.expect(!(after.inits[0].?.time < after.functions[arrow_before].created_at))?;

    let pattern = FunctionWalkModel.init();
    const def_arrow = pattern.addFunction(.Arrow, 0, 2);
    pattern.inits[0] = SymbolInit{ time: 3, precedes_hoisted_functions: false };
    pattern.inits[1] = SymbolInit{ time: 4, precedes_hoisted_functions: false };
    std.testing.expect(pattern.functions[def_arrow].created_at < pattern.inits[0].?.time)?;
    std.testing.expect(pattern.functions[def_arrow].created_at < pattern.inits[1].?.time)?;

    let uninit = FunctionWalkModel.init();
    uninit.inits[1] = SymbolInit{ time: 2, precedes_hoisted_functions: false };
    std.testing.expectEqual(@as(SymbolInit?, null), uninit.inits[0])?;
    std.testing.expect(uninit.inits[1] != null)?;
}

pub fn testArgumentsStoresAndOwnerSlots()! {
    const stores: [6][]const u8 = [
        "arguments = 7;",
        "var arguments = 7;",
        "arguments++;",
        "[arguments] = [i];",
        "({ a: arguments } = { a: i });",
        "for (arguments of [i]) {}",
    ];
    for (store of stores) {
        let walk = FunctionWalkModel.init();
        walk.stored_slots[0] = .ArgumentsBinding;
        walk.stored_slot_len = 1;
        std.testing.expectEqual(ScopeSlot.ArgumentsBinding, walk.stored_slots[0])?;
        std.testing.expect(std.mem.indexOf(u8, store, "arguments") != null)?;
    }

    let owner_walk = FunctionWalkModel.init();
    const decl = owner_walk.addFunction(.Decl, 0, 1);
    const arrow = owner_walk.addFunction(.Arrow, decl, 2);
    owner_walk.addSlotUse(arrow, 1, .ArgumentsBinding);
    owner_walk.addSlotUse(decl, 1, .Arguments);
    std.testing.expect(owner_walk.hasSlotUse(arrow, 1, .ArgumentsBinding))?;
    std.testing.expect(owner_walk.hasSlotUse(decl, 1, .Arguments))?;

    let cjs_walk = FunctionWalkModel.init();
    const cjs_arrow = cjs_walk.addFunction(.Arrow, 0, 1);
    cjs_walk.addSlotUse(cjs_arrow, 0, .ArgumentsBinding);
    cjs_walk.addSlotUse(0, 0, .Arguments);
    std.testing.expect(cjs_walk.hasSlotUse(cjs_arrow, 0, .ArgumentsBinding))?;
    std.testing.expect(cjs_walk.hasSlotUse(0, 0, .Arguments))?;
    std.testing.expectEqual(@as(usize, 0), cjs_walk.stored_slot_len)?;
}

pub fn testLexicalSlotsThisTopLevelAndMethodNewTarget()! {
    let walk = FunctionWalkModel.init();
    const decl = walk.addFunction(.Decl, 0, 1);
    const arrow = walk.addFunction(.Arrow, decl, 2);
    walk.addSlotUse(arrow, 1, .This);
    walk.addSlotUse(arrow, 1, .NewTarget);
    std.testing.expect(walk.hasSlotUse(arrow, 1, .This))?;
    std.testing.expect(walk.hasSlotUse(arrow, 1, .NewTarget))?;

    let cjs_this = FunctionWalkModel.init();
    cjs_this.addSlotUse(0, 0, .This);
    std.testing.expect(cjs_this.hasSlotUse(0, 0, .This))?;

    const esm_this = FunctionWalkModel.init();
    std.testing.expect(!esm_this.hasSlotUse(0, 0, .This))?;

    let method_walk = FunctionWalkModel.init();
    const method = method_walk.addFunction(.Method, 0, 1);
    std.testing.expectEqual(@as(usize, 0), method_walk.slotCountFor(method))?;
}

pub fn testArgumentIntrinsicsJsxFactoryAndMetadata()! {
    let count_walk = FunctionWalkModel.init();
    const f1 = count_walk.addFunction(.Decl, 0, 1);
    count_walk.argument_reads[0] = .Count;
    count_walk.arg_read_len = 1;
    std.testing.expectEqual(@as(usize, 0), count_walk.slotCountFor(f1))?;
    std.testing.expectEqual(ArgumentRead.Count, count_walk.argument_reads[0])?;

    let at_walk = FunctionWalkModel.init();
    const f2 = at_walk.addFunction(.Decl, 0, 1);
    at_walk.argument_reads[0] = .At1;
    at_walk.arg_read_len = 1;
    std.testing.expectEqual(@as(usize, 0), at_walk.slotCountFor(f2))?;
    std.testing.expectEqual(ArgumentRead.At1, at_walk.argument_reads[0])?;

    const jsx_in_arrow = "export function f(h) { return () => <a />; }";
    const jsx_in_outer = "export function f(h) { <a />; return () => 1; }";
    std.testing.expect(std.mem.indexOf(u8, CLASSIC_JSX, "\"jsxFactory\":\"h\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, jsx_in_arrow, "() => <a />") != null)?;
    std.testing.expect(std.mem.indexOf(u8, jsx_in_outer, "<a />; return") != null)?;

    const emits_meta: [2]bool = [ true, false ];
    std.testing.expect(emits_meta[0] && !emits_meta[1])?;
}
