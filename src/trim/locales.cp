// Source: bun-v1.5.0 src/trim/locales.rs | Eco: decouple
//! Locale tag parsing and ICU language group resolution for executable trimming.

import trim_error from "./error.cp";
import model from "./model.cp";

const OwnedBytes = trim_error.OwnedBytes;
const TrimRequestError = trim_error.TrimRequestError;
const IcuLanguage = model.IcuLanguage;
const LocaleGroup = model.LocaleGroup;
const LocaleTag = model.LocaleTag;
const OwnedRaiiVec = model.OwnedRaiiVec;
const OwnedVec = model.OwnedVec;
const UsedLocales = model.UsedLocales;
const WantedLocaleGroups = model.WantedLocaleGroups;

/// Result of resolving wanted ICU locale groups with RAII ownership of both branches.
pub union(enum) ResolveWantedResult {
    Ok: WantedLocaleGroups,
    Err: TrimRequestError,

    fn isAll(): bool {
        return switch (_) {
            .Ok wanted => switch (wanted) { .All => true, else => false },
            .Err => false,
        };
    }

    ~init() {
        switch (_) {
            .Ok => |*w| { w.~init(); },
            .Err => |*e| { e.~init(); },
        }
    }
}

fn localeGroupLessThan(ctx: void, lhs: LocaleGroup, rhs: LocaleGroup): bool {
    * = ctx;
    return lhs.value < rhs.value;
}

/// Resolves which ICU locale groups must be retained given detected usage,
/// explicit user requests, and the executable's sorted ICU language table.
pub fn resolveWantedGroups(
    used: UsedLocales,
    requested: ([]const []const u8)?,
    languages: []const IcuLanguage,
): ResolveWantedResult {
    if (languages.len == 0) {
        return ResolveWantedResult{ Ok: .All };
    }

    let groups = OwnedVec<LocaleGroup>.init();
    if (tags := requested) {
        for (tag of tags) {
            if (group := findTagGroup(languages, tag)) {
                groups.push(group);
            } else {
                return ResolveWantedResult{
                    Err: TrimRequestError{ UnknownLocale: OwnedBytes.fromSlice(tag) },
                };
            }
        }
    } else {
        switch (used) {
            .Unknown => return ResolveWantedResult{ Ok: .All },
            .Listed tags => {
                for (tag of tags.slice()) {
                    if (group := findTagGroup(languages, tag.slice())) {
                        groups.push(group);
                    } else {
                        return ResolveWantedResult{ Ok: .All };
                    }
                }
            },
        }
    }

    let slice = groups.asMutSlice();
    const empty_ctx: void = undefined;
    std.mem.sort(LocaleGroup, slice, empty_ctx, localeGroupLessThan);
    if (slice.len > 0) {
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < slice.len) : (read_idx += 1) {
            if (slice[read_idx].value != slice[write_idx - 1].value) {
                slice[write_idx] = slice[read_idx];
                write_idx += 1;
            }
        }
        groups.truncate(write_idx);
    }
    return ResolveWantedResult{ Ok: WantedLocaleGroups{ Listed: move groups } };
}

pub fn findTagGroup(languages: []const IcuLanguage, tag: []const u8): LocaleGroup? {
    const lang_name = languageOf(tag) ?? return null;
    return findGroup(languages, lang_name);
}

fn isAsciiAlpha(b: u8): bool {
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

fn toAsciiLower(b: u8): u8 {
    return if (b >= 'A' && b <= 'Z') b + 32 else b;
}

/// Extracts and lowercases the primary 2- or 3-letter ASCII language subtag before `-` or `_`.
pub fn languageOf(tag: []const u8): ([4]u8)? {
    let subtag_len: usize = 0;
    while (subtag_len < tag.len && tag[subtag_len] != '-' && tag[subtag_len] != '_') : (subtag_len += 1) {}
    if (subtag_len != 2 && subtag_len != 3) return null;

    let i: usize = 0;
    while (i < subtag_len) : (i += 1) {
        if (!isAsciiAlpha(tag[i])) return null;
    }

    let lang_name: [4]u8 = [ 0, 0, 0, 0 ];
    let k: usize = 0;
    while (k < subtag_len) : (k += 1) {
        lang_name[k] = toAsciiLower(tag[k]);
    }
    return lang_name;
}

fn compareName4(lhs: [4]u8, rhs: [4]u8): i32 {
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        if (lhs[i] < rhs[i]) return -1;
        if (lhs[i] > rhs[i]) return 1;
    }
    return 0;
}

pub fn findGroup(languages: []const IcuLanguage, target: [4]u8): LocaleGroup? {
    let lo: usize = 0;
    let hi: usize = languages.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = compareName4(languages[mid].name, target);
        if (cmp == 0) return languages[mid].group;
        if (cmp < 0) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

pub fn wantedContains(wanted: WantedLocaleGroups, group: LocaleGroup): bool {
    return wanted.contains(group);
}

fn sampleLanguages(): [6]IcuLanguage {
    return [
        IcuLanguage{ name: [ 'd', 'e', 0, 0 ], group: LocaleGroup{ value: 0 } },
        IcuLanguage{ name: [ 'e', 'n', 0, 0 ], group: LocaleGroup{ value: 1 } },
        IcuLanguage{ name: [ 'f', 'i', 'l', 0 ], group: LocaleGroup{ value: 2 } },
        IcuLanguage{ name: [ 'n', 'b', 0, 0 ], group: LocaleGroup{ value: 3 } },
        IcuLanguage{ name: [ 'n', 'o', 0, 0 ], group: LocaleGroup{ value: 3 } },
        IcuLanguage{ name: [ 'z', 'h', 0, 0 ], group: LocaleGroup{ value: 4 } },
    ];
}

fn makeListed(tags: []const []const u8): UsedLocales {
    let list = OwnedRaiiVec<LocaleTag>.init();
    for (t of tags) {
        list.push(LocaleTag.fromSlice(t));
    }
    return UsedLocales.listed(move list);
}

fn checkListedGroups(res: ResolveWantedResult, expected: []const u16): bool {
    switch (res) {
        .Ok wanted => switch (wanted) {
            .Listed groups => {
                const slice = groups.asSlice();
                if (slice.len != expected.len) return false;
                let i: usize = 0;
                while (i < expected.len) : (i += 1) {
                    if (slice[i].value != expected[i]) return false;
                }
                return true;
            },
            .All => return false,
        },
        .Err => return false,
    }
}

/// Self-check mirroring `locales.rs::tests`: language parsing, binary search,
/// request overrides, unknown locale rejection, sorting, deduplication, and `contains`.
pub fn verifyLocalesSelfCheck(): bool {
    const langs = sampleLanguages();
    const empty_langs: [0]IcuLanguage = undefined;

    if (n := languageOf("zh-Hant-TW")) {
        if (compareName4(n, [ 'z', 'h', 0, 0 ]) != 0) return false;
    } else return false;
    if (n := languageOf("DE_at")) {
        if (compareName4(n, [ 'd', 'e', 0, 0 ]) != 0) return false;
    } else return false;
    if (languageOf("x") != null || languageOf("abcd") != null || languageOf("") != null || languageOf("d3") != null) {
        return false;
    }

    if (g := findGroup(&langs, [ 'f', 'i', 'l', 0 ])) {
        if (g.value != 2) return false;
    } else return false;
    if (findGroup(&langs, [ 'f', 'i', 0, 0 ]) != null) return false;

    const unknown_used = UsedLocales.unknown(null);
    const no_lang_res = resolveWantedGroups(unknown_used, null, empty_langs[0..0]);
    if (!no_lang_res.isAll()) return false;

    const req_tags: [4][]const u8 = [ "zh", "no", "de", "nb" ];
    const sorted_res = resolveWantedGroups(unknown_used, &req_tags, &langs);
    const exp_sorted: [3]u16 = [ 0, 3, 4 ];
    if (!checkListedGroups(sorted_res, &exp_sorted)) return false;

    const bad_req: [1][]const u8 = [ "xx" ];
    const bad_res = resolveWantedGroups(unknown_used, &bad_req, &langs);
    switch (bad_res) {
        .Err => {},
        .Ok => return false,
    }

    const used_tags: [2][]const u8 = [ "de", "xx" ];
    const listed_unknown = makeListed(&used_tags);
    const fallback_all = resolveWantedGroups(listed_unknown, null, &langs);
    if (!fallback_all.isAll()) return false;

    const override_req: [1][]const u8 = [ "en" ];
    const override_res = resolveWantedGroups(listed_unknown, &override_req, &langs);
    const exp_en: [1]u16 = [ 1 ];
    if (!checkListedGroups(override_res, &exp_en)) return false;

    return true;
}
