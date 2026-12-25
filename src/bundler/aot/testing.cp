// Source: bun-v1.5.0 src/bundler/aot/testing.rs | Eco: decouple
//! For tests of the front end that stop behind a stage of their own: what `build` hands `bun_aot::compile`.

import builtin from "builtin";
import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub const MODULE_PREFIX: []const u8 = if (builtin.os.tag == .windows) "B:/~BUN/root/" else "/$bunfs/root/";

pub struct FrontEndInputs {
    /// Of the process from here on: builds that run side by side have the same one.
    working_directory: []const u8 = "",
    entry_points: []const []const u8 = [],
    runs_in_place: bool = false,
    loads_code_from_disk: bool = false,
    user_defined_names: []const []const u8 = [],
    typescript_libs_count: usize = 0,
}

pub struct TestLog {
    errors: usize = 0,
    messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    fn addError(*_, msg: []const u8) {
        _.errors += 1;
        _.messages.append(OwnedBytes.fromSlice(msg));
    }
    fn appendTo(*_, dst: *TestLog) {
        dst.errors += _.errors;
        for (m of _.messages.slice()) { dst.messages.append(OwnedBytes.fromSlice(m.slice())); }
        _.errors = 0;
        _.messages.~init();
        _.messages = OwnedList<OwnedBytes>.init();
    }
    ~init() { _.messages.~init(); }
}

pub struct TestOptionsView {
    root_directory: OwnedBytes = OwnedBytes.init(),
    module_prefix: []const u8 = MODULE_PREFIX,
    executable_identity: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],
    compile_mode_executable: bool = true,
    dotenv_disabled: bool = true,
    minify_syntax: bool = false,
    ~init() { _.root_directory.~init(); }
}

pub struct TestServicesView {
    bundle_ptr: *!? = null,
    module_prefix: []const u8 = MODULE_PREFIX,
    runs_in_place: bool = false,
    loads_code_from_disk: bool = false,
    root_directory: OwnedBytes = OwnedBytes.init(),
    is_shut_down: bool = false,
    fn shutDown(*_) { _.is_shut_down = true; }
    ~init() { _.shutDown(); _.root_directory.~init(); }
}

pub struct ProcessState {
    is_set_up: bool = false,
    top_level_dir: OwnedBytes = OwnedBytes.init(),
    ~init() { _.top_level_dir.~init(); }
}

/// What `main` does once in Bun, before there is a second thread.
pub fn setUpProcess(state: *ProcessState, directory: []const u8): bool {
    if (directory.len == 0) return false;
    if (!state.is_set_up) {
        state.top_level_dir.~init();
        state.top_level_dir = OwnedBytes.fromSlice(directory);
        state.is_set_up = true;
    }
    return state.is_set_up;
}

pub const FrontEndCallback = *const fn (*!?, TestOptionsView, TestServicesView, *TestLog) bool;
pub const WakeThreadsFn = *const fn () void;

/// The options and services of `bun build --compile --aot <entry points>` in that folder.
/// Returns `null` if the build ends before the front end starts, with `log` explaining why.
pub fn withFrontEndInputs(
    state: *ProcessState,
    inputs: FrontEndInputs,
    log: *TestLog,
    callback_ctx: *!?,
    then_fn: FrontEndCallback,
    wake_fn: WakeThreadsFn?,
): bool? {
    if (inputs.working_directory.len == 0) {
        log.addError("working directory is empty");
        return null;
    }
    if (!setUpProcess(state, inputs.working_directory)) return null;
    state.top_level_dir.~init();
    state.top_level_dir = OwnedBytes.fromSlice(inputs.working_directory);

    if (inputs.entry_points.len == 0) {
        log.addError("no entry points provided");
        return null;
    }

    const opts = TestOptionsView{
        root_directory: OwnedBytes.fromSlice(inputs.working_directory),
        module_prefix: MODULE_PREFIX,
        executable_identity: [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],
        compile_mode_executable: true,
        dotenv_disabled: true,
        minify_syntax: false,
    };
    let services = TestServicesView{
        bundle_ptr: null,
        module_prefix: MODULE_PREFIX,
        runs_in_place: inputs.runs_in_place,
        loads_code_from_disk: inputs.loads_code_from_disk,
        root_directory: OwnedBytes.fromSlice(inputs.working_directory),
        is_shut_down: false,
    };
    let compiler_log = TestLog{};
    const result = then_fn(callback_ctx, opts, services, *compiler_log);
    compiler_log.appendTo(log);
    services.shutDown();
    if (wake := wake_fn) { wake(); }
    return result;
}
