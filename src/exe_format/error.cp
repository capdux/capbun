// Source: bun-v1.5.0 src/exe_format/error.rs | Eco: standalone

/// Error category tag for executable format operations.
pub err ExeFormatErr { Io, Macho, Image, Pe }

/// Structured error unifying I/O, Mach-O, generic image, and PE failures.
pub union(enum) ExeFormatError {
    Io: []const u8,
    Macho: []const u8,
    Image: []const u8,
    Pe: []const u8,

    static fn fromIo(msg: []const u8): ExeFormatError { return ExeFormatError{ Io: msg }; }
    static fn fromMacho(err_name: []const u8): ExeFormatError { return ExeFormatError{ Macho: err_name }; }
    static fn fromImage(err_name: []const u8): ExeFormatError { return ExeFormatError{ Image: err_name }; }
    static fn fromPe(err_name: []const u8): ExeFormatError { return ExeFormatError{ Pe: err_name }; }

    fn errName(): []const u8 {
        return switch (_) {
            .Io => "Io",
            .Macho m => m,
            .Image img => img,
            .Pe p => p,
        };
    }

    fn errNameBytes(): []const u8 { return _.errName(); }

    fn toErr(): ExeFormatErr {
        return switch (_) {
            .Io => error.Io,
            .Macho => error.Macho,
            .Image => error.Image,
            .Pe => error.Pe,
        };
    }
}
