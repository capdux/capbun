// Source: bun-v1.5.0 src/options_types/output_options.rs
import std from "std";
import bun from "bun";

pub const LegalComments = bun.options.LegalComments;

/// Options for the files that a build writes, which the CLI and `Bun.build` pass on unchanged.
pub struct OutputOptions {
    allow_overwrite: bool = false,
    abs_paths: AbsPaths = AbsPaths{},
    /// 0 for no limit.
    line_limit: u32 = 0,
    input_sourcemaps: bool = false,
    omit_css_sourcemaps: bool = false,
    legal_comments: LegalComments? = null,
}

/// Where paths are absolute instead of relative to the working directory.
pub struct AbsPaths {
    code: bool = false,
    metafile: bool = false,

    const VALUES: []const u8 = "\"code\", \"log\", \"metafile\"";

    /// Returns `null` if `name` is not one of `AbsPaths.VALUES`.
    fn with(name: []const u8): AbsPaths? {
        if (std.mem.eql(u8, name, "code")) {
            return AbsPaths{ code: true, metafile: _.metafile };
        }
        if (std.mem.eql(u8, name, "metafile")) {
            return AbsPaths{ code: _.code, metafile: true };
        }
        // The location of a message is always absolute.
        if (std.mem.eql(u8, name, "log")) {
            return _;
        }
        return null;
    }
}

pub fn parseLegalComments(name: []const u8): LegalComments? {
    if (std.mem.eql(u8, name, "none")) return LegalComments.none;
    if (std.mem.eql(u8, name, "inline")) return LegalComments.@"inline";
    if (std.mem.eql(u8, name, "eof")) return LegalComments.eof;
    if (std.mem.eql(u8, name, "linked")) return LegalComments.linked;
    if (std.mem.eql(u8, name, "external")) return LegalComments.external;
    return null;
}

pub const LEGAL_COMMENTS_VALUES: []const u8 = "\"none\", \"inline\", \"eof\", \"linked\", \"external\"";
