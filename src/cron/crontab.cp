// Source: bun-v1.5.0 src/cron/crontab.rs | Eco: standalone
import expression from "./expression.zig";
import cron from "./mod.zig";

const ByteBuf = expression.ByteBuf;
const Registration = cron.Registration;
const Title = cron.Title;

/// The marker line and the job's line. The paths are not escaped: the caller refuses `'` and `%` in them.
pub fn entry(job: Registration): ByteBuf {
    let out = ByteBuf.init();
    out.append("# bun-cron: "); job.title.writeTo(*out); out.push('\n');
    job.schedule.writeTo(*out); out.append(" '"); out.append(job.exe);
    out.append("' run --cron-title="); job.title.writeTo(*out);
    out.append(" --cron-period='"); job.schedule.writeTo(*out);
    out.append("' '"); out.append(job.script); out.append("'\n");
    return move out;
}

/// `table` without its empty lines, the marker lines of `title` and the line after each.
pub fn withoutEntry(table: []const u8, title: Title): ByteBuf {
    let marker = ByteBuf.init();
    marker.append("# bun-cron: "); title.writeTo(*marker);
    let kept = ByteBuf.init();
    let it = std.mem.splitScalar(u8, table, '\n');
    while (line := it.next()) {
        if (std.mem.eql(u8, expression.trimSpacesTabs(line), marker.slice())) {
            * = it.next();
        } else if (line.len > 0) {
            kept.append(line); kept.push('\n');
        }
    }
    return move kept;
}
