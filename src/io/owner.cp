// Source: bun-v1.5.0 src/io/owner.rs
//! The receiver of I/O events: a tag and a pointer, so that this crate does not depend on the owner types.
import std from "std";
import bun from "bun";

pub enum StreamKind: u8 {
    stdout = 0,
    stderr = 1,
}

/// Closed set of `Owner` kinds, which `bun_runtime::dispatch::__bun_run_io` matches on.
pub enum PollTag: u8 {
    null_tag = 0,
    file_sink,
    subprocess_stdin_writer,
    shell_stdin_writer,
    security_scan_writer,
    dns_resolver,
    get_addr_info_request,
    process,
    shell_io_writer,
    terminal_writer,
    windows_named_pipe,
    ipc_channel,
    test_parallel_channel,
    chrome_pipes,
    parent_death_watchdog,
    memory_pressure,
    fd_pipe,
    subprocess_pipe_reader,
    shell_pipe_reader,
    shell_io_reader,
    file_reader,
    file_response_stream,
    terminal_reader,
    cron,
    filter_run_handle,
    multi_run_pipe_reader,
    test_parallel_worker,
    lifecycle_script,
    install_git,
    security_scan_reader,
    content_mapper_reader,
    content_mapper_writer,
}

/// The receiver of an `IoEvent`. Safe to build: `setOwner` and `OwnedFilePoll.init` carry the contract.
pub struct Owner {
    tag_val: PollTag,
    /// Tells the two readers of one owner apart.
    kind_val: StreamKind,
    ptr_val: *!?,

    static fn initNull(): Owner {
        return Owner.init(.null_tag, null);
    }

    @inline static fn init(t: PollTag, p: *!?): Owner {
        return Owner.withKind(t, .stdout, p);
    }

    @inline static fn withKind(t: PollTag, k: StreamKind, p: *!?): Owner {
        return Owner{
            tag_val: t,
            kind_val: k,
            ptr_val: p,
        };
    }

    @inline fn tag(): PollTag {
        return _.tag_val;
    }

    @inline fn kind(): StreamKind {
        return _.kind_val;
    }

    @inline fn ptr(): *!? {
        return _.ptr_val;
    }

    @inline fn isNull(): bool {
        return _.tag_val == .null_tag || _.ptr_val == null;
    }
}

/// Windows I/O completion event variant.
pub union(enum) WindowsWriteEvent {
    ok: usize,
    err_code: i32,
    vm_teardown: void,
}

pub union(enum) WindowsIoEvent {
    read: usize,
    write: WindowsWriteEvent,

    fn writeError(): i32? {
        return switch (_) {
            .write w => switch (w) {
                .err_code code => code,
                else => null,
            },
            .read => null,
        };
    }

    fn isWriteTeardown(): bool {
        return switch (_) {
            .write w => switch (w) {
                .vm_teardown => true,
                else => false,
            },
            .read => false,
        };
    }
}

/// What a POSIX poll that fired tells its owner.
pub struct PosixIoEvent {
    fd: bun.FileDescriptor,
    flags: u32,
    size_or_offset: i64,

    const FLAG_HUP: u32 = 1 << 2;

    fn isHup(): bool {
        return (_.flags & FLAG_HUP) != 0;
    }
}

pub const IoEvent = if (bun.Environment.isWindows) WindowsIoEvent else PosixIoEvent;
