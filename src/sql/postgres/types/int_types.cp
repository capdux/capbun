// Source: bun-v1.5.0 src/sql/postgres/types/int_types.rs | Eco: standalone
pub const int4 = u32;
pub const Int4 = int4;
pub const PostgresInt32 = int4;
pub const int8 = i64;
pub const PostgresInt64 = int8;
pub const short = u16;
pub const PostgresShort = u16;

pub fn Int32(value: auto): [4]u8 {
    return @bitCast(@byteSwap(@as(int4, @intCast(value))));
}
