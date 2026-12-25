// Source: bun-v1.5.0 src/aot/lower/scope/walk/tests.rs | Eco: decouple

pub struct FnId { raw: u32 }
pub struct ClassId { raw: u32 }
pub struct ScopeId { raw: u32 }
pub struct SymbolId { raw: u32 }
pub struct MemberId { raw: u32 }
pub struct StmtId { raw: u32 }
pub struct ClassSlot { raw: u32 }
pub struct WalkedFunctionId { raw: u32 }

pub struct ClassRef {
    file: u32,
    cls: ClassId,
}

pub struct FunctionKey {
    home_file: u32,
    fn_id: u32,
}

pub union(enum) ScopeSlot {
    cls: ClassSlot,
    commonjs: u32,
}

pub struct SlotPair {
    scope: ScopeId,
    slot: ScopeSlot,
}

pub union(enum) BindingRef {
    symbol: SymbolId,
    slot: SlotPair,
}

pub struct UseEntry {
    func: WalkedFunctionId,
    binding: BindingRef,
}

pub struct WalkedFunction {
    key: FunctionKey,
    creator: WalkedFunctionId?,
    hoisted_to: ScopeId?,
    created_at: u32,
}

pub struct WalkedLoop {
    statement: StmtId,
    stored: []const BindingRef,
}

pub struct ScopeWalk {
    functions: []const WalkedFunction,
    function_of_fn: []const WalkedFunctionId?,
    symbol_initializations: []const u32?,
    uses: []const UseEntry,
    loops: []const WalkedLoop,
}

pub fn walked(walk: *const ScopeWalk, func: FnId): WalkedFunctionId! {
    if (found := walk.function_of_fn[func.raw]) return found;
    return error.FunctionNotLive;
}

pub fn walkedFunction(walk: *const ScopeWalk, key: FunctionKey): WalkedFunctionId! {
    let idx: u32 = 0;
    for (f of walk.functions) {
        if (f.key.home_file == key.home_file && f.key.fn_id == key.fn_id) {
            return WalkedFunctionId{ raw: idx };
        }
        idx += 1;
    }
    return error.FunctionNotWalked;
}

pub fn classRef(walk: *const ScopeWalk, cls: ClassId): ClassRef {
    return ClassRef{ file: walk.functions[0].key.home_file, cls: cls };
}

pub fn creatorOf(walk: *const ScopeWalk, func: WalkedFunctionId): WalkedFunctionId? {
    return walk.functions[func.raw].creator;
}

pub fn hoistedTo(walk: *const ScopeWalk, func: FnId): ScopeId?! {
    const id = walked(walk, func)?;
    return walk.functions[id.raw].hoisted_to;
}

pub fn createdAt(walk: *const ScopeWalk, func: WalkedFunctionId): u32 {
    return walk.functions[func.raw].created_at;
}

pub fn initializedAt(walk: *const ScopeWalk, symbol: SymbolId): u32! {
    if (t := walk.symbol_initializations[symbol.raw]) return t;
    return error.InitializationNotMet;
}

pub fn isCommonjsSlot(slot: ScopeSlot): bool {
    return switch (slot) {
        .commonjs => true,
        .cls => false,
    };
}

pub fn storedInLoop(walk: *const ScopeWalk, statement: StmtId): ([]const BindingRef)! {
    for (wl of walk.loops) {
        if (wl.statement.raw == statement.raw) return wl.stored;
    }
    return error.LoopNotWalked;
}
