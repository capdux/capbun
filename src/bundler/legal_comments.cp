// Source: bun-v1.5.0 src/bundler/legal_comments.rs | Eco: decouple
//! Moves legal comments to the end of an output file or to a `.LEGAL.txt` file.
import input_source_map from "./input_source_map.cp";

pub const OwnedBytes = input_source_map.OwnedBytes;
pub const OwnedList = input_source_map.OwnedList;
pub const EXTENSION: []const u8 = ".LEGAL.txt";
pub const NODE_MODULES_NEEDLE: []const u8 = "/node_modules/";

pub enum LegalComments: u8 {
    None = 0, Inline = 1, Eof = 2, LinkedWithComment = 3, External = 4,
    fn hasExternalFile(): bool { return _ == .LinkedWithComment || _ == .External; }
}
pub enum Loader: u8 { Text = 0, File = 1 }
pub enum OutputKind: u8 { Asset = 0 }

struct ThirdPartyEntry {
    hash: u64 = 0, package_paths: OwnedList<[]const u8>, comments: OwnedList<[]const u8>,
    ~init() { _.package_paths.~init(); _.comments.~init(); }
}

/// At most one of these has text.
pub struct ExtractedLegalComments {
    end_of_file: OwnedBytes, external: OwnedBytes,
    static fn init(): ExtractedLegalComments { return ExtractedLegalComments{ end_of_file: OwnedBytes.init(), external: OwnedBytes.init() }; }
    ~init() { _.end_of_file.~init(); _.external.~init(); }
}

pub struct LegalOutputFile {
    input_path: OwnedBytes, output_path: OwnedBytes,
    loader: Loader = .Text, input_loader: Loader = .File, output_kind: OutputKind = .Asset, data: OwnedBytes,
    ~init() { _.input_path.~init(); _.output_path.~init(); _.data.~init(); }
}

fn containsSlice(items: []const []const u8, target: []const u8): bool {
    for (item of items) { if (std.mem.eql(u8, item, target)) return true; }
    return false;
}
fn hashSliceList(items: []const []const u8): u64 {
    let hasher = std.hash.Wyhash.init(0);
    for (item of items) { hasher.update(item); hasher.update("\x00"); }
    return hasher.final();
}
fn sliceListsEqual(a: []const []const u8, b: []const []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!std.mem.eql(u8, a[i], b[i])) return false; }
    return true;
}
fn appendUnique(dst: *OwnedList<[]const u8>, items: []const []const u8) {
    for (item of items) { if (!containsSlice(dst.slice(), item)) dst.append(item); }
}
fn appendPortablePath(out: *OwnedBytes, path: []const u8) { for (b of path) { out.push(if (b == '\\') '/' else b); } }

fn appendReplaced(out: *OwnedBytes, input: []const u8, needle: []const u8, replacement: []const u8) {
    if (needle.len == 0) { out.appendSlice(input); return; }
    let pos: usize = 0;
    while (pos < input.len) {
        if (idx := std.mem.indexOfPos(u8, input, pos, needle)) {
            out.appendSlice(input[pos..idx]); out.appendSlice(replacement); pos = idx + needle.len;
        } else { out.appendSlice(input[pos..]); break; }
    }
}

fn escapeClosingTag(input: []const u8, slash_tag: []const u8): OwnedBytes {
    let out = OwnedBytes.init();
    if (slash_tag.len == 0) {
        out.appendSlice(input);
    } else {
        let i: usize = 0;
        while (i < input.len) {
            if (i + slash_tag.len <= input.len && std.ascii.eqlIgnoreCase(input[i..i + slash_tag.len], slash_tag)) {
                out.appendSlice("<\\/"); out.appendSlice(input[i + 2..i + slash_tag.len]); i += slash_tag.len;
            } else { out.push(input[i]); i += 1; }
        }
    }
    return move out;
}

pub struct LegalCommentList {
    first_party: OwnedList<[]const u8>, third_party: OwnedList<ThirdPartyEntry>,
    static fn init(): LegalCommentList {
        return LegalCommentList{ first_party: OwnedList<[]const u8>.init(), third_party: OwnedList<ThirdPartyEntry>.init() };
    }

    fn add(*_, path_text: []const u8, is_data_url: bool, comments: []const []const u8) {
        let deduped = OwnedList<[]const u8>.init();
        appendUnique(*deduped, comments);
        _.addUnique(path_text, is_data_url, move deduped);
    }

    fn addUnique(*_, path_text: []const u8, is_data_url: bool, move comments: OwnedList<[]const u8>) {
        if (comments.len() == 0) return;
        // Many licenses do not say which package they are for.
        let pkg_opt: ([]const u8)? = null;
        if (!is_data_url) {
            if (idx := std.mem.lastIndexOf(u8, path_text, NODE_MODULES_NEEDLE)) {
                const start = idx + NODE_MODULES_NEEDLE.len;
                if (start <= path_text.len) pkg_opt = path_text[start..];
            }
        }
        const package_path = pkg_opt ?? {
            for (c of comments.slice()) { _.first_party.append(c); }
            return;
        };
        const h = hashSliceList(comments.slice());
        for (*entry of _.third_party.sliceMut()) {
            if (entry.hash == h && sliceListsEqual(entry.comments.slice(), comments.slice())) {
                entry.package_paths.append(package_path);
                return;
            }
        }
        let pkgs = OwnedList<[]const u8>.init();
        pkgs.append(package_path);
        _.third_party.append(ThirdPartyEntry{ hash: h, package_paths: move pkgs, comments: move comments });
    }

    fn extract(move _, mode: LegalComments, slash_tag: []const u8): ExtractedLegalComments {
        const is_external = mode.hasExternalFile();
        let text = OwnedBytes.init();
        let seen_fp = OwnedList<[]const u8>.init();
        appendUnique(*seen_fp, _.first_party.slice());
        for (comment of seen_fp.slice()) { text.appendSlice(comment); text.push('\n'); }

        let list = OwnedBytes.init();
        for (entry of _.third_party.slice()) {
            list.push('\n');
            let seen_pkgs = OwnedList<[]const u8>.init();
            appendUnique(*seen_pkgs, entry.package_paths.slice());
            for (pkg of seen_pkgs.slice()) { appendPortablePath(*list, pkg); list.appendSlice(":\n"); }
            for (comment of entry.comments.slice()) {
                // Comments do not nest, so these become ML-style comments.
                let formatted = OwnedBytes.init();
                if (is_external) {
                    formatted.appendSlice(comment);
                } else if (std.mem.startsWith(u8, comment, "//")) {
                    formatted.appendSlice("(*"); formatted.appendSlice(comment[2..]); formatted.appendSlice(" *)");
                } else if (comment.len >= 2 && comment[0] == '/' && comment[comment.len - 1] == '/') {
                    formatted.push('('); formatted.appendSlice(comment[1..comment.len - 1]); formatted.push(')');
                } else { continue; }
                list.appendSlice("  "); appendReplaced(*list, formatted.slice(), "\n", "\n  "); list.push('\n');
            }
        }
        let extracted = ExtractedLegalComments.init();
        if (is_external) {
            if (!list.isEmpty()) {
                if (!text.isEmpty()) text.push('\n');
                text.appendSlice("Bundled license information:\n"); text.appendSlice(list.slice());
            }
            extracted.external = move text;
        } else {
            if (!list.isEmpty()) {
                text.appendSlice("/*! Bundled license information:\n");
                appendReplaced(*text, list.slice(), "*/", "* /"); text.appendSlice("*/\n");
            }
            extracted.end_of_file = escapeClosingTag(text.slice(), slash_tag);
        }
        return move extracted;
    }

    ~init() { _.first_party.~init(); for (*e of _.third_party.sliceMut()) { e.~init(); } _.third_party.~init(); }
}

pub fn appendLink(comments: *OwnedBytes, mode: LegalComments, external: []const u8, link_url: []const u8) {
    if (mode == .LinkedWithComment && external.len > 0) {
        comments.appendSlice("/*! For license information please see ");
        comments.appendSlice(link_url); comments.appendSlice(EXTENSION); comments.appendSlice(" */\n");
    }
}

/// The `.LEGAL.txt` file of the output at `final_rel_path`.
pub fn outputFile(final_rel_path: []const u8, move external: OwnedBytes): LegalOutputFile? {
    if (external.isEmpty()) return null;
    let path = OwnedBytes.fromSlice(final_rel_path); path.appendSlice(EXTENSION);
    let input_path = OwnedBytes.fromSlice(path.slice());
    return LegalOutputFile{
        input_path: move input_path, output_path: move path,
        loader: .Text, input_loader: .File, output_kind: .Asset, data: move external,
    };
}
