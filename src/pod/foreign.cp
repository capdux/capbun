// Source: bun-v1.5.0 src/pod/foreign.rs | Eco: standalone

import builtin from "builtin";

/// Classification of foreign C structs for zero-initialization and byte-casting safety.
/// Mirrors `src/pod/foreign.rs` where the orphan rule collects `Zeroable` / `AnyBitPattern` / `Pod`
/// declarations for POSIX and Windows OS structs.
pub enum ForeignPodKind: u8 {
    /// All-zero bytes form a valid value; contains only integers/arrays (no pointers).
    Zeroable,
    /// All-zero bytes form a valid value; contains raw pointers or nullable function pointers.
    ZeroableWithPointers,
    /// Every bit pattern is valid (`AnyBitPattern` + `Zeroable`).
    AnyBitPattern,
    /// Fully `Pod` (`NoUninit` + `AnyBitPattern`): no padding, safe for `&mut` byte views.
    Pod,
}

pub struct ForeignTypeSpec {
    name: []const u8,
    kind: ForeignPodKind,
}

/// POSIX / Unix foreign structs whose all-zero representation is valid.
pub const UNIX_FOREIGN_SPECS = [
    ForeignTypeSpec{ name: "utsname", kind: .Zeroable },
    ForeignTypeSpec{ name: "winsize", kind: .Zeroable },
    ForeignTypeSpec{ name: "rlimit", kind: .Zeroable },
    ForeignTypeSpec{ name: "stat", kind: .Zeroable },
    ForeignTypeSpec{ name: "rusage", kind: .Zeroable },
    ForeignTypeSpec{ name: "timespec", kind: .Zeroable },
    ForeignTypeSpec{ name: "termios", kind: .Zeroable },
    ForeignTypeSpec{ name: "pollfd", kind: .Zeroable },
    ForeignTypeSpec{ name: "sockaddr", kind: .Zeroable },
    ForeignTypeSpec{ name: "sockaddr_storage", kind: .Zeroable },
    ForeignTypeSpec{ name: "timeval", kind: .AnyBitPattern },
    ForeignTypeSpec{ name: "sockaddr_in", kind: .Pod },
    ForeignTypeSpec{ name: "sockaddr_in6", kind: .Pod },
    ForeignTypeSpec{ name: "sockaddr_un", kind: .Pod },
    ForeignTypeSpec{ name: "sigset_t", kind: .Zeroable },
    ForeignTypeSpec{ name: "sysinfo", kind: .Zeroable },
    ForeignTypeSpec{ name: "epoll_event", kind: .Zeroable },
    ForeignTypeSpec{ name: "signalfd_siginfo", kind: .Zeroable },
    ForeignTypeSpec{ name: "statfs", kind: .Zeroable },
    ForeignTypeSpec{ name: "kevent64_s", kind: .Zeroable },
    ForeignTypeSpec{ name: "rusage_info_v4", kind: .Zeroable },
    ForeignTypeSpec{ name: "_umtx_time", kind: .Zeroable },
    ForeignTypeSpec{ name: "kinfo_file", kind: .Zeroable },
    ForeignTypeSpec{ name: "sigaction", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "passwd", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "tm", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "addrinfo", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "kevent", kind: .ZeroableWithPointers },
];

/// Windows Win32 / NT / Winsock2 foreign structs whose all-zero representation is valid.
pub const WINDOWS_FOREIGN_SPECS = [
    ForeignTypeSpec{ name: "FILE_BASIC_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_ALL_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_DISPOSITION_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_DISPOSITION_INFORMATION_EX", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_END_OF_FILE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_ID_FULL_DIR_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_ACCESS_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_MODE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_PIPE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_POSITION_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_STANDARD_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_STAT_BASIC_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_FS_ATTRIBUTE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_FS_DEVICE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_FS_SIZE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILE_FS_VOLUME_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "BY_HANDLE_FILE_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "CONSOLE_SCREEN_BUFFER_INFO", kind: .Zeroable },
    ForeignTypeSpec{ name: "CONTEXT", kind: .Zeroable },
    ForeignTypeSpec{ name: "WIN32_FIND_DATAW", kind: .Zeroable },
    ForeignTypeSpec{ name: "FILETIME", kind: .Zeroable },
    ForeignTypeSpec{ name: "IO_COUNTERS", kind: .Zeroable },
    ForeignTypeSpec{ name: "IO_STATUS_BLOCK", kind: .Zeroable },
    ForeignTypeSpec{ name: "JOBOBJECT_BASIC_LIMIT_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "JOBOBJECT_EXTENDED_LIMIT_INFORMATION", kind: .Zeroable },
    ForeignTypeSpec{ name: "sockaddr_storage", kind: .Zeroable },
    ForeignTypeSpec{ name: "sockaddr_in", kind: .Pod },
    ForeignTypeSpec{ name: "sockaddr_in6", kind: .Pod },
    ForeignTypeSpec{ name: "OBJECT_ATTRIBUTES", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "RTL_RELATIVE_NAME_U", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "UNICODE_STRING", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "SECURITY_ATTRIBUTES", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "OVERLAPPED", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "PROCESS_INFORMATION", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "STARTUPINFOW", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "SYSTEM_INFO", kind: .ZeroableWithPointers },
    ForeignTypeSpec{ name: "addrinfo", kind: .ZeroableWithPointers },
];

/// Returns an all-zero instance of a foreign C ABI struct `T`.
pub fn zeroedForeign(comptime T: type): T {
    return std.mem.zeroes(T);
}

/// Looks up the `ForeignPodKind` for a platform C struct name on the active target OS.
pub fn lookupForeignKind(name: []const u8): ForeignPodKind? {
    if (builtin.os.tag == .windows) {
        for (spec of WINDOWS_FOREIGN_SPECS) {
            if (std.mem.eql(u8, spec.name, name)) return spec.kind;
        }
        return null;
    }
    for (spec of UNIX_FOREIGN_SPECS) {
        if (std.mem.eql(u8, spec.name, name)) return spec.kind;
    }
    return null;
}
