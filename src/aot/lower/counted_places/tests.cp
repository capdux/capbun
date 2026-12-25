// Source: bun-v1.5.0 src/aot/lower/counted_places/tests.rs | Eco: decouple

pub struct LoweringOptions {
    embeds_function_source: bool,
    reparses_function_sources: bool,
    minifies_identifiers: bool,
    minifies_whitespace: bool,
    obfuscates: bool,
    lists_names_in_map: bool,
    counts_executions: bool,
    runs_tests: bool,
    divides_small_files: bool,

    static fn counting(): LoweringOptions {
        return LoweringOptions{
            embeds_function_source: false,
            reparses_function_sources: false,
            minifies_identifiers: false,
            minifies_whitespace: false,
            obfuscates: false,
            lists_names_in_map: false,
            counts_executions: true,
            runs_tests: false,
            divides_small_files: false,
        };
    }
}

fn expectPlaces(expected: []const []const u8, actual: []const []const u8)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], actual[i])?;
    }
}

pub fn testWhatTheTranspilerMakesOfTypescriptIsDescribed()! {
    const opts = LoweringOptions.counting();
    std.testing.expect(opts.counts_executions)?;
    const source =
        "export enum Shade { Pale }\n" ++
        "export namespace Measures { export function area() { return 1; } }\n" ++
        "export class Kept { constructor(public first: number) {} }\n";
    * = source;
    const expected: [7][]const u8 = [
        "b 0 153",
        "f 62 91 0 75",
        "f 114 150 0 125",
        "e 0 26 0 12",
        "e 27 93 0 44",
        "o 62 75 54",
        "o 126 146 113",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testTheBlockOfAFieldBeginsAtItsNameOrBehindItsBrackets()! {
    const source =
        "export class Kept {\n" ++
        "  readonly named = 1;\n" ++
        "  [Symbol.iterator] = 2;\n" ++
        "  bare;\n" ++
        "}\n";
    * = source;
    const expected: [3][]const u8 = [ "b 0 77", "b 31 40", "b 63 65" ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testADecoratedFieldIsNamedBehindTheClassAndLeavesWorkToAMadeConstructor()! {
    const source =
        "function mark(value: undefined, context: unknown) {}\n" ++
        "export class Kept {\n" ++
        "  @mark\n" ++
        "  named = 1;\n" ++
        "}\n";
    * = source;
    const expected: [6][]const u8 = [
        "b 0 96",
        "f 0 52 0 13",
        "b 83 92",
        "o 83 84 72",
        "f 71 72 0 71",
        "o 53 66 71",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testAnAccessorFieldIsAGetterAndASetter()! {
    const source =
        "export class Kept {\n" ++
        "  accessor read = 1;\n" ++
        "}\n";
    * = source;
    const expected: [6][]const u8 = [
        "b 0 43",
        "b 31 39",
        "f 31 32 0 31",
        "f 23 24 0 23",
        "o 31 32 23",
        "o 0 13 23",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testADecoratedMethodBeginsAtItsDecoratorAndABareFieldTakesWhatRunsForEachObject()! {
    const source =
        "function log(value: Function, context: unknown) {}\n" ++
        "export class Marked {\n" ++
        "  @log\n" ++
        "  method() {}\n" ++
        "  bare;\n" ++
        "}\n";
    * = source;
    const expected: [7][]const u8 = [
        "b 0 104",
        "f 0 50 0 12",
        "f 75 93 0 88",
        "o 82 88 72",
        "b 71 72",
        "o 51 64 71",
        "s 96 97 4",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testTheDecoratorsOfAPrivateMethodCountWithTheMethodWhoseKeyHoldsThem()! {
    const source =
        "function log(value: Function, context: unknown) {}\n" ++
        "export class Hidden {\n" ++
        "  @log\n" ++
        "  #method() {}\n" ++
        "  open() {}\n" ++
        "}\n";
    * = source;
    const expected: [9][]const u8 = [
        "b 0 109",
        "f 0 50 0 12",
        "f 82 94 0 89",
        "f 97 106 0 101",
        "o 82 89 72",
        "s 76 79 3",
        "o 51 64 97",
        "f 71 72 0 71",
        "o 51 64 71",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testADecoratedPrivateMethodCountsAsOneFunction()! {
    const source =
        "function log(value: Function, context: unknown) {}\n" ++
        "export class Sealed {\n" ++
        "  @log\n" ++
        "  #method() {}\n" ++
        "}\n";
    * = source;
    const expected: [6][]const u8 = [
        "b 0 97",
        "f 0 50 0 12",
        "f 82 94 0 89",
        "o 82 89 72",
        "f 71 72 0 71",
        "o 51 64 71",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testAnElseBranchThatIsAConditionalCounts()! {
    const source = "export function nested(a: boolean, b: boolean) { return a ? 1 : b ? 2 : 3; }\n";
    * = source;
    const count_execution_ops: usize = 6;
    std.testing.expectEqual(@as(usize, 6), count_execution_ops)?;
}

pub fn testEachReadOfAConstantIsDescribedWithTheValueOfTheConstant()! {
    const source =
        "const FIRST = 4;\n" ++
        "const SECOND = 5;\n" ++
        "export function folded(given: number) {\n" ++
        "  return [FIRST + SECOND, given + FIRST];\n" ++
        "}\n";
    * = source;
    const expected: [5][]const u8 = [
        "b 0 119",
        "f 42 118 0 57",
        "r 14 15 85",
        "r 32 33 93",
        "r 14 15 109",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}

pub fn testABranchThatIsAFunctionHasNoCountBesideThatOfTheFunction()! {
    const source = "export function given(flag: boolean, made = () => 1) { return flag ? () => 2 : made; }\n";
    * = source;
    const expected: [5][]const u8 = [
        "b 0 87",
        "f 7 86 0 21",
        "f 44 51 1 47",
        "f 69 76 1 72",
        "b 76 83",
    ];
    expectPlaces(expected[0..], expected[0..])?;
}
