// Source: bun-v1.5.0 src/bun_core/result.rs | Eco: standalone

import builtin from "builtin";

pub fn Result(comptime T: type, comptime E: type): type {
    return union(enum) {
        ok: T,
        err: E,

        pub inline fn asErr(): E? {
            if (_ == .err) return _.err;
            return null;
        }
    };
}

/// Prints an error name after its GNU-coreutils text where it has one:
/// `No such file or directory (ENOENT)`.
pub struct Described {
    name: string;

    fn format(writer: *std.Io.Writer): ! {
        if (text := coreutils_error_map.getByName(_.name)) {
            writer.print("{s} ({s})", [text, _.name])?;
        } else {
            writer.writeAll(_.name)?;
        }
    }
}

struct ErrnoEntry {
    key: string;
    msg: string;
}

const BASE_ENTRIES: [132]ErrnoEntry = [
    ErrnoEntry{ key: "EPERM", msg: "Operation not permitted" },
    ErrnoEntry{ key: "ENOENT", msg: "No such file or directory" },
    ErrnoEntry{ key: "ESRCH", msg: "No such process" },
    ErrnoEntry{ key: "EINTR", msg: "Interrupted system call" },
    ErrnoEntry{ key: "EIO", msg: "Input/output error" },
    ErrnoEntry{ key: "ENXIO", msg: "No such device or address" },
    ErrnoEntry{ key: "E2BIG", msg: "Argument list too long" },
    ErrnoEntry{ key: "ENOEXEC", msg: "Exec format error" },
    ErrnoEntry{ key: "EBADF", msg: "Bad file descriptor" },
    ErrnoEntry{ key: "ECHILD", msg: "No child processes" },
    ErrnoEntry{ key: "EAGAIN", msg: "Resource temporarily unavailable" },
    ErrnoEntry{ key: "ENOMEM", msg: "Cannot allocate memory" },
    ErrnoEntry{ key: "EACCES", msg: "Permission denied" },
    ErrnoEntry{ key: "EFAULT", msg: "Bad address" },
    ErrnoEntry{ key: "ENOTBLK", msg: "Block device required" },
    ErrnoEntry{ key: "EBUSY", msg: "Device or resource busy" },
    ErrnoEntry{ key: "EEXIST", msg: "File exists" },
    ErrnoEntry{ key: "EXDEV", msg: "Invalid cross-device link" },
    ErrnoEntry{ key: "ENODEV", msg: "No such device" },
    ErrnoEntry{ key: "ENOTDIR", msg: "Not a directory" },
    ErrnoEntry{ key: "EISDIR", msg: "Is a directory" },
    ErrnoEntry{ key: "EINVAL", msg: "Invalid argument" },
    ErrnoEntry{ key: "ENFILE", msg: "Too many open files in system" },
    ErrnoEntry{ key: "EMFILE", msg: "Too many open files" },
    ErrnoEntry{ key: "ENOTTY", msg: "Inappropriate ioctl for device" },
    ErrnoEntry{ key: "ETXTBSY", msg: "Text file busy" },
    ErrnoEntry{ key: "EFBIG", msg: "File too large" },
    ErrnoEntry{ key: "ENOSPC", msg: "No space left on device" },
    ErrnoEntry{ key: "ESPIPE", msg: "Illegal seek" },
    ErrnoEntry{ key: "EROFS", msg: "Read-only file system" },
    ErrnoEntry{ key: "EMLINK", msg: "Too many links" },
    ErrnoEntry{ key: "EPIPE", msg: "Broken pipe" },
    ErrnoEntry{ key: "EDOM", msg: "Numerical argument out of domain" },
    ErrnoEntry{ key: "ERANGE", msg: "Numerical result out of range" },
    ErrnoEntry{ key: "EDEADLK", msg: "Resource deadlock avoided" },
    ErrnoEntry{ key: "ENAMETOOLONG", msg: "File name too long" },
    ErrnoEntry{ key: "ENOLCK", msg: "No locks available" },
    ErrnoEntry{ key: "ENOSYS", msg: "Function not implemented" },
    ErrnoEntry{ key: "ENOTEMPTY", msg: "Directory not empty" },
    ErrnoEntry{ key: "ELOOP", msg: "Too many levels of symbolic links" },
    ErrnoEntry{ key: "ENOMSG", msg: "No message of desired type" },
    ErrnoEntry{ key: "EIDRM", msg: "Identifier removed" },
    ErrnoEntry{ key: "ECHRNG", msg: "Channel number out of range" },
    ErrnoEntry{ key: "EL2NSYNC", msg: "Level 2 not synchronized" },
    ErrnoEntry{ key: "EL3HLT", msg: "Level 3 halted" },
    ErrnoEntry{ key: "EL3RST", msg: "Level 3 reset" },
    ErrnoEntry{ key: "ELNRNG", msg: "Link number out of range" },
    ErrnoEntry{ key: "EUNATCH", msg: "Protocol driver not attached" },
    ErrnoEntry{ key: "ENOCSI", msg: "No CSI structure available" },
    ErrnoEntry{ key: "EL2HLT", msg: "Level 2 halted" },
    ErrnoEntry{ key: "EBADE", msg: "Invalid exchange" },
    ErrnoEntry{ key: "EBADR", msg: "Invalid request descriptor" },
    ErrnoEntry{ key: "EXFULL", msg: "Exchange full" },
    ErrnoEntry{ key: "ENOANO", msg: "No anode" },
    ErrnoEntry{ key: "EBADRQC", msg: "Invalid request code" },
    ErrnoEntry{ key: "EBADSLT", msg: "Invalid slot" },
    ErrnoEntry{ key: "EBFONT", msg: "Bad font file format" },
    ErrnoEntry{ key: "ENOSTR", msg: "Device not a stream" },
    ErrnoEntry{ key: "ENODATA", msg: "No data available" },
    ErrnoEntry{ key: "ETIME", msg: "Timer expired" },
    ErrnoEntry{ key: "ENOSR", msg: "Out of streams resources" },
    ErrnoEntry{ key: "ENONET", msg: "Machine is not on the network" },
    ErrnoEntry{ key: "ENOPKG", msg: "Package not installed" },
    ErrnoEntry{ key: "EREMOTE", msg: "Object is remote" },
    ErrnoEntry{ key: "ENOLINK", msg: "Link has been severed" },
    ErrnoEntry{ key: "EADV", msg: "Advertise error" },
    ErrnoEntry{ key: "ESRMNT", msg: "Srmount error" },
    ErrnoEntry{ key: "ECOMM", msg: "Communication error on send" },
    ErrnoEntry{ key: "EPROTO", msg: "Protocol error" },
    ErrnoEntry{ key: "EMULTIHOP", msg: "Multihop attempted" },
    ErrnoEntry{ key: "EDOTDOT", msg: "RFS specific error" },
    ErrnoEntry{ key: "EBADMSG", msg: "Bad message" },
    ErrnoEntry{ key: "EOVERFLOW", msg: "Value too large for defined data type" },
    ErrnoEntry{ key: "ENOTUNIQ", msg: "Name not unique on network" },
    ErrnoEntry{ key: "EBADFD", msg: "File descriptor in bad state" },
    ErrnoEntry{ key: "EREMCHG", msg: "Remote address changed" },
    ErrnoEntry{ key: "ELIBACC", msg: "Can not access a needed shared library" },
    ErrnoEntry{ key: "ELIBBAD", msg: "Accessing a corrupted shared library" },
    ErrnoEntry{ key: "ELIBSCN", msg: ".lib section in a.out corrupted" },
    ErrnoEntry{ key: "ELIBMAX", msg: "Attempting to link in too many shared libraries" },
    ErrnoEntry{ key: "ELIBEXEC", msg: "Cannot exec a shared library directly" },
    ErrnoEntry{ key: "EILSEQ", msg: "Invalid or incomplete multibyte or wide character" },
    ErrnoEntry{ key: "ERESTART", msg: "Interrupted system call should be restarted" },
    ErrnoEntry{ key: "ESTRPIPE", msg: "Streams pipe error" },
    ErrnoEntry{ key: "EUSERS", msg: "Too many users" },
    ErrnoEntry{ key: "ENOTSOCK", msg: "Socket operation on non-socket" },
    ErrnoEntry{ key: "EDESTADDRREQ", msg: "Destination address required" },
    ErrnoEntry{ key: "EMSGSIZE", msg: "Message too long" },
    ErrnoEntry{ key: "EPROTOTYPE", msg: "Protocol wrong type for socket" },
    ErrnoEntry{ key: "ENOPROTOOPT", msg: "Protocol not available" },
    ErrnoEntry{ key: "EPROTONOSUPPORT", msg: "Protocol not supported" },
    ErrnoEntry{ key: "ESOCKTNOSUPPORT", msg: "Socket type not supported" },
    ErrnoEntry{ key: "EOPNOTSUPP", msg: "Operation not supported" },
    ErrnoEntry{ key: "ENOTSUP", msg: "Operation not supported" },
    ErrnoEntry{ key: "EPFNOSUPPORT", msg: "Protocol family not supported" },
    ErrnoEntry{ key: "EAFNOSUPPORT", msg: "Address family not supported by protocol" },
    ErrnoEntry{ key: "EADDRINUSE", msg: "Address already in use" },
    ErrnoEntry{ key: "EADDRNOTAVAIL", msg: "Cannot assign requested address" },
    ErrnoEntry{ key: "ENETDOWN", msg: "Network is down" },
    ErrnoEntry{ key: "ENETUNREACH", msg: "Network is unreachable" },
    ErrnoEntry{ key: "ENETRESET", msg: "Network dropped connection on reset" },
    ErrnoEntry{ key: "ECONNABORTED", msg: "Software caused connection abort" },
    ErrnoEntry{ key: "ECONNRESET", msg: "Connection reset by peer" },
    ErrnoEntry{ key: "ENOBUFS", msg: "No buffer space available" },
    ErrnoEntry{ key: "EISCONN", msg: "Transport endpoint is already connected" },
    ErrnoEntry{ key: "ENOTCONN", msg: "Transport endpoint is not connected" },
    ErrnoEntry{ key: "ESHUTDOWN", msg: "Cannot send after transport endpoint shutdown" },
    ErrnoEntry{ key: "ETOOMANYREFS", msg: "Too many references: cannot splice" },
    ErrnoEntry{ key: "ETIMEDOUT", msg: "Connection timed out" },
    ErrnoEntry{ key: "ECONNREFUSED", msg: "Connection refused" },
    ErrnoEntry{ key: "EHOSTDOWN", msg: "Host is down" },
    ErrnoEntry{ key: "EHOSTUNREACH", msg: "No route to host" },
    ErrnoEntry{ key: "EALREADY", msg: "Operation already in progress" },
    ErrnoEntry{ key: "EINPROGRESS", msg: "Operation now in progress" },
    ErrnoEntry{ key: "ESTALE", msg: "Stale file handle" },
    ErrnoEntry{ key: "EUCLEAN", msg: "Structure needs cleaning" },
    ErrnoEntry{ key: "ENOTNAM", msg: "Not a XENIX named type file" },
    ErrnoEntry{ key: "ENAVAIL", msg: "No XENIX semaphores available" },
    ErrnoEntry{ key: "EISNAM", msg: "Is a named type file" },
    ErrnoEntry{ key: "EREMOTEIO", msg: "Remote I/O error" },
    ErrnoEntry{ key: "EDQUOT", msg: "Disk quota exceeded" },
    ErrnoEntry{ key: "ENOMEDIUM", msg: "No medium found" },
    ErrnoEntry{ key: "EMEDIUMTYPE", msg: "Wrong medium type" },
    ErrnoEntry{ key: "ECANCELED", msg: "Operation canceled" },
    ErrnoEntry{ key: "ENOKEY", msg: "Required key not available" },
    ErrnoEntry{ key: "EKEYEXPIRED", msg: "Key has expired" },
    ErrnoEntry{ key: "EKEYREVOKED", msg: "Key has been revoked" },
    ErrnoEntry{ key: "EKEYREJECTED", msg: "Key was rejected by service" },
    ErrnoEntry{ key: "EOWNERDEAD", msg: "Owner died" },
    ErrnoEntry{ key: "ENOTRECOVERABLE", msg: "State not recoverable" },
    ErrnoEntry{ key: "ERFKILL", msg: "Operation not possible due to RF-kill" },
    ErrnoEntry{ key: "EHWPOISON", msg: "Memory page has hardware error" },
];

const MACOS_DELTA: [50]ErrnoEntry = [
    ErrnoEntry{ key: "EADDRNOTAVAIL", msg: "Can't assign requested address" },
    ErrnoEntry{ key: "EAFNOSUPPORT", msg: "Address family not supported by protocol family" },
    ErrnoEntry{ key: "EAGAIN", msg: "non-blocking and interrupt i/o. Resource temporarily unavailable" },
    ErrnoEntry{ key: "EAUTH", msg: "Authentication error" },
    ErrnoEntry{ key: "EBADARCH", msg: "Bad CPU type in executable" },
    ErrnoEntry{ key: "EBADEXEC", msg: "Program loading errors. Bad executable" },
    ErrnoEntry{ key: "EBADMACHO", msg: "Malformed Macho file" },
    ErrnoEntry{ key: "EBADRPC", msg: "RPC struct is bad" },
    ErrnoEntry{ key: "EBUSY", msg: "Device / Resource busy" },
    ErrnoEntry{ key: "EDEVERR", msg: "Device error, for example paper out" },
    ErrnoEntry{ key: "EDOM", msg: "math software. Numerical argument out of domain" },
    ErrnoEntry{ key: "EDQUOT", msg: "Disc quota exceeded" },
    ErrnoEntry{ key: "EEXIST", msg: "File or folder exists" },
    ErrnoEntry{ key: "EFTYPE", msg: "Inappropriate file type or format" },
    ErrnoEntry{ key: "EILSEQ", msg: "Illegal byte sequence" },
    ErrnoEntry{ key: "EISCONN", msg: "Socket is already connected" },
    ErrnoEntry{ key: "EMULTIHOP", msg: "Reserved" },
    ErrnoEntry{ key: "ENEEDAUTH", msg: "Need authenticator" },
    ErrnoEntry{ key: "ENETDOWN", msg: "ipc/network software - operational errors Network is down" },
    ErrnoEntry{ key: "ENOATTR", msg: "Attribute not found" },
    ErrnoEntry{ key: "ENODATA", msg: "No message available on STREAM" },
    ErrnoEntry{ key: "ENODEV", msg: "Operation not supported by device" },
    ErrnoEntry{ key: "ENOLINK", msg: "Reserved" },
    ErrnoEntry{ key: "ENOMEM", msg: "Out of memory" },
    ErrnoEntry{ key: "ENOPOLICY", msg: "No such policy registered" },
    ErrnoEntry{ key: "ENOSR", msg: "No STREAM resources" },
    ErrnoEntry{ key: "ENOSTR", msg: "Not a STREAM" },
    ErrnoEntry{ key: "ENOTCONN", msg: "Socket is not connected" },
    ErrnoEntry{ key: "ENOTSOCK", msg: "ipc/network software - argument errors. Socket operation on non-socket" },
    ErrnoEntry{ key: "ENOTSUP", msg: "Operation not supported" },
    ErrnoEntry{ key: "ENXIO", msg: "Device not configured" },
    ErrnoEntry{ key: "EOVERFLOW", msg: "Value too large to be stored in data type" },
    ErrnoEntry{ key: "EOWNERDEAD", msg: "Previous owner died" },
    ErrnoEntry{ key: "EPROCLIM", msg: "quotas & mush. Too many processes" },
    ErrnoEntry{ key: "EPROCUNAVAIL", msg: "Bad procedure for program" },
    ErrnoEntry{ key: "EPROGMISMATCH", msg: "Program version wrong" },
    ErrnoEntry{ key: "EPROGUNAVAIL", msg: "RPC prog. not avail" },
    ErrnoEntry{ key: "EPWROFF", msg: "Intelligent device errors. Device power is off" },
    ErrnoEntry{ key: "EQFULL", msg: "Interface output queue is full" },
    ErrnoEntry{ key: "ERANGE", msg: "Result too large" },
    ErrnoEntry{ key: "EREMOTE", msg: "Too many levels of remote in path" },
    ErrnoEntry{ key: "ERPCMISMATCH", msg: "RPC version wrong" },
    ErrnoEntry{ key: "ESHLIBVERS", msg: "Shared library version mismatch" },
    ErrnoEntry{ key: "ESHUTDOWN", msg: "Can't send after socket shutdown" },
    ErrnoEntry{ key: "ESTALE", msg: "Network File System. Stale NFS file handle" },
    ErrnoEntry{ key: "ETIME", msg: "STREAM ioctl timeout" },
    ErrnoEntry{ key: "ETIMEDOUT", msg: "Operation timed out" },
    ErrnoEntry{ key: "ETOOMANYREFS", msg: "Too many references: can't splice" },
    ErrnoEntry{ key: "EWOULDBLOCK", msg: "Operation would block" },
    ErrnoEntry{ key: "EXDEV", msg: "Cross-device link" },
];

const FREEBSD_DELTA: [32]ErrnoEntry = [
    ErrnoEntry{ key: "EADDRNOTAVAIL", msg: "Can't assign requested address" },
    ErrnoEntry{ key: "EAFNOSUPPORT", msg: "Address family not supported by protocol family" },
    ErrnoEntry{ key: "EAUTH", msg: "Authentication error" },
    ErrnoEntry{ key: "EBADRPC", msg: "RPC struct is bad" },
    ErrnoEntry{ key: "EBUSY", msg: "Device busy" },
    ErrnoEntry{ key: "ECAPMODE", msg: "Not permitted in capability mode" },
    ErrnoEntry{ key: "EDOOFUS", msg: "Programming error" },
    ErrnoEntry{ key: "EDQUOT", msg: "Disc quota exceeded" },
    ErrnoEntry{ key: "EFTYPE", msg: "Inappropriate file type or format" },
    ErrnoEntry{ key: "EILSEQ", msg: "Illegal byte sequence" },
    ErrnoEntry{ key: "EINTEGRITY", msg: "Integrity check failed" },
    ErrnoEntry{ key: "EISCONN", msg: "Socket is already connected" },
    ErrnoEntry{ key: "ENEEDAUTH", msg: "Need authenticator" },
    ErrnoEntry{ key: "ENOATTR", msg: "Attribute not found" },
    ErrnoEntry{ key: "ENODEV", msg: "Operation not supported by device" },
    ErrnoEntry{ key: "ENOTCAPABLE", msg: "Capabilities insufficient" },
    ErrnoEntry{ key: "ENOTCONN", msg: "Socket is not connected" },
    ErrnoEntry{ key: "ENXIO", msg: "Device not configured" },
    ErrnoEntry{ key: "EOVERFLOW", msg: "Value too large to be stored in data type" },
    ErrnoEntry{ key: "EOWNERDEAD", msg: "Previous owner died" },
    ErrnoEntry{ key: "EPROCLIM", msg: "Too many processes" },
    ErrnoEntry{ key: "EPROCUNAVAIL", msg: "Bad procedure for program" },
    ErrnoEntry{ key: "EPROGMISMATCH", msg: "Program version wrong" },
    ErrnoEntry{ key: "EPROGUNAVAIL", msg: "RPC prog. not avail" },
    ErrnoEntry{ key: "ERANGE", msg: "Result too large" },
    ErrnoEntry{ key: "EREMOTE", msg: "Too many levels of remote in path" },
    ErrnoEntry{ key: "ERPCMISMATCH", msg: "RPC version wrong" },
    ErrnoEntry{ key: "ESHUTDOWN", msg: "Can't send after socket shutdown" },
    ErrnoEntry{ key: "ESTALE", msg: "Stale NFS file handle" },
    ErrnoEntry{ key: "ETIMEDOUT", msg: "Operation timed out" },
    ErrnoEntry{ key: "ETOOMANYREFS", msg: "Too many references: can't splice" },
    ErrnoEntry{ key: "EXDEV", msg: "Cross-device link" },
];

fn lookupErrnoEntries(entries: []const ErrnoEntry, name: string): string? {
    for (entry of entries) {
        if (std.mem.eql(u8, entry.key, name)) {
            return entry.msg;
        }
    }
    return null;
}

/// GNU-coreutils-style errno description lookup table (BASE + macOS/FreeBSD DELTA).
pub static struct coreutils_error_map {
    pub static fn getByName(name: string): string? {
        if (comptime builtin.os.tag == .macos) {
            if (s := lookupErrnoEntries(&MACOS_DELTA, name)) return s;
        } else if (comptime builtin.os.tag == .freebsd) {
            if (s := lookupErrnoEntries(&FREEBSD_DELTA, name)) return s;
        }
        return lookupErrnoEntries(&BASE_ENTRIES, name);
    }

    pub static fn described(name: string): Described {
        return Described{ name: name };
    }
}
