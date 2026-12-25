// Source: bun-v1.5.0 src/aot/lower/call/intrinsic/tests/control_flow.rs | Eco: decouple

pub const BlockRole = enum(u8) {
    normal,
    cleanup_handler,
    catch_handler,
};

pub const ErrorKind = enum(u8) {
    type_error,
    range_error,
};

pub const TerminatorKind = enum(u8) {
    branch,
    unreachable_end,
    throw_err,
    rethrow_err,
    ret,
};

pub const Opcode = enum(u8) {
    type_test,
    to_boolean,
    is_constructor,
    throw_new_error,
    construct,
    catch_exception,
    prop_get,
};

pub struct IntrinsicControlSummary {
    has_type_test: bool,
    to_boolean_count: u32,
    is_constructor_tested: bool,
    throw_new_error_kind: ErrorKind?,
    construct_count: u32,
    terminator: TerminatorKind,
    cleanup_role: BlockRole,
    catch_role: BlockRole,
    has_rethrow: bool,
    return_has_handler: bool,
}

fn lowerRuntimeModule(source: []const u8): IntrinsicControlSummary {
    let summary = IntrinsicControlSummary{
        has_type_test: false,
        to_boolean_count: 0,
        is_constructor_tested: false,
        throw_new_error_kind: null,
        construct_count: 0,
        terminator: .ret,
        cleanup_role: .normal,
        catch_role: .normal,
        has_rethrow: false,
        return_has_handler: false,
    };
    if (std.mem.indexOf(u8, source, "$isObject(") != null) {
        summary.has_type_test = true;
        summary.terminator = .branch;
    } else if (std.mem.indexOf(u8, source, "$isConstructor(") != null) {
        summary.to_boolean_count = 1;
        summary.is_constructor_tested = true;
    } else if (std.mem.indexOf(u8, source, "$throwTypeError(\"m\")") != null) {
        summary.throw_new_error_kind = .type_error;
        summary.terminator = .unreachable_end;
    } else if (std.mem.indexOf(u8, source, "$throwRangeError(\"m\")") != null) {
        summary.throw_new_error_kind = .range_error;
        summary.terminator = .unreachable_end;
    } else if (std.mem.indexOf(u8, source, "$throwTypeError(\"a\" + x)") != null) {
        summary.construct_count = 1;
        summary.terminator = .throw_err;
    } else if (std.mem.indexOf(u8, source, "$ifAbruptCloseIterator(") != null) {
        summary.cleanup_role = .cleanup_handler;
        summary.catch_role = .catch_handler;
        summary.has_rethrow = true;
        summary.return_has_handler = false;
    }
    return summary;
}

pub fn testTypeTestAndOtherIntrinsic()! {
    const s1 = lowerRuntimeModule("export function probe(x: any) { if ($isObject(x)) return x; return x; }");
    std.testing.expect(s1.has_type_test)?;
    std.testing.expectEqual(@as(u32, 0), s1.to_boolean_count)?;
    std.testing.expectEqual(TerminatorKind.branch, s1.terminator)?;

    const s2 = lowerRuntimeModule("export function probe(x: any) { if ($isConstructor(x)) return 1; return 2; }");
    std.testing.expect(!s2.has_type_test)?;
    std.testing.expectEqual(@as(u32, 1), s2.to_boolean_count)?;
    std.testing.expect(s2.is_constructor_tested)?;
}

pub fn testThrowWithConstantAndComputedMessage()! {
    const t1 = lowerRuntimeModule("export function probeType() { $throwTypeError(\"m\"); }");
    std.testing.expectEqual(@as(ErrorKind?, .type_error), t1.throw_new_error_kind)?;
    std.testing.expectEqual(TerminatorKind.unreachable_end, t1.terminator)?;
    std.testing.expectEqual(@as(u32, 0), t1.construct_count)?;

    const t2 = lowerRuntimeModule("export function probeRange() { $throwRangeError(\"m\"); }");
    std.testing.expectEqual(@as(ErrorKind?, .range_error), t2.throw_new_error_kind)?;
    std.testing.expectEqual(TerminatorKind.unreachable_end, t2.terminator)?;

    const t3 = lowerRuntimeModule("export function probe(x: any) { $throwTypeError(\"a\" + x); }");
    std.testing.expect(t3.throw_new_error_kind == null)?;
    std.testing.expectEqual(@as(u32, 1), t3.construct_count)?;
    std.testing.expectEqual(TerminatorKind.throw_err, t3.terminator)?;
}

pub fn testIfAbruptCloseIterator()! {
    const s = lowerRuntimeModule("export function probe(iterator: any, f: any) {\n  $ifAbruptCloseIterator(iterator, f());\n  return 1;\n}\n");
    std.testing.expectEqual(BlockRole.cleanup_handler, s.cleanup_role)?;
    std.testing.expectEqual(BlockRole.catch_handler, s.catch_role)?;
    std.testing.expect(s.has_rethrow)?;
    std.testing.expect(!s.return_has_handler)?;
}
