# CapBun v1.5.0 测试统计（2026-12-29 02:58 AEDT）

总计套件：**4833**（来源：`test/stats.db` `version='1.5.0'`）

| 状态 | 数量 | 占比 |
|---|---|---|
| `PASS` | 2313 | 47.9% |
| `FROZEN_WEBKIT` | 1626 | 33.6% |
| `FROZEN_UNIMPLEMENTED` | 467 | 9.7% |
| `FAIL` | 282 | 5.8% |
| `TIMEOUT` | 98 | 2.0% |
| `FROZEN_DEP` | 37 | 0.8% |
| `FROZEN_ENV` | 7 | 0.1% |
| `CRASH` | 3 | 0.1% |

## 按目录 Top 30 分布

| 目录 | PASS | FAIL | TIMEOUT | CRASH | FROZEN | 合计 |
|---|---|---|---|---|---|---|
| `test/aot/` | 182 | 0 | 0 | 0 | 1305 | 1487 |
| `test/js/bun/` | 546 | 74 | 15 | 1 | 41 | 677 |
| `test/js/node/` | 321 | 62 | 36 | 1 | 21 | 441 |
| `test/regression/issue/` | 427 | 1 | 0 | 0 | 3 | 431 |
| `test/cli/check/` | 17 | 0 | 0 | 0 | 264 | 281 |
| `test/js/web/` | 170 | 19 | 9 | 0 | 1 | 199 |
| `test/js/third_party/` | 117 | 2 | 1 | 0 | 0 | 120 |
| `test/cli/install/` | 74 | 32 | 6 | 0 | 3 | 115 |
| `test/bundler/` | 31 | 32 | 5 | 1 | 43 | 112 |
| `test/aot/engine/` | 0 | 0 | 0 | 0 | 109 | 109 |
| `test/js/sql/` | 84 | 2 | 3 | 0 | 1 | 90 |
| `test/internal/` | 19 | 3 | 0 | 0 | 35 | 57 |
| `test/napi/node-napi-tests/` | 54 | 1 | 0 | 0 | 0 | 55 |
| `test/internal/source-lints/` | 21 | 0 | 0 | 0 | 30 | 51 |
| `test/cli/run/` | 38 | 5 | 1 | 0 | 2 | 46 |
| `test/aot/runner-suites/` | 0 | 0 | 0 | 0 | 35 | 35 |
| `test/internal/builtins-table/` | 1 | 0 | 0 | 0 | 32 | 33 |
| `test/cli/lint/` | 14 | 0 | 0 | 0 | 18 | 32 |
| `test/bundler/transpiler/` | 17 | 9 | 0 | 0 | 2 | 28 |
| `test/cli/test/` | 17 | 2 | 3 | 0 | 3 | 25 |
| `test/js/first_party/` | 13 | 10 | 1 | 0 | 0 | 24 |
| `test/cli/` | 7 | 1 | 0 | 0 | 15 | 23 |
| `test/internal/trim/` | 0 | 0 | 0 | 0 | 22 | 22 |
| `test/bake/dev/` | 9 | 2 | 9 | 0 | 1 | 21 |
| `test/aot/builtins/` | 0 | 0 | 0 | 0 | 19 | 19 |
| `test/aot/cli/` | 2 | 0 | 0 | 0 | 15 | 17 |
| `test/bundler/trim-by-use/` | 0 | 0 | 0 | 0 | 16 | 16 |
| `test/cli/format/` | 9 | 0 | 0 | 0 | 7 | 16 |
| `test/js/deno/` | 16 | 0 | 0 | 0 | 0 | 16 |
| `test/aot/loader/` | 11 | 0 | 0 | 0 | 4 | 15 |
