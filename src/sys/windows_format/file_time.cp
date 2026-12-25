// Source: bun-v1.5.0 src/sys/windows_format/file_time.rs | Eco: standalone

//! Windows `FILETIME` conversion: 100 ns ticks since 1601-01-01T00:00:00Z.
//! Pure arithmetic with no OS system calls.

pub const TICKS_PER_SECOND: i64 = 10_000_000;
pub const EPOCH_DIFFERENCE_SECONDS: i64 = 11_644_473_600;

/// POSIX-compatible `(sec, nsec)` timestamp pair.
pub struct Timespec {
    sec: i64,
    nsec: i64,
}

/// Converts Windows `FILETIME` 100-ns ticks (since 1601) to a Unix `Timespec`.
pub fn toTimespec(ticks: i64): Timespec {
    const q = @divFloor(ticks, TICKS_PER_SECOND);
    const r = @mod(ticks, TICKS_PER_SECOND);
    return Timespec{
        sec: q - EPOCH_DIFFERENCE_SECONDS,
        nsec: r * 100,
    };
}

/// Converts Unix `(sec, nsec)` to Windows `FILETIME` 100-ns ticks.
/// Returns `null` if the timestamp falls outside the representable non-negative `FILETIME` range.
pub fn fromUnixTime(sec: i64, nsec: i64): i64? {
    const shifted = @addWithOverflow(sec, EPOCH_DIFFERENCE_SECONDS);
    if (shifted[1] != 0) return null;
    const scaled = @mulWithOverflow(shifted[0], TICKS_PER_SECOND);
    if (scaled[1] != 0) return null;
    const sub_ticks = @divFloor(nsec, 100);
    const total = @addWithOverflow(scaled[0], sub_ticks);
    if (total[1] != 0) return null;
    if (total[0] < 0) return null;
    return total[0];
}
