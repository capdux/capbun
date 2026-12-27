// Source: bun-v1.5.0 src/aot/statistics/limit_values.rs | Eco: standalone
import builtin from "builtin";
import gen from "../interface/generated.cp";

pub const Architecture = gen.Architecture;
pub const LimitId = gen.LimitId;

pub enum QueryLimit: u8 {
    ConstructorParentsFollowed = 0,
    FunctionsGivenThis = 1,
    TermsReadForProduct = 2,
    DeclaredSignatureDepth = 3,
    const ALL: [4]QueryLimit = [
        .ConstructorParentsFollowed, .FunctionsGivenThis,
        .TermsReadForProduct, .DeclaredSignatureDepth,
    ];
}

pub struct QueryLimits { values: [4]u64 }

pub const HOST_ARCHITECTURE: Architecture = if (builtin.cpu.arch == .x86_64) .X86_64 else .ARM64;

pub struct LimitValues {
    values: [LimitId.COUNT]u64,

    static fn forTarget(architecture: Architecture): LimitValues {
        let out: [LimitId.COUNT]u64 = undefined;
        let i: usize = 0;
        const all_limits = LimitId.ALL;
        while (i < LimitId.COUNT) : (i += 1) { out[i] = all_limits[i].value(architecture); }
        return LimitValues{ values: out };
    }
    static fn forHost(): LimitValues { return LimitValues.forTarget(HOST_ARCHITECTURE); }
    fn get(limit: LimitId): u64 { return _.values[@intFromEnum(limit)]; }
    fn forQueries(): QueryLimits {
        let out: [4]u64 = undefined;
        let i: usize = 0;
        while (i < 4) : (i += 1) { out[i] = _.get(limitOfQueries(QueryLimit.ALL[i])); }
        return QueryLimits{ values: out };
    }
    fn lower(*_, lowered: LimitId, value: u64) {
        std.debug.assert(value <= _.get(lowered));
        _.values[@intFromEnum(lowered)] = value;
    }
}

pub fn limitOfQueries(limit: QueryLimit): LimitId {
    return switch (limit) {
        .ConstructorParentsFollowed => .MaxConstructorParentsFollowed,
        .FunctionsGivenThis => .MaxFunctionsGivenThis,
        .TermsReadForProduct => .MaxTermsReadForProduct,
        .DeclaredSignatureDepth => .MaxDeclaredSignatureDepth,
    };
}
