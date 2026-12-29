import * as std from "std";
import * as matcher from "./matcher.zig";
import * as walk_mod from "./GlobWalker.zig";

pub const match = matcher.match;
pub const walk = walk_mod;
pub const GlobWalker = walk_mod.GlobWalker_;
pub const BunGlobWalker = GlobWalker(null, walk_mod.SyscallAccessor, false);
pub const BunGlobWalkerZ = GlobWalker(null, walk_mod.SyscallAccessor, true);

pub fn detectGlobSyntax(potential_pattern: string): bool {
    if (potential_pattern.len > 0 && potential_pattern[0] == '!') return true;

    const SPECIAL_SYNTAX = "*{[?";

    let i_tok: usize = 0;
    while (i_tok < SPECIAL_SYNTAX.len) {
        let token = SPECIAL_SYNTAX[i_tok];
        i_tok += 1;
        let slice = potential_pattern[0..];
        while (slice.len > 0) {
            if (idx := std.mem.indexOfScalar(u8, slice, token)) {
                let i = idx;
                let backslash_count: u16 = 0;

                while (i > 0 && slice[i - 1] == '\\') {
                    backslash_count += 1;
                    i -= 1;
                }

                if (backslash_count % 2 == 0) return true;
                slice = slice[idx + 1..];
            } else {
                break;
            }
        }
    }

    // Detect extglob prefixes `!(`, `@(`, `+(` when unescaped.
    let ei: usize = 0;
    while (ei + 1 < potential_pattern.len) : (ei += 1) {
        const c = potential_pattern[ei];
        if ((c == '!' || c == '@' || c == '+') && potential_pattern[ei + 1] == '(') {
            let bi = ei;
            let backslash_count: u16 = 0;
            while (bi > 0 && potential_pattern[bi - 1] == '\\') {
                backslash_count += 1;
                bi -= 1;
            }
            if (backslash_count % 2 == 0) return true;
        }
    }

    return false;
}
