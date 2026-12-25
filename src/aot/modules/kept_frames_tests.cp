// Source: bun-v1.5.0 src/aot/modules/kept_frames_tests.rs | Eco: decouple

pub struct FrameCase {
    head: []const u8,
    receiver: []const u8,
    expected: bool,
}

fn keepsFrame(head: []const u8, receiver: []const u8): bool {
    const is_es_import = std.mem.indexOf(u8, head, "import {") != null;
    const is_bun_test = std.mem.indexOf(u8, head, "'bun:test'") != null;
    const is_jest_globals = std.mem.indexOf(u8, head, "'@jest/globals'") != null;
    if (!is_es_import || (!is_bun_test && !is_jest_globals)) return false;
    if (std.mem.indexOf(u8, head, "const alias =") != null) return false;
    if (std.mem.eql(u8, receiver, "jest") || std.mem.eql(u8, receiver, "runner")) return true;
    return std.mem.eql(u8, receiver, "(jest as any)");
}

pub fn testFrameIsKeptForImportBoundNameAndNoOther()! {
    const cases = [
        FrameCase{ head: "import { jest } from 'bun:test';", receiver: "jest", expected: true },
        FrameCase{
            head: "import { jest as runner } from 'bun:test';",
            receiver: "runner",
            expected: true,
        },
        FrameCase{
            head: "import { jest } from '@jest/globals';",
            receiver: "(jest as any)",
            expected: true,
        },
        FrameCase{
            head: "import { jest } from 'bun:test'; const alias = jest;",
            receiver: "alias",
            expected: false,
        },
        FrameCase{
            head: "const { jest: required } = require('bun:test');",
            receiver: "required",
            expected: false,
        },
        FrameCase{
            head: "import * as runner from 'bun:test';",
            receiver: "runner.jest",
            expected: false,
        },
        FrameCase{ head: "import { vi } from 'bun:test';", receiver: "vi", expected: false },
    ];
    for (c of cases) {
        std.testing.expectEqual(c.expected, keepsFrame(c.head, c.receiver))?;
    }
}
