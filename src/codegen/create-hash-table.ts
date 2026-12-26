import { spawn } from "bun";
import path from "path";
import { writeIfNotChanged } from "./helpers";

const [secret0, secret1, secret2] = [0x2d358dccaa6c78a5n, 0x8bb84b93962eacc9n, 0x4b33a62ed433d4a3n];

function mix(a: bigint, b: bigint): bigint {
  const product = a * b;
  return BigInt.asUintN(64, product) ^ (product >> 64n);
}

/** `Bun.hash.rapidhash`, which node does not have. */
function rapidhash(bytes: Buffer): bigint {
  const { length } = bytes;
  const u8 = (at: number) => BigInt(bytes.readUInt8(at));
  const u32 = (at: number) => BigInt(bytes.readUInt32LE(at));
  const u64 = (at: number) => bytes.readBigUInt64LE(at);

  let state = mix(secret0, secret1) ^ BigInt(length);
  let a = 0n;
  let b = 0n;
  if (length > 16) {
    let at = 0;
    if (length > 48) {
      let [x, y, z] = [state, state, state];
      for (; length - at >= 48; at += 48) {
        x = mix(u64(at) ^ secret0, u64(at + 8) ^ x);
        y = mix(u64(at + 16) ^ secret1, u64(at + 24) ^ y);
        z = mix(u64(at + 32) ^ secret2, u64(at + 40) ^ z);
      }
      state = x ^ y ^ z;
    }
    if (length - at > 16) state = mix(u64(at) ^ secret2, u64(at + 8) ^ state ^ secret1);
    if (length - at > 32) state = mix(u64(at + 16) ^ secret2, u64(at + 24) ^ state);
    a = u64(length - 16);
    b = u64(length - 8);
  } else if (length >= 4) {
    const step = (length & 24) >> (length >> 3);
    a = (u32(0) << 32n) | u32(length - 4);
    b = (u32(step) << 32n) | u32(length - 4 - step);
  } else if (length > 0) {
    a = (u8(0) << 56n) | (u8(length >> 1) << 32n) | u8(length - 1);
  }
  const product = (a ^ secret1) * (b ^ state);
  return mix(BigInt.asUintN(64, product) ^ secret0 ^ BigInt(length), (product >> 64n) ^ secret1);
}

/** The hash that the engine has for the same string (wtf/text/RapidHash.h), where 0 is no hash. */
export function hashOf(key: string): number {
  return Number(BigInt.asUintN(24, rapidhash(Buffer.from(key)))) || 0x800000;
}

/** The `index` and the `indexMask` of a `HashTable`. */
export function indexOfTable(keys: readonly string[]) {
  let buckets = 1;
  while (buckets < keys.length * 2) buckets *= 2;
  const index = Array.from({ length: buckets }, () => ({ value: -1, next: -1 }));
  keys.forEach((key, value) => {
    let entry = index[hashOf(key) & (buckets - 1)]!;
    while (entry.next !== -1) entry = index[entry.next]!;
    if (entry.value === -1) entry.value = value;
    else entry.next = index.push({ value, next: -1 }) - 1;
  });
  return { index, mask: buckets - 1 };
}

if (import.meta.main) {
  const input = process.argv[2];
  const output = process.argv[3];

  const platform = process.env.TARGET_PLATFORM ?? process.platform;

  const create_hash_table = path.join(import.meta.dir, "./create_hash_table");

  const input_text = await Bun.file(input).text();
  const to_preprocess = [...input_text.matchAll(/@begin\s+.+?@end/gs)].map(m => m[0]).join("\n");

  const os = platform === "win32" ? "WINDOWS" : platform.toUpperCase();
  const other_oses = ["WINDOWS", "DARWIN", "LINUX"].filter(x => x !== os);
  const to_remove = new RegExp(`#if\\s+(!OS\\(${os}\\)|OS\\((${other_oses.join("|")})\\))\\n.*?#endif`, "gs");

  const input_preprocessed = to_preprocess.replace(to_remove, "");

  console.log("Generating " + output + " from " + input);
  const proc = spawn({
    cmd: ["perl", create_hash_table, "-"],
    stdin: "pipe",
    stdout: "pipe",
    stderr: "inherit",
  });
  proc.stdin.write(input_preprocessed);
  proc.stdin.end();
  await proc.exited;
  if (proc.exitCode !== 0) {
    console.log(
      "Failed to generate " +
        output +
        ", create_hash_table exited with " +
        (proc.exitCode || "") +
        (proc.signalCode || ""),
    );
    process.exit(1);
  }
  let str = await new Response(proc.stdout).text();
  str = str.replaceAll(/^\/\/.*$/gm, "");
  str = str.replaceAll(/^#include.*$/gm, "");
  str = str.replaceAll(`namespace JSC {`, "");
  str = str.replaceAll(`} // namespace JSC`, "");
  str = str.replaceAll(/NativeFunctionType,\s([a-zA-Z0-99_]+)/gm, "NativeFunctionType, &$1");
  str = str.replaceAll("&Generated::", "Generated::");
  str = "#pragma once" + "\n" + "// File generated via `create-hash-table.ts`\n" + str.trim() + "\n";

  writeIfNotChanged(output, str);
}
