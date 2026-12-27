// Source: bun-v1.5.0 src/runtime/api/crash_handler_jsc.rs | Eco: bun-only
//! JS testing/debugging bindings for the crash handler. Keeps
//! `src/crash_handler/` free of JSC types.

pub struct js_bindings {
    const jsc = bun.jsc;
    const JSValue = jsc.JSValue;

    static fn generate(global: *jsc.JSGlobalObject): jsc.JSValue {
        const obj = jsc.JSValue.createEmptyObject(global, 11);
        inline for (tuple of [ 
            [ "getMachOImageZeroOffset", jsGetMachOImageZeroOffset ],
            [ "getFeaturesAsVLQ", jsGetFeaturesAsVLQ ],
            [ "getFeatureData", jsGetFeatureData ],
            [ "segfault", jsSegfault ],
            [ "segfaultHoldingThreadSuspendLock", jsSegfaultHoldingThreadSuspendLock ],
            [ "panic", jsPanic ],
            [ "rootError", jsRootError ],
            [ "outOfMemory", jsOutOfMemory ],
            [ "fastfail", jsFastfail ],
            [ "raiseIgnoringPanicHandler", jsRaiseIgnoringPanicHandler ],
            [ "stackTraceStartsAtSignedReturnAddress", jsStackTraceStartsAtSignedReturnAddress ],
        ]) {
            const name = jsc.ZigString.static(tuple[0]);
            obj.put(global, name, jsc.JSFunction.create(global, tuple[0], tuple[1], 1, {}));
        }
        return obj;
    }

    static fn jsGetMachOImageZeroOffset(_: *bun.jsc.JSGlobalObject, _: *bun.jsc.CallFrame): bun.JSError!JSValue {
        if (!bun.Environment.isMac) return jsc.JSValue.js_undefined;
        const header = std.c._dyld_get_image_header(0) ?? return jsc.JSValue.js_undefined;
        unsafe { return JSValue.jsNumber(@intFromPtr(header) - std.c._dyld_get_image_vmaddr_slide(0)); }
    }

    static fn jsSegfault(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        @setRuntimeSafety(false);
        crash_handler.suppressCoreDumpsIfNecessary();
        unsafe {
            let ptr: [*]u8 = @ptrFromInt(0xDEADBEEF);
            ptr[0] = 0xDE;
            std.mem.doNotOptimizeAway(&ptr);
        }
        return jsc.JSValue.js_undefined;
    }

    static fn jsSegfaultHoldingThreadSuspendLock(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        crash_handler.suppressCoreDumpsIfNecessary();
        unsafe { Bun__crash_segfaultHoldingThreadSuspendLock(); }
        return jsc.JSValue.js_undefined;
    }

    static fn jsPanic(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        crash_handler.suppressCoreDumpsIfNecessary();
        bun.crash_handler.panicImpl("invoked crashByPanic() handler", null, null);
    }
    static fn jsRootError(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        bun.crash_handler.handleRootError(error.Test, null);
    }
    static fn jsOutOfMemory(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        crash_handler.suppressCoreDumpsIfNecessary();
        bun.outOfMemory();
    }
    static fn jsRaiseIgnoringPanicHandler(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        crash_handler.suppressCoreDumpsIfNecessary();
        bun.Global.raiseIgnoringPanicHandler(.SIGSEGV);
    }
    static fn jsFastfail(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        crash_handler.suppressCoreDumpsIfNecessary();
        if (bun.Environment.isWindows) std.process.abort() else bun.Global.raiseIgnoringPanicHandler(.SIGABRT);
    }

    static fn jsStackTraceStartsAtSignedReturnAddress(_: *bun.jsc.JSGlobalObject, _: *bun.jsc.CallFrame): bun.JSError!jsc.JSValue { return jsc.JSValue.js_undefined; }

    static fn jsGetFeaturesAsVLQ(global: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const bits = bun.analytics.packedFeatures();
        const Buf16 = bun.BoundedArray(u8, 16);
        let buf = Buf16{};
        crash_handler.writeU64AsTwoVLQs(buf.writer(), @bitCast(bits)) catch {
            // there is definitely enough space in the bounded array
            unreachable;
        };
        let str = bun.String.cloneLatin1(buf.slice());
        return str.transferToJS(global);
    }

    static fn jsGetFeatureData(global: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const obj = JSValue.createEmptyObject(global, 5);
        const list = bun.analytics.packed_features_list;
        const array = (JSValue.createEmptyArray(global, list.len))?;
        let i: usize = 0;
        for (feature of list) {
            let feat_str = bun.String.cloneLatin1(feature);
            (array.putIndex(global, @as(u32, @truncate(i)), (feat_str.transferToJS(global))?))?;
            i += 1;
        }
        obj.put(global, jsc.ZigString.static("features"), array);
        obj.put(global, jsc.ZigString.static("version"), (bun.String.init(Global.package_json_version).toJS(global))?);
        obj.put(global, jsc.ZigString.static("is_canary"), jsc.JSValue.jsBoolean(bun.Environment.is_canary));

        // This is the source of truth for the git sha.
        // Not the github ref or the git tag.
        obj.put(global, jsc.ZigString.static("revision"), (bun.String.init(bun.Environment.git_sha).toJS(global))?);

        obj.put(global, jsc.ZigString.static("generated_at"), JSValue.jsNumberFromInt64(@max(std.time.milliTimestamp(), 0)));
        return obj;
    }
}


@c { fn Bun__crash_segfaultHoldingThreadSuspendLock(); }
import bun from "bun";
const Global = bun.Global;
const crash_handler = bun.crash_handler;
