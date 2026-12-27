# CapBun (CP-Bun) 会话交接文档（`PROGRESS.md`）

> **交接时间**：2026-12-28 02:33 AEDT  
> **最新已提交推送 HEAD**：`f91a11c4ab7`（`main` → `origin/main`）  
> **历史交接归档**：`PROGRESS_H1.md`（2026-12-01）、`PROGRESS_H2.md`（2026-12-25）  
> **单一测试事实源**：`test/stats.db`（WAL SQLite，已 `wal_checkpoint(TRUNCATE)`）  
> **当前 `v1.5.0` 全仓测试状态（4,833 总套件，CRASH = 0）**：
> - **`PASS`**: **`2,213`**（**45.79%**，其中 `test/aot/` 已通过 **`198 / 1,774`** = **11.16%**；`test/aot/resolver/` **11/11 全清**，纯 `describeCodeGraph` `test/aot/loader/` **11/11 全清**）
> - **`FROZEN_WEBKIT`**: **`1,639`**（含 `test/aot/` 1,576 个）
> - **`FROZEN_UNIMPLEMENTED`**: **`464`**
> - **`FAIL`**: **`188`**（已从 217 降至 188）
> - **`TIMEOUT`**: **`171`**
> - **`FROZEN_DEP`**: **`150`**
> - **`FROZEN_ENV`**: **`8`**

---

## 4.1 当前阻塞与未完成项

1. **未提交的在途修改 — Wave 144 Batch E（代码已写完且 `cpc --lib` + `ast-check` 已过，因服务器重启中断了最终 `bun bd` 与复测）**：
   - 涉及 14 个文件（7 对 `.cp`/`.zig`）：
     - `src/cli/test_command.{cp,zig}`、`src/cli/test/parallel/runner.{cp,zig}`（`bun test --cpu-prof*` 启停/flush/worker 转发，修复 `test/cli/run/cpu-prof.test.ts` 4 项失败）；
     - `src/runtime/webcore/Request.{cp,zig}`、`src/runtime/webcore/fetch.{cp,zig}`、`src/runtime/webcore/fetch/FetchTasklet.{cp,zig}`、`src/http/AsyncHTTP.{cp,zig}`、`src/http/http.{cp,zig}`（自定义 HTTP 方法如 `"LIST"` 与 301/302/303/307/308 重定向，修复 `test/js/web/fetch/fetch-redirect.test.ts` 5 项失败 + `fetch-args.test.ts` 非字符串/相对 URL 报错 3 项失败）。
   - 最后一次编译仅余 `runner.cp:392` 的 `@tagName(loader)` 问题，**已修为 `@tagName(loaders.loaders[i])` 并通过 `cpc --lib` + `ast-check`**，待新会话直接 `BUN_ENABLE_AOT_CODEGEN=1 bun bd` 验证并提交！
   - 另待复测入库的 bonus 绿套件：`test/js/bun/jsc/not-iterable-messages.test.ts`（`--timeout=20000` 6/0 PASS）。
2. **Wave 140/141 遗留待跟进的小尾项**：
   - `test/cli/install/migration/migrate.test.ts`：已消除 `reached unreachable code` panic，待放宽超时/核对快照；
   - `test/cli/test/coverage.test.ts`：`a backslash separates in --coverage-dir` 仍有 `cv\r` 需查 `reports_directory` 二次建目录点；
   - `test/js/node/process/process-stdio.test.ts`：已从崩溃跃升至 **54p/2f（109 skip）**，仅剩 `_handle.ref/unref` 2 项超时；
   - `test/js/web/fetch/fetch-preconnect.test.ts`（21p/1f）、`test/js/bun/http/serve-epoll-add-fail.test.ts`（7p/1f）。
3. **AOT 4 阶段真实管线尚未完全打通**：
   - 纯 Safe CP `src/aot/emit/ast_lower.cp`（Batches 1–10 全部 `EXEC_RC=0`、ASan clean）已覆盖绝大多数现代 JS/TS 语法（变量/TS 类型/控制流/`try...catch...finally`/`function`/箭头函数/默认参数/正则/`this`/`class`+`get`/`set`+`extends`/`super`+字段初始化/解构/`...` 展开/模块级闭包捕获/可选链 `?.`/逻辑赋值/位运算/`for...of`/`for...in`/`export`），**但 `src/aot/compile.cp` 的 `runFrontEnd()` 4 阶段 `load/bind/lower/link` 仍为空占位，尚未与 `ast_lower.cp` 整合替换**。
4. **已知非 CP / 上游差距簇（暂缓深挖）**：
   - 5 个全量 TS 类型检查器查询套件（`test/aot/checker-queries-{calls,diagnostics,narrowing,shapes,types}.test.ts`）需要完整 TS 类型检查引擎；
   - `test/aot/builtins/`（19 个）依赖 `Source/JavaScriptCore/aot/builtins/generator`；
   - `runtime-transpiler`（Annex B）、`vm-proxy-in-global-prototype`、`inspect-error`（WebKit 列号）、`webp-rules`/`jpeg-rules-progressive`/`png-rules-image`/`zstd-golden`（C 库 vs Rust）、`bun-serve-html-hot-reload-drop`（宿主机 `inotify` 配额 128）、`visible-surface`（API 快照）、`sql-handles`（未实现 `copyStream`）、`macros-beside-tests`（缺 `expect.getState`）、11 个 `node-http-*` 上游重构簇。
5. **跨 AGY 队列**：`python3 /root/.agy/comm/task_queue.py unacked --agent bun_agy --json` 当前为 **`[]`**（无未 ack 工单）。

---

## 4.2 已排除的死胡同（避坑记录）

1. **`test/aot/` `<6KB` 轻量盲扫池已耗尽**：Batch 12（`/data/bun-tmp/w142_aot_harvest.jsonl`，100/100 跑完）实测 **`0` 个新增真实 PASS**、5 个 0-test、16 FAIL、**79 TIMEOUT**。**禁止继续派发 Batch 13 盲扫 `<6KB` 池**。
2. **勿在 `src/js_parser/ast/{Symbol,skipTypescript,P}.cp` + `LinkerContext.cp` 上重复实验 Wave 143 的装饰器元数据补丁**：该补丁虽修 4 个用例，但在 `type-export.test.ts` `can be from "bun"` 上引发 `Internal error: JS parser tried to load an invalid name from a Ref` panic（已回退）。
3. **勿在 `src/codegen/generate-jssink.ts` 的 `initializeProperties` 重复 `putDirect(constructor)`**：`JSC::LazyClassStructure::Initializer::setConstructor` 会自动添加 `constructor`，重复添加触发 `ASSERTION FAILED: !JSC::isValidOffset(...)`。
4. **勿把 `pass_count == 0 && fail_count == 0` 的跳过/空套件计入 `test/stats.db` 的 `PASS`**。
5. **勿在 `src/aot/emit/ast_lower.cp` 省略 `NameClass` 或在非入口块缓存 `global_this_val`**：前者报 `string N has the wrong name class`（`kind=13`），后者报 SSA 支配错误（`kind=59`）。
6. **勿让 `BUN_AOT_LENIENT_MISSING=1` 删除 `HostRole` 声明**：必须保留占位使 `builtinTableNamedBuiltins[]` 精确为 1,243 项，否则 `UndeclaredNativeCode(1242)` 越界 SIGABRT（`exitCode=134`）。
7. **勿直接 `git add -A` 或 `git checkout -- .`**：仓内有 500+ 历史无关修改文件，只暂存当波精确文件。

---

## 4.3 关键约定与约束（均已写入 `GEMINI.md` 第十二节 第 20 条）

- 严格 `<= 2` 路子智能体并行 + 单文件串行测试（`TMPDIR=/data/bun-tmp BUN_TMPDIR=/data/bun-tmp BUN_DEBUG_QUIET_LOGS=1` + `start_new_session=True` + 临时日志文件 + `os.killpg` 超时清理）。
- 子智能体不跑 `bun bd`、不碰 git、`test/stats.db` 与 `/data/dev/cp/cpc/src`；统一由主智能体 `BUN_ENABLE_AOT_CODEGEN=1 bun bd`（不设超时）编译验证与原子提交推送。
- 所有 `cpc --lib` + `vendor/zig/zig ast-check` 通过后清理 `*.zig.map`，严禁 `zig {}`/`var`/`.@"0"`/`*anyopaque`。
- 详尽清单见 `GEMINI.md` 第 20 条 (a)–(g)。

---

## 4.4 下一步行动（Next Step）

新会话启动后，按以下顺序立即衔接：
1. **编译并验收已就绪的 Wave 144 Batch E（14 个未提交文件）**：
   ```sh
   TMPDIR=/data/bun-tmp BUN_TMPDIR=/data/bun-tmp BUN_ENABLE_AOT_CODEGEN=1 bun bd --version
   ```
   然后串行验证并更新 `test/stats.db`（目标 **+4 PASS**，`FAIL` 188 → **184**）：
   - `test/cli/run/cpu-prof.test.ts`
   - `test/js/web/fetch/fetch-redirect.test.ts`
   - `test/js/web/fetch/fetch-args.test.ts`
   - `--timeout=20000 test/js/bun/jsc/not-iterable-messages.test.ts`
   验收通过后仅 `git add` 这 14 个文件 + `test/stats.db` + `SESSION/CHANGELOG/DEVLOG.md`，提交推送。
2. **双路继续推进（`<= 2` 子智能体）**：
   - **路 1（AOT 真实管线）**：将 `src/aot/compile.cp` 的 `runFrontEnd()`（`load/bind/lower/link`）与 `ast_lower.cp` 增量桥接，逐步解锁 `test/aot/` 中依赖多模块/IR 的剩余套件；
   - **路 2（`FAIL = 184` 与 `TIMEOUT = 171` 定点清零）**：先收尾 `fetch-preconnect`（21p/1f）、`serve-epoll-add-fail`（7p/1f）、`process-stdio`（54p/2f），再批量排查 `TIMEOUT = 171` 中可通过 Release 或小修复回收的用例。

---

## 4.5 经验总结

1. **按共享根因簇攻坚 ROI 最高**：补齐 `bun:internal-for-testing` 的 `describeCodeGraph` + 修好 `Parser` `macro_context` 与 `resolver.cp` 6 处合规缺陷后，一口气将 `test/aot/resolver/`（11/11）和纯图 `test/aot/loader/`（11/11，含 `folded-imports` 69/0）双双 100% 清零！
2. **用 `BUN_ENABLE_AOT_CODEGEN=1 bun bd` 配合纯 CP 增量迭代极快**：单纯改 `.cp` + `bun bd` 增量编译链接仅需 **~1m10s**，改 C++ 仅需 **~35s**，完全支撑高频“修复 → 构建 → 实测 → 原子提交”闭环。
3. **二分法定位 AOT 语义报错立竿见影**：如 `w129_aot_batch6.js` 拆成 `bitwise`/`forof`/`delete` 后 39 秒即锁定 `"length"` 的 `NameClass` 硬编码 Bug，`w127` 拆出 `sq` 后秒定位 `parseAssign` 未排除 `=>`。
4. **第一时间回退引发新崩溃的补丁**：Wave 143 验证及时拦截 `type-export` 的无效 Ref panic 并回退，保证了 `main` 分支始终 `CRASH = 0`。

---

## 4.6 其他省 Token / 提效方法（已写入 `GEMINI.md` 第 20 条）

- `test/aot/` `<6KB` 盲扫已耗尽，果断切换回“根因簇修复”避免空烧 Token；
- 提交前固定检查 `unacked` 队列、`PRAGMA wal_checkpoint(TRUNCATE)`、精准 `git add`（排除 500+ 历史脏文件）；
- 所有子智能体汇报严格限定输出“文件清单 + 校验结果 + 精确复测命令”，主智能体不轮询子智能体、只等消息唤醒。
