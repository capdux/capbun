// Source: bun-v1.5.0 src/sys/windows/pseudo_console.rs | Eco: decouple
//! ConPTY.

pub type BOOL = i32;
pub type DWORD = u32;
pub type HRESULT = i32;
pub type HANDLE = *!?;
pub type HPCON = *!?;

@c pub struct COORD {
    x: i16 = 0,
    y: i16 = 0,
}

/// What an `HPCON` points to: "part of an ABI shared with the rest of the operating system" (microsoft/terminal, `winconpty.h`).
@c struct Handles {
    signal: HANDLE = null,
    reference: HANDLE = null,
    process: HANDLE = null,
}

@c {
    fn CreatePseudoConsole(size: COORD, hInput: HANDLE, hOutput: HANDLE, dwFlags: DWORD, phPC: *HPCON!): HRESULT;
    fn ResizePseudoConsole(hPC: HPCON, size: COORD): HRESULT;
    fn ClosePseudoConsole(hPC: HPCON);
    fn CloseHandle(hObject: HANDLE): BOOL;
}

pub fn invalidHandleValue(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) };
}

fn isValidHandle(h: HANDLE): bool {
    return h != null && h != invalidHandleValue();
}

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
pub struct OwnedHandle {
    raw: HANDLE = null,

    static fn fromRaw(handle: HANDLE): OwnedHandle {
        return OwnedHandle{ raw: handle };
    }

    fn asRaw(): HANDLE {
        return _.raw;
    }

    fn intoRaw(*_): HANDLE {
        const h = _.raw;
        _.raw = null;
        return h;
    }

    ~init() {
        if (isValidHandle(_.raw)) {
            * = unsafe { CloseHandle(_.raw) };
        }
        _.raw = null;
    }
}

/// RAII owner for a Windows ConPTY (`HPCON`).
/// `~init()` deterministically closes the pseudo-console; call `detach()` to keep it open across drop if needed.
pub struct PseudoConsole {
    handle: HPCON = null,

    /// Creates a new pseudo-console; duplicates both handles.
    static fn create(size: COORD, input: OwnedHandle, output: OwnedHandle): PseudoConsole? {
        return PseudoConsole.createFromRaw(size, input.asRaw(), output.asRaw());
    }

    /// Creates a new pseudo-console from raw Win32 handles; duplicates both handles.
    static fn createFromRaw(size: COORD, input: HANDLE, output: HANDLE): PseudoConsole? {
        let console: HPCON = null;
        const result = unsafe { CreatePseudoConsole(size, input, output, 0, &console) };
        if (result >= 0 && console != null) {
            return PseudoConsole{ handle: console };
        }
        return null;
    }

    fn asRaw(): HPCON {
        return _.handle;
    }

    fn resize(size: COORD): HRESULT {
        // SAFETY: `_.handle` is open.
        return unsafe { ResizePseudoConsole(_.handle, size) };
    }

    /// `ReleasePseudoConsole`, which kernel32 has only since Windows 11 24H2.
    fn release(*_) {
        if (_.handle == null) return;
        // SAFETY: it is open, exclusive access via `*_`, and `ClosePseudoConsole` skips a null handle.
        unsafe {
            const handles: *Handles! = @ptrCast(@alignCast(_.handle.?));
            const reference = handles.reference;
            if (isValidHandle(reference)) {
                * = CloseHandle(reference);
                handles.reference = null;
            }
        }
    }

    /// Transfers raw `HPCON` out without calling `ClosePseudoConsole` (which may block before Win11 24H2).
    fn detach(*_): HPCON {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    /// Before Windows 11 24H2 it returns when the output has been read.
    fn close(*_) {
        if (_.handle != null) {
            // SAFETY: it is open, and `_.handle` is cleared afterwards.
            unsafe { ClosePseudoConsole(_.handle); }
            _.handle = null;
        }
    }

    ~init() {
        if (_.handle != null) {
            unsafe { ClosePseudoConsole(_.handle); }
            _.handle = null;
        }
    }
}
