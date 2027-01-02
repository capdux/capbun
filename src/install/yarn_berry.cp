// Source: bun-v1.5.0 src/install/yarn_berry.rs | Eco: bun-only
import std from "std";
import bun from "bun";
import Dependency from "./dependency.zig";
import { Bin } from "./bin.zig";
import { Integrity } from "./integrity.zig";
import { Resolution } from "./resolution.zig";
import { Repository } from "./repository.zig";
import Semver from "../semver/semver.zig";
import Install from "./install.zig";
import Lockfile from "./lockfile.zig";
import Npm from "./npm.zig";

type string = []const u8;
type Allocator = std.mem.Allocator;
type String = Semver.String;
type ExternalString = Semver.ExternalString;
type PackageID = Install.PackageID;
type DependencyID = Install.DependencyID;
type LoadResult = Lockfile.LoadResult;
type Environment = bun.Environment;
type JSON = bun.json;
type logger = bun.logger;
type strings = bun.strings;
const stringHash = String.Builder.stringHash;

pub struct DeinitGuard<T> {
    target: *T!,
    ~init() {
        unsafe { _.target.deinit(); }
    }
}

pub struct CloseGuard<T> {
    target: *T!,
    ~init() {
        unsafe { _.target.close(); }
    }
}

pub struct FreeGuard<T> {
    allocator: Allocator,
    slice: T,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub enum EntryKind {
    workspace,
    package,
    patch,
}

pub struct BerryDepPair {
    name: string,
    range: string,
}

pub struct BerryEntry {
    kind: EntryKind,
    specs: []string,
    name: string,
    reference: string,
    version: string,
    resolution: string,
    conditions: string,
    deps: std.array_list.Managed(BerryDepPair),
    peer_deps: std.array_list.Managed(BerryDepPair),
    opt_deps: std.array_list.Managed(string),
    opt_peers: std.array_list.Managed(string),
    bins: std.array_list.Managed(BerryDepPair),
    package_id: PackageID,
}

pub struct BerryEntriesGuard {
    allocator: Allocator,
    list: *std.array_list.Managed(BerryEntry)!,
    ~init() {
        for (*entry of _.list.items) {
            unsafe { _.allocator.free(entry.specs); }
            entry.deps.deinit();
            entry.peer_deps.deinit();
            entry.opt_deps.deinit();
            entry.opt_peers.deinit();
            entry.bins.deinit();
        }
        _.list.deinit();
    }
}

pub struct BuiltinExt {
    key: string,
    deps: string,
    opt_peers: string,
}

const BUILTIN_EXTENSIONS: [114]BuiltinExt = [
    BuiltinExt{ key: "@samverschueren/stream-to-observable@<0.3.1", deps: "", opt_peers: "rxjs,zenObservable" },
    BuiltinExt{ key: "any-observable@<0.5.1", deps: "", opt_peers: "rxjs,zenObservable" },
    BuiltinExt{ key: "@pm2/agent@<1.0.4", deps: "debug=*", opt_peers: "" },
    BuiltinExt{ key: "debug@<4.2.0", deps: "", opt_peers: "supports-color" },
    BuiltinExt{ key: "got@<11", deps: "@types/responselike=^1.0.0;@types/keyv=^3.1.1", opt_peers: "" },
    BuiltinExt{ key: "cacheable-lookup@<4.1.2", deps: "@types/keyv=^3.1.1", opt_peers: "" },
    BuiltinExt{ key: "typescript-language-server@*", deps: "vscode-jsonrpc=^5.0.1;vscode-languageserver-protocol=^3.15.0", opt_peers: "" },
    BuiltinExt{ key: "postcss-syntax@*", deps: "", opt_peers: "postcss-html,postcss-jsx,postcss-less,postcss-markdown,postcss-scss" },
    BuiltinExt{ key: "jss-plugin-rule-value-function@<=10.1.1", deps: "tiny-warning=^1.0.2", opt_peers: "" },
    BuiltinExt{ key: "license-webpack-plugin@<2.3.18", deps: "", opt_peers: "webpack" },
    BuiltinExt{ key: "snowpack@>=3.3.0", deps: "node-gyp=^7.1.0", opt_peers: "" },
    BuiltinExt{ key: "promise-inflight@*", deps: "", opt_peers: "bluebird" },
    BuiltinExt{ key: "gatsby-plugin-i18n@*", deps: "ramda=^0.24.1", opt_peers: "" },
    BuiltinExt{ key: "useragent@^2.0.0", deps: "request=^2.88.0;yamlparser=0.0.x;semver=5.5.x", opt_peers: "" },
    BuiltinExt{ key: "material-table@^2.0.0", deps: "@babel/runtime=^7.11.2", opt_peers: "" },
    BuiltinExt{ key: "@babel/parser@*", deps: "@babel/types=^7.8.3", opt_peers: "" },
    BuiltinExt{ key: "fork-ts-checker-webpack-plugin@<=6.3.4", deps: "", opt_peers: "eslint,vue-template-compiler" },
    BuiltinExt{ key: "react-bootstrap-table2-paginator@*", deps: "classnames=^2.2.6", opt_peers: "" },
    BuiltinExt{ key: "react-instantsearch-dom@<=6.7.0", deps: "react-fast-compare=^3.0.0", opt_peers: "" },
    BuiltinExt{ key: "ws@<7.2.1", deps: "", opt_peers: "bufferutil,utf-8-validate" },
    BuiltinExt{ key: "testcafe@<=1.10.1", deps: "@babel/plugin-transform-for-of=^7.12.1;@babel/runtime=^7.12.5", opt_peers: "" },
    BuiltinExt{ key: "testcafe-legacy-api@<=4.2.0", deps: "testcafe-hammerhead=^17.0.1;read-file-relative=^1.2.0", opt_peers: "" },
    BuiltinExt{ key: "@google-cloud/firestore@<=4.9.3", deps: "protobufjs=^6.8.6", opt_peers: "" },
    BuiltinExt{ key: "gatsby-source-apiserver@*", deps: "babel-polyfill=^6.26.0", opt_peers: "" },
    BuiltinExt{ key: "@webpack-cli/package-utils@<=1.0.1-alpha.4", deps: "cross-spawn=^7.0.3", opt_peers: "" },
    BuiltinExt{ key: "gatsby-remark-prismjs@<3.3.28", deps: "lodash=^4", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-sharp@<=4.6.0-next.3", deps: "debug=^4.3.1", opt_peers: "" },
    BuiltinExt{ key: "gatsby-react-router-scroll@<=5.6.0-next.0", deps: "prop-types=^15.7.2", opt_peers: "" },
    BuiltinExt{ key: "@rebass/forms@*", deps: "@styled-system/should-forward-prop=^5.0.0", opt_peers: "" },
    BuiltinExt{ key: "mqtt@<4.2.7", deps: "duplexify=^4.1.1", opt_peers: "" },
    BuiltinExt{ key: "vue-cli-plugin-vuetify@<=2.0.3", deps: "semver=^6.3.0", opt_peers: "sass-loader,vuetify-loader" },
    BuiltinExt{ key: "vue-cli-plugin-vuetify@<=2.0.4", deps: "null-loader=^3.0.0", opt_peers: "" },
    BuiltinExt{ key: "@vuetify/cli-plugin-utils@<=0.0.4", deps: "semver=^6.3.0", opt_peers: "sass-loader" },
    BuiltinExt{ key: "@vue/cli-plugin-typescript@<=5.0.0-alpha.0", deps: "babel-loader=^8.1.0", opt_peers: "" },
    BuiltinExt{ key: "@vue/cli-plugin-typescript@<=5.0.0-beta.0", deps: "@babel/core=^7.12.16", opt_peers: "vue-template-compiler" },
    BuiltinExt{ key: "cordova-ios@<=6.3.0", deps: "underscore=^1.9.2", opt_peers: "" },
    BuiltinExt{ key: "cordova-lib@<=10.0.1", deps: "underscore=^1.9.2", opt_peers: "" },
    BuiltinExt{ key: "git-node-fs@*", deps: "", opt_peers: "js-git" },
    BuiltinExt{ key: "consolidate@<0.16.0", deps: "", opt_peers: "mustache" },
    BuiltinExt{ key: "consolidate@<=0.16.0", deps: "", opt_peers: "velocityjs,tinyliquid,liquid-node,jade,then-jade,dust,dustjs-helpers,dustjs-linkedin,swig,swig-templates,razor-tmpl,atpl,liquor,twig,ejs,eco,jazz,jqtpl,hamljs,hamlet,whiskers,haml-coffee,hogan.js,templayed,handlebars,underscore,lodash,pug,then-pug,qejs,walrus,mustache,just,ect,mote,toffee,dot,bracket-template,ractive,nunjucks,htmling,babel-core,plates,react-dom,react,arc-templates,vash,slm,marko,teacup,coffee-script,squirrelly,twing" },
    BuiltinExt{ key: "vue-loader@<=16.3.3", deps: "", opt_peers: "@vue/compiler-sfc" },
    BuiltinExt{ key: "vue-loader@^16.7.0", deps: "", opt_peers: "@vue/compiler-sfc,vue" },
    BuiltinExt{ key: "scss-parser@<=1.0.5", deps: "lodash=^4.17.21", opt_peers: "" },
    BuiltinExt{ key: "query-ast@<1.0.5", deps: "lodash=^4.17.21", opt_peers: "" },
    BuiltinExt{ key: "skypack@<=0.3.2", deps: "tar=^6.1.0", opt_peers: "" },
    BuiltinExt{ key: "@npmcli/metavuln-calculator@<2.0.0", deps: "json-parse-even-better-errors=^2.3.1", opt_peers: "" },
    BuiltinExt{ key: "bin-links@<2.3.0", deps: "mkdirp-infer-owner=^1.0.2", opt_peers: "" },
    BuiltinExt{ key: "snowpack@<3.8.6", deps: "magic-string=^0.25.7", opt_peers: "" },
    BuiltinExt{ key: "elm-webpack-loader@*", deps: "temp=^0.9.4", opt_peers: "" },
    BuiltinExt{ key: "winston-transport@<=4.4.0", deps: "logform=^2.2.0", opt_peers: "" },
    BuiltinExt{ key: "jest-vue-preprocessor@*", deps: "@babel/core=7.8.7;@babel/template=7.8.6", opt_peers: "pug" },
    BuiltinExt{ key: "redux-persist@*", deps: "", opt_peers: "react" },
    BuiltinExt{ key: "sodium@>=3", deps: "node-gyp=^3.8.0", opt_peers: "" },
    BuiltinExt{ key: "@playwright/test@<=1.14.1", deps: "jest-matcher-utils=^26.4.2", opt_peers: "" },
    BuiltinExt{ key: "babel-plugin-remove-graphql-queries@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "babel-preset-gatsby-package@<1.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "create-gatsby@<1.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-admin@<0.24.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-cli@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-core-utils@<2.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-design-tokens@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-legacy-polyfills@<1.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-benchmark-reporting@<1.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-graphql-config@<0.23.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-image@<1.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-mdx@<2.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-netlify-cms@<5.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-no-sourcemaps@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-page-creator@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-preact@<5.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-preload-fonts@<2.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-schema-snapshot@<2.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-styletron@<6.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-subfont@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-utils@<1.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-recipes@<0.25.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-source-shopify@<5.6.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-source-wikipedia@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-transformer-screenshot@<3.14.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-worker@<0.5.0-next.1", deps: "@babel/runtime=^7.14.8", opt_peers: "" },
    BuiltinExt{ key: "gatsby-core-utils@<2.14.0-next.1", deps: "got=8.3.2", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-gatsby-cloud@<=3.1.0-next.0", deps: "gatsby-core-utils=^2.13.0-next.0", opt_peers: "" },
    BuiltinExt{ key: "babel-plugin-remove-graphql-queries@<=3.14.0-next.1", deps: "gatsby-core-utils=^2.8.0-next.1", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-netlify@3.13.0-next.1", deps: "gatsby-core-utils=^2.13.0-next.0", opt_peers: "" },
    BuiltinExt{ key: "webpack@<4.44.1", deps: "", opt_peers: "webpack-cli,webpack-command" },
    BuiltinExt{ key: "webpack@<5.0.0-beta.23", deps: "", opt_peers: "webpack-cli" },
    BuiltinExt{ key: "webpack-dev-server@<3.10.2", deps: "", opt_peers: "webpack-cli" },
    BuiltinExt{ key: "@docusaurus/responsive-loader@<1.5.0", deps: "", opt_peers: "sharp,jimp" },
    BuiltinExt{ key: "eslint-module-utils@*", deps: "", opt_peers: "eslint-import-resolver-node,eslint-import-resolver-typescript,eslint-import-resolver-webpack,@typescript-eslint/parser" },
    BuiltinExt{ key: "eslint-plugin-import@*", deps: "", opt_peers: "@typescript-eslint/parser" },
    BuiltinExt{ key: "critters-webpack-plugin@<3.0.2", deps: "", opt_peers: "html-webpack-plugin" },
    BuiltinExt{ key: "terser@<=5.10.0", deps: "acorn=^8.5.0", opt_peers: "" },
    BuiltinExt{ key: "babel-preset-react-app@10.0.x <10.0.2", deps: "@babel/plugin-proposal-private-property-in-object=^7.16.7", opt_peers: "" },
    BuiltinExt{ key: "eslint-config-react-app@*", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "@vue/eslint-config-typescript@<11.0.0", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "@cypress/snapshot@*", deps: "debug=^3.2.7", opt_peers: "" },
    BuiltinExt{ key: "parcel@*", deps: "", opt_peers: "@parcel/core" },
    BuiltinExt{ key: "focus-trap-react@^8.0.0", deps: "tabbable=^5.3.2", opt_peers: "" },
    BuiltinExt{ key: "unified@<10", deps: "@types/unist=^2.0.0", opt_peers: "" },
    BuiltinExt{ key: "react-dev-utils@*", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "xo@*", deps: "", opt_peers: "webpack" },
    BuiltinExt{ key: "babel-plugin-remove-graphql-queries@<=4.20.0-next.0", deps: "@babel/types=^7.15.4", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-page-creator@<=4.20.0-next.1", deps: "fs-extra=^10.1.0", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-utils@<=3.14.0-next.1", deps: "fastq=^1.13.0", opt_peers: "" },
    BuiltinExt{ key: "gatsby-plugin-mdx@<3.1.0-next.1", deps: "mkdirp=^1.0.4", opt_peers: "" },
    BuiltinExt{ key: "fdir@<=5.2.0", deps: "", opt_peers: "picomatch" },
    BuiltinExt{ key: "babel-plugin-transform-typescript-metadata@<=0.3.2", deps: "", opt_peers: "@babel/traverse" },
    BuiltinExt{ key: "eslint-import-resolver-vite@<2.0.1", deps: "debug=^4.3.4;resolve=^1.22.8", opt_peers: "" },
    BuiltinExt{ key: "notistack@^3.0.0", deps: "csstype=^3.0.10", opt_peers: "" },
    BuiltinExt{ key: "@volar/typescript@*", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "@volar/language-server@*", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "@volar/language-service@*", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "volar-service-typescript@*", deps: "", opt_peers: "typescript" },
    BuiltinExt{ key: "volar-service-typescript-twoslash-queries@*", deps: "", opt_peers: "typescript" },
];

pub struct Param {
    key: string,
    val: string,
}

pub struct SplitRefResult {
    head: string,
    params: std.array_list.Managed(Param),
}

pub struct PatchSpecResult {
    inner: string,
    source: string,
    params: std.array_list.Managed(Param),
}

pub struct FolderProtoResult {
    protocol: string,
    path: string,
}

pub struct RewriteEntry {
    name: string,
    from_spec: string,
    to_spec: string,
}

pub struct ResParent {
    name: string,
    range: string,
}

pub struct ResRule {
    has_parent: bool,
    parent: ResParent,
    pattern: string,
    target: string,
}

pub struct YarnRcExt {
    key: string,
    dependencies: std.array_list.Managed(BerryDepPair),
    peer_dependencies: std.array_list.Managed(BerryDepPair),
    optional_peers: std.array_list.Managed(string),
}

pub struct YarnRc {
    catalogs: bun.StringArrayHashMap(bun.StringArrayHashMap(string)),
    default_reg: string = "",
    has_default: bool = false,
    scope_registries: bun.StringHashMap(string),
    extensions: std.array_list.Managed(YarnRcExt),
    transparent_workspaces: bool? = null,
}

pub struct ExtendedDeps {
    dependencies: std.array_list.Managed(BerryDepPair),
    peer_dependencies: std.array_list.Managed(BerryDepPair),
    optional_peers: std.array_list.Managed(string),
    builtin_dependencies: std.array_list.Managed(BerryDepPair),
    builtin_optional_peers: std.array_list.Managed(string),
}

pub struct AppliedExtItem {
    name: string,
    kind: u8, // 0=dep, 1=peer, 2=opt_peer
}

pub struct WorkspaceInfo {
    path: string,
    name: string,
    version: string?,
    pid: PackageID,
    rewrites: std.array_list.Managed(RewriteEntry),
}

pub struct OriginalSpecs {
    by_dependency: std.AutoHashMap(DependencyID, string),
    in_several_groups: std.AutoHashMap(DependencyID, void),
}

pub struct MultiPatch {
    pkg_key: string,
    count: usize,
    first_file: string,
}

pub struct PatchedPair {
    key: string,
    path: string,
}

pub struct ParsedConditions {
    os: Npm.OperatingSystem,
    cpu: Npm.Architecture,
    libc: Npm.Libc,
}

pub struct ResKeyParts {
    has_parent: bool,
    parent: ResParent,
    pattern: string,
}

fn fail(manager: *Install.PackageManager, comptime fmt: string, args: auto): anyerror {
    if (manager.options.log_level != .silent) {
        bun.Output.errGeneric(fmt, args);
    }
    return error.InvalidYarnBerryLockfile;
}

fn parseMetadataVersion(data: string): i64? {
    let in_meta = false;
    let it = std.mem.splitScalar(u8, data, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimRight(u8, raw, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");
        if (trimmed.len == 0 || trimmed[0] == '#') continue;
        let indent: usize = 0;
        while (indent < line.len && line[indent] == ' ') : (indent += 1) {}
        if (indent == 0 && strings.endsWithComptime(trimmed, ":")) {
            if (in_meta) return null;
            if (strings.eqlComptime(trimmed, "__metadata:")) {
                in_meta = true;
                continue;
            }
        }
        if (in_meta && strings.hasPrefixComptime(trimmed, "version:")) {
            const val = unquote(trimmed["version:".len..]);
            return std.fmt.parseInt(i64, val, 10) catch null;
        }
    }
    return null;
}

pub fn isBerryLockfile(data: string): bool {
    let it = std.mem.splitScalar(u8, data, '\n');
    while (raw := it.next()) {
        const line = std.mem.trim(u8, raw, " \t\r");
        if (line.len == 0 || line[0] == '#') continue;
        return strings.eqlComptime(line, "__metadata:");
    }
    return false;
}

fn redactUrlPassword(allocator: Allocator, s: string): string {
    if (scheme := std.mem.indexOf(u8, s, "://")) {
        const after_scheme = scheme + 3;
        const rest = s[after_scheme..];
        const slash = std.mem.indexOfScalar(u8, rest, '/') ?? rest.len;
        const auth = rest[0..slash];
        if (at := std.mem.lastIndexOfScalar(u8, auth, '@')) {
            return std.fmt.allocPrint(allocator, "{s}***{s}", .{ s[0..after_scheme], rest[at..] }) catch s;
        }
    }
    return s;
}

pub fn registryWithoutAuth(allocator: Allocator, href: string): string {
    if (scheme := std.mem.indexOf(u8, href, "://")) {
        const after_scheme = scheme + 3;
        const rest = href[after_scheme..];
        const slash = std.mem.indexOfScalar(u8, rest, '/') ?? rest.len;
        const auth = rest[0..slash];
        if (at := std.mem.lastIndexOfScalar(u8, auth, '@')) {
            return std.fmt.allocPrint(allocator, "{s}{s}", .{ href[0..after_scheme], rest[at + 1 ..] }) catch href;
        }
    }
    return href;
}

pub fn urlIsUnderRegistry(url: string, registry: string): bool {
    const reg = strings.withoutTrailingSlash(registry);
    if (reg.len == 0) return false;
    const u = strings.withoutTrailingSlash(url);
    if (u.len < reg.len) return false;
    if (!strings.eql(u[0..reg.len], reg)) return false;
    return u.len == reg.len || u[reg.len] == '/';
}

fn findKeyColon(s: string): usize? {
    let in_quote: u8 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_quote != 0) {
            if (ch == '\\' && i + 1 < s.len) {
                i += 1;
            } else if (ch == in_quote) {
                in_quote = 0;
            }
        } else if (ch == '"' || ch == '\'') {
            in_quote = ch;
        } else if (ch == ':') {
            return i;
        }
    }
    return null;
}

fn unquote(s: string): string {
    const t = std.mem.trim(u8, s, " \t\r");
    if (t.len >= 2 && ((t[0] == '"' && t[t.len - 1] == '"') || (t[0] == '\'' && t[t.len - 1] == '\''))) {
        return t[1 .. t.len - 1];
    }
    return t;
}

fn hasProtocol(spec: string): bool {
    const colon = std.mem.indexOfScalar(u8, spec, ':') ?? return false;
    if (colon == 0) return false;
    if (!std.ascii.isAlphabetic(spec[0])) return false;
    let i: usize = 1;
    while (i < colon) : (i += 1) {
        const c = spec[i];
        if (!std.ascii.isAlphanumeric(c) && c != '+' && c != '-' && c != '.') return false;
    }
    return true;
}

fn splitLocator(spec: string): ([2]string)? {
    const start: usize = if (spec.len > 0 && spec[0] == '@') 1 else 0;
    if (rel := std.mem.indexOfScalar(u8, spec[start..], '@')) {
        const at = start + rel;
        return [spec[0..at], spec[at + 1 ..]];
    }
    return null;
}

fn stripNpmProtocol(spec: string): string {
    if (!strings.hasPrefixComptime(spec, "npm:")) return spec;
    const rest = spec[4..];
    if (parts := splitLocator(rest)) {
        if (parts[0].len > 0) return spec;
    }
    return rest;
}

fn splitDescriptor(spec: string): [2]string {
    if (parts := splitLocator(spec)) {
        return [parts[0], stripNpmProtocol(parts[1])];
    }
    return [spec, ""];
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn percentDecode(allocator: Allocator, s: string): string {
    if (std.mem.indexOfScalar(u8, s, '%') == null) return s;
    let out = std.array_list.Managed(u8).init(allocator);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '%' && i + 2 < s.len) {
            if (hi := hexVal(s[i + 1])) {
                if (lo := hexVal(s[i + 2])) {
                    out.append((hi << 4) | lo) catch return s;
                    i += 3;
                    continue;
                }
            }
        }
        out.append(s[i]) catch return s;
        i += 1;
    }
    return out.items;
}

fn percentEncodeUriComponent(allocator: Allocator, s: string): !string {
    const hex_chars = "0123456789ABCDEF";
    let out = std.array_list.Managed(u8).init(allocator);
    for (c of s) {
        const unreserved = std.ascii.isAlphanumeric(c) || c == '-' || c == '_' || c == '.' || c == '!' || c == '~' || c == '*' || c == '\'' || c == '(' || c == ')';
        if (unreserved) {
            out.append(c)?;
        } else {
            out.append('%')?;
            out.append(hex_chars[c >> 4])?;
            out.append(hex_chars[c & 0x0F])?;
        }
    }
    return out.items;
}

fn splitReferenceParams(allocator: Allocator, reference: string): !SplitRefResult {
    let params = std.array_list.Managed(Param).init(allocator);
    if (sep := std.mem.indexOf(u8, reference, "::")) {
        const head = reference[0..sep];
        const tail = reference[sep + 2 ..];
        let it = std.mem.splitScalar(u8, tail, '&');
        while (kv := it.next()) {
            if (eq := std.mem.indexOfScalar(u8, kv, '=')) {
                params.append(Param{
                    key: kv[0..eq],
                    val: percentDecode(allocator, kv[eq + 1 ..]),
                })?;
            }
        }
        return SplitRefResult{ head: head, params: params };
    }
    return SplitRefResult{ head: reference, params: params };
}

fn findParam(params: []const Param, key: string): string? {
    for (p of params) {
        if (strings.eql(p.key, key)) return p.val;
    }
    return null;
}

fn decodePatchSpec(allocator: Allocator, rest: string): !PatchSpecResult {
    const sp = splitReferenceParams(allocator, rest)?;
    const spec = sp.head;
    if (hash := std.mem.indexOfScalar(u8, spec, '#')) {
        return PatchSpecResult{
            inner: percentDecode(allocator, spec[0..hash]),
            source: percentDecode(allocator, spec[hash + 1 ..]),
            params: sp.params,
        };
    }
    return PatchSpecResult{
        inner: percentDecode(allocator, spec),
        source: "",
        params: sp.params,
    };
}

fn locatorKey(allocator: Allocator, name: string, reference: string): !string {
    const sp = splitReferenceParams(allocator, reference)?;
    const dec_head = percentDecode(allocator, sp.head);
    return std.fmt.allocPrint(allocator, "{s}@{s}", .{ name, dec_head });
}

fn splitFolderProtocol(head: string): FolderProtoResult? {
    const protos: [3]string = [ "file:", "portal:", "link:" ];
    for (p of protos) {
        if (strings.startsWith(head, p)) {
            const rest = head[p.len..];
            const path = if (hash := std.mem.indexOfScalar(u8, rest, '#')) rest[0..hash] else rest;
            return FolderProtoResult{ protocol: p, path: path };
        }
    }
    return null;
}

fn isPortableAbsolute(p: string): bool {
    if (p.len == 0) return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    if (p.len >= 2 && std.ascii.isAlphabetic(p[0]) && p[1] == ':') return true;
    return false;
}

fn hasDotDot(p: string): bool {
    if (strings.eqlComptime(p, "..")) return true;
    if (strings.hasPrefixComptime(p, "../")) return true;
    if (strings.containsComptime(p, "/../")) return true;
    if (strings.endsWithComptime(p, "/..")) return true;
    return false;
}

fn normalizePortablePath(allocator: Allocator, raw: string): !string {
    let parts = std.array_list.Managed(string).init(allocator);
    const is_abs = raw.len > 0 && (raw[0] == '/' || raw[0] == '\\');
    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len && (raw[i] == '/' || raw[i] == '\\')) : (i += 1) {}
        if (i >= raw.len) break;
        const start = i;
        while (i < raw.len && raw[i] != '/' && raw[i] != '\\') : (i += 1) {}
        const seg = raw[start..i];
        if (strings.eqlComptime(seg, ".")) continue;
        if (strings.eqlComptime(seg, "..")) {
            if (parts.items.len > 0 && !strings.eqlComptime(parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                parts.append("..")?;
            }
        } else {
            parts.append(seg)?;
        }
    }
    if (parts.items.len == 0) {
        return if (is_abs) "/" else ".";
    }
    let out = std.array_list.Managed(u8).init(allocator);
    if (is_abs) out.append('/')?;
    let pi: usize = 0;
    while (pi < parts.items.len) : (pi += 1) {
        if (pi > 0) out.append('/')?;
        out.appendSlice(parts.items[pi])?;
    }
    return out.items;
}

fn joinFolder(allocator: Allocator, base: string, path: string): !string {
    if (isPortableAbsolute(path)) {
        return normalizePortablePath(allocator, path);
    }
    if (base.len == 0 || strings.eqlComptime(base, ".")) {
        return normalizePortablePath(allocator, path);
    }
    const combined = std.fmt.allocPrint(allocator, "{s}/{s}", .{ base, path })?;
    return normalizePortablePath(allocator, combined);
}

fn linkPathForLockfile(allocator: Allocator, folder: string): !string {
    if (folder.len == 0) return ".";
    if (strings.eqlComptime(folder, ".") ||
        strings.eqlComptime(folder, "..") ||
        strings.hasPrefixComptime(folder, "./") ||
        strings.hasPrefixComptime(folder, "../") ||
        isPortableAbsolute(folder))
    {
        return folder;
    }
    return std.fmt.allocPrint(allocator, "./{s}", .{folder});
}

fn locatorDir(allocator: Allocator, locator: string, depth: u8): !string? {
    const parts = splitLocator(locator) ?? return null;
    const reference = parts[1];
    if (strings.hasPrefixComptime(reference, "workspace:")) {
        return reference["workspace:".len..];
    }
    const sp = splitReferenceParams(allocator, reference)?;
    const fp = splitFolderProtocol(sp.head) ?? return null;
    if (Dependency.isTarball(fp.path)) return null;
    let base: string = "";
    if (owner := findParam(sp.params.items, "locator")) {
        if (depth >= 16) return null;
        const owner_d = locatorDir(allocator, owner, depth + 1)?;
        base = owner_d ?? return null;
    }
    return joinFolder(allocator, base, fp.path)?;
}

fn ownerDir(allocator: Allocator, params: []const Param): !string? {
    if (owner := findParam(params, "locator")) {
        return locatorDir(allocator, owner, 0);
    }
    return "";
}

fn projectPatchPaths(allocator: Allocator, source: string, params: []const Param): !(std.array_list.Managed(string))? {
    let paths = std.array_list.Managed(string).init(allocator);
    let it = std.mem.splitScalar(u8, source, '&');
    while (raw_one := it.next()) {
        const one = if (strings.hasPrefixComptime(raw_one, "optional!")) raw_one["optional!".len..] else raw_one;
        if (one.len == 0 || strings.containsComptime(one, "builtin<")) continue;
        if (strings.hasPrefixComptime(one, "~/")) {
            paths.append(one[2..])?;
        } else if (isPortableAbsolute(one)) {
            paths.append(one)?;
        } else {
            const base_opt = ownerDir(allocator, params)?;
            const base = base_opt ?? return null;
            paths.append(joinFolder(allocator, base, one)?)?;
        }
    }
    return paths;
}

fn isGitReference(head: string): bool {
    const url = if (hash := std.mem.indexOfScalar(u8, head, '#')) head[0..hash] else head;
    if (strings.containsComptime(head, "#commit=")) return true;
    if (strings.hasPrefixComptime(head, "git+") ||
        strings.hasPrefixComptime(head, "git://") ||
        strings.hasPrefixComptime(head, "github:") ||
        strings.hasPrefixComptime(head, "ssh://") ||
        strings.hasPrefixComptime(head, "git@"))
    {
        return true;
    }
    return (strings.hasPrefixComptime(url, "https://") || strings.hasPrefixComptime(url, "http://")) &&
        strings.endsWithComptime(url, ".git");
}

fn gitResolution(
    manager: *Install.PackageManager,
    scratch: Allocator,
    string_buf: *String.Buf,
    name: string,
    head: string,
): !Resolution {
    let url = head;
    let fragment: string = "";
    if (hash := std.mem.indexOfScalar(u8, head, '#')) {
        url = head[0..hash];
        fragment = head[hash + 1 ..];
    }
    let commit = fragment;
    let it = std.mem.splitScalar(u8, fragment, '&');
    while (kv := it.next()) {
        if (strings.hasPrefixComptime(kv, "commit=")) {
            commit = kv["commit=".len..];
        } else if (strings.hasPrefixComptime(kv, "workspace=") || strings.hasPrefixComptime(kv, "cwd=")) {
            return fail(manager, "yarn.lock entry \"{s}@{s}\" is a package inside a git repository, which bun does not support", .{ name, head });
        }
    }
    const repo_str = if (strings.hasPrefixComptime(url, "github:"))
        std.fmt.allocPrint(scratch, "https://github.com/{s}.git", .{url["github:".len..]})?
    else if (strings.hasPrefixComptime(url, "git+"))
        url["git+".len..]
    else
        url;
    let is_sha = commit.len == 40;
    if (is_sha) {
        for (c of commit) {
            if (!std.ascii.isHex(c)) {
                is_sha = false;
                break;
            }
        }
    }
    const repo = Repository{
        owner: String{},
        repo: string_buf.append(repo_str)?,
        committish: string_buf.append(commit)?,
        resolved: if (is_sha) string_buf.append(commit)? else String{},
        package_name: string_buf.append(name)?,
    };
    return Resolution.init(.{ .git = repo });
}

fn parseConditions(cond: string): ParsedConditions {
    const OsNeg = Npm.Negatable(Npm.OperatingSystem);
    const CpuNeg = Npm.Negatable(Npm.Architecture);
    const LibcNeg = Npm.Negatable(Npm.Libc);
    let os = OsNeg{};
    let cpu = CpuNeg{};
    let libc = LibcNeg{};
    let has_libc = false;
    let it = std.mem.tokenizeAny(u8, cond, "&|");
    while (raw := it.next()) {
        const alt = std.mem.trim(u8, raw, " ()\t");
        if (strings.hasPrefixComptime(alt, "os=")) {
            os.apply(alt["os=".len..]);
        } else if (strings.hasPrefixComptime(alt, "cpu=")) {
            cpu.apply(alt["cpu=".len..]);
        } else if (strings.hasPrefixComptime(alt, "libc=")) {
            libc.apply(alt["libc=".len..]);
            has_libc = true;
        }
    }
    return ParsedConditions{
        os: os.combine(),
        cpu: cpu.combine(),
        libc: if (has_libc) libc.combine() else Npm.Libc.none,
    };
}

fn yarnOnlyRangeForBun(allocator: Allocator, name: string, spec: string): !string? {
    let patched: string? = null;
    while (true) {
        const cur = patched ?? spec;
        if (!strings.hasPrefixComptime(cur, "patch:")) break;
        const decoded = decodePatchSpec(allocator, cur["patch:".len..])?;
        let inner_name = name;
        let inner_ref = decoded.inner;
        if (sp := splitLocator(decoded.inner)) {
            inner_name = sp[0];
            inner_ref = sp[1];
        }
        const ref_sp = splitReferenceParams(allocator, inner_ref)?;
        const plain = stripNpmProtocol(ref_sp.head);
        if (!strings.eql(inner_name, name) && !hasProtocol(plain)) {
            patched = std.fmt.allocPrint(allocator, "npm:{s}@{s}", .{ inner_name, plain })?;
        } else {
            patched = plain;
        }
    }
    const range = patched ?? spec;
    if (strings.hasPrefixComptime(range, "portal:") && range.len > "portal:".len) {
        return std.fmt.allocPrint(allocator, "file:{s}", .{range["portal:".len..]})?;
    }
    if (strings.hasPrefixComptime(range, "link:")) {
        const path = range["link:".len..];
        if (strings.isNPMPackageName(path)) {
            return std.fmt.allocPrint(allocator, "link:./{s}", .{path})?;
        }
    }
    if (p := patched) return p;
    const plain = stripNpmProtocol(spec);
    if (plain.len != spec.len) return plain;
    return null;
}

fn rangeBeforeRewrite(allocator: Allocator, range: string): !string? {
    if (strings.hasPrefixComptime(range, "file:")) {
        return std.fmt.allocPrint(allocator, "portal:{s}", .{range["file:".len..]})?;
    }
    if (strings.hasPrefixComptime(range, "link:./")) {
        return std.fmt.allocPrint(allocator, "link:{s}", .{range["link:./".len..]})?;
    }
    return null;
}

fn addRewrite(list: *std.array_list.Managed(RewriteEntry), name: string, from_spec: string, to_spec: string)! {
    for (r of list.items) {
        if (strings.eql(r.name, name) && strings.eql(r.from_spec, from_spec)) return;
    }
    list.append(RewriteEntry{ name: name, from_spec: from_spec, to_spec: to_spec })?;
}

fn nextResolutionSegment(rest: string): [2]string {
    let scope: usize = 0;
    if (rest.len > 0 && rest[0] == '@') {
        if (sl := std.mem.indexOfScalar(u8, rest, '/')) {
            scope = sl + 1;
        } else {
            scope = rest.len;
        }
    }
    if (rel := std.mem.indexOfScalar(u8, rest[scope..], '/')) {
        const idx = scope + rel;
        return [rest[0..idx], rest[idx + 1 ..]];
    }
    return [rest, ""];
}

fn resolutionKeyParts(key: string): ResKeyParts? {
    if (strings.hasPrefixComptime(key, "*/") || strings.hasPrefixComptime(key, "**/")) return null;
    const s1 = nextResolutionSegment(key);
    const first = s1[0];
    const rest = s1[1];
    if (rest.len == 0) {
        if (first.len == 0) return null;
        return ResKeyParts{
            has_parent: false,
            parent: ResParent{ name: "", range: "" },
            pattern: first,
        };
    }
    const s2 = nextResolutionSegment(rest);
    const descriptor = s2[0];
    const extra = s2[1];
    if (first.len == 0 || descriptor.len == 0 || extra.len > 0) return null;
    let p_name = first;
    let p_range: string = "";
    if (sp := splitLocator(first)) {
        p_name = sp[0];
        p_range = sp[1];
    }
    return ResKeyParts{
        has_parent: true,
        parent: ResParent{ name: p_name, range: p_range },
        pattern: descriptor,
    };
}

fn resolutionPatternMatches(pattern: string, name: string, original_literal: string, literal: string): bool {
    if (!strings.startsWith(pattern, name)) return false;
    const rest = pattern[name.len..];
    if (rest.len == 0) return true;
    if (rest[0] != '@') return false;
    const range = rest[1..];
    const plain = if (strings.hasPrefixComptime(range, "npm:")) range[4..] else range;
    if (strings.eql(range, original_literal) || strings.eql(plain, stripNpmProtocol(original_literal))) return true;
    if (strings.eql(range, literal) || strings.eql(plain, stripNpmProtocol(literal))) return true;
    return false;
}

fn resolutionTargetEntry(
    scratch: Allocator,
    name: string,
    target: string,
    root_locator: string,
    descriptor_to_entry: *const bun.StringHashMap(usize),
): !usize? {
    const rewritten_from = rangeBeforeRewrite(scratch, target)?;
    let candidates: [3][2]string = [
        [ "", target ],
        [ "npm:", target ],
        [ "", "" ],
    ];
    let cand_len: usize = if (!hasProtocol(target)) 2 else 1;
    if (cand_len == 1) {
        candidates[1] = [ "", "" ];
    }
    if (rf := rewritten_from) {
        candidates[cand_len] = [ "", rf ];
        cand_len += 1;
    }
    let ci: usize = 0;
    while (ci < cand_len) : (ci += 1) {
        const pref = candidates[ci][0];
        const body = candidates[ci][1];
        const k1 = std.fmt.allocPrint(scratch, "{s}@{s}{s}", .{ name, pref, body })?;
        if (idx := descriptor_to_entry.get(k1)) return idx;
        const k2 = std.fmt.allocPrint(scratch, "{s}::locator={s}", .{ k1, root_locator })?;
        if (idx := descriptor_to_entry.get(k2)) return idx;
    }
    return null;
}

fn yarnBool(v: string): bool? {
    if (strings.eqlComptime(v, "true") || strings.eqlComptime(v, "1")) return true;
    if (strings.eqlComptime(v, "false") || strings.eqlComptime(v, "0")) return false;
    return null;
}

fn isSupportedExtSpecifier(spec: string): bool {
    const v = std.mem.trim(u8, spec, &std.ascii.whitespace);
    if (v.len == 0) return false;
    if (strings.hasPrefixComptime(v, "file:") ||
        strings.hasPrefixComptime(v, "link:") ||
        strings.hasPrefixComptime(v, "portal:") ||
        strings.hasPrefixComptime(v, "workspace:") ||
        strings.hasPrefixComptime(v, "catalog:") ||
        strings.hasPrefixComptime(v, "patch:") ||
        strings.hasPrefixComptime(v, "./") ||
        strings.hasPrefixComptime(v, "../") ||
        strings.hasPrefixComptime(v, "/"))
    {
        return false;
    }
    return true;
}

fn parseYarnRc(
    manager: *Install.PackageManager,
    scratch: Allocator,
    rc_data: string,
    rc_filename: string,
    yarnrc: *YarnRc,
    in_project: bool,
)! {
    let in_catalog = false;
    let in_catalogs = false;
    let in_npm_scopes = false;
    let in_pkg_ext = false;
    let ext_section: u8 = 0; // 1=deps, 2=peerDeps, 3=peerDepsMeta, 4=optDeps
    let cur_cat: string = "";
    let cur_scope: string = "";
    let cur_ext_idx: usize? = null;
    let cur_peer_meta_name: string = "";

    let rc_it = std.mem.splitScalar(u8, rc_data, '\n');
    while (raw := rc_it.next()) {
        const line = std.mem.trimRight(u8, raw, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");
        if (trimmed.len == 0 || trimmed[0] == '#') continue;
        let indent: usize = 0;
        while (indent < line.len && line[indent] == ' ') : (indent += 1) {}

        if (indent == 0) {
            in_catalog = strings.eqlComptime(trimmed, "catalog:");
            in_catalogs = strings.eqlComptime(trimmed, "catalogs:");
            in_npm_scopes = strings.eqlComptime(trimmed, "npmScopes:");
            in_pkg_ext = strings.eqlComptime(trimmed, "packageExtensions:");
            ext_section = 0;
            cur_cat = "";
            cur_scope = "";
            cur_ext_idx = null;
            cur_peer_meta_name = "";
            if (!in_catalog && !in_catalogs && !in_npm_scopes && !in_pkg_ext) {
                if (colon := findKeyColon(trimmed)) {
                    const k = unquote(trimmed[0..colon]);
                    const v_raw = std.mem.trim(u8, trimmed[colon + 1 ..], " \t");
                    if ((strings.hasPrefixComptime(v_raw, "[") && !strings.endsWithComptime(v_raw, "]")) ||
                        (strings.hasPrefixComptime(v_raw, "{") && !strings.endsWithComptime(v_raw, "}")))
                    {
                        return fail(manager, "{s} is not valid YAML", .{rc_filename});
                    }
                    const v = unquote(v_raw);
                    if (strings.eqlComptime(k, "npmRegistryServer") && !yarnrc.has_default && v.len > 0) {
                        yarnrc.default_reg = v;
                        yarnrc.has_default = true;
                    } else if (strings.eqlComptime(k, "enableTransparentWorkspaces") && yarnrc.transparent_workspaces == null) {
                        yarnrc.transparent_workspaces = yarnBool(v);
                    }
                }
            }
        } else if (in_project && in_catalog && indent == 2) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = stripNpmProtocol(unquote(trimmed[colon + 1 ..]));
                const gop = yarnrc.catalogs.getOrPut("")?;
                if (!gop.found_existing) {
                    gop.value_ptr.* = bun.StringArrayHashMap(string).init(scratch);
                }
                gop.value_ptr.put(k, v)?;
            }
        } else if (in_project && in_catalogs && indent == 2 && strings.endsWithComptime(trimmed, ":")) {
            cur_cat = unquote(trimmed[0 .. trimmed.len - 1]);
        } else if (in_project && in_catalogs && indent == 4 && cur_cat.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = stripNpmProtocol(unquote(trimmed[colon + 1 ..]));
                const gop = yarnrc.catalogs.getOrPut(cur_cat)?;
                if (!gop.found_existing) {
                    gop.value_ptr.* = bun.StringArrayHashMap(string).init(scratch);
                }
                gop.value_ptr.put(k, v)?;
            }
        } else if (in_npm_scopes && indent == 2 && strings.endsWithComptime(trimmed, ":")) {
            cur_scope = unquote(trimmed[0 .. trimmed.len - 1]);
        } else if (in_npm_scopes && indent == 4 && cur_scope.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                if (strings.eqlComptime(k, "npmRegistryServer") && v.len > 0 && !yarnrc.scope_registries.contains(cur_scope)) {
                    yarnrc.scope_registries.put(cur_scope, v)?;
                }
            }
        } else if (in_pkg_ext && indent == 2 && strings.endsWithComptime(trimmed, ":")) {
            const ek = unquote(trimmed[0 .. trimmed.len - 1]);
            ext_section = 0;
            cur_peer_meta_name = "";
            let already = false;
            for (ex of yarnrc.extensions.items) {
                if (strings.eql(ex.key, ek)) {
                    already = true;
                    break;
                }
            }
            if (already) {
                cur_ext_idx = null;
            } else {
                yarnrc.extensions.append(YarnRcExt{
                    key: ek,
                    dependencies: std.array_list.Managed(BerryDepPair).init(scratch),
                    peer_dependencies: std.array_list.Managed(BerryDepPair).init(scratch),
                    optional_peers: std.array_list.Managed(string).init(scratch),
                })?;
                cur_ext_idx = yarnrc.extensions.items.len - 1;
            }
        } else if (in_pkg_ext && indent == 4 && cur_ext_idx != null) {
            cur_peer_meta_name = "";
            if (strings.eqlComptime(trimmed, "dependencies:")) {
                ext_section = 1;
            } else if (strings.eqlComptime(trimmed, "peerDependencies:")) {
                ext_section = 2;
            } else if (strings.eqlComptime(trimmed, "peerDependenciesMeta:")) {
                ext_section = 3;
            } else if (strings.eqlComptime(trimmed, "optionalDependencies:")) {
                ext_section = 4;
            } else {
                ext_section = 0;
            }
        } else if (in_pkg_ext && indent == 6 && cur_ext_idx != null && ext_section != 0) {
            const ei = cur_ext_idx.?;
            if (ext_section == 3) {
                if (strings.endsWithComptime(trimmed, ":")) {
                    cur_peer_meta_name = unquote(trimmed[0 .. trimmed.len - 1]);
                }
            } else if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                if (ext_section == 1) {
                    yarnrc.extensions.items[ei].dependencies.append(BerryDepPair{ name: k, range: v })?;
                } else if (ext_section == 2) {
                    yarnrc.extensions.items[ei].peer_dependencies.append(BerryDepPair{ name: k, range: v })?;
                } else if (ext_section == 4) {
                    if (!isSupportedExtSpecifier(v)) {
                        return fail(
                            manager,
                            "packageExtensions \"{s}\" in {s}: expected a version, a tag, a git repository or a tarball URL for every dependency",
                            .{ yarnrc.extensions.items[ei].key, rc_filename },
                        );
                    }
                }
            }
        } else if (in_pkg_ext && indent == 8 && cur_ext_idx != null && ext_section == 3 && cur_peer_meta_name.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                if (strings.eqlComptime(k, "optional") && strings.eqlComptime(v, "true")) {
                    yarnrc.extensions.items[cur_ext_idx.?].optional_peers.append(cur_peer_meta_name)?;
                }
            }
        }
    }
}

fn validateAndResolveYarnRcExtensions(
    manager: *Install.PackageManager,
    yarnrc: *YarnRc,
)! {
    for (*ext of yarnrc.extensions.items) {
        let lists: [2][]BerryDepPair = [ ext.dependencies.items, ext.peer_dependencies.items ];
        for (list of lists) {
            for (*dep of list) {
                if (strings.hasPrefixComptime(dep.range, "catalog:")) {
                    const group = dep.range["catalog:".len..];
                    let found: string? = null;
                    if (gmap := yarnrc.catalogs.get(group)) {
                        found = gmap.get(dep.name);
                    }
                    if (cat_val := found) {
                        dep.range = cat_val;
                    } else {
                        return fail(
                            manager,
                            "packageExtensions \"{s}\" in .yarnrc.yml adds \"{s}@{s}\", but the catalog has no \"{s}\"",
                            .{ ext.key, dep.name, dep.range, dep.name },
                        );
                    }
                }
                dep.range = stripNpmProtocol(dep.range);
                if (!isSupportedExtSpecifier(dep.range)) {
                    return fail(
                        manager,
                        "packageExtensions \"{s}\" in .yarnrc.yml: expected a version, a tag, a git repository or a tarball URL for every dependency",
                        .{ext.key},
                    );
                }
            }
        }
    }
}

fn extRangeAllowsPrerelease(range_str: string): bool {
    const trimmed = std.mem.trim(u8, range_str, " \t");
    if (trimmed.len == 0) return false;
    if (std.mem.indexOf(u8, trimmed, " - ") != null) return true;
    if (std.mem.indexOfAny(u8, trimmed, "xX*") != null) return true;
    if (trimmed[0] == '^' && std.mem.indexOfScalar(u8, trimmed[1..], '.') == null) return true;
    return false;
}

fn extKeyMatches(scratch: Allocator, key: string, pkg_name: string, version: Semver.Version, version_buf: string): bool {
    let range_raw: string = "";
    if (sp := splitLocator(key)) {
        if (!strings.eql(sp[0], pkg_name)) return false;
        range_raw = sp[1];
    } else {
        return strings.eql(key, pkg_name);
    }
    const range_str = stripNpmProtocol(range_raw);
    if (range_str.len == 0) return true;
    const range_sliced = Semver.SlicedString.init(range_str, range_str);
    const parsed_range = Semver.Query.parse(scratch, range_str, range_sliced) catch return false;
    if (parsed_range.@"is *"()) return true;
    if (parsed_range.head.satisfies(version, range_str, version_buf)) return true;
    if (version.tag.hasPre() &&
        extRangeAllowsPrerelease(range_str) &&
        parsed_range.satisfies(
            Semver.Version{ major: version.major, minor: version.minor, patch: version.patch },
            range_str,
            version_buf,
        ))
    {
        return true;
    }
    return false;
}

fn extensionsOf(
    scratch: Allocator,
    yarnrc: *const YarnRc,
    descriptor_to_entry: *const bun.StringHashMap(usize),
    pkg_name: string,
    raw_version: string,
): !ExtendedDeps {
    let ext = ExtendedDeps{
        dependencies: std.array_list.Managed(BerryDepPair).init(scratch),
        peer_dependencies: std.array_list.Managed(BerryDepPair).init(scratch),
        optional_peers: std.array_list.Managed(string).init(scratch),
        builtin_dependencies: std.array_list.Managed(BerryDepPair).init(scratch),
        builtin_optional_peers: std.array_list.Managed(string).init(scratch),
    };
    if (raw_version.len == 0) return ext;
    const parsed = Semver.Version.parse(Semver.SlicedString.init(raw_version, raw_version));
    if (!parsed.valid) return ext;
    const ver = parsed.version.min();

    // 1. Yarn builtin extensions first
    for (be of BUILTIN_EXTENSIONS) {
        if (!extKeyMatches(scratch, be.key, pkg_name, ver, raw_version)) continue;
        if (be.deps.len > 0) {
            let dit = std.mem.splitScalar(u8, be.deps, ';');
            while (item := dit.next()) {
                const eq = std.mem.indexOfScalar(u8, item, '=') ?? continue;
                const bd_name = item[0..eq];
                const bd_range = item[eq + 1 ..];
                const k1 = std.fmt.allocPrint(scratch, "{s}@npm:{s}", .{ bd_name, bd_range })?;
                const k2 = std.fmt.allocPrint(scratch, "{s}@{s}", .{ bd_name, bd_range })?;
                if (descriptor_to_entry.contains(k1) || descriptor_to_entry.contains(k2)) {
                    let dup = false;
                    for (prev of ext.builtin_dependencies.items) {
                        if (strings.eql(prev.name, bd_name)) {
                            dup = true;
                            break;
                        }
                    }
                    if (!dup) {
                        ext.builtin_dependencies.append(BerryDepPair{ name: bd_name, range: bd_range })?;
                    }
                }
            }
        }
        if (be.opt_peers.len > 0) {
            let pit = std.mem.splitScalar(u8, be.opt_peers, ',');
            while (op := pit.next()) {
                if (op.len > 0) ext.builtin_optional_peers.append(op)?;
            }
        }
    }

    // 2. .yarnrc.yml extensions
    for (ye of yarnrc.extensions.items) {
        if (!extKeyMatches(scratch, ye.key, pkg_name, ver, raw_version)) continue;
        for (yd of ye.dependencies.items) {
            let dup = false;
            for (prev of ext.builtin_dependencies.items) {
                if (strings.eql(prev.name, yd.name)) { dup = true; break; }
            }
            if (!dup) {
                for (prev of ext.dependencies.items) {
                    if (strings.eql(prev.name, yd.name)) { dup = true; break; }
                }
            }
            if (!dup) {
                ext.dependencies.append(yd)?;
            }
        }
        for (yp of ye.peer_dependencies.items) {
            let dup = false;
            for (prev of ext.peer_dependencies.items) {
                if (strings.eql(prev.name, yp.name)) { dup = true; break; }
            }
            if (!dup) {
                ext.peer_dependencies.append(yp)?;
            }
        }
        for (op of ye.optional_peers.items) {
            ext.optional_peers.append(op)?;
        }
    }
    return ext;
}

fn strSliceContains(slice: []const string, target: string): bool {
    for (s of slice) {
        if (strings.eql(s, target)) return true;
    }
    return false;
}

fn depPairSliceContains(slice: []const BerryDepPair, target: string): bool {
    for (d of slice) {
        if (strings.eql(d.name, target)) return true;
    }
    return false;
}

fn parseBerryEntries(allocator: Allocator, data: string): !std.array_list.Managed(BerryEntry) {
    let entries = std.array_list.Managed(BerryEntry).init(allocator);
    let specs_buf = std.array_list.Managed(string).init(allocator);
    defer specs_buf.deinit();

    let in_metadata = false;
    let section: u8 = 0; // 1=deps, 2=peers, 3=depsMeta, 4=peersMeta, 5=bin
    let cur_meta_dep: string = "";
    let current_idx: usize? = null;

    let lines = std.mem.splitScalar(u8, data, '\n');
    while (raw := lines.next()) {
        const line = std.mem.trimRight(u8, raw, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");
        if (trimmed.len == 0 || trimmed[0] == '#') continue;

        let indent: usize = 0;
        while (indent < line.len && line[indent] == ' ') : (indent += 1) {}

        if (indent == 0 && strings.endsWithComptime(trimmed, ":")) {
            section = 0;
            cur_meta_dep = "";
            const header = unquote(trimmed[0 .. trimmed.len - 1]);
            if (strings.eqlComptime(header, "__metadata")) {
                in_metadata = true;
                current_idx = null;
                continue;
            }
            in_metadata = false;
            specs_buf.clearRetainingCapacity();
            // Yarn splits on ',' and trims spaces between descriptors
            let raw_parts = std.array_list.Managed(string).init(allocator);
            defer raw_parts.deinit();
            let sp_it = std.mem.splitScalar(u8, header, ',');
            while (sp := sp_it.next()) {
                raw_parts.append(sp)?;
            }
            let pi: usize = 0;
            while (pi < raw_parts.items.len) : (pi += 1) {
                let desc = raw_parts.items[pi];
                if (pi > 0) desc = std.mem.trimLeft(u8, desc, " ");
                if (pi + 1 < raw_parts.items.len) desc = std.mem.trimRight(u8, desc, " ");
                if (desc.len == 0) continue;
                specs_buf.append(desc)?;
            }
            const specs_copy = unsafe { allocator.dupe(string, specs_buf.items) }?;
            entries.append(BerryEntry{
                kind: .package,
                specs: specs_copy,
                name: "",
                reference: "",
                version: "",
                resolution: "",
                conditions: "",
                deps: std.array_list.Managed(BerryDepPair).init(allocator),
                peer_deps: std.array_list.Managed(BerryDepPair).init(allocator),
                opt_deps: std.array_list.Managed(string).init(allocator),
                opt_peers: std.array_list.Managed(string).init(allocator),
                bins: std.array_list.Managed(BerryDepPair).init(allocator),
                package_id: Install.invalid_package_id,
            })?;
            current_idx = entries.items.len - 1;
            continue;
        }

        if (in_metadata) continue;
        const idx = current_idx ?? continue;
        let entry = unsafe { &entries.items[idx] };

        if (indent == 2) {
            section = 0;
            cur_meta_dep = "";
            if (strings.eqlComptime(trimmed, "dependencies:")) {
                section = 1;
            } else if (strings.eqlComptime(trimmed, "peerDependencies:")) {
                section = 2;
            } else if (strings.eqlComptime(trimmed, "dependenciesMeta:")) {
                section = 3;
            } else if (strings.eqlComptime(trimmed, "peerDependenciesMeta:")) {
                section = 4;
            } else if (strings.eqlComptime(trimmed, "bin:")) {
                section = 5;
            } else if (colon := findKeyColon(trimmed)) {
                const key = unquote(trimmed[0..colon]);
                const val = unquote(trimmed[colon + 1 ..]);
                if (strings.eqlComptime(key, "version")) {
                    entry.version = val;
                } else if (strings.eqlComptime(key, "resolution")) {
                    entry.resolution = val;
                } else if (strings.eqlComptime(key, "conditions")) {
                    entry.conditions = val;
                }
            }
        } else if (indent == 4 && section != 0) {
            if (section == 3 || section == 4) {
                if (strings.endsWithComptime(trimmed, ":")) {
                    cur_meta_dep = unquote(trimmed[0 .. trimmed.len - 1]);
                }
            } else if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                if (section == 1) {
                    entry.deps.append(BerryDepPair{ name: k, range: v })?;
                } else if (section == 2) {
                    entry.peer_deps.append(BerryDepPair{ name: k, range: v })?;
                } else if (section == 5) {
                    entry.bins.append(BerryDepPair{ name: k, range: v })?;
                }
            }
        } else if (indent == 6 && (section == 3 || section == 4) && cur_meta_dep.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                if (strings.eqlComptime(k, "optional") && strings.eqlComptime(v, "true")) {
                    if (section == 3) {
                        entry.opt_deps.append(cur_meta_dep)?;
                    } else {
                        entry.opt_peers.append(cur_meta_dep)?;
                    }
                }
            }
        }
    }
    return entries;
}

fn checkPackageRegistry(
    manager: *Install.PackageManager,
    scratch: Allocator,
    pkg_name: string,
    yarnrc: *const YarnRc,
): !string {
    const configured = registryWithoutAuth(scratch, manager.scopeForPackageName(pkg_name).url.href);
    if (pkg_name.len == 0) return configured;
    let scope: string = "";
    if (pkg_name[0] == '@') {
        if (slash := std.mem.indexOfScalar(u8, pkg_name, '/')) {
            scope = pkg_name[1..slash];
        }
    }
    let yarn_reg_opt: string? = null;
    if (scope.len > 0) {
        if (sr := yarnrc.scope_registries.get(scope)) {
            yarn_reg_opt = sr;
        } else if (strings.eqlComptime(scope, "jsr")) {
            yarn_reg_opt = "https://npm.jsr.io";
        }
    }
    if (yarn_reg_opt == null && yarnrc.has_default) {
        yarn_reg_opt = yarnrc.default_reg;
    }
    const yarn_reg = yarn_reg_opt ?? return configured;
    if (strings.containsComptime(yarn_reg, "${")) {
        return fail(manager, "yarn's registry for \"{s}\" uses an environment variable (\"{s}\"); bun cannot tell if it is the registry bun is configured with", .{ pkg_name, redactUrlPassword(scratch, yarn_reg) });
    }
    const yarn_clean = strings.withoutTrailingSlash(registryWithoutAuth(scratch, yarn_reg));
    const conf_clean = strings.withoutTrailingSlash(configured);
    const yarn_canon = if (strings.eqlComptime(yarn_clean, "https://registry.yarnpkg.com"))
        strings.withoutTrailingSlash(Npm.Registry.default_url)
    else
        yarn_clean;
    const conf_canon = if (strings.eqlComptime(conf_clean, "https://registry.yarnpkg.com"))
        strings.withoutTrailingSlash(Npm.Registry.default_url)
    else
        conf_clean;
    if (strings.eql(yarn_canon, conf_canon)) {
        return configured;
    }
    return fail(
        manager,
        "yarn fetches \"{s}\" from {s} and bun is configured to fetch it from {s}; add the registry to bunfig.toml or .npmrc",
        .{ pkg_name, redactUrlPassword(scratch, yarn_reg), redactUrlPassword(scratch, configured) },
    );
}

fn buildTarballUrl(scratch: Allocator, registry: string, pkg_name: string, raw_ver: string): !string {
    const reg = strings.withoutTrailingSlash(registry);
    const base = if (slash := std.mem.lastIndexOfScalar(u8, pkg_name, '/'))
        pkg_name[slash + 1 ..]
    else
        pkg_name;
    return std.fmt.allocPrint(scratch, "{s}/{s}/-/{s}-{s}.tgz", .{ reg, pkg_name, base, raw_ver });
}

fn matchesWorkspacePatterns(patterns: []const string, ws_path: string): bool {
    let rel = strings.withoutTrailingSlash(ws_path);
    if (strings.hasPrefixComptime(rel, "./")) rel = rel[2..];
    let matched = false;
    for (pat_raw of patterns) {
        const is_neg = pat_raw.len > 0 && pat_raw[0] == '!';
        let pat = strings.withoutTrailingSlash(if (is_neg) pat_raw[1..] else pat_raw);
        if (strings.hasPrefixComptime(pat, "./")) pat = pat[2..];
        if (strings.eql(pat, rel) || bun.glob.match(pat, rel) == .match) {
            matched = !is_neg;
        }
    }
    return matched;
}

fn appendDependency(
    lockfile: *Lockfile,
    allocator: Allocator,
    log: *logger.Log,
    name: string,
    spec: string,
    behavior: Dependency.Behavior,
)! {
    let string_buf = lockfile.stringBuf();
    const nh = stringHash(name);
    const ns = string_buf.appendWithHash(name, nh)?;
    const stripped = stripNpmProtocol(spec);
    const vs = string_buf.append(stripped)?;
    const sliced = vs.sliced(lockfile.buffers.string_bytes.items);
    let pv = Dependency.parse(allocator, ns, nh, sliced.slice, &sliced, log, null) ?? Dependency.Version.zeroed;
    pv.literal = vs;
    lockfile.buffers.dependencies.append(allocator, Dependency{
        name: ns,
        name_hash: nh,
        version: pv,
        behavior: behavior,
    })?;
}

fn collectOptionalPeerNames(scratch: Allocator, manifest: bun.ast.Expr): !std.array_list.Managed(string) {
    let out = std.array_list.Managed(string).init(scratch);
    if (meta := manifest.asProperty("peerDependenciesMeta")) {
        if (meta.expr.data == .e_object) {
            for (prop of meta.expr.data.e_object.properties.slice()) {
                const k = prop.key?.asString(scratch) ?? continue;
                const val = prop.value ?? continue;
                if (val.data == .e_object) {
                    if (opt_p := val.asProperty("optional")) {
                        if (opt_p.expr.data == .e_boolean && opt_p.expr.data.e_boolean.value) {
                            out.append(k)?;
                        }
                    }
                }
            }
        }
    }
    return out;
}

fn isBeingAdded(
    manager: *Install.PackageManager,
    lockfile: *const Lockfile,
    scratch: Allocator,
    descriptor_to_entry: *const bun.StringHashMap(usize),
    name: string,
    spec: string,
): bool {
    if (manager.update_requests.len == 0) return false;
    let matched_req = false;
    for (req of manager.update_requests) {
        if (req.name.len == 0) {
            const lit = req.version.literal.slice(lockfile.buffers.string_bytes.items);
            if (strings.eql(lit, name) || strings.eql(lit, spec)) {
                matched_req = true;
                break;
            }
        } else if (strings.eql(req.name, name)) {
            matched_req = true;
            break;
        }
    }
    if (!matched_req) return false;
    const k1 = std.fmt.allocPrint(scratch, "{s}@{s}", .{ name, spec }) catch return false;
    const k2 = std.fmt.allocPrint(scratch, "{s}@npm:{s}", .{ name, spec }) catch return false;
    return !descriptor_to_entry.contains(k1) && !descriptor_to_entry.contains(k2);
}

fn appendManifestDependencies(
    manager: *Install.PackageManager,
    lockfile: *Lockfile,
    allocator: Allocator,
    scratch: Allocator,
    log: *logger.Log,
    pkg: *Lockfile.Package,
    manifest: bun.ast.Expr,
    is_root: bool,
    workspaces: []const WorkspaceInfo,
    rewrites: *std.array_list.Managed(RewriteEntry),
    original_specs: *OriginalSpecs,
    descriptor_to_entry: *const bun.StringHashMap(usize),
)! {
    const off: u32 = @as(u32, @intCast(lockfile.buffers.dependencies.items.len));
    const optional_peers = collectOptionalPeerNames(scratch, manifest)?;
    let seen = bun.StringHashMap(DependencyID).init(scratch);
    let yarn_ranges = bun.StringHashMap(string).init(scratch);
    let in_dev = bun.StringHashMap(void).init(scratch);
    let declared = bun.StringHashMap(string).init(scratch);
    let several_ranges = bun.StringHashMap(void).init(scratch);

    const group_names: [4]string = [ "dependencies", "devDependencies", "optionalDependencies", "peerDependencies" ];
    const group_behaviors: [4]Dependency.Behavior = [
        .{ prod: true },
        .{ dev: true },
        .{ optional: true },
        .{ peer: true },
    ];

    let gi: usize = 0;
    while (gi < 4) : (gi += 1) {
        if (sec := manifest.asProperty(group_names[gi])) {
            if (sec.expr.data == .e_object) {
                for (prop of sec.expr.data.e_object.properties.slice()) {
                    const name = prop.key?.asString(scratch) ?? continue;
                    let spec = prop.value?.asString(scratch) ?? "";
                    if (isBeingAdded(manager, lockfile, scratch, descriptor_to_entry, name, spec)) continue;

                    let behavior = group_behaviors[gi];
                    let replaces: DependencyID? = null;
                    if (behavior.peer) {
                        if (strSliceContains(optional_peers.items, name)) {
                            behavior.optional = true;
                        }
                    } else {
                        if (existing_id := seen.get(name)) {
                            if (is_root && behavior.optional) {
                                replaces = existing_id;
                            }
                            if (first := declared.get(name)) {
                                if (!strings.eql(first, spec)) {
                                    several_ranges.put(name, undefined)?;
                                }
                            }
                        } else {
                            seen.put(name, @as(DependencyID, @intCast(lockfile.buffers.dependencies.items.len)))?;
                            declared.put(name, spec)?;
                        }
                        if (behavior.dev) {
                            in_dev.put(name, undefined)?;
                            yarn_ranges.put(name, spec)?;
                        } else if (!in_dev.contains(name)) {
                            yarn_ranges.put(name, spec)?;
                        }
                    }

                    if (new_spec := yarnOnlyRangeForBun(scratch, name, spec)?) {
                        addRewrite(rewrites, name, spec, new_spec)?;
                        spec = new_spec;
                    }
                    appendDependency(lockfile, allocator, log, name, spec, behavior)?;
                    if (existing := replaces) {
                        * = lockfile.buffers.dependencies.swapRemove(existing);
                    }
                }
            }
        }
    }

    // Peers listed only in peerDependenciesMeta
    const peer_sec = manifest.asProperty("peerDependencies");
    for (op_name of optional_peers.items) {
        let in_peers = false;
        if (ps := peer_sec) {
            if (ps.expr.data == .e_object && ps.expr.asProperty(op_name) != null) {
                in_peers = true;
            }
        }
        if (!in_peers) {
            appendDependency(lockfile, allocator, log, op_name, "*", .{ peer: true, optional: true })?;
        }
    }

    // Root -> workspace edges
    if (is_root) {
        let string_buf = lockfile.stringBuf();
        for (ws of workspaces) {
            const nh = stringHash(ws.name);
            const ns = string_buf.appendWithHash(ws.name, nh)?;
            const ws_s = string_buf.append(ws.path)?;
            const ws_lit = string_buf.append(std.fmt.allocPrint(scratch, "workspace:{s}", .{ws.path})?)?;
            lockfile.buffers.dependencies.append(allocator, Dependency{
                name: ns,
                name_hash: nh,
                version: Dependency.Version{
                    tag: .workspace,
                    literal: ws_lit,
                    value: .{ workspace: ws_s },
                },
                behavior: .{ workspace: true },
            })?;
        }
    }

    const total_len: u32 = @as(u32, @intCast(lockfile.buffers.dependencies.items.len)) - off;
    pkg.dependencies = .{ off: off, len: total_len };
    pkg.resolutions = .{ off: off, len: total_len };

    const bytes = lockfile.buffers.string_bytes.items;
    let di: u32 = 0;
    while (di < total_len) : (di += 1) {
        const dep_id = @as(DependencyID, off + di);
        const dep = lockfile.buffers.dependencies.items[dep_id];
        if (dep.behavior.peer || dep.behavior.workspace) continue;
        const d_name = dep.name.slice(bytes);
        const yr = yarn_ranges.get(d_name) ?? continue;
        if (!strings.eql(yr, dep.version.literal.slice(bytes))) {
            original_specs.by_dependency.put(dep_id, yr)?;
        }
        if (several_ranges.contains(d_name)) {
            original_specs.in_several_groups.put(dep_id, undefined)?;
        }
    }
}

fn appendJsonEscapedString(out: *std.array_list.Managed(u8), s: string)! {
    out.append('"')?;
    for (c of s) {
        if (c == '"') {
            out.appendSlice("\\\"")?;
        } else if (c == '\\') {
            out.appendSlice("\\\\")?;
        } else if (c == '\n') {
            out.appendSlice("\\n")?;
        } else if (c == '\r') {
            out.appendSlice("\\r")?;
        } else if (c == '\t') {
            out.appendSlice("\\t")?;
        } else {
            out.append(c)?;
        }
    }
    out.append('"')?;
}

fn jsonStringLessThan(ctx: void, a: string, b: string): bool {
    * = ctx;
    return strings.order(a, b) == .lt;
}

fn appendSortedStringMapJSON(out: *std.array_list.Managed(u8), scratch: Allocator, map: *const bun.StringArrayHashMap(string), indent: string)! {
    let keys = std.array_list.Managed(string).init(scratch);
    let it = map.iterator();
    while (kv := it.next()) {
        keys.append(kv.key_ptr.*)?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(string, keys.items, empty_ctx, jsonStringLessThan);
    out.append('{')?;
    let first = true;
    for (k of keys.items) {
        if (!first) out.append(',')?;
        first = false;
        out.append('\n')?;
        out.appendSlice(indent)?;
        out.appendSlice("  ")?;
        appendJsonEscapedString(out, k)?;
        out.appendSlice(": ")?;
        appendJsonEscapedString(out, map.get(k) ?? "")?;
    }
    out.append('\n')?;
    out.appendSlice(indent)?;
    out.append('}')?;
}

fn findMatchingBrace(contents: string, open_idx: usize, open_ch: u8, close_ch: u8): usize? {
    let depth: usize = 0;
    let in_str = false;
    let i: usize = open_idx;
    while (i < contents.len) : (i += 1) {
        const c = contents[i];
        if (in_str) {
            if (c == '\\' && i + 1 < contents.len) {
                i += 1;
            } else if (c == '"') {
                in_str = false;
            }
            continue;
        }
        if (c == '"') {
            in_str = true;
        } else if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            if (depth == 1) return i;
            if (depth > 0) depth -= 1;
        }
    }
    return null;
}

fn findTopLevelKeyRange(contents: string, target_key: string): ([2]usize)? {
    // Returns [val_start, val_end_inclusive] of a top-level property in JSON object
    let i: usize = 0;
    while (i < contents.len && contents[i] != '{') : (i += 1) {}
    if (i >= contents.len) return null;
    i += 1;
    let depth: usize = 1;
    while (i < contents.len) {
        while (i < contents.len && (contents[i] == ' ' || contents[i] == '\t' || contents[i] == '\r' || contents[i] == '\n' || contents[i] == ',')) : (i += 1) {}
        if (i >= contents.len) break;
        if (contents[i] == '}') break;
        if (depth == 1 && contents[i] == '"') {
            const k_start = i + 1;
            i += 1;
            while (i < contents.len) : (i += 1) {
                if (contents[i] == '\\' && i + 1 < contents.len) {
                    i += 1;
                } else if (contents[i] == '"') {
                    break;
                }
            }
            if (i >= contents.len) break;
            const key = contents[k_start..i];
            i += 1;
            while (i < contents.len && (contents[i] == ' ' || contents[i] == '\t' || contents[i] == '\r' || contents[i] == '\n')) : (i += 1) {}
            if (i >= contents.len || contents[i] != ':') continue;
            i += 1;
            while (i < contents.len && (contents[i] == ' ' || contents[i] == '\t' || contents[i] == '\r' || contents[i] == '\n')) : (i += 1) {}
            if (i >= contents.len) break;
            const val_start = i;
            let val_end = i;
            if (contents[i] == '{') {
                val_end = findMatchingBrace(contents, i, '{', '}') ?? return null;
                i = val_end + 1;
            } else if (contents[i] == '[') {
                val_end = findMatchingBrace(contents, i, '[', ']') ?? return null;
                i = val_end + 1;
            } else if (contents[i] == '"') {
                i += 1;
                while (i < contents.len) : (i += 1) {
                    if (contents[i] == '\\' && i + 1 < contents.len) {
                        i += 1;
                    } else if (contents[i] == '"') {
                        break;
                    }
                }
                val_end = i;
                if (i < contents.len) i += 1;
            } else {
                while (i < contents.len && contents[i] != ',' && contents[i] != '}' && contents[i] != '\n' && contents[i] != '\r') : (i += 1) {}
                val_end = if (i > val_start) i - 1 else val_start;
            }
            if (strings.eql(key, target_key)) {
                return [val_start, val_end];
            }
            continue;
        }
        i += 1;
    }
    return null;
}

fn rewriteSectionRangesJSON(
    allocator: Allocator,
    contents: string,
    rewrites: []const RewriteEntry,
): !string? {
    if (rewrites.len == 0) return null;
    const sections: [5]string = [ "dependencies", "devDependencies", "optionalDependencies", "peerDependencies", "resolutions" ];
    let cur = contents;
    let changed = false;
    for (sec_name of sections) {
        const range_opt = findTopLevelKeyRange(cur, sec_name);
        const vr = range_opt ?? continue;
        if (vr[0] >= cur.len || cur[vr[0]] != '{') continue;
        const is_res = strings.eqlComptime(sec_name, "resolutions");
        let out = std.array_list.Managed(u8).init(allocator);
        out.appendSlice(cur[0 .. vr[0] + 1])?;
        let sec_changed = false;
        let i: usize = vr[0] + 1;
        const end = vr[1];
        while (i < end) {
            if (cur[i] == '"') {
                const k_start = i + 1;
                let k_end = k_start;
                while (k_end < end) : (k_end += 1) {
                    if (cur[k_end] == '\\' && k_end + 1 < end) {
                        k_end += 1;
                    } else if (cur[k_end] == '"') {
                        break;
                    }
                }
                const key = cur[k_start..k_end];
                let after_k = k_end + 1;
                while (after_k < end && (cur[after_k] == ' ' || cur[after_k] == '\t' || cur[after_k] == '\r' || cur[after_k] == '\n')) : (after_k += 1) {}
                if (after_k < end && cur[after_k] == ':') {
                    let v_pos = after_k + 1;
                    while (v_pos < end && (cur[v_pos] == ' ' || cur[v_pos] == '\t' || cur[v_pos] == '\r' || cur[v_pos] == '\n')) : (v_pos += 1) {}
                    if (v_pos < end && cur[v_pos] == '"') {
                        const v_start = v_pos + 1;
                        let v_end = v_start;
                        while (v_end < end) : (v_end += 1) {
                            if (cur[v_end] == '\\' && v_end + 1 < end) {
                                v_end += 1;
                            } else if (cur[v_end] == '"') {
                                break;
                            }
                        }
                        const val = cur[v_start..v_end];
                        let match_name = key;
                        if (is_res) {
                            if (rk := resolutionKeyParts(key)) {
                                match_name = splitDescriptor(rk.pattern)[0];
                            }
                        }
                        let replacement: string? = null;
                        for (rw of rewrites) {
                            if (strings.eql(rw.name, match_name) && strings.eql(rw.from_spec, val)) {
                                replacement = rw.to_spec;
                                break;
                            }
                        }
                        if (rep := replacement) {
                            out.appendSlice(cur[i..v_pos])?;
                            appendJsonEscapedString(&out, rep)?;
                            i = v_end + 1;
                            sec_changed = true;
                            continue;
                        }
                    }
                }
                out.appendSlice(cur[i .. k_end + 1])?;
                i = k_end + 1;
                continue;
            }
            out.append(cur[i])?;
            i += 1;
        }
        out.appendSlice(cur[end..])?;
        if (sec_changed) {
            cur = out.items;
            changed = true;
        } else {
            out.deinit();
        }
    }
    return if (changed) cur else null;
}

fn appendTopLevelPropertyJSON(allocator: Allocator, contents: string, prop_name: string, val_json: string): !string? {
    let close_idx = contents.len;
    while (close_idx > 0) : (close_idx -= 1) {
        if (contents[close_idx - 1] == '}') {
            close_idx -= 1;
            break;
        }
    }
    if (close_idx == 0) return null;
    let trim_end = close_idx;
    while (trim_end > 0 && (contents[trim_end - 1] == ' ' || contents[trim_end - 1] == '\t' || contents[trim_end - 1] == '\r' || contents[trim_end - 1] == '\n')) : (trim_end -= 1) {}
    const needs_comma = trim_end > 0 && contents[trim_end - 1] != '{' && contents[trim_end - 1] != ',';
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(contents[0..trim_end])?;
    if (needs_comma) out.append(',')?;
    out.appendSlice("\n  ")?;
    appendJsonEscapedString(&out, prop_name)?;
    out.appendSlice(": ")?;
    out.appendSlice(val_json)?;
    out.append('\n')?;
    out.appendSlice(contents[close_idx..])?;
    return out.items;
}

fn mergePatchedDependenciesJSON(allocator: Allocator, contents: string, patched: []const PatchedPair): !string? {
    if (patched.len == 0) return null;
    let to_add = std.array_list.Managed(PatchedPair).init(allocator);
    defer to_add.deinit();
    const existing_pd = findTopLevelKeyRange(contents, "patchedDependencies");
    for (p of patched) {
        if (pd := existing_pd) {
            const quoted_key = std.fmt.allocPrint(allocator, "\"{s}\"", .{p.key})?;
            if (std.mem.indexOf(u8, contents[pd[0] .. pd[1] + 1], quoted_key) != null) continue;
        }
        to_add.append(p)?;
    }
    if (to_add.items.len == 0) return null;

    if (pd := existing_pd) {
        if (pd[0] < contents.len && contents[pd[0]] == '{') {
            const close_idx = pd[1];
            let trim_end = close_idx;
            while (trim_end > pd[0] + 1 && (contents[trim_end - 1] == ' ' || contents[trim_end - 1] == '\t' || contents[trim_end - 1] == '\r' || contents[trim_end - 1] == '\n')) : (trim_end -= 1) {}
            const needs_comma = trim_end > pd[0] + 1 && contents[trim_end - 1] != ',';
            let out = std.array_list.Managed(u8).init(allocator);
            out.appendSlice(contents[0..trim_end])?;
            if (needs_comma) out.append(',')?;
            let idx: usize = 0;
            while (idx < to_add.items.len) : (idx += 1) {
                if (idx > 0) out.append(',')?;
                out.appendSlice("\n    ")?;
                appendJsonEscapedString(&out, to_add.items[idx].key)?;
                out.appendSlice(": ")?;
                appendJsonEscapedString(&out, to_add.items[idx].path)?;
            }
            out.appendSlice("\n  ")?;
            out.appendSlice(contents[close_idx..])?;
            return out.items;
        }
    }

    let val_buf = std.array_list.Managed(u8).init(allocator);
    val_buf.append('{')?;
    let idx: usize = 0;
    while (idx < to_add.items.len) : (idx += 1) {
        if (idx > 0) val_buf.append(',')?;
        val_buf.appendSlice("\n    ")?;
        appendJsonEscapedString(&val_buf, to_add.items[idx].key)?;
        val_buf.appendSlice(": ")?;
        appendJsonEscapedString(&val_buf, to_add.items[idx].path)?;
    }
    val_buf.appendSlice("\n  }")?;
    return appendTopLevelPropertyJSON(allocator, contents, "patchedDependencies", val_buf.items);
}

fn mergeCatalogsIntoPackageJSON(
    allocator: Allocator,
    scratch: Allocator,
    contents: string,
    parsed_root: bun.ast.Expr,
    yarnrc: *const YarnRc,
): !string? {
    const default_cat = yarnrc.catalogs.get("");
    let has_default = false;
    if (dc := default_cat) {
        if (dc.count() > 0) has_default = true;
    }
    let named_groups = std.array_list.Managed(string).init(scratch);
    let cit = yarnrc.catalogs.iterator();
    while (kv := cit.next()) {
        if (kv.key_ptr.len > 0 && kv.value_ptr.count() > 0) {
            named_groups.append(kv.key_ptr.*)?;
        }
    }
    if (!has_default && named_groups.items.len == 0) return null;
    const empty_ctx: void = undefined;
    std.mem.sort(string, named_groups.items, empty_ctx, jsonStringLessThan);

    let has_existing_cat = parsed_root.asProperty("catalog") != null;
    let has_existing_cats = parsed_root.asProperty("catalogs") != null;
    if (ws := parsed_root.asProperty("workspaces")) {
        if (ws.expr.data == .e_object) {
            if (ws.expr.asProperty("catalog") != null) has_existing_cat = true;
            if (ws.expr.asProperty("catalogs") != null) has_existing_cats = true;
        }
    }
    const want_default = has_default && !has_existing_cat;
    const want_named = named_groups.items.len > 0 && !has_existing_cats;
    if (!want_default && !want_named) return null;

    let cat_fields = std.array_list.Managed(u8).init(scratch);
    let first_field = true;
    if (want_default) {
        first_field = false;
        cat_fields.appendSlice("\n    \"catalog\": ")?;
        const dc = default_cat.?;
        appendSortedStringMapJSON(&cat_fields, scratch, &dc, "    ")?;
    }
    if (want_named) {
        if (!first_field) cat_fields.append(',')?;
        cat_fields.appendSlice("\n    \"catalogs\": {")?;
        let ni: usize = 0;
        while (ni < named_groups.items.len) : (ni += 1) {
            if (ni > 0) cat_fields.append(',')?;
            const gname = named_groups.items[ni];
            cat_fields.appendSlice("\n      ")?;
            appendJsonEscapedString(&cat_fields, gname)?;
            cat_fields.appendSlice(": ")?;
            const gmap = yarnrc.catalogs.get(gname).?;
            appendSortedStringMapJSON(&cat_fields, scratch, &gmap, "      ")?;
        }
        cat_fields.appendSlice("\n    }")?;
    }

    if (ws_vr := findTopLevelKeyRange(contents, "workspaces")) {
        if (ws_vr[0] < contents.len && contents[ws_vr[0]] == '{') {
            const close_idx = ws_vr[1];
            let trim_end = close_idx;
            while (trim_end > ws_vr[0] + 1 && (contents[trim_end - 1] == ' ' || contents[trim_end - 1] == '\t' || contents[trim_end - 1] == '\r' || contents[trim_end - 1] == '\n')) : (trim_end -= 1) {}
            const needs_comma = trim_end > ws_vr[0] + 1 && contents[trim_end - 1] != ',';
            let out = std.array_list.Managed(u8).init(allocator);
            out.appendSlice(contents[0..trim_end])?;
            if (needs_comma) out.append(',')?;
            out.appendSlice(cat_fields.items)?;
            out.appendSlice("\n  ")?;
            out.appendSlice(contents[close_idx..])?;
            return out.items;
        } else if (ws_vr[0] < contents.len && contents[ws_vr[0]] == '[') {
            // Convert array workspaces: [...] -> { "packages": [...], "catalog": ..., "catalogs": ... }
            let out = std.array_list.Managed(u8).init(allocator);
            out.appendSlice(contents[0..ws_vr[0]])?;
            out.appendSlice("{\n    \"packages\": ")?;
            out.appendSlice(contents[ws_vr[0] .. ws_vr[1] + 1])?;
            out.append(',')?;
            out.appendSlice(cat_fields.items)?;
            out.appendSlice("\n  }")?;
            out.appendSlice(contents[ws_vr[1] + 1 ..])?;
            return out.items;
        }
    }

    let ws_val = std.array_list.Managed(u8).init(scratch);
    ws_val.append('{')?;
    ws_val.appendSlice(cat_fields.items)?;
    ws_val.appendSlice("\n  }")?;
    return appendTopLevelPropertyJSON(allocator, contents, "workspaces", ws_val.items);
}

fn mergePackageExtensionsIntoPackageJSON(
    allocator: Allocator,
    scratch: Allocator,
    contents: string,
    parsed_root: bun.ast.Expr,
    yarnrc: *const YarnRc,
): !string? {
    if (yarnrc.extensions.items.len == 0) return null;
    if (parsed_root.asProperty("packageExtensions") != null) return null;

    let val_buf = std.array_list.Managed(u8).init(scratch);
    val_buf.append('{')?;
    let ei: usize = 0;
    while (ei < yarnrc.extensions.items.len) : (ei += 1) {
        const ext = yarnrc.extensions.items[ei];
        if (ei > 0) val_buf.append(',')?;
        val_buf.appendSlice("\n    ")?;
        let ext_key_out = ext.key;
        if (sp := splitLocator(ext.key)) {
            const stripped_range = stripNpmProtocol(sp[1]);
            if (stripped_range.len != sp[1].len) {
                ext_key_out = std.fmt.allocPrint(scratch, "{s}@{s}", .{ sp[0], stripped_range })?;
            }
        }
        appendJsonEscapedString(&val_buf, ext_key_out)?;
        val_buf.appendSlice(": {")?;
        let first_sec = true;
        if (ext.dependencies.items.len > 0) {
            first_sec = false;
            val_buf.appendSlice("\n      \"dependencies\": {")?;
            let di: usize = 0;
            while (di < ext.dependencies.items.len) : (di += 1) {
                if (di > 0) val_buf.append(',')?;
                val_buf.appendSlice("\n        ")?;
                appendJsonEscapedString(&val_buf, ext.dependencies.items[di].name)?;
                val_buf.appendSlice(": ")?;
                appendJsonEscapedString(&val_buf, ext.dependencies.items[di].range)?;
            }
            val_buf.appendSlice("\n      }")?;
        }
        if (ext.peer_dependencies.items.len > 0) {
            if (!first_sec) val_buf.append(',')?;
            first_sec = false;
            val_buf.appendSlice("\n      \"peerDependencies\": {")?;
            let pi: usize = 0;
            while (pi < ext.peer_dependencies.items.len) : (pi += 1) {
                if (pi > 0) val_buf.append(',')?;
                val_buf.appendSlice("\n        ")?;
                appendJsonEscapedString(&val_buf, ext.peer_dependencies.items[pi].name)?;
                val_buf.appendSlice(": ")?;
                appendJsonEscapedString(&val_buf, ext.peer_dependencies.items[pi].range)?;
            }
            val_buf.appendSlice("\n      }")?;
        }
        if (ext.optional_peers.items.len > 0) {
            if (!first_sec) val_buf.append(',')?;
            val_buf.appendSlice("\n      \"peerDependenciesMeta\": {")?;
            let oi: usize = 0;
            while (oi < ext.optional_peers.items.len) : (oi += 1) {
                if (oi > 0) val_buf.append(',')?;
                val_buf.appendSlice("\n        ")?;
                appendJsonEscapedString(&val_buf, ext.optional_peers.items[oi])?;
                val_buf.appendSlice(": { \"optional\": true }")?;
            }
            val_buf.appendSlice("\n      }")?;
        }
        val_buf.appendSlice("\n    }")?;
    }
    val_buf.appendSlice("\n  }")?;
    return appendTopLevelPropertyJSON(allocator, contents, "packageExtensions", val_buf.items);
}

fn patchedDependencyKey(
    scratch: Allocator,
    lockfile: *const Lockfile,
    name: string,
    pid: PackageID,
): !string? {
    const res = lockfile.packages.items(.resolution)[pid];
    if (res.tag == .root || res.tag == .workspace || res.tag == .folder || res.tag == .symlink) {
        return null;
    }
    const buf = lockfile.buffers.string_bytes.items;
    const out = std.fmt.allocPrint(scratch, "{s}@{f}", .{ name, res.fmt(buf, .posix) })?;
    return out;
}

fn recordAppliedExtensions(
    lockfile: *Lockfile,
    allocator: Allocator,
    pkg_name: string,
    res: Resolution,
    added: []const AppliedExtItem,
)! {
    if (added.len == 0 || res.tag != .npm) return;
    const buf = lockfile.buffers.string_bytes.items;
    const pkg_key = std.fmt.allocPrint(allocator, "{s}@{f}", .{ pkg_name, res.value.npm.version.fmt(buf) })?;
    defer unsafe { allocator.free(pkg_key); }
    const gop = lockfile.package_extensions.applied.getOrPut(allocator, pkg_key)?;
    if (!gop.found_existing) {
        gop.key_ptr.* = unsafe { allocator.dupe(u8, pkg_key) }?;
        gop.value_ptr.* = {};
    }
    for (item of added) {
        const duped = unsafe { allocator.dupe(u8, item.name) }?;
        if (item.kind == 0) {
            gop.value_ptr.dependencies.append(allocator, duped)?;
        } else if (item.kind == 1) {
            gop.value_ptr.peer_dependencies.append(allocator, duped)?;
        } else {
            gop.value_ptr.optional_peers.append(allocator, duped)?;
        }
    }
}

pub fn migrateYarnBerryLockfile(
    lockfile: *Lockfile,
    manager: *Install.PackageManager,
    allocator: Allocator,
    log: *logger.Log,
    data: string,
    dir: bun.FD,
): !LoadResult {
    const meta_ver = parseMetadataVersion(data) ?? return fail(manager, "yarn.lock is missing __metadata.version", .{});
    if (meta_ver < 4 || meta_ver > 10) {
        return fail(manager, "yarn.lock version {d} is not supported", .{meta_ver});
    }

    // Fast YAML / duplicate-key / merge-key / non-mapping / non-scalar dep pre-checks
    {
        let in_meta = false;
        let in_entry = false;
        let in_deps = false;
        let current_header: string = "";
        let seen_res = false;
        let seen_ver = false;
        let seen_deps = false;
        let seen_peers = false;
        let alias_defs: usize = 0;
        let alias_refs: usize = 0;
        let pre_it = std.mem.splitScalar(u8, data, '\n');
        while (raw := pre_it.next()) {
            const line = std.mem.trimRight(u8, raw, "\r");
            const trimmed = std.mem.trim(u8, line, " \t");
            if (trimmed.len == 0 || trimmed[0] == '#') continue;
            if (strings.hasPrefixComptime(trimmed, "- &") || strings.containsComptime(trimmed, ": &")) {
                alias_defs += 1;
            }
            if (strings.containsComptime(trimmed, "*a") || strings.containsComptime(trimmed, "[*") || strings.containsComptime(trimmed, " *")) {
                alias_refs += 1;
            }
            if (strings.hasPrefixComptime(trimmed, "<<:") ||
                strings.eqlComptime(trimmed, "<<") ||
                strings.containsComptime(trimmed, "\"<<\":") ||
                strings.containsComptime(trimmed, "'<<':") ||
                strings.containsComptime(trimmed, "\\x3c\\x3c") ||
                strings.containsComptime(trimmed, "\\x3c\\x3C") ||
                strings.containsComptime(trimmed, "\\x3C\\x3c") ||
                strings.containsComptime(trimmed, "\\x3C\\x3C") ||
                strings.containsComptime(trimmed, "\\u003c\\u003c") ||
                strings.containsComptime(trimmed, "\\u003c\\u003C") ||
                strings.containsComptime(trimmed, "\\u003C\\u003c") ||
                strings.containsComptime(trimmed, "\\u003C\\u003C"))
            {
                return fail(manager, "yarn.lock has a \"{s}\" merge key", .{"<<"});
            }
            let indent: usize = 0;
            while (indent < line.len && line[indent] == ' ') : (indent += 1) {}
            if (indent == 0) {
                in_deps = false;
                seen_res = false;
                seen_ver = false;
                seen_deps = false;
                seen_peers = false;
                if (strings.endsWithComptime(trimmed, ":")) {
                    const hdr = trimmed[0 .. trimmed.len - 1];
                    in_meta = strings.eqlComptime(hdr, "__metadata");
                    in_entry = !in_meta;
                    current_header = unquote(hdr);
                } else if (colon := findKeyColon(trimmed)) {
                    const val_after = std.mem.trim(u8, trimmed[colon + 1 ..], " \t");
                    const key_part = unquote(trimmed[0..colon]);
                    if (val_after.len > 0 && !strings.hasPrefixComptime(val_after, "{") && !strings.hasPrefixComptime(val_after, "[")) {
                        return fail(manager, "yarn.lock entry \"{s}\" is not a mapping", .{key_part});
                    }
                    return fail(manager, "yarn.lock is not valid YAML", .{});
                } else {
                    return fail(manager, "yarn.lock is not valid YAML", .{});
                }
            } else if (indent == 2 && in_entry) {
                in_deps = false;
                if (strings.eqlComptime(trimmed, "dependencies:")) {
                    if (seen_deps) return fail(manager, "yarn.lock has the key \"dependencies\" more than once in one mapping", .{});
                    seen_deps = true;
                    in_deps = true;
                } else if (strings.eqlComptime(trimmed, "peerDependencies:")) {
                    if (seen_peers) return fail(manager, "yarn.lock has the key \"peerDependencies\" more than once in one mapping", .{});
                    seen_peers = true;
                    in_deps = true;
                } else if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                    const key = unquote(trimmed[0..colon]);
                    if (strings.eqlComptime(key, "resolution")) {
                        if (seen_res) return fail(manager, "yarn.lock has the key \"resolution\" more than once in one mapping", .{});
                        seen_res = true;
                    } else if (strings.eqlComptime(key, "version")) {
                        if (seen_ver) return fail(manager, "yarn.lock has the key \"version\" more than once in one mapping", .{});
                        seen_ver = true;
                    }
                }
            } else if (indent == 4 && in_entry && in_deps) {
                if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                    const val = std.mem.trim(u8, trimmed[colon + 1 ..], " \t");
                    if (val.len == 0 || val[0] == '[' || val[0] == '{') {
                        const header_name = splitDescriptor(current_header)[0];
                        return fail(manager, "yarn.lock entry \"{s}\" has a dependency that is not a string", .{header_name});
                    }
                }
            }
        }
        if (alias_defs > 10 && alias_refs > 10) {
            return fail(manager, "yarn.lock is not valid YAML", .{});
        }
    }

    let scratch_arena = std.heap.ArenaAllocator.init(allocator);
    const _guard_arena = DeinitGuard<@TypeOf(scratch_arena)>{ target: unsafe { &scratch_arena } };
    const scratch = scratch_arena.allocator();

    // Read .yarnrc.yml (env -> project -> ancestors -> HOME)
    const init_env_reg = manager.env.get("YARN_NPM_REGISTRY_SERVER") ?? "";
    const init_env_tw: bool? = if (tw_s := manager.env.get("YARN_ENABLE_TRANSPARENT_WORKSPACES")) yarnBool(tw_s) else null;
    let yarnrc = YarnRc{
        catalogs: bun.StringArrayHashMap(bun.StringArrayHashMap(string)).init(scratch),
        default_reg: init_env_reg,
        has_default: init_env_reg.len > 0,
        scope_registries: bun.StringHashMap(string).init(scratch),
        extensions: std.array_list.Managed(YarnRcExt).init(scratch),
        transparent_workspaces: init_env_tw,
    };

    const rc_filename = manager.env.get("YARN_RC_FILENAME") ?? ".yarnrc.yml";
    const rc_filename_z = scratch.dupeZ(u8, rc_filename)?;
    const rc_open = bun.sys.File.openat(dir, rc_filename_z, bun.O.RDONLY, 0);
    if (rc_open == .result) {
        let rc_fd = rc_open.result;
        const _guard_rc = CloseGuard<@TypeOf(rc_fd)>{ target: unsafe { &rc_fd } };
        const rc_data = rc_fd.readToEnd(scratch).unwrap() catch return fail(manager, "could not read {s}", .{rc_filename});
        parseYarnRc(manager, scratch, rc_data, rc_filename, &yarnrc, true)?;
    } else if (rc_open == .err) {
        const errno = rc_open.err.getErrno();
        if (errno != .NOENT && errno != .NOTDIR) {
            return fail(manager, "could not read {s}", .{rc_filename});
        }
    }
    {
        let rc_dir_buf: bun.PathBuffer = undefined;
        let read_home = false;
        const home_opt = manager.env.get(if (Environment.isWindows) "USERPROFILE" else "HOME");
        if (dir_path := (bun.getFdPath(dir, &rc_dir_buf) catch null)) {
            let cur_opt = std.fs.path.dirname(dir_path);
            while (cur := cur_opt) {
                if (home_dir := home_opt) {
                    if (strings.eql(strings.withoutTrailingSlash(cur), strings.withoutTrailingSlash(home_dir))) {
                        read_home = true;
                    }
                }
                const p_parts: [2]string = [ cur, rc_filename ];
                const rc_path = std.fs.path.joinZ(scratch, &p_parts) catch break;
                const parent_open = bun.sys.File.openat(.cwd(), rc_path, bun.O.RDONLY, 0);
                if (parent_open == .result) {
                    let p_fd = parent_open.result;
                    const _guard_p = CloseGuard<@TypeOf(p_fd)>{ target: unsafe { &p_fd } };
                    if (p_data := (p_fd.readToEnd(scratch).unwrap() catch null)) {
                        parseYarnRc(manager, scratch, p_data, rc_path, &yarnrc, false)?;
                    }
                }
                const next = std.fs.path.dirname(cur);
                if (next != null && strings.eql(next.?, cur)) break;
                cur_opt = next;
            }
        }
        if (!read_home) {
            if (home_dir := home_opt) {
                if (home_dir.len > 0) {
                    const h_parts: [2]string = [ home_dir, rc_filename ];
                    const home_rc = std.fs.path.joinZ(scratch, &h_parts) catch "";
                    if (home_rc.len > 0) {
                        const home_open = bun.sys.File.openat(.cwd(), home_rc, bun.O.RDONLY, 0);
                        if (home_open == .result) {
                            let h_fd = home_open.result;
                            const _guard_h = CloseGuard<@TypeOf(h_fd)>{ target: unsafe { &h_fd } };
                            if (h_data := (h_fd.readToEnd(scratch).unwrap() catch null)) {
                                parseYarnRc(manager, scratch, h_data, home_rc, &yarnrc, false)?;
                            }
                        }
                    }
                }
            }
        }
    }
    validateAndResolveYarnRcExtensions(manager, &yarnrc)?;

    let entries = parseBerryEntries(allocator, data)?;
    const _guard_entries = BerryEntriesGuard{ allocator: allocator, list: unsafe { &entries } };

    lockfile.initEmpty(allocator);
    Install.initializeStore();
    bun.analytics.Features.yarn_migration += 1;
    const silent = manager.options.log_level == .silent;

    // Populate lockfile.catalogs from .yarnrc.yml so catalog: ranges resolve
    {
        let string_buf = lockfile.stringBuf();
        let git = yarnrc.catalogs.iterator();
        while (gkv := git.next()) {
            const group_name = gkv.key_ptr.*;
            let nit = gkv.value_ptr.iterator();
            while (nkv := nit.next()) {
                const dep_name_str = nkv.key_ptr.*;
                const dep_range = nkv.value_ptr.*;
                const nh = stringHash(dep_name_str);
                const dep_name = string_buf.appendWithHash(dep_name_str, nh)?;
                const ver_s = string_buf.append(dep_range)?;
                const sliced = ver_s.sliced(lockfile.buffers.string_bytes.items);
                const parsed_dep = Dependency.parse(allocator, dep_name, nh, sliced.slice, &sliced, log, null) ?? continue;
                const dep = Dependency{
                    name: dep_name,
                    name_hash: nh,
                    version: parsed_dep,
                    behavior: .{},
                };
                const group_str = string_buf.append(group_name)?;
                let map = lockfile.catalogs.getOrPutGroup(lockfile, group_str)?;
                map.putContext(allocator, dep_name, dep, String.arrayHashContext(lockfile, null))?;
            }
        }
    }

    // -- 1. Index the lockfile entries ----------------------------------------
    let descriptor_to_entry = bun.StringHashMap(usize).init(scratch);
    let locator_to_entry = bun.StringHashMap(usize).init(scratch);
    let lockfile_workspaces = bun.StringArrayHashMap(usize).init(scratch);

    let ei: usize = 0;
    while (ei < entries.items.len) : (ei += 1) {
        let entry = unsafe { &entries.items[ei] };
        const first_spec = if (entry.specs.len > 0) entry.specs[0] else "";
        if (entry.resolution.len == 0) {
            return fail(manager, "yarn.lock entry \"{s}\" has no resolution", .{first_spec});
        }
        const loc = splitLocator(entry.resolution) ?? return fail(manager, "yarn.lock entry \"{s}\" has an invalid resolution \"{s}\"", .{ first_spec, entry.resolution });
        if (loc[0].len == 0) {
            return fail(manager, "yarn.lock entry \"{s}\" has an invalid resolution \"{s}\"", .{ first_spec, entry.resolution });
        }
        entry.name = loc[0];
        entry.reference = loc[1];
        if (strings.hasPrefixComptime(entry.reference, "workspace:")) {
            entry.kind = .workspace;
            const ws_p = entry.reference["workspace:".len..];
            lockfile_workspaces.put(ws_p, ei)?;
        } else if (strings.hasPrefixComptime(entry.reference, "patch:")) {
            entry.kind = .patch;
        } else {
            entry.kind = .package;
        }

        for (desc of entry.specs) {
            const gop = descriptor_to_entry.getOrPut(desc)?;
            if (gop.found_existing) {
                return fail(manager, "yarn.lock has more than one entry for \"{s}\"", .{desc});
            }
            gop.value_ptr.* = ei;
        }
        const lk = locatorKey(scratch, entry.name, entry.reference)?;
        locator_to_entry.put(lk, ei)?;
    }

    const root_entry = lockfile_workspaces.get(".") ?? return fail(manager, "yarn.lock has no root workspace entry (\"@workspace:.\")", .{});

    // -- 2. Root + workspaces from disk ---------------------------------------
    let root_contents: string = "";
    let root_pkg_path: string = "";
    let root_manifest: bun.ast.Expr = undefined;
    let workspace_patterns = std.array_list.Managed(string).init(scratch);
    let workspaces = std.array_list.Managed(WorkspaceInfo).init(scratch);
    let resolutions = std.array_list.Managed(ResRule).init(scratch);

    {
        let pkg_fd = bun.sys.File.openat(dir, "package.json", bun.O.RDONLY, 0).unwrap() catch return error.InvalidPackageJSON;
        const _guard_fd = CloseGuard<@TypeOf(pkg_fd)>{ target: unsafe { &pkg_fd } };
        root_contents = pkg_fd.readToEnd(scratch).unwrap() catch return error.InvalidPackageJSON;

        let path_buf: bun.PathBuffer = undefined;
        const fd_path = bun.getFdPath(pkg_fd.handle, &path_buf) catch return error.InvalidPackageJSON;
        root_pkg_path = unsafe { scratch.dupe(u8, fd_path) }?;
        const source = logger.Source.initPathString(root_pkg_path, root_contents);
        const parsed = JSON.parsePackageJSONUTF8WithOpts(&source, log, scratch, .{
            is_json: true, allow_comments: true, allow_trailing_commas: true, guess_indentation: true,
        }) catch return error.InvalidPackageJSON;
        root_manifest = parsed.root;

        if (res_sec := root_manifest.asProperty("resolutions")) {
            if (res_sec.expr.data == .e_object) {
                for (prop of res_sec.expr.data.e_object.properties.slice()) {
                    const k = prop.key?.asString(scratch) ?? continue;
                    const v = prop.value?.asString(scratch) ?? continue;
                    if (rk := resolutionKeyParts(k)) {
                        resolutions.append(ResRule{
                            has_parent: rk.has_parent,
                            parent: rk.parent,
                            pattern: rk.pattern,
                            target: v,
                        })?;
                    }
                }
            }
        }

        if (ws_sec := root_manifest.asProperty("workspaces")) {
            const ws_arr_opt: (*bun.ast.E.Array)? = switch (ws_sec.expr.data) {
                .e_array => |arr| arr,
                .e_object => |obj| brk_ws: {
                    if (pkgs_prop := obj.get("packages")) {
                        switch (pkgs_prop.data) {
                            .e_array => |arr| break :brk_ws arr,
                            else => break :brk_ws null,
                        }
                    } else break :brk_ws null;
                },
                else => null,
            };
            if (ws_arr := ws_arr_opt) {
                for (item of ws_arr.items.slice()) {
                    if (pat := item.asString(scratch)) {
                        workspace_patterns.append(pat)?;
                    }
                }
                let ws_map = Lockfile.Package.WorkspaceMap.init(scratch);
                let ws_json_cache: Install.PackageManager.WorkspacePackageJSONCache = {};
                * = ws_map.processNamesArray(scratch, &ws_json_cache, log, ws_arr, &source, ws_sec.expr.loc, null) catch 0;
                let string_buf = lockfile.stringBuf();
                let ws_it = ws_map.map.iterator();
                while (kv := ws_it.next()) {
                    const ws_p = kv.key_ptr.*;
                    const ws_e = kv.value_ptr.*;
                    const ws_nh = stringHash(ws_e.name);
                    lockfile.workspace_paths.put(allocator, ws_nh, string_buf.append(ws_p)?)?;
                    if (ver_str := ws_e.version) {
                        const vp = Semver.Version.parse(Semver.SlicedString.init(ver_str, ver_str));
                        if (vp.valid) {
                            lockfile.workspace_versions.put(allocator, ws_nh, vp.version.min())?;
                        }
                    }
                    workspaces.append(WorkspaceInfo{
                        path: ws_p,
                        name: ws_e.name,
                        version: ws_e.version,
                        pid: Install.invalid_package_id,
                        rewrites: std.array_list.Managed(RewriteEntry).init(scratch),
                    })?;
                }
            }
        }
    }

    // Check every non-root workspace in yarn.lock is in package.json workspaces
    {
        let lw_it = lockfile_workspaces.iterator();
        while (kv := lw_it.next()) {
            const ws_p = kv.key_ptr.*;
            if (strings.eqlComptime(ws_p, ".")) continue;
            let found_ws = false;
            for (ws of workspaces.items) {
                if (strings.eql(ws.path, ws_p)) {
                    found_ws = true;
                    break;
                }
            }
            if (!found_ws && !matchesWorkspacePatterns(workspace_patterns.items, ws_p)) {
                return fail(manager, "yarn.lock workspace \"{s}\" is not one of the package.json \"workspaces\"", .{ws_p});
            }
            if (!found_ws) {
                // Fallback: workspace matched pattern on disk
                const ws_json_rel = std.fmt.allocPrintSentinel(scratch, "{s}/package.json", .{ws_p}, 0)?;
                const ws_open = bun.sys.File.openat(dir, ws_json_rel, bun.O.RDONLY, 0);
                if (ws_open == .result) {
                    let wfd = ws_open.result;
                    const _guard_w = CloseGuard<@TypeOf(wfd)>{ target: unsafe { &wfd } };
                    const wdata = wfd.readToEnd(scratch).unwrap() catch "";
                    const wsrc = logger.Source.initPathString(ws_json_rel, wdata);
                    if (wp := (JSON.parsePackageJSONUTF8WithOpts(&wsrc, log, scratch, .{ is_json: true, allow_comments: true, allow_trailing_commas: true }) catch null)) {
                        let wname = entries.items[kv.value_ptr.*].name;
                        let wver: string? = null;
                        if (np := wp.root.asProperty("name")) {
                            if (s := np.expr.asString(scratch)) wname = s;
                        }
                        if (vp := wp.root.asProperty("version")) {
                            wver = vp.expr.asString(scratch);
                        }
                        let string_buf = lockfile.stringBuf();
                        const wnh = stringHash(wname);
                        lockfile.workspace_paths.put(allocator, wnh, string_buf.append(ws_p)?)?;
                        if (vs := wver) {
                            const pv = Semver.Version.parse(Semver.SlicedString.init(vs, vs));
                            if (pv.valid) lockfile.workspace_versions.put(allocator, wnh, pv.version.min())?;
                        }
                        workspaces.append(WorkspaceInfo{
                            path: ws_p,
                            name: wname,
                            version: wver,
                            pid: Install.invalid_package_id,
                            rewrites: std.array_list.Managed(RewriteEntry).init(scratch),
                        })?;
                    }
                }
            }
        }
    }

    let root_rewrites = std.array_list.Managed(RewriteEntry).init(scratch);
    let original_specs = OriginalSpecs{
        by_dependency: std.AutoHashMap(DependencyID, string).init(scratch),
        in_several_groups: std.AutoHashMap(DependencyID, void).init(scratch),
    };

    // Rewrite yarn-only ranges in resolutions targets too
    for (rule of resolutions.items) {
        const rname = splitDescriptor(rule.pattern)[0];
        if (new_spec := yarnOnlyRangeForBun(scratch, rname, rule.target)?) {
            addRewrite(&root_rewrites, rname, rule.target, new_spec)?;
        }
    }

    // Root package (PackageID 0)
    {
        let root_name: string = "";
        if (np := root_manifest.asProperty("name")) {
            root_name = np.expr.asString(scratch) ?? "";
        }
        let string_buf = lockfile.stringBuf();
        const root_hash = stringHash(root_name);
        let root_pkg = Lockfile.Package{
            name: string_buf.appendWithHash(root_name, root_hash)?,
            name_hash: root_hash,
            resolution: Resolution.init(.{ .root = undefined }),
            dependencies: .{ off: 0, len: 0 },
            resolutions: .{ off: 0, len: 0 },
            @"meta": .{ id: 0, origin: .local },
            bin: Bin.init(),
            scripts: .{},
        };
        appendManifestDependencies(
            manager, lockfile, allocator, scratch, log,
            &root_pkg, root_manifest, true, workspaces.items,
            &root_rewrites, &original_specs, &descriptor_to_entry,
        )?;
        if (bin_p := root_manifest.asProperty("bin")) {
            let sb2 = lockfile.stringBuf();
            root_pkg.bin = Bin.parseAppend(allocator, bin_p.expr, &sb2, &lockfile.buffers.extern_strings)?;
        }
        lockfile.packages.append(allocator, root_pkg)?;
        lockfile.getOrPutID(0, root_hash)?;
        entries.items[root_entry].package_id = 0;
    }

    // Workspace packages from disk
    let ws_file_contents = std.array_list.Managed(string).init(scratch);
    for (*ws of workspaces.items) {
        const ws_json_rel = std.fmt.allocPrintSentinel(scratch, "{s}/package.json", .{ws.path}, 0)?;
        let wfd = bun.sys.File.openat(dir, ws_json_rel, bun.O.RDONLY, 0).unwrap() catch return error.InvalidPackageJSON;
        const _guard_wfd = CloseGuard<@TypeOf(wfd)>{ target: unsafe { &wfd } };
        const wcontents = wfd.readToEnd(scratch).unwrap() catch return error.InvalidPackageJSON;
        ws_file_contents.append(wcontents)?;

        const wsrc = logger.Source.initPathString(ws_json_rel, wcontents);
        const wparsed = JSON.parsePackageJSONUTF8WithOpts(&wsrc, log, scratch, .{
            is_json: true, allow_comments: true, allow_trailing_commas: true, guess_indentation: true,
        }) catch return error.InvalidPackageJSON;

        let string_buf = lockfile.stringBuf();
        const wnh = stringHash(ws.name);
        let ws_pkg = Lockfile.Package{
            name: string_buf.appendWithHash(ws.name, wnh)?,
            name_hash: wnh,
            resolution: Resolution.init(.{ .workspace = string_buf.append(ws.path)? }),
            dependencies: .{},
            resolutions: .{},
            @"meta": .{ id: 0, origin: .local },
            bin: Bin.init(),
            scripts: .{},
        };
        appendManifestDependencies(
            manager, lockfile, allocator, scratch, log,
            &ws_pkg, wparsed.root, false, workspaces.items[0..0],
            &ws.rewrites, &original_specs, &descriptor_to_entry,
        )?;
        if (bin_p := wparsed.root.asProperty("bin")) {
            let sb2 = lockfile.stringBuf();
            ws_pkg.bin = Bin.parseAppend(allocator, bin_p.expr, &sb2, &lockfile.buffers.extern_strings)?;
        }
        const pid = lockfile.appendPackageDedupe(&ws_pkg, lockfile.buffers.string_bytes.items)?;
        ws.pid = pid;
        if (lw_idx := lockfile_workspaces.get(ws.path)) {
            entries.items[lw_idx].package_id = pid;
        }
    }

    // -- 3. Third-party packages ----------------------------------------------
    let entry_of_package = std.AutoHashMap(PackageID, usize).init(scratch);
    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        let entry = unsafe { &entries.items[i] };
        if (entry.kind != .package) continue;
        const name = entry.name;
        const reference = entry.reference;
        const name_hash = stringHash(name);
        const sp = splitReferenceParams(scratch, reference)?;
        const head = sp.head;

        let res: Resolution = undefined;
        let origin: Install.Origin = .npm;

        if (strings.hasPrefixComptime(head, "npm:")) {
            const ver_raw = head[4..];
            let string_buf = lockfile.stringBuf();
            const ver_s = string_buf.append(ver_raw)?;
            const parsed_ver = Semver.Version.parse(ver_s.sliced(lockfile.buffers.string_bytes.items));
            if (!parsed_ver.valid || parsed_ver.wildcard != .none) {
                return fail(manager, "yarn.lock entry \"{s}\" has an invalid version", .{reference});
            }
            const ver = parsed_ver.version.min();
            let url_str: String = String{};
            if (archive_url := findParam(sp.params.items, "__archiveUrl")) {
                const configured = registryWithoutAuth(scratch, manager.scopeForPackageName(name).url.href);
                if (!urlIsUnderRegistry(archive_url, configured)) {
                    * = checkPackageRegistry(manager, scratch, name, &yarnrc)?;
                }
                let sb2 = lockfile.stringBuf();
                url_str = sb2.append(archive_url)?;
            } else {
                const reg = checkPackageRegistry(manager, scratch, name, &yarnrc)?;
                const built = buildTarballUrl(scratch, reg, name, ver_raw)?;
                let sb2 = lockfile.stringBuf();
                url_str = sb2.append(built)?;
            }
            res = Resolution.init(.{ .npm = .{ url: url_str, version: ver } });
            origin = .npm;
        } else if (fp := splitFolderProtocol(head)) {
            const base_opt = ownerDir(scratch, sp.params.items)?;
            const base = base_opt ?? return fail(
                manager,
                "yarn.lock entry \"{s}@{s}\" is a path inside a package that is not a folder of the project",
                .{ name, reference },
            );
            const joined = joinFolder(scratch, base, fp.path)?;
            let string_buf = lockfile.stringBuf();
            if (strings.eqlComptime(fp.protocol, "link:")) {
                const lp = linkPathForLockfile(scratch, joined)?;
                res = Resolution.init(.{ .symlink = string_buf.append(lp)? });
                origin = .local;
            } else if (Dependency.isTarball(joined)) {
                res = Resolution.init(.{ .local_tarball = string_buf.append(joined)? });
                origin = .local;
            } else {
                if (strings.eqlComptime(fp.protocol, "portal:") && !silent) {
                    bun.Output.warn(
                        "migrating \"{s}@portal:{s}\" as \"file:{s}\": folder is copied, not linked (make it a workspace to keep it linked)",
                        .{ name, fp.path, joined },
                    );
                }
                res = Resolution.init(.{ .folder = string_buf.append(joined)? });
                origin = .local;
            }
        } else if (isGitReference(head)) {
            let string_buf = lockfile.stringBuf();
            res = gitResolution(manager, scratch, &string_buf, name, head)?;
            origin = .tarball;
        } else if (strings.hasPrefixComptime(head, "https://") || strings.hasPrefixComptime(head, "http://")) {
            let string_buf = lockfile.stringBuf();
            res = Resolution.init(.{ .remote_tarball = string_buf.append(head)? });
            origin = .tarball;
        } else {
            return fail(manager, "yarn.lock entry \"{s}@{s}\" uses a protocol bun does not support", .{ name, reference });
        }

        let string_buf = lockfile.stringBuf();
        let pkg = Lockfile.Package{
            name: string_buf.appendWithHash(name, name_hash)?,
            name_hash: name_hash,
            resolution: res,
            dependencies: .{},
            resolutions: .{},
            @"meta": .{
                id: 0,
                origin: origin,
                arch: .all,
                os: .all,
                libc: .all,
                man_dir: String{},
                has_install_script: .false,
                integrity: Integrity{},
            },
            bin: Bin.init(),
            scripts: .{},
        };

        if (entry.conditions.len > 0) {
            const c = parseConditions(entry.conditions);
            pkg.@"meta".os = c.os;
            pkg.@"meta".arch = c.cpu;
            if (c.libc != .none) pkg.@"meta".libc = c.libc;
        }

        if (entry.bins.items.len == 1) {
            let sb_b = lockfile.stringBuf();
            pkg.bin = Bin{
                tag: .named_file,
                value: .{ named_file: [ sb_b.append(entry.bins.items[0].name)?, sb_b.append(entry.bins.items[0].range)? ] },
            };
        } else if (entry.bins.items.len > 1) {
            const ext_off: u32 = @as(u32, @intCast(lockfile.buffers.extern_strings.items.len));
            let sb_b = lockfile.stringBuf();
            for (bp of entry.bins.items) {
                const bn = sb_b.appendWithHash(bp.name, stringHash(bp.name))?;
                const bpath = sb_b.appendWithHash(bp.range, stringHash(bp.range))?;
                lockfile.buffers.extern_strings.append(allocator, ExternalString{ value: bn, hash: stringHash(bp.name) })?;
                lockfile.buffers.extern_strings.append(allocator, ExternalString{ value: bpath, hash: stringHash(bp.range) })?;
            }
            const ext_len: u32 = @as(u32, @intCast(lockfile.buffers.extern_strings.items.len)) - ext_off;
            pkg.bin = Bin{
                tag: .map,
                value: .{ map: .{ off: ext_off, len: ext_len } },
            };
        }

        // Entry dependencies + builtin & .yarnrc.yml packageExtensions
        const raw_ver_for_ext = if (entry.version.len > 0) entry.version else if (strings.hasPrefixComptime(head, "npm:")) head[4..] else "";
        const extended = extensionsOf(scratch, &yarnrc, &descriptor_to_entry, name, raw_ver_for_ext)?;
        let added_ext = std.array_list.Managed(AppliedExtItem).init(scratch);

        const dep_off: u32 = @as(u32, @intCast(lockfile.buffers.dependencies.items.len));
        let all_opt_peers = std.array_list.Managed(string).init(scratch);
        for (op of entry.opt_peers.items) all_opt_peers.append(op)?;
        for (op of extended.builtin_optional_peers.items) {
            if (!strSliceContains(all_opt_peers.items, op)) all_opt_peers.append(op)?;
        }
        const own_opt_peers_len = all_opt_peers.items.len;
        for (op of extended.optional_peers.items) {
            if (!strSliceContains(all_opt_peers.items, op)) all_opt_peers.append(op)?;
        }

        for (d of entry.deps.items) {
            const is_opt = strSliceContains(entry.opt_deps.items, d.name);
            const beh = if (is_opt) Dependency.Behavior{ optional: true } else Dependency.Behavior{ prod: true };
            appendDependency(lockfile, allocator, log, d.name, d.range, beh)?;
        }
        for (d of entry.peer_deps.items) {
            let beh = Dependency.Behavior{ peer: true };
            if (strSliceContains(all_opt_peers.items, d.name)) {
                beh.optional = true;
                if (strSliceContains(all_opt_peers.items[own_opt_peers_len..], d.name)) {
                    added_ext.append(AppliedExtItem{ name: d.name, kind: 2 })?;
                }
            }
            appendDependency(lockfile, allocator, log, d.name, d.range, beh)?;
        }
        for (d of extended.dependencies.items) {
            if (!depPairSliceContains(entry.deps.items, d.name)) {
                appendDependency(lockfile, allocator, log, d.name, d.range, .{ prod: true })?;
                added_ext.append(AppliedExtItem{ name: d.name, kind: 0 })?;
            }
        }
        for (d of extended.builtin_dependencies.items) {
            if (!depPairSliceContains(entry.deps.items, d.name)) {
                appendDependency(lockfile, allocator, log, d.name, d.range, .{ prod: true })?;
            }
        }
        for (d of extended.peer_dependencies.items) {
            if (!depPairSliceContains(entry.peer_deps.items, d.name)) {
                let beh = Dependency.Behavior{ peer: true };
                if (strSliceContains(all_opt_peers.items, d.name)) beh.optional = true;
                appendDependency(lockfile, allocator, log, d.name, d.range, beh)?;
                added_ext.append(AppliedExtItem{ name: d.name, kind: 1 })?;
            }
        }
        let opi: usize = 0;
        while (opi < all_opt_peers.items.len) : (opi += 1) {
            const op_name = all_opt_peers.items[opi];
            if (!depPairSliceContains(entry.peer_deps.items, op_name) && !depPairSliceContains(extended.peer_dependencies.items, op_name)) {
                appendDependency(lockfile, allocator, log, op_name, "*", .{ peer: true, optional: true })?;
                if (opi >= own_opt_peers_len) {
                    added_ext.append(AppliedExtItem{ name: op_name, kind: 1 })?;
                }
            }
        }
        const dep_len: u32 = @as(u32, @intCast(lockfile.buffers.dependencies.items.len)) - dep_off;
        pkg.dependencies = .{ off: dep_off, len: dep_len };
        pkg.resolutions = .{ off: dep_off, len: dep_len };

        const pid = lockfile.appendPackageDedupe(&pkg, lockfile.buffers.string_bytes.items)?;
        entry.package_id = pid;
        entry_of_package.put(pid, i)?;
        recordAppliedExtensions(lockfile, allocator, name, res, added_ext.items)?;
    }

    // -- 3b. Resolve patch: entries (iteratively for nested patches) ----------
    let patched = std.array_list.Managed(PatchedPair).init(scratch);
    let stacked = std.array_list.Managed(MultiPatch).init(scratch);
    let patched_packages = std.AutoHashMap(PackageID, void).init(scratch);
    let pending = std.array_list.Managed(usize).init(scratch);
    {
        let pi: usize = 0;
        while (pi < entries.items.len) : (pi += 1) {
            if (entries.items[pi].kind == .patch) pending.append(pi)?;
        }
    }
    while (pending.items.len > 0) {
        const before = pending.items.len;
        let still_pending = std.array_list.Managed(usize).init(scratch);
        for (idx of pending.items) {
            const entry = entries.items[idx];
            const decoded = decodePatchSpec(scratch, entry.reference["patch:".len..])?;
            let inner_name = entry.name;
            let inner_ref = decoded.inner;
            if (sp := splitLocator(decoded.inner)) {
                inner_name = sp[0];
                inner_ref = sp[1];
            }
            const inner_key = locatorKey(scratch, inner_name, inner_ref)?;
            const inner_idx = locator_to_entry.get(inner_key) ?? return fail(
                manager,
                "yarn.lock patch \"{s}\" patches \"{s}\", which is not in the lockfile",
                .{ entry.reference, inner_key },
            );
            const inner_pid = entries.items[inner_idx].package_id;
            if (inner_pid == Install.invalid_package_id) {
                if (entries.items[inner_idx].kind == .patch) {
                    still_pending.append(idx)?;
                }
                continue;
            }
            entries.items[idx].package_id = inner_pid;
            patched_packages.put(inner_pid, undefined)?;

            const paths_opt = projectPatchPaths(scratch, decoded.source, decoded.params.items)?;
            if (paths_opt == null) {
                return fail(manager, "yarn.lock patch file \"{s}\" is not a file inside the project", .{decoded.source});
            }
            const paths = paths_opt.?;
            for (p of paths.items) {
                if (p.len == 0 ||
                    strings.eqlComptime(p, ".") ||
                    std.mem.indexOfScalar(u8, p, 0) != null ||
                    isPortableAbsolute(p) ||
                    hasDotDot(p))
                {
                    return fail(manager, "yarn.lock patch file \"{s}\" is not a file inside the project", .{p});
                }
            }
            if (paths.items.len == 0) continue;
            const first_file = paths.items[0];
            const pk_opt = patchedDependencyKey(scratch, lockfile, entries.items[inner_idx].name, inner_pid)?;
            const pk = pk_opt ?? return fail(
                manager,
                "yarn.lock patches \"{s}\" with \"{s}\"; bun does not patch packages installed from a project folder",
                .{ entries.items[inner_idx].name, first_file },
            );
            if (paths.items.len > 1) {
                let already_stacked = false;
                for (st of stacked.items) {
                    if (strings.eql(st.pkg_key, pk)) { already_stacked = true; break; }
                }
                if (!already_stacked) {
                    stacked.append(MultiPatch{ pkg_key: pk, count: paths.items.len, first_file: first_file })?;
                }
                continue;
            }
            let found_prev: string? = null;
            for (pp of patched.items) {
                if (strings.eql(pp.key, pk)) { found_prev = pp.path; break; }
            }
            if (prev := found_prev) {
                if (!strings.eql(prev, first_file)) {
                    return fail(
                        manager,
                        "yarn.lock patches \"{s}\" with both \"{s}\" and \"{s}\"; bun applies one patch per package",
                        .{ pk, prev, first_file },
                    );
                }
            } else {
                patched.append(PatchedPair{ key: pk, path: first_file })?;
            }
        }
        if (still_pending.items.len == 0 || still_pending.items.len == before) break;
        pending = still_pending;
    }
    if (stacked.items.len == 1) {
        const m = stacked.items[0];
        return fail(
            manager,
            "yarn.lock patches \"{s}\" with {d} files (\"{s}\", ...); bun applies one patch per package — merge them into one file",
            .{ m.pkg_key, m.count, m.first_file },
        );
    } else if (stacked.items.len > 1) {
        let list_buf = std.array_list.Managed(u8).init(scratch);
        let mi: usize = 0;
        while (mi < stacked.items.len) : (mi += 1) {
            if (mi > 0) list_buf.appendSlice(", ")?;
            const m = stacked.items[mi];
            list_buf.appendSlice(std.fmt.allocPrint(scratch, "\"{s}\" with {d}", .{ m.pkg_key, m.count })?)?;
        }
        return fail(
            manager,
            "yarn.lock applies several patch files to {d} packages ({s}). bun supports one per package, merge them",
            .{ stacked.items.len, list_buf.items },
        );
    }

    // -- 4. Bind dependency edges ---------------------------------------------
    const total_dep_count = lockfile.buffers.dependencies.items.len;
    lockfile.buffers.resolutions.clearRetainingCapacity();
    lockfile.buffers.resolutions.appendNTimes(allocator, Install.invalid_package_id, total_dep_count)?;

    const root_loc_raw = std.fmt.allocPrint(scratch, "{s}@workspace:.", .{entries.items[root_entry].name})?;
    const root_locator = percentEncodeUriComponent(scratch, root_loc_raw)?;

    let pkg_idx: usize = 0;
    while (pkg_idx < lockfile.packages.len) : (pkg_idx += 1) {
        const pkg_id = @as(PackageID, @intCast(pkg_idx));
        const pkg_res_val = lockfile.packages.items(.resolution)[pkg_id];
        let owner_name: string = "";
        let owner_ref: string = "";
        let has_owner = false;
        if (pkg_res_val.tag == .root) {
            owner_name = entries.items[root_entry].name;
            owner_ref = "workspace:.";
            has_owner = true;
        } else if (pkg_res_val.tag == .workspace) {
            const ws_p = pkg_res_val.value.workspace.slice(lockfile.buffers.string_bytes.items);
            owner_name = if (lw_idx := lockfile_workspaces.get(ws_p))
                entries.items[lw_idx].name
            else
                lockfile.packages.items(.name)[pkg_id].slice(lockfile.buffers.string_bytes.items);
            owner_ref = std.fmt.allocPrint(scratch, "workspace:{s}", .{ws_p})?;
            has_owner = true;
        } else if (eidx := entry_of_package.get(pkg_id)) {
            owner_name = entries.items[eidx].name;
            owner_ref = entries.items[eidx].reference;
            has_owner = true;
        }
        const owner_locator: string? = if (has_owner)
            percentEncodeUriComponent(scratch, std.fmt.allocPrint(scratch, "{s}@{s}", .{ owner_name, owner_ref })?)?
        else
            null;
        const is_patched = patched_packages.contains(pkg_id);

        const deps_slice = lockfile.packages.items(.dependencies)[pkg_id];
        let di: u32 = 0;
        while (di < deps_slice.len) : (di += 1) {
            const dep_id = @as(DependencyID, deps_slice.off + di);
            const dep = lockfile.buffers.dependencies.items[dep_id];
            const str_bytes = lockfile.buffers.string_bytes.items;
            const dep_name = dep.name.slice(str_bytes);
            const original_literal = dep.version.literal.slice(str_bytes);

            const yarn_range_opt = original_specs.by_dependency.get(dep_id);
            let cat_group_opt: string? = null;
            if (yr := yarn_range_opt) {
                if (strings.hasPrefixComptime(yr, "catalog:")) {
                    cat_group_opt = yr["catalog:".len..];
                }
            } else if (dep.version.tag == .catalog) {
                cat_group_opt = dep.version.value.catalog.slice(str_bytes);
            }
            let catalog_range_opt: string? = null;
            if (cg := cat_group_opt) {
                if (cdep := lockfile.catalogs.getBySlice(lockfile, cg, dep_name)) {
                    catalog_range_opt = cdep.version.literal.slice(lockfile.buffers.string_bytes.items);
                }
            }
            const literal = catalog_range_opt ?? (yarn_range_opt ?? original_literal);

            // First matching resolution rule in file order wins
            let matched_rule_target: string? = null;
            if (!dep.behavior.peer && !dep.behavior.workspace) {
                for (rule of resolutions.items) {
                    if (rule.has_parent) {
                        if (!has_owner) continue;
                        if (!strings.eql(rule.parent.name, owner_name)) continue;
                        if (rule.parent.range.len > 0) {
                            if (is_patched) continue;
                            if (hasProtocol(rule.parent.range)) {
                                if (!strings.eql(rule.parent.range, owner_ref)) continue;
                            } else {
                                if (!strings.hasPrefixComptime(owner_ref, "npm:") || !strings.eql(owner_ref[4..], rule.parent.range)) continue;
                            }
                        }
                    }
                    if (resolutionPatternMatches(rule.pattern, dep_name, original_literal, literal)) {
                        matched_rule_target = rule.target;
                        break;
                    }
                }
            }

            let found_entry: usize? = null;
            let bound_direct_pid: PackageID? = null;

            if (target := matched_rule_target) {
                found_entry = resolutionTargetEntry(scratch, dep_name, target, root_locator, &descriptor_to_entry)?;
            } else {
                // 1. Exact descriptor
                const k1 = std.fmt.allocPrint(scratch, "{s}@{s}", .{ dep_name, literal })?;
                found_entry = descriptor_to_entry.get(k1);
                // 2. Bare range / github / npm:
                if (found_entry == null && !hasProtocol(literal)) {
                    const k2 = if (dep.version.tag == .github && !strings.hasPrefixComptime(literal, "github:"))
                        std.fmt.allocPrint(scratch, "{s}@github:{s}", .{ dep_name, literal })?
                    else
                        std.fmt.allocPrint(scratch, "{s}@npm:{s}", .{ dep_name, if (literal.len == 0) "*" else literal })?;
                    found_entry = descriptor_to_entry.get(k2);
                }
                // 3. Relative protocols keyed by owner_locator
                if (found_entry == null) {
                    if (ol := owner_locator) {
                        const k3 = std.fmt.allocPrint(scratch, "{s}@{s}::locator={s}", .{ dep_name, literal, ol })?;
                        found_entry = descriptor_to_entry.get(k3);
                        if (found_entry == null) {
                            if (rf := rangeBeforeRewrite(scratch, literal)?) {
                                const k4 = std.fmt.allocPrint(scratch, "{s}@{s}::locator={s}", .{ dep_name, rf, ol })?;
                                found_entry = descriptor_to_entry.get(k4);
                            }
                        }
                    }
                }
                // 4. Workspaces by name
                if (found_entry == null && (dep.behavior.workspace || dep.version.tag == .workspace)) {
                    if (ws_p_s := lockfile.workspace_paths.get(dep.name_hash)) {
                        const ws_p = ws_p_s.slice(lockfile.buffers.string_bytes.items);
                        for (ws of workspaces.items) {
                            if (strings.eql(ws.path, ws_p)) {
                                bound_direct_pid = ws.pid;
                                break;
                            }
                        }
                    }
                }
                // 5. Transparent workspaces (unless disabled)
                if (found_entry == null && bound_direct_pid == null && dep.version.tag == .npm && !dep.behavior.peer && yarnrc.transparent_workspaces != false) {
                    const npm_name_hash = stringHash(dep.version.value.npm.name.slice(lockfile.buffers.string_bytes.items));
                    if (ws_ver := lockfile.workspace_versions.get(npm_name_hash)) {
                        if (dep.version.value.npm.version.satisfies(ws_ver, lockfile.buffers.string_bytes.items, lockfile.buffers.string_bytes.items)) {
                            if (ws_p_s := lockfile.workspace_paths.get(npm_name_hash)) {
                                const ws_p = ws_p_s.slice(lockfile.buffers.string_bytes.items);
                                for (ws of workspaces.items) {
                                    if (strings.eql(ws.path, ws_p)) {
                                        bound_direct_pid = ws.pid;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (dpid := bound_direct_pid) {
                lockfile.buffers.resolutions.items[dep_id] = dpid;
                continue;
            }

            let resolved_pid: PackageID = Install.invalid_package_id;
            if (fe := found_entry) {
                resolved_pid = entries.items[fe].package_id;
            }
            if (resolved_pid != Install.invalid_package_id) {
                let bound = lockfile.packages.items(.resolution)[resolved_pid];
                // Root collision with workspace name
                if (pkg_id == 0 && !dep.behavior.workspace && !dep.behavior.peer && bound.tag != .workspace) {
                    if (ws_p_s := lockfile.workspace_paths.get(dep.name_hash)) {
                        const ws_p = ws_p_s.slice(lockfile.buffers.string_bytes.items);
                        let same_folder = false;
                        if (bound.tag == .folder) {
                            same_folder = strings.eql(bound.value.folder.slice(lockfile.buffers.string_bytes.items), ws_p);
                        } else if (bound.tag == .symlink) {
                            const lp = linkPathForLockfile(scratch, ws_p)?;
                            same_folder = strings.eql(bound.value.symlink.slice(lockfile.buffers.string_bytes.items), lp);
                        }
                        let ws_pid_opt: PackageID? = null;
                        for (ws of workspaces.items) {
                            if (strings.eql(ws.path, ws_p)) { ws_pid_opt = ws.pid; break; }
                        }
                        if (same_folder && ws_pid_opt != null) {
                            resolved_pid = ws_pid_opt.?;
                            bound = lockfile.packages.items(.resolution)[resolved_pid];
                        } else {
                            return fail(
                                manager,
                                "\"{s}\" is a workspace, and yarn.lock pins the root package's \"{s}@{s}\" to a package that is not that workspace; bun installs the workspace in its place",
                                .{ dep_name, dep_name, redactUrlPassword(scratch, original_literal) },
                            );
                        }
                    }
                }
                // Multi-dependency-group conflict verification
                if (original_specs.in_several_groups.contains(dep_id)) {
                    let own_ver_opt: Dependency.Version? = dep.version;
                    if (dep.version.tag == .catalog) {
                        const cg = dep.version.value.catalog.slice(lockfile.buffers.string_bytes.items);
                        if (cdep := lockfile.catalogs.getBySlice(lockfile, cg, dep_name)) {
                            own_ver_opt = cdep.version;
                        } else {
                            own_ver_opt = null;
                        }
                    }
                    let accepted = false;
                    if (ov := own_ver_opt) {
                        if (ov.tag == .npm && bound.tag == .npm) {
                            accepted = ov.value.npm.version.satisfies(
                                bound.value.npm.version,
                                lockfile.buffers.string_bytes.items,
                                lockfile.buffers.string_bytes.items,
                            );
                        } else if (ov.tag == .workspace && bound.tag == .workspace) {
                            accepted = true;
                        } else if (ov.tag == .dist_tag && bound.tag == .npm) {
                            accepted = true;
                        }
                    }
                    if (!accepted) {
                        return fail(
                            manager,
                            "\"{s}\" is in several dependency groups of \"{s}\": yarn uses \"{s}\" for all, but yarn.lock version does not satisfy \"{s}\"",
                            .{ dep_name, owner_name, redactUrlPassword(scratch, literal), redactUrlPassword(scratch, original_literal) },
                        );
                    }
                }
                lockfile.buffers.resolutions.items[dep_id] = resolved_pid;
            } else if (!dep.behavior.peer && !dep.behavior.workspace) {
                return fail(
                    manager,
                    "yarn.lock missing \"{s}@{s}\", a dependency of \"{s}\"",
                    .{ dep_name, redactUrlPassword(scratch, original_literal), owner_name },
                );
            }
        }
    }

    lockfile.buffers.trees.append(allocator, Lockfile.Tree{
        id: 0,
        parent: Lockfile.Tree.invalid_id,
        dependency_id: Lockfile.Tree.root_dep_id,
        dependencies: .{ off: 0, len: 0 },
    })?;

    lockfile.resolve(log)?;
    lockfile.fetchNecessaryPackageMetadataAfterYarnOrPnpmMigration(manager, true, true)?;

    // Fill any empty npm URLs from fetched manifests (stripping auth) & verify integrity of reachable npm packages
    {
        const pkgs = lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);
        const pkg_name_hashes = pkgs.items(.name_hash);
        let pkg_resolutions = pkgs.items(.resolution);
        const pkg_metas = pkgs.items(.@"meta");
        const pkg_res_slices = pkgs.items(.resolutions);

        let string_buf = lockfile.stringBuf();
        let pi: usize = 0;
        while (pi < pkg_names.len) : (pi += 1) {
            if (pkg_resolutions[pi].tag != .npm) continue;
            if (!pkg_resolutions[pi].value.npm.url.isEmpty()) continue;
            const pkg_name_str = pkg_names[pi].slice(lockfile.buffers.string_bytes.items);
            const manifest_opt = manager.manifests.byNameHash(
                manager,
                manager.scopeForPackageName(pkg_name_str),
                pkg_name_str,
                pkg_name_hashes[pi],
                .load_from_memory_fallback_to_disk,
                false,
            );
            const manifest = manifest_opt ?? continue;
            const pkg_opt = manifest.findByVersion(pkg_resolutions[pi].value.npm.version);
            const pkg_m = pkg_opt ?? continue;
            const tarball_url_raw = pkg_m.package.tarball_url.slice(manifest.string_buf);
            if (tarball_url_raw.len > 0) {
                pkg_resolutions[pi].value.npm.url = string_buf.append(registryWithoutAuth(scratch, tarball_url_raw))?;
            }
        }

        // BFS from root (PackageID 0) to check integrity of reachable npm packages
        let visited = std.AutoHashMap(PackageID, void).init(scratch);
        let queue = std.array_list.Managed(PackageID).init(scratch);
        visited.put(0, undefined)?;
        queue.append(0)?;
        let q_idx: usize = 0;
        while (q_idx < queue.items.len) : (q_idx += 1) {
            const cur_pid = queue.items[q_idx];
            if (cur_pid >= pkg_res_slices.len) continue;
            const r_slice = pkg_res_slices[cur_pid].get(lockfile.buffers.resolutions.items);
            for (child_pid of r_slice) {
                if (child_pid == Install.invalid_package_id || child_pid >= pkg_names.len) continue;
                if (!visited.contains(child_pid)) {
                    visited.put(child_pid, undefined)?;
                    queue.append(child_pid)?;
                }
            }
        }

        let check_idx: usize = 0;
        while (check_idx < pkg_names.len) : (check_idx += 1) {
            const check_pid = @as(PackageID, @intCast(check_idx));
            if (!visited.contains(check_pid)) continue;
            const r = pkg_resolutions[check_pid];
            if (r.tag != .npm) continue;
            if (pkg_metas[check_pid].integrity.tag.isSupported()) continue;
            const pname = pkg_names[check_pid].slice(lockfile.buffers.string_bytes.items);
            const purl = r.value.npm.url.slice(lockfile.buffers.string_bytes.items);
            const configured = registryWithoutAuth(scratch, manager.scopeForPackageName(pname).url.href);
            if (purl.len > 0 && !urlIsUnderRegistry(purl, configured)) {
                return fail(
                    manager,
                    "yarn.lock fetches \"{s}@{f}\" from {s}, outside the configured registry ({s}): cannot get integrity",
                    .{ pname, r.fmt(lockfile.buffers.string_bytes.items, .posix), redactUrlPassword(scratch, purl), redactUrlPassword(scratch, configured) },
                );
            }
            return fail(
                manager,
                "could not get the integrity of \"{s}@{f}\" from the registry",
                .{ pname, r.fmt(lockfile.buffers.string_bytes.items, .posix) },
            );
        }
    }

    // -- 5. Record patchedDependencies + edit root & workspace package.json ---
    {
        let string_buf = lockfile.stringBuf();
        for (p of patched.items) {
            const ph = stringHash(p.key);
            const path_s = string_buf.append(p.path)?;
            lockfile.patched_dependencies.put(allocator, ph, Lockfile.PatchedDep{
                path: path_s,
            })?;
        }
    }

    let root_cur = root_contents;
    let root_manifest_for_merge = root_manifest;
    {
        const top_dir_clean = strings.withoutTrailingSlash(bun.fs.FileSystem.instance.top_level_dir);
        let root_cache_key_buf: bun.PathBuffer = undefined;
        let cached_root = manager.workspace_package_json_cache.map.get(root_pkg_path);
        if (cached_root == null && top_dir_clean.len + "/package.json".len < root_cache_key_buf.len) {
            @memcpy(root_cache_key_buf[0..top_dir_clean.len], top_dir_clean);
            @memcpy(root_cache_key_buf[top_dir_clean.len..][0.."/package.json".len], "/package.json");
            cached_root = manager.workspace_package_json_cache.map.get(root_cache_key_buf[0 .. top_dir_clean.len + "/package.json".len]);
        }
        if (cr := cached_root) {
            root_cur = cr.source.contents;
            root_manifest_for_merge = cr.root;
        }
    }
    let root_rewrote_ranges = false;
    let root_added_patches = false;
    let root_copied_catalogs = false;
    let root_copied_extensions = false;

    if (rw := rewriteSectionRangesJSON(allocator, root_cur, root_rewrites.items)?) {
        root_cur = rw;
        root_rewrote_ranges = true;
    }
    if (mp := mergePatchedDependenciesJSON(allocator, root_cur, patched.items)?) {
        root_cur = mp;
        root_added_patches = true;
    }
    if (mc := mergeCatalogsIntoPackageJSON(allocator, scratch, root_cur, root_manifest_for_merge, &yarnrc)?) {
        root_cur = mc;
        root_copied_catalogs = true;
    }
    if (me := mergePackageExtensionsIntoPackageJSON(allocator, scratch, root_cur, root_manifest_for_merge, &yarnrc)?) {
        root_cur = me;
        root_copied_extensions = true;
    }

    if (root_rewrote_ranges || root_added_patches || root_copied_catalogs || root_copied_extensions) {
        lockfile.pending_package_json_writes.append(allocator, Lockfile.PendingPackageJSONWrite{
            rel_path: "package.json",
            bytes: root_cur,
            rewrote_ranges: root_rewrote_ranges,
            added_patches: root_added_patches,
            copied_catalogs: root_copied_catalogs,
            copied_extensions: root_copied_extensions,
        })?;
    }

    let wi: usize = 0;
    while (wi < workspaces.items.len) : (wi += 1) {
        const ws = workspaces.items[wi];
        if (ws.rewrites.items.len == 0) continue;
        let ws_src_bytes = ws_file_contents.items[wi];
        {
            const top_dir_clean = strings.withoutTrailingSlash(bun.fs.FileSystem.instance.top_level_dir);
            if (ws_abs := std.fmt.allocPrint(scratch, "{s}/{s}/package.json", .{ top_dir_clean, ws.path }) catch null) {
                if (cws := manager.workspace_package_json_cache.map.get(ws_abs)) {
                    ws_src_bytes = cws.source.contents;
                }
            }
        }
        if (ws_rw := rewriteSectionRangesJSON(allocator, ws_src_bytes, ws.rewrites.items)?) {
            const rel_p = std.fmt.allocPrint(allocator, "{s}/package.json", .{ws.path})?;
            lockfile.pending_package_json_writes.append(allocator, Lockfile.PendingPackageJSONWrite{
                rel_path: rel_p,
                bytes: ws_rw,
                rewrote_ranges: true,
                added_patches: false,
            })?;
        }
    }

    // Parse root overrides AFTER patch:/portal:/link:/npm: rewrites
    if (resolutions.items.len > 0 && root_cur.len > 0) {
        const src_rw = logger.Source.initPathString(root_pkg_path, root_cur);
        const parsed_rw = JSON.parsePackageJSONUTF8WithOpts(&src_rw, log, scratch, .{
            is_json: true, allow_comments: true, allow_trailing_commas: true, guess_indentation: true,
        }) catch return error.InvalidPackageJSON;
        if (parsed_rw.root.asProperty("resolutions") != null) {
            let root_package = lockfile.packages.get(0);
            let sb = lockfile.stringBuilder();
            sb.cap += resolutions.items.len * 128;
            if (sb.cap > 0) {
                sb.allocate()?;
            }
            lockfile.overrides.parseAppend(manager, lockfile, &root_package, log, &src_rw, parsed_rw.root, &sb)?;
            lockfile.packages.set(0, root_package);
        }
    }

    if (Environment.allow_assert) { lockfile.verifyData()?; }
    lockfile.meta_hash = lockfile.generateMetaHash(false, lockfile.packages.len)?;

    return LoadResult{ ok: .{
        lockfile: lockfile,
        migrated: .yarn,
        loaded_from_binary_lockfile: false,
        serializer_result: .{},
        format: .binary,
    } };
}
