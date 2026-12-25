// Source: bun-v1.5.0 src/aot/builtins/table/syntax.rs | Eco: standalone

import ids from "./ids.cp";
import ir from "../../ir/mod.cp";

pub const BuiltinId = ids.BuiltinId;
pub const BuiltinName = ids.BuiltinName;
pub const CheckedJSType = ids.CheckedJSType;
pub const LinkTimeConstant = ids.LinkTimeConstant;
pub const RuntimeFunction = ids.RuntimeFunction;
pub const Opcode = ir.Opcode;
pub const WellKnownSymbol = ir.WellKnownSymbol;
pub const CODEGEN_SYNTAX_FILE: string = "aot_builtin_syntax.rs";

pub enum IntrinsicPosition: u8 {
    Call = 0, Value = 1, Member = 2,
    fn cmp(other: IntrinsicPosition): std.math.Order { return std.math.order(@intFromEnum(_), @intFromEnum(other)); }
}

pub enum PromiseStatus: u8 { Pending, Fulfilled, Rejected }
pub enum DirectiveKind: u8 { Visibility, OverriddenName, LinkTimeConstant, AlwaysInline, Getter, Constructor, NakedConstructor }
pub enum FramesMark: u8 { NativeCode, Hidden }
pub enum ErrorKind: u8 { TypeError, RangeError }

pub enum Conversion: u8 {
    ToBoolean, ToNumber, ToNumeric, ToString, ToPropertyKey, ToObject, ToPrimitive,
    ToIntegerOrInfinity, ToLength, ToIndex, ToInt32, ToUint32, ToBigInt,
}

pub enum NativeCallKind: u8 {
    Cpp = 0, Rust = 1, NewCppFunction = 2, NewRustFunction = 3, Bindgen = 4,
    fn cmp(other: NativeCallKind): std.math.Order { return std.math.order(@intFromEnum(_), @intFromEnum(other)); }
}

pub struct HasJSTypeRange { first: CheckedJSType, last: CheckedJSType }
pub struct CallIntrinsic { is_never_inlined: bool }
pub struct PrivateKeyFlag { private_key: bool }
pub struct PrependArgumentData { callee: BuiltinName, argument: u32 }

pub union(enum) Intrinsic {
    Operation: Opcode,
    Conversion: Conversion,
    Throw: ErrorKind,
    IfAbruptCloseIterator,
    IteratorGenericClose,
    IteratorGenericNext,
    SymbolKey: WellKnownSymbol,
    HasJSType: HasJSTypeRange,
    Builtin: BuiltinId,
    Construct: BuiltinId,
    IsHolderWithoutAddedNames: BuiltinId,
    NativeBinding: BuiltinId,
    LinkTimeConstant: LinkTimeConstant,
    NativeCall: NativeCallKind,
    IsNullish,
    IsObject,
    IsCallable,
    Undefined,
    Int: i64,
    Bool: bool,
    Double: f64,
    Call: CallIntrinsic,
    Apply,
    ArrayPush,
    PutByValDirect: PrivateKeyFlag,
    GetOwnProperty: PrivateKeyFlag,
    ArgumentCount,
    Argument,
    PrivateGlobal,
    ReplaceablePrivateGlobal,
    PrivateName,
    ModulePrivateName,
    LinkedFunction: RuntimeFunction,
    Directive: DirectiveKind,
    PrependArgument: PrependArgumentData,
    HasPromiseStatus: PromiseStatus,
    Erased,
    BundleError,
}

pub struct IntrinsicRow { name: BuiltinName, position: IntrinsicPosition, intrinsic: Intrinsic }
pub struct PrefixedGlobalRow { global: BuiltinName, intrinsic: Intrinsic }
pub struct NativeBindingRow { kind: NativeCallKind, file: BuiltinName, symbol: BuiltinName, intrinsic: Intrinsic }

pub const INTRINSICS: [0]IntrinsicRow = [];
pub const PREFIXED_GLOBALS: [0]PrefixedGlobalRow = [];
pub const NATIVE_BINDINGS: [0]NativeBindingRow = [];

fn cmpIntrinsicKey(a_name: BuiltinName, a_pos: IntrinsicPosition, b_name: BuiltinName, b_pos: IntrinsicPosition): std.math.Order {
    const ord = a_name.cmp(b_name);
    return if (ord != .eq) ord else a_pos.cmp(b_pos);
}

pub fn intrinsic_of(name: BuiltinName, position: IntrinsicPosition): Intrinsic? {
    let low: usize = 0;
    let high: usize = INTRINSICS.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const row = INTRINSICS[mid];
        const ord = cmpIntrinsicKey(row.name, row.position, name, position);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return row.intrinsic; }
    }
    return null;
}

pub fn prefixed_global(name: BuiltinName): Intrinsic? {
    let low: usize = 0;
    let high: usize = PREFIXED_GLOBALS.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const row = PREFIXED_GLOBALS[mid];
        const ord = row.global.cmp(name);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return row.intrinsic; }
    }
    return null;
}

fn cmpNativeBindingKey(
    a_kind: NativeCallKind, a_file: BuiltinName, a_sym: BuiltinName,
    b_kind: NativeCallKind, b_file: BuiltinName, b_sym: BuiltinName,
): std.math.Order {
    const o1 = a_kind.cmp(b_kind);
    if (o1 != .eq) return o1;
    const o2 = a_file.cmp(b_file);
    return if (o2 != .eq) o2 else a_sym.cmp(b_sym);
}

pub fn native_binding(kind: NativeCallKind, file: BuiltinName, symbol: BuiltinName): Intrinsic? {
    let low: usize = 0;
    let high: usize = NATIVE_BINDINGS.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const row = NATIVE_BINDINGS[mid];
        const ord = cmpNativeBindingKey(row.kind, row.file, row.symbol, kind, file, symbol);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return row.intrinsic; }
    }
    return null;
}

pub fn frames_mark_of(text: []const u8): FramesMark? {
    if (std.mem.eql(u8, text, "frames are native code")) return .NativeCode;
    if (std.mem.eql(u8, text, "has no frames")) return .Hidden;
    return null;
}

pub struct IntrinsicNameIter {
    index: usize = 0,

    fn next(*_): BuiltinName? {
        if (_.index >= INTRINSICS.len) return null;
        const current = INTRINSICS[_.index].name;
        while (_.index < INTRINSICS.len && INTRINSICS[_.index].name.eql(current)) {
            _.index += 1;
        }
        return current;
    }
}

pub fn intrinsic_names(): IntrinsicNameIter { return IntrinsicNameIter{ index: 0 }; }
