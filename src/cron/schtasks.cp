// Source: bun-v1.5.0 src/cron/schtasks.rs | Eco: standalone
import expression from "./expression.zig";
import cron from "./mod.zig";

const ByteBuf = expression.ByteBuf;
const CronExpression = expression.CronExpression;
const Registration = cron.Registration;
const XmlText = cron.XmlText;

pub err SchtasksError { TooManyTriggers }

pub const TOO_MANY_TRIGGERS_MSG: []const u8 = "This cron expression requires too many triggers for Windows Task Scheduler (max 48). Simplify the expression or use fewer restricted fields.";

pub fn taskXml(job: Registration): ByteBuf!SchtasksError {
    const exe = XmlText{ bytes: job.exe };
    const script = XmlText{ bytes: job.script };
    const trigs = buildTriggers(job.schedule)?;
    let out = ByteBuf.init();
    out.append("<?xml version=\"1.0\"?>\n<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n<Triggers>\n");
    out.append(trigs.slice());
    out.append("  </Triggers>\n<Principals>\n<Principal>\n<LogonType>S4U</LogonType>\n<RunLevel>LeastPrivilege</RunLevel>\n</Principal>\n</Principals>\n<Settings>\n<Enabled>true</Enabled>\n<AllowStartOnDemand>true</AllowStartOnDemand>\n<AllowHardTerminate>true</AllowHardTerminate>\n<MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\n<StartWhenAvailable>true</StartWhenAvailable>\n</Settings>\n<Actions>\n<Exec>\n<Command>");
    exe.writeTo(*out);
    out.append("</Command>\n<Arguments>run --cron-title=");
    job.title.writeTo(*out);
    out.append(" --cron-period=\"");
    job.schedule.writeTo(*out);
    out.append("\" \"");
    script.writeTo(*out);
    out.append("\"</Arguments>\n</Exec>\n</Actions>\n</Task>\n");
    return move out;
}

/// What to reject with for the stderr of a `schtasks /create` that failed. Empty if it printed nothing.
pub fn explainFailure(stderr: []const u8): []const u8 {
    if (std.mem.indexOf(u8, stderr, "No mapping between account names") != null) {
        return "Failed to register cron job: your Windows account's Security Identifier (SID) could not be resolved. This typically happens on headless servers or CI where the process runs under a service account. To fix this, either run Bun as a regular user account, or create the scheduled task manually with: schtasks /create /xml <file> /tn <name> /ru SYSTEM /f";
    }
    let start: usize = 0;
    while (start < stderr.len && isAsciiSpace(stderr[start])) start += 1;
    let end = stderr.len;
    while (end > start && isAsciiSpace(stderr[end - 1])) end -= 1;
    return stderr[start..end];
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0b || c == 0x0c;
}

const EVERY_DAY: []const u8 = "      <ScheduleByDay><DaysInterval>1</DaysInterval></ScheduleByDay>\n";

struct RepetitionSpec { unit: u8, step: u32 }

struct DayList {
    items: [2]ByteBuf,
    count: usize = 0,

    static fn init(): DayList { return DayList{ items: [ ByteBuf.init(), ByteBuf.init() ], count: 0 }; }
    ~init() { _.items[0].~init(); _.items[1].~init(); }
    fn push(*_, move item: ByteBuf) { const idx = _.count; _.items[idx] = move item; _.count += 1; }
    fn len(): usize { return _.count; }
    fn get(idx: usize): []const u8 { return _.items[idx].slice(); }
}

fn appendTrigger(out: *ByteBuf, hour: u32, minute: u32, days_xml: []const u8) {
    out.append("    <CalendarTrigger>\n      <StartBoundary>2000-01-01T");
    out.appendU32Pad2(hour); out.push(':'); out.appendU32Pad2(minute);
    out.append(":00</StartBoundary>\n");
    out.append(days_xml);
    out.append("    </CalendarTrigger>\n");
}

fn buildTriggers(schedule: CronExpression): ByteBuf!SchtasksError {
    const minutes = schedule.minutes;
    const hours = schedule.hours;
    const days = buildDays(schedule);
    if (days.len() == 1 && std.mem.eql(u8, days.get(0), EVERY_DAY)) {
        if (rep := repetition(minutes, hours)) {
            let days_xml = ByteBuf.init();
            days_xml.append("      <Repetition><Interval>PT");
            days_xml.appendU32(rep.step); days_xml.push(rep.unit);
            days_xml.append("</Interval></Repetition>\n");
            days_xml.append(EVERY_DAY);
            let out = ByteBuf.init();
            appendTrigger(*out, @as(u32, @ctz(hours)), @as(u32, @ctz(minutes)), days_xml.slice());
            return move out;
        }
    }

    const total: usize = @as(usize, @popCount(minutes)) * @as(usize, @popCount(hours)) * days.len();
    if (total > 48) return error.TooManyTriggers;

    let out = ByteBuf.init();
    let hit = expression.values(hours);
    while (hour := hit.next()) {
        let mit = expression.values(minutes);
        while (minute := mit.next()) {
            let i: usize = 0;
            while (i < days.len()) : (i += 1) appendTrigger(*out, hour, minute, days.get(i));
        }
    }
    return move out;
}

/// The interval of the one repeating trigger that fires at these times of every day.
fn repetition(minutes: u64, hours: u64): RepetitionSpec? {
    if (hours == expression.ALL_HOURS) {
        if (step := evenStep(minutes, 60)) return RepetitionSpec{ unit: 'M', step: step };
        return null;
    }
    if (@popCount(minutes) == 1) {
        if (step := evenStep(hours, 24)) return RepetitionSpec{ unit: 'H', step: step };
    }
    return null;
}

/// The distance between the values of `set`, if it is always the same, across the end of `period` too.
fn evenStep(set: u64, period: u32): u32? {
    const count: u32 = @as(u32, @popCount(set));
    if (count == 0 || period % count != 0) return null;
    const step = period / count;
    const first: u32 = @as(u32, @ctz(set));
    let it = expression.values(set);
    let i: u32 = 0;
    while (i < count) : (i += 1) {
        if (v := it.next()) {
            if (v != first + i * step) return null;
        } else return null;
    }
    return if (it.next() != null) null else step;
}

/// The days part of each trigger that a time of day needs: cron fires when the day or the weekday matches.
fn buildDays(schedule: CronExpression): DayList {
    const WEEKS: []const u8 = "        <Weeks><Week>1</Week><Week>2</Week><Week>3</Week><Week>4</Week><Week>Last</Week></Weeks>\n";
    const fields = schedule.restrictedFields();
    const day = fields[2];
    const month = fields[3];
    const weekday = fields[4];
    let months = ByteBuf.init();
    appendNamed(*months, "Months", schedule.months >> 1, MONTHS[0..]);

    let days = DayList.init();
    if (day != null || (weekday == null && month != null)) {
        let block = ByteBuf.init();
        block.append("      <ScheduleByMonth>\n        <DaysOfMonth>\n");
        let dit = expression.values(day ?? expression.ALL_DAYS);
        while (d := dit.next()) {
            block.append("          <Day>"); block.appendU32(d); block.append("</Day>\n");
        }
        block.append("        </DaysOfMonth>\n");
        block.append(months.slice());
        block.append("      </ScheduleByMonth>\n");
        days.push(move block);
    }
    if (wd := weekday) {
        let weekdays = ByteBuf.init();
        appendNamed(*weekdays, "DaysOfWeek", wd, WEEKDAYS[0..]);
        let block = ByteBuf.init();
        if (month == null) {
            block.append("      <ScheduleByWeek>\n        <WeeksInterval>1</WeeksInterval>\n");
            block.append(weekdays.slice());
            block.append("      </ScheduleByWeek>\n");
        } else {
            block.append("      <ScheduleByMonthDayOfWeek>\n");
            block.append(WEEKS); block.append(weekdays.slice()); block.append(months.slice());
            block.append("      </ScheduleByMonthDayOfWeek>\n");
        }
        days.push(move block);
    }
    if (days.len() == 0) {
        let block = ByteBuf.init();
        block.append(EVERY_DAY);
        days.push(move block);
    }
    return move days;
}

fn appendNamed(out: *ByteBuf, tag: []const u8, set: u64, names: []const []const u8) {
    out.append("        <"); out.append(tag); out.append(">\n");
    let idx: usize = 0;
    while (idx < names.len) : (idx += 1) {
        if (((set >> @as(u6, @intCast(idx))) & 1) != 0) {
            out.append("          <"); out.append(names[idx]); out.append("/>\n");
        }
    }
    out.append("        </"); out.append(tag); out.append(">\n");
}

const MONTHS: [12][]const u8 = [
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December",
];
const WEEKDAYS: [7][]const u8 = [ "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" ];
