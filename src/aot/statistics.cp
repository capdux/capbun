// Source: bun-v1.5.0 src/aot/statistics.rs | Eco: decouple

import builtin from "builtin";
import limit_values_mod from "./statistics/limit_values.cp";
import gen from "./interface/generated.cp";

pub const HOST_ARCHITECTURE = limit_values_mod.HOST_ARCHITECTURE;
pub const LimitValues = limit_values_mod.LimitValues;
pub const limitOfQueries = limit_values_mod.limitOfQueries;
pub const Architecture = gen.Architecture;
pub const LimitId = gen.LimitId;
pub const Stage = gen.Stage;
pub const StatisticId = gen.StatisticId;
pub const StatisticStage = gen.StatisticStage;
const STATISTIC_COUNT: usize = 3;
const STAGE_COUNT: usize = 16;
const STAGE_ALL: [STAGE_COUNT]Stage = [
    .Any, .Load, .BindModules, .Check, .Lower, .LinkAndEmit,
    .ReadAndVerify, .AnalyzeFlow, .Optimize, .PlanSlots, .Select,
    .NumberAndEncode, .ChooseRepresentations, .GenerateCode, .BuildImage, .RunTime,
];

pub struct Statistics {
    values: [STATISTIC_COUNT]u64,

    static fn init(): Statistics {
        return Statistics{ values: @splat(@as(u64, 0)) };
    }

    fn get(id: StatisticId): u64 {
        return _.values[@intFromEnum(id)];
    }

    fn count(*_, id: StatisticId, amount: u64) {
        if (id != .None) {
            const idx = @intFromEnum(id);
            _.values[idx] +|= amount;
        }
    }

    fn addTime(*_, stage: Stage, nanoseconds: u64) {
        * = stage;
        * = nanoseconds;
    }

    fn addValues(*_, incoming: []const u64) {
        const len = @min(incoming.len, STATISTIC_COUNT);
        for (i of 0..len) {
            _.values[i] +|= incoming[i];
        }
    }
}

pub struct ProcessInfo {
    cpu_ns: u64 = 0,
    in_kernel_ns: u64 = 0,
    resident: usize = 0,
    peak: usize = 0,
}

pub fn ownPeak(): usize? {
    if (builtin.os.tag != .linux) return null;
    const file = std.fs.openFileAbsolute("/proc/self/status", .{}) catch return null;
    defer file.close();
    let buf: [4096]u8 = undefined;
    const n = file.readAll(&buf) catch return null;
    const content = buf[0..n];
    let lines = std.mem.splitScalar(u8, content, '\n');
    while (line := lines.next()) {
        if (std.mem.startsWith(u8, line, "VmHWM:")) {
            let digits: [32]u8 = undefined;
            let dlen: usize = 0;
            for (ch of line) {
                if (ch >= '0' && ch <= '9' && dlen < digits.len) {
                    digits[dlen] = ch;
                    dlen += 1;
                }
            }
            if (dlen == 0) return null;
            const kb = std.fmt.parseInt(usize, digits[0..dlen], 10) catch return null;
            return kb * 1024;
        }
    }
    return null;
}

pub fn processInfo(): ProcessInfo {
    let info = ProcessInfo{};
    if (peak := ownPeak()) {
        info.peak = peak;
    }
    return info;
}

pub fn logsStages(): bool {
    const val = std.posix.getenv("BUN_JSC_logAOTPhaseTimes") ?? return false;
    return std.mem.eql(u8, val, "1") || std.mem.eql(u8, val, "true");
}

pub struct Instructions {
    with_child_processes: u64,
    of_this_process: u64?,
}

pub const PERF_INHERIT: u64 = 1 << 1;
pub const PERF_INHERIT_IN_THREADS_ALONE: u64 = 1 << 35;

pub struct InstructionCounter {
    fd: i32,
    inherit_flags: u64,

    fn read(): u64? {
        if (_.fd < 0) return null;
        let val: u64 = 0;
        const buf = std.mem.asBytes(&val);
        const n = std.posix.read(_.fd, buf) catch return null;
        if (n != @sizeOf(u64)) return null;
        return val;
    }

    ~init() {
        if (_.fd >= 0) {
            std.posix.close(_.fd);
            _.fd = -1;
        }
    }
}

pub fn sumCounters(counters: []const InstructionCounter): u64? {
    if (counters.len == 0) return null;
    let total: u64 = 0;
    for (counter of counters) {
        if (count := counter.read()) {
            total +|= count;
        }
    }
    return total;
}

pub fn openThreadTaskIds(allocator: std.mem.Allocator): std.array_list.Managed(i32)! {
    if (builtin.os.tag != .linux) return std.array_list.Managed(i32).init(allocator);
    let dir = std.fs.openDirAbsolute("/proc/self/task", .{ .iterate = true }) catch {
        return std.array_list.Managed(i32).init(allocator);
    };
    defer dir.close();
    let out = std.array_list.Managed(i32).init(allocator);
    let it = dir.iterate();
    while (entry := it.next() catch null) {
        const tid = std.fmt.parseInt(i32, entry.name, 10) catch continue;
        out.append(tid)?;
    }
    return move out;
}

pub struct FileStepCount {
    step_name: []const u8,
    instructions: u64,
    times: u64,
}

pub fn logFileSteps(stage: Stage, counts: []const FileStepCount) {
    const stderr = std.fs.File.stderr().deprecatedWriter();
    for (entry of counts) {
        const millions = @as(f64, @floatFromInt(entry.instructions)) / 1.0e6;
        stderr.print(
            "AOT steps of files: {s} | {s} | {d} times | instructions {d:.6} M\n",
            .{ stage.name(), entry.step_name, entry.times, millions },
        ) catch {};
    }
}

pub fn instructionsSoFar(): Instructions? {
    return null;
}

pub fn instructionsOfAllThreads(): u64? {
    const inst = instructionsSoFar() ?? return null;
    return inst.with_child_processes;
}

pub struct InstructionsSince {
    start: Instructions?,
    end: Instructions?,

    fn formatInto(out: *std.array_list.Managed(u8))! {
        const s = _.start ?? return;
        const e = _.end ?? return;
        let buf: [128]u8 = undefined;
        const m_all = @as(f64, @floatFromInt(e.with_child_processes -| s.with_child_processes)) / 1.0e6;
        const part1 = std.fmt.bufPrint(&buf, " | instructions {d:.6} M", .{m_all}) catch "";
        out.appendSlice(part1)?;
        if (sp := s.of_this_process) {
            if (ep := e.of_this_process) {
                const m_own = @as(f64, @floatFromInt(ep -| sp)) / 1.0e6;
                const part2 = std.fmt.bufPrint(&buf, " | of this process alone {d:.6} M", .{m_own}) catch "";
                out.appendSlice(part2)?;
            }
        }
    }
}

pub struct StepSnapshot {
    timestamp_ns: i128,
    cpu_ns: u64,
    instructions: Instructions?,
}

fn beginStep(): StepSnapshot {
    const info = processInfo();
    return StepSnapshot{
        timestamp_ns: std.time.nanoTimestamp(),
        cpu_ns: info.cpu_ns,
        instructions: instructionsSoFar(),
    };
}

fn elapsedNs(start_ns: i128, end_ns: i128): u64 {
    if (end_ns <= start_ns) return 0;
    const diff = end_ns - start_ns;
    if (diff > std.math.maxInt(u64)) return std.math.maxInt(u64);
    return @intCast(diff);
}

fn nsToMs(ns: u64): f64 {
    return @as(f64, @floatFromInt(ns)) / 1.0e6;
}

pub struct RunningStage {
    stage: Stage,
    started_ns: i128,
}

pub struct StageClock {
    times_ns: [STAGE_COUNT]u64,
    running: RunningStage?,
    cpu_at_start_ns: u64,
    kernel_time_at_start_ns: u64,
    instructions_at_start: Instructions?,

    static fn init(): StageClock {
        return StageClock{
            times_ns: @splat(@as(u64, 0)),
            running: null,
            cpu_at_start_ns: 0,
            kernel_time_at_start_ns: 0,
            instructions_at_start: null,
        };
    }

    fn start(*_, stage: Stage) {
        if (_.running != null) {
            _.stop();
        } else if (logsStages()) {
            let label_buf: [128]u8 = undefined;
            const label = std.fmt.bufPrint(&label_buf, "in front of {s}", .{stage.name()}) catch stage.name();
            logTimeOutsideStages(label);
        }
        _.running = RunningStage{
            stage: stage,
            started_ns: std.time.nanoTimestamp(),
        };
        if (logsStages()) {
            const info = processInfo();
            _.cpu_at_start_ns = info.cpu_ns;
            _.kernel_time_at_start_ns = info.in_kernel_ns;
            _.instructions_at_start = instructionsSoFar();
        }
    }

    fn stop(*_) {
        const active = _.running ?? return;
        _.running = null;
        const now = std.time.nanoTimestamp();
        const wall = elapsedNs(active.started_ns, now);
        _.times_ns[@intFromEnum(active.stage)] +|= wall;
        if (logsStages()) {
            const info = processInfo();
            const cpu = info.cpu_ns -| _.cpu_at_start_ns;
            const in_kernel = info.in_kernel_ns -| _.kernel_time_at_start_ns;
            const stderr = std.fs.File.stderr().deprecatedWriter();
            stderr.print(
                "AOT phase times: front end | {s} | wall {d:.6} ms | cpu {d:.6} ms | in the kernel {d:.6} ms | resident {d} MB | peak {d} MB\n",
                .{
                    active.stage.name(),
                    nsToMs(wall),
                    nsToMs(cpu),
                    nsToMs(in_kernel),
                    info.resident >> 20,
                    info.peak >> 20,
                },
            ) catch {};
            last_line_mutex.lock();
            end_of_last_line = beginStep();
            last_line_mutex.unlock();
        }
    }

    fn timeOf(stage: Stage): u64 {
        return _.times_ns[@intFromEnum(stage)];
    }

    fn addTo(*_, statistics: *Statistics) {
        _.stop();
        for (stage of STAGE_ALL) {
            statistics.addTime(stage, _.timeOf(stage));
        }
    }
}

pub struct StepClock {
    stage: Stage,
    began: StepSnapshot?,

    static fn init(stage: Stage): StepClock {
        return StepClock{
            stage: stage,
            began: if (logsStages()) beginStep() else null,
        };
    }

    fn logs(): bool {
        return _.began != null;
    }

    fn end(*_, step: []const u8) {
        const snap = _.began ?? return;
        const now = std.time.nanoTimestamp();
        const wall = elapsedNs(snap.timestamp_ns, now);
        const info = processInfo();
        const cpu = info.cpu_ns -| snap.cpu_ns;
        const stderr = std.fs.File.stderr().deprecatedWriter();
        stderr.print(
            "AOT phase times: front end | {s}: {s} | wall {d:.6} ms | cpu {d:.6} ms | resident {d} MB | peak {d} MB\n",
            .{
                _.stage.name(),
                step,
                nsToMs(wall),
                nsToMs(cpu),
                info.resident >> 20,
                info.peak >> 20,
            },
        ) catch {};
        _.began = beginStep();
    }
}

let last_line_mutex: std.Thread.Mutex = std.Thread.Mutex{};
let end_of_last_line: StepSnapshot? = null;
let last_part_mutex: std.Thread.Mutex = std.Thread.Mutex{};
let end_of_last_part: StepSnapshot? = null;
let process_start_ns: i128 = 0;

pub fn setProcessStartTime(timestamp_ns: i128) {
    process_start_ns = timestamp_ns;
}

fn timeSinceProcessBegan(now_ns: i128): u64 {
    if (process_start_ns == 0) return 0;
    return elapsedNs(process_start_ns, now_ns);
}

pub fn logTimeOutsideStages(name: []const u8) {
    if (!logsStages()) return;
    const info = processInfo();
    const instructions = instructionsSoFar();
    const now = std.time.nanoTimestamp();
    const since_began = timeSinceProcessBegan(now);
    last_line_mutex.lock();
    const prev = end_of_last_line;
    last_line_mutex.unlock();

    let wall: u64 = since_began;
    let cpu_start: u64 = 0;
    if (p := prev) {
        wall = elapsedNs(p.timestamp_ns, now);
        cpu_start = p.cpu_ns;
    }
    const stderr = std.fs.File.stderr().deprecatedWriter();
    stderr.print(
        "AOT phase times: front end | {s} | wall {d:.6} ms | cpu {d:.6} ms | resident {d} MB | peak {d} MB | since the process began {d:.6} ms\n",
        .{
            name,
            nsToMs(wall),
            nsToMs(info.cpu_ns -| cpu_start),
            info.resident >> 20,
            info.peak >> 20,
            nsToMs(since_began),
        },
    ) catch {};
    last_line_mutex.lock();
    end_of_last_line = StepSnapshot{ timestamp_ns: now, cpu_ns: info.cpu_ns, instructions: instructions };
    last_line_mutex.unlock();
}

pub fn logPartOutsideStages(name: []const u8) {
    if (!logsStages()) return;
    const info = processInfo();
    const instructions = instructionsSoFar();
    const now = std.time.nanoTimestamp();
    last_line_mutex.lock();
    const last_line = end_of_last_line;
    last_line_mutex.unlock();
    last_part_mutex.lock();
    const last_part = end_of_last_part;
    last_part_mutex.unlock();

    let latest: StepSnapshot? = last_line;
    if (lp := last_part) {
        if (ll := latest) {
            if (lp.timestamp_ns > ll.timestamp_ns) latest = lp;
        } else {
            latest = lp;
        }
    }
    const snap = latest ?? return;
    const stderr = std.fs.File.stderr().deprecatedWriter();
    stderr.print(
        "AOT phase times: front end | {s} | wall {d:.6} ms | cpu {d:.6} ms | resident {d} MB | peak {d} MB\n",
        .{
            name,
            nsToMs(elapsedNs(snap.timestamp_ns, now)),
            nsToMs(info.cpu_ns -| snap.cpu_ns),
            info.resident >> 20,
            info.peak >> 20,
        },
    ) catch {};
    last_part_mutex.lock();
    end_of_last_part = StepSnapshot{ timestamp_ns: now, cpu_ns: info.cpu_ns, instructions: instructions };
    last_part_mutex.unlock();
}

pub fn logPartOfTimeOutsideStages(name: []const u8, wall_ns: u64) {
    if (!logsStages()) return;
    const stderr = std.fs.File.stderr().deprecatedWriter();
    stderr.print(
        "AOT phase times: front end | {s} | wall {d:.6} ms\n",
        .{ name, nsToMs(wall_ns) },
    ) catch {};
}

pub fn verifyStatisticsInvariants(): bool {
    let stats = Statistics.init();
    stats.count(.SourceBytes, std.math.maxInt(u64));
    stats.count(.SourceBytes, 1);
    if (stats.get(.SourceBytes) != std.math.maxInt(u64)) return false;

    let clock = StageClock.init();
    clock.start(.Load);
    clock.start(.LinkAndEmit);
    clock.stop();
    let target = Statistics.init();
    clock.addTo(&target);
    return target.get(Stage.Lower.time()) == 0;
}
