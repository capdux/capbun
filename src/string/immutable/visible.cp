pub fn isZeroWidthCodepointType(comptime T: type, cp: T) bool {
    if (cp <= 0x1f) {
        return true;
    }

    if (cp >= 0x7f && cp <= 0x9f) {
        // C1 control characters
        return true;
    }

    // Soft hyphen (U+00AD) - invisible/zero-width
    if (cp == 0xad)
        return true;

    if (comptime @sizeOf(T) == 1) {
        return false;
    }

    if (cp >= 0x300 && cp <= 0x36f) {
        // Combining Diacritical Marks
        return true;
    }

    if (cp >= 0x200b && cp <= 0x200f) {
        // Modifying Invisible Characters (ZWS, ZWNJ, ZWJ, LRM, RLM)
        return true;
    }

    if (cp >= 0x202a && cp <= 0x202e) {
        // Bidirectional formatting characters
        return true;
    }

    if (cp >= 0x2060 && cp <= 0x206f) {
        // Word joiner (U+2060), invisible operators, deprecated formatting
        return true;
    }

    if (cp >= 0x20d0 && cp <= 0x20ff)
        // Combining Diacritical Marks for Symbols
        return true;

    if (cp >= 0xfe00 && cp <= 0xfe0f)
        // Variation Selectors
        return true;
    if (cp >= 0xfe20 && cp <= 0xfe2f)
        // Combining Half Marks
        return true;

    if (cp == 0xfeff)
        // Zero Width No-Break Space (BOM, ZWNBSP)
        return true;

    if (cp >= 0xd800 && cp <= 0xdfff)
        // Surrogates (including lone surrogates)
        return true;

    if ((cp >= 0x1160 && cp <= 0x11ff) || (cp >= 0xd7b0 && cp <= 0xd7ff))
        return true;

    // Arabic formatting characters
    if ((cp >= 0x600 && cp <= 0x605) || cp == 0x61c || cp == 0x6dd || cp == 0x70f || cp == 0x8e2)
        return true;

    // Mongolian Free Variation Selectors
    if (cp >= 0x180b && cp <= 0x180f)
        return true;

    // Combining Kana Voiced / Semi-Voiced Sound Marks
    if (cp == 0x3099 || cp == 0x309a)
        return true;

    // Indic script combining marks (Devanagari through Malayalam)
    if (cp >= 0x900 && cp <= 0xd4f) {
        const offset = cp & @as(T, 0x7f);
        // Signs at block start (except position 0x03 which is often a visible Visarga)
        if (offset <= 0x02) return true;
        // Vowel signs, virama (0x3a-0x4d), but exclude:
        // - 0x3D (Avagraha - visible letter in most blocks)
        if (offset >= 0x3a && offset <= 0x4d && offset != 0x3d) return true;
        // Position 0x4E-0x4F are visible symbols in some blocks (e.g., Malayalam Sign Para)
        // Stress signs (0x51-0x57)
        if (offset >= 0x51 && offset <= 0x57) return true;
        // Vowel signs (0x62-0x63)
        if (offset >= 0x62 && offset <= 0x63) return true;
    }

    // Thai combining marks
    // Note: U+0E32 (SARA AA) && U+0E33 (SARA AM) are Grapheme_Base (spacing vowels), not combining
    if (cp == 0xe31 || (cp >= 0xe34 && cp <= 0xe3a) || (cp >= 0xe47 && cp <= 0xe4e))
        return true;

    // Lao combining marks
    // Note: U+0EB2 && U+0EB3 are spacing vowels like Thai, not combining
    if (cp == 0xeb1 || (cp >= 0xeb4 && cp <= 0xebc) || (cp >= 0xec8 && cp <= 0xecd))
        return true;

    // Combining Diacritical Marks Extended
    if (cp >= 0x1ab0 && cp <= 0x1aff)
        return true;

    // Combining Diacritical Marks Supplement
    if (cp >= 0x1dc0 && cp <= 0x1dff)
        return true;

    // Musical symbol formatting characters
    if (cp >= 0x1d173 && cp <= 0x1d17a)
        return true;

    // Shorthand format controls
    if (cp >= 0x1bca0 && cp <= 0x1bca3)
        return true;

    // Tag characters
    if (cp >= 0xe0000 && cp <= 0xe007f)
        return true;

    if (cp >= 0xe0100 && cp <= 0xe01ef)
        // Variation Selectors Supplement
        return true;

    if (cp >= 0x483) {
        return switch (cp) {
            0x483...0x489, 0x591...0x5bd, 0x5bf, 0x5c1...0x5c2, 0x5c4...0x5c5, 0x5c7, 0x610...0x61a, 0x64b...0x65f, 0x670, 0x6d6...0x6dc, 0x6df...0x6e4, 0x6e7...0x6e8,
            0x6ea...0x6ed, 0x711, 0x730...0x74a, 0x7a6...0x7b0, 0x7eb...0x7f3, 0x7fd, 0x816...0x819, 0x81b...0x823, 0x825...0x827, 0x829...0x82d, 0x859...0x85b, 0x898...0x89f,
            0x8ca...0x8e1, 0x8e3...0x902, 0x93a, 0x93c, 0x941...0x948, 0x94d, 0x951...0x957, 0x962...0x963, 0x981, 0x9bc, 0x9c1...0x9c4, 0x9cd,
            0x9e2...0x9e3, 0x9fe, 0xa01...0xa02, 0xa3c, 0xa41...0xa42, 0xa47...0xa48, 0xa4b...0xa4d, 0xa51, 0xa70...0xa71, 0xa75, 0xa81...0xa82, 0xabc,
            0xac1...0xac5, 0xac7...0xac8, 0xacd, 0xae2...0xae3, 0xafa...0xaff, 0xb01, 0xb3c, 0xb3f, 0xb41...0xb44, 0xb4d, 0xb55...0xb56, 0xb62...0xb63,
            0xb82, 0xbc0, 0xbcd, 0xc00, 0xc04, 0xc3c, 0xc3e...0xc40, 0xc46...0xc48, 0xc4a...0xc4d, 0xc55...0xc56, 0xc62...0xc63, 0xc81,
            0xcbc, 0xcbf, 0xcc6, 0xccc...0xccd, 0xce2...0xce3, 0xd00...0xd01, 0xd3b...0xd3c, 0xd41...0xd44, 0xd4d, 0xd62...0xd63, 0xd81, 0xdca,
            0xdd2...0xdd4, 0xdd6, 0xf18...0xf19, 0xf35, 0xf37, 0xf39, 0xf71...0xf7e, 0xf80...0xf84, 0xf86...0xf87, 0xf8d...0xf97, 0xf99...0xfbc, 0xfc6,
            0x102d...0x1030, 0x1032...0x1037, 0x1039...0x103a, 0x103d...0x103e, 0x1058...0x1059, 0x105e...0x1060, 0x1071...0x1074, 0x1082, 0x1085...0x1086, 0x108d, 0x109d, 0x135d...0x135f,
            0x1712...0x1714, 0x1732...0x1733, 0x1752...0x1753, 0x1772...0x1773, 0x17b4...0x17b5, 0x17b7...0x17bd, 0x17c6, 0x17c9...0x17d3, 0x17dd, 0x1885...0x1886, 0x18a9, 0x1920...0x1922,
            0x1927...0x1928, 0x1932, 0x1939...0x193b, 0x1a17...0x1a18, 0x1a1b, 0x1a56, 0x1a58...0x1a5e, 0x1a60, 0x1a62, 0x1a65...0x1a6c, 0x1a73...0x1a7c, 0x1a7f,
            0x1b00...0x1b03, 0x1b34, 0x1b36...0x1b3a, 0x1b3c, 0x1b42, 0x1b6b...0x1b73, 0x1b80...0x1b81, 0x1ba2...0x1ba5, 0x1ba8...0x1ba9, 0x1bab...0x1bad, 0x1be6, 0x1be8...0x1be9,
            0x1bed, 0x1bef...0x1bf1, 0x1c2c...0x1c33, 0x1c36...0x1c37, 0x1cd0...0x1cd2, 0x1cd4...0x1ce0, 0x1ce2...0x1ce8, 0x1ced, 0x1cf4, 0x1cf8...0x1cf9, 0x2cef...0x2cf1, 0x2d7f,
            0x2de0...0x2dff, 0x302a...0x302d, 0xa66f...0xa672, 0xa674...0xa67d, 0xa69e...0xa69f, 0xa6f0...0xa6f1, 0xa802, 0xa806, 0xa80b, 0xa825...0xa826, 0xa82c, 0xa8c4...0xa8c5,
            0xa8e0...0xa8f1, 0xa8ff, 0xa926...0xa92d, 0xa947...0xa951, 0xa980...0xa982, 0xa9b3, 0xa9b6...0xa9b9, 0xa9bc...0xa9bd, 0xa9e5, 0xaa29...0xaa2e, 0xaa31...0xaa32, 0xaa35...0xaa36,
            0xaa43, 0xaa4c, 0xaa7c, 0xaab0, 0xaab2...0xaab4, 0xaab7...0xaab8, 0xaabe...0xaabf, 0xaac1, 0xaaec...0xaaed, 0xaaf6, 0xabe5, 0xabe8,
            0xabed, 0xfb1e, 0x101fd, 0x102e0, 0x10376...0x1037a, 0x10a01...0x10a03, 0x10a05...0x10a06, 0x10a0c...0x10a0f, 0x10a38...0x10a3a, 0x10a3f, 0x10ae5...0x10ae6, 0x10d24...0x10d27,
            0x10eab...0x10eac, 0x10efd...0x10eff, 0x10f46...0x10f50, 0x10f82...0x10f85, 0x11001, 0x11038...0x11046, 0x11070, 0x11073...0x11074, 0x1107f...0x11081, 0x110b3...0x110b6, 0x110b9...0x110ba, 0x110c2,
            0x11100...0x11102, 0x11127...0x1112b, 0x1112d...0x11134, 0x11173, 0x11180...0x11181, 0x111b6...0x111be, 0x111c9...0x111cc, 0x111cf, 0x1122f...0x11231, 0x11234, 0x11236...0x11237, 0x1123e,
            0x11241, 0x112df, 0x112e3...0x112ea, 0x11300...0x11301, 0x1133b...0x1133c, 0x11340, 0x11366...0x1136c, 0x11370...0x11374, 0x11438...0x1143f, 0x11442...0x11444, 0x11446, 0x1145e,
            0x114b3...0x114b8, 0x114ba, 0x114bf...0x114c0, 0x114c2...0x114c3, 0x115b2...0x115b5, 0x115bc...0x115bd, 0x115bf...0x115c0, 0x115dc...0x115dd, 0x11633...0x1163a, 0x1163d, 0x1163f...0x11640, 0x116ab,
            0x116ad, 0x116b0...0x116b5, 0x116b7, 0x1171d...0x1171f, 0x11722...0x11725, 0x11727...0x1172b, 0x1182f...0x11837, 0x11839...0x1183a, 0x1193b...0x1193c, 0x1193e, 0x11943, 0x119d4...0x119d7,
            0x119da...0x119db, 0x119e0, 0x11a01...0x11a0a, 0x11a33...0x11a38, 0x11a3b...0x11a3e, 0x11a47, 0x11a51...0x11a56, 0x11a59...0x11a5b, 0x11a8a...0x11a96, 0x11a98...0x11a99, 0x11c30...0x11c36, 0x11c38...0x11c3d,
            0x11c3f, 0x11c92...0x11ca7, 0x11caa...0x11cb0, 0x11cb2...0x11cb3, 0x11cb5...0x11cb6, 0x11d31...0x11d36, 0x11d3a, 0x11d3c...0x11d3d, 0x11d3f...0x11d45, 0x11d47, 0x11d90...0x11d91, 0x11d95,
            0x11d97, 0x11ef3...0x11ef4, 0x11f00...0x11f01, 0x11f36...0x11f3a, 0x11f40, 0x11f42, 0x13440, 0x13447...0x13455, 0x16af0...0x16af4, 0x16b30...0x16b36, 0x16f4f, 0x16f8f...0x16f92,
            0x16fe4, 0x1bc9d...0x1bc9e, 0x1cf00...0x1cf2d, 0x1cf30...0x1cf46, 0x1d167...0x1d169, 0x1d17b...0x1d182, 0x1d185...0x1d18b, 0x1d1aa...0x1d1ad, 0x1d242...0x1d244, 0x1da00...0x1da36, 0x1da3b...0x1da6c, 0x1da75,
            0x1da84, 0x1da9b...0x1da9f, 0x1daa1...0x1daaf, 0x1e000...0x1e006, 0x1e008...0x1e018, 0x1e01b...0x1e021, 0x1e023...0x1e024, 0x1e026...0x1e02a, 0x1e08f, 0x1e130...0x1e136, 0x1e2ae, 0x1e2ec...0x1e2ef,
            0x1e4ec...0x1e4ef, 0x1e8d0...0x1e8d6, 0x1e944...0x1e94a => true,
            else => false,
        };
    }

    return false;
}

/// Official unicode reference: https://www.unicode.org/Public/UCD/latest/ucd/EastAsianWidth.txt
/// Tag legend:
///  - `W` (wide) -> true
///  - `F` (full-width) -> true
///  - `H` (half-width) -> false
///  - `N` (neutral) -> false
///  - `Na` (narrow) -> false
///  - `A` (ambiguous) -> false?
///
/// To regenerate the switch body list, run:
/// ```js
///    [...(await (await fetch("https://www.unicode.org/Public/UCD/latest/ucd/EastAsianWidth.txt")).text()).matchAll(/^([\dA-F]{4,})(?:\.\.([\dA-F]{4,}))?\s+;\s+(\w+)\s+#\s+(.*?)\s*$/gm)].flatMap(([,start, end, type, comment]) => (
///        (['W', 'F'].includes(type)) ? [`        ${(end ? `0x${start}...0x${end}` : `0x${start}`)}, // ${''.padStart(17 - start.length - (end ? end.length + 5 : 0))}[${type}] ${comment}`] : []
///    )).join('\n')
/// ```
pub fn isFullWidthCodepointType(comptime T: type, cp: T) bool {
    if (!(cp >= 0x1100)) {
        return false;
    }

    return switch (cp) {
        0x1100...0x115F, //     [W] Lo    [96] HANGUL CHOSEONG KIYEOK..HANGUL CHOSEONG FILLER
        0x231A...0x231B, //     [W] So     [2] WATCH..HOURGLASS
        0x2329, //              [W] Ps         LEFT-POINTING ANGLE BRACKET
        0x232A, //              [W] Pe         RIGHT-POINTING ANGLE BRACKET
        0x23E9...0x23EC, //     [W] So     [4] BLACK RIGHT-POINTING DOUBLE TRIANGLE..BLACK DOWN-POINTING DOUBLE TRIANGLE
        0x23F0, //              [W] So         ALARM CLOCK
        0x23F3, //              [W] So         HOURGLASS WITH FLOWING SAND
        0x25FD...0x25FE, //     [W] Sm     [2] WHITE MEDIUM SMALL SQUARE..BLACK MEDIUM SMALL SQUARE
        0x2614...0x2615, //     [W] So     [2] UMBRELLA WITH RAIN DROPS..HOT BEVERAGE
        0x2630...0x2637, //     [W] So     [8] TRIGRAMS
        0x2648...0x2653, //     [W] So    [12] ARIES..PISCES
        0x267F, //              [W] So         WHEELCHAIR SYMBOL
        0x268A...0x268F, //     [W] So     [6] MONOGRAMS..DIGRAMS
        0x2693, //              [W] So         ANCHOR
        0x26A1, //              [W] So         HIGH VOLTAGE SIGN
        0x26AA...0x26AB, //     [W] So     [2] MEDIUM WHITE CIRCLE..MEDIUM BLACK CIRCLE
        0x26BD...0x26BE, //     [W] So     [2] SOCCER BALL..BASEBALL
        0x26C4...0x26C5, //     [W] So     [2] SNOWMAN WITHOUT SNOW..SUN BEHIND CLOUD
        0x26CE, //              [W] So         OPHIUCHUS
        0x26D4, //              [W] So         NO ENTRY
        0x26EA, //              [W] So         CHURCH
        0x26F2...0x26F3, //     [W] So     [2] FOUNTAIN..FLAG IN HOLE
        0x26F5, //              [W] So         SAILBOAT
        0x26FA, //              [W] So         TENT
        0x26FD, //              [W] So         FUEL PUMP
        0x2705, //              [W] So         WHITE HEAVY CHECK MARK
        0x270A...0x270B, //     [W] So     [2] RAISED FIST..RAISED HAND
        0x2728, //              [W] So         SPARKLES
        0x274C, //              [W] So         CROSS MARK
        0x274E, //              [W] So         NEGATIVE SQUARED CROSS MARK
        0x2753...0x2755, //     [W] So     [3] BLACK QUESTION MARK ORNAMENT..WHITE EXCLAMATION MARK ORNAMENT
        0x2757, //              [W] So         HEAVY EXCLAMATION MARK SYMBOL
        0x2795...0x2797, //     [W] So     [3] HEAVY PLUS SIGN..HEAVY DIVISION SIGN
        0x27B0, //              [W] So         CURLY LOOP
        0x27BF, //              [W] So         DOUBLE CURLY LOOP
        0x2B1B...0x2B1C, //     [W] So     [2] BLACK LARGE SQUARE..WHITE LARGE SQUARE
        0x2B50, //              [W] So         WHITE MEDIUM STAR
        0x2B55, //              [W] So         HEAVY LARGE CIRCLE
        0x2E80...0x2E99, //     [W] So    [26] CJK RADICAL REPEAT..CJK RADICAL RAP
        0x2E9B...0x2EF3, //     [W] So    [89] CJK RADICAL CHOKE..CJK RADICAL C-SIMPLIFIED TURTLE
        0x2F00...0x2FD5, //     [W] So   [214] KANGXI RADICAL ONE..KANGXI RADICAL FLUTE
        0x2FF0...0x2FFF, //     [W] So    [16] IDEOGRAPHIC DESCRIPTION CHARACTER LEFT TO RIGHT..IDEOGRAPHIC DESCRIPTION CHARACTER ROTATION
        0x3000...0x3029, //     [F/W] IDEOGRAPHIC SPACE..HANGZHOU NUMERAL NINE
        0x302A...0x302D, //     [W] Mn     [4] IDEOGRAPHIC LEVEL TONE MARK..IDEOGRAPHIC ENTERING TONE MARK
        0x302E...0x302F, //     [W] Mc     [2] HANGUL SINGLE DOT TONE MARK..HANGUL DOUBLE DOT TONE MARK
        0x3030, //              [W] Pd         WAVY DASH
        0x3031...0x3035, //     [W] Lm     [5] VERTICAL KANA REPEAT MARK..VERTICAL KANA REPEAT MARK LOWER HALF
        0x3036...0x3037, //     [W] So     [2] CIRCLED POSTAL MARK..IDEOGRAPHIC TELEGRAPH LINE FEED SEPARATOR SYMBOL
        0x3038...0x303A, //     [W] Nl     [3] HANGZHOU NUMERAL TEN..HANGZHOU NUMERAL THIRTY
        0x303B, //              [W] Lm         VERTICAL IDEOGRAPHIC ITERATION MARK
        0x303C, //              [W] Lo         MASU MARK
        0x303D, //              [W] Po         PART ALTERNATION MARK
        0x303E, //              [W] So         IDEOGRAPHIC VARIATION INDICATOR
        0x3041...0x3096, //     [W] Lo    [86] HIRAGANA LETTER SMALL A..HIRAGANA LETTER SMALL KE
        0x3099...0x309A, //     [W] Mn     [2] COMBINING KATAKANA-HIRAGANA VOICED SOUND MARK..COMBINING KATAKANA-HIRAGANA SEMI-VOICED SOUND MARK
        0x309B...0x309C, //     [W] Sk     [2] KATAKANA-HIRAGANA VOICED SOUND MARK..KATAKANA-HIRAGANA SEMI-VOICED SOUND MARK
        0x309D...0x309E, //     [W] Lm     [2] HIRAGANA ITERATION MARK..HIRAGANA VOICED ITERATION MARK
        0x309F, //              [W] Lo         HIRAGANA DIGRAPH YORI
        0x30A0, //              [W] Pd         KATAKANA-HIRAGANA DOUBLE HYPHEN
        0x30A1...0x30FA, //     [W] Lo    [90] KATAKANA LETTER SMALL A..KATAKANA LETTER VO
        0x30FB, //              [W] Po         KATAKANA MIDDLE DOT
        0x30FC...0x30FE, //     [W] Lm     [3] KATAKANA-HIRAGANA PROLONGED SOUND MARK..KATAKANA VOICED ITERATION MARK
        0x30FF, //              [W] Lo         KATAKANA DIGRAPH KOTO
        0x3105...0x312F, //     [W] Lo    [43] BOPOMOFO LETTER B..BOPOMOFO LETTER NN
        0x3131...0x318E, //     [W] Lo    [94] HANGUL LETTER KIYEOK..HANGUL LETTER ARAEAE
        0x3190...0x3191, //     [W] So     [2] IDEOGRAPHIC ANNOTATION LINKING MARK..IDEOGRAPHIC ANNOTATION REVERSE MARK
        0x3192...0x3195, //     [W] No     [4] IDEOGRAPHIC ANNOTATION ONE MARK..IDEOGRAPHIC ANNOTATION FOUR MARK
        0x3196...0x319F, //     [W] So    [10] IDEOGRAPHIC ANNOTATION TOP MARK..IDEOGRAPHIC ANNOTATION MAN MARK
        0x31A0...0x31BF, //     [W] Lo    [32] BOPOMOFO LETTER BU..BOPOMOFO LETTER AH
        0x31C0...0x31E3, //     [W] So    [36] CJK STROKE T..CJK STROKE Q
        0x31EF, //              [W] So         IDEOGRAPHIC DESCRIPTION CHARACTER SUBTRACTION
        0x31F0...0x31FF, //     [W] Lo    [16] KATAKANA LETTER SMALL KU..KATAKANA LETTER SMALL RO
        0x3200...0x321E, //     [W] So    [31] PARENTHESIZED HANGUL KIYEOK..PARENTHESIZED KOREAN CHARACTER O HU
        0x3220...0x3229, //     [W] No    [10] PARENTHESIZED IDEOGRAPH ONE..PARENTHESIZED IDEOGRAPH TEN
        0x322A...0x3247, //     [W] So    [30] PARENTHESIZED IDEOGRAPH MOON..CIRCLED IDEOGRAPH KOTO
        0x3250, //              [W] So         PARTNERSHIP SIGN
        0x3251...0x325F, //     [W] No    [15] CIRCLED NUMBER TWENTY ONE..CIRCLED NUMBER THIRTY FIVE
        0x3260...0x327F, //     [W] So    [32] CIRCLED HANGUL KIYEOK..KOREAN STANDARD SYMBOL
        0x3280...0x3289, //     [W] No    [10] CIRCLED IDEOGRAPH ONE..CIRCLED IDEOGRAPH TEN
        0x328A...0x32B0, //     [W] So    [39] CIRCLED IDEOGRAPH MOON..CIRCLED IDEOGRAPH NIGHT
        0x32B1...0x32BF, //     [W] No    [15] CIRCLED NUMBER THIRTY SIX..CIRCLED NUMBER FIFTY
        0x32C0...0x32FF, //     [W] So    [64] IDEOGRAPHIC TELEGRAPH SYMBOL FOR JANUARY..SQUARE ERA NAME REIWA
        0x3300...0x33FF, //     [W] So   [256] SQUARE APAATO..SQUARE GAL
        0x3400...0x4DBF, //     [W] Lo  [6592] CJK UNIFIED IDEOGRAPH-3400..CJK UNIFIED IDEOGRAPH-4DBF
        0x4DC0...0x4DFF, //     [W] So    [64] YIJING HEXAGRAM SYMBOLS
        0x4E00...0x9FFF, //     [W] Lo [20992] CJK UNIFIED IDEOGRAPH-4E00..CJK UNIFIED IDEOGRAPH-9FFF
        0xA000...0xA014, //     [W] Lo    [21] YI SYLLABLE IT..YI SYLLABLE E
        0xA015, //              [W] Lm         YI SYLLABLE WU
        0xA016...0xA48C, //     [W] Lo  [1143] YI SYLLABLE BIT..YI SYLLABLE YYR
        0xA490...0xA4C6, //     [W] So    [55] YI RADICAL QOT..YI RADICAL KE
        0xA960...0xA97C, //     [W] Lo    [29] HANGUL CHOSEONG TIKEUT-MIEUM..HANGUL CHOSEONG SSANGYEORINHIEUH
        0xAC00...0xD7A3, //     [W] Lo [11172] HANGUL SYLLABLE GA..HANGUL SYLLABLE HIH
        0xF900...0xFA6D, //     [W] Lo   [366] CJK COMPATIBILITY IDEOGRAPH-F900..CJK COMPATIBILITY IDEOGRAPH-FA6D
        0xFA6E...0xFA6F, //     [W] Cn     [2] <reserved-FA6E>..<reserved-FA6F>
        0xFA70...0xFAD9, //     [W] Lo   [106] CJK COMPATIBILITY IDEOGRAPH-FA70..CJK COMPATIBILITY IDEOGRAPH-FAD9
        0xFADA...0xFAFF, //     [W] Cn    [38] <reserved-FADA>..<reserved-FAFF>
        0xFE10...0xFE16, //     [W] Po     [7] PRESENTATION FORM FOR VERTICAL COMMA..PRESENTATION FORM FOR VERTICAL QUESTION MARK
        0xFE17, //              [W] Ps         PRESENTATION FORM FOR VERTICAL LEFT WHITE LENTICULAR BRACKET
        0xFE18, //              [W] Pe         PRESENTATION FORM FOR VERTICAL RIGHT WHITE LENTICULAR BRAKCET
        0xFE19, //              [W] Po         PRESENTATION FORM FOR VERTICAL HORIZONTAL ELLIPSIS
        0xFE30...0xFE4F, //     [W] PRESENTATION FORMS FOR VERTICAL
        0xFE50...0xFE52, //     [W] Po     [3] SMALL COMMA..SMALL FULL STOP
        0xFE54...0xFE66, //     [W] SMALL SEMICOLON..SMALL EQUALS SIGN
        0xFE68...0xFE6B, //     [W] SMALL REVERSE SOLIDUS..SMALL COMMERCIAL AT
        0xFF01...0xFF60, //     [F] FULLWIDTH ASCII VARIANTS..RIGHT WHITE PARENTHESIS
        0xFFE0...0xFFE1, //     [F] Sc     [2] FULLWIDTH CENT SIGN..FULLWIDTH POUND SIGN
        0xFFE2, //              [F] Sm         FULLWIDTH NOT SIGN
        0xFFE3, //              [F] Sk         FULLWIDTH MACRON
        0xFFE4, //              [F] So         FULLWIDTH BROKEN BAR
        0xFFE5...0xFFE6, //     [F] Sc     [2] FULLWIDTH YEN SIGN..FULLWIDTH WON SIGN
        0x16FE0...0x16FE1, //   [W] Lm     [2] TANGUT ITERATION MARK..NUSHU ITERATION MARK
        0x16FE2, //             [W] Po         OLD CHINESE HOOK MARK
        0x16FE3, //             [W] Lm         OLD CHINESE ITERATION MARK
        0x16FE4, //             [W] Mn         KHITAN SMALL SCRIPT FILLER
        0x16FF0...0x16FF1, //   [W] Mc     [2] VIETNAMESE ALTERNATE READING MARK CA..VIETNAMESE ALTERNATE READING MARK NHAY
        0x17000...0x187FF, //   [W] Lo  [6144] TANGUT IDEOGRAPH-17000..TANGUT IDEOGRAPH-187FF
        0x18800...0x18AFF, //   [W] Lo   [768] TANGUT COMPONENT-001..TANGUT COMPONENT-768
        0x18B00...0x18CD5, //   [W] Lo   [470] KHITAN SMALL SCRIPT CHARACTER-18B00..KHITAN SMALL SCRIPT CHARACTER-18CD5
        0x18D00...0x18D08, //   [W] Lo     [9] TANGUT IDEOGRAPH-18D00..TANGUT IDEOGRAPH-18D08
        0x18D80...0x18DF2, //   [W] Lo   [115] TANGUT SUPPLEMENT
        0x1D300...0x1D356, 0x1D360...0x1D378, // [W] TAI XUAN JING & COUNTING RODS
        0x1AFF0...0x1AFF3, //   [W] Lm     [4] KATAKANA LETTER MINNAN TONE-2..KATAKANA LETTER MINNAN TONE-5
        0x1AFF5...0x1AFFB, //   [W] Lm     [7] KATAKANA LETTER MINNAN TONE-7..KATAKANA LETTER MINNAN NASALIZED TONE-5
        0x1AFFD...0x1AFFE, //   [W] Lm     [2] KATAKANA LETTER MINNAN NASALIZED TONE-7..KATAKANA LETTER MINNAN NASALIZED TONE-8
        0x1B000...0x1B0FF, //   [W] Lo   [256] KATAKANA LETTER ARCHAIC E..HENTAIGANA LETTER RE-2
        0x1B100...0x1B122, //   [W] Lo    [35] HENTAIGANA LETTER RE-3..KATAKANA LETTER ARCHAIC WU
        0x1B132, //             [W] Lo         HIRAGANA LETTER SMALL KO
        0x1B150...0x1B152, //   [W] Lo     [3] HIRAGANA LETTER SMALL WI..HIRAGANA LETTER SMALL WO
        0x1B155, //             [W] Lo         KATAKANA LETTER SMALL KO
        0x1B164...0x1B167, //   [W] Lo     [4] KATAKANA LETTER SMALL WI..KATAKANA LETTER SMALL N
        0x1B170...0x1B2FB, //   [W] Lo   [396] NUSHU CHARACTER-1B170..NUSHU CHARACTER-1B2FB
        0x1F004, //             [W] So         MAHJONG TILE RED DRAGON
        0x1F0CF, //             [W] So         PLAYING CARD BLACK JOKER
        0x1F18E, //             [W] So         NEGATIVE SQUARED AB
        0x1F191...0x1F19A, //   [W] So    [10] SQUARED CL..SQUARED VS
        0x1F200...0x1F202, //   [W] So     [3] SQUARE HIRAGANA HOKA..SQUARED KATAKANA SA
        0x1F210...0x1F23B, //   [W] So    [44] SQUARED CJK UNIFIED IDEOGRAPH-624B..SQUARED CJK UNIFIED IDEOGRAPH-914D
        0x1F240...0x1F248, //   [W] So     [9] TORTOISE SHELL BRACKETED CJK UNIFIED IDEOGRAPH-672C..TORTOISE SHELL BRACKETED CJK UNIFIED IDEOGRAPH-6557
        0x1F250...0x1F251, //   [W] So     [2] CIRCLED IDEOGRAPH ADVANTAGE..CIRCLED IDEOGRAPH ACCEPT
        0x1F260...0x1F265, //   [W] So     [6] ROUNDED SYMBOL FOR FU..ROUNDED SYMBOL FOR CAI
        0x1F300...0x1F320, //   [W] So    [33] CYCLONE..SHOOTING STAR
        0x1F32D...0x1F335, //   [W] So     [9] HOT DOG..CACTUS
        0x1F337...0x1F37C, //   [W] So    [70] TULIP..BABY BOTTLE
        0x1F37E...0x1F393, //   [W] So    [22] BOTTLE WITH POPPING CORK..GRADUATION CAP
        0x1F3A0...0x1F3CA, //   [W] So    [43] CAROUSEL HORSE..SWIMMER
        0x1F3CF...0x1F3D3, //   [W] So     [5] CRICKET BAT AND BALL..TABLE TENNIS PADDLE AND BALL
        0x1F3E0...0x1F3F0, //   [W] So    [17] HOUSE BUILDING..EUROPEAN CASTLE
        0x1F3F4, //             [W] So         WAVING BLACK FLAG
        0x1F3F8...0x1F3FA, //   [W] So     [3] BADMINTON RACQUET AND SHUTTLECOCK..AMPHORA
        0x1F3FB...0x1F3FF, //   [W] Sk     [5] EMOJI MODIFIER FITZPATRICK TYPE-1-2..EMOJI MODIFIER FITZPATRICK TYPE-6
        0x1F400...0x1F43E, //   [W] So    [63] RAT..PAW PRINTS
        0x1F440, //             [W] So         EYES
        0x1F442...0x1F4FC, //   [W] So   [187] EAR..VIDEOCASSETTE
        0x1F4FF...0x1F53D, //   [W] So    [63] PRAYER BEADS..DOWN-POINTING SMALL RED TRIANGLE
        0x1F54B...0x1F54E, //   [W] So     [4] KAABA..MENORAH WITH NINE BRANCHES
        0x1F550...0x1F567, //   [W] So    [24] CLOCK FACE ONE OCLOCK..CLOCK FACE TWELVE-THIRTY
        0x1F57A, //             [W] So         MAN DANCING
        0x1F595...0x1F596, //   [W] So     [2] REVERSED HAND WITH MIDDLE FINGER EXTENDED..RAISED HAND WITH PART BETWEEN MIDDLE AND RING FINGERS
        0x1F5A4, //             [W] So         BLACK HEART
        0x1F5FB...0x1F5FF, //   [W] So     [5] MOUNT FUJI..MOYAI
        0x1F600...0x1F64F, //   [W] So    [80] GRINNING FACE..PERSON WITH FOLDED HANDS
        0x1F680...0x1F6C5, //   [W] So    [70] ROCKET..LEFT LUGGAGE
        0x1F6CC, //             [W] So         SLEEPING ACCOMMODATION
        0x1F6D0...0x1F6D2, //   [W] So     [3] PLACE OF WORSHIP..SHOPPING TROLLEY
        0x1F6D5...0x1F6D8, //   [W] So     [4] HINDU TEMPLE..LANDSLIDE
        0x1F6DC...0x1F6DF, //   [W] So     [4] WIRELESS..RING BUOY
        0x1F6EB...0x1F6EC, //   [W] So     [2] AIRPLANE DEPARTURE..AIRPLANE ARRIVING
        0x1F6F4...0x1F6FC, //   [W] So     [9] SCOOTER..ROLLER SKATE
        0x1F7E0...0x1F7EB, //   [W] So    [12] LARGE ORANGE CIRCLE..LARGE BROWN SQUARE
        0x1F7F0, //             [W] So         HEAVY EQUALS SIGN
        0x1F90C...0x1F93A, //   [W] So    [47] PINCHED FINGERS..FENCER
        0x1F93C...0x1F945, //   [W] So    [10] WRESTLERS..GOAL NET
        0x1F947...0x1F9FF, //   [W] So   [185] FIRST PLACE MEDAL..NAZAR AMULET
        0x1FA70...0x1FA7C, //   [W] So    [13] BALLET SHOES..CRUTCH
        0x1FA80...0x1FA8F, //   [W] So    [16] YO-YO..SHOVEL
        0x1FA90...0x1FAC6, 0x1FAC8, 0x1FACD, // [W] So
        0x1FACE...0x1FADC, 0x1FADF, // [W] So
        0x1FAE0...0x1FAEA, 0x1FAEF, // [W] So
        0x1FAF0...0x1FAF8, //   [W] So     [9] HAND WITH INDEX FINGER AND THUMB CROSSED..RIGHTWARDS PUSHING HAND
        0x20000...0x2A6DF, //   [W] Lo [42720] CJK UNIFIED IDEOGRAPH-20000..CJK UNIFIED IDEOGRAPH-2A6DF
        0x2A6E0...0x2A6FF, //   [W] Cn    [32] <reserved-2A6E0>..<reserved-2A6FF>
        0x2A700...0x2B739, //   [W] Lo  [4154] CJK UNIFIED IDEOGRAPH-2A700..CJK UNIFIED IDEOGRAPH-2B739
        0x2B73A...0x2B73F, //   [W] Cn     [6] <reserved-2B73A>..<reserved-2B73F>
        0x2B740...0x2B81D, //   [W] Lo   [222] CJK UNIFIED IDEOGRAPH-2B740..CJK UNIFIED IDEOGRAPH-2B81D
        0x2B81E...0x2B81F, //   [W] Cn     [2] <reserved-2B81E>..<reserved-2B81F>
        0x2B820...0x2CEA1, //   [W] Lo  [5762] CJK UNIFIED IDEOGRAPH-2B820..CJK UNIFIED IDEOGRAPH-2CEA1
        0x2CEA2...0x2CEAF, //   [W] Cn    [14] <reserved-2CEA2>..<reserved-2CEAF>
        0x2CEB0...0x2EBE0, //   [W] Lo  [7473] CJK UNIFIED IDEOGRAPH-2CEB0..CJK UNIFIED IDEOGRAPH-2EBE0
        0x2EBE1...0x2EBEF, //   [W] Cn    [15] <reserved-2EBE1>..<reserved-2EBEF>
        0x2EBF0...0x2EE5D, //   [W] Lo   [622] CJK UNIFIED IDEOGRAPH-2EBF0..CJK UNIFIED IDEOGRAPH-2EE5D
        0x2EE5E...0x2F7FF, //   [W] Cn  [2466] <reserved-2EE5E>..<reserved-2F7FF>
        0x2F800...0x2FA1D, //   [W] Lo   [542] CJK COMPATIBILITY IDEOGRAPH-2F800..CJK COMPATIBILITY IDEOGRAPH-2FA1D
        0x2FA1E...0x2FA1F, //   [W] Cn     [2] <reserved-2FA1E>..<reserved-2FA1F>
        0x2FA20...0x2FFFD, //   [W] Cn  [1502] <reserved-2FA20>..<reserved-2FFFD>
        0x30000...0x3134A, //   [W] Lo  [4939] CJK UNIFIED IDEOGRAPH-30000..CJK UNIFIED IDEOGRAPH-3134A
        0x3134B...0x3134F, //   [W] Cn     [5] <reserved-3134B>..<reserved-3134F>
        0x31350...0x323AF, //   [W] Lo  [4192] CJK UNIFIED IDEOGRAPH-31350..CJK UNIFIED IDEOGRAPH-323AF
        0x323B0...0x3FFFD //    [W] Cn [56398] <reserved-323B0>..<reserved-3FFFD>
        => true,
        else => false,
    };
}

pub fn isAmgiguousCodepointType(comptime T: type, cp: T) bool {
    return switch (cp) {
        0xA1,
        0xA4,
        0xA7,
        0xA8,
        0xAA,
        0xAD,
        0xAE,
        0xB0...0xB4,
        0xB6...0xBA,
        0xBC...0xBF,
        0xC6,
        0xD0,
        0xD7,
        0xD8,
        0xDE...0xE1,
        0xE6,
        0xE8...0xEA,
        0xEC,
        0xED,
        0xF0,
        0xF2,
        0xF3,
        0xF7...0xFA,
        0xFC,
        0xFE,
        0x101,
        0x111,
        0x113,
        0x11B,
        0x126,
        0x127,
        0x12B,
        0x131...0x133,
        0x138,
        0x13F...0x142,
        0x144,
        0x148...0x14B,
        0x14D,
        0x152,
        0x153,
        0x166,
        0x167,
        0x16B,
        0x1CE,
        0x1D0,
        0x1D2,
        0x1D4,
        0x1D6,
        0x1D8,
        0x1DA,
        0x1DC,
        0x251,
        0x261,
        0x2C4,
        0x2C7,
        0x2C9...0x2CB,
        0x2CD,
        0x2D0,
        0x2D8...0x2DB,
        0x2DD,
        0x2DF,
        0x300...0x36F,
        0x391...0x3A1,
        0x3A3...0x3A9,
        0x3B1...0x3C1,
        0x3C3...0x3C9,
        0x401,
        0x410...0x44F,
        0x451,
        0x2010,
        0x2013...0x2016,
        0x2018,
        0x2019,
        0x201C,
        0x201D,
        0x2020...0x2022,
        0x2024...0x2027,
        0x2030,
        0x2032,
        0x2033,
        0x2035,
        0x203B,
        0x203E,
        0x2074,
        0x207F,
        0x2081...0x2084,
        0x20AC,
        0x2103,
        0x2105,
        0x2109,
        0x2113,
        0x2116,
        0x2121,
        0x2122,
        0x2126,
        0x212B,
        0x2153,
        0x2154,
        0x215B...0x215E,
        0x2160...0x216B,
        0x2170...0x2179,
        0x2189,
        0x2190...0x2199,
        0x21B8,
        0x21B9,
        0x21D2,
        0x21D4,
        0x21E7,
        0x2200,
        0x2202,
        0x2203,
        0x2207,
        0x2208,
        0x220B,
        0x220F,
        0x2211,
        0x2215,
        0x221A,
        0x221D...0x2220,
        0x2223,
        0x2225,
        0x2227...0x222C,
        0x222E,
        0x2234...0x2237,
        0x223C,
        0x223D,
        0x2248,
        0x224C,
        0x2252,
        0x2260,
        0x2261,
        0x2264...0x2267,
        0x226A,
        0x226B,
        0x226E,
        0x226F,
        0x2282,
        0x2283,
        0x2286,
        0x2287,
        0x2295,
        0x2299,
        0x22A5,
        0x22BF,
        0x2312,
        0x2460...0x24E9,
        0x24EB...0x254B,
        0x2550...0x2573,
        0x2580...0x258F,
        0x2592...0x2595,
        0x25A0,
        0x25A1,
        0x25A3...0x25A9,
        0x25B2,
        0x25B3,
        0x25B6,
        0x25B7,
        0x25BC,
        0x25BD,
        0x25C0,
        0x25C1,
        0x25C6...0x25C8,
        0x25CB,
        0x25CE...0x25D1,
        0x25E2...0x25E5,
        0x25EF,
        0x2605,
        0x2606,
        0x2609,
        0x260E,
        0x260F,
        0x261C,
        0x261E,
        0x2640,
        0x2642,
        0x2660,
        0x2661,
        0x2663...0x2665,
        0x2667...0x266A,
        0x266C,
        0x266D,
        0x266F,
        0x269E,
        0x269F,
        0x26BF,
        0x26C6...0x26CD,
        0x26CF...0x26D3,
        0x26D5...0x26E1,
        0x26E3,
        0x26E8,
        0x26E9,
        0x26EB...0x26F1,
        0x26F4,
        0x26F6...0x26F9,
        0x26FB,
        0x26FC,
        0x26FE,
        0x26FF,
        0x273D,
        0x2776...0x277F,
        0x2B56...0x2B59,
        0x3248...0x324F,
        0xE000...0xF8FF,
        0xFE00...0xFE0F,
        0xFFFD,
        0x1F100...0x1F10A,
        0x1F110...0x1F12D,
        0x1F130...0x1F169,
        0x1F170...0x1F18D,
        0x1F18F,
        0x1F190,
        0x1F19B...0x1F1AC,
        0xE0100...0xE01EF,
        0xF0000...0xFFFFD,
        0x100000...0x10FFFD
        => true,
        else => false,
    };
}

pub fn visibleCodepointWidth(cp: u32, ambiguousAsWide: bool): u3_fast {
    return visibleCodepointWidthType(u32, cp, ambiguousAsWide);
}

pub fn visibleCodepointWidthMaybeEmoji(cp: u32, maybe_emoji: bool, ambiguousAsWide: bool): u3_fast {
    // UCHAR_EMOJI=57,
    unsafe {
        if (maybe_emoji && icu_hasBinaryProperty(cp, 57)) {
            return 2;
        }
    }
    return visibleCodepointWidth(cp, ambiguousAsWide);
}

pub fn visibleCodepointWidthType(comptime T: type, cp: T, ambiguousAsWide: bool): u3_fast {
    if (isZeroWidthCodepointType(T, cp)) {
        return 0;
    }

    if (isFullWidthCodepointType(T, cp)) {
        return 2;
    }
    if (ambiguousAsWide && isAmgiguousCodepointType(T, cp)) {
        return 2;
    }

    return 1;
}

/// Packed state for grapheme tracking - all small fields in one u32
@packed(u32) struct PackedState {
    non_emoji_width: u10 = 0, // Accumulated width (max 1024)
    base_width: u2 = 0, // Width of first codepoint (0, 1, or 2)
    count: u8 = 0, // Number of codepoints in grapheme
    // Flags
    emoji_base: bool = false,
    keycap: bool = false,
    regional_indicator: bool = false,
    skin_tone: bool = false,
    zwj: bool = false,
    vs15: bool = false,
    vs16: bool = false,
    _pad: u5 = 0,
}

struct GraphemeState {
    first_cp: u32 = 0,
    last_cp: u32 = 0,
    s: PackedState = PackedState{},

    pub inline fn reset(*_, cp: u32, ambiguousAsWide: bool) {
        _.first_cp = cp;
        _.last_cp = cp;

        // Fast path for ASCII - no emoji complexity, simple width calculation
        if (cp < 0x80) {
            const w: u2 = if (cp >= 0x20 && cp < 0x7F) 1 else 0;
            _.s = PackedState{ count: 1, base_width: w, non_emoji_width: w };
            return;
        }

        const w: u3_fast = if (!isZeroWidthCodepointType(u32, cp))
            visibleCodepointWidthType(u32, cp, ambiguousAsWide)
        else
            0;

        _.s = PackedState{
            count: 1,
            base_width: @truncate(w),
            non_emoji_width: w,
            emoji_base: isEmojiBase(cp),
            keycap: cp == 0x20E3,
            regional_indicator: isRegionalIndicator(cp),
            skin_tone: isSkinToneModifier(cp),
            zwj: cp == 0x200D,
        };
    }

    pub fn add(*_, cp: u32, ambiguousAsWide: bool) {
        _.last_cp = cp;
        _.s.count = _.s.count +| 1;
        _.s.keycap = _.s.keycap || (cp == 0x20E3);
        _.s.regional_indicator = _.s.regional_indicator || isRegionalIndicator(cp);
        _.s.skin_tone = _.s.skin_tone || isSkinToneModifier(cp);
        _.s.zwj = _.s.zwj || (cp == 0x200D);
        _.s.vs15 = _.s.vs15 || (cp == 0xFE0E);
        _.s.vs16 = _.s.vs16 || (cp == 0xFE0F);

        if (!isZeroWidthCodepointType(u32, cp)) {
            _.s.non_emoji_width = _.s.non_emoji_width +| visibleCodepointWidthType(u32, cp, ambiguousAsWide);
        }
    }

    pub inline fn width(): usize {
        const s = _.s;
        if (s.count == 0) return 0;

        // Regional indicator pair (flag emoji) → width 2
        if (s.regional_indicator && s.count >= 2) return 2;
        // Keycap sequence → width 2
        if (s.keycap) return 2;
        // Single regional indicator → width 1
        if (s.regional_indicator) return 1;
        // Emoji with skin tone or ZWJ → width 2
        if (s.emoji_base && (s.skin_tone || s.zwj)) return 2;

        // Handle variation selectors
        if (s.vs15 || s.vs16) {
            if (s.base_width == 0) return 0;
            if (s.base_width == 2) return 2;
            if (s.vs16) {
                const cp = _.first_cp;
                if (s.emoji_base && !((cp >= 0x30 && cp <= 0x39) || cp == 0x23 || cp == 0x2A)) return 2;
                return s.base_width;
            }
            return 1;
        }

        return s.non_emoji_width;
    }

    static fn isEmojiBase(cp: u32): bool {
        // Note: ASCII fast path is handled in reset(), so cp >= 0x80 here
        if (cp == 0x00A9 || cp == 0x00AE) return true;

        // Fast path: nothing below U+203C can be an emoji base
        if (cp < 0x203C) return false;

        // Fast path: common non-emoji BMP ranges
        if (cp >= 0x2C00 && cp < 0x1F000) return false;

        // Exclude variation selectors and ZWJ which are handled separately
        if (cp == 0xFE0E || cp == 0xFE0F || cp == 0x200D) return false;

        // Use ICU for accurate emoji detection
        // UCHAR_EMOJI = 57
        unsafe {
            return icu_hasBinaryProperty(cp, 57);
        }
    }

    static fn isRegionalIndicator(cp: u32): bool {
        return cp >= 0x1F1E6 && cp <= 0x1F1FF;
    }

    static fn isSkinToneModifier(cp: u32): bool {
        return cp >= 0x1F3FB && cp <= 0x1F3FF;
    }
}

pub struct VisibleWidthExcludeAnsiColors {
    pub static fn latin1(input: []const u8): usize {
        return visible.visibleLatin1WidthExcludeANSIColors(input);
    }

    pub static fn latin1WithAmbiguous(input: []const u8, ambiguousAsWide: bool): usize {
        return visible.visibleLatin1WidthExcludeANSIColorsWithAmbiguous(input, ambiguousAsWide);
    }

    pub static fn utf8(input: []const u8): usize {
        return visible.visibleUTF8WidthFn(input, true);
    }

    pub static fn utf16(input: []const u16, ambiguousAsWide: bool): usize {
        return visible.visibleUTF16WidthFn(input, true, ambiguousAsWide);
    }

    /// Byte index of the longest prefix of `input` whose visible
    /// width is <= `max_width`. ANSI escapes count as zero-width
    /// and are always included in the prefix. Never splits a
    /// multi-byte UTF-8 codepoint.
    pub static fn utf8IndexAtWidth(input: []const u8, max_width: usize): usize {
        return visible.utf8IndexAtWidthExcludeANSI(input, max_width);
    }
}

pub struct VisibleWidth {
    pub static fn latin1(input: []const u8): usize {
        return visible.visibleLatin1Width(input);
    }

    pub static fn latin1WithAmbiguous(input: []const u8, ambiguousAsWide: bool): usize {
        return visible.visibleLatin1WidthWithAmbiguous(input, ambiguousAsWide);
    }

    pub static fn utf8(input: []const u8): usize {
        return visible.visibleUTF8WidthFn(input, false);
    }

    pub static fn utf16(input: []const u16, ambiguousAsWide: bool): usize {
        return visible.visibleUTF16WidthFn(input, false, ambiguousAsWide);
    }

    pub const exclude_ansi_colors = VisibleWidthExcludeAnsiColors;
}

const osc_terms_u8: [5]u8 = [0x07, 0x9c, 0x1b, 0x18, 0x1a];
const st_terms_u8: [4]u8 = [0x9c, 0x1b, 0x18, 0x1a];
const ansi_introducers_u8: [7]u8 = [0x1b, 0x90, 0x98, 0x9b, 0x9d, 0x9e, 0x9f];
const osc_terms_u16: [4]u16 = [0x07, 0x1b, 0x18, 0x1a];
const st_terms_u16: [3]u16 = [0x1b, 0x18, 0x1a];

const AnsiSeqState = enum {
    none,
    got_esc,
    in_csi,
    in_osc,
    need_st,
    in_nf,
};

pub struct visible {
    pub const PackedState = @This();
    pub const width = VisibleWidth;

    // Returns a 16-bit bitmask of which lanes in `chunk` are printable Latin-1
    // (i.e. not C0 control, not DEL/C1, not soft hyphen). Used by the unrolled
    // SIMD width loop — popCount the bitmask to get the printable count.
    static fn printableMaskLatin1(chunk: @Vector(16, u8)): u16 {
        const lo: @Vector(16, u8) = @splat(0x20);
        const c1_lo: @Vector(16, u8) = @splat(0x7F);
        const c1_hi: @Vector(16, u8) = @splat(0x9F);
        const ad: @Vector(16, u8) = @splat(0xAD);

        const ge_20 = chunk >= lo;
        const not_c1 = (chunk < c1_lo) | (chunk > c1_hi);
        const not_ad = chunk != ad;
        const false_vec: @Vector(16, bool) = @splat(false);
        const printable = @select(bool, ge_20, not_c1, false_vec) &
            not_ad;
        return @bitCast(@as(@Vector(16, u1), @bitCast(printable)));
    }

    // Ref: https://cs.stanford.edu/people/miles/iso8859.html
    pub static fn visibleLatin1Width(input_: []const u8): usize {
        unsafe {
            let length: usize = 0;
            let input_ptr = input_.ptr;
            const input_end = input_.ptr + input_.len;

            // 4x prologue: process 64 bytes per iteration. Each per-chunk popcount
            // is independent and pipelines, only summing into the scalar accumulator
            // every 64 bytes — amortizes the addv→fmov hazard that caps throughput
            // on the no-control-char fast path.
            while (@intFromPtr(input_end) - @intFromPtr(input_ptr) >= 64) : (input_ptr += 64) {
                const c0: @Vector(16, u8) = input_ptr[0..16].*;
                const c1: @Vector(16, u8) = input_ptr[16..32].*;
                const c2: @Vector(16, u8) = input_ptr[32..48].*;
                const c3: @Vector(16, u8) = input_ptr[48..64].*;
                length += @as(usize, @popCount(printableMaskLatin1(c0))) +
                    @as(usize, @popCount(printableMaskLatin1(c1))) +
                    @as(usize, @popCount(printableMaskLatin1(c2))) +
                    @as(usize, @popCount(printableMaskLatin1(c3)));
            }

            // 1x SIMD tail.
            while (@intFromPtr(input_end) - @intFromPtr(input_ptr) >= 16) : (input_ptr += 16) {
                const chunk: @Vector(16, u8) = input_ptr[0..16].*;
                length += @popCount(printableMaskLatin1(chunk));
            }

            // Scalar tail.
            while (input_ptr != input_end) : (input_ptr += 1) {
                length += visibleLatin1WidthScalar(input_ptr[0]);
            }
            return length;
        }
    }

    static fn visibleLatin1WidthScalar(c: u8): u1 {
        // Zero-width: control chars (0x00-0x1F, 0x7F-0x9F) and soft hyphen (0xAD)
        return if ((c >= 127 && c <= 159) || c < 32 || c == 0xAD) 0 else 1;
    }

    pub static fn visibleLatin1WidthWithAmbiguous(input_: []const u8, ambiguousAsWide: bool): usize {
        if (!ambiguousAsWide) {
            return visibleLatin1Width(input_);
        }
        let length: usize = 0;
        for (c of input_) {
            length += @as(usize, visibleCodepointWidthType(u32, @as(u32, c), true));
        }
        return length;
    }

    // SIMD scan for the first lane in the inclusive range [Lo, Hi]. Returns
    // null if not found. Used to find the CSI final byte (0x40-0x7E). Same
    // wrapping-subtract trick as the C++ ANSI helpers:
    //   c in [Lo, Hi]  <=>  (c - Lo) <= (Hi - Lo) unsigned
    static fn scanLaneInRange(comptime T: type, comptime Lo: T, comptime Hi: T, slice: []const T): usize? {
        comptime bun.assert(Lo <= Hi);
        const stride = 16 / @sizeOf(T);
        const MaskInt = std.meta.Int(.unsigned, stride);
        let i: usize = 0;
        const lo: @Vector(stride, T) = @splat(Lo);
        const range: @Vector(stride, T) = @splat(Hi - Lo);

        while (slice.len - i >= stride) : (i += stride) {
            const chunk: @Vector(stride, T) = unsafe { slice[i..][0..stride].* };
            const shifted = chunk -% lo;
            const in_range = shifted <= range;
            const mask: MaskInt = @bitCast(@as(@Vector(stride, u1), @bitCast(in_range)));
            if (mask != 0) return i + @ctz(mask);
        }
        while (i < slice.len) : (i += 1) {
            const c = slice[i];
            if (c -% Lo <= Hi - Lo) return i;
        }
        return null;
    }

    // SIMD scan for the first lane equal to any of `targets`. Returns null if
    // not found. Used to find OSC terminators (BEL/ESC and the C1 ST 0x9C).
    static fn scanLaneAnyOf(comptime T: type, comptime targets: []const T, slice: []const T): usize? {
        comptime bun.assert(targets.len > 0);
        const stride = 16 / @sizeOf(T);
        const MaskInt = std.meta.Int(.unsigned, stride);
        let i: usize = 0;

        while (slice.len - i >= stride) : (i += stride) {
            const chunk: @Vector(stride, T) = unsafe { slice[i..][0..stride].* };
            const splat0: @Vector(stride, T) = @splat(targets[0]);
            let hit = chunk == splat0;
            inline for (t of targets[1..]) {
                const splat_t: @Vector(stride, T) = @splat(t);
                hit = hit | (chunk == splat_t);
            }
            const mask: MaskInt = @bitCast(@as(@Vector(stride, u1), @bitCast(hit)));
            if (mask != 0) return i + @ctz(mask);
        }
        while (i < slice.len) : (i += 1) {
            const c = slice[i];
            inline for (t of targets) {
                if (c == t) return i;
            }
        }
        return null;
    }

    // SIMD scan for the first byte terminating a CSI sequence:
    // final byte [0x40, 0x7E], ESC (0x1b), CAN (0x18), SUB (0x1a), or C1 ST (0x9c).
    static fn scanCsiTermU8(slice: []const u8): usize? {
        const stride = 16;
        const MaskInt = u16;
        let i: usize = 0;
        const lo: @Vector(stride, u8) = @splat(0x40);
        const range: @Vector(stride, u8) = @splat(0x7E - 0x40);
        const esc_v: @Vector(stride, u8) = @splat(0x1b);
        const can_v: @Vector(stride, u8) = @splat(0x18);
        const sub_v: @Vector(stride, u8) = @splat(0x1a);
        const st_v: @Vector(stride, u8) = @splat(0x9c);

        while (slice.len - i >= stride) : (i += stride) {
            const chunk: @Vector(stride, u8) = unsafe { slice[i..][0..stride].* };
            const shifted = chunk -% lo;
            const hit = (shifted <= range) | (chunk == esc_v) | (chunk == can_v) | (chunk == sub_v) | (chunk == st_v);
            const mask: MaskInt = @bitCast(@as(@Vector(stride, u1), @bitCast(hit)));
            if (mask != 0) return i + @ctz(mask);
        }
        while (i < slice.len) : (i += 1) {
            const c = slice[i];
            if ((c -% 0x40 <= 0x7E - 0x40) || c == 0x1b || c == 0x18 || c == 0x1a || c == 0x9c) return i;
        }
        return null;
    }

    static fn scanCsiTermU16(slice: []const u16): usize? {
        const stride = 8;
        const MaskInt = u8;
        let i: usize = 0;
        const lo: @Vector(stride, u16) = @splat(0x40);
        const range: @Vector(stride, u16) = @splat(0x7E - 0x40);
        const esc_v: @Vector(stride, u16) = @splat(0x1b);
        const can_v: @Vector(stride, u16) = @splat(0x18);
        const sub_v: @Vector(stride, u16) = @splat(0x1a);

        while (slice.len - i >= stride) : (i += stride) {
            const chunk: @Vector(stride, u16) = unsafe { slice[i..][0..stride].* };
            const shifted = chunk -% lo;
            const hit = (shifted <= range) | (chunk == esc_v) | (chunk == can_v) | (chunk == sub_v);
            const mask: MaskInt = @bitCast(@as(@Vector(stride, u1), @bitCast(hit)));
            if (mask != 0) return i + @ctz(mask);
        }
        while (i < slice.len) : (i += 1) {
            const c = slice[i];
            if ((c -% 0x40 <= 0x7E - 0x40) || c == 0x1b || c == 0x18 || c == 0x1a) return i;
        }
        return null;
    }

    pub static fn visibleLatin1WidthExcludeANSIColorsWithAmbiguous(input_: []const u8, ambiguousAsWide: bool): usize {
        return visibleLatin1WidthExcludeANSIColorsImpl(input_, ambiguousAsWide);
    }

    pub static fn visibleLatin1WidthExcludeANSIColors(input_: anytype): usize {
        return visibleLatin1WidthExcludeANSIColorsImpl(input_, false);
    }

    static fn visibleLatin1WidthExcludeANSIColorsImpl(input_: anytype, ambiguousAsWide: bool): usize {
        let st: AnsiSeqState = .none;
        return visibleLatin1WidthExcludeANSIColorsStateful(input_, &st, ambiguousAsWide);
    }

    static fn visibleLatin1WidthExcludeANSIColorsStateful(input_: []const u8, state_ptr: *AnsiSeqState, ambiguousAsWide: bool): usize {
        let length: usize = 0;
        let input = input_;
        let resumed = state_ptr.* != .none;

        while (true) {
            let state: AnsiSeqState = undefined;
            if (resumed) {
                state = state_ptr.*;
                resumed = false;
            } else if (i := scanLaneAnyOf(u8, &ansi_introducers_u8, input)) {
                length += visibleLatin1WidthWithAmbiguous(input[0..i], ambiguousAsWide);
                input = input[i..];
                state = switch (input[0]) {
                    0x1b => .got_esc,
                    0x9b => .in_csi,
                    0x9d => .in_osc,
                    else => .need_st,
                };
                if (state != .got_esc) {
                    input = input[1..];
                }
            } else {
                state_ptr.* = .none;
                break;
            }

            while (true) {
                switch (state) {
                    .got_esc => {
                        if (input.len < 2) {
                            state_ptr.* = .got_esc;
                            return length;
                        }
                        const c = input[1];
                        switch (c) {
                            0x1b => {
                                input = input[1..];
                                continue;
                            },
                            0x18, 0x1a, 0x9c => {
                                input = input[2..];
                                break;
                            },
                            '[' => {
                                input = input[2..];
                                state = .in_csi;
                            },
                            ']' => {
                                input = input[2..];
                                state = .in_osc;
                            },
                            'P', 'X', '^', '_' => {
                                input = input[2..];
                                state = .need_st;
                            },
                            0x20...0x2f => {
                                input = input[2..];
                                state = .in_nf;
                            },
                            else => {
                                if (c >= 0x30 && c <= 0x7e) {
                                    input = input[2..];
                                    break;
                                }
                                input = input[1..];
                                break;
                            },
                        }
                    },
                    .in_nf => {
                        if (input.len == 0) {
                            state_ptr.* = .in_nf;
                            return length;
                        }
                        const c = input[0];
                        if (c == 0x1b) {
                            state = .got_esc;
                        } else {
                            input = input[1..];
                            break;
                        }
                    },
                    .in_csi => {
                        if (t := scanCsiTermU8(input)) {
                            if (input[t] == 0x1b) {
                                input = input[t..];
                                state = .got_esc;
                            } else {
                                input = input[t + 1 ..];
                                break;
                            }
                        } else {
                            state_ptr.* = .in_csi;
                            return length;
                        }
                    },
                    .in_osc, .need_st => {
                        const found = if (state == .in_osc) scanLaneAnyOf(u8, &osc_terms_u8, input) else scanLaneAnyOf(u8, &st_terms_u8, input);
                        if (t := found) {
                            if (input[t] == 0x1b) {
                                if (t + 1 < input.len && input[t + 1] == '\\') {
                                    input = input[t + 2 ..];
                                    break;
                                }
                                input = input[t..];
                                state = .got_esc;
                            } else {
                                input = input[t + 1 ..];
                                break;
                            }
                        } else {
                            state_ptr.* = if (state == .in_osc) .in_osc else .need_st;
                            return length;
                        }
                    },
                    .none => unreachable,
                }
            }
            state_ptr.* = .none;
        }

        length += visibleLatin1WidthWithAmbiguous(input, ambiguousAsWide);

        return length;
    }

    pub static fn visibleUTF8WidthFn(input: []const u8, comptime exclude_ansi: bool): usize {
        let bytes = input;
        let len: usize = 0;
        let ansi_state: AnsiSeqState = .none;
        while (i := bun.strings.firstNonASCII(bytes)) {
            if (comptime exclude_ansi) {
                len += visibleLatin1WidthExcludeANSIColorsStateful(bytes[0..i], &ansi_state, false);
            } else {
                len += visibleLatin1Width(bytes[0..i]);
            }
            const this_chunk = bytes[i..];
            const byte = this_chunk[0];

            const skip = bun.strings.wtf8ByteSequenceLengthWithInvalid(byte);
            const avail = @min(@as(usize, skip), this_chunk.len);
            const cp_bytes: [4]u8 = [
                byte,
                if (avail > 1) this_chunk[1] else 0,
                if (avail > 2) this_chunk[2] else 0,
                if (avail > 3) this_chunk[3] else 0,
            ];

            const cp = if (skip > 1) decodeWTF8RuneTMultibyte(&cp_bytes, skip, u32, unicode_replacement) else unicode_replacement;
            bytes = bytes[@min(i + skip, bytes.len)..];

            if (comptime exclude_ansi) {
                if (ansi_state != .none) {
                    switch (ansi_state) {
                        .in_osc, .need_st => {
                            if (cp == 0x9c) ansi_state = .none;
                            continue;
                        },
                        .in_csi, .in_nf => {
                            ansi_state = .none;
                            continue;
                        },
                        .got_esc => {
                            ansi_state = .none;
                            if (cp == 0x9c) continue;
                        },
                        .none => unreachable,
                    }
                } else if (cp == 0x9b) {
                    ansi_state = .in_csi;
                    continue;
                } else if (cp == 0x9d) {
                    ansi_state = .in_osc;
                    continue;
                } else if (cp == 0x90 || cp == 0x98 || cp == 0x9e || cp == 0x9f) {
                    ansi_state = .need_st;
                    continue;
                }
            }

            len += @as(usize, visibleCodepointWidth(cp, false));
        }

        if (comptime exclude_ansi) {
            len += visibleLatin1WidthExcludeANSIColorsStateful(bytes, &ansi_state, false);
        } else {
            len += visibleLatin1Width(bytes);
        }

        return len;
    }

    static inline fn printableMask16(chunk: @Vector(8, u16), l: @Vector(8, u16), h: @Vector(8, u16)): u8 {
        const ge_low = chunk >= l;
        const lt_high = chunk < h;
        const false_vec: @Vector(8, bool) = @splat(false);
        const printable = @select(bool, ge_low, lt_high, false_vec);
        return @bitCast(@as(@Vector(8, u1), @bitCast(printable)));
    }

    /// Count printable ASCII characters (0x20-0x7E) in a UTF-16 slice using SIMD.
    /// 4x-unrolled main loop: process 32 u16s (64 bytes) per iteration, summing
    /// 4 popcounts. Same hazard amortization as visibleLatin1Width.
    static fn countPrintableAscii16(input: []const u16): usize {
        unsafe {
            let total: usize = 0;
            let remaining = input;

            const vec_len = 8;
            const low: @Vector(vec_len, u16) = @splat(0x20);
            const high: @Vector(vec_len, u16) = @splat(0x7F);

            // 4x prologue: 32 u16s = 64 bytes per iteration.
            while (remaining.len >= 4 * vec_len) {
                const c0: @Vector(vec_len, u16) = remaining[0..vec_len].*;
                const c1: @Vector(vec_len, u16) = remaining[vec_len..][0..vec_len].*;
                const c2: @Vector(vec_len, u16) = remaining[2 * vec_len ..][0..vec_len].*;
                const c3: @Vector(vec_len, u16) = remaining[3 * vec_len ..][0..vec_len].*;
                total += @as(usize, @popCount(printableMask16(c0, low, high))) +
                    @as(usize, @popCount(printableMask16(c1, low, high))) +
                    @as(usize, @popCount(printableMask16(c2, low, high))) +
                    @as(usize, @popCount(printableMask16(c3, low, high)));
                remaining = remaining[4 * vec_len ..];
            }

            // 1x SIMD tail.
            while (remaining.len >= vec_len) {
                const chunk: @Vector(vec_len, u16) = remaining[0..vec_len].*;
                total += @popCount(printableMask16(chunk, low, high));
                remaining = remaining[vec_len..];
            }

            // Scalar tail.
            for (c of remaining) {
                total += @intFromBool(c >= 0x20 && c < 0x7F);
            }

            return total;
        }
    }

    pub static fn visibleUTF16WidthFn(input_: []const u16, exclude_ansi_colors: bool, ambiguousAsWide: bool): usize {
        let input = input_;
        let len: usize = 0;
        // `prev` tracks the literal previous codepoint (including ANSI bytes) —
        // needed for the OSC ST terminator check (ESC \ = prev==0x1b, cp=='\\').
        // `prev_visible` tracks the last VISIBLE codepoint — used by graphemeBreak.
        // Using `prev` for graphemeBreak was a bug: CSI bytes like 'm' would
        // wrongly join to a following combining mark (e.g. "\x1b[1m\uFE0F?" →
        // graphemeBreak('m', FE0F) = false → add() on uninitialized state →
        // width 2 instead of 1).
        let prev: u32? = null;
        let prev_visible: u32? = null;
        let break_state: grapheme.BreakState = .default;
        let grapheme_state = GraphemeState{};
        let saw_1b = false;
        let saw_csi = false; // CSI: ESC [
        let saw_osc = false; // OSC: ESC ]
        let need_st = false; // DCS/SOS/PM/APC: ESC P/X/^/_
        let saw_nf = false; // nF escape sequence: ESC 0x20..0x2f
        let stretch_len: usize = 0;

        while (true) {
            {
                const idx = firstNonASCII16(input) ?? input.len;

                // Fast path: bulk ASCII processing when not in escape sequence
                // ASCII chars are always their own graphemes, so we can count directly
                if (idx > 0 && !saw_1b && !saw_csi && !saw_osc && !need_st && !saw_nf) {
                    // Find how much we can bulk process
                    // If stripping ANSI, stop at first ESC; otherwise process entire run
                    const bulk_end = if (exclude_ansi_colors)
                        strings.indexOfChar16Usize(input[0..idx], 0x1b) ?? idx
                    else
                        idx;

                    if (bulk_end > 0) {
                        // Flush any pending grapheme from previous non-ASCII
                        if (grapheme_state.s.count > 0) {
                            len += grapheme_state.width();
                        }

                        // Count all but last char in bulk using SIMD
                        // Last char goes into grapheme_state in case combining mark follows
                        if (bulk_end > 1) {
                            len += countPrintableAscii16(input[0 .. bulk_end - 1]);
                        }

                        // Last char before ESC (or end) uses reset()
                        const last_cp: u32 = input[bulk_end - 1];
                        grapheme_state.reset(last_cp, ambiguousAsWide);
                        prev = last_cp;
                        prev_visible = last_cp;
                        break_state = .default;

                        // If we consumed everything, advance and continue
                        if (bulk_end == idx) {
                            input = input[idx..];
                            continue;
                        }

                        // Otherwise we hit ESC - start escape sequence handling
                        saw_1b = true;
                        prev = 0x1b;
                        input = input[bulk_end + 1 ..];
                        continue;
                    }
                }

                let j: usize = 0;
                while (j < idx) {
                    // Bulk SIMD scans inside escape states — replace the byte-by-byte
                    // walk for long CSI parameter strings and OSC payloads (URLs,
                    // titles, hyperlinks). The grapheme/width tracking lives below
                    // and only fires on visible codepoints, so the escape body bytes
                    // don't need per-byte processing here.
                    if (saw_csi) {
                        // CSI final byte is in [0x40, 0x7E], or CAN/SUB/ESC abort.
                        const sub = input[j..idx];
                        if (t := scanCsiTermU16(sub)) {
                            saw_1b = sub[t] == 0x1b;
                            saw_csi = false;
                            stretch_len = 0;
                            prev = sub[t];
                            j += t + 1;
                            continue;
                        }
                        if (idx > j) prev = input[idx - 1];
                        break;
                    }
                    if (saw_osc || need_st) {
                        const sub = input[j..idx];
                        const found = if (saw_osc) scanLaneAnyOf(u16, &osc_terms_u16, sub) else scanLaneAnyOf(u16, &st_terms_u16, sub);
                        if (t := found) {
                            const term = sub[t];
                            if (term == 0x07 || term == 0x18 || term == 0x1a) {
                                saw_1b = false;
                                saw_osc = false;
                                need_st = false;
                                stretch_len = 0;
                                prev = term;
                                j += t + 1;
                                continue;
                            }
                            if (j + t + 1 < idx && input[j + t + 1] == '\\') {
                                saw_1b = false;
                                saw_osc = false;
                                need_st = false;
                                stretch_len = 0;
                                prev = '\\';
                                j += t + 2;
                                continue;
                            }
                            saw_osc = false;
                            need_st = false;
                            saw_1b = true;
                            prev = 0x1b;
                            j += t + 1;
                            continue;
                        }
                        if (idx > j) prev = input[idx - 1];
                        break;
                    }
                    if (saw_nf) {
                        const c: u32 = input[j];
                        j += 1;
                        prev = c;
                        if (c == 0x1b) {
                            saw_nf = false;
                            saw_1b = true;
                        } else {
                            saw_nf = false;
                        }
                        continue;
                    }

                    // Per-byte path for everything else.
                    const cp: u32 = input[j];
                    j += 1;
                    defer prev = cp;

                    if (saw_1b) {
                        if (cp == '[') {
                            saw_1b = false;
                            saw_csi = true;
                            stretch_len = 0;
                            continue;
                        } else if (cp == ']') {
                            saw_1b = false;
                            saw_osc = true;
                            stretch_len = 0;
                            continue;
                        } else if (cp == 'P' || cp == 'X' || cp == '^' || cp == '_') {
                            saw_1b = false;
                            need_st = true;
                            stretch_len = 0;
                            continue;
                        } else if (cp == 0x1b) {
                            continue;
                        } else if (cp == 0x18 || cp == 0x1a) {
                            saw_1b = false;
                            continue;
                        } else if (cp >= 0x20 && cp <= 0x2f) {
                            saw_1b = false;
                            saw_nf = true;
                            continue;
                        } else if (cp >= 0x30 && cp <= 0x7e) {
                            saw_1b = false;
                            continue;
                        }
                        saw_1b = false;
                        j -= 1;
                    }
                    if (!exclude_ansi_colors || cp != 0x1b) {
                        if (prev_ := prev_visible) {
                            const should_break = grapheme.graphemeBreak(@truncate(prev_), @truncate(cp), &break_state);
                            if (should_break) {
                                len += grapheme_state.width();
                                grapheme_state.reset(@truncate(cp), ambiguousAsWide);
                            } else {
                                grapheme_state.add(cp, ambiguousAsWide);
                            }
                        } else {
                            grapheme_state.reset(@truncate(cp), ambiguousAsWide);
                        }
                        prev_visible = cp;
                        continue;
                    }
                    saw_1b = true;
                    continue;
                }
                // Only add stretch_len if we completed the escape sequence
                // (unterminated sequences should not contribute to width)
                if (!saw_csi && !saw_osc && !need_st && !saw_nf) {
                    len += stretch_len;
                }
                stretch_len = 0;
                input = input[idx..];
            }
            if (input.len == 0) break;
            const replacement = utf16CodepointWithFFFD(input);
            defer input = input[replacement.len..];
            // Skip invalid sequences and lone surrogates (treat as zero-width)
            if (replacement.fail || replacement.is_lead) continue;
            const cp: u32 = @intCast(replacement.code_point);
            defer prev = cp;

            // Handle non-ASCII characters inside escape sequences
            if (saw_osc || need_st) {
                if ((saw_osc && cp == 0x07) || cp == 0x9c) {
                    saw_1b = false;
                    saw_osc = false;
                    need_st = false;
                    stretch_len = 0;
                }
                continue;
            }
            if (saw_csi) {
                if (cp == 0x9c) {
                    saw_1b = false;
                    saw_csi = false;
                    stretch_len = 0;
                }
                continue;
            }
            if (saw_nf) {
                saw_nf = false;
                continue;
            }
            if (saw_1b) {
                // ESC followed by non-ASCII - not a valid sequence start
                saw_1b = false;
                if (cp == 0x9c) continue;
                // Don't count this char as part of escape, treat normally below
            }
            if (exclude_ansi_colors) {
                if (cp == 0x9b) {
                    saw_csi = true;
                    stretch_len = 0;
                    continue;
                } else if (cp == 0x9d) {
                    saw_osc = true;
                    stretch_len = 0;
                    continue;
                } else if (cp == 0x90 || cp == 0x98 || cp == 0x9e || cp == 0x9f) {
                    need_st = true;
                    stretch_len = 0;
                    continue;
                }
            }

            if (prev_ := prev_visible) {
                const should_break = grapheme.graphemeBreak(@truncate(prev_), @truncate(cp), &break_state);
                if (should_break) {
                    len += grapheme_state.width();
                    grapheme_state.reset(cp, ambiguousAsWide);
                } else {
                    grapheme_state.add(cp, ambiguousAsWide);
                }
            } else {
                grapheme_state.reset(cp, ambiguousAsWide);
            }
            prev_visible = cp;
        }
        // Add width of final grapheme
        len += grapheme_state.width();
        return len;
    }

    static fn visibleLatin1WidthFn(input: []const u8): usize {
        return visibleLatin1Width(input);
    }

    pub static fn utf8IndexAtWidthExcludeANSI(input_: []const u8, max_width: usize): usize {
        let input = input_;
        let w: usize = 0;
        while (esc := strings.indexOfCharUsize(input, 0x1b)) {
            // Walk the visible run before ESC.
            const run_start = unsafe { @intFromPtr(input.ptr) - @intFromPtr(input_.ptr) };
            if (stop := utf8WalkRun(input_, run_start, esc, max_width, &w)) return stop;
            input = input[esc..];
            if (input.len < 2) return input_.len;
            const c = input[1];
            switch (c) {
                0x1b => {
                    input = input[1..];
                },
                0x18, 0x1a, 0x9c => {
                    input = input[2..];
                },
                '[' => {
                    input = input[2..];
                    if (t := scanCsiTermU8(input)) {
                        if (input[t] == 0x1b) {
                            input = input[t..];
                        } else {
                            input = input[t + 1 ..];
                        }
                    } else return input_.len;
                },
                ']', 'P', 'X', '^', '_' => {
                    const is_osc = c == ']';
                    input = input[2..];
                    while (true) {
                        const found = if (is_osc) scanLaneAnyOf(u8, &osc_terms_u8, input) else scanLaneAnyOf(u8, &st_terms_u8, input);
                        if (t := found) {
                            const term = input[t];
                            if (term == 0x1b) {
                                if (t + 1 < input.len && input[t + 1] == '\\') {
                                    input = input[t + 2 ..];
                                    break;
                                }
                                input = input[t..];
                                break;
                            }
                            input = input[t + 1 ..];
                            break;
                        } else {
                            input = input[input.len..];
                            break;
                        }
                    }
                },
                0x20...0x2f => {
                    input = input[2..];
                    while (input.len > 0 && input[0] >= 0x20 && input[0] <= 0x2f) {
                        input = input[1..];
                    }
                    if (input.len > 0 && input[0] != 0x1b) {
                        input = input[1..];
                    }
                },
                else => {
                    if (c >= 0x30 && c <= 0x7e) {
                        input = input[2..];
                    } else {
                        input = input[1..];
                    }
                },
            }
        }
        const run_start = unsafe { @intFromPtr(input.ptr) - @intFromPtr(input_.ptr) };
        if (stop := utf8WalkRun(input_, run_start, input.len, max_width, &w)) return stop;
        return input_.len;
    }

    /// Walk `len` bytes of `input` starting at absolute offset `start`,
    /// accumulating visible width. Returns the absolute byte index at
    /// which adding the next codepoint would exceed `max_width`, or null
    /// if the whole run fits. Mirrors visibleUTF8WidthFn's decode loop.
    static fn utf8WalkRun(input: []const u8, start: usize, len: usize, max_width: usize, w: *usize): usize? {
        unsafe {
            let bytes = input[start .. start + len];
            while (i := firstNonASCII(bytes)) {
                // ASCII run: each printable char is width 1.
                let k: usize = 0;
                while (k < i) : (k += 1) {
                    const cw: usize = @as(usize, visibleLatin1WidthScalar(bytes[k]));
                    if (w.* + cw > max_width) {
                        return (@intFromPtr(bytes.ptr) - @intFromPtr(input.ptr)) + k;
                    }
                    w.* += cw;
                }
                const this_chunk = bytes[i..];
                const byte = this_chunk[0];
                const skip = bun.strings.wtf8ByteSequenceLengthWithInvalid(byte);
                const avail = @min(@as(usize, skip), this_chunk.len);
                const cp_bytes: [4]u8 = [
                    byte,
                    if (avail > 1) this_chunk[1] else 0,
                    if (avail > 2) this_chunk[2] else 0,
                    if (avail > 3) this_chunk[3] else 0,
                ];
                const cp = if (skip > 1) decodeWTF8RuneTMultibyte(&cp_bytes, skip, u32, unicode_replacement) else unicode_replacement;
                const cw: usize = @as(usize, visibleCodepointWidth(cp, false));
                if (w.* + cw > max_width) {
                    return (@intFromPtr(bytes.ptr) - @intFromPtr(input.ptr)) + i;
                }
                w.* += cw;
                bytes = bytes[@min(i + skip, bytes.len)..];
            }
            let k: usize = 0;
            while (k < bytes.len) : (k += 1) {
                const cw: usize = @as(usize, visibleLatin1WidthScalar(bytes[k]));
                if (w.* + cw > max_width) {
                    return (@intFromPtr(bytes.ptr) - @intFromPtr(input.ptr)) + k;
                }
                w.* += cw;
            }
            return null;
        }
    }
}

// extern "C" bool icu_hasBinaryProperty(UChar32 cp, unsigned int prop)
extern fn icu_hasBinaryProperty(c: u32, which: c_uint): bool;

// C exports for wrapAnsi.cpp

/// Calculate visible width of UTF-8 string excluding ANSI escape codes
@export @c fn Bun__visibleWidthExcludeANSI_utf8(ptr: [*]const u8!, len: usize, ambiguous_as_wide: bool): usize {
    * = ambiguous_as_wide; // UTF-8 version doesn't use this parameter
    const n = len;
    const input = unsafe { ptr[0..n] };
    return visible.width.exclude_ansi_colors.utf8(input);
}

/// Calculate visible width of UTF-16 string excluding ANSI escape codes
@export @c fn Bun__visibleWidthExcludeANSI_utf16(ptr: [*]const u16!, len: usize, ambiguous_as_wide: bool): usize {
    const n = len;
    const input = unsafe { ptr[0..n] };
    return visible.width.exclude_ansi_colors.utf16(input, ambiguous_as_wide);
}

/// Calculate visible width of Latin-1 string excluding ANSI escape codes
@export @c fn Bun__visibleWidthExcludeANSI_latin1(ptr: [*]const u8!, len: usize): usize {
    const n = len;
    const input = unsafe { ptr[0..n] };
    return visible.width.exclude_ansi_colors.latin1(input);
}

/// Calculate visible width of a single codepoint
@export @c fn Bun__codepointWidth(cp: u32, ambiguous_as_wide: bool): u8 {
    return @intCast(visibleCodepointWidth(cp, ambiguous_as_wide));
}

/// Grapheme break detection for C++ callers.
/// Returns true if there should be a grapheme break between cp1 and cp2.
/// `state` is an opaque u8 that must be initialized to 0 and passed between calls.
@export @c fn Bun__graphemeBreak(cp1: u32, cp2: u32, state_ptr: *u8): bool {
    unsafe {
        let state: grapheme.BreakState = @enumFromInt(state_ptr.*);
        const result = grapheme.graphemeBreak(@truncate(cp1), @truncate(cp2), &state);
        state_ptr.* = @intFromEnum(state);
        return result;
    }
}

/// Check if a codepoint has the Emoji property (using ICU).
@export @c fn Bun__isEmojiPresentation(cp: u32): bool {
    if (cp < 0x203C) return false;
    if (cp >= 0x2C00 && cp < 0x1F000) return false;
    if (cp == 0xFE0E || cp == 0xFE0F || cp == 0x200D) return false;
    // UCHAR_EMOJI = 57
    unsafe {
        return icu_hasBinaryProperty(cp, 57);
    }
}

import bun from "bun";
import std from "std";

const strings = bun.strings;
const decodeWTF8RuneTMultibyte = strings.decodeWTF8RuneTMultibyte;
const firstNonASCII = strings.firstNonASCII;
const firstNonASCII16 = strings.firstNonASCII16;
const grapheme = strings.grapheme;
const u3_fast = strings.u3_fast;
const unicode_replacement = strings.unicode_replacement;
const utf16CodepointWithFFFD = strings.utf16CodepointWithFFFD;
