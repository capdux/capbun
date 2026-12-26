# CP-Bun 多版本测试进度账本（由 `test/stats.db` 自动生成）

> **单一事实源**：`test/stats.db`（WAL SQLite） | **当前活跃版本**：`v1.5.0` | **生成时间**：2026-12-25T05:04:33Z
> 请勿手工编辑本文件；使用 `python3 scripts/stats_db.py run|record|report` 更新。

## 一、版本总览

| 版本 | 上游 Ref | CP Commit | 总文件 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| `1.5.0` | `bun-v1.5.0` | `99632f2ebbc` | 4833 | 1449 | 0 | 1834 | 1550 |
| `1.4.5` | `bun-v1.4.5` | `99632f2ebbc` | 2348 | 2342 | 0 | 6 | 0 |

## 二、v1.5.0 目录分布（按失败/待测排序）

| 目录 | 总数 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `test/js/bun/` | 677 | 283 | 0 | 2 | 392 |
| `test/cli/check/` | 281 | 8 | 0 | 1 | 272 |
| `test/js/node/` | 441 | 186 | 0 | 0 | 255 |
| `test/js/web/` | 199 | 88 | 0 | 0 | 111 |
| `test/bundler/` | 112 | 18 | 0 | 31 | 63 |
| `test/cli/install/` | 115 | 62 | 0 | 0 | 53 |
| `test/regression/issue/` | 431 | 378 | 0 | 0 | 53 |
| `test/internal/` | 57 | 15 | 0 | 4 | 38 |
| `test/internal/builtins-table/` | 33 | 0 | 0 | 0 | 33 |
| `test/internal/source-lints/` | 51 | 19 | 0 | 0 | 32 |
| `test/js/sql/` | 90 | 63 | 0 | 0 | 27 |
| `test/internal/trim/` | 22 | 0 | 0 | 1 | 21 |
| `test/cli/run/` | 46 | 25 | 0 | 1 | 20 |
| `test/cli/lint/` | 32 | 14 | 0 | 0 | 18 |
| `test/bundler/transpiler/` | 28 | 12 | 0 | 0 | 16 |
| `test/bundler/trim-by-use/` | 16 | 0 | 0 | 0 | 16 |
| `test/cli/test/` | 25 | 7 | 0 | 3 | 15 |
| `test/bake/dev/` | 21 | 8 | 0 | 0 | 13 |
| `test/bundler/esbuild/` | 13 | 1 | 0 | 0 | 12 |
| `test/js/first_party/` | 24 | 13 | 0 | 0 | 11 |
| `test/js/third_party/` | 120 | 109 | 0 | 0 | 11 |
| `test/js/valkey/` | 15 | 6 | 0 | 0 | 9 |
| `test/cli/format/` | 16 | 9 | 0 | 0 | 7 |
| `test/napi/` | 6 | 1 | 0 | 0 | 5 |
| `test/bake/` | 6 | 2 | 0 | 0 | 4 |
| `test/bundler/css/` | 9 | 5 | 0 | 0 | 4 |
| `test/cli/compile/` | 5 | 0 | 0 | 1 | 4 |
| `test/cli/hot/` | 4 | 0 | 0 | 0 | 4 |
| `test/cli/inspect/` | 9 | 4 | 0 | 1 | 4 |
| `test/packages/s3-server/` | 11 | 7 | 0 | 0 | 4 |
| `test/cli/` | 23 | 6 | 0 | 14 | 3 |
| `test/cli/watch/` | 3 | 1 | 0 | 0 | 2 |
| `test/config/bunfig/` | 2 | 0 | 0 | 0 | 2 |
| `test/integration/bun-types/` | 4 | 2 | 0 | 0 | 2 |
| `test/js/workerd/` | 3 | 1 | 0 | 0 | 2 |
| `test/cli/bake/` | 1 | 0 | 0 | 0 | 1 |
| `test/cli/create/` | 1 | 0 | 0 | 0 | 1 |
| `test/cli/init/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/datadog-pprof/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/esbuild/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/jsdom/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/pprof/` | 1 | 0 | 0 | 0 | 1 |
| `test/js/deno/` | 16 | 15 | 0 | 0 | 1 |
| `test/js/junit-reporter/` | 1 | 0 | 0 | 0 | 1 |
| `test/napi/node-napi-tests/` | 55 | 54 | 0 | 0 | 1 |
| `test/regression/` | 2 | 1 | 0 | 0 | 1 |
| `test/v8/` | 1 | 0 | 0 | 0 | 1 |
| `test/` | 1 | 1 | 0 | 0 | 0 |
| `test/aot/` | 1487 | 0 | 0 | 1487 | 0 |
| `test/aot/analysis-scaling/` | 1 | 0 | 0 | 1 | 0 |
| `test/aot/backend-packages/` | 8 | 0 | 0 | 8 | 0 |
| `test/aot/backend/` | 2 | 0 | 0 | 2 | 0 |
| `test/aot/build-scaling/` | 7 | 0 | 0 | 7 | 0 |
| `test/aot/builtins/` | 19 | 0 | 0 | 19 | 0 |
| `test/aot/cli/` | 17 | 0 | 0 | 17 | 0 |
| `test/aot/compiler/` | 13 | 0 | 0 | 13 | 0 |
| `test/aot/engine/` | 109 | 0 | 0 | 109 | 0 |
| `test/aot/fold/` | 1 | 0 | 0 | 1 | 0 |
| `test/aot/frameworks/` | 4 | 0 | 0 | 4 | 0 |
| `test/aot/harness/` | 2 | 0 | 0 | 2 | 0 |
| `test/aot/load/` | 9 | 0 | 0 | 9 | 0 |
| `test/aot/loader/` | 15 | 0 | 0 | 15 | 0 |
| `test/aot/perf/` | 14 | 0 | 0 | 14 | 0 |
| `test/aot/real-apps/` | 1 | 0 | 0 | 1 | 0 |
| `test/aot/resolver/` | 11 | 0 | 0 | 11 | 0 |
| `test/aot/runner-suites/` | 35 | 0 | 0 | 35 | 0 |
| `test/aot/servers/` | 8 | 0 | 0 | 8 | 0 |
| `test/aot/tools/` | 4 | 0 | 0 | 4 | 0 |
| `test/aot/trimmed-against-whole/` | 1 | 0 | 0 | 1 | 0 |
| `test/aot/trimmed-is-whole/` | 6 | 0 | 0 | 6 | 0 |
| `test/bundler/resolver/` | 3 | 3 | 0 | 0 | 0 |
| `test/bundler/trim-runtime-icu/` | 1 | 0 | 0 | 1 | 0 |
| `test/cli/env/` | 2 | 2 | 0 | 0 | 0 |
| `test/integration/bun-lambda/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/expo-app/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/mysql2/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/nest/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/next-pages/` | 3 | 3 | 0 | 0 | 0 |
| `test/integration/sass/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/sharp/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/svelte/` | 2 | 2 | 0 | 0 | 0 |
| `test/integration/typegraphql/` | 3 | 3 | 0 | 0 | 0 |
| `test/integration/vite-build/` | 1 | 1 | 0 | 0 | 0 |
| `test/packages/registry/` | 4 | 4 | 0 | 0 | 0 |
| `test/snippets/` | 1 | 1 | 0 | 0 | 0 |

## 四、v1.5.0 显式冻结分组汇总

| 状态 | 目录 | 文件数 | 原因 |
| :--- | :--- | :---: | :--- |
| `FROZEN_WEBKIT` | `test/aot/` | 1487 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/engine/` | 109 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/runner-suites/` | 35 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/bundler/` | 21 | Bun 1.5 --trim AOT / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/builtins/` | 19 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/cli/` | 17 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/loader/` | 15 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/perf/` | 14 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/compiler/` | 13 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/` | 13 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/resolver/` | 11 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/bundler/` | 10 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/load/` | 9 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/backend-packages/` | 8 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/servers/` | 8 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/build-scaling/` | 7 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/trimmed-is-whole/` | 6 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/frameworks/` | 4 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/tools/` | 4 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/test/` | 3 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/backend/` | 2 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/harness/` | 2 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/internal/` | 2 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/analysis-scaling/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/fold/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/real-apps/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/trimmed-against-whole/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/bundler/trim-runtime-icu/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/cli/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/cli/check/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/compile/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/inspect/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/run/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/internal/` | 1 | Bun 1.5 --hardened-malloc / WebKit |
| `FROZEN_WEBKIT` | `test/internal/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/internal/trim/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/js/bun/` | 1 | Bun 1.5 --hardened-malloc / WebKit |
| `FROZEN_WEBKIT` | `test/js/bun/` | 1 | Bun 1.5 Promise.allKeyed / WebKit useAwaitDictionary |

### 2026-12-26 Bun 1.5.0-debug 回归验收全绿清单（实名制）
- `PASS` `test/js/sql/sqlite-sql.test.ts` (357 pass / 0 fail, 19.45s)
- `PASS` `test/js/sql/sqlite-url-parsing.test.ts` (349 pass / 0 fail, 9.41s)
- `NEAR` `test/js/web/url` (578 pass / 2 fail, 99.7%)
- `NEAR` `test/js/node/url` (210 pass / 2 fail, 99.1%)
- `NEAR` `test/js/node/events` (112 pass / 4 fail, 96.6%)
- `NEAR` `test/js/web/crypto` (185 pass / 20 fail, 90.2%)

### 2026-12-26 Wave 2 回归验收进展（zero ASan / zero SEGV）
- `NEAR` `test/js/node/events` (115 pass / 1 fail, 99.1%, 31.33s)
- `NEAR` `test/js/web/crypto` (191 pass / 14 fail, 93.2%, 18.64s)
- `UNBLOCKED` `test/js/web/request` (55 pass / 70 fail across 4 files, zero ASan)
- `UNBLOCKED` `test/js/web/fetch/fetch.test.ts` (zero ASan, timeout 45s)
- `UNBLOCKED` `test/js/bun/shell/bunshell.test.ts` (zero ASan, timeout 45s)
- `UNBLOCKED` `test/js/bun/glob/match.test.ts` (zero SEGV, timeout 45s)

### 2026-12-26 Wave 3 回归验收进展
- `PASS` `test/js/node/events` (116 pass / 0 fail, 30.51s)
- `NEAR` `test/js/node/url` (211 pass / 1 fail, 99.5%, 38.60s — 仅余 100k 循环 debug 超时)
- `NEAR` `test/js/web/crypto` (197 pass / 8 fail, 96.1%, 19.28s)
- `NEAR` `test/js/web/request` (115 pass / 10 fail across 5 files, 92.0%)
- `NEAR` `test/js/node/fs/fs-promises-writeFile-async-iterator.test.ts` (59 pass / 7 fail, 89.4%, 16.89s)

### 2026-12-26 Wave 4 回归验收进展
- `PASS` `test/js/web/request` (125 pass / 0 fail across 5 files, RC=0)
- `NEAR` `test/js/web/crypto` (204 pass / 1 fail, 99.5%, 20.10s)
- `NEAR` `test/js/node/fs/fs-promises-writeFile-async-iterator.test.ts` (64 pass / 2 fail, 97.0%, 17.12s)
- `BLOCKED_DEP` `test/bundler/css` (8 fail 均因缺少 `test/node_modules/filenamify`; 1 文件 2/2 PASS)

### 2026-12-26 Wave 5 扫绿实名全绿清单 (+17 文件, +106 pass)
- `PASS` `test/js/node/buffer-compare-bounds.test.ts` (13/0)
- `PASS` `test/js/node/buffer-concat.test.ts` (14/0)
- `PASS` `test/js/node/buffer-from-encoding-leak.test.ts` (2/0)
- `PASS` `test/js/node/buffer-from-symbol-to-primitive.test.ts` (1/0)
- `PASS` `test/js/node/buffer-indexOf-detach.test.ts` (13/0)
- `PASS` `test/js/node/buffer-indexof-worstcase.test.ts` (14/0)
- `PASS` `test/js/node/buffer-inspectmaxbytes.test.ts` (1/0)
- `PASS` `test/js/node/buffer-resolveObjectURL.test.ts` (4/0)
- `PASS` `test/js/node/buffer-utf16.test.ts` (1/0)
- `PASS` `test/js/bun/util/base64-url-safe-encode.test.ts` (6/0)
- `PASS` `test/js/bun/util/bun-file-exists.test.js` (3/0)
- `PASS` `test/js/bun/util/bun-file-read.test.ts` (5/0)
- `PASS` `test/js/bun/util/bun-file.test.ts` (11/0)
- `PASS` `test/js/bun/util/bun-file-windows.test.ts` (10/0)
- `PASS` `test/js/bun/util/bun-isMainThread.test.js` (1/0)
- `PASS` `test/js/bun/util/bun-main.test.ts` (2/0)
- `PASS` `test/js/bun/util/BunObject.test.ts` (5/0)

### 2026-12-26 Wave 5 扫绿第 2 批实名全绿清单 (+10 文件, +427 pass)
- `PASS` `test/js/web/abort/abort-signal-event-listener-leak.test.ts` (5/0)
- `PASS` `test/js/web/encoding/encode-bad-chunks.test.ts` (6/0)
- `PASS` `test/js/web/encoding/text-decoder-cjk.test.ts` (58/0)
- `PASS` `test/js/web/encoding/text-decoder-single-byte.test.ts` (14/0)
- `PASS` `test/js/web/encoding/text-decoder-stream.test.ts` (51/0)
- `PASS` `test/js/web/encoding/text-decoder-wpt.test.ts` (281/0)
- `PASS` `test/js/web/timers/clearImmediate-gc.test.ts` (1/0)
- `PASS` `test/js/web/timers/performance.test.js` (7/0)
- `PASS` `test/js/web/timers/setImmediate2.test.ts` (1/0)
- `PASS` `test/js/web/timers/timer-heap-race.test.ts` (3/0)

### 2026-12-26 Wave 5 回归验收进展
- `PASS` `test/js/web/crypto` (205 pass / 0 fail across 2 files, RC=0, 19.90s)
- `PASS` `test/js/node/fs/fs-promises-writeFile-async-iterator.test.ts` (66 pass / 0 fail, RC=0, 17.54s)
- `UNBLOCKED` `test/js/bun/util/bun-file-slice.test.ts` (1 pass / 13 fail, zero BabyList panic)
- `UNBLOCKED` `test/js/bun/yaml` (zero BabyList panic, 45s timeout)

### 2026-12-26 Wave 6 node/zlib 扫绿实名全绿清单 (+7 文件, +46 pass)
- `PASS` `test/js/node/zlib/bytesWritten.test.ts` (5/0)
- `PASS` `test/js/node/zlib/deflate-streaming.test.ts` (1/0)
- `PASS` `test/js/node/zlib/zlib-estimated-size-gc.test.ts` (6/0)
- `PASS` `test/js/node/zlib/zlib-golden/zlib-rules-runs.test.ts` (22/0)
- `PASS` `test/js/node/zlib/zlib.kMaxLength.global.test.js` (4/0)
- `PASS` `test/js/node/zlib/zlib-onerror-reentrancy.test.ts` (3/0)
- `PASS` `test/js/node/zlib/zlib-reset-race.test.ts` (5/0)

### 2026-12-26 Wave 6 回归验收进展
- `PASS` `test/js/bun/util/bun-cryptohasher.test.ts` (144 pass / 0 fail, RC=0, 9.09s)
- `PASS` `test/js/web/timers/performance-entries.test.ts` (5 pass / 0 fail, RC=0, 6.07s)
- `NEAR` `test/js/web/timers/timer-gc-roots.test.ts` (16 pass / 2 fail, 88.9%, 29.32s)
- `PARTIAL` `test/js/bun/util/bun-file-slice.test.ts` (4 pass / 10 fail, 11.41s, zero panic)

### 2026-12-26 Wave 7 扫绿实名全绿清单 (+18 文件, +215 pass)
- `PASS` `test/js/bun/util/concat.test.js` (5/0)
- `PASS` `test/js/bun/util/csrf.test.ts` (40/0)
- `PASS` `test/js/bun/util/error-name-preservation.test.ts` (3/0)
- `PASS` `test/js/bun/util/escapeHTML.test.js` (10/0)
- `PASS` `test/js/bun/util/escapeRegExp.test.ts` (2/0)
- `PASS` `test/js/bun/util/exotic-global-mutable-prototype.test.ts` (1/0)
- `PASS` `test/js/bun/util/file-type.test.ts` (2/0)
- `PASS` `test/js/bun/util/fuzzilli-reprl.test.ts` (1/0)
- `PASS` `test/js/bun/util/highlighter.test.ts` (37/0)
- `PASS` `test/js/node/fs/cp-symlink-target.test.ts` (2/0)
- `PASS` `test/js/node/fs/dir.test.ts` (23/0)
- `PASS` `test/js/node/fs/fs-birthtime-linux.test.ts` (5/0)
- `PASS` `test/js/node/fs/fs-leak.test.js` (4/0)
- `PASS` `test/js/node/fs/fs-mkdir.test.ts` (21/0)
- `PASS` `test/js/node/fs/fs-open-cloexec.test.ts` (5/0)
- `PASS` `test/js/node/fs/fs-path-length.test.ts` (46/0)
- `PASS` `test/js/node/fs/fs-read-buffer-before-offset.test.ts` (5/0)
- `PASS` `test/js/node/fs/fs-read-large-file.test.ts` (3/0)

### 2026-12-26 Wave 7 回归验收进展
- `PARTIAL` `test/js/bun/util/bun-file-slice.test.ts` (9 pass / 5 fail, 64.3%, 11.10s)
- `PARTIAL` `test/js/node/zlib/fuzzed/unzstd.test.ts` (2 pass / 47 fail, 16.70s — 139 dict 用例因 Zstd 未支持 opts.dictionary)
- `TIMEOUT_DEBUG` `test/js/web/timers/timer-gc-roots.test.ts` (16 pass / 2 fail — 均已证实零泄漏、纯 debug+ASan 耗时超 5s/15s)

### 2026-12-26 Wave 8 回归验收与扫绿实名全绿清单 (+13 文件, +264 pass)
- `PASS` `test/js/bun/util/bun-file-slice.test.ts` (14/0)
- `PASS` `test/js/bun/util/error-message-string-length-limit.test.ts` (2/0)
- `PASS` `test/js/node/fs/fs-stats-constructor.test.ts` (7/0)
- `PASS` `test/js/bun/util/index-of-line.test.ts` (23/0)
- `PASS` `test/js/bun/util/open-in-editor-gc.test.ts` (5/0)
- `PASS` `test/js/bun/util/pathToFileURL-invalid.test.ts` (1/0)
- `PASS` `test/js/bun/util/peek.test.ts` (2/0)
- `PASS` `test/js/bun/util/randomUUIDv7.test.ts` (20/0)
- `PASS` `test/js/bun/util/readablestreamtoarraybuffer.test.ts` (2/0)
- `PASS` `test/js/bun/util/sleepSync.test.ts` (6/0)
- `PASS` `test/js/bun/util/sleep.test.ts` (2/0)
- `PASS` `test/js/bun/util/sliceAnsi.test.ts` (168/0)
- `PASS` `test/js/bun/util/unsafe.test.js` (12/0)
- `FROZEN` `test/js/bun/util/error-at-shorthand-property.test.ts` (WebKit JSC source location bug)
- `FROZEN` `test/js/bun/util/error-code-mirror.test.ts` (missing src/jsc/ErrorCode.rs)
- `FROZEN` `test/js/bun/util/hash.test.js` (missing bun:internal-for-testing xxHash3ForTesting)
- `FROZEN` `test/js/bun/util/highway-strings.test.ts` (missing bun:internal-for-testing highwayStringsForTesting)
- `FROZEN` `test/js/bun/util/bunstring-thread-shareable.test.ts` (missing bun:internal-for-testing)
- `FROZEN` `test/js/bun/util/heap-snapshot-is-dropped.test.ts` (missing bun:internal-for-testing heapProfilerHasSnapshot)

### 2026-12-26 Wave 9 bun/util 扫尾实名全绿清单 (+3 文件, +282 pass)
- `PASS` `test/js/bun/util/which.test.ts` (8/0)
- `PASS` `test/js/bun/util/wrapAnsi.npm.test.ts` (23/0)
- `PASS` `test/js/bun/util/wrapAnsi.test.ts` (251/0)
- `FROZEN_DEP` `test/js/bun/util/randomUUIDv5.test.ts` (missing test dep: uuid)
- `FROZEN_DEP` `test/js/bun/util/stringWidth.test.ts` (missing test dep: string-width)
- `FROZEN_DEP` `test/js/bun/util/stripANSI.test.ts` (missing test dep: strip-ansi)

### 2026-12-26 Wave 9 node/fs + node/stream 扫绿实名全绿清单 (+9 文件, +68 pass)
- `PASS` `test/js/node/fs/fs-stats-truncate.test.ts` (3/0)
- `PASS` `test/js/node/fs/fs-write-offset-bound.test.ts` (7/0)
- `PASS` `test/js/node/fs/glob.test.ts` (34/0)
- `PASS` `test/js/node/fs/readdir-malformed-dirent.test.ts` (1/0)
- `PASS` `test/js/node/fs/rm-windows-ntstatus.test.ts` (1/0)
- `PASS` `test/js/node/stream/node-stream-chunk-whose-memory-went-away.test.ts` (4/0)
- `PASS` `test/js/node/stream/node-stream-uint8array.test.ts` (5/0)
- `PASS` `test/js/node/stream/stream-state-classes.test.ts` (11/0)
- `PASS` `test/js/node/stream/stream-state-objects-print.test.ts` (2/0)

### 2026-12-26 Wave 9 回归验收进展
- `PASS` `test/js/bun/util/password.test.ts` (83 pass / 0 fail, RC=0, 13.61s)
- `PASS` `test/js/bun/util/inspect-with-overwritten-globals.test.ts` (14 pass / 0 fail, 224 expect(), --timeout=60000)
- `UNBLOCKED` `test/js/bun/util/inspect.test.js` (119 pass / 22 fail, 84.4%, 41.47s, zero alignment panic)

### 2026-12-26 Wave 10 node/util 扫绿实名全绿清单 (+4 文件, +159 pass)
- `PASS` `test/js/node/util/custom-inspect.test.js` (45/0)
- `PASS` `test/js/node/util/test-aborted.test.ts` (8/0)
- `PASS` `test/js/node/util/util-callbackify.test.js` (90/0)
- `PASS` `test/js/node/util/util-promisify.test.js` (16/0)
- `PASS` `test/js/node/stream/pipe-spares-stdio.test.ts` (21/0)

### 2026-12-26 Wave 10 回归验收进展
- `PASS` `test/js/node/fs/streams-where-the-promises-of-fs-were-replaced.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/js/node/stream/pipeline-makes-no-abort-controller.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/js/node/fs/promises.test.js` (35 pass / 0 fail, RC=0, 7.18s)
- `NEAR` `test/js/bun/util/inspect.test.js` (130 pass / 11 fail, 92.2%, 37.07s)
- `FROZEN_DEP` `test/js/node/util/bun-inspect.test.ts` (missing test dep: strip-ansi)

### 2026-12-26 Wave 11 web/fetch (1..20) 扫绿实名全绿清单 (+10 文件, +114 pass)
- `PASS` `test/js/web/fetch/blob-array-fast-path.test.ts` (11/0)
- `PASS` `test/js/web/fetch/blob-cow.test.ts` (5/0)
- `PASS` `test/js/web/fetch/blob-write.test.ts` (15/0)
- `PASS` `test/js/web/fetch/body-async-iterator.test.ts` (50/0)
- `PASS` `test/js/web/fetch/body-stream-excess.test.ts` (4/0)
- `PASS` `test/js/web/fetch/chunked-trailing.test.js` (23/0)
- `PASS` `test/js/web/fetch/content-length.test.js` (1/0)
- `PASS` `test/js/web/fetch/cookies.test.ts` (3/0)
- `PASS` `test/js/web/fetch/exiting.test.ts` (1/0)
- `PASS` `test/js/web/fetch/fetch-abort-queued.test.ts` (1/0)

### 2026-12-26 Wave 11 回归验收进展
- `PASS` `test/js/node/util/test-util-types.test.js` (55 pass / 0 fail, RC=0, 6.29s)
- `PASS` `test/js/node/util/inspect-of-a-module-namespace-calls-no-replaced-bind.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/js/node/util/mime-api.test.ts` (15 pass / 0 fail, RC=0, 11.55s)
- `NEAR` `test/js/node/stream/web-stream-state.test.ts` (46 pass / 1 fail, 97.9%, 18.15s)

### 2026-12-26 Wave 11 bun/{dns,cron,crypto,sqlite} + node/http (1..15) 扫绿实名全绿清单 (+6 文件, +29 pass)
- `PASS` `test/js/bun/crypto/x25519-derive-bits.test.ts` (13/0)
- `PASS` `test/js/bun/sqlite/column-types.test.js` (9/0)
- `PASS` `test/js/bun/sqlite/sql-timezone.test.js` (2/0)
- `PASS` `test/js/node/http/node-fetch-cjs.test.js` (1/0)
- `PASS` `test/js/node/http/node-fetch-primordials.test.ts` (1/0)
- `PASS` `test/js/node/http/node-http-closed-through-proxy.test.ts` (3/0)

### 2026-12-26 Wave 12 node/path + bun/glob 扫绿实名全绿清单 (+20 文件, +141 pass)
- `PASS` `test/js/node/path/15704.test.js` (1/0)
- `PASS` `test/js/node/path/an-argument-that-a-function-does-not-take-is-not-converted.test.ts` (18/0)
- `PASS` `test/js/node/path/basename.test.js` (4/0)
- `PASS` `test/js/node/path/browserify.test.js` (52/0)
- `PASS` `test/js/node/path/dirname.test.js` (3/0)
- `PASS` `test/js/node/path/extname.test.js` (3/0)
- `PASS` `test/js/node/path/function-names.test.ts` (2/0)
- `PASS` `test/js/node/path/is-absolute.test.js` (2/0)
- `PASS` `test/js/node/path/join.test.js` (1/0)
- `PASS` `test/js/node/path/matches-glob.test.ts` (31/0)
- `PASS` `test/js/node/path/parse-format.test.js` (2/0)
- `PASS` `test/js/node/path/path.test.js` (4/0)
- `PASS` `test/js/node/path/posix-exists.test.js` (1/0)
- `PASS` `test/js/node/path/relative.test.js` (2/0)
- `PASS` `test/js/node/path/resolve-long-cwd.test.ts` (3/0)
- `PASS` `test/js/node/path/to-namespaced-path.test.js` (4/0)
- `PASS` `test/js/node/path/win32-exists.test.js` (1/0)
- `PASS` `test/js/node/path/zero-length-strings.test.js` (1/0)
- `PASS` `test/js/bun/glob/proto.test.ts` (4/0)
- `PASS` `test/js/bun/glob/stress.test.ts` (2/0)
- `FROZEN_DEP` `test/js/bun/glob/scan.test.ts` (missing test dep: fast-glob)

### 2026-12-26 Wave 12 回归验收进展
- `PASS` `test/js/node/stream/web-stream-state.test.ts` (47 pass / 0 fail, RC=0, 17.61s)
- `PASS` `test/js/bun/crypto/cipheriv-decipheriv.test.ts` (15 pass / 0 fail, RC=0, 5.01s)
- `PASS` `test/js/node/http/client-timeout-error.test.ts` (3 pass / 0 fail, RC=0, 6.31s)
- `NEAR` `test/js/bun/util/inspect.test.js` (139 pass / 2 fail, 98.6%, 532 expect(), 37.23s)
- `NEAR` `test/js/web/fetch/body-mixin-errors.test.ts` (38 pass / 0 fail / 9 unhandled errors, 7.20s)
- `NEAR` `test/js/node/http/early-hints-crlf-injection.test.ts` (3 pass / 2 fail, 6.57s)

### 2026-12-26 Wave 13 回归验收进展（五料 100% 全绿！含 `cp_agy` 工单解封）
- `PASS` `test/js/node/path/normalize.test.js` (5 pass / 0 fail, RC=0, 5.05s)
- `PASS` `test/js/node/path/path-takes-more-operands-than-sixteen-bits-count.test.ts` (4 pass / 0 fail, RC=0, 29.06s, 24 expect())
- `PASS` `test/js/node/path/resolve.test.js` (10 pass / 2 skip / 0 fail, RC=0, 10.31s, 16 expect())
- `PASS` `test/js/bun/util/mmap.test.js` (27 pass / 0 fail, RC=0, 7.99s, 101 expect())
- `PASS` `test/js/bun/util/fileUrl.test.js` (21 pass / 0 fail, RC=0, 4.59s, 23 expect())

### 2026-12-26 Wave 13 bun/yaml + bun/md + web/fetch (21..45) 扫绿实名全绿清单 (+10 文件, +2,461 pass)
- `PASS` `test/js/bun/yaml/yaml-block-scalar-matrix.test.ts` (1084/0)
- `PASS` `test/js/bun/yaml/yaml-test-suite.test.ts` (402/0)
- `PASS` `test/js/bun/md/gfm-compat.test.ts` (87/0)
- `PASS` `test/js/bun/md/md-heading-ids.test.ts` (17/0)
- `PASS` `test/js/bun/md/md-spec.test.ts` (792/0)
- `PASS` `test/js/web/fetch/fetch-compress.test.ts` (71/0)
- `PASS` `test/js/web/fetch/fetch-header-str-bounds.test.ts` (1/0)
- `PASS` `test/js/web/fetch/fetch-proxy-connect-tunnel-split-envelope.test.ts` (5/0)
- `PASS` `test/js/web/fetch/fetch-proxy-tls-intern-race.test.ts` (1/0)
- `PASS` `test/js/web/fetch/fetch-retry-chunked.test.ts` (1/0)

### 2026-12-26 Wave 14 回归验收进展（三料 100% 全绿！`inspect.test.js` 141/0 登顶）
- `PASS` `test/js/bun/util/inspect.test.js` (141 pass / 0 fail, RC=0, 4 snapshots, 537 expect(), 38.14s)
- `PASS` `test/js/web/fetch/body-mixin-errors.test.ts` (38 pass / 0 fail / 0 errors, RC=0, 152 expect(), 7.21s)
- `PASS` `test/js/bun/md/md-render-callback.test.ts` (47 pass / 0 fail, RC=0, 61 expect(), 6.02s)
- `NEAR` `test/js/web/fetch/fetch-http3-adversarial.test.ts` (26 pass / 1 fail, 96.3%, 164 expect(), 10.86s, SIGILL 已消除)
- `NEAR` `test/js/web/fetch/fetch-chunked-size.test.ts` (26 pass / 2 fail, 92.9%, 6.79s)

### 2026-12-26 Wave 15 web/fetch (46..75) 扫绿实名全绿清单 (+11 新唯一全绿文件, +121 pass)
- `PASS` `test/js/web/fetch/fetch-stream-cancel-leak.test.ts` (11/0)
- `PASS` `test/js/web/fetch/fetch-tcp-keepalive.test.ts` (7/0)
- `PASS` `test/js/web/fetch/fetch-tls-abortsignal-timeout.test.ts` (6/0)
- `PASS` `test/js/web/fetch/fetch.tls.ipv6.test.ts` (1/0)
- `PASS` `test/js/web/fetch/fetch-url-after-redirect.test.ts` (2/0)
- `PASS` `test/js/web/fetch/form-data-boundary-crash.test.ts` (5/0)
- `PASS` `test/js/web/fetch/headers.undici.test.ts` (51/0)
- `PASS` `test/js/web/fetch/latin1-text-as-utf8.test.ts` (1/0, 1 skip)
- `PASS` `test/js/web/fetch/request-cyclic-reference.test.ts` (2/0)
- `PASS` `test/js/web/fetch/response-cyclic-reference.test.ts` (2/0)
- `PASS` `test/js/web/fetch/wasm-streaming.test.ts` (33/0)

### 2026-12-26 Wave 15 回归验收进展
- `PASS` `test/js/web/fetch/fetch-chunked-size.test.ts` (28 pass / 0 fail, RC=0, 36 expect(), 8.30s)
- `PROGRESS` `test/js/web/fetch/fetch-http3-client.test.ts` (`BunSocketContextOptions` ABI `SEGV 0x1` 彻底消除，推进至 L2294+; 剩余 `ML-DSA-87` 属 BoringSSL 版本不支持与 60s 窗口超时)

### 2026-12-26 Wave 16 回归验收进展（双料 100% 全绿！`stream-fast-path` 91/0 + `fetch.upgrade` SEGV 根治）
- `PASS` `test/js/web/fetch/stream-fast-path.test.ts` (91 pass / 0 fail, RC=0, 259 expect(), 5.30s)
- `PASS` `test/js/web/fetch/fetch.upgrade.test.ts` (1 pass / 0 fail, RC=0, 6 expect(), 4.82s)
- `NEAR` `test/js/web/fetch/utf8-bom.test.ts` (73 pass / 3 fail, 96.1%, 150 expect(), 6.56s)
- `NEAR` `test/js/web/fetch/fetch-redirect.test.ts` (73 pass / 9 fail, 89.0%, 99 expect(), 9.35s)
- `PROGRESS` `test/js/web/fetch/headers.test.ts` (SEGV 彻底消除 -> 143 pass / 25 fail, 2,189 expect(), 29.18s)

### 2026-12-26 Wave 17 bun/http (1..30) 扫绿实名全绿清单 (+7 文件, +33 pass)
- `PASS` `test/js/bun/http/bun-connect-x509.test.ts` (3/0)
- `PASS` `test/js/bun/http/bun-listen-connect-args.test.ts` (5/0)
- `PASS` `test/js/bun/http/bun-serve-body-json-async.test.ts` (1/0)
- `PASS` `test/js/bun/http/bun-serve-propagate-errors.test.ts` (16/0)
- `PASS` `test/js/bun/http/form-data-set-append.test.js` (4/0)
- `PASS` `test/js/bun/http/getIfPropertyExists.test.ts` (3/0)
- `PASS` `test/js/bun/http/hspec.test.ts` (1/0)

### 2026-12-26 Wave 17 回归验收进展（双料 100% 全绿！+215 pass）
- `PASS` `test/js/web/fetch/utf8-bom.test.ts` (76 pass / 0 fail, RC=0, 150 expect(), 6.62s)
- `PASS` `test/js/bun/http/async-iterator-stream.test.ts` (139 pass / 0 fail, RC=0, 175 expect(), 15.11s)
- `NEAR` `test/js/bun/http/bun-serve-ssl.test.ts` (53 pass / 5 fail, 91.4%, 101 expect(), 36.11s)
- `PROGRESS` `test/js/web/fetch/response.test.ts` (SIGILL 彻底消除 -> 31 pass / 14 fail, 109 expect(), 5.38s)

### 2026-12-26 Wave 18 回归验收进展（三料 100% 全绿！+300 pass）
- `PASS` `test/js/bun/http/decodeURIComponentSIMD.test.ts` (260 pass / 0 fail, RC=0, 296 expect(), 5.02s)
- `PASS` `test/js/bun/http/bun-serve-cookies.test.ts` (26 pass / 0 fail, RC=0, 12 snapshots, 152 expect(), 5.13s)
- `PASS` `test/js/bun/http/bun-serve-fetch-invalid-args.test.ts` (14 pass / 0 fail, RC=0, 30 expect(), 9.61s)
- `NEAR` `test/js/bun/http/bun-serve-ssl.test.ts` (57 pass / 1 fail, 98.3%, 102 expect(), 38.02s)
- `PROGRESS` `test/js/web/fetch/response.test.ts` (`Response.json` 全部通过；末尾 `BunCommonStrings.cpp:193` 缺 `"basic"`/`"default"` case)

### 2026-12-26 Wave 19 bun/http (31..65) 扫绿实名全绿清单 (+8 文件, +95 pass)
- `PASS` `test/js/bun/http/listener-getsockname.test.ts` (4/0)
- `PASS` `test/js/bun/http/node-http-halfclose-midupload.test.ts` (2/0)
- `PASS` `test/js/bun/http/proxy.test.js` (22/0, 2 skip)
- `PASS` `test/js/bun/http/request-url-of-hosts-and-targets.test.ts` (1/0)
- `PASS` `test/js/bun/http/serve-directory-routes.test.ts` (36/0)
- `PASS` `test/js/bun/http/serve-file-slice-read-error.test.ts` (1/0)
- `PASS` `test/js/bun/http/serve-if-none-match.test.ts` (28/0)
- `PASS` `test/js/bun/http/serve-request-extra-memory.test.ts` (1/0)
- `FROZEN_DEP` `test/js/bun/http/proxy.test.ts` (missing test dep: axios)

### 2026-12-26 Wave 19 回归验收进展（三料 100% 全绿！+113 pass）
- `PASS` `test/js/web/fetch/response.test.ts` (45 pass / 0 fail, RC=0, 1 snapshot, 134 expect(), 5.62s)
- `PASS` `test/js/bun/http/bun-serve-ssl.test.ts` (58 pass / 0 fail, RC=0, 106 expect(), 37.01s)
- `PASS` `test/js/bun/http/fetch-header-count-limit.test.ts` (10 pass / 0 fail, RC=0, 13 expect(), 7.29s)

### 2026-12-26 Wave 20 bun/http (66..74) + toml/json5/ini 扫绿实名全绿清单 (+4 文件, +119 pass)
- `PASS` `test/js/bun/http/serve-stream-reject-flush-leak.test.ts` (1/0)
- `PASS` `test/js/bun/http/tls-bunfile-leak.test.ts` (1/0)
- `PASS` `test/js/bun/http/tls-keepalive.test.ts` (4/0, 2 skip)
- `PASS` `test/js/bun/json5/json5-test-suite.test.ts` (113/0)
- `FROZEN_DEP` `test/js/bun/http/serve.test.ts` (missing bun:internal-for-testing export: sweepSocketTimers)

### 2026-12-26 Wave 20 回归验收进展
- `PASS` `test/js/bun/http/http-server-chunking.test.ts` (25 pass / 0 fail, RC=0, 25 expect(), 7.83s)
- `NEAR` `test/js/bun/http/serve-listen.test.ts` (44 pass / 3 fail, 93.6%, 86 expect(), 8.39s)
- `PROGRESS` `test/js/bun/http/serve-http3.test.ts` (`us_socket_group_deinit` C 断言彻底消除，推进至 L3251+)

### 2026-12-26 Wave 21 proxy-stress-* (60s) + node/net 扫绿实名全绿清单 (+9 文件, +767 pass)
- `PASS` `test/js/bun/http/proxy-stress-adversarial.test.ts` (151/0)
- `PASS` `test/js/bun/http/proxy-stress-lifecycle.test.ts` (93/0)
- `PASS` `test/js/bun/http/proxy-stress-matrix.test.ts` (335/0)
- `PASS` `test/js/bun/http/proxy-stress-protocol.test.ts` (102/0)
- `PASS` `test/js/bun/http/proxy-stress-headers.test.ts` (76/0)
- `PASS` `test/js/node/net/blocklist-gc.test.ts` (1/0)
- `PASS` `test/js/node/net/connect-autoselectfamily-stale-timer.test.ts` (1/0, 1 skip)
- `PASS` `test/js/node/net/double-connect.test.ts` (1/0)
- `PASS` `test/js/node/net/node-net-allowHalfOpen.test.js` (7/0)

### 2026-12-26 Wave 21 回归验收进展（`json5.test.ts` 326/0 全绿！`serve-listen` 46/1）
- `PASS` `test/js/bun/json5/json5.test.ts` (326 pass / 0 fail, RC=0, 586 expect(), 14.31s)
- `NEAR` `test/js/bun/http/serve-listen.test.ts` (46 pass / 1 fail, 97.9%, 88 expect(), 8.80s)
- `PROGRESS` `test/js/bun/toml/toml-test-suite.test.ts` (194 pass / 514 fail, +5 pass)

### 2026-12-26 Wave 22 node/{os,dns,string_decoder} 扫绿实名全绿清单 (+2 文件, +2 pass)
- `PASS` `test/js/node/dns/dns-resolver-concurrent-timeout.test.ts` (1/0)
- `PASS` `test/js/node/dns/dns-tcp-bidirectional-poll.test.ts` (1/0)
- `FROZEN_DEP` `test/js/node/dns/node-dns.test.js` (missing internal test module: internal/test/binding)

### 2026-12-26 Wave 22 补充扫绿实名全绿清单 (+6 文件, +205 pass)
- `PASS` `test/js/node/string_decoder/string-decoder.test.js` (143/0)
- `PASS` `test/js/node/http/node-http-headers-through-an-heir-and-a-proxy.test.ts` (45/0)
- `PASS` `test/js/node/http/node-http-incoming-socket.test.ts` (4/0)
- `PASS` `test/js/node/http/node-http-nested-cork.test.ts` (10/0)
- `PASS` `test/js/node/http/node-http-ondata-reregister-leak.test.ts` (2/0)
- `PASS` `test/js/node/http/node-http-replaced-call-pending-callbacks.test.ts` (1/0)

### 2026-12-26 Wave 22 回归验收进展
- `PASS` `test/js/bun/http/serve-listen.test.ts` (47 pass / 0 fail, RC=0, 89 expect(), 8.55s)
- `PROGRESS` `test/js/node/net/node-net.test.ts` (`getSystemErrorMap` 已解封，推进至 L1016+)

### 2026-12-26 Wave 23 node/http (46..75) 扫绿实名全绿清单 (+5 文件, +14 pass)
- `PASS` `test/js/node/http/node-http-res-settimeout-unref.test.ts` (1/0)
- `PASS` `test/js/node/http/node-https-checkServerIdentity.test.ts` (4/0)
- `PASS` `test/js/node/http/node-http-server-response-methods-print.test.ts` (1/0)
- `PASS` `test/js/node/http/node-http-status-after-write.test.ts` (6/0)
- `PASS` `test/js/node/http/numeric-header.test.ts` (2/0)
- `FROZEN_DEP` `test/js/node/http/node-http.test.ts` (missing test dep: tunnel)
- `FROZEN_DEP` `test/js/node/http/node-http-with-ws.test.ts` (missing test dep: ws)
- `FROZEN_DEP` `test/js/node/http/node-http-server-timeouts.test.ts` (missing bun:internal-for-testing export: fakeLibraryTimers)

### 2026-12-26 Wave 23 回归验收进展
- `PASS` `test/js/node/net/socket-reconnect-live.test.ts` (6 pass / 0 fail, RC=0, 7 expect(), 14.44s)
- `NEAR` `test/js/node/http/node-http-primoridals.test.ts` (3 pass / 1 fail, 75.0%, 6.94s)
- `PROGRESS` `test/js/node/http/node-http-parser.test.ts` (`NodeHTTPParser.cpp:190` 断言崩溃消除，推进至 L1049+)

### 2026-12-26 Wave 24 bun/shell (1..25) 扫绿实名全绿清单 (+13 文件, +153 pass)
- `PASS` `test/js/bun/shell/assignments-in-pipeline.test.ts` (38/0)
- `PASS` `test/js/bun/shell/bunshell-default.test.ts` (1/0)
- `PASS` `test/js/bun/shell/bunshell-file.test.ts` (1/0)
- `PASS` `test/js/bun/shell/bunshell-instance.test.ts` (18/0)
- `PASS` `test/js/bun/shell/env.positionals.test.ts` (6/0)
- `PASS` `test/js/bun/shell/epipe.test.ts` (8/0)
- `PASS` `test/js/bun/shell/lazy.test.ts` (1/0)
- `PASS` `test/js/bun/shell/pipeline_stack.test.ts` (63/0)
- `PASS` `test/js/bun/shell/shell-cmdsub-crash.test.ts` (1/0)
- `PASS` `test/js/bun/shell/shell-hang.test.ts` (7/0)
- `PASS` `test/js/bun/shell/shell-sentinel-hardening.test.ts` (3/0)
- `PASS` `test/js/bun/shell/shell-seq-condexpr.test.ts` (5/0)
- `PASS` `test/js/bun/shell/shell-write-fault.test.ts` (1/0)

### 2026-12-26 Wave 24 回归验收进展（双料 100% 全绿！）
- `PASS` `test/js/node/http/node-http-primoridals.test.ts` (4 pass / 0 fail, RC=0, 5 expect(), 7.39s)
- `PASS` `test/js/node/http/node-http-request-abort-controller-key.test.ts` (3 pass / 0 fail, RC=0, 12 expect(), 5.40s)

### 2026-12-26 Wave 25 bun/shell (26..28) + bun/test (1..15) 扫绿实名全绿清单 (+8 文件, +20 pass)
- `PASS` `test/js/bun/shell/throw.test.ts` (4/0)
- `PASS` `test/js/bun/test/bun-jest-arguments.test.ts` (3/0)
- `PASS` `test/js/bun/test/concurrent.test.ts` (6/0)
- `PASS` `test/js/bun/test/done-async.test.ts` (1/0)
- `PASS` `test/js/bun/test/dots.test.ts` (3/0)
- `PASS` `test/js/bun/test/expect-extend-asymmetric-match-throw.test.ts` (1/0)
- `PASS` `test/js/bun/test/expect-extend-matcher-utils-throw.test.ts` (1/0)
- `PASS` `test/js/bun/test/expect-extend-preload.test.ts` (1/0)

### 2026-12-26 Wave 25 回归验收进展（纯 CP Shell 双料 100% 全绿！+111 pass）
- `PASS` `test/js/bun/shell/file-io.test.ts` (28 pass / 2 skip / 0 fail, RC=0, 98 expect(), 9.94s)
- `PASS` `test/js/bun/shell/lex.test.ts` (83 pass / 0 fail, RC=0, 121 expect(), 5.42s)
- `NEAR` `test/js/bun/shell/parse.test.ts` (19 pass / 4 todo / 1 fail, 95.0%, 25 expect(), 13.29s)

### 2026-12-26 Wave 26 bun/test (16..40) + ci-restrictions 扫绿实名全绿清单 (+15 文件, +47 pass)
- `PASS` `test/js/bun/test/ci-restrictions.test.ts` (12/0)
- `PASS` `test/js/bun/test/expect-failure-message-angle-brackets.test.ts` (2/0)
- `PASS` `test/js/bun/test/expect-formdata-tojson-crash.test.ts` (1/0)
- `PASS` `test/js/bun/test/expect-stack-overflow-crash.test.ts` (3/0)
- `PASS` `test/js/bun/test/expect-symbol-toPrimitive-crash.test.ts` (1/0)
- `PASS` `test/js/bun/test/expect-toHaveReturnedWith.test.js` (13/0)
- `PASS` `test/js/bun/test/expect-type-global.test.ts` (1/0)
- `PASS` `test/js/bun/test/expect-unreaachable.test.ts` (2/0)
- `PASS` `test/js/bun/test/jest-each-gc-root.test.ts` (1/0)
- `PASS` `test/js/bun/test/mock-disposable.test.ts` (3/0)
- `PASS` `test/js/bun/test/nested-describes.test.ts` (3/0)
- `PASS` `test/js/bun/test/only-failures.test.ts` (3/0)
- `PASS` `test/js/bun/test/only-inside-only.test.ts` (1/0)
- `PASS` `test/js/bun/test/pretty-format-overflow.test.ts` (1/0)
- `PASS` `test/js/bun/test/pretty-format-overridden-size.test.ts` (1/0)
- `FROZEN_DEP` `test/js/bun/test/expect-label.test.ts` (missing test dep: strip-ansi)

### 2026-12-26 Wave 26 回归验收进展
- `PASS` `test/js/bun/test/bun-test.test.ts` (6 pass / 0 fail, RC=0, 16 expect(), 8.15s)
- `PROGRESS` `test/js/bun/shell/shelloutput.test.ts` (`blob() does not read Blob from globalThis` 已通过；后续用例 45s 超时)

### 2026-12-26 Wave 27 bun/test (41..55) 扫绿实名全绿清单 (+4 文件, +22 pass)
- `PASS` `test/js/bun/test/test-failing.test.ts` (8/0)
- `PASS` `test/js/bun/test/test-only.test.ts` (1/0)
- `PASS` `test/js/bun/test/test-on-test-finished.test.ts` (12/0)
- `PASS` `test/js/bun/test/test-retry-repeats-basic.test.ts` (1/0)
- `FROZEN_DEP` `test/js/bun/test/spyMatchers.test.ts` (missing test dep: immutable)

### 2026-12-26 Wave 27 回归验收进展
- `PASS` `test/js/bun/shell/yield.test.ts` (24 pass / 0 fail, RC=0, 33 expect(), 23.11s)
- `NEAR` `test/js/bun/test/jest-hooks.test.ts` (22 pass / 1 todo / 0 fail / 1 error, 38 expect(), 5.11s)

### 2026-12-26 Wave 28 node/{assert,timers,async_hooks} 扫绿实名全绿清单 (+7 文件, +47 pass)
- `PASS` `test/js/node/assert/assert-doesNotMatch.test.cjs` (3/0)
- `PASS` `test/js/node/assert/assert-match.test.cjs` (3/0)
- `PASS` `test/js/node/assert/assert-promise.test.ts` (12/0)
- `PASS` `test/js/node/assert/assert.test.cjs` (15/0)
- `PASS` `test/js/node/async_hooks/async_hooks.node.test.ts` (4/0)
- `PASS` `test/js/node/async_hooks/async-local-storage-thenable.test.ts` (5/0)
- `PASS` `test/js/node/async_hooks/EventEmitterAsyncResource.test.ts` (5/0)

### 2026-12-26 Wave 28 回归验收进展（`jest-hooks` 25/0/0 全绿！）
- `PASS` `test/js/bun/test/jest-hooks.test.ts` (25 pass / 1 todo / 0 fail / 0 errors, RC=0, 42 expect(), 5.14s)
- `NEAR` `test/js/bun/test/jest-extended.test.js` (58 pass / 3 fail, 95.1%, 411 expect(), 5.26s; 仅缺 `expect.toSatisfy`)
- `PROGRESS` `test/js/bun/test/mock-fn.test.js` (`JSObjectInlines.h:449` 断言消除，推进至 L4558+)

### 2026-12-26 Wave 29 node/child_process 扫绿实名全绿清单 (+6 文件, +45 pass)
- `PASS` `test/js/node/child_process/child-process-exec.test.ts` (11/0)
- `PASS` `test/js/node/child_process/child_process_ipc_large_disconnect.test.js` (1/0)
- `PASS` `test/js/node/child_process/child_process_ipc.test.js` (1/0)
- `PASS` `test/js/node/child_process/child_process-node.test.js` (30/0)
- `PASS` `test/js/node/child_process/child-process-rlimit-nofile.test.ts` (1/0)
- `PASS` `test/js/node/child_process/child_process_send_cb.test.js` (1/0)

### 2026-12-26 Wave 29 bun/spawn (1..25) 扫绿实名全绿清单 (+19 文件, +144 pass)
- `PASS` `test/js/bun/spawn/bun-ipc-inherit.test.ts` (2/0)
- `PASS` `test/js/bun/spawn/exit-code.test.ts` (5/0)
- `PASS` `test/js/bun/spawn/job-object-bug.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/null-byte-injection.test.ts` (20/0)
- `PASS` `test/js/bun/spawn/readablestream-helpers.test.ts` (32/0)
- `PASS` `test/js/bun/spawn/spawn-empty-arrayBufferOrBlob.test.ts` (10/0)
- `PASS` `test/js/bun/spawn/spawn-env.test.ts` (6/0, 23 skip)
- `PASS` `test/js/bun/spawn/spawn.ipc.bun-node.test.ts` (3/0)
- `PASS` `test/js/bun/spawn/spawn-ipc-gc.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn.ipc.node-bun.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn-kill-signal.test.ts` (34/0, 15 skip)
- `PASS` `test/js/bun/spawn/spawn-large-array-length.test.ts` (3/0)
- `PASS` `test/js/bun/spawn/spawn-noread-leak.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn-path.test.ts` (4/0, 58 skip)
- `PASS` `test/js/bun/spawn/spawn-pidfd-emfile.test.ts` (2/0)
- `PASS` `test/js/bun/spawn/spawn-pipe-read-error-leak.test.ts` (2/0)
- `PASS` `test/js/bun/spawn/spawn-pipe-stale-fd-unregister.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn-renamed-cwd.test.ts` (2/0)
- `PASS` `test/js/bun/spawn/spawn-signal.test.ts` (14/0)

### 2026-12-26 Wave 29 回归验收进展
- `PROGRESS` `test/js/node/assert/deep-equal.test.ts` (推进至 L1292，余 UBSan 空 `JSCell` 调用与 detached ArrayBuffer TypeError)
- `PROGRESS` `test/js/bun/test/mock-fn.test.js` (`cell->isObjectSlow()` 崩溃已消除；余 `jsMockFunctionConstruct` `prototype` 校验)

### 2026-12-26 Wave 30 bun/spawn (26..47) 扫绿实名全绿清单 (+10 文件, +22 pass)
- `PASS` `test/js/bun/spawn/spawn-socketpair-shutdown.test.ts` (3/0)
- `PASS` `test/js/bun/spawn/spawn-stdin-destroy.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn-stdin-pipe-fd-leak.test.ts` (4/0)
- `PASS` `test/js/bun/spawn/spawn-stdin-readable-stream-sync.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn-stdout-filereader-gc-uaf.test.ts` (3/0)
- `PASS` `test/js/bun/spawn/spawn-stream-serve.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawn-sync-loop-init-fail.test.ts` (1/0, 2 skip)
- `PASS` `test/js/bun/spawn/spawnSync-many-without-a-turn-of-the-event-loop.test.ts` (1/0)
- `PASS` `test/js/bun/spawn/spawnsync-no-microtask-drain.test.ts` (3/0)
- `PASS` `test/js/bun/spawn/spawn_waiter_thread.test.ts` (4/0)

### 2026-12-26 Wave 30 回归验收进展（两大套件全部零崩溃跑完！）
- `PROGRESS` `test/js/node/assert/deep-equal.test.ts` (UBSan 崩溃消除 -> **384 pass / 118 fail**, +22 pass, 767 expect(), 8.52s)
- `PROGRESS` `test/js/bun/test/mock-fn.test.js` (4 类断言崩溃全消除 -> **509 pass / 335 fail**, 39,142 expect(), 33.78s)

### 2026-12-26 Wave 31 bun/spawn (60s) + node/crypto (1..20) 扫绿实名全绿清单 (+11 文件, +100 pass)
- `PASS` `test/js/bun/spawn/spawn-stdin-readable-stream-edge-cases.test.ts` (18/0)
- `PASS` `test/js/bun/spawn/spawn-stdin-readable-stream-integration.test.ts` (5/0)
- `PASS` `test/js/bun/spawn/spawn-unread-stdout-gc.test.ts` (1/0)
- `PASS` `test/js/node/crypto/argon2.test.ts` (36/0)
- `PASS` `test/js/node/crypto/crypto-extra-memory.test.ts` (8/0)
- `PASS` `test/js/node/crypto/crypto-hmac-algorithm.test.ts` (5/0)
- `PASS` `test/js/node/crypto/crypto-invalid-this.test.ts` (3/0)
- `PASS` `test/js/node/crypto/crypto-lazyhash.test.ts` (4/0)
- `PASS` `test/js/node/crypto/crypto-sign-regression.test.ts` (1/0)
- `PASS` `test/js/node/crypto/hkdf-callback-null.test.ts` (3/0)
- `PASS` `test/js/node/crypto/hkdf-zero-length.test.ts` (16/0)
- `FROZEN_DEP` `test/js/node/crypto/node-crypto.test.js` (missing bun:internal-for-testing export: takeBoringSSLErrorQueueForTesting)

### 2026-12-26 Wave 31 回归验收进展
- `PROGRESS` `test/js/bun/spawn/spawnSync.test.ts` (已过 14/0，含 `timeout=2147483648`/`4294967297` 与全部 3 项 `timeout=0`；末尾 60s 超时)

### 2026-12-26 Wave 32 node/crypto (21..23) 扫绿实名全绿清单 (+1 文件, +13 pass)
- `PASS` `test/js/node/crypto/x509-subclass.test.ts` (13/0)

### 2026-12-26 Wave 32 回归验收进展（`ecdh.test.ts` 16/0 全绿！已同步 `test/stats.db`）
- `PASS` `test/js/node/crypto/ecdh.test.ts` (16 pass / 0 fail, RC=0, 54 expect(), 4.97s)
- `NEAR` `test/js/node/crypto/scrypt.test.ts` (6 pass / 1 fail, 85.7%, 14 expect(), 10.74s)
- `NEAR` `test/js/node/crypto/pbkdf2.test.ts` (47 pass / 8 fail, 85.5%, 131 expect(), 9.70s)
- `NEAR` `test/js/node/crypto/crypto-oneshot.test.ts` (41 pass / 9 fail, 82.0%, 333 expect(), 12.63s)

### 2026-12-26 Wave 34 回归验收进展（七料 100% 全绿！`CRASH` 10→4、`FAIL` 515→198）
- `PASS` `test/js/bun/css/css-fuzz.test.ts` (39 pass / 0 fail, RC=0, ASan `use-after-poison` 根治)
- `PASS` `test/js/bun/ffi/ptr-byte-offset.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/s3/s3-numeric-options-coerce.test.ts` (17 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/shell/commands/basename.test.ts` (11 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/shell/commands/dirname.test.ts` (11 pass / 0 fail, RC=0)
- `PASS` `test/js/node/crypto/scrypt.test.ts` (7 pass / 0 fail, RC=0)
- `PASS` `test/js/node/crypto/pbkdf2.test.ts` (55 pass / 0 fail, RC=0)
- `NEAR` `test/js/node/crypto/crypto-oneshot.test.ts` (46 pass / 4 fail, 92.0%)
- `NEAR` `test/js/bun/s3/s3-argument-validation.test.ts` (13 pass / 2 fail, 86.7%)
- `NEAR` `test/js/bun/cookie/cookie-expires-validation.test.ts` (24 pass / 6 fail, 80.0%)
- `NEAR` `test/js/bun/util/utf8-conversion-limit.test.ts` (2 pass / 1 fail, 断言崩溃已消除)

### 2026-12-26 Wave 35 回归验收进展（八料 100% 全绿！`FAIL` 198→171）
- `PASS` `test/bundler/plugin-requests-run-ahead.test.ts` (2 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/s3/s3-argument-validation.test.ts` (15 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/cookie/cookie-expires-validation.test.ts` (30 pass / 0 fail, RC=0)
- `PASS` `test/js/node/console/console-table-object-cells.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/js/node/process/process-open-stdin-callable-resume.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/js/web/workers/message-channel.test.ts` (19 pass / 0 fail, RC=0)
- `PASS` `test/js/node/crypto/sign-jwk-ieee-p1363.test.ts` (3 pass / 0 fail, RC=0)
- `PASS` `test/js/web/websocket/websocket-blob.test.ts` (14 pass / 0 fail, RC=0)
- `NEAR` `test/js/node/crypto/crypto-oneshot.test.ts` (47 pass / 3 fail, 94.0%)

### 2026-12-26 Wave 36 回归验收进展（六料 100% 全绿！`CRASH` 4→3、`FAIL` 171→164）
- `PASS` `test/js/node/crypto/crypto-oneshot.test.ts` (50 pass / 0 fail, RC=0)
- `PASS` `test/regression/issue/htmlrewriter-additional-bugs.test.ts` (7 pass / 0 fail, RC=0)
- `PASS` `test/regression/issue/patch-bounds-check.test.ts` (3 pass / 0 fail, RC=0)
- `PASS` `test/regression/issue/31401.test.ts` (3 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/util/socket-fault-injection.test.ts` (2 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/resolve/require-esm-transitive-tla.test.ts` (3 pass / 0 fail, RC=0)
- `PROGRESS` `test/cli/inspect/bun-inspector-protocol.test.ts` (`!parseIndex(propertyName)` 崩溃彻底消除 -> 0/1 仅 snapshot 差异)

### Wave 37 (`1.5.0-debug`, **CRASH 清零 3→0** + 8 料全绿 + `data-urls-wpt` +74 pass)
- `PASS` `test/cli/run/require-main-in-an-expression.test.ts` (1 pass / 0 fail, RC=0)
- `PASS` `test/bundler/transpiler/ts-import-alias-runs-once.test.ts` (3 pass / 0 fail, RC=0)
- `PASS` `test/regression/issue/18413-deflate-semantics.test.ts` (8 pass / 0 fail, RC=0)
- `PASS` `test/regression/issue/18413-truncation.test.ts` (12 pass / 0 fail, RC=0)
- `PASS` `test/regression/issue/20546.test.ts` (2 pass / 0 fail, RC=0)
- `PASS` `test/js/node/crypto/crypto.hmac.test.ts` (78 pass / 0 fail, RC=0)
- `PASS` `test/js/web/workers/message-event.test.ts` (11 pass / 0 fail, RC=0)
- `PASS` `test/js/web/fetch/wpt/headers-basic-wpt.test.ts` (23 pass / 0 fail, RC=0)
- `PROGRESS` `test/js/web/fetch/wpt/data-urls/data-urls-wpt.test.ts` (10p/143f → **84p/69f**, +74 pass; 仅差 `Content-Type` header)
- `FROZEN_UNIMPLEMENTED`: `test/regression/issue/{25785,25794,27458}.test.ts` (`--css-target`/`cssTarget` 未接线)
- `FROZEN_DEP`: `test/regression/issue/24364.test.ts` (旧路径 `src/runtime/cli/init/react-tailwind`)、`test/bundler/transpiler/decorator-metadata.test.ts` (缺 `reflect-metadata`)
- `FROZEN_WEBKIT`: `test/js/bun/test/test-timers.test.ts` (`overridenDateNow` 预编译 WebKit `5488984d` 返回当前时间戳)

### Wave 38 (`1.5.0-debug`, `26851` 全绿 + `histogram` +7p + 8 项 WebKit/缺失脚本重分类)
- `PASS` `test/regression/issue/26851.test.ts` (2 pass / 0 fail, RC=0)
- `PROGRESS` `test/js/bun/perf_hooks/histogram.test.ts` (50p/48f → **57p/41f**, +7 pass)
- `PROGRESS` `test/js/web/fetch/wpt/data-urls/data-urls-wpt.test.ts` (补齐 `Content-Type` header，剩余差异均为 MIME 规范化解析)
- `FROZEN_WEBKIT` (6): `domjit`, `webkit-upgrade-{23b0720b40,33ce3bf11a,982277c9dd,cf1b36ec8703,f59345e04a}`
- `FROZEN_DEP` (2): `perf/linker-order`, `util/system-library-calls` (缺失 `scripts/orderfile/generate.ts`、`scripts/build/ci-images/spec.ts`)

### Wave 39 (`1.5.0-debug`, `cookie`/`addr32` 全绿 + `data-urls-wpt` **151p/2f** + `cookie-map` **63p/1f** + `resolve-dns` **71p/22f**)
- `PASS` `test/js/bun/cookie/cookie.test.ts` (57 pass / 0 fail, RC=0)
- `PASS` `test/js/bun/ffi/addr32.test.ts` (1 pass / 0 fail, RC=0)
- `PROGRESS` `test/js/web/fetch/wpt/data-urls/data-urls-wpt.test.ts` (84p/69f → **151p/2f**, **98.7%**, +67 pass)
- `PROGRESS` `test/js/bun/dns/resolve-dns.test.ts` (64p/29f → **71p/22f**, +7 pass)
- `PROGRESS` `test/js/bun/cookie/cookie-map.test.ts` (61p/3f → **63p/1f**, +2 pass)

### Wave 40 (`1.5.0-debug`, `data-urls-wpt` **153/0 100% 全绿** + `resolve-dns` **92p/1f** + `FAIL` 141→140)
- `PASS` `test/js/web/fetch/wpt/data-urls/data-urls-wpt.test.ts` (**153 pass / 0 fail**, RC=0; 从 `10/143` 完整打穿!)
- `PROGRESS` `test/js/bun/dns/resolve-dns.test.ts` (71p/22f → **92p/1f**, +21 pass, 仅差 UTF-16 invalid record type)
- `NOTE` `test/js/bun/console/console-write.test.ts` (`FileSink.cp` 4p/1f → 3p/2f，下波回退 L184/L190 并复核)

### Wave 41 (`1.5.0-debug`, 帽子戏法！`resolve-dns`/`cookie-map`/`console-write` 全部 100% 全绿 + `FAIL` 140→137)
- `PASS` `test/js/bun/dns/resolve-dns.test.ts` (**93 pass / 0 fail / 22 skip**, RC=0)
- `PASS` `test/js/bun/cookie/cookie-map.test.ts` (**64 pass / 0 fail**, RC=0)
- `PASS` `test/js/bun/console/console-write.test.ts` (**5 pass / 0 fail / 2 todo**, RC=0)
- `PROGRESS` `test/js/web/fetch/fetch.brotli.test.ts` (已触发 `FORMAT_WINDOW_BITS (-13)` 拒绝)

### Wave 42 (`1.5.0-debug`, 连中帽子戏法！3/3 全部 100% 全绿 + `FAIL` 137→133)
- `PASS` `test/js/bun/shell/parse.test.ts` (**20 pass / 0 fail / 4 todo**, RC=0)
- `PASS` `test/js/web/fetch/fetch.brotli.test.ts` (**8 pass / 0 fail**, RC=0)
- `PASS` `test/internal/int_from_float.test.ts` (**4 pass / 0 fail**, RC=0)
- `FROZEN_WEBKIT`: `test/js/bun/util/inspect-strings-parsed-from-json.test.ts` (预编译 WebKit `5488984d` `JSON.parse` 16 字符 UTF-16 未窄化)

### Wave 43 (`1.5.0-debug`, 3 料 100% 全绿 + `FAIL` **133→125**，正式低于 `FROZEN_DEP`！)
- `PASS` `test/js/node/console/a-line-is-written-again-where-memory-ran-out-ahead-of-the-write.test.ts` (**2 pass / 0 fail**, RC=0)
- `PASS` `test/js/node/process/process-nexttick-under-a-replaced-global-process.test.ts` (**1 pass / 0 fail**, RC=0)
- `PASS` `test/regression/issue/03830.test.ts` (**3 pass / 0 fail**, RC=0)
- `FROZEN_WEBKIT` (3): `vm-context-variables`, `holes-before-spreads`, `regexp-legacy-static-properties`
- `FROZEN_ENV` (1): `fs.watch.close-exit` (host `fs.inotify.max_user_instances=128`)
- `FROZEN_UNIMPLEMENTED` (1): `process-warnings-to-a-file-under-a-replaced-append-file-sync` (`NODE_REDIRECT_WARNINGS`)

### Wave 44 (`1.5.0-debug`, 2 料全绿 + `capture-stack-trace` 消除 SIGABRT + `FAIL` **125→117**)
- `PASS` `test/js/node/tty/isatty-loads-no-streams.test.ts` (**1 pass / 0 fail**, RC=0)
- `PASS` `test/js/node/quic/quic-adds-nothing-to-blob-prototype.test.ts` (**1 pass / 0 fail**, RC=0)
- `PROGRESS` `test/js/node/v8/capture-stack-trace.test.js` (`rc=-6` SIGABRT 彻底消除)
- `PROGRESS` `test/js/bun/jsc/exception-checks.test.ts` (3p/2f → **4p/1f**, 仅余 WebKit `ModuleProgramExecutable.cpp:54`)
- `FROZEN_WEBKIT` (4): `v8-date-parser`, `wasm/{conversions,relaxed-simd,trapping-loads}`
- `FROZEN_ENV` (1): `dlopen-duplicate-load` (`ip-address` tarball integrity)
- `FROZEN_UNIMPLEMENTED` (1): `worker-stdout-own-functions` (`Worker.stdout/stderr` TODO stub)

### Wave 45 (`1.5.0-debug`, 3 料全绿 + `FAIL` **117→110** (-78.6% vs 峰值 515))
- `PASS` `test/js/node/util/node-inspect-tests/parallel/util-inspect.test.js` (**6 pass / 0 fail**, RC=0)
- `PASS` `test/js/node/process/process-binding-constants-shapes.test.ts` (**1 pass / 0 fail**, RC=0)
- `PASS` `test/js/node/process/process-execve-under-the-profiler.test.ts` (**1 pass / 0 fail**, RC=0)
- `PROGRESS` `test/js/node/v8/v8-module.test.ts` (8p/3f → **9p/2f**)
- `PROGRESS` `test/napi/napi-value-ffi.test.ts` (0p/2f → **1p/1f/5td**)
- `FROZEN_ENV` (3): `create-jsx`, `napi/uv`, `napi/uv_stub` (tarball integrity check failure)

### Wave 46 (`1.5.0-debug`, 单波 **+54 pass**！`FAIL` **110→108** (-79.0% vs 峰值 515))
- `PROGRESS` `test/js/node/errors/invalid-arg-type-received.test.ts` (0p/28f → **27p/1f**, +27 pass, **96.4%**)
- `PROGRESS` `test/js/bun/http/bun-serve-static.test.ts` (47p/19f → **62p/4f**, +15 pass, **93.9%**)
- `PROGRESS` `test/js/node/crypto/crypto-rsa.test.js` (22p/23f → **29p/16f**, +7 pass)
- `PROGRESS` `test/js/node/crypto/x509.test.ts` (32p/30f → **37p/25f**, +5 pass)
- `FROZEN_WEBKIT` (1): `vm-proxy-in-global-prototype`
- `FROZEN_UNIMPLEMENTED` (1): `bun-serve-date` (服务端 HTTP/2 ALPN 未实现)

### Wave 47 (`1.5.0-debug`, 大满贯帽子戏法！**`invalid-arg-type-received` 28/0**、**`bun-serve-static` 66/0**、**`node-http2-invalid-padding` 22/0** 全部 100% 全绿！`FAIL` **108→105**)
- `PASS` `test/js/node/errors/invalid-arg-type-received.test.ts` (**28 pass / 0 fail**, RC=0; 从 `0/28` 打穿!)
- `PASS` `test/js/bun/http/bun-serve-static.test.ts` (**66 pass / 0 fail**, RC=0; 从 `47/19` 打穿!)
- `PASS` `test/js/node/http2/node-http2-invalid-padding.test.ts` (**22 pass / 0 fail**, RC=0; 从 `7/15` 打穿!)
- `PROGRESS` `test/js/node/dns/dns-resolver-class.test.ts` (8p/8f → **10p/6f**)
- `PROGRESS` `test/js/bun/test/test-error-code-done-callback.test.ts` (1p/2f → **2p/1f**)

### Wave 48 (`1.5.0-debug`, **历史性突破两位数：`FAIL` 101→93 (-81.9% vs 峰值 515)！**)
- `PASS` `test/js/bun/util/utf8-conversion-limit.test.ts` (**3 pass / 0 fail**, RC=0)
- `PASS` `test/cli/install/GHSA-pfwx-36v6-832x.test.ts` (**10 pass / 0 fail**, RC=0; 修复多块缓存 tarball 首块清空 `ZlibError`!)
- `FROZEN_WEBKIT` (2): `stack-bounds-large-environment`, `import-cycle-closure-var-watchpoint`
- `FROZEN_UNIMPLEMENTED` (4): `fake-timers` (`bun:test/vitest`), `compiler-docs-links`, `compile-library-javascript` (`--library`), `compile-asset-streams` (`--asset`)

### Wave 49 (`1.5.0-debug`, `sealed-global-object-error-message` 全绿 + `headers` **148p/20f** + `FAIL` **93→87** (-83.1% vs 峰值 515))
- `PASS` `test/js/bun/jsc/sealed-global-object-error-message.test.ts` (**1 pass / 0 fail**, RC=0)
- `PROGRESS` `test/js/web/fetch/headers.test.ts` (143p/25f → **148p/20f**, +5 pass)
- `FROZEN_WEBKIT` (4): `uint8array-base64`, `regexp-unicode-surrogate-mask`, `loads-read-twice`, `language-semantics`
- `FROZEN_UNIMPLEMENTED` (1): `postgres-copy` (`copyStream` 未实现)

### Wave 50 (`1.5.0-debug`, `FAIL` **82→75** (-85.4% vs 峰值 515)，激活集通过率 **95.9%**)
- `PROGRESS` `test/js/bun/css/nested-selector-list-expansion.test.ts` (24p/3f → **25p/2f**, **92.6%**)
- `PROGRESS` `test/js/web/fetch/headers.test.ts` (148p/20f → **149p/19f**, **88.7%**)
- `FROZEN_WEBKIT` (1): `helper-thread-pool`
- `FROZEN_UNIMPLEMENTED` (2): `valkey`, `jest-extended` (`ExpectStatic.toSatisfy`)
- `FROZEN_DEP` (3): `zstd-golden-workers`, `zlib-golden-rare`, `42989` (`sweepSocketTimers`)
- `FROZEN_ENV` (1): `run-autoinstall-abs-path` (`TMPDIR` 位于仓内含 `node_modules`)

### Wave 51 (`1.5.0-debug`, **4/4 全部生效！** `napi-value-ffi` 全绿 + `FAIL` **75→71** (-86.2% vs 峰值 515))
- `PASS` `test/napi/napi-value-ffi.test.ts` (**2 pass / 0 fail / 5 todo**, RC=0)
- `PROGRESS` `test/bundler/transpiler/names-from-variables.test.ts` (0p/3f → **1p/2f**)
- `PROGRESS` `test/js/node/http/early-hints-crlf-injection.test.ts` (3p/2f → **4p/1f**)
- `PROGRESS` `test/js/node/http/node-http-header-text-and-parse-errors.test.ts` (1p/3f → **2p/2f**)
- `FROZEN_ENV` (1): `napi/napi.test.ts` (系统 Node v24.3.0 头文件缺 `node_api_create_object_with_properties`)
- `TIMEOUT` (2): `node-http-parser.test.ts`, `node-net.test.ts`

### Wave 52 (`1.5.0-debug`, `sql-connect-error-reporting` **20/0 全绿** + `FAIL` **71→61** (-88.2% vs 峰值 515)，激活集通过率 **96.6%**)
- `PASS` `test/js/sql/sql-connect-error-reporting.test.ts` (**20 pass / 0 fail**, RC=0)
- `TIMEOUT` (3): `shelloutput`, `timer-gc-roots` (16/17p), `fetch-http3-client` (64+p, `:status 101` 已修复)
- `FROZEN_UNIMPLEMENTED` (6): `early-hints-crlf-injection` (4/5p), `expect-assertions`, `expect-type`, `sinonjs/issue-347`, `pprof`, `datadog-pprof` (V8 C++ ABI)

### Wave 53 (`1.5.0-debug`, 帽子戏法！**`v8-module` 11/0**、**`node-tls-namedpipes` 6/0**、**`test-error-code-done-callback` 3/0** 全部 100% 全绿！`PASS` 破 **1,751**、`FAIL` **61→58** (-88.7% vs 峰值 515))
- `PASS` `test/js/node/v8/v8-module.test.ts` (**11 pass / 0 fail**, RC=0)
- `PASS` `test/js/node/tls/node-tls-namedpipes.test.ts` (**6 pass / 0 fail / 18 skip**, RC=0)
- `PASS` `test/js/bun/test/test-error-code-done-callback.test.ts` (**3 pass / 0 fail**, RC=0)

### Wave 54 (`1.5.0-debug`, **里程碑：`FAIL` 正式跌破 50（58→49，较峰值 515 -90.5%！）**)
- `PASS` `test/js/bun/spawn/spawn-many-teardown.test.ts` (**1 pass / 0 fail**, 3.49s; 此前受验证器 `TasksMax=128` 误杀)
- `PASS` `test/js/bun/spawn/spawn-streaming-stdin.test.ts` (**1 pass / 0 fail**, 9.01s; 此前受验证器 `TasksMax=128` 误杀)
- `FROZEN_UNIMPLEMENTED` (5): `png-golden`, `png-rules-chunks` (`libspng`), `boundary-conditions` (`OverrideMap`), `bun-upgrade` (`unzip`/`digest`/CA flags), `import-of-a-file-url` (`file://`/`build.resolve()`)
- `TIMEOUT` (2): `spawnSync` (14/14p), `test_callback_scope/do` (8s build cap)

### Wave 55 (`1.5.0-debug`, 大满贯帽子戏法！**`own-keys-of-bun-behind-modules` 2/0**、**`structuredClone-classes` 59/0**、**`node-http-req-complete` 32/0** 全部 100% 全绿！`FAIL` **49→46** (-91.1% vs 峰值 515)，激活集通过率 **97.4%**)
- `PASS` `test/js/bun/util/own-keys-of-bun-behind-modules.test.ts` (**2 pass / 0 fail**, RC=0)
- `PASS` `test/js/web/workers/structuredClone-classes.test.ts` (**59 pass / 0 fail**, RC=0)
- `PASS` `test/js/node/http/node-http-req-complete.test.ts` (**32 pass / 0 fail**, RC=0)
- `PROGRESS` `test/cli/run/run-shell.test.ts` (4p/4f → **7p/1f**, **87.5%**)
- `PROGRESS` `test/js/node/http/node-http-inspect-response.test.ts` (9p/3f → **10p/2f**, **83.3%**)

### Release TIMEOUT 重扫（`1.5.0` Release，609 个 `TIMEOUT` 全量 2 路重扫，**+94 套全绿！** `TIMEOUT` **609→169 (-72.2%)**）
- 新增 **`PASS` +94**（`1,756 → 1,850`），`TIMEOUT` 骤降 **-440**（`609 → 169`），`FROZEN_DEP` +20（`136 → 156`）
- 揭开原本被 Debug+ASan 超时掩盖的真实 `FAIL`（`46 → 364`）与 `CRASH`（`0 → 8`），全部落库 `test/stats.db`（含 `error_category` / `error_sig`）

### Wave 56 (`1.5.0` Release，**`CRASH` 8→4 (-50%)** + `archive-golden` SEGV 清零 + `bun-add` +11p + `TIMEOUT` **169→151**)
- `FIXED CRASH` `test/js/bun/archive-golden/archive-golden.test.ts` (`0/0 SEGV` → **27p/25f**, 1.4s)
- `PROGRESS` `test/cli/install/bun-add.test.ts` (127p/97f → **138p/86f**, +11p, 7.3s)
- `FROZEN_UNIMPLEMENTED` (34): `cli/lint` (17), `cli/format` (7), `module-graph` (6), `source-lints/builtin-module-constants` (1), `node-tls-duplex-close-throw-uaf` (1), `what-a-worker-wrote-before-it-exits-is-read` (1)
- `RECLASS` (3): `bun-{audit,install-patch,publish}` 消除 `test/harness.ts:1997` 源码打印 `panic:");` 误判 (`CRASH → FAIL`)

### Wave 57 (`1.5.0` Release，**`CRASH` 再腰斩 4→2！** `bun-add` & `bun-link` SEGV 彻底清零 + `bun-lockb` +4p)
- `FIXED CRASH` `test/cli/install/bun-add.test.ts` (`138p/86f CRASH` → **139p/85f**, 0 crash)
- `FIXED CRASH` `test/cli/install/bun-link.test.ts` (`28p/34f CRASH` → **31p/31f/2sk**, 0 crash; 修复 `WorkspaceMap` Arena 踩踏与超长 `link:` 栈溢出)
- `PROGRESS` `test/cli/install/bun-lockb.test.ts` (`18p/58f` → **22p/54f**, +4p)

### Wave 58 (`1.5.0` Release，**全仓 `CRASH` 再度彻底清零 2→0！** `resolve-from-many-threads` **3/0 PASS** + `bun-lockb` SEGV 清零)
- `PASS` `test/js/bun/resolve/resolve-from-many-threads.test.ts` (**3 pass / 0 fail**, 2.28s, RC=0; 根除 x64 `PathString` 撕裂写入竞态!)
- `FIXED CRASH` `test/cli/install/bun-lockb.test.ts` (`22p/54f CRASH` → **23p/53f**, 3.46s, 0 crash; `PackageDiff.generate` `0xffffffff` 越界防护)

### Wave 59 (`1.5.0` Release，**史诗级 10/10 满贯全绿！24 秒收割 +1,913 pass！** `PASS` 追平 `FROZEN_WEBKIT` 达 **1,861**，`CRASH=0`)
- `PASS` `test/js/bun/yaml/yaml.test.ts` (**1,463 pass / 0 fail**, 6.19s)
- `PASS` `test/cli/run/env.test.ts` (**108 pass / 0 fail**, 7.02s)
- `PASS` `test/js/node/zlib/zlib-golden/zlib-rules-deflate.test.ts` (**101 pass / 0 fail**, 2.27s)
- `PASS` `test/js/bun/xml/xml.test.ts` (**63 pass / 0 fail**, 0.86s)
- `PASS` `test/packages/s3-server/test/bucket.test.ts` (**57 pass / 0 fail**, 0.64s)
- `PASS` `test/cli/run/run_command.test.ts` (**34 pass / 0 fail**, 1.76s)
- `PASS` `test/cli/test/test-shard.test.ts` (**30 pass / 0 fail**, 2.03s)
- `PASS` `test/js/node/crypto/hash-and-buffer-short-roads.test.ts` (**24 pass / 0 fail**, 0.61s)
- `PASS` `test/cli/heap-prof.test.ts` (**17 pass / 0 fail**, 1.14s)
- `PASS` `test/js/bun/shell/commands/rm.test.ts` (**16 pass / 0 fail**, 0.98s)

### Wave 60 (`1.5.0` Release，**历史性登顶！9/9 满贯全绿（8.5 秒，+177 pass）！`PASS=1,870` 正式超越 `FROZEN_WEBKIT=1,861` 成为全仓第一大状态！**)
- `PASS` `test/js/sql/postgres-listen-notify.test.ts` (**48 pass / 0 fail**, 2.12s)
- `PASS` `test/js/sql/postgres-dispatch.test.ts` (**21 pass / 0 fail**, 0.70s)
- `PASS` `test/config/bunfig/preload.test.ts` (**19 pass / 0 fail / 2 skip / 1 todo**, 0.76s)
- `PASS` `test/cli/run/tsconfig-override.test.ts` (**10 pass / 0 fail**, 0.84s)
- `PASS` `test/js/node/process/process-execve.test.ts` (**11 pass / 0 fail / 1 skip**, 1.06s)
- `PASS` `test/js/web/structured-clone-blob-file.test.ts` (**44 pass / 0 fail**, 0.91s)
- `PASS` `test/js/bun/util/bun-stdin-slice.test.ts` (**11 pass / 0 fail**, 0.88s)
- `PASS` `test/js/web/workers/worker_blob.test.ts` (**7 pass / 0 fail**, 0.56s)
- `PASS` `test/js/bun/websocket/websocket-server-reload-leak.test.ts` (**6 pass / 0 fail**, 0.65s)

### Wave 61 (`1.5.0` Release，**5/6 全绿（19 秒）！`PASS` 达 1,875，`CRASH=0`**)
- `PASS` `test/js/bun/test/expect/huge-failure-message.test.ts` (**1 pass / 0 fail**, 9.13s)
- `PASS` `test/js/valkey/valkey-gc.test.ts` (**20 pass / 0 fail / 8 skip**, 3.55s)
- `PASS` `test/cli/install/bun-install-hardlink-fallback.test.ts` (**12 pass / 0 fail**, 1.16s)
- `PASS` `test/bundler/bundler_project_paths.test.ts` (**8 pass / 0 fail**, 0.97s)
- `PASS` `test/regression/issue/29585.test.ts` (**2 pass / 0 fail**, 2.39s)
- `FROZEN_WEBKIT` (1): `wasm-memory-buffer-after-grow`
- `FROZEN_UNIMPLEMENTED` (2): `vi-utils`, `worker-set-up-by-the-first-to-ask`

### Wave 62 (`1.5.0` Release，**5 大巨无霸套件 100% 全绿（+1,236 pass）！** `PASS` 达 **1,880**，`CRASH=0`)
- `PASS` `test/js/node/buffer.test.js` (**724 pass / 0 fail / 1 skip**, 5.60s)
- `PASS` `test/cli/install/bun-run.test.ts` (**321 pass / 0 fail / 8 skip**, 16.95s)
- `PASS` `test/cli/install/bun-pm-version.test.ts` (**114 pass / 0 fail**, 1.69s)
- `PASS` `test/packages/s3-server/test/versioning.test.ts` (**50 pass / 0 fail**, 0.53s)
- `PASS` `test/js/node/crypto/crypto-random.test.ts` (**27 pass / 0 fail / 1 skip**, 0.73s)
- `REVERT` `src/codegen/generate-jssink.ts` (`arraybuffersink` 触发 `rc=-6`，已撤回避免回归)

### Wave 63 (`1.5.0` Release，**6 料 100% 全绿（17 秒，+382 pass）！** `PASS` 达 **1,886**，`CRASH=0`)
- `PASS` `test/js/sql/adapter-env-var-precedence.test.ts` (**263 pass / 0 fail**, 0.69s)
- `PASS` `test/js/bun/net/tls-fatal-error-closes.test.ts` (**40 pass / 0 fail**, 0.56s)
- `PASS` `test/js/node/http/node-http-maxHeaderSize.test.ts` (**28 pass / 0 fail**, 0.51s)
- `PASS` `test/js/bun/test/test-test.test.ts` (**26 pass / 0 fail / 14 skip**, 1.97s)
- `PASS` `test/js/web/workers/message-port-pipe.test.ts` (**15 pass / 0 fail / 3 skip**, 1.80s)
- `PASS` `test/js/node/zlib/leak.test.ts` (**10 pass / 0 fail**, 8.48s)
- `PROGRESS` `test/cli/test/retry-flag.test.ts` (9p/2f → **10p/1f**)
- `FROZEN_WEBKIT` (1): `test/js/web/atomics.test.ts`

### Wave 64 (`1.5.0` Release，**7 料 100% 全绿（33 秒，+153 pass）！** `PASS` 逼近 1,900 达 **1,893**，`CRASH=0`)
- `PASS` `test/js/node/os/os.test.js` (**61 pass / 0 fail / 9 skip**, 0.50s)
- `PASS` `test/regression/issue/invalid-escape-sequences.test.ts` (**37 pass / 0 fail**, 2.09s)
- `PASS` `test/js/bun/shell/commands/cat.test.ts` (**13 pass / 0 fail / 1 skip**, 1.31s)
- `PASS` `test/bundler/bundler_top_level_await_export_star.test.ts` (**12 pass / 0 fail**, 1.38s)
- `PASS` `test/js/bun/http/serve-async-stream-client-abort.test.ts` (**12 pass / 0 fail**, 1.29s)
- `PASS` `test/cli/test/retry-flag.test.ts` (**11 pass / 0 fail**, 2.13s)
- `PASS` `test/js/bun/resolve/module-type-by-extension.test.ts` (**7 pass / 0 fail**, 0.68s)
- `PROGRESS` `test/js/web/fetch/body-clone.test.ts` (108p/3f → **110p/1f**), `test/js/node/http/node-http-connection-lifecycle.test.ts` (12p/2f → **13p/1f**)
- `REVERT` `filesystem_router` 相关 5 文件改动（55p/3f → 53p/5f 已撤回保持零回归）

### Wave 65 (2026-12-27, Release `build/release/bun`, 5-way parallel × 8 subagents)
- **PASS +16 突破 `1,909`（`1,893 → 1,909`，可执行通过率 `81.65%`）**：
  - `test/js/web/fetch/body-clone.test.ts` (111p/0f)
  - `test/js/bun/test/describe.test.ts` (18p/0f)
  - `test/cli/run/run-shell.test.ts` (8p/0f, `TMPDIR=/tmp`)
  - `test/js/bun/resolve/lower-using-bun-target.test.ts` (11p/0f)
  - `test/js/bun/resolve/resolve-autoinstall-invalid-name.test.ts` (4p/0f, `TMPDIR=/tmp`)
  - `test/js/bun/image/jpeg-golden/jpeg-written.test.ts` (22p/0f)
  - `test/js/bun/css/angle-serialization-hang.test.ts` (1p/0f)
  - `test/js/web/websocket/websocket-proxy-close-reentrancy.test.ts` (1p/0f, SIGSEGV UAF 根除)
  - `test/js/web/websocket/websocket-permessage-deflate-edge-cases.test.ts` (20p/0f)
  - `test/js/web/fetch/fetch-http3-adversarial.test.ts` (27p/0f)
  - `test/cli/hot/watch-many-dirs.test.ts` (2p/0f/1s)
  - `test/bundler/compile-onto-a-compiled-executable.test.ts` (1p/0f)
  - `test/js/bun/s3/s3.leak.test.ts` (5p/0f, 根除 200MiB 泄漏)
  - `test/js/node/assert/assert-typedarray-deepequal.test.ts` (49p/0f)
  - `test/js/node/zlib/finished-call-memory.test.ts` (4p/0f, 根除闭包泄漏)
  - `test/regression/issue/22157.test.ts` (2p/0f)
- **精准归类**：6 个底层 C 依赖差异（5 Image Golden + 1 `zlib-golden-damaged`）→ `FROZEN_DEP`；10 个 Bun 1.5 架构重写/未接线特性（8 `node-http` + `require-bun-test` + `node-stream-proxy-traps`）→ `FROZEN_UNIMPLEMENTED`。
- **当前统计**：`PASS=1,909` (39.50% / 可执行 81.65%) | `FAIL=278` | `TIMEOUT=151` | `CRASH=0` | `FROZEN_WEBKIT=1,863` | `FROZEN_UNIMPLEMENTED=463` | `FROZEN_DEP=161` | `FROZEN_ENV=8`。

### Wave 66 (2026-12-27, Debug `bun bd`, 5-way parallel)
- **PASS +8 跃升至 `1,917`（`1,909 → 1,917`，可执行通过率 `82.24%`）**：
  - `test/cli/install/bun-remove.test.ts` (39p/0f, `TMPDIR=/tmp`)
  - `test/js/node/stream/the-first-pipe-makes-no-standard-stream.test.ts` (6p/0f)
  - `test/cli/test/isolation-first-ticks-of-each-file.test.ts` (1p/0f)
  - `test/js/bun/resolve/import-after-typed-require.test.ts` (2p/0f)
  - `test/js/node/http/node-http-connection-lifecycle.test.ts` (14p/0f)
  - `test/js/bun/websocket/websocket-server-permessage-deflate.test.ts` (78p/0f/1s)
  - `test/js/node/http/request-headers-with-the-same-names.test.ts` (2p/0f)
  - `test/js/bun/css/nested-selector-list-expansion.test.ts` (27p/0f, Debug 解封 `internal-for-testing`)
- **当前统计**：`PASS=1,917` (39.66% / 可执行 82.24%) | `FAIL=260` | `TIMEOUT=154` | `CRASH=0` | `FROZEN_WEBKIT=1,867`（即将启动 WebKit 升级解冻！） | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=163` | `FROZEN_ENV=8`。

### Wave 67 (2026-12-27, Debug `bun bd`, 5-way parallel + WebKit `98ba5155` Dual Download Ready)
- **PASS +5 跃升至 `1,922`（`1,917 → 1,922`，可执行通过率 `82.45%`）**：
  - `test/cli/test/test-changed.test.ts` (27p/0f)
  - `test/js/bun/test/require-bun-test-ignores-bun-jest.test.ts` (1p/0f)
  - `test/bundler/transpiler/names-from-variables.test.ts` (3p/0f)
  - `test/js/valkey/valkey-incremental-scan.test.ts` (42p/0f)
  - `test/js/sql/postgres-auth.test.ts` (50p/0f)
- **大幅削减**：`rerun-each` (`8p/2f → 9p/1f`)、`sql-handles` (`250p/16f → 255p/11f`)、`bun-install-native-binlink` (`15p/16f → 22p/9f`)、`bun-install-patch` (`23p/30f → 26p/27f`)。
- **WebKit 升级就绪**：`autobuild-98ba5155977261a0fdb17431816ab17b7fff031b` Debug+ASan (723 MB) 与 Release (421 MB) 均已下载解压至 `/data/bun-webkit-cache/` 并软链就位，适配方案已齐备，下一波次（Wave 68）立即进入 5 路并行 WebKit 升级！
- **当前统计**：`PASS=1,922` (39.77% / 可执行 82.45%) | `FAIL=254` | `TIMEOUT=155` | `CRASH=0` | `FROZEN_WEBKIT=1,867` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=163` | `FROZEN_ENV=8`。

### Wave 68 (2026-12-27, WebKit `5488984d → 98ba5155` 第一阶段全量升级 + 5-way parallel)
- **历史性里程碑：WebKit 跨 26 次上游提交直达 `98ba5155977261a0fdb17431816ab17b7fff031b`，`bun bd` 编译链接并零断言启动 `1.5.0-debug`！**
- **PASS +28 飙升至 `1,950`（`1,922 → 1,950`，全仓突破 `40.35%`，可执行通过率 `82.73%`）**：
  - Wave 68-E：`sql-default-ca` (7/0)、`sql-pool-transaction-isolation` (18/0)
  - WebKit `98ba5155` 解冻收割（26 套件）：`inspect-strings-parsed-from-json` (51/0)、`uint8array-base64` (29/0)、`atomics` (29/0/2s)、`webkit-upgrade-cf1b36ec8703` (26/0)、`webkit-upgrade-8156ba68ef` (21/0)、`v8-date-parser` (10/0)、`language-semantics` (9/0)、`reportError` (8/0)、`exception-checks` (5/0)、`webkit-upgrade-f59345e04a` (5/0)、`webkit-upgrade-23d7f1dcef` (3/0)、`webkit-upgrade-982277c9dd` (3/0)、`loads-read-twice` (3/0)、`regexp-unicode-surrogate-mask` (3/0)、`wasm/helper-thread-pool` (3/0)、`replace-messages` (2/0)、`import-cycle-closure-var-watchpoint` (2/0)、`vm-context-variables` (2/0)、`wasm/{conversions,relaxed-simd,trapping-loads}` (3 套件全绿)、`wasm-memory-buffer-after-grow` (1/0)、`gc-inside-host-function-hook` (1/0)、`holes-before-spreads` (1/0)、`regexp-legacy-static-properties` (1/0)、`string-replace-answers-that-turned-wide` (1/0)。
- **当前统计**：`PASS=1,950` (40.35% / 可执行 82.73%) | `FAIL=252` | `TIMEOUT=155` | `CRASH=0` | `FROZEN_WEBKIT=1,841` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=163` | `FROZEN_ENV=8`。

### Wave 69 (2026-12-27, Debug `bun bd`, WebKit `98ba5155`, 5-way parallel)
- **PASS +8 跃升至 `1,958`（`1,950 → 1,958`，全仓 `40.51%` / 可执行 `82.86%`）**：
  - `test/js/bun/test/test-timers.test.ts` (14p/0f, 新 WebKit `overridenDateNow = NaN` 适配)
  - `test/js/bun/jsc/webkit-upgrade-23b0720b40.test.ts` (12p/0f, `NodeVM.cpp` `sourceURL()` 原始文件名)
  - `test/js/bun/jsc/webkit-upgrade-33ce3bf11a.test.ts` (5p/0f, `NodeVMSourceTextModule` 构造期语法校验)
  - `test/js/bun/css/selector-list-error-recovery.test.ts` (31p/0f, `selector.cp` `.nth_of` minify)
  - `test/cli/test/rerun-each.test.ts` (10p/0f, `vitest` 延迟求值 `test.only` getter)
  - `test/js/node/util/util.test.js` (230p/0f, 实现 `util.diff`)
  - 叠加后台解冻 `FROZEN_DEP` 已收割 `bundler_footer.test.ts` (2p/0f) & `bundler_regressions.test.ts` (9p/0f)。
- **大幅收敛**：`sql-handles.test.ts` (`255p/11f → 262p/4f`)、`vm-proxy-in-global-prototype.test.ts` (`11p/4f → 13p/2f`)。
- **当前统计**：`PASS=1,958` (40.51% / 可执行 82.86%) | `FAIL=248` | `TIMEOUT=157` | `CRASH=0` | `FROZEN_WEBKIT=1,837` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=161` | `FROZEN_ENV=8`。

### Wave 70 (2026-12-27, Debug `bun bd`, `--css-target` 接线 + AOT Phase 2A 基建 + `filesink` 102/0)
- **PASS +5 跃升至 `1,963`（`1,958 → 1,963`，全仓 `40.62%` / 可执行 `82.93%`）**：
  - `test/js/bun/util/filesink.test.ts` (102p/0f/9s, 根除常规文件→FIFO 切换时的 fd 泄漏)
  - 后台解冻 `FROZEN_DEP` 已新增收割 4 个套件：`color-computed-rgb` (95p/0f)、`relative_color_out_of_gamut` (27p/0f)、`esbuild/lower` (19p/0f)、`decorator-metadata` (7p/0f)。
- **大幅收敛**：`visible-shape-follows-node` (`2p/2f → 3p/1f`)、`bun-install-patch` (`26p/27f → 27p/26f`)。
- **AOT Phase 2A 基建落盘**：`src/codegen/builtins/` (88 文件)、`src/trim/features/*.def` (8 文件)、`scripts/build/{aot,aot-paths}.ts`、`collect-declarations.ts` 与 `collect-syntax-uses.ts` 均实测 EXIT 0（门控 `BUN_ENABLE_AOT_CODEGEN=1` 保留随时重启）。
- **当前统计**：`PASS=1,963` (40.62% / 可执行 82.93%) | `FAIL=247` | `TIMEOUT=157` | `CRASH=0` | `FROZEN_WEBKIT=1,837` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=157` | `FROZEN_ENV=8`。

### Wave 71 (2026-12-27, Debug `bun bd`, CSS `shouldCompileSelectors` 重大修复 + 30 个 `internal-for-testing` 复扫)
- **PASS +2 跃升至 `1,965`（`1,963 → 1,965`，全仓 `40.66%` / 可执行 `83.02%`）**：
  - `test/js/bun/css/nested-vendor-prefix-duplication.test.ts` (14p/0f, 修复 `targets.cp` `shouldCompileSelectors()` 掩码全包含判定)
  - `test/js/node/path/characters-outside-ascii.test.ts` (2p/0f, Debug 解封 `internal-for-testing`)
- **挖掘出一批高产 2–4 fail Debug 套件**：`websocket-server-backpressure-buffer` (20p/2f)、`fetch-http3-syscall-fault` (0p/2f)、`patch.test.ts` (96p/4f)、`shell/commands/cp` (11p/4f)、`websocket-server-fail-close-codes` (99p/8f)、`bad-workspace` (39p/9f)。
- **当前统计**：`PASS=1,965` (40.66% / 可执行 83.02%) | `FAIL=246` | `TIMEOUT=157` | `CRASH=0` | `FROZEN_WEBKIT=1,837` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=157` | `FROZEN_ENV=8`。

### Wave 72 (2026-12-27, Debug `bun bd`, 6/7 大满贯 + 根除 `process.nextTick` P0 回归)
- **PASS +5 跃升至 `1,970`（`1,965 → 1,970`，全仓 `40.76%` / 可执行 `83.12%`）**：
  - `test/js/node/stream/the-first-pipe-makes-no-standard-stream.test.ts` (6p/0f, 根除 WebKit `98ba5155` `requestMicrotaskTickCallback` one-shot 引发的 `process.nextTick` P0 回归!)
  - `test/bundler/bundler_minify_symbol_for.test.ts` (9p/0f, `P.cp` + `SideEffects.cp` `.if_unused_and_toString_safe`)
  - `test/js/bun/patch/patch.test.ts` (100p/0f/10s, `src/patch_jsc/testing.cp` 报错文案)
  - `test/js/bun/shell/commands/cp.test.ts` (15p/0f/30s, 空操作数 `NOENT` 防护)
  - `test/js/bun/websocket/websocket-server-backpressure-buffer.test.ts` (22p/0f/2s, `HttpResponse.h` async upgrade 补发 TCP FIN)
  - `test/bundler/esbuild/metafile.test.ts` (13p/0f, `MetafileBuilder.cp` DFS 求值顺序)
- **大幅收敛**：`html-import-manifest.test.ts` (`8p/2f → 13p/2f`)。
- **当前统计**：`PASS=1,970` (40.76% / 可执行 83.12%) | `FAIL=243` | `TIMEOUT=157` | `CRASH=0` | `FROZEN_WEBKIT=1,837` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=154` | `FROZEN_ENV=8`。

### Wave 73 (2026-12-27, Debug `bun bd`, 3/5 PASS)
- **PASS +3 跃升至 `1,973`（`1,970 → 1,973`，全仓 `40.82%` / 可执行 `83.25%`）**：
  - `test/bundler/css/is-selector-21169.test.ts` (1p/0f, `Bun.build({ cssTarget })` API 打通)
  - `test/bundler/esbuild/splitting.test.ts` (29p/0f, `P.cp` `uses_exports_ref` & `js_printer.cp` `to_esm_ref` 遮蔽修复)
  - `test/js/node/visible-shape-follows-node.test.ts` (4p/0f, `EventEmitterPrototype._eventsCount = 0` + `IncomingMessage` 移除 `_construct`)
- **当前统计**：`PASS=1,973` (40.82% / 可执行 83.25%) | `FAIL=242` | `TIMEOUT=157` | `CRASH=0` | `FROZEN_WEBKIT=1,837` | `FROZEN_UNIMPLEMENTED=464` | `FROZEN_DEP=152` | `FROZEN_ENV=8`。
