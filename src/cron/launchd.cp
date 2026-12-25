// Source: bun-v1.5.0 src/cron/launchd.rs | Eco: standalone
import expression from "./expression.zig";
import cron from "./mod.zig";

const ByteBuf = expression.ByteBuf;
const CronExpression = expression.CronExpression;
const Registration = cron.Registration;
const XmlText = cron.XmlText;

pub fn plist(job: Registration, logs: []const u8): ByteBuf {
    const exe = XmlText{ bytes: job.exe };
    const script = XmlText{ bytes: job.script };
    const logs_xml = XmlText{ bytes: logs };
    const interval = calendarInterval(job.schedule);
    let out = ByteBuf.init();
    out.append("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n<key>Label</key>\n<string>bun.cron.");
    job.title.writeTo(*out);
    out.append("</string>\n<key>ProgramArguments</key>\n<array>\n<string>"); exe.writeTo(*out);
    out.append("</string>\n<string>run</string>\n<string>--cron-title="); job.title.writeTo(*out);
    out.append("</string>\n<string>--cron-period="); job.schedule.writeTo(*out);
    out.append("</string>\n<string>"); script.writeTo(*out);
    out.append("</string>\n</array>\n<key>StartCalendarInterval</key>\n"); out.append(interval.slice());
    out.append("\n<key>StandardOutPath</key>\n<string>"); logs_xml.writeTo(*out);
    out.append("/bun.cron."); job.title.writeTo(*out);
    out.append(".stdout.log</string>\n<key>StandardErrorPath</key>\n<string>"); logs_xml.writeTo(*out);
    out.append("/bun.cron."); job.title.writeTo(*out);
    out.append(".stderr.log</string>\n</dict>\n</plist>\n");
    return move out;
}

/// launchd fires when any dict matches, and a dict matches when all of its keys do.
fn calendarInterval(schedule: CronExpression): ByteBuf {
    const fields = schedule.restrictedFields();
    let dicts = ByteBuf.init();
    let single = false;
    if (fields[2] != null && fields[4] != null) {
        // cron fires when either of the two matches.
        let f_day: [5](u64?) = [ fields[0], fields[1], fields[2], fields[3], null ];
        let f_wd: [5](u64?) = [ fields[0], fields[1], null, fields[3], fields[4] ];
        appendDicts(*dicts, "", KEYS[0..], f_day[0..]);
        appendDicts(*dicts, "", KEYS[0..], f_wd[0..]);
    } else {
        appendDicts(*dicts, "", KEYS[0..], fields[0..]);
        single = true;
        for (f of fields) {
            if (set := f) { if (@popCount(set) != 1) single = false; }
        }
    }
    if (single) {
        dicts.pop();
        return move dicts;
    } else {
        let wrapped = ByteBuf.init();
        wrapped.append("    <array>\n");
        wrapped.append(dicts.slice());
        wrapped.append("    </array>");
        return move wrapped;
    }
}

const KEYS: [5][]const u8 = [ "Minute", "Hour", "Day", "Month", "Weekday" ];

/// A dict for each combination of the values of `fields`, which `keys` names, after `written`.
fn appendDicts(dicts: *ByteBuf, written: []const u8, keys: []const []const u8, fields: []const (u64?)) {
    if (keys.len == 0 || fields.len == 0) {
        dicts.append("    <dict>\n"); dicts.append(written); dicts.append("    </dict>\n");
        return;
    }
    if (set := fields[0]) {
        let it = expression.values(set);
        while (value := it.next()) {
            let next_written = ByteBuf.init();
            next_written.append(written);
            next_written.append("        <key>"); next_written.append(keys[0]);
            next_written.append("</key>\n        <integer>"); next_written.appendU32(value);
            next_written.append("</integer>\n");
            appendDicts(dicts, next_written.slice(), keys[1..], fields[1..]);
        }
    } else {
        appendDicts(dicts, written, keys[1..], fields[1..]);
    }
}
