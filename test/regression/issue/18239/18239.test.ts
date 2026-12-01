import { expect, test } from "bun:test";
import { bunEnv, bunExe, isWindows } from "harness";
import { join } from "path";

// https://github.com/oven-sh/bun/issues/18239
test.skipIf(isWindows)("TTY stdin buffering should work correctly", async () => {
  const fixturePath = join(import.meta.dir, "18239.fixture.ts");

  const proc = Bun.spawn({
    cmd: [bunExe(), fixturePath],
    env: {
      ...bunEnv,
      BUN_DEBUG_QUIET_LOGS: "1",
    },
    stdin: "pipe",
    stderr: "pipe",
    stdout: "pipe",
  });

  const reader = proc.stdout.getReader();
  const decoder = new TextDecoder();
  let stdout = "";

  // Wait until the fixture is actively listening on stdin to avoid startup race
  while (!stdout.includes("Listening for chunks from stdin...")) {
    const { value, done } = await reader.read();
    if (done) break;
    stdout += decoder.decode(value, { stream: true });
  }

  for (let i = 1; i <= 3; i++) {
    proc.stdin.write(`Line ${i} - ${new Date().toISOString()}\n`);
    await proc.stdin.flush();
    while (!stdout.includes(`Chunk #${i}:`)) {
      const { value, done } = await reader.read();
      if (done) break;
      stdout += decoder.decode(value, { stream: true });
    }
  }
  await proc.stdin.end();

  while (true) {
    const { value, done } = await reader.read();
    if (done) break;
    stdout += decoder.decode(value, { stream: true });
  }
  stdout += decoder.decode();

  const stderr = await new Response(proc.stderr).text();
  const exitCode = await proc.exited;

  // Should have received exactly 3 chunks
  expect(stdout).toContain("Received 3 chunks, exiting...");

  // Should not have the error message
  expect(stderr).not.toContain("Exited without receiving 3 chunks");

  // Should contain chunk messages with timestamps
  expect(stdout).toMatch(/\[.*\] Chunk #1:/);
  expect(stdout).toMatch(/\[.*\] Chunk #2:/);
  expect(stdout).toMatch(/\[.*\] Chunk #3:/);

  expect(exitCode).toBe(0);
});
