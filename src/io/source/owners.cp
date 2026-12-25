// Source: bun-v1.5.0 src/io/source/owners.rs
//! The receivers of a source's read and write events.
import bun from "bun";
import owner_mod from "../owner.zig";

const Owner = owner_mod.Owner;
const IoEvent = owner_mod.IoEvent;
const WindowsIoEvent = owner_mod.WindowsIoEvent;
const WindowsWriteEvent = owner_mod.WindowsWriteEvent;

@c {
    fn __bun_run_io(owner: Owner, event: IoEvent);
}

/// Registration handle that detaches `Owners` from IOCP exit notifications on drop.
pub struct ExitRegistration {
    port: *!?,
    active: bool,

    static fn init(port: *!?): ExitRegistration { return ExitRegistration{ port: port, active: port != null }; }
    ~init() { _.active = false; _.port = null; }
}

/// The receivers of a source's read and write events.
pub struct Owners {
    reader: Owner,
    writer: Owner,
    registration: ExitRegistration,

    static fn init(port: *!?): Owners {
        return Owners{
            reader: Owner.initNull(),
            writer: Owner.initNull(),
            registration: ExitRegistration.init(port),
        };
    }

    /// SAFETY: `owner` stays valid for `__bun_run_io` until it is replaced or `_` is dropped.
    fn setReader(*_, owner: Owner) { _.reader = owner; }

    /// SAFETY: see `setReader`.
    fn setWriter(*_, owner: Owner) { _.writer = owner; }

    fn clearReader(*_) { _.reader = Owner.initNull(); }
    fn clearWriter(*_) { _.writer = Owner.initNull(); }

    fn reportRead(move _, bytes_read: usize) {
        if (comptime bun.Environment.isWindows) reportEvent(_.reader, WindowsIoEvent{ read: bytes_read });
    }

    fn reportWrite(move _, event: WindowsWriteEvent) {
        if (comptime bun.Environment.isWindows) reportEvent(_.writer, WindowsIoEvent{ write: event });
    }

    /// Dispatches VM teardown to both reader and writer on exit.
    fn stop(move _) {
        if (comptime bun.Environment.isWindows) {
            reportEvent(_.reader, WindowsIoEvent{ read: 0 });
            reportEvent(_.writer, WindowsIoEvent{ write: WindowsWriteEvent{ vm_teardown: {} } });
        }
    }

    ~init() {
        _.reader = Owner.initNull();
        _.writer = Owner.initNull();
    }
}

fn reportEvent(owner: Owner, event: IoEvent) {
    if (!owner.isNull()) {
        // SAFETY: a non-null owner was stored by `setReader` or `setWriter`, whose callers keep it valid.
        unsafe { __bun_run_io(owner, event); }
    }
}
