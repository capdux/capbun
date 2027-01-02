//! Example:
//!
//! ```
//! Execution[
//!   ConcurrentGroup[
//!     ExecutionSequence[
//!       beforeAll
//!     ]
//!   ],
//!   ConcurrentGroup[ <- group_index (currently running)
//!     ExecutionSequence[
//!       beforeEach,
//!       test.concurrent, <- entry_index (currently running)
//!       afterEach,
//!     ],
//!     ExecutionSequence[
//!       beforeEach,
//!       test.concurrent,
//!       afterEach,
//!       --- <- entry_index (done)
//!     ],
//!   ],
//!   ConcurrentGroup[
//!     ExecutionSequence[
//!       beforeEach,
//!       test,
//!       afterEach,
//!     ],
//!   ],
//!   ConcurrentGroup[
//!     ExecutionSequence[
//!       afterAll
//!     ]
//!   ],
//! ]
//! ```

import test_command from "../cli/test_command.zig";
import bun from "bun";
const jsc = bun.jsc;

const bun_test = jsc.Jest.bun_test;
const BunTest = bun_test.BunTest;
const ExecutionEntry = bun_test.ExecutionEntry;
const Order = bun_test.Order;
const groupLog = bun_test.debug.group;

pub struct GroupEndGuard {
    ~init() { groupLog.end(); }
}
const log = bun.Output.scoped(.jest, .visible);

pub const EXECUTION_MAX_FLAKY_ATTEMPTS: usize = 16;

pub enum PendingIs {
    pending_is_pass,
    pending_is_fail,
}

pub enum ResultBasic {
    pending,
    pass,
    fail,
    skip,
    todo,
}

pub enum Result {
    pending,
    pass,
    skip,
    skipped_because_label,
    todo,
    fail,
    fail_because_timeout,
    fail_because_timeout_with_done_callback,
    fail_because_hook_timeout,
    fail_because_hook_timeout_with_done_callback,
    fail_because_failing_test_passed,
    fail_because_fails_test_passed,
    fail_because_todo_passed,
    fail_because_expected_has_assertions,
    fail_because_expected_assertion_count,

    pub const Basic = ResultBasic;

    fn basicResult(): Basic {
        return switch (_) {
            .pending => .pending,
            .pass => .pass,
            .fail, .fail_because_timeout, .fail_because_timeout_with_done_callback, .fail_because_hook_timeout, .fail_because_hook_timeout_with_done_callback, .fail_because_failing_test_passed, .fail_because_fails_test_passed, .fail_because_todo_passed, .fail_because_expected_has_assertions, .fail_because_expected_assertion_count => .fail,
            .skip, .skipped_because_label => .skip,
            .todo => .todo,
        };
    }

    fn isPass(pending_is: PendingIs): bool {
        return switch (_.basicResult()) {
            .pass, .skip, .todo => true,
            .fail => false,
            .pending => pending_is == .pending_is_pass,
        };
    }

    fn isFail(): bool {
        return !_.isPass(.pending_is_pass);
    }
}

pub struct ExecutionFlakyAttempt {
    result: Result,
    elapsed_ns: u64,
    assertions: u32 = 0,
}

pub enum ExpectAssertions {
    not_set,
    at_least_one,
    exact: u32,
}

pub struct InitExecutionSequenceConfig {
    first_entry: (*ExecutionEntry)?,
    test_entry: (*ExecutionEntry)?,
    retry_count: u32 = 0,
    repeat_count: u32 = 0,
}

pub struct ExecutionSequence {
    first_entry: (*ExecutionEntry)?,
    /// Index into ExecutionSequence.entries() for the entry that is not started or currently running
    active_entry: (*ExecutionEntry)?,
    test_entry: (*ExecutionEntry)?,
    remaining_repeat_count: u32,
    remaining_retry_count: u32,
    flaky_attempt_count: usize = 0,
    flaky_attempts_buf: [EXECUTION_MAX_FLAKY_ATTEMPTS]ExecutionFlakyAttempt = std.mem.zeroes([EXECUTION_MAX_FLAKY_ATTEMPTS]ExecutionFlakyAttempt),
    result: Result = .pending,
    executing: bool = false,
    started_at: bun.timespec = .epoch,
    /// Number of expect() calls observed in sequence.
    expect_call_count: u32 = 0,
    /// Expectation set by expect.hasAssertions() or expect.assertions(n).
    expect_assertions: ExpectAssertions = .not_set,
    maybe_skip: bool = false,
    /// Borrowed snapshot counter keys incremented during the current attempt
    /// (owned by `Snapshots.counts` until the file finishes). Rolled back on retry/repeat.
    snapshot_counts: std.ArrayListUnmanaged([]const u8) = .{},
    /// Matchers the active entry called that still wait on a promise. The entry can't end until they've run.
    pending_matchers: u32 = 0,
    /// The active entry's callback is done, and only `pending_matchers` keeps the entry open.
    callback_done: bool = false,
    /// Error thrown during the current attempt, isolated per sequence for JUnit concurrent reporting.
    junit_failure: test_command.JunitFailure? = null,
    /// Failures from earlier retry attempts, isolated per sequence for JUnit concurrent reporting.
    junit_earlier_failures: std.ArrayListUnmanaged(test_command.JunitFailure) = .{},

    static fn init(cfg: InitExecutionSequenceConfig): ExecutionSequence {
        return ExecutionSequence{
            first_entry: cfg.first_entry,
            active_entry: cfg.first_entry,
            test_entry: cfg.test_entry,
            remaining_repeat_count: cfg.repeat_count,
            remaining_retry_count: cfg.retry_count,
        };
    }

    pub const MAX_FLAKY_ATTEMPTS = EXECUTION_MAX_FLAKY_ATTEMPTS;
    pub const FlakyAttempt = ExecutionFlakyAttempt;

    fn flakyAttempts(_: &ExecutionSequence): []const ExecutionFlakyAttempt {
        return _.flaky_attempts_buf[0.._.flaky_attempt_count];
    }

    fn entryMode(): bun_test.ScopeMode {
        if (entry := _.test_entry) return entry.base.mode;
        return .normal;
    }

    /// Call once the active entry's callback is done. An entry that already errored doesn't wait.
    fn waitsForMatchers(*_): bool {
        _.callback_done = _.pending_matchers > 0 && !_.maybe_skip;
        return _.callback_done;
    }

    fn clearJunitFailures(*_) {
        if (_.junit_failure != null) {
            _.junit_failure.?.deinit(bun.default_allocator);
            _.junit_failure = null;
        }
        for (*ef of _.junit_earlier_failures.items) {
            ef.deinit(bun.default_allocator);
        }
        _.junit_earlier_failures.clearRetainingCapacity();
    }

    fn deinitJunitFailures(*_) {
        _.clearJunitFailures();
        _.junit_earlier_failures.deinit(bun.default_allocator);
    }

    fn archiveJunitFailure(*_) {
        if (f := _.junit_failure) {
            bun.handleOom(_.junit_earlier_failures.append(bun.default_allocator, f));
            _.junit_failure = null;
        }
    }
}

pub struct ConcurrentGroup {
    sequence_start: usize,
    sequence_end: usize,
    /// Index of the next sequence that has not been started yet
    next_sequence_index: usize,
    executing: bool,
    remaining_incomplete_entries: usize,
    /// used by beforeAll to skip directly to afterAll if it fails
    failure_skip_to: usize,
    /// Like `ExecutionSequence.pending_matchers`, for matchers whose calling sequence isn't known.
    pending_matchers: u32 = 0,

    static fn init(sequence_start: usize, sequence_end: usize, next_index: usize): ConcurrentGroup {
        return ConcurrentGroup{
            sequence_start: sequence_start,
            sequence_end: sequence_end,
            executing: false,
            remaining_incomplete_entries: sequence_end - sequence_start,
            failure_skip_to: next_index,
            next_sequence_index: 0,
            pending_matchers: 0,
        };
    }

    fn tryExtend(*_, next_sequence_start: usize, next_sequence_end: usize): bool {
        if (_.sequence_end != next_sequence_start) return false;
        _.sequence_end = next_sequence_end;
        _.remaining_incomplete_entries = _.sequence_end - _.sequence_start;
        return true;
    }

    fn sequences(exec: *Execution): []ExecutionSequence {
        return exec.@"#sequences"[_.sequence_start.._.sequence_end];
    }
}

pub struct ExecuteStatus {
    timeout: bun.timespec = .epoch,
}

pub union(enum) AdvanceStatus {
    done: void,
    execute: ExecuteStatus,
}

pub union(enum) AdvanceSequenceStatus {
    done: void,
    execute: ExecuteStatus,
}

pub struct CurrentExecutionSequenceAndGroup {
    sequence: *ExecutionSequence,
    group: *ConcurrentGroup,
}

pub fn init(_: std.mem.Allocator): Execution {
    return Execution{
        groups: [],
        @"#sequences": [],
        group_index: 0,
    };
}

@root struct Execution {
    groups: []ConcurrentGroup = [],
    @"#sequences": []ExecutionSequence = [],
    /// the entries themselves are owned by BunTest, which owns Execution.
    group_index: usize = 0,

    fn deinit(*_) {
        const gpa = _.bunTest().gpa;
        for (*seq of _.@"#sequences") {
            seq.snapshot_counts.deinit(gpa);
            seq.deinitJunitFailures();
        }
        gpa.free(_.groups);
        gpa.free(_.@"#sequences");
    }

    fn loadFromOrder(*_, order: *Order): !void {
        bun.assert(_.groups.len == 0);
        bun.assert(_.@"#sequences".len == 0);
        let alloc_safety = bun.safety.CheckedAllocator.init(_.bunTest().gpa);
        alloc_safety.assertEq(order.groups.allocator);
        alloc_safety.assertEq(order.sequences.allocator);
        _.groups = order.groups.toOwnedSlice()?;
        _.@"#sequences" = order.sequences.toOwnedSlice()?;
    }

    fn bunTest(*_): *BunTest {
        return @fieldParentPtr("execution", _);
    }

    fn handleTimeout(*_, globalThis: *jsc.JSGlobalObject): !void {
        groupLog.begin(@src());
        const _group_guard = GroupEndGuard{};

        // if the concurrent group has one sequence and the sequence has an active entry that has timed out,
        //   kill any dangling processes
        // when using test.concurrent(), we cannot do so because it could kill multiple tests at once.
        if (current_group := _.activeGroup()) {
            const sequences = current_group.sequences(_);
            if (sequences.len == 1) {
                const sequence = sequences[0];
                if (entry := sequence.active_entry) {
                    const now = bun.timespec.now(.force_real_time);
                    if (entry.timespec.order(&now) == .lt) {
                        const kill_count = globalThis.bunVM().auto_killer.kill();
                        if (kill_count.processes > 0) {
                            bun.Output.prettyErrorln("<d>killed {d} dangling process{s}<r>", .{ kill_count.processes, if (kill_count.processes != 1) "es" else "" });
                            bun.Output.flush();
                        }
                    }
                }
            }
        }

        _.bunTest().addResult(.start);
    }

    fn activeGroup(*_): (*ConcurrentGroup)? {
        if (_.group_index >= _.groups.len) return null;
        return &_.groups[_.group_index];
    }

    fn getCurrentAndValidExecutionSequence(*_, data: bun_test.BunTest.RefDataValue): CurrentExecutionSequenceAndGroup? {
        groupLog.begin(@src());
        const _group_guard = GroupEndGuard{};

        groupLog.log("runOneCompleted: data: {f}", .{data});

        if (data != .execution) {
            groupLog.log("runOneCompleted: the data is not execution", .{});
            return null;
        }
        if (data.execution.entry_data == null) {
            groupLog.log("runOneCompleted: the data did not know which entry was active in the group", .{});
            return null;
        }
        let data_mut = data;
        if (_.activeGroup() != data_mut.group(_.bunTest())) {
            groupLog.log("runOneCompleted: the data is for a different group", .{});
            return null;
        }
        const group_opt = data_mut.group(_.bunTest());
        if (group_opt == null) {
            groupLog.log("runOneCompleted: the data did not know the group", .{});
            return null;
        }
        const group = group_opt.?;
        const sequence_opt = data_mut.sequence(_.bunTest());
        if (sequence_opt == null) {
            groupLog.log("runOneCompleted: the data did not know the sequence", .{});
            return null;
        }
        const sequence = sequence_opt.?;
        if (sequence.remaining_repeat_count != data.execution.entry_data.?.remaining_repeat_count) {
            groupLog.log("runOneCompleted: the data is for a previous repeat count (outdated)", .{});
            return null;
        }
        if (sequence.remaining_retry_count != data.execution.entry_data.?.remaining_retry_count) {
            groupLog.log("runOneCompleted: the data is for a previous retry count (outdated)", .{});
            return null;
        }
        if (unsafe { @as(*!?, @ptrCast(sequence.active_entry)) } != data.execution.entry_data.?.entry) {
            groupLog.log("runOneCompleted: the data is for a different sequence index (outdated)", .{});
            return null;
        }
        groupLog.log("runOneCompleted: the data is valid and current", .{});
        return CurrentExecutionSequenceAndGroup{ sequence: sequence, group: group };
    }

    fn advanceSequence(*_, sequence: *ExecutionSequence, group: *ConcurrentGroup) {
        groupLog.begin(@src());
        const _group_guard = GroupEndGuard{};

        bun.assert(sequence.executing);
        if (sequence.pending_matchers > 0) {
            sequence.pending_matchers = 0;
            _.bunTest().has_ended_matchers = true;
        }
        sequence.callback_done = false;
        if (entry := sequence.active_entry) {
            _.onEntryCompleted(entry);

            sequence.executing = false;
            if (sequence.maybe_skip) {
                sequence.maybe_skip = false;
                let skip_next: (*ExecutionEntry)? = null;
                if (failure_skip_past := entry.failure_skip_past) {
                    skip_next = failure_skip_past.next;
                }
                sequence.active_entry = skip_next;
            } else {
                sequence.active_entry = entry.next;
            }
        } else {
            if (bun.Environment.ci_assert) bun.assert(false);
        }

        if (sequence.active_entry == null) {
            // Finalize assertion-count and mode-based results before deciding whether to retry.
            switch (sequence.expect_assertions) {
                .not_set => {},
                .at_least_one => {
                    if (sequence.expect_call_count == 0 && sequence.result.isPass(.pending_is_pass)) {
                        sequence.result = .fail_because_expected_has_assertions;
                    }
                },
                .exact => |expected| {
                    if (sequence.expect_call_count != expected && sequence.result.isPass(.pending_is_pass)) {
                        sequence.result = .fail_because_expected_assertion_count;
                    }
                },
            }
            if (sequence.result == .pending) {
                sequence.result = switch (sequence.entryMode()) {
                    .failing => .fail_because_failing_test_passed,
                    .fails => .fail_because_fails_test_passed,
                    .todo => .fail_because_todo_passed,
                    else => .pass,
                };
            }

            // just completed the sequence
            const test_failed = sequence.result.isFail();
            const test_passed = sequence.result.isPass(.pending_is_pass);

            // Handle retry logic: if test failed and we have retries remaining, retry it
            if (test_failed && sequence.remaining_retry_count > 0) {
                if (sequence.flaky_attempt_count < ExecutionSequence.MAX_FLAKY_ATTEMPTS) {
                    const elapsed_ns: u64 = if (sequence.started_at.eql(&.epoch)) 0 else sequence.started_at.sinceNow(.force_real_time);
                    sequence.flaky_attempts_buf[sequence.flaky_attempt_count] = ExecutionFlakyAttempt{
                        result: sequence.result,
                        elapsed_ns: elapsed_ns,
                        assertions: sequence.expect_call_count,
                    };
                    sequence.flaky_attempt_count += 1;
                }
                sequence.remaining_retry_count -= 1;
                sequence.archiveJunitFailure();
                _.resetSequence(sequence);
                return;
            }

            // Handle repeat logic: if test passed and we have repeats remaining, repeat it
            if (test_passed && sequence.remaining_repeat_count > 0) {
                sequence.remaining_repeat_count -= 1;
                sequence.clearJunitFailures();
                _.resetSequence(sequence);
                return;
            }

            // Only report the final result after all retries/repeats are done
            _.onSequenceCompleted(sequence);

            // No more retries or repeats; mark sequence as complete
            if (group.remaining_incomplete_entries == 0) {
                bun.debugAssert(false);
                return;
            }
            group.remaining_incomplete_entries -= 1;
        }
    }

    fn onGroupStarted(*_, _: *ConcurrentGroup, globalThis: *jsc.JSGlobalObject) {
        const vm = globalThis.bunVM();
        vm.auto_killer.enable();
    }

    fn onGroupCompleted(*_, _: *ConcurrentGroup, globalThis: *jsc.JSGlobalObject) {
        const vm = globalThis.bunVM();
        if (!vm.test_isolation_enabled) {
            vm.auto_killer.disable();
        }
    }

    fn onSequenceStarted(*_, sequence: *ExecutionSequence) {
        if (entry := sequence.test_entry) {
            if (entry.callback == null) return;
        }

        sequence.started_at = bun.timespec.now(.force_real_time);

        if (entry := sequence.test_entry) {
            const entry_name = entry.base.name ?? "(unnamed)";
            log("Running test: \"{f}\"", .{std.zig.fmtString(entry_name)});

            if (entry.base.test_id_for_debugger != 0) {
                let vm = jsc.VirtualMachine.get();
                if (*debugger := vm.debugger) {
                    if (debugger.test_reporter_agent.isEnabled()) {
                        debugger.test_reporter_agent.reportTestStart(entry.base.test_id_for_debugger);
                    }
                }
            }
        }
    }

    fn onEntryStarted(*_, entry: *ExecutionEntry) {
        if (entry.callback == null) return;

        groupLog.begin(@src());
        const _group_guard = GroupEndGuard{};
        if (entry.timeout != 0) {
            groupLog.log("-> entry.timeout: {}", .{entry.timeout});
            entry.timespec = bun.timespec.msFromNow(.force_real_time, entry.timeout);
        } else {
            groupLog.log("-> entry.timeout: 0", .{});
            entry.timespec = .epoch;
        }
    }

    fn onEntryCompleted(*_, _: *ExecutionEntry) {}

    fn onSequenceCompleted(*_, sequence: *ExecutionSequence) {
        const elapsed_ns: u64 = if (sequence.started_at.eql(&.epoch)) 0 else sequence.started_at.sinceNow(.force_real_time);
        switch (sequence.expect_assertions) {
            .not_set => {},
            .at_least_one => {
                if (sequence.expect_call_count == 0 && sequence.result.isPass(.pending_is_pass)) {
                    sequence.result = .fail_because_expected_has_assertions;
                }
            },
            .exact => |expected| {
                if (sequence.expect_call_count != expected && sequence.result.isPass(.pending_is_pass)) {
                    sequence.result = .fail_because_expected_assertion_count;
                }
            },
        }
        if (sequence.result == .pending) {
            sequence.result = switch (sequence.entryMode()) {
                .failing => .fail_because_failing_test_passed,
                .fails => .fail_because_fails_test_passed,
                .todo => .fail_because_todo_passed,
                else => .pass,
            };
        }
        if (first_entry := sequence.first_entry) {
            if (sequence.test_entry != null || sequence.result != .pass) {
                if (reporter := _.bunTest().reporter) {
                    if (junit := reporter.reporters.junit) {
                        if (sequence.junit_failure != null || sequence.junit_earlier_failures.items.len > 0) {
                            junit.clearAllFailures();
                            junit.last_failure = sequence.junit_failure;
                            sequence.junit_failure = null;
                            for (ef of sequence.junit_earlier_failures.items) {
                                bun.handleOom(junit.earlier_failures.append(bun.default_allocator, ef));
                            }
                            sequence.junit_earlier_failures.clearRetainingCapacity();
                        }
                    }
                }
                const target_entry = sequence.test_entry ?? first_entry;
                test_command.CommandLineReporter.handleTestCompleted(_.bunTest(), sequence, target_entry, elapsed_ns);
            }
        }

        if (entry := sequence.test_entry) {
            if (entry.base.test_id_for_debugger != 0) {
                let vm = jsc.VirtualMachine.get();
                if (*debugger := vm.debugger) {
                    if (debugger.test_reporter_agent.isEnabled()) {
                        const test_end_status: jsc.Debugger.TestReporterAgent.TestStatus = switch (sequence.result) {
                            .pass => .pass,
                            .fail => .fail,
                            .skip => .skip,
                            .fail_because_timeout => .timeout,
                            .fail_because_timeout_with_done_callback => .timeout,
                            .fail_because_hook_timeout => .timeout,
                            .fail_because_hook_timeout_with_done_callback => .timeout,
                            .todo => .todo,
                            .skipped_because_label => .skipped_because_label,
                            .fail_because_failing_test_passed => .fail,
                            .fail_because_fails_test_passed => .fail,
                            .fail_because_todo_passed => .fail,
                            .fail_because_expected_has_assertions => .fail,
                            .fail_because_expected_assertion_count => .fail,
                            .pending => .timeout,
                        };
                        debugger.test_reporter_agent.reportTestEnd(entry.base.test_id_for_debugger, test_end_status, @as(f64, @floatFromInt(elapsed_ns)));
                    }
                }
            }
        }
    }

    fn discardJunitFailure(buntest: *BunTest) {
        if (reporter := buntest.reporter) {
            if (junit := reporter.reporters.junit) {
                junit.clearLastFailure();
            }
        }
    }

    fn resetSequence(*_, sequence: *ExecutionSequence) {
        bun.assert(!sequence.executing);
        {
            // reset the entries
            let current_entry = sequence.first_entry;
            while (entry := current_entry) : (current_entry = entry.next) {
                // remove entries that were added in the execution phase
                while (entry.next != null && entry.next.?.added_in_phase == .execution) {
                    entry.next = entry.next.?.next;
                }
                entry.timespec = .epoch;
            }
        }

        // Roll back only this attempt's snapshot counter increments so sibling
        // tests (including same-name tests and concurrent tests) are unaffected.
        if (runner := jsc.Jest.Jest.runner) {
            runner.snapshots.rollbackCounts(sequence.snapshot_counts.items);
        }
        sequence.snapshot_counts.clearRetainingCapacity();

        if (sequence.junit_failure != null) {
            sequence.junit_failure.?.deinit(bun.default_allocator);
            sequence.junit_failure = null;
        }

        // Preserve retry/repeat counts, flaky attempt history, earlier JUnit failures, and snapshot_counts capacity across reset
        const saved_flaky_attempt_count = sequence.flaky_attempt_count;
        const saved_flaky_attempts_buf = sequence.flaky_attempts_buf;
        const saved_snapshot_counts = sequence.snapshot_counts;
        const saved_junit_earlier_failures = sequence.junit_earlier_failures;
        sequence.* = ExecutionSequence.init(InitExecutionSequenceConfig{
            first_entry: sequence.first_entry,
            test_entry: sequence.test_entry,
            retry_count: sequence.remaining_retry_count,
            repeat_count: sequence.remaining_repeat_count,
        });
        sequence.flaky_attempt_count = saved_flaky_attempt_count;
        sequence.flaky_attempts_buf = saved_flaky_attempts_buf;
        sequence.snapshot_counts = saved_snapshot_counts;
        sequence.junit_earlier_failures = saved_junit_earlier_failures;

        * = _.group_index;
    }

    fn handleUncaughtException(*_, user_data: bun_test.BunTest.RefDataValue): bun_test.HandleUncaughtExceptionResult {
        groupLog.begin(@src());
        const _group_guard = GroupEndGuard{};

        const cur_opt = _.getCurrentAndValidExecutionSequence(user_data);
        if (cur_opt == null) {
            if (user_data == .execution) {
                let data_mut = user_data;
                if (entry_data := data_mut.execution.entry_data) {
                    if (seq := data_mut.sequence(_.bunTest())) {
                        if (seq.remaining_retry_count != entry_data.remaining_retry_count) {
                            return .hide_error;
                        }
                    }
                }
            }
            return .show_unhandled_error_between_tests;
        }
        const cur = cur_opt.?;
        const sequence = cur.sequence;
        const group = cur.group;
        * = group;

        sequence.maybe_skip = true;
        if (sequence.active_entry != sequence.test_entry) {
            // executing hook
            if (sequence.result == .pending) sequence.result = .fail;
            return .show_handled_error;
        }

        return switch (sequence.entryMode()) {
            .failing, .fails => {
                if (sequence.result == .pending) sequence.result = .pass;
                return .hide_error;
            },
            .todo => {
                if (sequence.result == .pending) sequence.result = .todo;
                return .show_handled_error;
            },
            else => {
                if (sequence.result == .pending) sequence.result = .fail;
                return .show_handled_error;
            },
        };
    }
}

pub fn step(buntest_strong: bun_test.BunTestPtr, globalThis: *jsc.JSGlobalObject, data: bun_test.BunTest.RefDataValue): !bun_test.StepResult {
    groupLog.begin(@src());
    const _group_guard = GroupEndGuard{};
    let buntest: *BunTest = buntest_strong.get();
    let exec = &buntest.execution;
    let now = bun.timespec.now(.force_real_time);

    switch (data) {
        .start => {
            return stepGroup(buntest_strong, globalThis, &now)?;
        },
        else => {
            const cur_opt = exec.getCurrentAndValidExecutionSequence(data);
            if (cur_opt == null) {
                groupLog.log("runOneCompleted: the data is outdated, invalid, or did not know the sequence", .{});
                return bun_test.StepResult{ .waiting = .{} };
            }
            const cur = cur_opt.?;
            const sequence = cur.sequence;
            const group = cur.group;
            const sequence_index = data.execution.entry_data.?.sequence_index;

            if (bun.Environment.ci_assert) bun.assert(sequence.active_entry != null);
            if (sequence.waitsForMatchers()) {
                return bun_test.StepResult{ .waiting = .{ .timeout = sequence.active_entry.?.timespec } };
            }
            exec.advanceSequence(sequence, group);

            const sequence_result = stepSequence(buntest_strong, globalThis, group, sequence_index, &now)?;
            switch (sequence_result) {
                .done => {},
                .execute => |exec_st| return bun_test.StepResult{ .waiting = .{ .timeout = exec_st.timeout } },
            }
            while (group.next_sequence_index < group.sequences(exec).len) : (group.next_sequence_index += 1) {
                const target_sequence = &group.sequences(exec)[group.next_sequence_index];
                if (target_sequence.executing) continue;
                const sequence_status = stepSequence(buntest_strong, globalThis, group, group.next_sequence_index, &now)?;
                switch (sequence_status) {
                    .done => continue,
                    .execute => |exec_st| {
                        return bun_test.StepResult{ .waiting = .{ .timeout = exec_st.timeout } };
                    },
                }
            }
            if (group.remaining_incomplete_entries == 0) {
                return stepGroup(buntest_strong, globalThis, &now)?;
            }
            return bun_test.StepResult{ .waiting = .{} };
        },
    }
}

pub fn stepGroup(buntest_strong: bun_test.BunTestPtr, globalThis: *jsc.JSGlobalObject, now: *bun.timespec): !bun_test.StepResult {
    groupLog.begin(@src());
    const _group_guard = GroupEndGuard{};
    let buntest: *BunTest = buntest_strong.get();
    let exec = &buntest.execution;

    while (true) {
        const group_opt = exec.activeGroup();
        if (group_opt == null) return buntest.stepFileEnd(globalThis, now);
        const group = group_opt.?;
        if (!group.executing) {
            exec.onGroupStarted(group, globalThis);
            group.executing = true;
        }

        const status = stepGroupOne(buntest_strong, globalThis, group, now)?;
        switch (status) {
            .execute => |exec_st| return bun_test.StepResult{ .waiting = .{ .timeout = exec_st.timeout } },
            .done => {},
        }

        if (group.pending_matchers > 0) {
            let latest: bun.timespec = .epoch;
            for (seq of group.sequences(exec)) {
                if (te := seq.test_entry) {
                    if (te.timespec.order(&latest) == .gt) {
                        latest = te.timespec;
                    }
                }
            }
            if (latest.eql(&.epoch) || latest.order(now) == .gt) {
                return bun_test.StepResult{ .waiting = .{ .timeout = latest } };
            }
            group.pending_matchers = 0;
            buntest.settleEnded(globalThis) catch {};
        }

        group.executing = false;
        exec.onGroupCompleted(group, globalThis);

        let all_failed = true;
        for (*sequence of group.sequences(exec)) {
            if (!sequence.result.isFail()) {
                all_failed = false;
                break;
            }
        }

        if (all_failed) {
            groupLog.log("stepGroup: all sequences failed, skipping to failure_skip_to group", .{});
            exec.group_index = group.failure_skip_to;
        } else {
            groupLog.log("stepGroup: not all sequences failed, advancing to next group", .{});
            exec.group_index += 1;
        }
    }
}

fn stepGroupOne(buntest_strong: bun_test.BunTestPtr, globalThis: *jsc.JSGlobalObject, group: *ConcurrentGroup, now: *bun.timespec): !AdvanceStatus {
    let buntest: *BunTest = buntest_strong.get();
    let exec = &buntest.execution;
    let final_status = AdvanceStatus{ .done = undefined };
    let concurrent_limit: usize = 20;
    if (reporter := buntest.reporter) {
        concurrent_limit = reporter.jest.max_concurrency;
    } else {
        bun.assert(false);
    }
    let active_count: usize = 0;
    let sequence_index: usize = 0;
    while (sequence_index < group.sequences(exec).len) : (sequence_index += 1) {
        const sequence_status = stepSequence(buntest_strong, globalThis, group, sequence_index, now)?;
        switch (sequence_status) {
            .done => {},
            .execute => |exec_st| {
                let prev_timeout: bun.timespec = .epoch;
                if (final_status == .execute) {
                    prev_timeout = final_status.execute.timeout;
                }
                const this_timeout = exec_st.timeout;
                final_status = AdvanceStatus{ .execute = ExecuteStatus{ timeout: prev_timeout.minIgnoreEpoch(this_timeout) } };
                active_count += 1;
                if (concurrent_limit != 0 && active_count >= concurrent_limit) break;
            },
        }
    }
    return final_status;
}

fn stepSequence(buntest_strong: bun_test.BunTestPtr, globalThis: *jsc.JSGlobalObject, group: *ConcurrentGroup, sequence_index: usize, now: *bun.timespec): !AdvanceSequenceStatus {
    while (true) {
        if (res := stepSequenceOne(buntest_strong, globalThis, group, sequence_index, now)?) {
            return res;
        }
    }
}

fn stepSequenceOne(buntest_strong: bun_test.BunTestPtr, globalThis: *jsc.JSGlobalObject, group: *ConcurrentGroup, sequence_index: usize, now: *bun.timespec): !AdvanceSequenceStatus? {
    groupLog.begin(@src());
    const _group_guard = GroupEndGuard{};
    let buntest: *BunTest = buntest_strong.get();
    if (buntest.has_ended_matchers) {
        buntest.has_ended_matchers = false;
        buntest.settleEnded(globalThis)?;
    }
    let exec = &buntest.execution;

    const sequence = &group.sequences(exec)[sequence_index];
    if (sequence.executing) {
        const active_entry_opt = sequence.active_entry;
        if (active_entry_opt == null) {
            bun.debugAssert(false);
            return AdvanceSequenceStatus{ .execute = ExecuteStatus{} };
        }
        const active_entry = active_entry_opt.?;
        if (active_entry.evaluateTimeout(sequence, now)) {
            exec.advanceSequence(sequence, group);
            return null;
        }
        groupLog.log("runOne: cannot advance; already executing", .{});
        return AdvanceSequenceStatus{ .execute = ExecuteStatus{ timeout: active_entry.timespec } };
    }

    const next_item_opt = sequence.active_entry;
    if (next_item_opt == null) {
        groupLog.log("runOne: no more entries; sequence complete.", .{});
        return .done;
    }
    const next_item = next_item_opt.?;
    sequence.executing = true;
    if (next_item == sequence.first_entry) {
        exec.onSequenceStarted(sequence);
    }
    exec.onEntryStarted(next_item);

    if (cb := next_item.callback) {
        groupLog.log("runSequence queued callback", .{});

        const callback_data: bun_test.BunTest.RefDataValue = .{
            .execution = .{
                .group_index = exec.group_index,
                .entry_data = .{
                    .sequence_index = sequence_index,
                    .entry = next_item,
                    .remaining_repeat_count = sequence.remaining_repeat_count,
                    .remaining_retry_count = sequence.remaining_retry_count,
                },
            },
        };
        groupLog.log("runSequence queued callback: {f}", .{callback_data});

        if (BunTest.runTestCallback(buntest_strong, globalThis, cb.get(), next_item.has_done_parameter, callback_data, &next_item.timespec) != null) {
            now.* = bun.timespec.now(.force_real_time);
            const timed_out = next_item.evaluateTimeout(sequence, now);
            if (!timed_out && sequence.waitsForMatchers()) {
                return AdvanceSequenceStatus{ .execute = ExecuteStatus{ timeout: next_item.timespec } };
            }

            exec.advanceSequence(sequence, group);
            return null;
        }
        return AdvanceSequenceStatus{ .execute = ExecuteStatus{ timeout: next_item.timespec } };
    } else {
        switch (next_item.base.mode) {
            .skip => {
                if (sequence.result == .pending) {
                    sequence.result = .skip;
                }
            },
            .todo => {
                if (sequence.result == .pending) {
                    sequence.result = .todo;
                }
            },
            .filtered_out => {
                if (sequence.result == .pending) {
                    sequence.result = .skipped_because_label;
                }
            },
            else => {
                groupLog.log("runSequence: no callback for sequence_index {d} (entry_index {x})", .{ sequence_index, unsafe { @intFromPtr(sequence.active_entry) } });
                bun.debugAssert(false);
            },
        }
        exec.advanceSequence(sequence, group);
        return null;
    }
}
