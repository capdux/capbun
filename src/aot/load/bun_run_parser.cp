// Source: bun-v1.5.0 src/aot/load/bun_run_parser.rs | Eco: decouple

pub enum Loader: u8 { Js, Jsx, Ts, Tsx, Json, Css, File, Text, Base64, Dataurl, Wasm, Toml, Yaml }
pub struct ParserFeatures { commonjs_at_runtime: bool = false, lower_using: bool = true }
pub struct ParserOptions { loader: Loader = .Js, features: ParserFeatures = ParserFeatures{} }
pub struct TranspileSettings { jsx_development: bool = false, target_bun: bool = true }
pub struct ScopeGuard { active: bool = true, ~init() { _.active = false; } }
pub struct Arena { active: bool = true, static fn init(): Arena { return Arena{}; } }
pub struct ASTMemoryAllocator { arena: *const Arena, fn enter(*_): ScopeGuard { return ScopeGuard{ active: true }; } }
pub struct Source { path: []const u8, text: []const u8, static fn init_path_string(p: []const u8, t: []const u8): Source { return Source{ path: p, text: t }; } }
pub struct Define { omit_unused_global_calls: bool, static fn with_pure_globals(omit: bool): Define { return Define{ omit_unused_global_calls: omit }; } }
pub struct Log { errors: u32 = 0, static fn init(): Log { return Log{}; } fn has_errors(): bool { return _.errors > 0; } }
pub struct Parser {
    options: ParserOptions, log: *const Log, source: *const Source, define: *const Define, arena: *const Arena,
    static fn init(o: ParserOptions, l: *const Log, s: *const Source, d: *const Define, a: *const Arena): Parser? { return Parser{ options: o, log: l, source: s, define: d, arena: a }; }
    fn parse(): bool { return _.source.text.len > 0 || _.options.loader != .Wasm; }
}
pub fn create_parser_options(loader: Loader, settings: *const TranspileSettings): ParserOptions { * = settings; return ParserOptions{ loader: loader, features: ParserFeatures{} }; }

pub fn parses_in_bun_run(path: []const u8, text: []const u8, loader: Loader, settings: *const TranspileSettings): bool {
    const arena = Arena.init();
    let store = ASTMemoryAllocator{ arena: &arena };
    const scope = store.enter(); * = scope;
    const source = Source.init_path_string(path, text);
    let options = create_parser_options(loader, settings);
    options.features.commonjs_at_runtime = true; options.features.lower_using = false;
    const define = Define.with_pure_globals(true); const log = Log.init();
    if (parser := Parser.init(options, &log, &source, &define, &arena)) return parser.parse() && !log.has_errors();
    return false;
}
