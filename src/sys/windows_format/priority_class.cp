// Source: bun-v1.5.0 src/sys/windows_format/priority_class.rs | Eco: standalone
//! Mapping between Windows process priority classes and the nice values of `os.constants.priority`.

/// `IDLE_PRIORITY_CLASS` (`0x0040`).
pub const IDLE_PRIORITY_CLASS: u32 = 0x0040;

/// `BELOW_NORMAL_PRIORITY_CLASS` (`0x4000`).
pub const BELOW_NORMAL_PRIORITY_CLASS: u32 = 0x4000;

/// `NORMAL_PRIORITY_CLASS` (`0x0020`).
pub const NORMAL_PRIORITY_CLASS: u32 = 0x0020;

/// `ABOVE_NORMAL_PRIORITY_CLASS` (`0x8000`).
pub const ABOVE_NORMAL_PRIORITY_CLASS: u32 = 0x8000;

/// `HIGH_PRIORITY_CLASS` (`0x0080`).
pub const HIGH_PRIORITY_CLASS: u32 = 0x0080;

/// `REALTIME_PRIORITY_CLASS` (`0x0100`).
pub const REALTIME_PRIORITY_CLASS: u32 = 0x0100;

/// Maximum valid POSIX nice value (`19`, lowest priority).
pub const MAX_NICE: i32 = 19;

/// Minimum valid POSIX nice value (`-20`, highest priority).
pub const MIN_NICE: i32 = -20;

/// Entry pairing a Windows priority class with its canonical POSIX nice value.
pub struct PriorityEntry {
    priority_class: u32,
    nice: i32,
}

/// Priority class table ordered from the lowest priority to the highest.
pub const NICE_BY_CLASS: [6]PriorityEntry = [
    PriorityEntry{ priority_class: IDLE_PRIORITY_CLASS, nice: MAX_NICE },
    PriorityEntry{ priority_class: BELOW_NORMAL_PRIORITY_CLASS, nice: 10 },
    PriorityEntry{ priority_class: NORMAL_PRIORITY_CLASS, nice: 0 },
    PriorityEntry{ priority_class: ABOVE_NORMAL_PRIORITY_CLASS, nice: -7 },
    PriorityEntry{ priority_class: HIGH_PRIORITY_CLASS, nice: -14 },
    PriorityEntry{ priority_class: REALTIME_PRIORITY_CLASS, nice: MIN_NICE },
];

/// Converts a Windows process priority class to its corresponding nice value.
///
/// An unknown class is treated as `IDLE_PRIORITY_CLASS` (`MAX_NICE`).
pub fn classToNice(priority_class: u32): i32 {
    for (entry of NICE_BY_CLASS) {
        if (entry.priority_class == priority_class) {
            return entry.nice;
        }
    }
    return MAX_NICE;
}

/// Converts a POSIX nice value to a Windows process priority class.
///
/// A value between two classes maps to the higher-priority one.
/// Returns `null` outside `-20..=19`.
pub fn niceToClass(nice: i32): u32? {
    if (nice > MAX_NICE) {
        return null;
    }
    for (entry of NICE_BY_CLASS) {
        if (entry.nice <= nice) {
            return entry.priority_class;
        }
    }
    return null;
}
