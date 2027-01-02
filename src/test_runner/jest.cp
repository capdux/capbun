import bun from "bun";
import std from "std";

import CommandLineReporterModule from "../cli/test_command.zig";
const CommandLineReporter = CommandLineReporterModule.CommandLineReporter;

import SnapshotsModule from "./snapshot.zig";
const Snapshots = SnapshotsModule.Snapshots;

import expect from "./expect.zig";
import dom_format from "../runtime/test_runner/dom_format.zig";
const Expect = expect.Expect;
const ExpectTypeOf = expect.ExpectTypeOf;

const ArrayIdentityContext = bun.ArrayIdentityContext;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const logger = bun.logger;

const jsc = bun.jsc;
const CallFrame = jsc.CallFrame;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const RegularExpression = jsc.RegularExpression;
const VirtualMachine = jsc.VirtualMachine;
const ZigString = jsc.ZigString;

pub import bun_test from "./bun_test.zig";

type string = []const u8;
type JSStringRef = *!?;

@c {
    fn JSObjectSetProperty(ctx: *JSGlobalObject, object: bun.jsc.C.JSObjectRef, propertyName: JSStringRef, value: bun.jsc.C.JSValueRef, attributes: bun.jsc.C.JSPropertyAttributes, exception: bun.jsc.C.ExceptionRef);
    fn JSStringCreateWithUTF8CString(str: [*:0]const u8): JSStringRef;
    fn JSStringRelease(str: JSStringRef);
}

pub struct DeinitGuard<T> {
    ptr: *T!? = null,
    ~init() {
        unsafe {
            if (p := _.ptr) p.deinit();
        }
    }
}

pub struct DerefGuard<T> {
    ptr: *T!? = null,
    ~init() {
        unsafe {
            if (p := _.ptr) p.deref();
        }
    }
}

pub struct FreeGuard<T> {
    allocator: std.mem.Allocator,
    slice: []const T,
    ~init() {
        _.allocator.free(_.slice);
    }
}

pub struct RepeatInfo {
    count: u32 = 0,
    index: u32 = 0,
}

pub struct CurrentFile {
    title: string = "",
    prefix: string = "",
    repeat_info: RepeatInfo = RepeatInfo{},
    has_printed_filename: bool = false,

    fn set(
        *_,
        title: string,
        prefix: string,
        repeat_count: u32,
        repeat_index: u32,
        reporter: *CommandLineReporter,
    ) {
        if (reporter.worker_ipc_file_idx != null) {
            // Coordinator owns the terminal and prints its own per-test file
            // context; the worker should not emit a header to stderr.
            _.has_printed_filename = true;
            return;
        }
        if (reporter.reporters.dots || reporter.reporters.only_failures) {
            _.freeAndClear();
            _.title = bun.handleOom(bun.default_allocator.dupe(u8, title));
            _.prefix = bun.handleOom(bun.default_allocator.dupe(u8, prefix));
            _.repeat_info.count = repeat_count;
            _.repeat_info.index = repeat_index;
            _.has_printed_filename = false;
            return;
        }

        _.has_printed_filename = true;
        print(title, prefix, repeat_count, repeat_index);
    }

    fn freeAndClear(*_) {
        bun.default_allocator.free(_.title);
        bun.default_allocator.free(_.prefix);
        _.title = "";
        _.prefix = "";
    }

    static fn print(title: string, prefix: string, repeat_count: u32, repeat_index: u32) {
        let enable_buffering = Output.enableBufferingScope();
        let _g_buf = DeinitGuard<@TypeOf(enable_buffering)>{ ptr: unsafe { &enable_buffering } };

        Output.prettyError("<r>\n", .{});

        if (repeat_count > 0) {
            if (repeat_count > 1) {
                Output.prettyErrorln("{s}{s}: <d>(run #{d})<r>\n", .{ prefix, title, repeat_index + 1 });
            } else {
                Output.prettyErrorln("{s}{s}:\n", .{ prefix, title });
            }
        } else {
            Output.prettyErrorln("{s}{s}:\n", .{ prefix, title });
        }

        Output.flush();
    }

    fn printIfNeeded(*_) {
        if (_.has_printed_filename) return;
        _.has_printed_filename = true;

        print(_.title, _.prefix, _.repeat_info.count, _.repeat_info.index);
    }
}

pub struct JestSummary {
    pass: u32 = 0,
    expectations: u32 = 0,
    skip: u32 = 0,
    todo: u32 = 0,
    fail: u32 = 0,
    files: u32 = 0,
    skipped_because_label: u32 = 0,

    fn didLabelFilterOutAllTests(_: JestSummary): bool {
        return _.skipped_because_label > 0 && (_.pass + _.skip + _.todo + _.fail + _.expectations) == 0;
    }
}

pub struct TestRunnerFile {
    source: logger.Source = logger.Source.initEmptyFile(""),
    log: logger.Log = logger.Log.initComptime(default_allocator),

    pub const List = std.MultiArrayList(TestRunnerFile);
    pub const ID = u32;
    pub const Map = std.StringArrayHashMapUnmanaged(u32);
}

pub struct FileIdResult {
    file_id: TestRunnerFile.ID,
}

pub struct TestRunner {
    pub const Summary = JestSummary;
    pub const File = TestRunnerFile;
    current_file: CurrentFile = CurrentFile{},
    files: TestRunnerFile.List = .{},
    index: TestRunnerFile.Map = .{},
    only: bool = false,
    run_todo: bool = false,
    concurrent: bool = false,
    randomize: std.Random? = null,
    randomize_seed: u32? = null,
    concurrent_test_glob: ([]const []const u8)? = null,
    last_file: u64 = 0,
    bail: u32 = 0,
    max_concurrency: u32,

    allocator: std.mem.Allocator,
    drainer: jsc.AnyTask = undefined,
    has_pending_tests: bool = false,
    snapshots: Snapshots,
    default_timeout_ms: u32,
    default_timeout_override: u32 = std.math.maxInt(u32),
    test_options: *const bun.cli.Command.TestOptions = undefined,
    filter_regex: (*RegularExpression)?,
    unhandled_errors_between_tests: u32 = 0,
    has_node_test: bool = false,
    summary: JestSummary = JestSummary{},
    bun_test_root: bun_test.BunTestRoot,

    fn getActiveTimeout(_: TestRunner): bun.timespec {
        const active_file = _.bun_test_root.active_file.get() ?? return .epoch;
        if (active_file.timer.state != .ACTIVE || active_file.timer.next.eql(&.epoch)) {
            return .epoch;
        }
        return active_file.timer.next;
    }

    fn removeActiveTimeout(*_, vm: *jsc.VirtualMachine) {
        const active_file = _.bun_test_root.active_file.get() ?? return;
        if (active_file.timer.state != .ACTIVE || active_file.timer.next.eql(&.epoch)) {
            return;
        }
        vm.timer.remove(&active_file.timer);
    }

    fn hasTestFilter(_: TestRunner): bool {
        return _.filter_regex != null;
    }

    fn shouldFileRunConcurrently(_: TestRunner, file_id: File.ID): bool {
        if (_.concurrent) return true;
        const glob_patterns = _.concurrent_test_glob ?? return false;
        if (file_id >= _.files.len) return false;
        const file_path = _.files.items(.source)[file_id].path.text;
        for (pattern of glob_patterns) {
            if (bun.glob.match(pattern, file_path).matches()) return true;
        }
        return false;
    }

    fn getOrPutFile(*_, file_path: string): FileIdResult {
        const entry = _.index.getOrPut(_.allocator, file_path) catch unreachable;
        if (entry.found_existing) {
            return { file_id: entry.value_ptr.* };
        }
        const file_id = @as(File.ID, @truncate(_.files.len));
        _.files.append(_.allocator, { source: logger.Source.initEmptyFile(file_path) }) catch unreachable;
        entry.value_ptr.* = file_id;
        return { file_id: file_id };
    }
}

pub struct Jest {
    static let runner: (*TestRunner)? = null;

    @callconv("c")
    pub static fn Bun__Jest__createTestModuleObject(globalObject: *JSGlobalObject): JSValue {
        return createTestModule(globalObject) catch return JSValue.zero;
    }

    pub static fn createTestModule(globalObject: *JSGlobalObject): bun.JSError!JSValue {
        const module = JSValue.createEmptyObject(globalObject, 25);

        const test_scope_functions = bun_test.ScopeFunctions.createBound(globalObject, .@"test", .zero, {}, bun_test.ScopeFunctions.strings.@"test")?;
        module.put(globalObject, ZigString.static("test"), test_scope_functions);
        module.put(globalObject, ZigString.static("it"), test_scope_functions);

        const xtest_scope_functions = bun_test.ScopeFunctions.createBound(globalObject, .@"test", .zero, { self_mode: .skip }, bun_test.ScopeFunctions.strings.xtest)?;
        module.put(globalObject, ZigString.static("xtest"), xtest_scope_functions);
        module.put(globalObject, ZigString.static("xit"), xtest_scope_functions);

        const describe_scope_functions = bun_test.ScopeFunctions.createBound(globalObject, .describe, .zero, {}, bun_test.ScopeFunctions.strings.describe)?;
        module.put(globalObject, ZigString.static("describe"), describe_scope_functions);

        const xdescribe_scope_functions = bun_test.ScopeFunctions.createBound(globalObject, .describe, .zero, { self_mode: .skip }, bun_test.ScopeFunctions.strings.xdescribe) catch return JSValue.zero;
        module.put(globalObject, ZigString.static("xdescribe"), xdescribe_scope_functions);

        module.put(globalObject, ZigString.static("beforeEach"), jsc.JSFunction.create(globalObject, "beforeEach", bun_test.js_fns.genericHook(.beforeEach).hookFn, 1, .{}));
        module.put(globalObject, ZigString.static("beforeAll"), jsc.JSFunction.create(globalObject, "beforeAll", bun_test.js_fns.genericHook(.beforeAll).hookFn, 1, .{}));
        module.put(globalObject, ZigString.static("afterAll"), jsc.JSFunction.create(globalObject, "afterAll", bun_test.js_fns.genericHook(.afterAll).hookFn, 1, .{}));
        module.put(globalObject, ZigString.static("afterEach"), jsc.JSFunction.create(globalObject, "afterEach", bun_test.js_fns.genericHook(.afterEach).hookFn, 1, .{}));
        module.put(globalObject, ZigString.static("aroundAll"), jsc.JSFunction.create(globalObject, "aroundAll", jsAroundAll, 1, .{}));
        module.put(globalObject, ZigString.static("aroundEach"), jsc.JSFunction.create(globalObject, "aroundEach", jsAroundEach, 1, .{}));
        module.put(globalObject, ZigString.static("onTestFinished"), jsc.JSFunction.create(globalObject, "onTestFinished", bun_test.js_fns.genericHook(.onTestFinished).hookFn, 1, .{}));
        module.put(globalObject, ZigString.static("setDefaultTimeout"), jsc.JSFunction.create(globalObject, "setDefaultTimeout", jsSetDefaultTimeout, 1, .{}));
        const mark_node_test = jsc.JSFunction.create(globalObject, "markNodeTest", jsMarkNodeTest, 0, .{});
        const mark_prop = JSStringCreateWithUTF8CString("markNodeTest");
        defer JSStringRelease(mark_prop);
        JSObjectSetProperty(globalObject, module.asObjectRef(), mark_prop, mark_node_test.asRef(), .kJSPropertyAttributeDontEnum, null);
        module.put(globalObject, ZigString.static("expect"), Expect.js.getConstructor(globalObject));
        module.put(globalObject, ZigString.static("expectTypeOf"), ExpectTypeOf.js.getConstructor(globalObject));

        createMockObjects(globalObject, module);

        return module;
    }

    static fn createMockObjects(globalObject: *JSGlobalObject, module: JSValue) {
        const setSystemTime = jsc.JSFunction.create(globalObject, "setSystemTime", jsc.toJSHostFn(bun_test.FakeTimers.jsSetSystemTime), 0, .{});
        module.put(globalObject, "setSystemTime", setSystemTime);

        const mockFn = jsc.JSFunction.create(globalObject, "fn", JSMock__jsMockFn, 1, .{});
        const spyOn = jsc.JSFunction.create(globalObject, "spyOn", JSMock__jsSpyOn, 2, .{});
        const restoreAllMocks = jsc.JSFunction.create(globalObject, "restoreAllMocks", JSMock__jsRestoreAllMocks, 2, .{});
        const clearAllMocks = jsc.JSFunction.create(globalObject, "clearAllMocks", JSMock__jsClearAllMocks, 2, .{});
        const resetAllMocks = jsc.JSFunction.create(globalObject, "resetAllMocks", JSMock__jsResetAllMocks, 2, .{});
        const mockModuleFn = jsc.JSFunction.create(globalObject, "module", JSMock__jsModuleMock, 2, .{});
        module.put(globalObject, ZigString.static("mock"), mockFn);
        mockFn.put(globalObject, ZigString.static("module"), mockModuleFn);
        mockFn.put(globalObject, ZigString.static("restore"), restoreAllMocks);
        mockFn.put(globalObject, ZigString.static("clearAllMocks"), clearAllMocks);

        const jest = JSValue.createEmptyObject(globalObject, 20 + bun_test.FakeTimers.timerFnsCount);
        jest.put(globalObject, ZigString.static("fn"), mockFn);
        jest.put(globalObject, ZigString.static("spyOn"), spyOn);
        jest.put(globalObject, ZigString.static("restoreAllMocks"), restoreAllMocks);
        jest.put(globalObject, ZigString.static("clearAllMocks"), clearAllMocks);
        jest.put(globalObject, ZigString.static("resetAllMocks"), resetAllMocks);
        jest.put(globalObject, ZigString.static("setSystemTime"), setSystemTime);
        jest.put(globalObject, ZigString.static("now"), jsc.JSFunction.create(globalObject, "now", JSMock__jsNow, 0, .{}));
        jest.put(globalObject, ZigString.static("setTimeout"), jsc.JSFunction.create(globalObject, "setTimeout", jsSetDefaultTimeout, 1, .{}));

        module.put(globalObject, ZigString.static("jest"), jest);
        module.put(globalObject, ZigString.static("spyOn"), spyOn);
        module.put(globalObject, ZigString.static("expect"), Expect.js.getConstructor(globalObject));

        const vi = JSValue.createEmptyObject(globalObject, 20 + bun_test.FakeTimers.timerFnsCount);
        vi.put(globalObject, ZigString.static("fn"), mockFn);
        vi.put(globalObject, ZigString.static("spyOn"), spyOn);
        vi.put(globalObject, ZigString.static("restoreAllMocks"), restoreAllMocks);
        vi.put(globalObject, ZigString.static("resetAllMocks"), resetAllMocks);
        vi.put(globalObject, ZigString.static("clearAllMocks"), clearAllMocks);
        vi.put(globalObject, ZigString.static("setSystemTime"), setSystemTime);
        module.put(globalObject, ZigString.static("vi"), vi);

        JSMock__putModuleMockFunctions(globalObject, mockFn, jest, vi);
        JSMock__putMockFunctionUtilities(globalObject, mockFn, jest, vi);
        bun_test.FakeTimers.putTimersFns(globalObject, jest, vi);
    }

    static extern fn Bun__Jest__testModuleObject(globalObject: *JSGlobalObject): JSValue;
    static extern fn JSMock__putModuleMockFunctions(globalObject: *JSGlobalObject, mockFn: JSValue, jest: JSValue, vi: JSValue);
    static extern fn JSMock__putMockFunctionUtilities(globalObject: *JSGlobalObject, mockFn: JSValue, jest: JSValue, vi: JSValue);
    @callconv(jsc.conv) static extern fn JSMock__jsMockFn(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsModuleMock(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsNow(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsSetSystemTime(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsRestoreAllMocks(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsClearAllMocks(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsResetAllMocks(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;
    @callconv(jsc.conv) static extern fn JSMock__jsSpyOn(globalObject: *JSGlobalObject, callframe: *CallFrame): JSValue;

    pub static fn call(
        globalObject: *JSGlobalObject,
        callframe: *CallFrame,
    ): bun.JSError!JSValue {
        const vm = globalObject.bunVM();

        if (vm.is_in_preload || Jest.runner == null) {
            // in preload, no arguments needed
        } else {
            const arguments = callframe.arguments_old(2).slice();

            if (arguments.len < 1 || !arguments[0].isString()) {
                return globalObject.throw("Bun.jest() expects a string filename", .{});
            }
            let str = arguments[0].toSlice(globalObject, bun.default_allocator)?;
            let _g_str = DeinitGuard<@TypeOf(str)>{ ptr: unsafe { &str } };
            const slice = str.slice();

            if (!std.fs.path.isAbsolute(slice)) {
                return globalObject.throw("Bun.jest() expects an absolute file path, got '{s}'", .{ slice });
            }
        }

        return Bun__Jest__testModuleObject(globalObject);
    }

    static fn jsSetDefaultTimeout(globalObject: *JSGlobalObject, callframe: *CallFrame): bun.JSError!JSValue {
        const arguments = callframe.arguments_old(1).slice();
        if (arguments.len < 1 || !arguments[0].isNumber()) {
            return globalObject.throw("setTimeout() expects a number (milliseconds)", .{});
        }

        const timeout_ms: u32 = @intCast(@max(arguments[0].coerce(i32, globalObject)?, 0));

        if (globalObject.bunVM().macro_mode) {
            return JSValue.js_undefined;
        }
        if (test_runner := Jest.runner) {
            test_runner.default_timeout_override = timeout_ms;
        }

        return JSValue.js_undefined;
    }

    static fn jsAroundAll(globalObject: *JSGlobalObject, _: *CallFrame): bun.JSError!JSValue {
        return globalObject.throw("Cannot use aroundAll() outside of the test runner. Run \"bun test\" to run tests.", .{});
    }

    static fn jsAroundEach(globalObject: *JSGlobalObject, _: *CallFrame): bun.JSError!JSValue {
        return globalObject.throw("Cannot use aroundEach() outside of the test runner. Run \"bun test\" to run tests.", .{});
    }

    static fn jsMarkNodeTest(globalObject: *JSGlobalObject, _: *CallFrame): bun.JSError!JSValue {
        if (globalObject.bunVM().macro_mode) {
            return JSValue.js_undefined;
        }
        if (test_runner := Jest.runner) {
            if (globalObject.bunVM().worker == null) {
                test_runner.has_node_test = true;
            }
        }
        return JSValue.js_undefined;
    }
}

@export @c pub fn Bun__Jest__createTestModuleObject(globalObject: *JSGlobalObject): JSValue {
    return Jest.createTestModule(globalObject) catch return JSValue.zero;
}

pub struct on_unhandled_rejection {
    pub static fn onUnhandledRejection(jsc_vm: *VirtualMachine, globalObject: *JSGlobalObject, rejection: JSValue) {
        if (jsc_vm.macro_mode) return;
        if (buntest_strong_ := bun.jsc.Jest.bun_test.cloneActiveStrong()) {
            let buntest_strong = buntest_strong_;
            let _g_buntest = DeinitGuard<@TypeOf(buntest_strong)>{ ptr: unsafe { &buntest_strong } };

            const buntest = buntest_strong.get();
            let current_state_data = buntest.getCurrentStateData();
            if (entry := current_state_data.entry(buntest)) {
                if (sequence := current_state_data.sequence(buntest)) {
                    if (sequence.entryMode() == .failing || sequence.entryMode() == .fails) {
                        buntest.onUncaughtException(globalObject, rejection, true, .start);
                        return;
                    }
                    if (entry != sequence.test_entry) {
                        current_state_data = .start;
                    }
                }
            }

            const prev_cb = jsc_vm.on_print_error_zig_exception;
            const prev_ctx = jsc_vm.on_print_error_zig_exception_ctx;
            if (reporter := buntest.reporter) {
                if (junit := reporter.reporters.junit) {
                    const is_unhandled_between = buntest.phase == .collection || buntest.phase == .done || current_state_data == .start;
                    if (is_unhandled_between) {
                        if (prev_cb != null) {
                            buntest.onUncaughtException(globalObject, rejection, true, current_state_data);
                        } else {
                            let local_failure: CommandLineReporterModule.JunitFailure = {};
                            defer local_failure.deinit(bun.default_allocator);
                            jsc_vm.on_print_error_zig_exception = CommandLineReporterModule.JunitReporter.recordIntoFailureCb;
                            jsc_vm.on_print_error_zig_exception_ctx = unsafe { &local_failure };
                            buntest.onUncaughtException(globalObject, rejection, true, current_state_data);
                            jsc_vm.on_print_error_zig_exception = prev_cb;
                            jsc_vm.on_print_error_zig_exception_ctx = prev_ctx;
                            if (local_failure.name.items.len == 0 && local_failure.message.items.len == 0 && local_failure.body.items.len == 0) {
                                * = local_failure.recordLogMessage(bun.default_allocator, rejection);
                            }
                            let file_path: []const u8 = "";
                            if (runner := Jest.runner) {
                                file_path = runner.files.get(buntest.file_id).source.path.text;
                            }
                            reporter.recordUnhandledError(file_path, &local_failure);
                        }
                    } else {
                        const prev_uncaught = junit.next_failure_uncaught;
                        junit.next_failure_uncaught = true;
                        buntest.onUncaughtException(globalObject, rejection, true, current_state_data);
                        junit.next_failure_uncaught = prev_uncaught;
                        jsc_vm.on_print_error_zig_exception = prev_cb;
                        jsc_vm.on_print_error_zig_exception_ctx = prev_ctx;
                    }
                    if (current_state_data == .collection) return;
                    buntest.addResult(current_state_data);
                    let weak = buntest_strong.cloneWeak();
                    defer weak.deinit();
                    bun_test.BunTest.runNextTick(weak, globalObject, current_state_data);
                    return;
                }
            }

            buntest.onUncaughtException(globalObject, rejection, true, current_state_data);
            if (current_state_data == .collection) return;
            buntest.addResult(current_state_data);
            let weak = buntest_strong.cloneWeak();
            defer weak.deinit();
            bun_test.BunTest.runNextTick(weak, globalObject, current_state_data);
            return;
        }

        jsc_vm.runErrorHandler(rejection, jsc_vm.onUnhandledRejectionExceptionList);
    }
}

fn formatSingleLine(globalThis: *JSGlobalObject, list: *std.array_list.Managed(u8), val: JSValue): bun.JSError!void {
    if (val.isAnyError()) {
        let name_slice = ZigString.Slice.empty;
        let _g_name = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &name_slice } };
        let name_bytes: []const u8 = "Error";
        if (name_val := val.get(globalThis, "name") catch null) {
            if (!name_val.isUndefinedOrNull()) {
                if (s := name_val.toSliceOrNull(globalThis) catch null) {
                    name_slice = s;
                    if (name_slice.slice().len > 0) name_bytes = name_slice.slice();
                }
            }
        }
        let msg_slice = ZigString.Slice.empty;
        let _g_msg = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &msg_slice } };
        let msg_bytes: []const u8 = "";
        if (msg_val := val.get(globalThis, "message") catch null) {
            if (!msg_val.isUndefinedOrNull()) {
                if (s := msg_val.toSliceOrNull(globalThis) catch null) {
                    msg_slice = s;
                    msg_bytes = msg_slice.slice();
                }
            }
        }
        bun.handleOom(list.append('['));
        bun.handleOom(list.appendSlice(name_bytes));
        if (msg_bytes.len > 0) {
            bun.handleOom(list.appendSlice(": "));
            bun.handleOom(list.appendSlice(msg_bytes));
        }
        bun.handleOom(list.append(']'));
        return;
    }
    let alloc_writer = std.Io.Writer.Allocating.init(list.allocator);
    defer alloc_writer.deinit();
    const writer = &alloc_writer.writer;
    let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis, quote_strings: true, single_line: true, dom_printer: dom_format.printInMessageForConsole };
    let _g_fmt = DeinitGuard<@TypeOf(formatter)>{ ptr: unsafe { &formatter } };
    formatter.formatValue(@TypeOf(writer), writer, val, globalThis, false)?;
    bun.handleOom(list.appendSlice(alloc_writer.written()));
}

fn formatGlobalCall(globalThis: *JSGlobalObject, list: *std.array_list.Managed(u8), name: []const u8, arg: JSValue, with_radix: bool): !void {
    if (fn_val := globalThis.toJSValue().get(globalThis, name)?) {
        let args: [2]JSValue = undefined;
        args[0] = arg;
        args[1] = JSValue.jsNumber(10);
        const slice: []const JSValue = if (with_radix) args[0..2] else args[0..1];
        formatSingleLine(globalThis, list, fn_val.call(globalThis, .js_undefined, slice)?)?;
    }
}

fn isProtoToString(globalThis: *JSGlobalObject, ctor: []const u8, to_str: JSValue): !bool {
    if (c := globalThis.toJSValue().get(globalThis, ctor)?) {
        if (p := c.get(globalThis, "prototype")?) {
            if (f := p.get(globalThis, "toString")?) return to_str.eqlValue(f);
        }
    }
    return false;
}

fn appendAsString(globalThis: *JSGlobalObject, list: *std.array_list.Managed(u8), val: JSValue): !void {
    let target = val;
    if (!val.isString()) {
        if (!val.isObject()) { formatSingleLine(globalThis, list, val)?; return; }
        if (to_str := val.get(globalThis, "toString")?) {
            if (!to_str.isCallable() || isProtoToString(globalThis, "Object", to_str)? || (val.jsType().isArray() && isProtoToString(globalThis, "Array", to_str)?) || isProtoToString(globalThis, "Date", to_str)?) {
                formatSingleLine(globalThis, list, val)?;
                return;
            }
            let empty_args: [0]JSValue = undefined;
            target = to_str.call(globalThis, val, empty_args[0..0])?;
        } else {
            formatSingleLine(globalThis, list, val)?;
            return;
        }
    }
    let owned_slice = target.toSliceOrNull(globalThis)?;
    let _g_owned = DeinitGuard<@TypeOf(owned_slice)>{ ptr: unsafe { &owned_slice } };
    bun.handleOom(list.appendSlice(owned_slice.slice()));
}

struct Utf8Step { cp: i32, len: usize }

fn decodeUtf8At(bytes: []const u8, pos: usize): Utf8Step {
    const seq_len = std.unicode.utf8ByteSequenceLength(bytes[pos]) catch 1;
    if (seq_len == 1 || pos + seq_len > bytes.len) return Utf8Step{ cp: bytes[pos], len: 1 };
    const cp = std.unicode.utf8Decode(bytes[pos .. pos + seq_len]) catch bytes[pos];
    return Utf8Step{ cp: @as(i32, cp), len: seq_len };
}

pub fn formatLabel(globalThis: *JSGlobalObject, label: string, function_args: []const jsc.JSValue, test_idx: usize, allocator: std.mem.Allocator): !string {
    let idx: usize = 0;
    let args_idx: usize = 0;
    let list = bun.handleOom(std.array_list.Managed(u8).initCapacity(allocator, label.len));
    let _g_list = DeinitGuard<@TypeOf(list)>{ ptr: unsafe { &list } };

    while (idx < label.len) {
        const char = label[idx];

        if (char == '$' && idx + 1 < label.len && function_args.len > 0 && function_args[0].isObject()) {
            const var_start = idx + 1;
            if (label[var_start] == '#') {
                bun.handleOom(list.writer().print("{d}", .{ test_idx }));
                idx += 2;
                continue;
            }
            let var_end = var_start;

            const start_step = decodeUtf8At(label, var_end);
            if (bun.js_lexer.isIdentifierStart(start_step.cp)) {
                var_end += start_step.len;

                while (var_end < label.len) {
                    if (label[var_end] == '.') {
                        if (var_end + 1 < label.len && bun.js_lexer.isIdentifierContinue(decodeUtf8At(label, var_end + 1).cp)) {
                            var_end += 1;
                        } else break;
                    } else {
                        const step = decodeUtf8At(label, var_end);
                        if (bun.js_lexer.isIdentifierContinue(step.cp)) {
                            var_end += step.len;
                        } else break;
                    }
                }

                const var_path = label[var_start..var_end];
                let cur = function_args[0];
                let found = true;
                let segs = std.mem.splitScalar(u8, var_path, '.');
                while (seg := segs.next()) {
                    if (cur.isUndefinedOrNull()) {
                        found = false;
                        break;
                    }
                    if (seg_index := (std.fmt.parseInt(u32, seg, 10) catch null)) {
                        const next = cur.getIndex(globalThis, seg_index)?;
                        if (next == .js_undefined) {
                            found = false;
                            break;
                        }
                        cur = next;
                    } else if (!cur.isObject()) {
                        if (cur.isString() && bun.strings.eqlComptime(seg, "length")) {
                            cur = JSValue.jsNumber(cur.getLength(globalThis)?);
                        } else {
                            found = false;
                            break;
                        }
                    } else {
                        const next = cur.getIfPropertyExistsFromPath(globalThis, bun.String.init(seg).toJS(globalThis)?)?;
                        if (next == .zero) {
                            found = false;
                            break;
                        }
                        cur = next;
                    }
                }
                if (found) {
                    const value = cur;
                    if (value.isString()) {
                        let owned_slice = value.toSliceOrNull(globalThis)?;
                        let _g_owned = DeinitGuard<@TypeOf(owned_slice)>{ ptr: unsafe { &owned_slice } };
                        bun.handleOom(list.appendSlice(owned_slice.slice()));
                    } else {
                        formatSingleLine(globalThis, &list, value)?;
                    }
                    idx = var_end;
                    continue;
                }
            } else {
                while (var_end < label.len) {
                    const step = decodeUtf8At(label, var_end);
                    if (bun.js_lexer.isIdentifierContinue(step.cp) && step.cp != '$') {
                        var_end += step.len;
                    } else break;
                }
            }

            bun.handleOom(list.append('$'));
            bun.handleOom(list.appendSlice(label[var_start..var_end]));
            idx = var_end;
            continue;
        } else if (char == '%' && idx + 1 < label.len) {
            const spec = label[idx + 1];
            if (spec == '%') {
                bun.handleOom(list.append('%'));
                idx += 2;
                continue;
            }
            if (spec == '#') {
                bun.handleOom(list.writer().print("{d}", .{ test_idx }));
                idx += 2;
                continue;
            }
            if (spec == '$') {
                bun.handleOom(list.writer().print("{d}", .{ test_idx + 1 }));
                idx += 2;
                continue;
            }
            if (args_idx < function_args.len) {
                const current_arg = function_args[args_idx];
                switch (spec) {
                    's' => { appendAsString(globalThis, &list, current_arg)?; idx += 1; args_idx += 1; },
                    'i' => {
                        if (current_arg.isBigInt()) formatSingleLine(globalThis, &list, current_arg)?
                        else if (current_arg.isSymbol()) bun.handleOom(list.appendSlice("NaN"))
                        else formatGlobalCall(globalThis, &list, "parseInt", current_arg, false)?;
                        idx += 1; args_idx += 1;
                    },
                    'd' => {
                        if (current_arg.isBigInt()) formatSingleLine(globalThis, &list, current_arg)?
                        else if (current_arg.isSymbol()) bun.handleOom(list.appendSlice("NaN"))
                        else formatSingleLine(globalThis, &list, JSValue.jsNumber(current_arg.toNumber(globalThis)?))?;
                        idx += 1; args_idx += 1;
                    },
                    'f' => {
                        if (current_arg.isSymbol()) bun.handleOom(list.appendSlice("NaN"))
                        else formatGlobalCall(globalThis, &list, "parseFloat", current_arg, false)?;
                        idx += 1; args_idx += 1;
                    },
                    'j' => {
                        let str = bun.String.empty;
                        let _g_str = DerefGuard<@TypeOf(str)>{ ptr: unsafe { &str } };
                        let stringify_ok = true;
                        current_arg.jsonStringifyFast(globalThis, &str) catch e => {
                            stringify_ok = false;
                            const exc = globalThis.takeException(e);
                            let msg_owned = exc.toSliceOrNull(globalThis) catch {
                                return globalThis.throwValue(exc);
                            };
                            let _g_msg = DeinitGuard<@TypeOf(msg_owned)>{ ptr: unsafe { &msg_owned } };
                            const msg = msg_owned.slice();
                            if (std.mem.indexOf(u8, msg, "cyclic") != null || std.mem.indexOf(u8, msg, "circular") != null) {
                                bun.handleOom(list.appendSlice("[Circular]"));
                            } else if (std.mem.indexOf(u8, msg, "BigInt") != null) {
                                formatSingleLine(globalThis, &list, current_arg)?;
                            } else return globalThis.throwValue(exc);
                        };
                        if (stringify_ok) {
                            const owned_slice = bun.handleOom(str.toOwnedSlice(allocator));
                            let _g_free = FreeGuard<u8>{ allocator: allocator, slice: owned_slice };
                            bun.handleOom(list.appendSlice(if (owned_slice.len == 0 && !current_arg.isString()) "undefined" else owned_slice));
                        }
                        idx += 1; args_idx += 1;
                    },
                    'o', 'O', 'p' => { formatSingleLine(globalThis, &list, current_arg)?; idx += 1; args_idx += 1; },
                    'c' => { idx += 1; args_idx += 1; },
                    else => bun.handleOom(list.append(char)),
                }
            } else bun.handleOom(list.append(char));
        } else bun.handleOom(list.append(char));
        idx += 1;
    }

    return list.toOwnedSlice();
}

pub fn captureTestLineNumber(callframe: *jsc.CallFrame, globalThis: *JSGlobalObject): u32 {
    if (globalThis.bunVM().macro_mode) return 0;
    if (runner := Jest.runner) {
        if (runner.test_options.reporters.junit) {
            return bun.cpp.Bun__CallFrame__getLineNumber(callframe, globalThis);
        }
    }
    return 0;
}

pub fn errorInCI(globalObject: *jsc.JSGlobalObject, message: []const u8): bun.JSError!void {
    if (bun.ci.isCI()) {
        return globalObject.throwPretty("{s}\nTo override, set the environment variable CI=false.", .{ message });
    }
}
