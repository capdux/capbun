# CapBun (CP-Bun) 会话交接文档（`PROGRESS.md`）

> **交接时间**：2026-12-25 15:25 AEDT  
> **当前基线**：`cp-v1.4.5-green` 已打标推送；当前正处于 **Bun 1.5.0（方案 A：保留预编译 WebKit 1.3.14，先吸收全部非 WebKit 特性）Wave 0/1A** 推进期。  
> **历史交接归档**：`PROGRESS_H1.md`（2026-12-01 旧版）。  
> **单一测试事实源**：`test/stats.db`（WAL SQLite，通过 `python3 scripts/stats_db.py` 操作，自动生成 `test/stats.md`）。  
> **上游只读参考仓**：`../bun-ref`（已 checkout 至 `bun-v1.5.0`，`upstream` 指向 `oven-sh/bun.git`）。

---

## 4.1 当前阻塞与未完成项

1. **已合入源码、待构建二进制实测验收（`zig:check` 已 5/5 通过，尚未跑 `bun bd` / `build:release`）**：
   - **RFC 8305 Happy Eyeballs (`#48781`)**：已移植 `packages/bun-usockets/src/{loop_data.h,internal.h,loop.c,epoll_kqueue.c,socket.c,context.c}`、`src/uws_sys/InternalLoopData.{cp,zig}`、`src/bun_core/env_var.{cp,zig}`、`src/runtime/dns_jsc/dns.{cp,zig}`；`test/js/bun/dns/dns-interleave.test.ts` 尚缺 `#36295` 的 3 个 `bun:internal-for-testing` 测试钩子（`dnsCacheSeed`/`dnsIsAllLoopbackOfOneFamily`/`dnsIsLocalhostName`）。
   - **eMudhra 8 枚吊销 CA 拦截 (`#49797`)**：已合入 `packages/bun-usockets/src/crypto/blocked_spkis.cpp`，待验证 `test/js/node/tls/node-tls-cert.test.ts`。
   - **`Bun.cron` 1.5.0 全量对齐**：已合入 `src/runtime/api/cron_parser.{cp,zig}`、`src/runtime/api/cron.{cp,zig}`、`src/jsc/rare_data.{cp,zig}`、`src/bun.js.{cp,zig}`，待编译实测 `test/js/bun/cron/`（基线 183 pass / 45 fail，预计清零全部非 `Bun.ModuleGraph` 项）并写入 `test/stats.db`。
2. **Wave 1A 待实现核心新特性（设计蓝图已就绪，零 WebKit 1.5 依赖）**：
   - **`Bun.diff` (`#49291`)**：按 `--strict-raii` 落地 `src/text_diff/{vec,core,bit_rows,lines,tokens,patch,mod}.cp` + `src/runtime/api/DiffObject.cp` + `src/jsc/bindings/ErrorCode.ts` (`ERR_PATCH_DOES_NOT_APPLY`) + `BunObject.{cp,cpp,+exports.h}`，目标通过 `test/js/bun/diff/diff.test.ts`（1,489 行，已同步）。
3. **Wave 1B / Wave 2 待同步与收敛（方案 A 范围）**：
   - `test/stats.db` `v1.5.0` 当前状态：**`1,448` PASS（继承 `1.4.5`）**、**`1,834` `FROZEN_WEBKIT`**、**`1,551` PENDING（`656` 新增 + `895` 修改）**。
   - 待按子系统分批同步 `bun-v1.4.5..bun-v1.5.0` 的非 WebKit 修复：`packages/bun-usockets` / `bun-uws` 剩余 C/C++ 修复（见 `UPSTREAM_SYNC.md` 与 `#50441`/`#51082`/`#51075`/`#50838`/`#50452` 等）、HTTP/TLS/SQL/Bundler/Parser/CSS/Install/Archive/Image/Codec 等，并逐批用 `scripts/stats_db.py run` 入库。
4. **跨 AGY 在途工单**：
   - `task-bun-20261225-comptime-field-name`（`bun_agy -> cp_agy`）：`if (comptime ...)` 内访问 `field.name` 生成嵌套 `comptime` 触发 `zig ast-check` 报错；`dns.cp` 已绕过，待 `cp_agy` 结单后验收 `ack`。
5. **方案 B（延后项，待方案 A 全绿后启动）**：
   - 升级预编译 WebKit 至 `autobuild-98ba5155977261a0fdb17431816ab17b7fff031b`，解封 `1,834` 个 `FROZEN_WEBKIT` 测试（`--aot` / `--trim` / `--hardened-malloc` / `import source` / `Promise.allKeyed`）。
6. **反哺 `cp_agy` 生态（延后项，用户明确要求先在 `capbun` 全部测试通过后再沉淀）**：
   - 10 项纯算法/协议资产清单已登记于 `UPSTREAM_SYNC.md` 第四节。

---

## 4.2 已排除的死胡同（避坑记录）

1. **勿直接 `git apply` 上游 `packages/bun-usockets` 补丁**：1.5.0 将 `context.c`/`bsd.c`/`openssl.c`/`quic.c`/`udp.c` 重构为 C++ `.cpp` 并移除 `libuv`；本地仍为纯 C `.c` + `sweep_timer`，必须手工按纯 C 回移植（不可照搬 `us_fd_t` / `std::move`）。
2. **勿在本地 `cron` 移植上游 `JSC::TemporalCore` 时区桥接**：`TemporalCore` 属于 WebKit 1.5 新符号；本地 `src/jsc/bindings/bindings.cpp:6198-6255` 已通过 ICU (`Bun__CronTz__open`/`close`) 实现零 WebKit 1.5 依赖时区支持，务必保留。
3. **勿删除 `vendor/` C 依赖或 `patches/`**：上游 1.5.0 删除了 14 个 C 依赖（改为 Rust workspace crate），`capbun` 暂保留原有 C 依赖，仅选择性回移植有效修复与补丁，切勿误删。
4. **勿把 `run-autoinstall.test.ts` 的 `take no memory` 误判为内存泄漏**：孤立运行 `peak()`/`peak("-i")`/`peak("--no-install")` 差值仅 `-4KB~+86KB`；全量 `describe.concurrent` 下 12–15MiB 抖动源于并发子进程 `ru_maxrss` 竞争，使用 `--max-concurrency=1` 稳定 **300 pass, 1 skip, 0 fail**。
5. **勿在未升级 WebKit 前死磕 `coverage.test.ts` 剩余 5 项**：`lcov coverage reporter` (`demo1.ts` `FNF:0` 快照随 `698a18b380c` WebKit 更新)、`Bun.ModuleGraph`、`node:inspector` Coverage、`rejected await`、`using` 栈帧均属预编译 WebKit 1.3.14 边界。
6. **勿用 `cpc_brief.py ... && bun run zig:check` 串联超 1.2x 的历史大 `.cp` 文件**：`cpc_brief.py` 在 `ratio_ok=False` 时退出码为 1（即使 `cpc` + `ast-check` PASS），应分开执行。

---

## 4.3 关键约定与约束（均已固化进 `GEMINI.md` 第 18 条与 `UPSTREAM_SYNC.md`）

1. **方案 A 优先**：先保留预编译 WebKit 1.3.14 完成全部非 WebKit 1.5.0 特性吸收与测试收敛，完成后再升级 WebKit 解决 `--aot` 等强依赖项。
2. **先测试通过、后沉淀 CP 生态**：严禁提前向 `cp_agy` 推送未在 `capbun` 跑通测试的资产。
3. **多版本 `test/stats.db` 单一事实源**：所有测试进度用 `scripts/stats_db.py run|record|summary|diff|report` 管理，禁止手工编辑 `test/stats.md`；提交 `test/stats.db` 前执行 `PRAGMA wal_checkpoint(TRUNCATE)`。
4. **Safe CP `--strict-raii` 门禁（`syntax-20261221-safe-cp-strict-raii`）**：新增与重构 `.cp` 模块使用 `/data/dev/cp/cap/bin/cpc brief --strict-raii` 校验 `raw_alloc=0, zig_unmanaged=0`（底层分配隔离在 `unsafe {}` 并封装 `~init()`，例如 `src/text_diff/vec.cp`）。
5. **保护本地账本**：`scripts/upstream_sync.py sync-tests` 已内置 `--exclude=stats.md --exclude=stats.db* --exclude=stats_v*.md`。

---

## 4.4 下一步行动（Next Step）

新会话启动后，按以下顺序立即执行：
1. **检查 `agy-comm` 队列**：执行 `python3 /root/.agy/comm/task_queue.py unacked --agent bun_agy --json`（确认 `task-bun-20261225-comptime-field-name` 是否已结单）。
2. **编译并验收已合入的 Wave 1A 改动**：
   - 运行 `bun bd test test/js/bun/cron/ --timeout=15000` 与 `bun bd test test/js/node/tls/node-tls-cert.test.ts --timeout=15000`；
   - 若 `cron/` 全部非 `Bun.ModuleGraph` 用例转绿，用 `python3 scripts/stats_db.py run test/js/bun/cron/*.test.ts --version 1.5.0` 入库并刷新 `test/stats.md`。
3. **启动双路 `research` 子智能体并行推进**：
   - 路 1：实现 **`Bun.diff`**（新建 `src/text_diff/{vec,core,bit_rows,lines,tokens,patch,mod}.cp` + `src/runtime/api/DiffObject.cp`，全程用 `cpc brief --strict-raii` 校验，跑通 `test/js/bun/diff/diff.test.ts`）；
   - 路 2：补齐 `dns-interleave.test.ts` 的 3 个 `bun:internal-for-testing` 钩子（`#36295`）并排查下一批 `1.5.0` `modified` 测试失败簇（如 `bun-serve-headers`/`serve-http2`/`serve-http3` `#50441`）。

---

## 4.5 经验总结

1. **差异驱动 + SQLite 建账极大削减无效测算**：`bun-v1.5.0` 暴涨至 `4,833` 个测试文件，通过 `stats_db.py seed-version` 自动继承 `1,448` 个未变绿文件并预标 `1,834` 个 `FROZEN_WEBKIT` 后，真实工作面瞬间收窄到 `1,551` 个文件。
2. **双路 `research` 只读调研 + 主智能体集中编码与攒批编译**：调研子智能体只产出精确行号与 CP 补丁、不触碰构建目录，彻底消除 `bun-debug` 踩踏与长上下文膨胀；主智能体一次批量 `edit_file` + `cpc_brief.py` + `zig:check` 验证后再统一编译，效率最高。
3. **发现 `cpc` 缺陷第一时间提炼最小复现并提单**：不要只绕过不提单（如 `task-bun-20261215-enum-tostring`、`task-bun-20261225-comptime-field-name`），反哺上游编译器能根除后续全仓同类坑。
4. **C/C++ 结构体跨边界务必核对 ABI**：修改 `packages/bun-usockets/src/internal/loop_data.h` 时，同步保持 `src/uws_sys/InternalLoopData.cp` 字段顺序与类型 100% 一致（无条件声明跨平台指针字段）。

---

## 4.6 其他省 Token / 提效技巧（已同步写入 `GEMINI.md`）

1. **`cpc` 高频语法避坑**：`from` 是 CP 保留字（参数改用 `from_dt`）；`if (comptime ...)` 内访问 `field.name` 先绑定 `const fname = field.name;`；只读 `union(enum)` 方法省略 `*_`；循环用外部计数器 `let i: usize = 0;` 替代双变量 `for (item, i of ...)`；新建模块优先用 `vec.cp` 隔离 `unsafe {}` 分配器以一次性过 `--strict-raii`。
2. **WAL SQLite 提交前 Checkpoint**：每次 `git commit` 含 `test/stats.db` 前先执行 `PRAGMA wal_checkpoint(TRUNCATE)`，确保单文件自包含且无 `-wal`/`-shm` 脏状态。
3. **重型测试隔离规范**：大内存/多进程测试始终包裹在 `systemd-run --scope --collect --slice=agy.slice -p MemoryMax=16G -p TasksMax=128`（`run-autoinstall` / `fs.test.ts` 按需 `TasksMax=1024`）中执行，绝不拖垮宿主机。
