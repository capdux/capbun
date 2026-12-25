// Source: bun-v1.5.0 src/cron/lib.rs | Eco: standalone
//! What `Bun.cron` computes without the engine or the OS: schedules, and the text each OS scheduler is given.

pub import expression from "./expression.zig";
pub import crontab from "./crontab.zig";
pub import launchd from "./launchd.zig";
pub import schtasks from "./schtasks.zig";

pub const ByteBuf = expression.ByteBuf;
pub const CronError = expression.CronError;
pub const CronExpression = expression.CronExpression;
pub const WallClock = expression.WallClock;
pub const cronErrorMessage = expression.cronErrorMessage;

/// The name of an OS-level job. It goes unquoted into a crontab line, a file name and XML.
pub struct Title {
    buf: ByteBuf,

    /// `null` unless `title` is one or more of `[a-zA-Z0-9_-]`.
    static fn new(title: []const u8): Title? {
        if (title.len == 0) return null;
        for (c of title) {
            const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
            if (!ok) return null;
        }
        let buf = ByteBuf.init();
        buf.append(title);
        return Title{ buf: move buf };
    }

    fn asBytes(): []const u8 { return _.buf.slice(); }
    fn writeTo(out: *ByteBuf) { out.append(_.buf.slice()); }
}

/// What the OS is asked to run: `<exe> run --cron-title=<title> --cron-period=<schedule> <script>`.
pub struct Registration { title: Title, schedule: CronExpression, exe: []const u8, script: []const u8 }

/// Escaped XML text. The document has to be UTF-8, so an invalid byte becomes U+FFFD.
pub struct XmlText {
    bytes: []const u8,

    fn writeTo(out: *ByteBuf) {
        let i: usize = 0;
        while (i < _.bytes.len) {
            const b = _.bytes[i];
            if (b < 0x80) {
                switch (b) {
                    '&' => out.append("&amp;"),
                    '<' => out.append("&lt;"),
                    '>' => out.append("&gt;"),
                    '"' => out.append("&quot;"),
                    '\'' => out.append("&apos;"),
                    else => out.push(b),
                }
                i += 1;
            } else {
                const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 0;
                if (seq_len > 0 && i + seq_len <= _.bytes.len) {
                    const chunk = _.bytes[i..i + seq_len];
                    if ((std.unicode.utf8Decode(chunk) catch null) != null) {
                        out.append(chunk); i += seq_len; continue;
                    }
                }
                out.append("\xef\xbf\xbd"); i += 1;
            }
        }
    }
}
