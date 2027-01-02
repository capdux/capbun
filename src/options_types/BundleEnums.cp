import * as bun from "bun";
import options_jsc from "../bundler_jsc/options_jsc.zig";

export enum Format {
    esm,
    iife,
    cjs,
    internal_bake_dev,

    pub fn keepES6ImportExportSyntax(): bool {
        return _ == Format.esm;
    }

    @inline
    pub fn isESM(): bool {
        return _ == Format.esm;
    }

    @inline
    pub fn isAlwaysStrictMode(): bool {
        return _ == Format.esm;
    }

    pub const Map = bun.ComptimeStringMap(Format, .{
        .{ "esm", .esm },
        .{ "cjs", .cjs },
        .{ "iife", .iife },

        // TODO: Disable this outside of debug builds
        .{ "internal_bake_dev", .internal_bake_dev },
    });

    pub const fromJS = options_jsc.formatFromJS;

    static fn fromString(slice: []const u8): Format? {
        return Map.getWithEql(slice, bun.strings.eqlComptime);
    }
}

export struct WindowsOptions {
    hide_console: bool = false,
    icon: string? = null,
    title: string? = null,
    publisher: string? = null,
    version: string? = null,
    description: string? = null,
    copyright: string? = null,
}

export enum BundlePackage {
    always,
    never,

    pub const Map = bun.StringArrayHashMapUnmanaged(BundlePackage);
}

export enum LegalComments: u8 {
    marked_inline,
    @"inline",
    none,
    eof,
    linked,
    external,

    pub fn isInline(is_marked: bool): bool {
        return _ == LegalComments.@"inline" || (is_marked && _ == LegalComments.marked_inline);
    }

    pub fn isExtracted(): bool {
        return _ == LegalComments.eof || _.hasExternalFile();
    }

    pub fn hasExternalFile(): bool {
        return _ == LegalComments.linked || _ == LegalComments.external;
    }

    pub fn keepsAll(): bool {
        return _ != LegalComments.marked_inline && _ != LegalComments.none;
    }

    pub const Map = bun.ComptimeStringMap(LegalComments, [
        [ "none", .none ],
        [ "inline", .@"inline" ],
        [ "eof", .eof ],
        [ "linked", .linked ],
        [ "external", .external ],
    ]);

    pub const values_str: []const u8 = "\"none\", \"inline\", \"eof\", \"linked\", \"external\"";
}
