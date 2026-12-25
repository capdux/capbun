// Source: bun-v1.5.0 src/runtime/cli/compile_command/stored_strings.rs | Eco: standalone

//! `bun build --aot-stored-strings <executable>` prints stored strings from compiled images.

pub const CANNOT_BE_READ: u32 = 2;

pub enum StoredStringsForm: u8 {
    Raw = 0,
    Json = 1,
}

@c pub struct RawSlice {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawStoredStrings {
    strings: RawSlice,
    report: RawSlice,
    verdict: u32,
}

pub @c {
    fn Bun__Core__argvLen(): usize;
    fn Bun__Aot__hasCompiler(): bool;
    fn Bun__Sys__File__readFromCwd(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        out_file: *RawSlice!,
        out_err: *RawSlice!,
    ): bool;
    fn Bun__Sys__File__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__Core__Fmt__quote(
        in_ptr: ([*]const u8!)?,
        in_len: usize,
        out_quoted: *RawSlice!,
    );
    fn Bun__Aot__readStoredStrings(
        file_ptr: ([*]const u8!)?,
        file_len: usize,
        form: u8,
        out_result: *RawStoredStrings!,
    );
    fn Bun__Aot__freeStoredStrings(result: *RawStoredStrings!);
    fn Bun__Core__Output__writeAll(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Core__Output__writeErrorAll(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Core__Output__flush();
    fn Bun__Core__Global__exit(code: u32): noreturn;
    fn Bun__CompileCommand__printErrorAndNotes(ptr: ([*]const u8!)?, len: usize);
}

/// RAII wrapper for FFI-allocated byte buffers.
pub struct OwnedBytes {
    raw: RawSlice = RawSlice{ ptr: null, len: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__Sys__File__freeBytes(p, n); }
        }
    }
}

/// RAII wrapper for the stored strings output returned by `read_stored_strings`.
pub struct StoredStrings {
    raw: RawStoredStrings = RawStoredStrings{
        strings: RawSlice{ ptr: null, len: 0 },
        report: RawSlice{ ptr: null, len: 0 },
        verdict: 0,
    },

    ~init() {
        if (_.raw.strings.ptr != null || _.raw.report.ptr != null) {
            let copy = _.raw;
            _.raw.strings = RawSlice{ ptr: null, len: 0 };
            _.raw.report = RawSlice{ ptr: null, len: 0 };
            unsafe { Bun__Aot__freeStoredStrings(&copy); }
        }
    }
}

/// `bun build --aot-stored-strings <executable>` builds nothing. It prints the strings
/// that the compiled images of a finished executable store.
pub fn printStoredStringsAndExit(
    flag: string,
    executable: []const u8,
    form: StoredStringsForm,
): noreturn {
    let msg_buf: [4096]u8 = undefined;

    // `bun build`, then the flag and its value as two words or as one.
    const words = unsafe { Bun__Core__argvLen() };
    const is_alone = words == 4 || (words == 3 && executable.len != 0);
    if (!is_alone) {
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s} takes a finished executable and nothing else: no entry point and no other flag",
            .{ flag },
        ) catch flag;
        refuse(msg);
    }

    if (!unsafe { Bun__Aot__hasCompiler() }) {
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s} needs the compiler, which this Bun does not have",
            .{ flag },
        ) catch flag;
        refuse(msg);
    }

    let file = OwnedBytes{};
    let read_err = OwnedBytes{};
    const ok = unsafe {
        Bun__Sys__File__readFromCwd(
            if (executable.len == 0) null else executable.ptr,
            executable.len,
            &file.raw,
            &read_err.raw,
        )
    };
    if (!ok) {
        let quoted = OwnedBytes{};
        unsafe {
            Bun__Core__Fmt__quote(
                if (executable.len == 0) null else executable.ptr,
                executable.len,
                &quoted.raw,
            );
        }
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}: failed to read {s}: {s}",
            .{ flag, quoted.slice(), read_err.slice() },
        ) catch flag;
        refuse(msg);
    }

    let stored = StoredStrings{};
    unsafe {
        Bun__Aot__readStoredStrings(
            if (file.raw.len == 0) null else file.raw.ptr,
            file.raw.len,
            @intFromEnum(form),
            &stored.raw,
        );
        Bun__Core__Output__writeAll(stored.raw.strings.ptr, stored.raw.strings.len);
        Bun__Core__Output__writeErrorAll(stored.raw.report.ptr, stored.raw.report.len);
        Bun__Core__Output__flush();
        Bun__Core__Global__exit(stored.raw.verdict);
    }
}

fn refuse(message: string): noreturn {
    unsafe {
        Bun__CompileCommand__printErrorAndNotes(
            if (message.len == 0) null else message.ptr,
            message.len,
        );
        Bun__Core__Global__exit(CANNOT_BE_READ);
    }
}
