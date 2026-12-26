/// <reference path="../../builtins.d.ts" />
"use strict";

const colors = require("internal/util/colors");

const enum Operation {
  Insert = 0,
  Delete = 1,
  Equal = 2,
}
interface Diff {
  kind: Operation;
  /**
   * When diffing chars (that is, `line == false`, this is a char code.)
   */
  value: string | number;
}

declare namespace Internal {
  export function myersDiff(actual: string, expected: string, checkCommaDisparity?: boolean, lines?: boolean): Diff[];
}

const kNopLinesToCollapse = 5;

const { myersDiff: nativeMyersDiff } = $zig("node_assert_binding.zig", "generate") as typeof Internal;

function hasNonAscii(s: string): boolean {
  for (let i = 0; i < s.length; i++) {
    if (s.charCodeAt(i) > 127) return true;
  }
  return false;
}

function linesEqualWithComma(a: string, b: string): boolean {
  if (a === b) return true;
  if (a.length === b.length + 1) {
    return a.charCodeAt(a.length - 1) === 44 && a.startsWith(b);
  }
  if (b.length === a.length + 1) {
    return b.charCodeAt(b.length - 1) === 44 && b.startsWith(a);
  }
  return false;
}

function jsMyersDiff(actual: string, expected: string, checkCommaDisparity: boolean, lines: boolean): Diff[] {
  if (actual.length === 0 && expected.length === 0) {
    return [];
  }

  const actualItems: ArrayLike<string | number> = lines
    ? actual.split("\n")
    : Array.from({ length: actual.length }, (_, i) => actual.charCodeAt(i));
  const expectedItems: ArrayLike<string | number> = lines
    ? expected.split("\n")
    : Array.from({ length: expected.length }, (_, i) => expected.charCodeAt(i));

  const actualLen = actualItems.length;
  const expectedLen = expectedItems.length;
  const max = actualLen + expectedLen;
  const graphSize = 2 * max + 1;
  const maxLevelsTimesDiagonals = 16 * 1024 * 1024;

  const graph = new Int32Array(graphSize);
  const trace: Int32Array[] = [];

  for (let diffLevel = 0; diffLevel <= max; diffLevel++) {
    if ((diffLevel + 1) * graphSize > maxLevelsTimesDiagonals) {
      throw new Error("DiffTooLarge");
    }
    if (diffLevel === 0) {
      trace.push(new Int32Array(0));
    } else {
      const row = new Int32Array(diffLevel);
      const base = max - (diffLevel - 1);
      for (let i = 0; i < diffLevel; i++) {
        row[i] = graph[base + (i << 1)];
      }
      trace.push(row);
    }

    for (let diagIdx = -diffLevel; diagIdx <= diffLevel; diagIdx += 2) {
      const k = diagIdx + max;
      let x =
        diagIdx === -diffLevel || (diagIdx !== diffLevel && graph[k - 1] < graph[k + 1])
          ? graph[k + 1]
          : graph[k - 1] + 1;
      let y = x - diagIdx;

      if (lines && checkCommaDisparity) {
        while (
          x < actualLen &&
          y < expectedLen &&
          linesEqualWithComma(actualItems[x] as string, expectedItems[y] as string)
        ) {
          x++;
          y++;
        }
      } else {
        while (x < actualLen && y < expectedLen && actualItems[x] === expectedItems[y]) {
          x++;
          y++;
        }
      }

      graph[k] = x;
      if (x >= actualLen && y >= expectedLen) {
        const result: Diff[] = [];
        let bx = actualLen;
        let by = expectedLen;
        for (let level = trace.length - 1; level >= 0; level--) {
          let prevX: number;
          let prevY: number;
          if (level === 0) {
            prevX = 0;
            prevY = -1;
          } else {
            const row = trace[level];
            const dIdx = bx - by;
            const prevDIdx =
              dIdx === -level ||
              (dIdx !== level && row[(dIdx - 1 + level - 1) >> 1] < row[(dIdx + 1 + level - 1) >> 1])
                ? dIdx + 1
                : dIdx - 1;
            prevX = row[(prevDIdx + level - 1) >> 1];
            prevY = prevX - prevDIdx;
          }

          while (bx > prevX && by > prevY) {
            let value: string | number;
            if (lines && checkCommaDisparity) {
              const actualEl = actualItems[bx - 1] as string;
              value =
                actualEl.length > 0 && actualEl.charCodeAt(actualEl.length - 1) === 44
                  ? actualEl
                  : expectedItems[by - 1];
            } else {
              value = actualItems[bx - 1];
            }
            result.push({ kind: Operation.Equal, value });
            bx--;
            by--;
          }
          if (level > 0) {
            if (bx > prevX) {
              result.push({ kind: Operation.Insert, value: actualItems[--bx] });
            } else {
              result.push({ kind: Operation.Delete, value: expectedItems[--by] });
            }
          }
        }
        return result;
      }
    }
  }

  return [];
}

function myersDiff(actual: string, expected: string, checkCommaDisparity = false, lines = false): Diff[] {
  if (!hasNonAscii(actual) && !hasNonAscii(expected) && actual.length + expected.length <= 4096) {
    return nativeMyersDiff(actual, expected, checkCommaDisparity, lines);
  }
  return jsMyersDiff(actual, expected, checkCommaDisparity, lines);
}

function printSimpleMyersDiff(diff: Diff[]) {
  let message = "";

  for (let diffIdx = diff.length - 1; diffIdx >= 0; diffIdx--) {
    let { kind, value } = diff[diffIdx];
    if (typeof value === "number") {
      value = String.fromCharCode(value);
    }
    switch (kind) {
      case Operation.Insert:
        message += `${colors.green}${value}${colors.white}`;
        break;
      case Operation.Delete:
        message += `${colors.red}${value}${colors.white}`;
        break;
      case Operation.Equal:
        message += `${colors.white}${value}${colors.white}`;
        break;
      default:
        throw new TypeError(`Invalid diff operation kind: ${kind}`); // should be unreachable
    }
  }

  return `\n${message}`;
}

function printMyersDiff(diff: Diff[], _simple = false) {
  let message = "";
  let skipped = false;
  let nopCount = 0;

  for (let diffIdx = diff.length - 1; diffIdx >= 0; diffIdx--) {
    const { kind, value } = diff[diffIdx];
    $assert(
      typeof value !== "number",
      "printMyersDiff is only called for line diffs, which never return numeric char code values.",
    );
    const previousType = diffIdx < diff.length - 1 ? diff[diffIdx + 1].kind : null;
    const typeChanged = previousType && kind !== previousType;

    if (typeChanged && previousType === Operation.Equal) {
      // Avoid grouping if only one line would have been grouped otherwise
      if (nopCount === kNopLinesToCollapse + 1) {
        message += `${colors.white}  ${diff[diffIdx + 1].value}\n`;
      } else if (nopCount === kNopLinesToCollapse + 2) {
        message += `${colors.white}  ${diff[diffIdx + 2].value}\n`;
        message += `${colors.white}  ${diff[diffIdx + 1].value}\n`;
      }
      if (nopCount >= kNopLinesToCollapse + 3) {
        message += `${colors.blue}...${colors.white}\n`;
        message += `${colors.white}  ${diff[diffIdx + 1].value}\n`;
        skipped = true;
      }
      nopCount = 0;
    }

    switch (kind) {
      case Operation.Insert:
        message += `${colors.green}+${colors.white} ${value}\n`;
        break;
      case Operation.Delete:
        message += `${colors.red}-${colors.white} ${value}\n`;
        break;
      case Operation.Equal:
        if (nopCount < kNopLinesToCollapse) {
          message += `${colors.white}  ${value}\n`;
        }
        nopCount++;
        break;
      default:
        throw new TypeError(`Invalid diff operation kind: ${kind}`); // should be unreachable
    }
  }

  message = message.trimEnd();

  return { message: `\n${message}`, skipped };
}

export default { myersDiff, printMyersDiff, printSimpleMyersDiff };
