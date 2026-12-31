import { expect } from "bun:test";
import { failingModuleCases } from "./failing-module-mock-cases";
import { each } from "./everyday-mocks-of-several-steps";

const knownDifferences: [cases: RegExp, what: string][] = [];

export function testFailingModuleMocks(part: number, parts: number) {
  each(failingModuleCases(), part, parts, (name, plain, compiled) => {
    const [, what] = knownDifferences.find(([names]) => names.test(name)) ?? [];
    if (what !== undefined)
      expect(
        { ...compiled, didNotRunAgain: 0 },
        `GOOD NEWS: the two runs agree now. Take this case out of knownDifferences in test/aot/harness/failing-module-mocks.ts, with the change that fixed it. Its line: "${what}"`,
      ).not.toEqual(plain);
    else expect({ ...compiled, didNotRunAgain: 0 }).toEqual(plain);
  });
}
