// Source: bun-v1.5.0 src/resolver/esm_failure.rs | Eco: decouple

pub enum EsmStatus: u8 {
    InvalidModuleSpecifier, InvalidPackageTarget, InvalidPackageConfiguration,
    Undefined, Null, PackagePathNotExported, PackagePathDisabled,
    PackageImportNotDefined, UndefinedNoConditionsMatch, UnsupportedDirectoryImport,
    Exact, ExactEndsWithStar, Inexact, PackageResolve, ModuleNotFound,
}

/// RAII owned UTF-8 byte buffer for diagnostic notes and keys.
pub struct OwnedNote {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn empty(): OwnedNote { return OwnedNote{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(s: []const u8): OwnedNote {
        let out = OwnedNote.empty();
        out.appendSlice(s);
        return move out;
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        const needed = _.len_val + s.len;
        if (needed > _.cap) {
            let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
            while (new_cap < needed) { new_cap *= 2; }
            unsafe {
                let mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { @memcpy(p[_.len_val.._.len_val + s.len], s); } _.len_val += s.len; }
    }
    fn appendQuoted(*_, s: []const u8) {
        _.appendSlice("\"");
        _.appendSlice(s);
        _.appendSlice("\"");
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct EsmFailure {
    status: EsmStatus,
    resolution_path: []const u8,
    package_json_path: []const u8,
    /// What was looked up: "./x" in "exports" or "#x" in "imports".
    key: OwnedNote,

    fn getStatus(): EsmStatus { return _.status; }
    ~init() { _.key.~init(); }
}

/// Formats the diagnostic note explaining why "exports" or "imports" led to no file.
pub fn explainEsmFailure(failure: EsmFailure, active_conditions: []const []const u8): OwnedNote {
    let note = OwnedNote.empty();
    let target = OwnedNote.empty();
    if (failure.resolution_path.len > 0 && failure.resolution_path[0] == '/' && failure.status != .InvalidPackageTarget) {
        target.appendSlice(".");
    }
    target.appendSlice(failure.resolution_path);

    switch (failure.status) {
        .InvalidModuleSpecifier => {
            note.appendSlice("The path "); note.appendQuoted(failure.key.slice());
            note.appendSlice(" is invalid for "); note.appendQuoted(failure.package_json_path);
        },
        .InvalidPackageTarget => {
            if (target.slice().len > 0) {
                note.appendSlice("The package target "); note.appendQuoted(target.slice());
                note.appendSlice(" in "); note.appendQuoted(failure.package_json_path); note.appendSlice(" is invalid");
            } else {
                note.appendSlice("The package configuration in "); note.appendQuoted(failure.package_json_path);
                note.appendSlice(" has an invalid value");
            }
        },
        .InvalidPackageConfiguration => {
            note.appendSlice("The package configuration in "); note.appendQuoted(failure.package_json_path);
            note.appendSlice(" has an invalid value");
        },
        .Undefined, .Null, .PackagePathNotExported, .PackagePathDisabled => {
            note.appendSlice("The path "); note.appendQuoted(failure.key.slice());
            note.appendSlice(" is not exported by "); note.appendQuoted(failure.package_json_path);
        },
        .PackageImportNotDefined => {
            note.appendSlice("The package import "); note.appendQuoted(failure.key.slice());
            note.appendSlice(" is not defined in the \"imports\" map of "); note.appendQuoted(failure.package_json_path);
        },
        .UndefinedNoConditionsMatch => {
            note.appendSlice("None of the conditions for "); note.appendQuoted(failure.key.slice());
            note.appendSlice(" in "); note.appendQuoted(failure.package_json_path);
            note.appendSlice(" match the active conditions (");
            let idx: usize = 0;
            for (cond of active_conditions) {
                if (idx > 0) note.appendSlice(", ");
                note.appendQuoted(cond);
                idx += 1;
            }
            note.appendSlice(")");
        },
        .UnsupportedDirectoryImport => {
            note.appendSlice("Importing the directory "); note.appendQuoted(target.slice());
            note.appendSlice(" is forbidden by "); note.appendQuoted(failure.package_json_path);
        },
        .Exact, .ExactEndsWithStar, .Inexact, .PackageResolve, .ModuleNotFound => {
            note.appendSlice("The module "); note.appendQuoted(target.slice());
            note.appendSlice(" that "); note.appendQuoted(failure.package_json_path);
            note.appendSlice(" names was not found on the file system");
        },
    }
    return move note;
}
