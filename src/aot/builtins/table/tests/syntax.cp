// Source: bun-v1.5.0 src/aot/builtins/table/tests/syntax.rs | Eco: decouple

import table from "../../table.cp";
import table_tests from "../tests.cp";
import ir from "../../../ir/mod.cp";

pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const FramesMark = table.FramesMark;
pub const Intrinsic = table.Intrinsic;
pub const IntrinsicPosition = table.IntrinsicPosition;
pub const NativeCallKind = table.NativeCallKind;
pub const WellKnownSymbol = ir.WellKnownSymbol;

const POSITIONS: [3]IntrinsicPosition = [ .Call, .Value, .Member ];

const HANDED_OVER_BY_NATIVE_CODE: [19]BuiltinId = [
    .NativeNewCppFunctionBunProcessCppBun__Process__disconnect,
    .NativeNewCppFunctionBunProcessCppJsFunctionDrainMicrotaskQueue,
    .NativeNewCppFunctionBunProcessCppJsFunction_emitWarning,
    .NativeNewCppFunctionBunProcessCppJsFunction_throwValue,
    .NativeNewCppFunctionBunProcessCppJsSend,
    .NativeNewCppFunctionBunProcessCppProcess_functionEmitHelper,
    .NativeNewCppFunctionBunProcessCppProcess_functionInternalGetWindowSize,
    .NativeNewCppFunctionBunProcessCppProcess_functionNeedsWholeInputStream,
    .NativeNewCppFunctionBunProcessCppProcess_functionNeedsWholeOutputStream,
    .NativeNewCppFunctionBunProcessCppProcess_functionWriteToStandardSink,
    .NativeNewCppFunctionBunProcessCppProcess_functionWriteWarning,
    .NativeNewCppFunctionErrorCodeCppNodeError_proto_toString,
    .NativeNewCppFunctionFormatStackTraceForJSCppJsFunctionDefaultErrorPrepareStackTrace,
    .NativeNewCppFunctionGeneratedEventTargetCppBun__EventTarget__reportRejection,
    .NativeNewCppFunctionJSDirectStreamControllerCppJsWebStreamsHandler_onDirectEndOfTickFlush,
    .NativeNewCppFunctionJSEnvironmentVariableMapCppJsEditWindowsEnvVar,
    .NativeNewCppFunctionJSEnvironmentVariableMapCppJsProcessEnvCoerceForWrite,
    .NativeNewCppFunctionJSEnvironmentVariableMapCppJsProcessEnvResetForDelete,
    .NativeNewCppFunctionNodeModuleModuleCppJsFunctionSetCJSWrapperItem,
];

fn splitOnceChar(haystack: []const u8, needle: u8): ([2][]const u8)? {
    if (pos := std.mem.indexOfScalar(u8, haystack, needle)) {
        return [ haystack[0..pos], haystack[pos + 1 ..] ];
    }
    return null;
}

fn splitBindingText(text: []const u8): ([2]BuiltinName)? {
    if (p1 := splitOnceChar(text, ':')) {
        if (p2 := splitOnceChar(p1[1], ':')) {
            if (p3 := splitOnceChar(p2[1], ':')) {
                if (file_name := table.find_name(p3[0])) {
                    if (sym_name := table.find_name(p3[1])) {
                        return [ file_name, sym_name ];
                    }
                }
            }
        }
    }
    return null;
}

fn isHandedOver(id: BuiltinId): bool {
    for (item of HANDED_OVER_BY_NATIVE_CODE) {
        if (item == id) return true;
    }
    return false;
}

fn isNamedByText(id: BuiltinId): bool {
    return table.entry(id).kind == .NativeBinding && !isHandedOver(id);
}

fn isBindingOf(found: Intrinsic?, id: BuiltinId): bool {
    if (intr := found) {
        switch (intr) {
            .NativeBinding bid => return bid == id,
            else => return false,
        }
    }
    return false;
}

fn collectNativeCallKinds(allocator: std.mem.Allocator): std.array_list.Managed(NativeCallKind)! {
    let out = std.array_list.Managed(NativeCallKind).init(allocator);
    errdefer out.deinit();
    for (bname of table.intrinsic_names()) {
        if (found := table.intrinsic_of(bname, .Call)) {
            switch (found) {
                .NativeCall kind => out.append(kind)?,
                else => {},
            }
        }
    }
    return out;
}

pub fn testIntrinsicNamesAscend()! {
    const names = table.intrinsic_names();
    std.testing.expect(names.len > 0)?;
    let i: usize = 1;
    while (i < names.len) : (i += 1) {
        std.testing.expect(names[i - 1].raw < names[i].raw)?;
    }
    for (bname of names) {
        std.testing.expect(bname.raw < BuiltinName.COUNT)?;
        std.testing.expect(!table.is_symbol_name(bname))?;
        let has_any = false;
        for (pos of POSITIONS) {
            if (table.intrinsic_of(bname, pos) != null) has_any = true;
        }
        std.testing.expect(has_any)?;
    }
}

pub fn testOtherNamesHaveNoIntrinsic()! {
    const push = table_tests.name("push")?;
    for (pos of POSITIONS) {
        std.testing.expect(table.intrinsic_of(push, pos) == null)?;
    }
}

pub fn testPositionIsPartOfKey()! {
    const is_object = table_tests.name("isObject")?;
    const call_intr = table.intrinsic_of(is_object, .Call);
    std.testing.expect(call_intr != null)?;
    std.testing.expect(table.intrinsic_of(is_object, .Value) == null)?;
    std.testing.expect(table.intrinsic_of(is_object, .Member) == null)?;
}

pub fn testPrependedCalleesAreTableNames()! {
    for (bname of table.intrinsic_names()) {
        for (pos of POSITIONS) {
            if (found := table.intrinsic_of(bname, pos)) {
                switch (found) {
                    .PrependArgument pa => {
                        std.testing.expect(pa.callee.raw < BuiltinName.COUNT)?;
                    },
                    else => {},
                }
            }
        }
    }
}

pub fn testNativeCallsHaveCallPosition(allocator: std.mem.Allocator)! {
    const non_call: [2]IntrinsicPosition = [ .Value, .Member ];
    for (bname of table.intrinsic_names()) {
        for (pos of non_call) {
            if (found := table.intrinsic_of(bname, pos)) {
                switch (found) {
                    .NativeCall => return error.UnexpectedNativeCallPosition,
                    else => {},
                }
            }
        }
    }
    let kinds = collectNativeCallKinds(allocator)?;
    defer kinds.deinit();
    std.testing.expectEqual(@as(usize, 5), kinds.items.len)?;
}

pub fn testSymbolKeysHaveMemberPositionAndNoOtherMeaning()! {
    const iterator = table.intrinsic_of(table_tests.name("iterator")?, .Member);
    std.testing.expect(iterator != null)?;
    const non_member: [2]IntrinsicPosition = [ .Call, .Value ];
    for (bname of table.intrinsic_names()) {
        for (pos of non_member) {
            if (found := table.intrinsic_of(bname, pos)) {
                switch (found) {
                    .SymbolKey => return error.UnexpectedSymbolKeyPosition,
                    else => {},
                }
            }
        }
        if (found := table.intrinsic_of(bname, .Member)) {
            switch (found) {
                .SymbolKey sym => {
                    std.testing.expectEqualStrings(
                        table.text_of_name(bname),
                        table.text_of_name(table.name_of_symbol(sym)),
                    )?;
                },
                else => {},
            }
        }
    }
}

pub fn testLinkedFunctionsAreInTable()! {
    for (bname of table.intrinsic_names()) {
        for (pos of POSITIONS) {
            if (found := table.intrinsic_of(bname, pos)) {
                switch (found) {
                    .LinkedFunction func => {
                        std.testing.expect(table.runtime_function(func) != null)?;
                    },
                    else => {},
                }
            }
        }
    }
}

pub fn testResolvesPrefixedGlobalsByName()! {
    std.testing.expect(table.prefixed_global(table_tests.name("Array")?) != null)?;
    std.testing.expect(table.prefixed_global(table_tests.name("Promise")?) != null)?;
    std.testing.expect(table.prefixed_global(table_tests.name("isObject")?) == null)?;
    std.testing.expect(table.prefixed_global(table_tests.name("Math")?) == null)?;
}

pub fn testResolvesNativeBindingsByWholeKey(allocator: std.mem.Allocator)! {
    let kinds = collectNativeCallKinds(allocator)?;
    defer kinds.deinit();
    let binding_count: usize = 0;
    for (id of table_tests.allIds()) {
        if (!isNamedByText(id)) continue;
        const pair = splitBindingText(table.text_of(id)).?;
        let matching_count: usize = 0;
        for (kind of kinds.items) {
            if (isBindingOf(table.native_binding(kind, pair[0], pair[1]), id)) {
                matching_count += 1;
            }
        }
        std.testing.expectEqual(@as(usize, 1), matching_count)?;
        binding_count += 1;
    }
    std.testing.expect(binding_count > 0)?;
}

pub fn testNoKeyFindsWhatNativeCodeHandsOver(allocator: std.mem.Allocator)! {
    let kinds = collectNativeCallKinds(allocator)?;
    defer kinds.deinit();
    for (id of HANDED_OVER_BY_NATIVE_CODE) {
        std.testing.expectEqual(BuiltinKind.NativeBinding, table.entry(id).kind)?;
        if (pair := splitBindingText(table.text_of(id))) {
            for (kind of kinds.items) {
                std.testing.expect(!isBindingOf(table.native_binding(kind, pair[0], pair[1]), id))?;
            }
        }
    }
}

pub fn testNativeBindingsAreHiddenRoots()! {
    for (id of table_tests.allIds()) {
        if (table.entry(id).kind != .NativeBinding) continue;
        std.testing.expect(table.entry(id).holder == null)?;
        std.testing.expectEqual(@as(usize, 0), table.members(id).len)?;
    }
}

pub fn testTextIsAFramesMarkAsAWhole()! {
    std.testing.expectEqual(@as(FramesMark?, .NativeCode), table.frames_mark_of("frames are native code"))?;
    std.testing.expectEqual(@as(FramesMark?, .Hidden), table.frames_mark_of("has no frames"))?;
    std.testing.expect(table.frames_mark_of("has no frames.") == null)?;
    std.testing.expect(table.frames_mark_of("use strict") == null)?;
    std.testing.expect(table.frames_mark_of("") == null)?;
}
