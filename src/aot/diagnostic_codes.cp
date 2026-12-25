// Source: bun-v1.5.0 src/aot/diagnostic_codes.rs | Eco: decouple

import shared from "./diagnostics/shared.cp";

pub const Severity = shared.Severity;

pub struct SectionRange { first: u32, last: u32 }

pub enum Code: u8 {
    // Build 100050..=100099
    UnsupportedOption, MacroArgumentNotConstant, MacrosDisabled, EmbeddedFileNameCollision,
    ProgramTooLarge, FileNestedTooDeeply, OutputNotWritten, ShadowRealmIsAbsent,
    ModulesLoadAgainUncompiled, EveryFileMayLoadAgain, LoaderFunctionNotAsked, WorkerFileNotCompiled,
    WorkerStartedFromUnknownValue, WorkerTextNotCompiled, FolderNamedAsParentIsSpelled,
    DeletionFromModuleCacheDoesNothing, EntryStoredInModuleCacheIsNotAsked, ModuleCacheIsHandedOn,
    FunctionSourceReparseMismatch, WorkerFilesGoByOnePath, FilesLeftOutByPattern,
    ModuleMayBeNamedAtRunTime, FoldersOfResolveAreNotRead, MadeRequireGoesOutOfSight,
    SearchGoesOnAboveListedFolder, ResolvedFileNotEmbedded, IgnoreCommentSilencesNothing,
    DataFilesFoundByPattern, UnembeddedFileRead, EmbeddedFileUnreachable,
    // Fold 100100..=100149
    FeatureArgumentCount, FeatureArgumentNotString, FeatureFlagNotAscii, FeatureOutsideCondition,
    FeatureImportedTwice, UnknownBundleExport, ImportStatementInCommonJs, CommonJsBecauseModule,
    CommonJsBecauseExports, CommonJsBecauseWith, CommonJsBecauseReturn, TryRequireInstead,
    MacroInExportStar, MacroInExportFrom,
    // Resolve 100150..=100199
    ModuleNotFound, PackageNotFound, BuiltinModuleNotFound, PackagePathNotExported,
    PackageImportNotDefined, InvalidModuleSpecifier, InvalidPackageTarget, InvalidPackageConfiguration,
    UnsupportedDirectoryImport, QueryStringInSpecifier, EntryPointNotFound, EntryPointIsBuiltinModule,
    EntryPointIsExternal, FileIsNotAProgram, DataFileIsRefused, FilesTakenByType,
    FileEmbeddedImplicitly, WorkerFileFoundByName, WorkerFilesFoundByName, WorkerFileIsRefused,
    NamedPathNotEmbedded, PathNeededOnDisk, SearchMissesPackageJson, FolderListedInPart,
    NamedFilesEmbedded, TextOfCodeEmbedded, RequiredTypeIsNotRead, FileBehindAssetSymlink,
    // Link 100200..=100299
    ExportNotFound, AmbiguousExport, ProgramLimitExceeded,
    // Lower 100300..=100699
    NestedTooDeeply, FunctionIntrospection, InvalidRuntimeSource, InvalidRegExp,
    DependencyHasTypeErrors, TypeOfPhaseImportIsNotRead, LibraryFileHasTopLevelCode, InvalidRegExpFlags,

    const ALL: [83]Code = [
        .UnsupportedOption, .MacroArgumentNotConstant, .MacrosDisabled, .EmbeddedFileNameCollision,
        .ProgramTooLarge, .FileNestedTooDeeply, .OutputNotWritten, .ShadowRealmIsAbsent,
        .ModulesLoadAgainUncompiled, .EveryFileMayLoadAgain, .LoaderFunctionNotAsked, .WorkerFileNotCompiled,
        .WorkerStartedFromUnknownValue, .WorkerTextNotCompiled, .FolderNamedAsParentIsSpelled,
        .DeletionFromModuleCacheDoesNothing, .EntryStoredInModuleCacheIsNotAsked, .ModuleCacheIsHandedOn,
        .FunctionSourceReparseMismatch, .WorkerFilesGoByOnePath, .FilesLeftOutByPattern,
        .ModuleMayBeNamedAtRunTime, .FoldersOfResolveAreNotRead, .MadeRequireGoesOutOfSight,
        .SearchGoesOnAboveListedFolder, .ResolvedFileNotEmbedded, .IgnoreCommentSilencesNothing,
        .DataFilesFoundByPattern, .UnembeddedFileRead, .EmbeddedFileUnreachable,
        .FeatureArgumentCount, .FeatureArgumentNotString, .FeatureFlagNotAscii, .FeatureOutsideCondition,
        .FeatureImportedTwice, .UnknownBundleExport, .ImportStatementInCommonJs, .CommonJsBecauseModule,
        .CommonJsBecauseExports, .CommonJsBecauseWith, .CommonJsBecauseReturn, .TryRequireInstead,
        .MacroInExportStar, .MacroInExportFrom,
        .ModuleNotFound, .PackageNotFound, .BuiltinModuleNotFound, .PackagePathNotExported,
        .PackageImportNotDefined, .InvalidModuleSpecifier, .InvalidPackageTarget, .InvalidPackageConfiguration,
        .UnsupportedDirectoryImport, .QueryStringInSpecifier, .EntryPointNotFound, .EntryPointIsBuiltinModule,
        .EntryPointIsExternal, .FileIsNotAProgram, .DataFileIsRefused, .FilesTakenByType,
        .FileEmbeddedImplicitly, .WorkerFileFoundByName, .WorkerFilesFoundByName, .WorkerFileIsRefused,
        .NamedPathNotEmbedded, .PathNeededOnDisk, .SearchMissesPackageJson, .FolderListedInPart,
        .NamedFilesEmbedded, .TextOfCodeEmbedded, .RequiredTypeIsNotRead, .FileBehindAssetSymlink,
        .ExportNotFound, .AmbiguousExport, .ProgramLimitExceeded,
        .NestedTooDeeply, .FunctionIntrospection, .InvalidRuntimeSource, .InvalidRegExp,
        .DependencyHasTypeErrors, .TypeOfPhaseImportIsNotRead, .LibraryFileHasTopLevelCode, .InvalidRegExpFlags,
    ];

    fn number(): u32 {
        return switch (_) {
            .UnsupportedOption => 100050, .MacroArgumentNotConstant => 100051, .MacrosDisabled => 100053,
            .EmbeddedFileNameCollision => 100054, .ProgramTooLarge => 100055, .FileNestedTooDeeply => 100060,
            .OutputNotWritten => 100061, .ShadowRealmIsAbsent => 100076, .ModulesLoadAgainUncompiled => 100078,
            .EveryFileMayLoadAgain => 100079, .LoaderFunctionNotAsked => 100080, .WorkerFileNotCompiled => 100081,
            .WorkerStartedFromUnknownValue => 100082, .WorkerTextNotCompiled => 100084,
            .FolderNamedAsParentIsSpelled => 100085, .DeletionFromModuleCacheDoesNothing => 100091,
            .EntryStoredInModuleCacheIsNotAsked => 100092, .ModuleCacheIsHandedOn => 100093,
            .FunctionSourceReparseMismatch => 100090, .WorkerFilesGoByOnePath => 100086,
            .FilesLeftOutByPattern => 100089, .ModuleMayBeNamedAtRunTime => 100094,
            .FoldersOfResolveAreNotRead => 100095, .MadeRequireGoesOutOfSight => 100096,
            .SearchGoesOnAboveListedFolder => 100097, .ResolvedFileNotEmbedded => 100099,
            .IgnoreCommentSilencesNothing => 100073, .DataFilesFoundByPattern => 100088,
            .UnembeddedFileRead => 100098, .EmbeddedFileUnreachable => 100087,
            .FeatureArgumentCount => 100100, .FeatureArgumentNotString => 100101, .FeatureFlagNotAscii => 100102,
            .FeatureOutsideCondition => 100103, .FeatureImportedTwice => 100104, .UnknownBundleExport => 100105,
            .ImportStatementInCommonJs => 100106, .CommonJsBecauseModule => 100112, .CommonJsBecauseExports => 100108,
            .CommonJsBecauseWith => 100110, .CommonJsBecauseReturn => 100115, .TryRequireInstead => 100111,
            .MacroInExportStar => 100113, .MacroInExportFrom => 100114,
            .ModuleNotFound => 100150, .PackageNotFound => 100151, .BuiltinModuleNotFound => 100152,
            .PackagePathNotExported => 100153, .PackageImportNotDefined => 100154, .InvalidModuleSpecifier => 100155,
            .InvalidPackageTarget => 100156, .InvalidPackageConfiguration => 100157,
            .UnsupportedDirectoryImport => 100158, .QueryStringInSpecifier => 100159, .EntryPointNotFound => 100160,
            .EntryPointIsBuiltinModule => 100161, .EntryPointIsExternal => 100162, .FileIsNotAProgram => 100163,
            .DataFileIsRefused => 100164, .FilesTakenByType => 100179, .FileEmbeddedImplicitly => 100166,
            .WorkerFileFoundByName => 100167, .WorkerFilesFoundByName => 100168, .WorkerFileIsRefused => 100169,
            .NamedPathNotEmbedded => 100172, .PathNeededOnDisk => 100173, .SearchMissesPackageJson => 100174,
            .FolderListedInPart => 100175, .NamedFilesEmbedded => 100176, .TextOfCodeEmbedded => 100178,
            .RequiredTypeIsNotRead => 100177, .FileBehindAssetSymlink => 100165,
            .ExportNotFound => 100200, .AmbiguousExport => 100201, .ProgramLimitExceeded => 100202,
            .NestedTooDeeply => 100301, .FunctionIntrospection => 100302, .InvalidRuntimeSource => 100305,
            .InvalidRegExp => 100307, .DependencyHasTypeErrors => 100308, .TypeOfPhaseImportIsNotRead => 100309,
            .LibraryFileHasTopLevelCode => 100501, .InvalidRegExpFlags => 100515,
        };
    }

    fn severity(): Severity {
        return switch (_) {
            .ShadowRealmIsAbsent, .ModulesLoadAgainUncompiled, .EveryFileMayLoadAgain,
            .LoaderFunctionNotAsked, .WorkerFileNotCompiled, .WorkerStartedFromUnknownValue,
            .WorkerTextNotCompiled, .DeletionFromModuleCacheDoesNothing, .EntryStoredInModuleCacheIsNotAsked,
            .ModuleCacheIsHandedOn, .WorkerFilesGoByOnePath, .FilesLeftOutByPattern,
            .ModuleMayBeNamedAtRunTime, .FoldersOfResolveAreNotRead, .MadeRequireGoesOutOfSight,
            .SearchGoesOnAboveListedFolder, .ResolvedFileNotEmbedded, .IgnoreCommentSilencesNothing,
            .UnembeddedFileRead, .EmbeddedFileUnreachable, .FilesTakenByType, .WorkerFileIsRefused,
            .NamedPathNotEmbedded, .PathNeededOnDisk, .SearchMissesPackageJson, .FolderListedInPart,
            .RequiredTypeIsNotRead, .FileBehindAssetSymlink, .FunctionIntrospection,
            .DependencyHasTypeErrors, .TypeOfPhaseImportIsNotRead => .Warning,
            .DataFilesFoundByPattern, .CommonJsBecauseModule, .CommonJsBecauseExports,
            .CommonJsBecauseWith, .CommonJsBecauseReturn, .TryRequireInstead,
            .FileEmbeddedImplicitly, .WorkerFileFoundByName, .WorkerFilesFoundByName,
            .NamedFilesEmbedded, .TextOfCodeEmbedded => .Note,
            else => .Error,
        };
    }

    fn template(): []const u8 {
        return switch (_) {
            .UnsupportedOption => "--aot does not support {0}",
            .MacroArgumentNotConstant => "This macro argument isn't known at build time",
            .MacrosDisabled => "Macros are disabled",
            .EmbeddedFileNameCollision => "Two files with different contents would be embedded as \"{0}\": \"{1}\" and \"{2}\"",
            .ProgramTooLarge => "The program is too large to compile: its IR is {0} bytes, and the limit is 4 GB",
            .FileNestedTooDeeply => "The code in \"{0}\" is nested too deeply to be compiled",
            .OutputNotWritten => "Cannot write \"{0}\": {1}",
            .ShadowRealmIsAbsent => "ShadowRealm is not available in a compiled program, so this throws a ReferenceError if it runs",
            .ModulesLoadAgainUncompiled => "Modules that load again after resetModules() run from source, not as compiled code. The tests still pass, but from then on they don't test the compiled code",
            .EveryFileMayLoadAgain => "{0}. After that, any file in this test run may load again, so the whole run is compiled to allow that, unlike an executable. The tests still pass, but they don't test the code that ships",
            .LoaderFunctionNotAsked => "A compiled program calls {0} only for paths that are computed at run time. Every import, and every require() of a constant path, is resolved at build time without calling it. If the program depends on this hook, build it with --no-aot",
            .WorkerFileNotCompiled => "This Worker may start from a file that isn't compiled into the executable, and then it fails to load: {0}. Add the file as an entry point, or write its path as new URL(\"./file\", import.meta.url)",
            .WorkerStartedFromUnknownValue => "The build can't tell which file this Worker starts from. If that file isn't an entry point, the Worker fails to load{0}",
            .WorkerTextNotCompiled => "This Worker may start from code in a text: a data: or blob: URL, or the text of a Worker with eval: true. That code isn't compiled, so it runs in the interpreter. To compile it, move it to a file and write the path as new URL(\"./file\", import.meta.url)",
            .FolderNamedAsParentIsSpelled => "Two files would have the path \"{0}\" in the executable: \"{1}\" and \"{2}\". In the executable, a folder above the entry point's folder is named \"_.._\", so no other folder at that level can have that name",
            .DeletionFromModuleCacheDoesNothing => "A compiled module that has run doesn't run again. Deleting it from require.cache does nothing in an executable, and the next require() returns the same exports",
            .EntryStoredInModuleCacheIsNotAsked => "require.cache doesn't list compiled modules. In an executable, require() ignores an entry stored under a compiled module's path: it runs the compiled file and returns that file's exports",
            .ModuleCacheIsHandedOn => "require.cache is passed here to code that the build can't analyze. In an executable, require.cache doesn't list compiled modules: deleting or adding an entry changes nothing, and require() returns the same exports",
            .FunctionSourceReparseMismatch => "Internal compiler error: the source text kept for a function doesn't parse back to the same syntax tree: {0}. This is a bug in Bun",
            .WorkerFilesGoByOnePath => "Two files end up at the same path \"{0}\" in the executable: \"{1}\" and \"{2}\". A \"..\" above the executable's root is dropped, so the two can't be told apart, and a Worker that starts from either fails to load. Pass both files to the build as entry points",
            .FilesLeftOutByPattern => "The executable doesn't embed {0}, which this path may name. {1}",
            .ModuleMayBeNamedAtRunTime => "This call may load a module, and the build can't work out its name. If it names code that isn't in the executable, the call throws at run time. Import the module by its name to keep it, or build with --aot-allow-code-from-disk",
            .FoldersOfResolveAreNotRead => "The build can't work out which folders this call searches, so the modules in them may not be in the executable. At run time, the call may then find a module of the same name in a parent folder, or none. Write the list of folders in the call itself, each as a path built from __dirname or import.meta.dirname",
            .MadeRequireGoesOutOfSight => "The build can't follow every call of the require() function created here. If a call names code that isn't in the executable, or names a compiled file by a path that the build doesn't know, it throws at run time. Create it for the file's own path or URL, keep it in a const and call it by that name, pass the file to bun compile as another entry point, or build with --aot-allow-code-from-disk to load code that isn't in the executable",
            .SearchGoesOnAboveListedFolder => "One of the folders that this call searches doesn't exist or doesn't contain the module, so the search continues in its parent folders and finds {0}. In an executable the search doesn't continue above a listed folder, so the call may find another module of the same name, or none. List the folder that contains the module",
            .ResolvedFileNotEmbedded => "This path names {0}, which isn't in the executable, so the call throws at run time. Pass the file to bun compile as another entry point",
            .IgnoreCommentSilencesNothing => "This ignore comment has no effect: {0}",
            .DataFilesFoundByPattern => "This path isn't a constant, so the executable embeds every file that it may name. These files aren't code: {0}",
            .UnembeddedFileRead => "This reads \"{0}\", but the executable has no file at that path. Embed it with --asset {0}",
            .EmbeddedFileUnreachable => "This reads \"{0}\", which is in the executable, but this path doesn't reach it: a path built from import.meta, or from __dirname with --obfuscate, can go up at most one folder above the executable's root. Pass a higher --root",
            .FeatureArgumentCount => "feature() requires exactly one string argument",
            .FeatureArgumentNotString => "feature() argument must be a string literal",
            .FeatureFlagNotAscii => "feature() flag name must be an ASCII string",
            .FeatureOutsideCondition => "feature() from \"bun:bundle\" can only be used directly in an if statement or ternary condition",
            .FeatureImportedTwice => "`feature` from \"bun:bundle\" may only be imported once",
            .UnknownBundleExport => "\"bun:bundle\" has no export named \"{0}\"",
            .ImportStatementInCommonJs => "Cannot use import statement with CommonJS-only features",
            .CommonJsBecauseModule => "This file is CommonJS because '{0}' was used",
            .CommonJsBecauseExports => "This file is CommonJS because '{0}' was used",
            .CommonJsBecauseWith => "This file is CommonJS because a \"with\" statement is used",
            .CommonJsBecauseReturn => "This file is CommonJS because top-level return was used",
            .TryRequireInstead => "Try require({0}) instead",
            .MacroInExportStar => "An \"export * from\" statement cannot import a macro",
            .MacroInExportFrom => "An \"export {...} from\" statement cannot import a macro",
            .ModuleNotFound => "Could not resolve: \"{0}\"",
            .PackageNotFound => "Could not resolve: \"{0}\". Maybe you need to \"bun install\"?",
            .BuiltinModuleNotFound => "No such built-in module: {0}",
            .PackagePathNotExported => "The path \"{0}\" is not exported by its package",
            .PackageImportNotDefined => "The import \"{0}\" is not defined in the \"imports\" of the enclosing package.json",
            .InvalidModuleSpecifier => "\"{0}\" is not a valid module specifier",
            .InvalidPackageTarget => "The package target for \"{0}\" is not valid",
            .InvalidPackageConfiguration => "The package.json that \"{0}\" resolves through is not valid",
            .UnsupportedDirectoryImport => "\"{0}\" is a directory, which cannot be imported",
            .QueryStringInSpecifier => "bun compile can't load \"{0}\": a query string is only supported on an import of code, not in require(), on a data file, or as ?raw or ?url. Remove the query. With bun run --aot, --aot-allow-code-from-disk loads it the way bun run does",
            .EntryPointNotFound => "Entry point \"{0}\" was not found",
            .EntryPointIsBuiltinModule => "Cannot use \"{0}\" as an entry point: it resolves to a builtin module",
            .EntryPointIsExternal => "The entry point \"{0}\" cannot be marked as external",
            .FileIsNotAProgram => "\"{0}\" was loaded as JavaScript because no loader is set for its file type, but it isn't valid JavaScript: {1}",
            .DataFileIsRefused => "\"{0}\" could not be parsed as {1}: {2}",
            .FilesTakenByType => "The executable embeds {0} for this path. The path names no folder, and `type: \"{1}\"` accepts files of any kind: {2}. Include the folder or the extension in the path to embed fewer files",
            .FileEmbeddedImplicitly => "The executable embeds \"{0}\" because this reads it",
            .WorkerFileFoundByName => "The executable includes \"{0}\", which is named here, because a Worker may start from it",
            .WorkerFilesFoundByName => "The build can't tell which file each Worker starts from, so the executable includes these files that the program names: {0}",
            .WorkerFileIsRefused => "\"{0}\" is compiled only because a Worker may start from it, and it can't be compiled: {1}. A Worker that loads it fails",
            .NamedPathNotEmbedded => "This passes \"{0}\" on to other code, but once the program is moved, there is nothing at that path. Embed it with --asset {0}, or ship it {1}",
            .PathNeededOnDisk => "This looks for \"{0}\" on disk, and once the program is moved, there is nothing there. Ship it {1}",
            .SearchMissesPackageJson => "This passes \"{0}\" on to other code, and the executable doesn't contain the nearest package.json above that path. Once the executable is moved, a search from there finds a different package.json, or none",
            .FolderListedInPart => "This passes \"{0}\" on to code that may list or read its contents, but the executable contains only some of its files. Once the executable is moved, the others are missing. Embed the folder with --asset {0}",
            .NamedFilesEmbedded => "The executable embeds the files that this path refers to: {0}",
            .TextOfCodeEmbedded => "The executable embeds the text of \"{0}\" ({1} bytes) because this reads it",
            .RequiredTypeIsNotRead => "The build can't work out the type that these options specify, so this require() loads the file according to its extension. Write the type as a literal, as in require(\"./a.json\", { type: \"file\" })",
            .FileBehindAssetSymlink => "This reads \"{0}\", but the executable has no file at that path: --asset doesn't follow symlinks inside a folder. Embed it with --asset {1}",
            .ExportNotFound => "No matching export in \"{0}\" for import \"{1}\"",
            .AmbiguousExport => "Ambiguous import \"{0}\" has multiple matching exports",
            .ProgramLimitExceeded => "The program is too large to compile: {0} is limited to {1}, and it needs {2}",
            .NestedTooDeeply => "This code is nested more than {0} levels deep.",
            .FunctionIntrospection => "'{0}' is always null on a compiled function.",
            .InvalidRuntimeSource => "Internal compiler error: Bun's built-in source code could not be compiled: {0}. This is a bug in Bun",
            .InvalidRegExp => "{0}",
            .DependencyHasTypeErrors => "The package \"{0}\" has {1} in its compiled TypeScript. They don't stop your build. To list them, run bun check --aot --all",
            .TypeOfPhaseImportIsNotRead => "The build can't work out the type that these options specify, so it treats the file according to its extension. Write the type as a literal, as in { with: { type: \"wasm\" } }",
            .LibraryFileHasTopLevelCode => "A library file can only declare functions and types",
            .InvalidRegExpFlags => "Invalid flags \"{0}\" in regular expression",
        };
    }

    fn sectionRange(): SectionRange {
        const n = _.number();
        if (n <= 100099) return SectionRange{ first: 100050, last: 100099 };
        if (n <= 100149) return SectionRange{ first: 100100, last: 100149 };
        if (n <= 100199) return SectionRange{ first: 100150, last: 100199 };
        if (n <= 100299) return SectionRange{ first: 100200, last: 100299 };
        return SectionRange{ first: 100300, last: 100699 };
    }

    fn message(allocator: std.mem.Allocator, arguments: []const []const u8): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        formatTemplate(&out, _.template(), arguments)?;
        return move out;
    }
}

pub const RETIRED_NUMBERS: [35]u32 = [
    100009, 100010, 100013, 100015, 100017, 100021, 100033, 100034, 100052, 100056, 100059, 100062,
    100063, 100065, 100067, 100068, 100069, 100070, 100071, 100072, 100074, 100075, 100077, 100109,
    100120, 100300, 100303, 100304, 100306, 100500, 100502, 100510, 100511, 100513, 100519,
];

pub fn formatTemplate(out: *std.array_list.Managed(u8), tmpl: []const u8, arguments: []const []const u8)! {
    let i: usize = 0;
    while (i < tmpl.len) {
        if (tmpl[i] == '{') {
            let j = i + 1;
            let num: usize = 0;
            while (j < tmpl.len && tmpl[j] >= '0' && tmpl[j] <= '9') : (j += 1) num = num * 10 + usize(tmpl[j] - '0');
            if (j > i + 1 && j < tmpl.len && tmpl[j] == '}' && num < arguments.len) {
                out.appendSlice(arguments[num])?;
                i = j + 1;
                continue;
            }
        }
        out.append(tmpl[i])?;
        i += 1;
    }
}

pub fn hasConsecutivePlaceholders(tmpl: []const u8): bool {
    let seen: [16]bool = undefined;
    @memset(&seen, false);
    let max_idx: usize = 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < tmpl.len) {
        if (tmpl[i] == '{') {
            let j = i + 1;
            let num: usize = 0;
            while (j < tmpl.len && tmpl[j] >= '0' && tmpl[j] <= '9') : (j += 1) num = num * 10 + usize(tmpl[j] - '0');
            if (j > i + 1 && j < tmpl.len && tmpl[j] == '}') {
                if (num >= 16) return false;
                if (!seen[num]) { seen[num] = true; count += 1; if (num + 1 > max_idx) max_idx = num + 1; }
                i = j + 1;
                continue;
            }
        }
        i += 1;
    }
    return count == max_idx;
}
