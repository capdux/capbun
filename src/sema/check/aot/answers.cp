// Source: bun-v1.5.0 src/sema/check/aot/answers.rs | Eco: standalone
//! Answer types, query limits, statistics, and class/signature shapes for AOT type queries.

pub type Atom = u32;
pub type FileId = u32;
pub type Sym = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type MemberId = u32;
pub type ParamId = u32;
pub type TypeParamId = u32;
pub type SigId = u32;
pub type TypeId = u32;

pub const TYPE_NUMBER: TypeId = 1;
pub const TYPE_STRING: TypeId = 2;

pub enum ClassSide: u8 { Instance, Static }

pub union(enum) EnumValue {
    Number: f64,
    String: Atom,
}

pub enum GaveUp: u8 {
    Unresolved = 0,
    ErrorType = 1,
    FlowAnalysisDisabled = 2,
    UnreachedNode = 3,
    OutOfStack = 4,

    fn isFunctionOfKey(): bool {
        return switch (_) {
            .Unresolved, .FlowAnalysisDisabled, .OutOfStack => false,
            .ErrorType, .UnreachedNode => true,
        };
    }

    fn idx(): usize {
        return @intFromEnum(_);
    }
}

pub const GAVE_UP_COUNT: usize = 5;
pub const GAVE_UP_ALL: [GAVE_UP_COUNT]GaveUp = [
    .Unresolved,
    .ErrorType,
    .FlowAnalysisDisabled,
    .UnreachedNode,
    .OutOfStack,
];

pub enum QueryLimit: u8 {
    ConstructorParentsFollowed = 0,
    FunctionsGivenThis = 1,
    TermsReadForProduct = 2,
    DeclaredSignatureDepth = 3,

    fn idx(): usize {
        return @intFromEnum(_);
    }
}

pub const QUERY_LIMIT_COUNT: usize = 4;
pub const QUERY_LIMIT_ALL: [QUERY_LIMIT_COUNT]QueryLimit = [
    .ConstructorParentsFollowed,
    .FunctionsGivenThis,
    .TermsReadForProduct,
    .DeclaredSignatureDepth,
];

pub struct QueryLimits {
    values: [QUERY_LIMIT_COUNT]u64 = [64, 32, 16, 3],

    fn get(limit: QueryLimit): u64 {
        return _.values[limit.idx()];
    }

    static fn defaultValues(): QueryLimits {
        let vals: [QUERY_LIMIT_COUNT]u64 = [0, 0, 0, 0];
        for (limit of QUERY_LIMIT_ALL) {
            vals[limit.idx()] = switch (limit) {
                .ConstructorParentsFollowed => 64,
                .FunctionsGivenThis => 32,
                .TermsReadForProduct => 16,
                .DeclaredSignatureDepth => 3,
            };
        }
        return QueryLimits{ values: vals };
    }
}

pub struct QueryStatistics {
    asked: u64 = 0,
    limit_hits: [QUERY_LIMIT_COUNT]u32 = [0, 0, 0, 0],
    gave_up: [GAVE_UP_COUNT]u32 = [0, 0, 0, 0, 0],
    members_gave_up: [GAVE_UP_COUNT]u32 = [0, 0, 0, 0, 0],
    closed_cycles: u32 = 0,
    union_members_compared: u64 = 0,
    types_inferred: u64 = 0,
    usages_walked: u64 = 0,

    pub fn add(*_, other: QueryStatistics) {
        _.asked += other.asked;
        let i: usize = 0;
        while (i < QUERY_LIMIT_COUNT) : (i += 1) {
            _.limit_hits[i] += other.limit_hits[i];
        }
        let j: usize = 0;
        while (j < GAVE_UP_COUNT) : (j += 1) {
            _.gave_up[j] += other.gave_up[j];
            _.members_gave_up[j] += other.members_gave_up[j];
        }
        _.closed_cycles += other.closed_cycles;
        _.union_members_compared += other.union_members_compared;
        _.types_inferred += other.types_inferred;
        _.usages_walked += other.usages_walked;
    }
}

pub union(enum) CheckedType {
    Ok: TypeId,
    Err: GaveUp,

    fn eql(other: CheckedType): bool {
        return switch (_) {
            .Ok a => switch (other) { .Ok b => a == b, .Err _ => false },
            .Err a => switch (other) { .Err b => a == b, .Ok _ => false },
        };
    }
}

pub type WrittenNextFn = *const fn (*!?, TypeId) CheckedType;

pub union(enum) WrittenType {
    Written: TypeId,
    Unwritten: void,
    GaveUp: GaveUp,

    fn written(): TypeId? {
        return switch (_) {
            .Written ty => ty,
            .Unwritten => null,
            .GaveUp _ => null,
        };
    }

    static fn fromResult(res: CheckedType): WrittenType {
        return switch (res) {
            .Ok ty => WrittenType{ Written: ty },
            .Err reason => WrittenType{ GaveUp: reason },
        };
    }

    fn andThen(ctx: *!?, next: WrittenNextFn): WrittenType {
        return switch (_) {
            .Written ty => WrittenType.fromResult(next(ctx, ty)),
            .Unwritten => WrittenType{ Unwritten: {} },
            .GaveUp reason => WrittenType{ GaveUp: reason },
        };
    }

    fn eql(other: WrittenType): bool {
        return switch (_) {
            .Written a => switch (other) { .Written b => a == b, else => false },
            .Unwritten => switch (other) { .Unwritten => true, else => false },
            .GaveUp a => switch (other) { .GaveUp b => a == b, else => false },
        };
    }
}

pub struct PositionTypes {
    written: WrittenType = WrittenType{ Unwritten: {} },
    checked: CheckedType = CheckedType{ Err: .Unresolved },

    static fn unwritten(checked: CheckedType): PositionTypes {
        return PositionTypes{ written: WrittenType{ Unwritten: {} }, checked: checked };
    }

    fn eql(other: PositionTypes): bool {
        return _.written.eql(other.written) && _.checked.eql(other.checked);
    }
}

pub struct ClassRef {
    file: FileId,
    cls: ClassId,

    fn cmp(other: ClassRef): i8 {
        if (_.file != other.file) return if (_.file < other.file) -1 else 1;
        if (_.cls != other.cls) return if (_.cls < other.cls) -1 else 1;
        return 0;
    }

    fn eql(other: ClassRef): bool {
        return _.file == other.file && _.cls == other.cls;
    }
}

pub struct FunctionRef {
    file: FileId,
    function: FnId,

    fn cmp(other: FunctionRef): i8 {
        if (_.file != other.file) return if (_.file < other.file) -1 else 1;
        if (_.function != other.function) return if (_.function < other.function) -1 else 1;
        return 0;
    }

    fn eql(other: FunctionRef): bool {
        return _.file == other.file && _.function == other.function;
    }
}

pub struct TypeParameterRef {
    file: FileId,
    parameter: TypeParamId,

    fn cmp(other: TypeParameterRef): i8 {
        if (_.file != other.file) return if (_.file < other.file) -1 else 1;
        if (_.parameter != other.parameter) return if (_.parameter < other.parameter) -1 else 1;
        return 0;
    }

    fn eql(other: TypeParameterRef): bool {
        return _.file == other.file && _.parameter == other.parameter;
    }
}

pub struct TypeArgument {
    parameter: TypeId,
    argument: TypeId,
}

pub struct EnumConstant {
    value: EnumValue,
    reads_other_file_or_variable: bool = false,
    rests_on_inexact_power: bool = false,

    fn valueKnownToBuild(): EnumValue? {
        const is_known = !_.reads_other_file_or_variable && !_.rests_on_inexact_power;
        if (is_known) return _.value;
        return null;
    }
}

pub union(enum) MemberName {
    String: Atom,
    Symbol: Atom,
    Private: Atom,

    fn atom(): Atom {
        return switch (_) {
            .String name => name,
            .Symbol name => name,
            .Private name => name,
        };
    }

    fn eql(other: MemberName): bool {
        return switch (_) {
            .String a => switch (other) { .String b => a == b, else => false },
            .Symbol a => switch (other) { .Symbol b => a == b, else => false },
            .Private a => switch (other) { .Private b => a == b, else => false },
        };
    }
}

pub struct UniqueSymbolInfo {
    file: FileId,
    call_number: u32,
    description: Atom?,
}

pub union(enum) SymbolCreation {
    Registered: Atom,
    Unique: UniqueSymbolInfo,

    fn description(): Atom? {
        return switch (_) {
            .Registered key => key,
            .Unique info => info.description,
        };
    }
}

pub enum ObjectMemberKind: u8 {
    Field = 0,
    Method = 1,
    Getter = 2,
    Setter = 3,
    GetterAndSetter = 4,
}

pub struct ObjectMember {
    name: MemberName,
    kind: ObjectMemberKind,
    types: PositionTypes,
    is_optional: bool = false,
    is_readonly: bool = false,
}

pub struct CheckedMember {
    name: MemberName,
    kind: ObjectMemberKind,
    checked: CheckedType,
    is_optional: bool = false,
    is_readonly: bool = false,
}

pub struct MemberTypedOtherwise {
    kind_in_base: ObjectMemberKind,
    checked: TypeId,
    in_base: TypeId,
    is_method_above: bool = false,
}

pub struct MethodsAbove {
    cls_sym: Sym,
    count: usize,
}

pub struct ListedMember {
    name: MemberName,
    kind: ObjectMemberKind,
    is_optional: bool = false,
    property_index: u32 = 0,
}

pub enum IndexKey: u8 {
    String = 0,
    Number = 1,
    Symbol = 2,
    Pattern = 3,
}

pub struct IndexSignature {
    key: IndexKey,
    types: PositionTypes,
    is_readonly: bool = false,
}

pub union(enum) MemberLookup {
    Member: ObjectMember,
    Index: IndexSignature,
    Absent: void,
}

pub struct CallTarget {
    signature: SigId,
    declaration: FunctionRef?,
    result: PositionTypes,
}

pub struct SignatureParameter {
    types: PositionTypes,
    is_optional: bool = false,
    is_rest: bool = false,
}

pub struct WrittenParameter {
    written: WrittenType,
    is_rest: bool = false,
}

pub struct SignatureShape {
    declaration: FunctionRef?,
    this_type: PositionTypes,
    parameters: []const SignatureParameter,
    result: PositionTypes,
    has_type_parameters: bool = false,
}

pub union(enum) ClassDeclaration {
    Class: ClassRef,
    Function: FunctionRef,

    fn file(): FileId {
        return switch (_) {
            .Class c => c.file,
            .Function f => f.file,
        };
    }

    fn sortRank(): u8 {
        return switch (_) {
            .Class _ => 0,
            .Function _ => 1,
        };
    }

    fn declId(): u32 {
        return switch (_) {
            .Class c => c.cls,
            .Function f => f.function,
        };
    }

    fn cmp(other: ClassDeclaration): i8 {
        const ra = _.sortRank();
        const rb = other.sortRank();
        if (ra != rb) return if (ra < rb) -1 else 1;
        const fa = _.file();
        const fb = other.file();
        if (fa != fb) return if (fa < fb) -1 else 1;
        const ia = _.declId();
        const ib = other.declId();
        if (ia != ib) return if (ia < ib) -1 else 1;
        return 0;
    }
}

pub union(enum) ClassParent {
    Declared: ClassDeclaration,
    Library: ClassDeclaration,
}

pub enum UnknownParent: u8 {
    Parameter,
    Value,
}

pub struct ThisStoreSource {
    store: ExprId,
    may_be_defined_above: bool = false,
}

pub union(enum) ClassMemberSource {
    Member: MemberId,
    ParameterProperty: ParamId,
    ThisStore: ThisStoreSource,
    PrototypeStore: ExprId,
    StaticStore: ExprId,

    fn mayBeDefinedAbove(): bool {
        return switch (_) {
            .ThisStore ts => ts.may_be_defined_above,
            else => false,
        };
    }
}

pub struct MemberForm {
    is_read_only: bool = false,
    is_not_enumerable: bool = false,
    is_not_configurable: bool = false,
}

pub struct ClassMember {
    name: MemberName,
    kind: ObjectMemberKind,
    source: ClassMemberSource,
    types: PositionTypes,
    side: ClassSide,
    is_optional: bool = false,
    is_made_at_birth: bool = false,
    form: MemberForm = MemberForm{},
}

pub struct ClassShape {
    declaration: ClassDeclaration,
    members: []const ClassMember,
    names_stored_in_prototype: []const MemberName,
    has_computed_instance_name: bool = false,
}

pub fn sortTypeParameterRefs(items: []TypeParameterRef) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].cmp(key) > 0) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn testNextNumber(ctx: *!?, ty: TypeId): CheckedType {
    * = ctx;
    * = ty;
    return CheckedType{ Ok: TYPE_NUMBER };
}

pub fn verifyAnswersInvariants(): bool {
    let idx: usize = 0;
    for (reason of GAVE_UP_ALL) {
        if (reason.idx() != idx) return false;
        idx += 1;
    }
    let non_memo_count: usize = 0;
    for (reason of GAVE_UP_ALL) {
        if (!reason.isFunctionOfKey()) non_memo_count += 1;
    }
    if (non_memo_count != 3) return false;
    let params: [3]TypeParameterRef = [
        TypeParameterRef{ file: 2, parameter: 0 },
        TypeParameterRef{ file: 1, parameter: 3 },
        TypeParameterRef{ file: 1, parameter: 0 },
    ];
    sortTypeParameterRefs(params[0..3]);
    if (params[0].file != 1 || params[0].parameter != 0) return false;
    if (params[1].file != 1 || params[1].parameter != 3) return false;
    if (params[2].file != 2 || params[2].parameter != 0) return false;
    const w_str = WrittenType{ Written: TYPE_STRING };
    const w_num = WrittenType{ Written: TYPE_NUMBER };
    if (!w_str.andThen(null, testNextNumber).eql(w_num)) return false;
    const unw = WrittenType{ Unwritten: {} };
    if (!unw.andThen(null, testNextNumber).eql(unw)) return false;
    const gu = WrittenType{ GaveUp: .ErrorType };
    if (!gu.andThen(null, testNextNumber).eql(gu)) return false;
    if (gu.written() != null) return false;
    return true;
}
