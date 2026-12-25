// Source: bun-v1.5.0 src/aot/lower/expression/tests.rs | Eco: decouple

fn findFunctionName(line: []const u8): ([]const u8)? {
    let trimmed = std.mem.trimLeft(u8, line, " \t");
    if (std.mem.startsWith(u8, trimmed, "pub(crate) ")) {
        trimmed = trimmed["pub(crate) ".len..];
    }
    if (!std.mem.startsWith(u8, trimmed, "fn ")) return null;
    const rest = trimmed["fn ".len..];
    const end = std.mem.indexOfAny(u8, rest, "(<") ?? rest.len;
    return rest[0..end];
}

fn isRestructureOnly(caller: []const u8): bool {
    const only_with_restructure: [4][]const u8 = [
        "fold_optional_chain",
        "merge_adjacent_stmts",
        "append_side_effects",
        "fold_after_substitution",
    ];
    for (name of only_with_restructure) {
        if (std.mem.eql(u8, caller, name)) return true;
    }
    return false;
}

pub fn collectSimplifyCallers(text: []const u8, out: *std.array_list.Managed([]const u8))! {
    let current_fn: []const u8 = "";
    let lines = std.mem.splitScalar(u8, text, '\n');
    while (line := lines.next()) {
        if (found := findFunctionName(line)) {
            current_fn = found;
        }
        if (std.mem.indexOf(u8, line, "simplify_unused_expr(") != null) {
            if (!isRestructureOnly(current_fn)) {
                out.append(current_fn)?;
            }
        }
    }
}

pub fn testBunRunSimplifiesUnusedExpressionsAtKnownPlaces(allocator: std.mem.Allocator)! {
    const left_of_comma_where_it_minifies = "fold_visited_operands";
    const test_of_conditional_with_known_answer = "e_if";
    const expression_statement = "s_expr";
    const test_of_if_with_known_answer = "append_taken_branch";
    const sample =
        "fn append_taken_branch() { simplify_unused_expr(a); }\n" ++
        "fn fold_optional_chain() { simplify_unused_expr(x); }\n" ++
        "pub(crate) fn fold_visited_operands() { simplify_unused_expr(a); simplify_unused_expr(b); }\n" ++
        "fn e_if() { simplify_unused_expr(a); simplify_unused_expr(b); }\n" ++
        "fn s_expr() { simplify_unused_expr(a); }\n";
    let callers = std.array_list.Managed([]const u8).init(allocator);
    defer callers.deinit();
    collectSimplifyCallers(sample, *callers)?;
    const expected: [6][]const u8 = [
        test_of_if_with_known_answer,
        left_of_comma_where_it_minifies,
        left_of_comma_where_it_minifies,
        test_of_conditional_with_known_answer,
        test_of_conditional_with_known_answer,
        expression_statement,
    ];
    std.testing.expectEqual(expected.len, callers.items.len)?;
    for (i of 0..expected.len) {
        std.testing.expectEqualStrings(expected[i], callers.items[i])?;
    }
}
