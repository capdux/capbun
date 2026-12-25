// Source: bun-v1.5.0 src/runtime/cli/compile_command/failure.rs | Eco: standalone

//! Human-readable error and note formatting for `CompileFailure`.

pub type CompileTargetHandle = *!?;
pub type TrimErrorHandle = *!?;
pub type GraphErrorHandle = *!?;

pub enum RequestOrigin: u8 {
    CompileCommand = 0,
    BuildFlag = 1,
    BuildApi = 2,

    fn subject(): string {
        return switch (_) {
            .CompileCommand => "bun build --compile",
            .BuildFlag => "bun build --compile",
            .BuildApi => "Bun.build({ compile })",
        };
    }
}

pub enum IdentityError: u8 {
    NoBuildId = 0,
    UnrecognizedExecutable = 1,
    Malformed = 2,
}

@c pub struct RawBuf {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

pub @c {
    fn Bun__Failure__alloc(cap: usize): ([*]u8!)?;
    fn Bun__Failure__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Failure__free(ptr: ([*]u8!)?, cap: usize);

    fn Bun__Failure__writeTarget(target: CompileTargetHandle, out: *RawBuf!);
    fn Bun__Failure__writeQuoted(bytes_ptr: ([*]const u8!)?, bytes_len: usize, out: *RawBuf!);
    fn Bun__Failure__writeTrimError(trim_err: TrimErrorHandle, out: *RawBuf!);
    fn Bun__Failure__writeGraphErrorName(graph_err: GraphErrorHandle, out: *RawBuf!);
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuffer {
    raw: RawBuf = RawBuf{ ptr: null, len: 0, cap: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        const needed = _.raw.len + bytes.len;
        if (needed > _.raw.cap) {
            let new_cap: usize = if (_.raw.cap == 0) 128 else _.raw.cap * 2;
            while (new_cap < needed) {
                new_cap = new_cap * 2;
            }
            const next_ptr = if (_.raw.ptr == null)
                unsafe { Bun__Failure__alloc(new_cap) }
            else
                unsafe { Bun__Failure__realloc(_.raw.ptr, _.raw.cap, new_cap) };
            if (next_ptr == null) return;
            _.raw.ptr = next_ptr;
            _.raw.cap = new_cap;
        }
        if (p := _.raw.ptr) {
            unsafe { @memcpy(p[_.raw.len..needed], bytes); }
            _.raw.len = needed;
        }
    }

    fn appendQuoted(*_, bytes: []const u8) {
        unsafe {
            Bun__Failure__writeQuoted(
                if (bytes.len == 0) null else bytes.ptr,
                bytes.len,
                &_.raw,
            );
        }
    }

    ~init() {
        if (p := _.raw.ptr) {
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__Failure__free(p, c); }
        }
    }
}

pub struct AssetUnreadable {
    asset: []const u8,
    error_msg: string,
}

pub struct AssetCollides {
    asset: []const u8,
    path: []const u8,
}

pub union(enum) AssetError {
    working_directory_unreadable: string,
    unreadable: AssetUnreadable,
    embeds_at_entry_point: []const u8,
    collides: AssetCollides,
    not_collected: string,
}

pub struct TemplateDiffersPayload {
    path: []const u8,
    difference: []const u8,
}

pub struct FileNotWrittenPayload {
    path: []const u8,
    error_msg: string,
}

pub union(enum) CompileFailure {
    no_compiler: void,
    no_identity: IdentityError,
    cross_compilation: void,
    template_unreadable: string,
    template_is_not_bun: []const u8,
    template_differs: TemplateDiffersPayload,
    build: void,
    assets: AssetError,
    trim: TrimErrorHandle,
    executable: []const u8,
    graph: GraphErrorHandle,
    overwrites_entry_point: []const u8,
    overwrites_source: []const u8,
    file_not_written: FileNotWrittenPayload,
    source_changed: []const u8,

    /// Lines without `error: `. The first is the error, a line that starts with `note: ` is a note.
    fn writeMessage(
        request_origin: RequestOrigin,
        target: CompileTargetHandle,
        out: *ByteBuffer,
    ) {
        switch (_) {
            .no_compiler => writeUnavailable(request_origin, out),
            .no_identity id_err => {
                writeUnavailable(request_origin, out);
                const reason: string = switch (id_err) {
                    .NoBuildId => ": it was linked without a build id",
                    .UnrecognizedExecutable, .Malformed => ": its build id could not be read",
                };
                out.appendSlice(reason);
            },
            .cross_compilation => {
                out.appendSlice(request_origin.subject());
                out.appendSlice(" can't cross-compile. It only builds for the platform it runs on");
                if (request_origin == .CompileCommand) {
                    out.appendSlice("\nnote: run this on the target platform, or pass --no-aot to bundle your code with the Bun runtime instead, like bun build --compile");
                }
            },
            .template_unreadable err_msg => {
                out.appendSlice("failed to read executable for '");
                unsafe { Bun__Failure__writeTarget(target, &out.raw); }
                out.appendSlice("': ");
                out.appendSlice(err_msg);
            },
            .template_is_not_bun path => {
                out.appendSlice(path);
                out.appendSlice(" can't run code compiled by this Bun. It isn't a Bun executable, or it's a different version. Use the same version of Bun, built for this platform");
            },
            .template_differs payload => {
                out.appendSlice(payload.path);
                out.appendSlice(" can't run code compiled by this Bun: ");
                out.appendSlice(payload.difference);
                out.appendSlice("\nnote: use a Bun built from the same sources with the same configuration");
            },
            .build => {},
            .assets asset_err => writeAssetError(asset_err, out),
            .trim trim_err => {
                unsafe { Bun__Failure__writeTrimError(trim_err, &out.raw); }
            },
            .executable exe_err => out.appendSlice(exe_err),
            .graph graph_err => {
                out.appendSlice("failed to create executable: ");
                unsafe { Bun__Failure__writeGraphErrorName(graph_err, &out.raw); }
            },
            .overwrites_entry_point outfile => {
                writeOverwrite(request_origin, outfile, "an entry point", out);
            },
            .overwrites_source outfile => {
                writeOverwrite(request_origin, outfile, "part of the program", out);
            },
            .file_not_written payload => {
                out.appendSlice("failed to write ");
                out.appendSlice(payload.path);
                out.appendSlice(": ");
                out.appendSlice(payload.error_msg);
            },
            .source_changed path => {
                out.appendSlice(path);
                out.appendSlice(" changed while the build was running, so a source map would show code that the executable doesn't run\nnote: run the build again");
            },
        }
    }
}

fn writeAssetError(asset_err: AssetError, out: *ByteBuffer) {
    switch (asset_err) {
        .working_directory_unreadable err_msg => {
            out.appendSlice("failed to read the working directory: ");
            out.appendSlice(err_msg);
        },
        .unreadable payload => {
            out.appendSlice("failed to read asset ");
            out.appendQuoted(payload.asset);
            out.appendSlice(": ");
            out.appendSlice(payload.error_msg);
        },
        .embeds_at_entry_point asset => {
            out.appendSlice("asset ");
            out.appendQuoted(asset);
            out.appendSlice(" would embed at the same path as the entry point; use a different outfile");
        },
        .collides payload => {
            out.appendSlice("asset ");
            out.appendQuoted(payload.asset);
            out.appendSlice(" collides with another embedded file at ");
            out.appendQuoted(payload.path);
        },
        .not_collected text => out.appendSlice(text),
    }
}

fn writeOverwrite(origin: RequestOrigin, outfile: []const u8, role: []const u8, out: *ByteBuffer) {
    const option: string = switch (origin) {
        .CompileCommand, .BuildFlag => "--outfile",
        .BuildApi => "compile.outfile",
    };
    out.appendSlice("the executable would overwrite ");
    out.appendSlice(outfile);
    out.appendSlice(", which is ");
    out.appendSlice(role);
    out.appendSlice(". Choose another path with ");
    out.appendSlice(option);
}

fn writeUnavailable(origin: RequestOrigin, out: *ByteBuffer) {
    const subject: string = switch (origin) {
        .CompileCommand => "ahead-of-time compilation",
        .BuildFlag, .BuildApi => origin.subject(),
    };
    out.appendSlice(subject);
    out.appendSlice(" isn't available in this build of Bun");
}
