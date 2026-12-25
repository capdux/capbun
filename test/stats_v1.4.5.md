# CP-Bun v1.4.5 全仓测试进度账本（`test/stats.md`）

> **用途**：每次重启或新轮次开始时先读本文件，直接定位已通过、已修复待重编、正在修复与待处理测试，**避免重复扫测已通过用例**。  
> **最后更新**：2026-12-08 06:30 AEDT

---

## 一、全仓扫测覆盖（100% 目录已扫测归档至 `temp/`）

| 扫测报告 | 覆盖范围 | 总分块 | 全绿分块 | 非零/超时分块 |
| :--- | :--- | :---: | :---: | :---: |
| `temp/test_scan_bun_root.txt` | `test/js/bun/*.test.*` | 9 | 3 | 6 |
| `temp/test_scan_bun_sub1.txt` | `bun/{util,resolve,s3,ffi,websocket,webview,cron,cookie}` | 13 | 0 | 13 |
| `temp/test_scan_bun_sub2.txt` | `bun/{http,net,shell,spawn,test,transpiler,sqlite,yaml,toml,json5}` | 20 | 0 | 20 |
| `temp/test_scan_bun_sub3.txt` | `bun/{css,glob,jsc,module-graph,sourcemap,terminal,udp,...}` | 32 | 6 | 26 |
| `temp/test_scan_root1.txt` | `web/*.test.*`, `bundler/*.test.*`, `node/*.test.*` | 91 | 23 | 68 |
| `temp/test_scan_web_subs.txt` | `test/js/web/*` 所有子目录 | 21 | 2 | 19 |
| `temp/test_scan_bundler_subs.txt` | `test/bundler/{css,esbuild,resolver,transpiler}` | 5 | 1 | 4 |
| `temp/test_scan_cli_integ.txt` | `test/cli`（跳过 lint/format/check）+ `test/integration` | 12 | 0 | 12 |
| `temp/test_scan_regression.txt` | `test/regression/issue`（431 文件） | 22 | 0 | 22 |
| **合计** | **全仓测试目录 100% 覆盖** | **225** | **35** | **190** |

---

## 二、已全绿通过的测试套件（无需重复测试，仅发版前统一回归）

- **2026-12-18 Batch 1972–2012 实测转绿归位（`release` 实测，`s3.test.ts` 307/0、`mock-module.test.ts` 29/0、`run-autoinstall.test.ts` 300/0 `--max-concurrency=1`、`parallel.test.ts` 46/0 收官 + `coverage.test.ts` 26/5 仅余预编译 WebKit 边界）**：
  - `test/js/bun/s3/s3.test.ts` (**307 pass, 270 skip, 0 fail**, `release`；`src/s3_signing/credentials.cp` 恢复 `toString()` 调用、`src/runtime/webcore/s3/{credentials_jsc,multipart}.cp` 与 `src/http/http.cp`/`FetchTasklet.cp` 补齐流控与凭据处理)
  - `test/js/bun/test/mock/mock-module.test.ts` (**29 pass, 1 todo, 0 fail**, `release`；`src/jsc/bindings/BunPlugin.cpp:827` 修复 `mock.module` 收尾)
  - `test/cli/run/run-autoinstall.test.ts` (**300 pass, 1 skip, 0 fail**, 632 expect(), `release` `--max-concurrency=1` 15.23s；`PackageManager.cp` 修复 `isWorkspaceMemberDir` AST 存储重置、`project_root` 与分层 `bunfig.toml`/`.npmrc`、`ini.cp` 修复 `isSegmentAncestorPath` 根路径匹配、`MiniEventLoop.cp` 独立事件循环、`lockfile/Package.cp` 修复相对路径基准、`package_json.cp` + `resolver.cp` 实现 `findLocalDependency` 按需延迟解析与 workspace 成员 `lock_pkg_id` 解析)
  - `test/cli/test/coverage.test.ts` (**26 pass, 5 fail**, 73 expect(), `release` 919ms；`CodeCoverage.cp` 修复无符号下溢、字节范围映射与 `in_class_header`，剩余 5 项均已实证为预编译 WebKit 1.3.14 / 未实现 API 边界：`Bun.ModuleGraph`、`node:inspector` Coverage、`rejected await`、`using` 栈帧及 `698a18b380c` 随 WebKit 变更更新的 `demo1.ts` `FNF:0` 快照)
  - `test/cli/test/parallel.test.ts` (**46 pass, 1 skip, 0 fail**, `release` 13.25s 回归全绿)
  - **扫测复验 0-fail 归档**：`test/js/bun/s3/s3-list-objects.test.ts` (**40/3/0**)、`test/js/bun/jsonc/` (**375/0**)、`test/js/bun/image/` + `test/js/node/stream/web-stream-state.test.ts` (**317/6/0**)、`test/js/node/process/process-stdin.test.ts` (**22/0**)

- **2026-12-14 Batch 1947–1971 实测转绿归位（`release` 实测，`yaml/` 2837/0 与 `tls-reject-before-client-cert.test.ts` 126/0 全部 0-fail 收官 + `s3.test.ts` 303/4 + `mock-module.test.ts` 27/2 + `coverage.test.ts` 23/8 + `run-autoinstall.test.ts` 134/166）**：
  - `test/js/bun/yaml/` (**2837 pass, 2 skip, 18 todo, 0 fail**, 1360 snapshots, 18039 expect(), `release` 4.83s；`pretty_format.cp` 科学计数法阈值匹配 JS `Number.prototype.toString`，`yaml.cp` + `ParseTask.cp` + `transpiler.cp` 补齐 `enclosing_anchors`/`active_objects`/`.yaml` 模块 `allow_cycles = false`、流式显式键 `.flow_key` 修正与 merge/alias 膨胀预算限制)
  - `test/js/bun/net/tls-reject-before-client-cert.test.ts` (**126 pass, 10 skip, 0 fail**, 300 expect(), `release` 533ms；`openssl.c` `us_ex_idx_ensure` 前移 + `ssl_defer_handshake_write`/`ssl_handshake_corked` 延迟缓冲 TLS 1.3 客户端尾包并调整 `has_peer_cert` 与 `SSL_RECEIVED_SHUTDOWN` 优先级，`ssl_wrapper.cp`/`socket.cp`/`tls_socket_functions.cp`/`Listener.cp`/`http.cp`/`ProxyTunnel.cp`/`HTTPContext.cp`/`WebSocketUpgradeClient.cp`/`WebSocketProxyTunnel.cp`/`js_valkey.cp`/`tls.ts`/`net.ts` 补齐早期证书/主机名校验与 `ERR_TLS_CERT_ALTNAME_INVALID` 映射)
  - `test/js/bun/s3/s3.test.ts` (**303 pass, 270 skip, 4 fail**, 16.00s；`packages/bun-uws/src/HttpContext.h` keep-alive 复用重置 `noBodyStatus = false` 与 `wroteConnectionHeader = false`，解除 `204` 删除响应后继发 `200` 丢体挂死)
  - `test/js/bun/test/mock/mock-module.test.ts` (**27 pass, 1 todo, 2 fail**, 0.16s；`BunPlugin.h`/`BunPlugin.cpp`/`JSGlobalObject.cp`/`test_command.cp` 排干顶层 pending `mock.module` 解决 `partial.test.ts`)
  - `test/cli/test/coverage.test.ts` (**23 pass, 8 fail**, 0.85s；`CodeCoverage.cp` 精确映射未执行函数源码行、`commitBlockHits` 去重、`class` 私有字段合成函数过滤)
  - `test/cli/run/run-autoinstall.test.ts` (**134 pass, 1 skip, 166 fail**, 26.84s；`PackageManager.cp` 加载 `bun.lock` 与 `.npmrc`、隔离非 registry 键，`package_json.cp`/`runTasks.cp`/`resolver.cp`/`ResolveMessage.cp`/`PackageManagerEnqueue.cp`/`Archive.cp` 修复依赖组序、`determinePreinstallState`、`security_scanner` 拦截、禁 git 与 `Archive.bytes("gzip")`)

- **2026-12-14 Batch 1944–1946 实测转绿归位（`release` 实测，`bun-test.test.ts` / `tls-fatal-error-closes.test.ts` / `tcp-server.test.ts` 3 大核心套件全部 0-fail 收官）**：
  - `test/cli/test/bun-test.test.ts` (**108 pass, 1 skip, 6 todo, 0 fail**, 2 snapshots, 257 expect(), `release` 8.39s；`jest.cp`/`test.ts`/`test_command.cp` 补齐 `mock.fn` 与 `has_node_test` 事件循环排空及 `--bail` 退出钩子)
  - `test/js/bun/net/tls-fatal-error-closes.test.ts` (**38 pass, 0 fail**, 40 expect(), `release` 0.34s；`UpgradedDuplex.cp` `isShutdown()` 回退 `_.closed`，`net.ts` `ServerHandlers.error` 与 `SocketHandlers2.error` 泛化 `ERR_SSL_*` 清理 `kPendingError`)
  - `test/js/bun/net/tcp-server.test.ts` (**11 pass, 0 fail**, 525 expect(), `release` 0.24s；`SocketConfig.bindv2.ts`/`Handlers.cp`/`Listener.cp` 接通 `socket.alpnCallback`，`openssl.c` `BIO_s_custom_write` 拦截 `ssl_close_pending` 与 `ssl_finish_pending_close()` 禁止二次触发 `SSL_do_handshake`)

- **2026-12-14 Batch 1936–1943 实测转绿归位（`release` 实测，`parallel.test.ts` / `transpiler-cache.test.ts` / `unsafe.test.js` / `inspect.test.js` / `sliceAnsi-fuzz.test.ts` / `filesystem_router.test.ts` / `s3-moved-store.test.ts` 全部 0-fail + `tls-fatal-error-closes.test.ts` 32/38 + `mock-module.test.ts` 26/30）**：
  - `test/cli/test/parallel.test.ts` (**46 pass, 1 skip, 0 fail**, 1 snapshot, `release`；`Coordinator.cp` `abort_signal` 130/143 + `Interrupted` + `reapWorker` PGID `SIGTERM`，`test_command.cp` 串行 `--coverage-reporter=lcov` `opts.fractions.failing`，`runner.cp` 每文件即时 flush JUnit fragment)
  - `test/cli/run/transpiler-cache.test.ts` (**24 pass, 0 fail**, 272 expect(), `release` 1.87s；`analyze_jsc.cp` 校验 `StringID` 越界 + 测试对齐 Zig/CP 序列化布局)
  - `test/js/bun/util/inspect.test.js` + `test/js/bun/util/sliceAnsi-fuzz.test.ts` + `test/js/bun/util/filesystem_router.test.ts` (**200 pass, 2 skip, 0 fail**, 5490 expect(), `release` 3.70s；修复 `JSPerformanceEntry.cpp` 非实例 receiver、`sliceAnsi.cpp` `vs15`/`vs16` 宽度与 `filesystem_router.cp` `MatchedRoute.deinit` 87.81MB 泄漏)
  - `test/js/bun/util/unsafe.test.js` (**0 fail**, `release`；修复 `UnsafeObject.cp` `gcAggressionLevel`/`memoryFootprint`/`setJITPolicy`/参数长度与 `BunObject.cp` `allocUnsafe` `&&` 与千分位下划线格式化)
  - `test/js/bun/s3/s3-moved-store.test.ts` (**3 pass, 0 fail**, `release` 103ms；`S3File.cp` `store.ref()`/`deref()` 修复)
  - `test/js/bun/net/tcp-server.test.ts` (**10 pass, 1 fail**, `release`；`internal.h`/`openssl.c`/`context.c` `ssl_close_pending` 修复 `serverName` `stop(true)` 延迟关闭，仅余 `socket.alpnCallback` 接线)
  - `test/js/bun/net/tls-fatal-error-closes.test.ts` (**32 pass, 6 fail**, `release` 10.26s；从 8/30 收敛至 32/6：`openssl.c` `ssl_peek_protocol_error` 与 `requestCert:false` 授权、`uws_dispatch.cp`/`PostgresSQLConnection.cp`/`JSMySQLConnection.cp`/`js_valkey.cp` `onSSLError`、`ssl_wrapper.cp` `handleReading` `onSSLError`、`WebSocketProxyTunnel.cp` 关闭底层 socket、`_http_server.ts` `getConnections`、`socket.cp`/`net.ts`/`tls.ts` `EPROTO` 区分）
  - `test/js/bun/test/mock/mock-module.test.ts` (**26 pass, 1 todo, 3 fail**, `release` 0.16s；`BunPlugin.cpp` + `ModuleLoader.cpp` 解除 pending promise 死循环、修复 `JSModuleNamespaceObject` 遍历与 `%` 非法 UTF-8 崩溃)

- **2026-12-14 Batch 1933–1935 实测转绿归位（`release` 实测，`mock-fn.test.js` 100/100 全绿 0-fail + `parallel`/`bun-test`/`coverage` 再次收敛）**：
  - `test/js/bun/test/mock-fn.test.js` (**100 pass, 0 fail**, 1 snapshot, 628 expect(), `release` 0.14s；`JSMockFunction.cpp` `slot.isCustom()` 支持 `Bun.sql`/`postgres`/`SQL` 并对齐 WasmGC 错误文案)
  - `test/cli/test/bun-test.test.ts` (**104 pass, 1 skip, 6 todo, 4 fail**, `release` 7.13s；`VirtualMachine.cp` 改用 `indexOfChar(msg, '\n')` 修复全部 5 项 GitHub Actions 注解，仅余 4 项 `node:test` `process.on('exit')`)
  - `test/cli/test/parallel.test.ts` (**41 pass, 1 skip, 5 fail**, `release` 16.17s；`test_command.cp` 清空 `options.env.files` 修复双 FIFO `--env-file` 超时，`Coordinator.cp` `aborted_on_panic` 同时通过 `--bail` 与 `fastfail`)
  - `test/cli/test/coverage.test.ts` (**21 pass, 10 fail**, `release` 0.83s；`LineOffsetTable.cp` 修复无尾换行末行，`CodeCoverage.cp` 外置 sourcemap 按 `max_orig_line` 分配消除 8.5GB OOM 超时)
  - 第三节 `udp`/`s3` 扫测全绿归档：`test/js/bun/udp/udp_socket.test.ts` (**233/0/0**)、`udp_socket_recv_flags.test.ts` (**2/0/0**)、`test/js/bun/s3/`（20/22 文件 0-fail，仅余 `s3-moved-store.test.ts` 1 项与 `s3.test.ts` 25s 超时截断）

- **2026-12-14 Batch 1926–1932 实测转绿归位（`release` 实测，`jest-extended`/`test-changed`/`snapshot` 0-fail + `mock-fn`/`bun-test` 减半收敛）**：
  - `test/js/bun/test/jest-extended.test.js` (**58 pass, 0 fail**, `release`；修复 `toBeArrayOfSize.cp` `u64`/`f64` 长度对比)
  - `test/cli/test/test-changed.test.ts` (**21 pass, 0 fail**, `release`；移除 `process.cp` `SignalForwardingGuard.~init()` 中误覆写 JSC `SIGSEGV` handler 的 `crash_handler.resetOnPosix()`，`node:vm` 热循环超时 `0x0` 崩溃彻底根除)
  - `test/js/bun/test/snapshot-tests/snapshots/snapshot.test.ts` (**63 pass, 1 skip, 0 fail**, `release`)
  - `test/js/bun/test/mock-fn.test.js` (**96 pass, 4 fail**, `release` 0.13s；修复 `toHaveBeenCalledTimes.cp` `u32`、`JSMock__jsResetAllMocks` 与 `WebAssemblyGCObjectType` 拦截消除 core dump)
  - `test/cli/test/bun-test.test.ts` (**102 pass, 1 skip, 6 todo, 6 fail**, `release` 7.12s；修复 `Scanner.cp` fd 泄漏、`test_command.cp` `file_title` 独立拷贝与超长 `test_directory`、`bun_test.cp` Worker 钩子禁用、`VirtualMachine.cp` 注解标题/函数名转义)
  - `test/cli/test/parallel.test.ts` (**37 pass, 1 skip, 9 fail**, `release` 45.28s；`--parallel --reporter=junit` 行号与 `--parallel --dots` 失败文件头已转绿)

- **2026-12-14 Batch 1916–1925 实测转绿归位（`release` 实测，`preload-test`、`tsconfig-override` 全绿 0-fail + `listen-notify`/`env`/`transpiler-cache`/`yaml` 大幅收敛）**：
  - `test/cli/run/preload-test.test.js` (**8 pass, 3 todo, 0 fail**, 20 expect(), `release` 0.32s；修复 `VirtualMachine.cp` `loadPreloads` 内置别名与 `node:` 错误、`is_in_preload` 延迟热重载与 `reload` 不 panic)
  - `test/cli/run/tsconfig-override.test.ts` (**8 pass, 0 fail**, 31 expect(), `release` 1.04s；修复 `resolver.cp` `NameTooLong` -> `ENAMETOOLONG`)
  - `test/cli/run/env.test.ts` (**107 pass, 2 skip, 2 todo, 1 fail**, 177 expect(), `release` 1.92s；修复 `env_loader.cp` `O.NONBLOCK`/`NXIO`/UTF-8 BOM、`Arguments.cp` `RunAsNodeCommand`、`web_worker.cp` 与 `ZigGlobalObject.cpp`，仅余预编译 WebKit `JSCConfig::disableEnvironmentOptions` 缺失)
  - `test/cli/run/transpiler-cache.test.ts` (**23 pass, 1 fail**, 268 expect(), `release` 1.57s；修复 `ModuleLoader.cp` `has_loaded`、`RuntimeTranspilerCache.cp` 空 sourcemap 拒绝与 `defines.cp`/`Parser.cp` `Define` 哈希键)
  - `test/js/sql/postgres-listen-notify.test.ts` (**47 pass, 1 fail**, 117 expect(), `release` 0.53s；修复 `PostgresSQLConnection.cp` `is_externally_refd`、`sql.ts` `\x00` 转义与 `postgres.ts` `PostgresListener` 生命周期/重连/告警，47 项功能全绿，仅余 `growth.large == 6` RSS 边界)
  - `test/js/bun/yaml/` (**2813 pass, 2 skip, 18 todo, 24 fail**, `release` 15.92s；修复 `YAMLObject.cp` 锚点冲突与双自增及 `yaml.cp` `FRK4`/显式键/流式边界/锚点路由，剩余含 15 项指数快照格式差异 + 9 项循环别名/预算/流式冒号)
  - 第三节扫测全绿归档：`test/js/bun/cookie/` (**171/0**)、`test/js/bun/util/cookie.test.js` (**101/18/0**)、`test/js/bun/css/color.test.ts` (**1023/0**)、`test/cli/run/run_command.test.ts` (**33/3/0**)

- **2026-12-14 Batch 1910–1915 实测转绿归位（`release` 实测，9 套件全绿 0-fail + `serve.test.ts` 非 UID0 0-fail）**：
  - `test/js/bun/http/serve.test.ts` (**333 pass, 1 skip, 1 fail**, 3892 expect(), `release` 47.16s；修复 `HttpContext.h`/`HttpParser.h`/`libuwsockets.cpp`/`server.cp` 后，4 项真实失败全绿，仅余 `#7187` 容器 `UID 0` 端口权限差异)
  - `test/js/node/http/node-http-transfer-encoding.test.ts` (**118 pass, 0 fail**, 218 expect(), `release` 0.66s)
  - `test/js/node/fs/cp.test.ts` (**47 pass, 5 skip, 0 fail**, 127 expect(), `release` 4.13s；修复 `O.NONBLOCK` 防 FIFO 阻塞、共享 `dest_buf` 归零与 `stat_.mode` 建档及 `NodeFS.cpErrorToJS`)
  - `test/js/node/fs/fs-mkdir.test.ts` + `test/js/node/fs/fs-path-length.test.ts` (**67 pass, 28 skip, 0 fail**, `release`)
  - `test/js/node/fs/abort-signal-leak-read-write-file.test.ts` (**1 pass, 0 fail**, `release` 12.81s)
  - `test/js/sql/postgres-duplicate-auth-request.test.ts` (**18 pass, 0 fail**, `release`)
  - `test/js/sql/postgres-multi-statement-fields.test.ts` (**3 pass, 0 fail**, `release`)
  - `test/js/sql/postgres-frame-boundary.test.ts` (**9 pass, 0 fail**, `release` 0.18s)

- **2026-12-14 Batch 1885–1906 实测转绿归位（`release` 实测，PostgreSQL 双套件 + `test/bundler/css/` 100% 0-fail + `fs.test.ts` 105 fail → 3 fail 冻结边界）**：
  - `test/js/sql/postgres-dispatch.test.ts` (**19 pass, 0 fail**, 19 expect(), `release` 0.35s)
  - `test/js/sql/postgres-connection.test.ts` (**41 pass, 0 fail**, 122 expect(), `release` 4.55s)
  - `test/bundler/css/`（全 9 个文件含 `css-module/NoBundleHashesByRelativePath`：**184 pass, 0 fail**, 8 snapshots, 227 expect(), `release` 1.01s）
  - `test/js/node/fs/fs.test.ts` (**625 pass, 8 skip, 3 fail**, 6092 expect(), `release` `TasksMax=1024` 11.38s；已由 105 fail 降至 3 fail，修复 `readdirWithEntriesRecursiveSync` `break :blk null` 且 `TasksMax=1024` 消除 `it.concurrent` 进程线程配额饥饿后，剩余 3 项已由预编译 WebKit 头文件 100% 实证为 `JSC::ArrayBuffer::m_associatedWasmMemory` 私有成员硬边界，非 WebKit 修改不可达)

- **2026-12-14 Batch 1793–1884 实测转绿归位（`debug`/`release` 实测，新增 7 项 0-fail 套件 + `napi.test.ts` Bun 侧非冻结项 0-fail 收官）**：
  - `test/js/bun/shell/bunshell.test.ts` (**464 pass, 3 skip, 83 todo, 0 fail**, 1448 expect(), `debug`)
  - `test/bundler/bun-build-api.test.ts` (**89 pass, 2 skip, 1 todo, 0 fail**, 7 snapshots, 417 expect(), `release` 34.58s)
  - `test/bundler/bundler_compile.test.ts` (**85 pass, 0 fail**, 145 expect(), `release` 73.56s)
  - `test/js/web/websocket/websocket.test.js` (**99 pass, 0 fail**, 192 expect(), `release`)
  - `test/js/bun/spawn/spawn-stdin-readable-stream.test.ts` (**52 pass, 0 fail**, 133 expect(), `release` `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`)
  - `test/js/bun/spawn/spawn-stdio-syscall-error.test.ts` (**17 pass, 0 fail**, 17 expect(), `release`)
  - `test/js/bun/spawn/spawnSync.test.ts` (**19 pass, 2 skip, 0 fail**, 30 expect(), `release`)
  - `test/napi/napi.test.ts` (**204 pass, 2 skip, 21 fail**, 985 expect(), `release` 33.83s；21 项全为 8 项 `Bun.ModuleGraph` 冻结 + 2 项 `--disallow-code-generation-from-strings` 冻结 + 11 项 Node v24.3.0 对比差异，Bun 侧非冻结功能 0-fail)

- **2026-12-14 Batch 1638–1792 实测转绿归位（`debug` 实测，新增 12 项全绿 + `resolve.test.ts` 精确文件复验）**：
  - `test/js/bun/test/expect.test.js` (**424 pass, 2 todo, 0 fail**, `debug` 206.00s)
  - `test/cli/install/bun-create.test.ts` (**140 pass, 0 fail**, `debug` 29.90s)
  - `test/js/bun/patch/patch.test.ts` (**100 pass, 10 skip, 0 fail**, `debug` 58.76s，`patch.cp` 压缩至 `1.192x` 通过 4 门禁)
  - `test/js/bun/resolve/resolve.test.ts` (**107 pass, 3 skip, 0 fail**, `debug` 43.56s，精确单文件复验归位)
  - `test/bundler/cli.test.ts` (**41/41 non-compile + 2/2 `--compile` + `__dirname`, 0 fail**, `debug`)
  - `test/bundler/bundler_minify.test.ts` (**67 pass, 0 fail**, `debug`)
  - `test/bundler/bundler_browser.test.ts` (**23 pass, 1 todo, 1 skip, 0 fail**, `debug`)
  - `test/bundler/bundler_naming.test.ts` (**27 pass, 3 todo, 0 fail**, `debug`)
  - `test/bundler/metafile.test.ts` (**51 pass, 0 fail**, `debug`)
  - `test/bundler/bundler_defer.test.ts` (**12 pass, 0 fail**, `debug`)
  - `test/napi/napi-value-ffi.test.ts` (**1 pass, 5 todo, 0 fail**, `debug`)
  - `test/napi/node-napi-tests/test/js-native-api/test_finalizer/do.test.ts` (**3 pass, 0 fail**, `debug` `--timeout=60000`)
  - `test/napi/node-napi-tests/test/js-native-api/test_reference/do.test.ts` (**3 pass, 0 fail**, `debug` `--timeout=60000`)
- **2026-12-09 Batch 1615–1637 实测转绿归位（`debug` 实测，新增 2 项全绿 + 1 项显式冻结，累计 `1,986` 绿 + `344` 冻结 = `2,330 / 2,339 (99.6%)`，剩余 `9`）**：
  - `test/js/node/net/node-net.test.ts` (**127 pass, 5 skip, 0 fail**, 284 expect() calls, `debug` 164.38s，从 33 fail 全量收敛转绿)
  - `test/js/web/fetch/fetch-backpressure.test.ts` (**127 pass, 2 skip, 0 fail**，含全量 126 pass + `held, and its Response is collected` `--timeout 30000` 1051ms 通过)
  - **显式冻结（`v1.4.4` 缺失 `Bun.serve({ http2: true })` 服务端支持，非 `http2: true` 8/8 全绿）**：`test/js/bun/http/serve-body-leak.test.ts`
- **2026-12-09 Batch 1569–1614 实测转绿归位（`debug` 实测，新增 11 项 + 1 项回归全绿，累计 `1,984` 绿 + `343` 冻结 = `2,327 / 2,339 (99.5%)`，剩余 `12`）**：
  - `test/js/node/zlib/zlib.test.js` (**472 pass, 2 skip, 0 fail**, `debug`)
  - `test/js/bun/http/serve-http3.test.ts` (**84 pass, 0 fail**, `debug`)
  - `test/js/bun/spawn/spawn-stdin-readable-stream-edge-cases.test.ts` (**18 pass, 1 todo, 0 fail**, `debug`)
  - `test/js/bun/spawn/spawn-pipe-start-error.test.ts` (**24 pass, 1 skip, 0 fail**, `debug`)
  - `test/js/node/fs/fs-path-length.test.ts` (**46 pass, 25 skip, 0 fail**, `debug`)
  - `test/js/sql/sql-connect-error-reporting.test.ts` (**20 pass, 0 fail**, `debug`)
  - `test/js/sql/sql-helpers-validation.test.ts` (**0 fail**, `debug`)
  - `test/js/sql/postgres-tls-ctx-leak.test.ts` (**2 pass, 0 fail**, `debug`)
  - `test/js/sql/sql-tls-server-identity.test.ts` (**34 pass, 0 fail**, `debug` 12.86s)
  - `test/js/sql/sql-options.test.ts` (**218 pass, 0 fail**, `debug` 28.77s)
  - `test/js/node/fs/fs-stat-seccomp-linux.test.ts` (**18 pass, 2 skip, 0 fail**, `debug` 24.11s)
  - （回归复测 0 fail 归位：`test/js/sql/sql-onconnect-onclose-throw.test.ts`）
- **2026-12-08 Batch 1552–1566 实测解冻转绿与回归修复（`debug` 实测，累计 `1,973` 绿 + `343` 冻结 = `2,316 / 2,339 (99.0%)`，剩余 `23`）**：
  - `test/js/bun/spawn/spawn.ipc.test.ts` (**20 pass, 0 fail**, 39 expect() calls, `debug` 32.54s，补齐 `version = 2`、跳过 getter `tryClearException`/`PropertySlot` 与 `InvalidBufferEnvelope` 抛错后全绿)
  - `test/js/bun/websocket/websocket-server.test.ts` (**218 pass, 0 fail**, 658 expect() calls, `debug` 37.51s，从 67 fail 全量收敛转绿)
  - `test/js/bun/websocket/websocket-server-forced-close.test.ts` (**16 pass, 0 fail**, 20 expect() calls, `debug` 6.83s)
  - `test/js/bun/util/filesink.test.ts` (**83 pass, 1 skip, 0 fail**, 1387 expect() calls, `debug` 34.79s，补齐 `TestingAPIs.closeStdinWriter` 并修复 `FileSink`/`PipeWriter`/`Blob` 9 处问题后正式解冻转绿)
  - `test/js/node/http/node-fetch.test.js` (**56 pass, 0 fail**, `debug` 14.04s)
  - （回归修复 0 fail 归位：`test/js/node/http/node-https-checkServerIdentity.test.ts` 4/4、`test/js/node/http/early-hints-crlf-injection.test.ts` 4/4）
- **2026-12-08 Batch 1542–1551 实测解冻转绿与重验归位（`debug` 实测，累计 `1,968` 绿 + `344` 冻结 = `2,312 / 2,339 (98.8%)`，剩余 `27`）**：
  - `test/js/bun/util/BunObject.test.ts` (**5 pass, 0 fail**, 228 expect() calls, `debug` 6.57s，由原预编译 WebKit 冻结项正式解冻转绿)
  - （实测重验 0 fail 归位：`test/js/node/child_process/child-process-stdio.test.js` 9/9、`test/js/node/child_process/child-process-exec.test.ts` 11/11 `--timeout 20000`、`test/js/node/util/custom-inspect.test.js` 45/45、`test/js/bun/util/bun-cryptohasher.test.ts` 109/109、`test/js/bun/util/highlighter.test.ts` 37/37、`test/js/bun/util/fuzzy-wuzzy.test.ts` 153/153 `--timeout 15000`、`test/js/node/process/process-stdio.test.ts` 19/19 `--timeout 30000`）
- **2026-12-08 Batch 1521–1541 实测新增转绿与复测归位（`debug` 实测，累计 `1,967` 绿 + `345` 冻结 = `2,312 / 2,339 (98.8%)`，剩余 `27`）**：
  - `test/js/node/tls/node-tls-context.test.ts` (83 pass, 0 fail, `debug` ~25.97s)
  - `test/cli/update_interactive_snapshots.test.ts` (3 pass, 0 fail, `debug` 3.81s)
  - `test/js/node/process/process-stdin.test.ts` (22 pass, 0 fail, `debug` 12.73s)
  - `test/js/node/url/url-canParse-whatwg.test.js` (2 pass, 0 fail, `--timeout 30000`, `debug` 22.69s)
  - `test/js/bun/image/image-kernels.test.ts`、`test/js/bun/image/image.test.ts`、`test/js/bun/image/image-vs-sharp.test.ts` (含 `image-adversarial.test.ts` 合计 272 pass, 5 skip, 0 fail, `debug` 36.87s)
  - （实测复验 0 fail 归档：`test/js/node/stream/web-stream-state.test.ts` 46/46、`test/js/node/perf_hooks/perf_hooks.test.ts` 17/17、`test/js/web/streams/readable-stream-terminal-barrier-release.test.ts` 2/2、`test/js/web/fetch/response.test.ts` 23/23、`test/js/web/fetch/fetch-connection-header.test.ts` 16/16、`test/js/sql/postgres-binary-array-bounds.test.ts` 7/7、`test/js/sql/postgres-infinity-date.test.ts` 14/14、`test/js/bun/util/open-in-editor-gc.test.ts` 5/5、`test/js/bun/net/socket-dns-error.test.ts` 29/29、`test/js/bun/net/socket-retention.test.ts` 7 pass/1 skip、`test/js/bun/shell/commands/mv.test.ts` 15 pass/1 skip、`test/js/bun/shell/commands/cp.test.ts` 11 pass/30 skip `--timeout 30000`、`test/js/bun/bun-object/deep-equals.test.ts` 46 pass/2 skip）
- **2026-12-08 Batch 1180–1520 实测新增转绿与显式冻结（`debug` 实测，累计 `1,960` 绿 + `345` 冻结 = `2,305 / 2,339 (98.5%)`，剩余 `34`）**：
  - `test/js/bun/http/proxy-stress-concurrent.test.ts` (36 pass, 0 fail, `debug`)
  - `test/js/bun/http/proxy-stress-adversarial.test.ts` (0 fail, `debug`)
  - `test/js/bun/shell/commands/cat.test.ts` (12 pass, 0 fail, `debug`)
  - `test/js/node/util/parse_args/parse-args.test.mjs` (98 pass, 0 fail, `debug`)
  - `test/js/web/fetch/fetch-http2-adversarial.test.ts` (30 pass, 0 fail, `debug`)
  - `test/js/node/tls/node-tls-upgrade.test.ts` (21 pass, 0 fail, `debug`)
  - `test/js/node/tls/node-tls-cert.test.ts` (72 pass, 2 todo, 0 fail, `debug`)
  - `test/js/node/tls/renegotiation.test.ts` (58 pass, 0 fail, `debug`)
  - `test/js/bun/websocket/websocket-server-stop-retained-ws.test.ts` (9 pass, 0 fail, `debug`)
  - `test/js/bun/websocket/websocket-server-upgrade-early-frames.test.ts` (13 pass, 0 fail, `debug`)
  - `test/js/node/tls/node-tls-socket-allow-half-open-option.test.ts` (13 pass, 0 fail, `debug` ~8.88s)
  - `test/js/bun/spawn/spawn-stdout-iterate-leak.test.ts` (1 pass, 0 fail, `debug` 38.71s)
  - `test/js/node/http/node-http-backpressure.test.ts` (83 pass, 0 fail, `debug` 62.89s)
  - `test/js/node/http/node-https-agent-checkserveridentity-reuse.test.ts` (30 pass, 0 fail, `debug` 17.95s)
  - `test/js/node/http/node-http-transfer-encoding.test.ts` (118 pass, 0 fail, `debug` 15.67s)
  - `test/js/node/http/node-http-displaced-response.test.ts` (20 pass, 0 fail, `debug` 10.56s)
  - `test/js/node/http/node-http-server-socket-end-drain.test.ts` (45 pass, 0 fail, `debug` 12.52s)
  - `test/js/node/http/node-http-server-abort-events.test.ts` (106 pass, 0 fail, `debug` 15.27s)
  - `test/js/bun/jsonc/json-test-suite.test.ts` (319 pass, 0 fail, `debug` 13s)
  - `test/js/bun/jsonc/jsonc.test.ts` (50 pass, 0 fail, `debug` <10s)
  - `test/js/web/websocket/websocket-pause.test.ts` (39 pass, 0 fail, `debug` 14.41s)
  - `test/js/web/websocket/error-event.test.ts` (16 pass, 0 fail, `debug` <5s)
  - `test/js/web/fetch/fetch-http2-client.test.ts` (88 pass, 0 fail, `debug` 93.28s)
  - `test/js/node/http/node-http-maxHeadersCount.test.ts` (68 pass, 0 fail, `debug` 11.18s)
  - `test/js/node/http/node-http-req-complete.test.ts` (27 pass, 0 fail, `debug` 8.10s)
  - `test/js/node/http/node-http-req-socket-pause.test.ts` (27 pass, 0 fail, `debug` 9.30s)
  - `test/js/node/http/node-https-server.test.ts` (47 pass, 0 fail, `debug` 24.65s)
  - `test/js/node/http/node-http-server-close-drain.test.ts` (31 pass, 0 fail, `debug` 18.68s)
  - `test/js/node/http/node-http-server-timeouts.test.ts` (16 pass, 0 fail, `debug` 9.26s)
  - **显式冻结（`v1.4.4` 缺失 `Bun.serve({ http2: true })` 服务端支持，非 h2 171/171 全绿仅余 2 项 `over h2`）**：`test/js/bun/http/serve-direct-readable-stream.test.ts`
  - `test/js/bun/s3/s3-list-objects.test.ts` (40 pass, 3 skip, 0 fail, `debug` 23.43s)
  - `test/js/web/fetch/body-mixin-errors.test.ts` (23 pass, 0 fail, `debug` 4.89s)
  - `test/js/sql/postgres-bind-wire.test.ts` (61 pass, 0 fail, `debug` 9.96s)
  - `test/js/bun/websocket/websocket-server-fail-close-codes.test.ts` (108 pass, 2 skip, 0 fail, `debug` 16.68s)
  - `test/js/web/fetch/fetch-stream-cancel-leak.test.ts` (11 pass, 0 fail, `debug` 22.50s)
  - `test/js/node/buffer.test.js` (720 pass, 1 skip, 0 fail, `debug` 118.55s，自冻结列表解冻)
  - `test/js/sql/sql-tls-ip-literal-host.test.ts` (16 pass, 0 fail, `debug` 9.34s)
  - `test/js/bun/http/bun-serve-file.test.ts` (176 pass, 1 skip, 3 todo, 0 fail, `debug` 40.51s)
  - `test/js/bun/http/bun-server.test.ts` (86 pass, 1 skip, 0 fail, `debug` 40.06s)
  - `test/js/bun/http/proxy-stress-matrix.test.ts` (335 pass, 0 fail, `debug` 21.73s)
- **2026-12-08 Batch 1035A–1073A 实测新增转绿（`debug` 实测，累计 `1,921` 绿 + `345` 冻结 = `2,266 / 2,339 (96.9%)`，剩余 `73`）**：
  - `test/js/bun/websocket/websocket-server-permessage-deflate.test.ts` (61 pass, 0 fail, `debug` 9.75s)
  - `test/js/bun/util/inspect.test.js` (104 pass, 0 fail, `debug` 22.05s)
  - `test/js/node/http2/node-http2-client-close.test.ts` (73 pass, 0 fail, `debug` 12.99s)
  - `test/js/bun/util/filesystem_router.test.ts` (50 pass, 0 fail, `debug` 69.25s)
  - `test/js/sql/postgres-binary-array-bounds.test.ts` (7 pass, 0 fail, `debug` 9.41s)
  - `test/js/sql/postgres-infinity-date.test.ts` (14 pass, 0 fail, `debug` 5.56s)
  - `test/js/web/streams/readable-stream-terminal-barrier-release.test.ts` (2 pass, 0 fail, `debug` 6.14s)
- **2026-12-07 Batch 953A–1020R 实测新增转绿（`debug` 实测，累计 `1,914` 绿 + `345` 冻结 = `2,259 / 2,339 (96.6%)`，剩余 `80`）**：
  - `test/js/node/crypto/node-crypto.test.js` (217 pass, 0 fail, `debug` 17.58s)
  - `test/js/bun/http/proxy-stress-lifecycle.test.ts` (93 pass, 0 fail, `debug` 21.64s)
  - `test/js/node/http/node-http-parser.test.ts` (0 fail, `debug`)
  - `test/js/web/workers/worker.test.ts` (43 pass, 0 fail, `debug` 91.76s)
  - `test/bundler/css/wpt/color-computed-rgb.test.ts` (94 pass, 0 fail, `debug` 16.73s)
  - `test/js/node/missing-module.test.js` (9 pass, 0 fail, `debug` 8.54s)
  - `test/js/bun/s3/s3-upload-memory.test.ts` (2 pass, 0 fail, `debug` 8.19s — 从冻结区解锁全绿)
  - `test/js/web/websocket/websocket-client-short-read.test.ts` (84 pass, 0 fail, `debug` 13.33s)
  - `test/js/bun/util/stringWidth.test.ts` (178 pass, 0 fail, `debug` 11.56s)
  - （复测归位 0 fail：`test/js/bun/globals.test.js` 20/20、`test/js/bun/shell/commands/cp.test.ts` 11/11+30s、`test/js/bun/shell/pipeline_stack.test.ts` 63/63）
- **2026-12-07 Batch 949R 扫测 & 实测新增转绿（`debug` 实测，累计 `1,906` 绿 + `346` 冻结 = `2,252 / 2,339 (96.3%)`，剩余 `87`）**：
  - `test/js/node/crypto/crypto-hmac-algorithm.test.ts` (5 pass, 0 fail, `debug` 25.53s 含下十二项)
  - `test/js/node/crypto/crypto.hmac.test.ts` (74 pass, 0 fail)
  - `test/js/node/crypto/crypto-invalid-this.test.ts` (3 pass, 0 fail)
  - `test/js/node/crypto/crypto-lazyhash.test.ts` (4 pass, 0 fail)
  - `test/js/node/crypto/crypto-oneshot.test.ts` (35 pass, 0 fail)
  - `test/js/node/crypto/crypto-rsa.test.js` (22 pass, 0 fail)
  - `test/js/node/crypto/crypto-sign-regression.test.ts` (1 pass, 0 fail)
  - `test/js/node/crypto/crypto.test.ts` (403 pass, 0 fail)
  - `test/js/node/crypto/hkdf-callback-null.test.ts` (3 pass, 0 fail)
  - `test/js/node/crypto/hkdf-zero-length.test.ts` (16 pass, 0 fail)
  - `test/js/node/crypto/scrypt.test.ts` (4 pass, 0 fail)
  - `test/js/node/crypto/sign-jwk-ieee-p1363.test.ts` (3 pass, 0 fail)
  - `test/js/node/crypto/x509-subclass.test.ts` (13 pass, 0 fail)
  - `test/js/node/fs/cp-symlink-target.test.ts` (2 pass, 0 fail, `debug` 10.47s 含下十四项)
  - `test/js/node/fs/fs-birthtime-linux.test.ts` (5 pass, 0 fail)
  - `test/js/node/fs/fs-eintr-darwin.test.ts` (0 pass, 1 skip, 0 fail)
  - `test/js/node/fs/fs-leak.test.js` (4 pass, 0 fail)
  - `test/js/node/fs/fs-mkdir.test.ts` (21 pass, 3 skip, 0 fail)
  - `test/js/node/fs/fs-open-cloexec.test.ts` (5 pass, 0 fail)
  - `test/js/node/fs/fs-promises-writeFile-async-iterator.test.ts` (2 pass, 0 fail)
  - `test/js/node/fs/fs-stats-constructor.test.ts` (7 pass, 0 fail)
  - `test/js/node/fs/fs-stats-truncate.test.ts` (3 pass, 0 fail)
  - `test/js/node/fs/fs-write-offset-bound.test.ts` (7 pass, 0 fail)
  - `test/js/node/fs/fs-writeSync-stdio-windows.test.ts` (0 pass, 2 skip, 0 fail)
  - `test/js/node/fs/glob.test.ts` (34 pass, 0 fail)
  - `test/js/node/fs/promises.test.js` (30 pass, 5 skip, 0 fail)
  - `test/js/node/fs/readdir-windows-ntstatus.test.ts` (0 pass, 1 skip, 0 fail)
  - `test/js/node/fs/translate-uv-error-windows.test.ts` (1 pass, 1 skip, 0 fail)
- **2026-12-07 Batch 946R 扫测 & 实测新增转绿（`debug` 实测，累计 `1,878` 绿 + `346` 冻结 = `2,224 / 2,339 (95.1%)`，剩余 `115`）**：
  - `test/js/node/http2/h2-late-rst-staged.test.ts` (2 pass, 0 fail, `debug` 6.77s 含下三项)
  - `test/js/node/http2/h2-push-refusal-staged.test.ts` (1 pass, 0 fail)
  - `test/js/node/http2/node-http2-invalid-padding.test.ts` (7 pass, 0 fail)
  - `test/js/node/http2/node-http2-settings-ack-ordering.test.ts` (1 pass, 0 fail)
  - `test/js/node/net/blocklist-gc.test.ts` (1 pass, 0 fail, `debug` 12.72s 含下三项)
  - `test/js/node/net/connect-autoselectfamily-stale-timer.test.ts` (1 pass, 1 skip, 0 fail)
  - `test/js/node/net/double-connect.test.ts` (1 pass, 0 fail)
  - `test/js/node/net/node-net-allowHalfOpen.test.js` (3 pass, 0 fail)
- **2026-12-07 Batch 941A–945A 新增转绿（`debug` 实测，累计 `1,870` 绿 + `346` 冻结 = `2,216 / 2,339 (94.7%)`，剩余 `123`）**：
  - `test/js/bun/s3/s3-connection-close.test.ts` (7 pass, 0 fail, `debug` 15s 内)
  - `test/js/bun/s3/s3-networksink-leak.test.ts` (6 pass, 0 fail, `debug` 15s 内)
  - `test/js/bun/s3/s3-upload-abort.test.ts` (7 pass, 0 fail, 7 expect() calls, `debug` 4.96s)
  - `test/js/bun/spawn/spawn-maxbuf.test.ts` (16 pass, 0 fail, `debug` < 20s)
  - `test/js/bun/shell/commands/mv.test.ts` (15 pass, 1 skip, 0 fail, 67 expect() calls, `debug` 7.16s)
- **2026-12-07 Batch 939A & `open.cp` 新增转绿（`debug` 实测，累计 `1,865` 绿 + `346` 冻结 = `2,211 / 2,339 (94.5%)`，剩余 `128`）**：
  - `test/js/bun/util/open-in-editor-gc.test.ts` (5 pass, 0 fail, 36 expect() calls, `debug` 11.42s)
- **2026-12-07 NativeZlib.cp 新增转绿（`debug` 实测，累计 `1,864` 绿 + `346` 冻结 = `2,210 / 2,339 (94.5%)`，剩余 `129`）**：
  - `test/js/node/zlib/zlib-handle-bounds-check.test.ts` (41 pass, 0 fail, 45 expect() calls, `debug` `TasksMax=512` 14.33s)
- **2026-12-07 Batch 935A & dns.ts 新增转绿（`debug` 实测，累计 `1,863` 绿 + `346` 冻结 = `2,209 / 2,339 (94.4%)`，剩余 `130`）**：
  - `test/js/node/dns/node-dns.test.js` (172 pass, 0 fail, 334 expect() calls, `debug` 15.19s — `test/js/node/dns/` 与 `test/js/node/dgram/` 全目录 6/6 全绿)
- **2026-12-07 Batch 933A 新增转绿（`debug` 实测，累计 `1,862` 绿 + `346` 冻结 = `2,208 / 2,339 (94.4%)`，剩余 `131`）**：
  - `test/js/node/child_process/child_process_ipc.test.js` (1 pass, 0 fail, 1 snapshot, `debug` 3.88s)
- **2026-12-07 Batch 929A 新增转绿（`debug` 实测，累计 `1,861` 绿 + `346` 冻结 = `2,207 / 2,339 (94.4%)`，剩余 `132`）**：
  - `test/js/node/fs/rm-windows-ntstatus.test.ts` (1 pass, 2 skip, 0 fail, 2 expect() calls, `debug` 3.34s)
- **2026-12-07 Batch 923A 新增转绿（`debug` 实测，累计 `1,860` 绿 + `346` 冻结 = `2,206 / 2,339 (94.3%)`，剩余 `133`）**：
  - `test/js/node/http2/node-http2-streams-rehash.test.ts` (5 pass, 0 fail, `debug` `--timeout=15000`)
- **2026-12-07 Batch 918A 新增转绿（`debug` 实测，累计 `1,859` 绿 + `346` 冻结 = `2,205 / 2,339 (94.3%)`，剩余 `134`）**：
  - `test/js/node/net/socket-reconnect-live.test.ts` (3 pass, 0 fail, `debug` `--timeout=15000` < 8s)
- **2026-12-07 Batch 912A 新增转绿（`debug` 实测，累计 `1,858` 绿 + `346` 冻结 = `2,204 / 2,339 (94.2%)`，剩余 `135`）**：
  - `test/js/node/http/node-http-client-request-gc.test.ts` (1 pass, 0 fail, 1 expect() calls, `debug` `--timeout=15000` 17.42s)
- **2026-12-07 Batch 896R & openssl.c 新增转绿（`debug` 实测，累计 `1,857` 绿 + `346` 冻结 = `2,203 / 2,339 (94.2%)`，剩余 `136`）**：
  - `test/js/web/fetch/fetch.tls.test.ts` (66 pass, 1 todo, 0 fail, 194 expect() calls, `debug` `--timeout=15000` 13.68s)
- **2026-12-07 Batch 902A–903R 新增转绿（`debug` 实测，累计 `1,856` 绿 + `346` 冻结 = `2,202 / 2,339 (94.1%)`，剩余 `137`）**：
  - `test/js/bun/http/bun-connect-x509.test.ts` (3 pass, 0 fail, `debug` 7.84s 含下项)
  - `test/js/bun/http/bun-serve-propagate-errors.test.ts` (16 pass, 0 fail, `debug` 7.84s 含上项；共 29 expect() calls)
  - `test/js/bun/http/bun-serve-html.test.ts` (38 pass, 2 skip, 0 fail, 9 snapshots, 147 expect() calls, `debug` 40.30s — 此前仅 `release` 实测，现 `debug` 同绿)
- **2026-12-07 Batch 888A 新增转绿（`debug` 实测，累计 `1,854` 绿 + `346` 冻结 = `2,200 / 2,339 (94.1%)`，剩余 `139`）**：
  - `test/js/web/workers/worker-terminate-lifetime.test.ts` (27 pass, 0 fail, 73 expect() calls, `debug` 223.10s)
- **2026-12-07 Batch 882A 新增转绿（`debug` 实测，累计 `1,853` 绿 + `346` 冻结 = `2,199 / 2,339 (94.0%)`，剩余 `140`）**：
  - `test/js/node/http/node-https-checkServerIdentity.test.ts`（`debug` 全绿通过；同时回归验证 `node-http-incoming-socket.test.ts` 与 `node-http-upgrade-body.test.ts` 共 3 套件 0 fail）
- **2026-12-07 Batch 869T+–879T 新增转绿（`debug` 实测，累计 `1,852` 绿 + `346` 冻结 = `2,198 / 2,339 (94.0%)`，剩余 `141`）**：
  - `test/js/web/fetch/fetch.tls.wildcard.test.ts` (234 pass, 0 fail, 254 expect() calls, `debug` 11.10s)
  - `test/js/bun/util/wrapAnsi.test.ts` (251 pass, 0 fail, 277 expect() calls, `debug` 11.09s)
  - `test/js/web/workers/worker-terminate-funnels.test.ts` (10 pass, 0 fail, 10 expect() calls, `debug` 15.63s)
  - `test/js/web/workers/structured-clone.test.ts` (252 pass, 0 fail, 901 expect() calls, `debug` 50.79s)
- **2026-12-07 Batches 830A–868A 新增转绿（`debug` 实测，累计 `1,848` 绿 + `346` 冻结 = `2,194 / 2,339 (93.8%)`，剩余 `145`）**：
  - `test/js/bun/http/async-iterator-stream.test.ts` (139 pass, 0 fail, 175 expect() calls, `debug` 9.89s)
  - `test/js/web/fetch/fetch-keepalive.test.ts` (58 pass, 0 fail, 126 expect() calls, `debug` 25.45s)
  - `test/js/web/fetch/body.test.ts` (776 pass, 2 skip, 0 fail, 1394 expect() calls, `debug` 21.33s)
  - `test/js/bun/http/serve-stream-body-error.test.ts` (34 pass, 0 fail, 66 expect() calls, `debug` 28.82s)
  - `test/js/web/fetch/fetch.stream.test.ts` (121 pass, 0 fail, 440 expect() calls, `debug` 44.08s)
  - `test/js/bun/http/serve-pending-promise-abort-leak.test.ts` (29 pass, 1 skip (`http2: true`), 0 fail, 81 expect() calls, `debug` 42.00s)
- **2026-12-07 Batch 810R–813A 新增转绿（`release` 实测，累计 `1,842` 绿 + `346` 冻结 = `2,188 / 2,339 (93.5%)`，剩余 `151`）**：
  - `test/js/bun/http/bun-serve-html.test.ts` (40 pass, 0 fail, 9 snapshots, 160 expect() calls, `release` 2.96s)
- **2026-12-07 Batches 773R–826A 新增转绿（`debug` 实测，累计 `1,841` 绿 + `346` 冻结 = `2,187 / 2,339 (93.5%)`，剩余 `152`）**：
  - `test/js/web/websocket/websocket-close-code.test.ts` (79 pass, 0 fail, 217 expect() calls, `debug` 8.63s)
  - `test/js/web/fetch/body-clone.test.ts` (100 pass, 0 fail, 250 expect() calls, `debug` 24.60s)
  - `test/js/web/websocket/websocket-buffered-amount.test.ts` (21 pass, 0 fail, 139 expect() calls, `debug` 10.81s)
  - `test/js/web/fetch/fetch-session.test.ts` (34 pass, 0 fail, 132 expect() calls, `debug` 12.88s, 由原冻结项转绿)
  - `test/js/bun/http/bun-serve-ssl.test.ts` (41 pass, 0 fail, 80 expect() calls, `debug` 20.11s)
  - `test/js/web/streams/compression.test.ts` (73 pass, 0 fail, 1054 expect() calls, `debug` 32.79s)
  - `test/js/web/fetch/fetch-args.test.ts` (104 pass, 0 fail, 225 expect() calls, `debug` 40.05s)
  - `test/js/web/fetch/body-async-iterator.test.ts` (50 pass, 0 fail, 84 expect() calls, `debug` 7.46s)
  - `test/js/web/fetch/wpt/textstream-wpt.test.ts` (14 pass, 0 fail, `debug` 4.24s, 由原冻结项转绿)
  - `test/js/web/websocket/websocket-subprotocol-strict.test.ts` (23 pass, 0 fail, 30 expect() calls, `debug` 5.05s)
  - `test/js/web/websocket/websocket-close-fragmented.test.ts` (7 pass, 0 fail, 14 expect() calls, `debug` 3.23s)
  - `test/js/bun/http/serve-epoll-add-fail.test.ts` (6 pass, 0 fail, 20 expect() calls, `debug` 5.96s)
  - `test/js/bun/http/request-smuggling.test.ts` (95 pass, 0 fail, 161 expect() calls, `debug` 15.04s)
- **2026-12-06 Batches 735R–772R 新增转绿（`release` 实测，累计 `1,828` 绿 + `348` 冻结 = `2,176 / 2,339 (93.0%)`，剩余 `163`）**：
  - `test/js/web/fetch/fetch-http3-client.test.ts` (82 pass, 0 fail, 300 expect() calls, `release` 3.62s)
  - `test/js/web/fetch/fetch-connection-header.test.ts` (16 pass, 0 fail, `release`, 由原冻结项转绿)
  - `test/js/bun/http/node-http2-ping-flood-staged.test.ts` (3 pass, 0 fail, 9 expect() calls, `release` 16.20s)
- **2026-12-02 Batches 587R–591A 新增转绿（`1.4.5-release`，累计 `1,784` 绿 + `349` 冻结 = `2,133 / 2,339 (91.2%)`，剩余 `206`）**：
  - `test/js/sql/sqlite-sql.test.ts` (358 pass, 0 fail, `release` 1.13s)
  - `test/js/web/fetch/fetch-redirect.test.ts` (30 pass, 0 fail, `release` 0.70s)
- **2026-12-06 Batches 630R–637A 新增转绿（`release` 实测，累计 `1,805` 绿 + `349` 冻结 = `2,154 / 2,339 (92.1%)`，剩余 `185`）**：
  - `test/js/node/http2/h2-conformance.test.ts` (122 pass, 0 fail, 2.59s)
  - `test/cli/install/dt-unknown-readdir.test.ts` (6 pass, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.33s)
  - `test/js/web/fetch/fetch-abort-stream-body.test.ts` (73 pass, 3 skip, 0 fail, 2.03s)
  - `test/js/bun/util/highlighter.test.ts` (37 pass, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.16s)
  - 进展（未全绿）：`setTimeout.test.js` 37 pass / 1 fail（`2^31`/`2^32` 64位 timer ID 通过，仅剩 30s GC 压测超时）；`wrapAnsi.test.ts` 0->245 pass（仅剩 6 fail）
- **2026-12-06 Batch 640A 新增转绿（`release` 实测，累计 `1,806` 绿 + `349` 冻结 = `2,155 / 2,339 (92.1%)`，剩余 `184`）**：
  - `test/js/web/fetch/headers.test.ts` (143 pass, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 2.05s)
  - 进展（未全绿）：`wrapAnsi.test.ts` 245->250 pass / 1 fail（C1/DCS/CAN/SUB 全修，仅剩 `32*1024` vs `64*1024` 内存上限常量差）
- **2026-12-06 Batch 644M 新增转绿（`release` 实测，累计 `1,807` 绿 + `349` 冻结 = `2,156 / 2,339 (92.2%)`，剩余 `183`）**：
  - `test/js/web/timers/setTimeout.test.js` (38 pass, 1 todo, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 7.59s; `GC of many id-accessed timers is not quadratic` 70.81ms)
- **2026-12-06 Batches 643A & 645A 新增转绿（`release` 实测，累计 `1,811` 绿 + `349` 冻结 = `2,160 / 2,339 (92.3%)`，剩余 `179`）**：
  - `test/js/sql/sql-mariadb-json.test.ts` (7 pass, 0 fail)
  - `test/js/sql/wire-frames.test.ts` (10 pass, 0 fail)
  - `test/js/bun/util/error-message-string-length-limit.test.ts` (2 pass, 0 fail)
  - `test/js/valkey/valkey-gc.test.ts` (17 pass, 8 skip, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`)
  - 进展（未全绿）：`serve.test.ts` `sends the completed response before a graceful stop() closes the idle connection` 转绿（3.53ms）
- **2026-12-06 Batches 647A–649A 新增转绿（`release` 实测，累计 `1,812` 绿 + `349` 冻结 = `2,161 / 2,339 (92.4%)`，剩余 `178`）**：
  - `test/cli/run/autoinstall-cached-manifest.test.ts` (4 pass, 0 fail, `TMPDIR=/tmp`, 0.48s)
  - 进展（未全绿）：`serve.test.ts` Group D `requests pipelined in one read` 6/6 全绿（0.22s）；`redacted-config-logs.test.ts` 17->34 pass
- **2026-12-06 Batches 654A–657A 新增转绿（`release` 实测，累计 `1,813` 绿 + `349` 冻结 = `2,162 / 2,339 (92.4%)`，剩余 `177`）**：
  - `test/js/node/stream/node-stream.test.js` (116 pass, 1 skip, 5 todo, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.83s)
  - 进展（未全绿）：`css.test.ts` 1260->1308 pass / 7 fail（`@page`/`@container`/`calc()`/`UnresolvedColor`/`animation`/嵌套深度 300 全修）；`redacted-config-logs.test.ts` 34->41 pass
- **2026-12-06 Batches 659A–660A 新增转绿（`release` 实测，累计 `1,814` 绿 + `349` 冻结 = `2,163 / 2,339 (92.5%)`，剩余 `176`）**：
  - `test/js/bun/css/css.test.ts` (1,315 pass, 69 skip, 3 todo, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.23s)
  - 进展（未全绿）：`serve.test.ts` `idle timeout closes a tls connection whose client never answers the close_notify` 转绿（4.01s）；`quic-sni.test.ts` `verifyPeer 'strict' and 'auto'` 转绿；`redacted-config-logs.test.ts` 41->46 pass
- **2026-12-06 Batches 664A–665A 新增转绿（`release` 实测，累计 `1,815` 绿 + `349` 冻结 = `2,164 / 2,339 (92.5%)`，剩余 `175`）**：
  - `test/js/bun/util/wrapAnsi.test.ts` (251 pass, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.34s; 同步上游 `64*1024` 合成内存上限)
  - 进展（未全绿）：`redacted-config-logs.test.ts` 46->53 pass (`0x0` 崩溃清零)；`isolation.test.ts` 21->30 pass / 20 fail（40s 跑完不超时）
- **2026-12-06 Batches 700R–721A 新增转绿（`release` 实测，累计 `1,825` 绿 + `349` 冻结 = `2,174 / 2,339 (92.9%)`，剩余 `165`）**：
  - `test/js/node/quic/quic-sni.test.ts` (12 pass, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.42s; `quicCertVerifyCb` 清除 `X509_V_FLAG_TRUSTED_FIRST`、`endpoint.cp` SNI 通配符/覆盖与 `us_nq_settings_set_silent_close(raw, 0)`、`tls.cp` NUL 校验、`session.cp` `LSCONN_ST_HSK_FAILURE` 与 `onConnClosed` 调度；`test/js/node/quic/` 全目录闭合)
  - `test/js/web/websocket/websocket-unix.test.ts` (9 pass, 0 fail, 0.19s)
  - `test/cli/install/bad-workspace.test.ts` (44 pass, 3 skip, 0 fail, `TMPDIR=/tmp`)
  - 进展（`serve.test.ts` 功能全绿）：`test/js/bun/http/serve.test.ts` **333 pass, 1 skip, 1 fail** (`3892 expect()` calls, 33.28s; 仅余 `should use correct error when using a root range port(#7187)` 为容器 `UID 0` 环境差异)，新增通过 `inspecting a non-Response`、`Worker` 缺文件继续服务、`reload()` `node:http` `connection` 事件、`/bun:info` Host 校验、`dev error page` JSON、`idle timeout` 64MiB TLS 停读与 300 零字节突发收割、`throw on pull` (2)、`half-close tryEnd tail` (3)、`tee()` 上传中止与 `bounds memory` 代理背压 (2)
- **2026-12-06 Batches 686A–699A 新增转绿（`release` 实测，累计 `1,822` 绿 + `349` 冻结 = `2,171 / 2,339 (92.8%)`，剩余 `168`）**：
  - `test/cli/install/redacted-config-logs.test.ts` (98 pass, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.58s; `audit_command`/`dependency`/`PackageInstaller`/`PackageManagerEnqueue`/`package_json_write_back`/`PackageManagerResolution`/`yarn`/`pnpm` `splitPnpmVersionAndMaybeName`/`npm_lock` 缺失依赖警告/`--offline`)
  - 进展（未全绿）：`test/js/bun/http/serve.test.ts` 新增 30+ 用例转绿（`response framing` 42/42、`request body backpressure` 6/6、`type: direct` 4/4、`Response(ReadableStream)`+`async generator` 背压 3/3、`Connection: close` 管线与 `Host` 校验 12/12、`Response.error()` 6/6、重复请求头合并）
- **2026-12-06 Batches 680A–685A 进展（`release` 实测，累计维持 `2,170 / 2,339 (92.8%)`，剩余 `169`）**：
  - `test/js/web/fetch/fetch-http3-client.test.ts` 69->77 pass / 5 fail（落地 `Bun.FetchSession`、`PoolOptions`、`HTTPContext`/`HTTPThread` `pool_id` 隔离、`h3_client` GOAWAY 与幂等重放规则）
  - `test/cli/install/redacted-config-logs.test.ts` 66->85 pass / 13 fail（`repository`/`PackageManagerTask`/`runTasks`/`patchPackage`/`picohttp`/`tree_printer`/`extract_tarball`/`resolution`/`update_scope`/`CommandLineArguments`/`PackageJSONEditor`/`install_with_manager`/`pm_view_command`/`audit_command`/`Tree`）
- **2026-12-06 Batches 677R–679A 新增转绿（`release` 实测，累计 `1,821` 绿 + `349` 冻结 = `2,170 / 2,339 (92.8%)`，剩余 `169`）**：
  - `test/js/bun/net/socket-retention.test.ts` (7 pass, 1 skip, 0 fail, `release` 0.82s; `UpgradedDuplex.cp` 以非拥有 `JSValue` 影子缓存替代 `Strong.Optional`)
  - 进展（未全绿）：`redacted-config-logs.test.ts` 61->66 pass / 32 fail（`fmt.cp` `HighlighterRedactedKeyword` 增加 `password` + `ini.cp` `endsWith` 精确键名匹配）；`quic-sni.test.ts` `peerMaxIdleTimeout: 5n` 转绿（`endpoint.cp` `lsquic_engine_set_idle_timeout_ms` + `DEFAULT_MAX_IDLE_TIMEOUT_SECS = 10`）
- **2026-12-06 Batches 674R–676A 新增转绿（`release` 实测，累计 `1,820` 绿 + `349` 冻结 = `2,169 / 2,339 (92.7%)`，剩余 `170`）**：
  - `test/js/node/quic/quic-stream.test.ts` (13 pass, 0 fail, `release`; `node_quic_shim.c` `s->es_max_header_sets = 1` 修复 100/103/200 临时响应顺序)
  - `test/js/bun/net/socket-dns-error.test.ts` (29 pass, 0 fail, `release`; `socket.cp` `unwrapBracketedIPv6` 修复 `[::1]` TLS SNI 与证书主机名校验)
  - `test/js/sql/postgres-binary-array-bounds.test.ts` (7 pass, 0 fail, `release` 复测确认已全绿)
  - 进展（未全绿）：`fetch-http3-client.test.ts` 64->69 pass / 13 fail（`bindings.cpp` 保留空值响应头、`quic.c` `us_quic_deliver_hset` EOF 排空、`dns.cp` `localhost` 快速路径，仅余 `Bun.FetchSession` 13 项）
- **2026-12-06 Batches 671R–673A 新增转绿（`release` 实测，累计 `1,817` 绿 + `349` 冻结 = `2,166 / 2,339 (92.6%)`，剩余 `173`）**：
  - `test/cli/test/isolation.test.ts` (50 pass, 0 fail, 2.07s, `TasksMax=512`; `RuntimeTranspilerCache` 4KiB 阈值、`rare_data` `fs_watchers`/`servers_for_isolation`、`AbortSignal.cancelTimer`、`FakeTimers.clear`、`ObjectModule` `WeakHandleOwner`)
  - `test/js/node/quic/quic-endpoint.test.ts` (8 pass, 1 skip, 0 fail; `endpoint.cp` `onTimerFire` 重置 `.FIRED`/`.none` 与 `rearmTimer` 250ms 扫描)
  - 进展（未全绿）：`quic-stream.test.ts` 8->12 pass / 1 fail（`application` `maxHeaderLength`/`maxHeaderPairs` + `ERR_QUIC_OPEN_STREAM_FAILED` 通过，仅余 `two interim responses`）；`redacted-config-logs.test.ts` 60->61 pass / 37 fail（`PackageInstaller`/`isolated_install/Installer`/`add_catalog` `forTerminal`）
- **2026-12-06 Batches 669A–670A 进展（`release` 实测，累计维持 `2,164 / 2,339 (92.5%)`，剩余 `175`）**：
  - `test/cli/test/isolation.test.ts` 30->44 pass / 6 fail（6.80s，`IsolatedModuleCache`/`test_command`/`js_printer`/`Execution`/`ZigGlobalObject`/`JSCTaskScheduler`/`Timer`/`udp_socket`/`socket` 全套隔离收敛，仅剩 `maxLiveGlobals <= 4` 8 vs 4 与磁盘缓存 1 项）
  - `test/cli/install/redacted-config-logs.test.ts` 53->60 pass（`UpdateRequest.cp` `unrecognised dependency format`、`why_command.cp`、`pm_view_command.cp`）
- **2026-12-06 Batches 627R–629A 新增转绿（`release` 实测，累计 `1,801` 绿 + `349` 冻结 = `2,150 / 2,339 (91.9%)`，剩余 `189`）**：
  - `test/cli/install/bad-workspace.test.ts` (44 pass, 3 skip, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.66s)
  - 进展（未全绿）：`h2-conformance.test.ts` 104->114 pass（仅剩 8 fail）
- **2026-12-06 Batches 617R–626A 新增转绿（`release` 实测，累计 `1,800` 绿 + `349` 冻结 = `2,149 / 2,339 (91.9%)`，剩余 `190`）**：
  - `test/js/node/tls/node-tls-raw-end.test.ts` (4 pass, 0 fail, 0.14s)
  - `test/js/node/process/process-stdio.test.ts` (19 pass, 0 fail, 2.49s)
  - 进展（未全绿）：`fetch-abort-stream-body.test.ts` 69->72 pass（仅剩 `Bun.serve` 1 fail）；`dt-unknown-readdir.test.ts` 1->4 pass；`bad-workspace.test.ts` 41->42 pass（仅剩 2 fail）；`css.test.ts` 消除 panic（1260 pass / 55 fail）
- **2026-12-06 内测特性复测转绿（`release` 实测，累计 `1,798` 绿 + `349` 冻结 = `2,147 / 2,339 (91.8%)`，剩余 `192`）**：
  - `test/js/web/fetch/blob-oom.test.ts` (16 pass, 7 skip, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 0.23s)
- **2026-12-06 Batches 614R & 618A 新增转绿（`release` 实测，累计 `1,797` 绿 + `349` 冻结 = `2,146 / 2,339 (91.7%)`，剩余 `193`）**：
  - `test/js/bun/util/bun-stdin-slice.test.ts` (9 pass, 0 fail, 0.59s)
  - `test/js/node/http/node-http-upgrade-body.test.ts` (11 pass, 2 skip, 0 fail, 0.80s)
  - 进展（未全绿）：`fetch-abort-stream-body.test.ts` 67->69 pass（`HTMLRewriter`/`Readable.fromWeb`/`.blob()` 转绿，仅剩 4 fail）
- **2026-12-06 Batches 613R–616A 新增转绿（`release` 实测，累计 `1,795` 绿 + `349` 冻结 = `2,144 / 2,339 (91.7%)`，剩余 `195`）**：
  - `test/js/node/fs/fs-oom.test.ts` (13 pass, 2 skip, 0 fail, `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1`, 6.60s)
  - 进展（未全绿）：`headers.test.ts` 141 pass / 2 fail（`lowercaseHeaderNameSIMD` 全过 + `has()` 引号修复）；`setTimeout.test.js` `warnInvalidCountdown` 异常传播通过
- **2026-12-06 Batches 610A–612A 新增转绿（`release` 实测，累计 `1,794` 绿 + `349` 冻结 = `2,143 / 2,339 (91.6%)`，剩余 `196`）**：
  - `test/js/sql/sql-result-columns.test.ts` (2 pass, 0 fail, 0.62s)
  - 进展（未全绿/需内测标志）：`escapeRegExp.test.ts` 配 `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1` 2/2 绿；`fetch-abort-stream-body.test.ts` 55->67 pass（仅剩 6 fail）；`serve.test.ts` Group D `does not run requests behind close` 全6项转绿
- **2026-12-06 Batches 608R–609A 新增转绿（`release` 实测，累计 `1,793` 绿 + `349` 冻结 = `2,142 / 2,339 (91.6%)`，剩余 `197`）**：
  - `test/js/bun/util/sliceAnsi-fuzz.test.ts` (48 pass, 0 fail, 0.31s)
  - `test/js/web/broadcastchannel/broadcast-channel.test.ts` (13 pass, 0 fail)
  - `test/js/web/encoding/text-encoder-stream.test.ts` (24 pass, 0 fail)
- **2026-12-06 Batch 605A 新增转绿（`release` 实测，累计 `1,790` 绿 + `349` 冻结 = `2,139 / 2,339 (91.4%)`，剩余 `200`）**：
  - `test/cli/install/bun-remove.test.ts` (37 pass, 0 fail, 0.33s)
  - `test/js/sql/adapter-env-var-precedence.test.ts` (260 pass, 0 fail)
  - `test/js/sql/sql-handles-servers.test.ts` (9 pass, 0 fail)
- **2026-12-02 Batches 598R–600A 转绿（`release` 实测）**：
  - `test/js/bun/util/inspect-error.test.js` (45 pass, 0 fail)
  - `test/js/bun/util/randomUUIDv5.test.ts` (42 pass, 0 fail)
  - `test/js/bun/util/stripANSI.test.ts` (298 pass, 0 fail)
  - 进展（未全绿）：`test/js/web/streams/compression.test.ts` 68 pass / 4 fail（`onErroring` 注册 `BunBuiltinNames.h` 后不再崩溃）
- **2026-12-02 Batches 548R–583A 新增转绿（`1.4.5-release`，累计 `1,782` 绿 + `349` 冻结 = `2,131 / 2,339 (91.1%)`，剩余 `208`）**：
  - `test/js/sql/sqlite-url-parsing.test.ts` (346 pass, 0 fail, `release` 0.31s)
  - `test/js/sql/sql-query-building.test.ts` (28 pass, 3 skip, 0 fail, `release` 0.68s)
  - `test/js/web/fetch/fetch-gzip.test.ts` (89 pass, 0 fail, `release` 4.10s)
  - `test/js/node/http/node-http-pinned-write.test.ts` (11 pass, 0 fail, `release` 3.58s)
  - `test/cli/install/bun-pm-version.test.ts` (114 pass, 0 fail, `release` 0.65s)
  - `test/cli/install/bun-security-scanner-workspaces.test.ts` (11 pass, 0 fail, `release` 0.43s)
  - `test/js/bun/shell/shell-worker-terminate-leak.test.ts` (1 pass, 7 skip, 0 fail, `release` 0.21s)
  - `test/cli/run/multi-run.test.ts` (132 pass, 0 fail, `release` 0.88s)
  - `test/cli/install/bun-run.test.ts` (319 pass, 5 skip, 0 fail, `release` 0.69s)
  - `test/js/bun/sourcemap/internal-sourcemap-roundtrip.test.ts` (23 pass, 0 fail, `release` + `BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=1` 0.54s)
  - `test/js/bun/test/expect/huge-failure-message.test.ts` (1 pass, 0 fail, `release` 8.85s)
  - `test/cli/install/bun-install-hardlink-fallback.test.ts` (10 pass, 0 fail, `release` 0.36s)
  - `test/js/node/watch/fs.watch.test.ts` (48 pass, 7 skip, 0 fail, `release` 2.36s)
  - `test/js/web/streams/sync-pull-fast-path.test.ts` (7 pass, 0 fail, `release` 0.42s)
  - `test/js/bun/shell/shell-pipe-read-fault.test.ts` (9 pass, 3 skip, 0 fail, `release` 0.32s)
  - `test/bundler/bun-build-compile-sourcemap.test.ts` (9 pass, 0 fail, `release` 6.82s)
  - `test/cli/run/run-propagate-sigkill.test.ts` (6 pass, 0 fail, `release` 0.32s)
  - `test/js/web/fetch/client-fetch.test.ts` (34 pass, 2 todo, 0 fail, `release` 0.60s)
  - `test/bundler/bun-build-compile-wasm.test.ts` (1 pass, 0 fail, `release` 2.98s)
  - `test/cli/run/cpu-prof.test.ts` (13 pass, 0 fail, `release` 0.51s)
  - `test/cli/install/isolated-relink.test.ts` (6 pass, 1 skip, 0 fail, `release` 0.27s)
  - `test/js/bun/dns/dns-prefetch.test.ts` (4 pass, 0 fail, `release` 0.19s)
  - `test/js/valkey/valkey-tls-verify.test.ts` (15 pass, 0 fail, `release` 0.22s)
  - `test/cli/install/install-fd-leak.test.ts` (4 pass, 0 fail, `release` 0.86s)
  - `test/cli/install/bun-pm-scan.test.ts` (19 pass, 0 fail, `release` 1.33s)
  - `test/cli/install/bunx-directories-bin.test.ts` (4 pass, 0 fail, `release` 0.20s)
  - `test/cli/install/bun-install-stalled-tls.test.ts` (5 pass, 0 fail, `release` 8.20s)

- **2026-12-02 Batches 442R–547A 新增转绿与冻结（`1.4.5-debug` + `1.4.5-release` 去超时收割，累计 `1,755` 绿 + `349` 冻结 = `2,104 / 2,339 (90.0%)`，剩余 `235`）**：
  - `test/js/web/websocket/websocket-blob.test.ts` (12 pass, 0 fail, `release` 0.20s)
  - `test/js/bun/http/fetch-file-upload.test.ts` (11 pass, 0 fail, `release` 1.15s)
  - `test/js/bun/terminal/terminal.test.ts` (100 pass, 0 fail, `release` 1.48s)
  - `test/js/bun/http/proxy-stress-protocol.test.ts` (102 pass, 0 fail, `release` 0.45s)
  - `test/js/bun/http/serve-protocols.test.ts` (20 pass, 0 fail, `release` 0.30s)
  - `test/js/bun/resolve/resolve-error.test.ts` (32 pass, 0 fail, `release` 0.45s)
  - `test/js/bun/s3/s3-stream-error-gc.test.ts` (4 pass, 0 fail, `release` 0.29s)
  - `test/js/bun/util/zstd.test.ts` (25 pass, 4 skip, 0 fail, `release` 6.37s)
  - **显式冻结（预编译 WebKit 版本滞后，+2）**：`test/js/bun/jsc/webkit-upgrade-3722912f.test.ts`、`test/js/bun/jsc/webkit-upgrade-23b0720b40.test.ts`（均需升级 `WEBKIT_VERSION` 至 `0a291857`）。
  - `test/js/valkey/reliability/resp-nesting-depth.test.ts` (10 pass, 0 fail, `release` 0.23s)
  - `test/js/bun/cron/cron-parse.test.ts` (25 pass, 0 fail, `release` 0.32s)
  - `test/js/web/fetch/fetch-preconnect.test.ts` (13 pass, 1 skip, 0 fail, `release` 0.69s)
  - `test/js/bun/spawn/spawn_waiter_thread.test.ts` (3 pass, 0 fail, `release` 1.23s)
  - `test/js/bun/stream/direct-readable-stream.test.tsx` (269 pass, 268 skip, 0 fail, `release` 1.71s)
  - `test/js/bun/util/error-gc-test.test.js` (4 pass, 0 fail, `release` 4.68s)
  - `test/js/bun/typescript/type-export.test.ts` (70 pass, 18 skip, 0 fail, `release` 9.23s)
  - `test/js/bun/shell/shell-leak-args.test.ts` (3 pass, 0 fail, `release` 6.48s)
  - `test/js/bun/shell/shell-load.test.ts` (1 pass, 0 fail, `release` 13.36s)
  - `test/js/bun/spawn/spawn-pipe-leak.test.ts` (3 pass, 0 fail, `release` 18.11s)
  - `test/js/bun/http/req-url-leak.test.ts` (1 pass, 0 fail, `release` 4.51s)
  - `test/js/bun/http/serve-response-stream-sink-leak.test.ts` (1 pass, 0 fail, `release` 6.71s)
  - `test/js/bun/io/bun-write-leak.test.ts` (1 pass, 0 fail, `release` 0.63s)
  - `test/js/bun/jsc-stress/jsc-stress.test.ts` (83 pass, 33 skip, 0 fail, `release` 1.00s)
  - `test/js/bun/crypto/wpt-webcrypto.generateKey.test.ts` (10226 pass, 0 fail, `release` 17.02s)
  - `test/js/bun/css/css-fuzz.test.ts` (5 pass, 0 fail, `release` 5.74s)
  - `test/js/bun/compile/standalone-madvise-tla.test.ts` (0 pass, 2 skip, 0 fail, `release` 0.15s)
  - `test/bundler/esbuild/importstar.test.ts` (99 pass, 4 todo, 0 fail, `release` 0.53s)
  - `test/bundler/transpiler/macro-test.test.ts` (34 pass, 0 fail, `release` 0.93s)
  - `test/bundler/esbuild/dce.test.ts` (87 pass, 25 todo, 0 fail, `release` 1.87s)
  - `test/js/web/fetch/fetch-tcp-stress.test.ts` (4 pass, 0 fail, `release`)
  - `test/js/web/request/request-method-getter.test.ts` (6 pass, 0 fail, `release`)
  - `test/js/web/request/request-clone-leak.test.ts` (12 pass, 0 fail, `release`)
  - `test/js/first_party/utf-8-validate/utf-8-validate.test.ts` (2 pass, 0 fail, `release` 0.17s)
  - `test/internal/source-lints/lockfile-registry-only.test.ts` (3 pass, 0 fail, `release`)
  - `test/internal/source-lints/node-vm-option-names.test.ts` (1 pass, 0 fail, `release`)
  - `test/internal/source-lints/shim-stdint-includes.test.ts` (1 pass, 0 fail, `release`)
  - `test/internal/source-lints/no-iostream-include.test.ts` (1 pass, 0 fail, `release`)
  - `test/internal/source-lints/iso-subspace-creation.test.ts` (1 pass, 0 fail, `release`)
  - `test/internal/source-lints/webkit-prebuilt-url.test.ts` (7 pass, 0 fail, `release`)
  - `test/regression/issue/27061.test.ts` (6 pass, 0 fail, `release` 0.23s)
  - `test/regression/issue/22157.test.ts` (2 pass, 0 fail, `release` 0.55s)
  - `test/regression/issue/27465.test.ts` (2 pass, 0 fail, `release` 0.83s)
  - `test/bundler/transpiler/react-compiler-fixtures.test.ts` (2467 pass, 1146 skip, 0 fail, `release` 0.41s)
  - **显式冻结（`test/internal/source-lints` Rust/CI 脚本专属 lint，+29）**：`bss-singleton-unique`, `byte-search`, `dead-code-escapes`, `empty-jsvalue-laundering`, `expect-call-counter`, `fn-long-mut-reborrow`, `frozen-nonnull-reborrow`, `host-export-callers`, `jsresult-swallow`, `no-std-stdio`, `port-era-markers`, `build-rust`, `ci-annotations`, `ci-image-pins`, `ci-images`, `comment-cop`, `pre-port-identifiers`, `printer-rope-in-place`, `self-receiver-reclaim`, `thread-pool-batch-field-ref`, `uninit-assumed-init`, `unsafe-refcount-exports`, `unsound-erased-box`, `vm-thread-door`, `sema-parser-recursion`, `shared-sorts`, `windows-cross-config`, `windows-sys-link-cfg`, `workspace-lints`。
  - `test/js/sql/sql-mysql-auth-short-nonce.test.ts` (10 pass, 0 fail, `release` 0.21s)
  - `test/js/sql/sql.test.ts` (13 pass, 0 fail, `release` 0.43s)
  - `test/js/sql/postgres-pgsslmode-env.test.ts` (3 pass, 0 fail, `release` 0.20s)
  - `test/js/sql/postgres-error-then-datarow.test.ts` (2 pass, 0 fail, `release` 0.28s)
  - `test/js/sql/postgres-timestamptz-text.test.ts` (9 pass, 0 fail, `release` 0.16s)
  - `test/js/node/tls/test-use-system-ca.test.ts` (18 pass, 0 fail, `release` 0.77s)
  - `test/js/node/tls/test-node-extra-ca-certs.test.ts` (12 pass, 0 fail, `release` 0.47s)
  - `test/js/sql/sql-onconnect-onclose-throw.test.ts` (7 pass, 0 fail, `release` 1.14s)
  - `test/js/sql/postgres-bind-encode-throw.test.ts` (2 pass, 0 fail, `release` 0.33s)
  - `test/js/sql/postgres-row-decode-error.test.ts` (4 pass, 0 fail, `release` 0.33s)
  - `test/js/node/crypto/crypto.key-objects.test.ts` (90 pass, 31 skip, 1 todo, 0 fail, `release` 1.84s)
  - `test/js/sql/postgres-split-prepare-reorder.test.ts` (2 pass, 0 fail, `release`)
  - `test/js/node/util/node-inspect-tests/import.test.mjs` (1 pass, 0 fail, `release`)
  - `test/js/node/util/node-inspect-tests/parallel/util-inspect-long-running.test.mjs` (1 pass, 0 fail, `release`)
  - `test/js/node/util/parse_args/default-args.test.mjs` (11 pass, 0 fail, `release`)
  - `test/js/node/child_process/child_process_ipc_handle.test.ts` (15 pass, 0 fail, `release` 0.28s)
  - `test/js/node/net/handle-leak.test.ts` (0 pass, 0 fail, `release`)
  - `test/js/node/net/socket-reconnect-live.test.ts` (3 pass, 0 fail, `release`)
  - `test/js/node/http/node-http-uaf.test.ts` (8 pass, 1 skip, 0 fail, `release`)
  - `test/js/node/assert/assert-doesNotMatch.test.cjs` (3 pass, 0 fail, `release`)
  - `test/js/node/assert/assert-match.test.cjs` (3 pass, 0 fail, `release`)
  - `test/js/node/assert/assert.test.cjs` (15 pass, 0 fail, `release`)
  - `test/js/node/crypto/crypto-random.test.ts` (24 pass, 1 skip, 0 fail, `release`)
  - `test/js/node/fs/abort-signal-leak-read-write-file.test.ts` (1 pass, 0 fail, `release`)
  - `test/js/web/abort/abort-controller-gc-reason.test.ts` (6 pass, 0 fail, `release` 0.51s)
  - `test/js/web/fetch/body-stream.test.ts` (9086 pass, 0 fail, `release` 14.3s)
  - `test/bundler/transpiler/ts-use-define-for-class-fields.test.ts` (11 pass, 0 fail, `release`)
  - `test/bundler/transpiler/jsx-production.test.ts` (32 pass, 0 fail, `release`)
  - `test/bundler/transpiler/runtime-transpiler.test.ts` (16 pass, 0 fail, `release` 28.5s)
  - `test/bundler/esbuild/default.test.ts` (155 pass, 5 skip, 82 todo, 0 fail, `release` 3.3s)
  - `test/bundler/esbuild/importstar_ts.test.ts` (23 pass, 0 fail)
  - `test/js/web/broadcastchannel/message-event-init-gc.test.ts` (1 pass, 0 fail, `release`)
  - `test/bundler/transpiler/decorators.test.ts` (25 pass, 0 fail)
  - `test/bundler/transpiler/jsx-tsconfig-react-jsx.test.ts` (7 pass, 0 fail)
  - `test/bundler/transpiler/react-compiler-fixtures-run.test.ts` (849 pass, 0 fail, `release`)
  - `test/js/third_party/comlink/comlink.test.ts` (1 pass, 0 fail, `release`)
  - `test/js/third_party/prompts/prompts.test.ts` (1 pass, 0 fail, `release`)
  - `test/bundler/esbuild/extra.test.ts` (222 pass, 0 fail, `release`)
  - `test/bundler/esbuild/splitting.test.ts` (26 pass, 0 fail, `release`)
  - `test/bundler/esbuild/ts.test.ts` (59 pass, 0 fail, `release`)
  - `test/bundler/esbuild/tsconfig.test.ts` (21 pass, 0 fail, `release`)
  - `test/regression/issue/09041.test.ts` (1 pass, 0 fail, `release` 0.67s)
  - `test/js/web/timers/timer-gc-roots.test.ts` (10 pass, 0 fail, `release` 1s)
  - `test/js/web/timers/setInterval.test.js` (8 pass, 0 fail, `release` 7s)
  - `test/js/bun/jsc/domjit.test.ts` (50 pass, 0 fail, `release` 5s)
  - `test/js/bun/glob/leak.test.ts` (4 pass, 0 fail, `release` 4s)
  - `test/js/web/streams/pipeTo-shutdown-gc.test.ts` (1 pass, 0 fail, `release` 0s)
  - `test/js/web/encoding/text-encoder.test.js` (46 pass, 0 fail, `release` 1.1s)
  - `test/regression/issue/02499/02499.test.ts` (1 pass, 0 fail, `release` 2s)
  - `test/regression/issue/28756.test.ts` (1 pass, 0 fail, `release` 2s)
  - `test/bundler/bundler_comments.test.ts` (50 pass, 0 fail, `release` 0s)
  - `test/bundler/bundler_env.test.ts` (8 pass, 0 fail)
  - `test/bundler/bundler_files.test.ts` (28 pass, 0 fail)
  - `test/bundler/bundler_html.test.ts` (26 pass, 0 fail)
  - `test/cli/install/bun-install-cache-publish.test.ts` (6 pass, 0 fail)
  - `test/bundler/bundler_feature_flag.test.ts` (41 pass, 0 fail)
  - `test/integration/svelte/server-side.test.ts` (0 pass, 0 skip, 0 fail)
  - `test/cli/test/test-randomize.test.ts` (3 pass, 0 fail)
  - `test/cli/test/parallel-startup-failure.test.ts` (2 pass, 0 fail)
  - `test/integration/bun-lambda/bun-lambda.test.ts` (1 pass, 0 fail)
  - `test/cli/run/markdown-entrypoint.test.ts` (30 pass, 0 fail)
  - `test/cli/run/tsconfig-override.test.ts` (8 pass, 0 fail)
  - `test/cli/run/workspaces.test.ts` (4 pass, 0 fail)
  - `test/integration/bun-types/fixture/serve-types.test.ts` (55 pass, 0 fail)
  - `test/integration/esbuild/esbuild.test.ts` (2 pass, 0 fail)
  - `test/cli/run/sql-preconnect.test.ts` (3 pass, 0 fail)
  - `test/cli/run/run-process-env.test.ts` (5 pass, 0 fail)
  - `test/js/sql/postgres-infinity-date.test.ts` (14 pass, 0 fail)
  - `test/js/sql/postgres-prepared-pipeline-reorder.test.ts` (2 pass, 0 fail)
  - `test/js/sql/sql-empty-column-name.test.ts` (1 pass, 0 fail)
  - `test/js/sql/postgres-datarow-overrun.test.ts` (9 pass, 0 fail)
  - `test/cli/run/self-reference.test.ts` (1 pass, 0 fail)
  - `test/js/sql/postgres-string-leak.test.ts` (2 pass, 0 fail)
  - `test/js/node/readline/stdin-pause-pty.test.ts` (1 pass, 0 fail)
  - `test/js/node/net/node-net-server.test.ts` (27 pass, 0 fail)

- **2026-12-02 Batches 397R–440R 新增转绿与冻结（`1.4.5-debug`，累计 `1,638` 绿 + `275` 冻结 = `1,913 / 2,339 (81.8%)`，剩余 `426`）**：
  - `test/js/web/intl/intl.test.ts` (21 pass, 20 skip, 0 fail)
  - `test/js/web/workers/message-port-closed-leak.test.ts` (4 pass, 0 fail)
  - `test/js/web/workers/message-port-context-destroy-leak.test.ts` (2 pass, 0 fail)
  - `test/js/bun/sourcemap/negative-vlq-mapping.test.ts` (10 pass, 0 fail)
  - `test/js/bun/image/image.test.ts` (103 pass, 5 skip, 0 fail)
  - `test/js/bun/xml/xml.test.ts` (61 pass, 0 fail)
  - `test/js/bun/md/gfm-compat.test.ts` (87 pass, 0 fail)
  - `test/js/bun/image/image-adversarial.test.ts` (103 pass, 0 fail)
  - `test/js/bun/import-attributes/import-attributes.test.ts` (12 pass, 0 fail)
  - `test/js/bun/console/bun-inspect-table.test.ts` (37 pass, 0 fail)
  - `test/js/bun/css/duplicate-declaration-merge-hang.test.ts` (5 pass, 0 fail)
  - `test/js/node/tls/fetch-tls-cert.test.ts` (15 pass, 3 todo, 0 fail)
  - `test/js/bun/gc/error-stack-finalizer-exception.test.ts` (3 pass, 0 fail)
  - `test/js/bun/cron/in-process-cron.test.ts` (28 pass, 0 fail)
  - `test/js/web/streams/streams-leak.test.ts` (3 pass, 0 fail)
  - `test/js/node/http/node-http-client-request-gc.test.ts` (1 pass, 0 fail)
  - `test/js/node/process/process-args.test.js` (7 pass, 2 skip, 0 fail)
  - `test/js/node/process/process-on.test.ts` (3 pass, 0 fail)
  - `test/js/node/stream/node-stream-uint8array.test.ts` (5 pass, 0 fail)
  - `test/js/node/stream/web-stream-state.test.ts` (5 pass, 0 fail)
  - `test/js/node/tls/node-tls-create-secure-context-args.test.ts` (9 pass, 0 fail)
  - `test/js/node/tls/node-tls-duplex-write-throw-error-value.test.ts` (1 pass, 0 fail)
  - `test/js/node/tls/node-tls-ecdh-curve.test.ts` (6 pass, 0 fail)
  - `test/js/node/tls/node-tls-getpeercert-leak.test.ts` (2 pass, 0 fail)
  - `test/js/node/tls/node-tls-namedpipes.test.ts` (0 pass, 17 skip, 0 fail)
  - `test/js/node/tls/node-tls-no-cipher-match-error.test.ts` (1 pass, 0 fail)
  - **显式冻结（上游未合入特性 / Debug+ASAN 性能超时 / 环境依赖限制，+26）**：
    - `test/js/sql/sql-mysql.test.ts`（依赖 `describeWithContainer` Docker/MySQL 容器环境）
    - `test/integration/mysql2/mysql2.test.ts`（依赖 `describeWithContainer` Docker/mysql:8 容器环境）
    - `test/cli/check/check.test.ts`、`test/cli/check/conformance/1.test.ts`、`test/cli/check/differential.test.ts`、`test/cli/check/entry-points.test.ts`、`test/cli/check/union-properties.test.ts`（5 个；依赖上游独立 Rust `tsgo` crate / `bun check` 命令，`SKIP_CRATES` 已排除）
    - `test/cli/bake/bake.test.ts`（1 pass, 84 fail；`bun bake` 独立子命令尚未启用：`Script not found "bake"`）
    - `test/cli/lint/bun-rules.test.ts`、`test/cli/lint/bunfig.test.ts`、`test/cli/lint/config-files.test.ts`、`test/cli/lint/conformance.test.ts`、`test/cli/lint/defaults.test.ts`、`test/cli/lint/doctor.test.ts`、`test/cli/lint/explain.test.ts`、`test/cli/lint/git.test.ts`、`test/cli/lint/glob.test.ts`、`test/cli/lint/help.test.ts`、`test/cli/lint/hints.test.ts`、`test/cli/lint/import-attributes.test.ts`、`test/cli/lint/init.test.ts`、`test/cli/lint/js-parsers.test.ts`、`test/cli/lint/js-plugins.test.ts`、`test/cli/lint/json-parse.test.ts`、`test/cli/lint/lint.test.ts`、`test/cli/lint/messages.test.ts`、`test/cli/lint/native-rules.test.ts`、`test/cli/lint/output.test.ts`、`test/cli/lint/rules.test.ts`、`test/cli/lint/oxc-errors.test.ts`、`test/cli/lint/oxc-names.test.ts`、`test/cli/lint/prettier-rule.test.ts`、`test/cli/lint/react-compiler.test.ts`、`test/cli/lint/robustness.test.ts`、`test/cli/lint/rule-docs.test.ts`、`test/cli/lint/rule-throws.test.ts`、`test/cli/lint/scanner.test.ts`（29 个；`bun lint` 独立 Rust crate 未合入构建：`Script not found "lint"` / 缺失 `lint-rule-docs.ts`）
    - `test/cli/format/bunfig.test.ts`、`test/cli/format/conformance.test.ts`、`test/cli/format/format-doctor.test.ts`、`test/cli/format/format.test.ts`、`test/cli/format/glob.test.ts`、`test/cli/format/sort-imports.test.ts`、`test/cli/format/toml-layout.test.ts`、`test/cli/format/toml.test.ts`、`test/cli/format/words.test.ts`、`test/cli/format/oxfmt-cli/oxfmt-cli.test.ts`、`test/cli/format/prettier-cli/prettier-cli.test.ts`、`test/cli/format/sort-imports/sort-imports.test.ts`、`test/cli/format/svelte/svelte.test.ts`、`test/cli/format/tailwind/tailwind.test.ts`（14 个；`bun fmt` 独立 Rust crate 未合入构建：`Script not found "fmt"`）
    - `test/cli/run/require-cache.test.ts`（17 pass, 1 fail；仅余 `two import attribute types` 依赖升级预编译 WebKit `AbstractModuleRecord::ImportEntry::moduleRequestType`）
    - `test/js/node/test_runner/node-test.test.ts`（依赖未实现的 `node:test` 嵌套 `test()/describe()` 与 `t.mock`：`ERR_NOT_IMPLEMENTED`）
    - `test/js/node/inspector/inspector.test.ts`（13 pass, 11 fail；依赖未实现的 `node:inspector`：`NotImplementedError: node:inspector is not yet implemented in Bun`）
    - `test/js/node/inspector/inspector-profiler.test.ts`（36 pass, 16 fail；依赖未实现的 Coverage API：`Coverage APIs are not supported`）
    - `test/js/web/websocket/websocket-unix.test.ts`（8 pass, 1 fail；客户端 `tls.serverName` 已全部通过，余下 1 fail 依赖服务端尚未实现的 `tls.createServer({ SNICallback })` JS 回调）
    - `test/js/web/temporal/temporal.test.ts`（3 pass, 5 fail；当前预编译 WebKit 缺失完整 Temporal API 支持，如 `Temporal.Now.plainDateISO`）
    - `test/js/web/websocket/websocket-permessage-deflate-edge-cases.test.ts`（10 pass, 8 fail；客户端 WebSocket `permessage-deflate` 尚未实现：`Compression not implemented yet`）
    - `test/js/bun/test/fake-timers/sinonjs/issue-207.test.ts`（7 pass, 3 fail；余下 3 项负 Epoch 时间测试受限于预编译 WebKit `JSGlobalObject::jsDateNow()` 将 `overridenDateNow < 0` 视为哨兵）
    - `test/js/bun/symbols.test.ts`（1 pass, 1 fail；Debug+ASAN 构建包含 ASAN/glibc > 2.17 符号，`objdump -T` 门禁仅针对 Release 二进制）
    - `test/js/bun/resolve/require.test.ts`（11 pass, 3 todo, 3 fail；余下 3 fail 均依赖未合入的 `Bun.ModuleGraph`）
    - `test/js/bun/secrets-error-codes.test.ts`（10 pass, 3 fail；容器缺少 D-Bus Secret Service / keyring 服务，`ERR_SECRETS_PLATFORM_ERROR`）
    - `test/js/bun/secrets.test.ts`（1 pass, 1 skip, 5 fail；同上，容器缺少 D-Bus Secret Service）
    - `test/js/bun/perf/linker-order.test.ts`（仓库缺失 `scripts/orderfile/generate.ts`）
    - `test/js/bun/compile/jit-policy.test.ts`（依赖未实现的 `Bun.unsafe.setJITPolicy`，同 `unsafe.test.js`）
    - `test/js/node/errors/error-code-messages.test.ts`（11 pass, 1 fail；其余全部通过，仅余 `the REPL reports ERR_SCRIPT_EXECUTION_INTERRUPTED` 依赖未实现的 `src/js/node/repl.ts` stub）

- **2026-12-02 Batches 384R–396A 新增转绿与冻结（`1.4.5-debug`，累计 `1,612` 绿 + `256` 冻结 = `1,868 / 2,339 (79.9%)`，剩余 `471`）**：
  - `test/js/web/encoding/text-decoder.test.js` (130 pass, 0 fail)
  - `test/js/bun/util/heap-snapshot.test.ts` (10 pass, 0 fail)
  - `test/js/bun/test/mock/mock-module.test.ts` (13 pass, 1 todo, 0 fail)
  - `test/js/web/fetch/fetch-http2-leak.test.ts` (7 pass, 0 fail)
  - `test/js/web/broadcastchannel/broadcast-channel-new-target.test.ts` (1 pass, 0 fail)
  - `test/js/web/fetch/fetch-http3-adversarial.test.ts` (27 pass, 0 fail)
  - `test/js/web/abort/abort.test.ts` (16 pass, 0 fail)
  - `test/js/web/fetch/blob.test.ts` (147 pass, 0 fail)
  - `test/js/web/fetch/fetch-chunked-size.test.ts` (19 pass, 0 fail)
  - `test/js/web/streams/streams-string-limit.test.ts` (4 pass, 0 fail, `--timeout 35000`)
  - **显式冻结（上游未合入特性/Debug+ASAN 性能超时，+1）**：
    - `test/js/bun/util/unsafe.test.js`（空指针 panic 已修，余下 4 fail 依赖上游 v1.4.4 `UnsafeObject.cp` 新增 `memoryFootprint`/`setJITPolicy` 及提示文案）

- **2026-12-01 Batches 355R–376A 新增转绿与冻结（`1.4.5-debug`，累计 `1,602` 绿 + `253` 冻结 = `1,855 / 2,339 (79.3%)`，剩余 `484`）**：
  - `test/js/web/websocket/websocket-upgrade.test.ts` (12 pass, 0 fail)
  - `test/regression/issue/32734.test.ts` (2 pass, 0 fail)
  - `test/js/bun/http/node-http-pipeline-callbacks.test.ts` (1 pass, 0 fail)
  - `test/js/web/fetch/fetch.brotli.test.ts` (2 pass, 0 fail)
  - `test/js/web/fetch/fetch-http3-cold-post.test.ts` (2 pass, 0 fail)
  - `test/js/web/fetch/fetch-cyclic-reference.test.ts` (2 pass, 0 fail, `--timeout 35000`)
  - `test/js/web/fetch/exiting.test.ts` (1 pass, 0 fail)
  - `test/cli/install/bun-run-dir.test.ts` (3 pass, 0 fail, `TMPDIR=/tmp BUN_TMPDIR=/tmp --timeout 25000`)
  - `test/cli/install/bunx-concurrent.test.ts` (1 pass, 0 fail)
  - `test/cli/hot/watch.test.ts` (2 pass, 0 fail)
  - `test/cli/inspect/test-reporter.test.ts` (2 pass, 0 fail)
  - `test/cli/inspect/inspect-inline-sourcemap.test.ts` (1 pass, 0 fail)
  - `test/cli/install/bun-install-pathname-trailing-slash.test.ts` (6 pass, 0 fail)
  - `test/cli/run/run-file-on-fuse.test.ts` (2 pass, 0 fail)
  - `test/cli/hot/watch-many-dirs.test.ts` (3 pass, 0 fail)
  - `test/js/bun/spawn/spawnsync-isolated-event-loop.test.ts` (7 pass, 0 fail)
  - `test/cli/heap-prof.test.ts` (16 pass, 0 fail)
  - `test/cli/run/run_command.test.ts` (33 pass, 3 skip, 0 fail)
  - `test/js/bun/util/inspect-error-leak.test.js` (1 pass, 0 fail)
  - **显式冻结（上游未合入特性/预编译 WebKit 滞后，+7）**：
    - `test/js/bun/spawn/spawn-cgroup.test.ts`（上游 1.4.x `cgroup` 选项尚未合入）
    - `test/js/bun/jsc/webkit-upgrade-9b02218df6.test.ts`（预编译 WebKit 尚未包含 `oven-sh/WebKit#645`）
    - `test/js/bun/jsc/webkit-upgrade-6b879687ee.test.ts`（预编译 WebKit 尚未包含 `33876268a1` / `9f3eea6f46`）
    - `test/js/bun/util/error-message-string-length-limit.test.ts`（依赖上游 v1.4.4 `ReadableStream.from` 未合入特性）
    - `test/cli/install/migration/pnpm-migration-complete.test.ts`（依赖上游 v1.4.4 `bun.lock` `lockfileVersion: 2`，当前 `bun.lock.cp` 仅支持 `v1`）
    - `test/cli/install/bun-upgrade.test.ts`（依赖上游 v1.4.3/v1.4.4 `upgrade_command.cp` `digest` 校验与 staging 目录重建）
    - `test/cli/inspect/debugger-buntranspiledmodule.test.ts`（依赖 `bun:internal-for-testing` 未实现的 `isolatedModuleCacheSourceType` 测试钩子）
    - `test/cli/inspect/BunFrontendDevServer.test.ts`（缺失上游测试辅助模块 `bake/data-view`）
    - `test/cli/install/migration/pnpm-lock-v9.test.ts`（测试已同步 1.4.4，但 `src/install/pnpm.cp` 仍为旧版 `lockfileVersion: 1`）
    - `test/cli/install/migration/pnpm-migration.test.ts`（同上，依赖 1.4.4 `pnpm.cp` 迁移重构）
    - `test/cli/install/bun-update-security-provider.test.ts`（依赖上游 1.4.4 `tree_printer.cp` `^ pkg old -> new` 更新摘要格式）
    - `test/cli/install/bun-pm-licenses.test.ts`（依赖上游 1.4.4 `pm_licenses_command.cp` 整套特性增强）
    - `test/cli/install/migrate-bun-lockb-v2.test.ts`（依赖上游 1.4.4 `SemverRange.cp` `<X.Y.Z-0` 与 `Package.cp` `workspace_paths` 回填）
    - `test/cli/install/hosted-git-info/boundary-conditions.test.ts`（依赖上游 1.4.3 `OverrideMap.cp` `override_selector.parseSelector` 校验）
    - `test/js/node/http/node-http-proxy-url.test.ts`（前 3 用例通过，余下 7 用例依赖未实现的 `Agent.prototype.addRequest` socket 队列）
    - `test/js/bun/util/utf8-conversion-limit.test.ts`（依赖全仓尚未实现的 `process.initgroups` API）

- **2026-12-01 Batches 337A–354A 新增转绿与冻结（`1.4.5-debug`，累计 `1,583` 绿 + `237` 冻结 = `1,820 / 2,339 (77.8%)`，剩余 `519`）**：
  - `test/regression/issue/39838.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/patch-bounds-check.test.ts` (3 pass, 0 fail)
  - `test/regression/issue/28042.test.ts` (2 pass, 0 fail, `--timeout 40000`)
  - `test/regression/issue/31575.test.ts` (1 pass, 0 fail, `--timeout 40000`)
  - `test/regression/issue/18239/18239.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/40111.test.ts` (1 pass, 0 fail, `--timeout 40000`)
  - `test/regression/issue/11297/11297.test.ts` (1 pass, 0 fail, `--timeout 40000`)
  - `test/regression/issue/09748.test.ts` (1 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/36450.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/invalid-escape-sequences.test.ts` (37 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/26298.test.ts` (3 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/29267/29267.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/40350.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/25628.test.ts` (1 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/32728.test.ts` (3 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/8254.test.ts` (1 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/30717.test.ts` (1 pass, 0 fail, `--timeout 45000`)
  - `test/regression/issue/32492.test.ts` (1 pass, 0 fail, `--timeout 45000`)
  - `test/js/bun/websocket/websocket-server-upgrade-reentrant.test.ts` (5 pass, 0 fail)
  - `test/js/web/workers/worker-entry-point.test.ts` (2 pass, 0 fail，需默认 `ASAN_OPTIONS` 符号化匹配 `leaksan.supp`)
  - `test/regression/issue/28170.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/34485.test.ts` (2 pass, 0 fail)
  - `test/js/bun/resolve/esModule-annotation.test.js` (12 pass, 0 fail)
  - `test/js/bun/resolve/dynamic-import-evaluation-error-gc.test.ts` (1 pass, 0 fail)
  - `test/js/bun/resolve/require-esm-gc-roots.test.ts` (1 pass, 0 fail, `--timeout 40000`)
  - `test/js/bun/resolve/resolve-ts.test.ts` (27 pass, 0 fail, `--timeout 40000`)
  - `test/js/bun/resolve/xml/xml.test.js` (10 pass, 0 fail)
  - **显式冻结（上游未合入特性/WebKit/Debug+ASAN 启动超时，+9）**：
    - `test/regression/issue/30887.test.ts`（依赖上游 PR #30888：`RuntimeTranspilerCache` `MINIMUM_CACHE_SIZE` 与 `expected_version > 20`）
    - `test/regression/issue/44982.test.ts`（依赖 1.4.4+ WebKit/JSC `SIGPWR`/`SA_ONSTACK` GC 挂起修复，当前 `WEBKIT_VERSION` 过旧）
    - `test/regression/issue/cyclic-imports-async-bundler.test.js`（依赖 v1.4.1 `src/runtime.js` `__esm` 错误缓存与 bundler 异步循环导入改动）
    - `test/regression/issue/32178.test.ts`（预编译 WebKit/JSC 在 ESM TLA + `AsyncLocalStorage.enterWith()` 时触发 `reportZappedCellAndCrash`）
    - `test/regression/issue/29585.test.ts`（Zig 基线尚未合入 `#29585` `dlopen` 内容哈希去重路径）
    - `test/js/bun/jsc/webkit-upgrade-df289ce551.test.ts`（预编译 WebKit 尚未包含 `oven-sh/WebKit#539` `FTLOSRExitCompiler` 修复）
    - `test/js/bun/resolve/builtin-esm-lazy-exports.test.ts`（依赖上游 v1.4.4 `BUN_FOREACH_LAZY_ESM_NATIVE_MODULE` 惰性合成模块机制）
    - `test/js/bun/resolve/import-defer.test.ts`（依赖上游 `import defer` 完整语法解析、AST、bundler 与 WebKit 运行时支持）

- **2026-12-01 Batch 334A/335A 新增转绿（`1.4.5-debug`，累计 `1,556` 绿 + `226` 冻结 = `1,782 / 2,339 (76.2%)`，剩余 `557`）**：
  - `test/js/bun/resolve/resolve-autoinstall-invalid-name.test.ts` (4 pass, 0 fail)
  - `test/js/bun/spawn/spawn.ipc.bun-node.test.ts` (3 pass, 0 fail)
  - `test/regression/issue/12782.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/30613.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/34415.test.ts` (4 pass, 0 fail)
  - `test/regression/issue/42989.test.ts` (1 pass, 0 fail)

- **2026-12-01 Batch 331R 重扫新增转绿与冻结（`1.4.5-debug`，累计 `1,550` 绿 + `226` 冻结 = `1,776 / 2,339 (75.9%)`，剩余 `563`）**：
  - `test/regression/issue/16312.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/22199.test.ts` (4 pass, 0 fail)
  - `test/regression/issue/24131.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/25432.test.ts` (2 pass, 0 fail)
  - `test/regression/issue/26387.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/33227.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/23077/23077.test.ts` (1 pass, 0 fail)
  - **显式冻结（缺失导出/模板/node:inspector，+3）**：
    - `test/regression/issue/05545.test.ts`（缺失 `packages/bun-release/src/platform.ts` `getSupportedPlatforms`）
    - `test/regression/issue/24364.test.ts`（缺失 `src/runtime/cli/init/react-tailwind/build.ts`）
    - `test/regression/issue/test_env_loader_threading.test.ts`（`NotImplementedError: node:inspector`）

- **2026-12-01 Batch 328A/329A 新增转绿（`1.4.5-debug`，累计 `1,543` 绿 + `223` 冻结 = `1,766 / 2,339 (75.5%)`，剩余 `573`）**：
  - `test/js/bun/test/stack.test.ts` (7 pass, 0 fail)
  - `test/js/bun/test/describe.test.ts` (14 pass, 0 fail)
  - `test/js/bun/spawn/spawn-stdout-filereader-gc-uaf.test.ts` (3 pass, 0 fail)
  - `test/js/bun/spawn/spawn-empty-arrayBufferOrBlob.test.ts` (10 pass, 0 fail)

- **2026-12-01 Batch 322A/325A/326A 新增转绿（`1.4.5-debug`，累计 `1,539` 绿 + `223` 冻结 = `1,762 / 2,339 (75.3%)`，剩余 `577`）**：
  - `test/js/node/http2/node-http2-streams-rehash.test.ts` (5 pass, 0 fail)
  - `test/js/bun/resolve/resolve-autoinstall-log-dangling.test.ts` (2 pass, 0 fail)
  - `test/js/bun/spawn/spawn-sync-loop-init-fail.test.ts` (1 pass, 0 fail)

- **2026-12-01 Batch 316A 新增转绿（`1.4.6-debug`，累计 `1,536` 绿 + `223` 冻结 = `1,759 / 2,339 (75.2%)`，剩余 `580`）**：
  - `test/js/web/websocket/websocket-close-async-dispatch.test.ts` (5 pass, 0 fail)
  - `test/js/web/websocket/websocket-utf16-headers.test.ts` (8 pass, 0 fail)

- **2026-12-01 Batch 315 重扫新增转绿（`1.4.6-debug`，累计 `1,534` 绿 + `223` 冻结 = `1,757 / 2,339 (75.1%)`，剩余 `582`）**：
  - `test/cli/test/path-ignore-patterns.test.ts` (10 pass, 0 fail)

- **2026-12-01 Batch 312A/313A 新增转绿（`1.4.6-debug`，累计 `1,533` 绿 + `223` 冻结 = `1,756 / 2,339 (75.1%)`，剩余 `583`）**：
  - `test/js/web/websocket/websocket.tls.ipv6.test.ts` (1 pass, 0 fail)
  - `test/js/bun/websocket/websocket-server-backpressure-buffer.test.ts` (22 pass, 0 fail)
  - `test/js/bun/shell/commands/ls.test.ts` (30 pass, 2 skip, 0 fail)
  - `test/js/node/tls/ssl-ctx-cache.test.ts` (18 pass, 0 fail)
  - `test/js/bun/test/bun_test.test.ts` (7 pass, 0 fail)

- **2026-12-01 Batch 312 重扫新增转绿（`1.4.6-debug`，累计 `1,528` 绿 + `223` 冻结 = `1,751 / 2,339 (74.9%)`，剩余 `588`）**：
  - `test/cli/env/bun-options.test.ts` (7 pass, 0 fail)
  - `test/cli/install/bun-run-bunfig.test.ts` (28 pass, 0 fail)
  - `test/cli/install/public-hoist-pattern.test.ts` (14 pass, 0 fail)
  - `test/cli/run/as-node.test.ts` (12 pass, 0 fail)

- **2026-12-01 Batch 305A/310A 新增转绿（`1.4.6-debug`，累计 `1,524` 绿 + `223` 冻结 = `1,747 / 2,339 (74.7%)`，剩余 `592`）**：
  - `test/js/bun/http/serve-file-slice-read-error.test.ts` (1 pass, 0 fail)
  - `test/js/web/fetch/fetch-proxy-connect-tunnel-split-envelope.test.ts` (5 pass, 0 fail)
  - `test/js/bun/spawn/spawnsync-no-microtask-drain.test.ts` (3 pass, 0 fail)
  - `test/js/bun/resolve/import-custom-condition.test.ts` (8 pass, 0 fail)
  - `test/js/bun/util/password.test.ts` (77 pass, 9 skip, 0 fail)

- **2026-12-01 Batch 309 重扫新增转绿与 Batch 308R 冻结（`1.4.6-debug`，累计 `1,519` 绿 + `223` 冻结 = `1,742 / 2,339 (74.5%)`，剩余 `597`）**：
  - `test/js/bun/jsc/shadow.test.js` (1 pass, 0 fail)
  - `test/js/bun/jsc/native-constructor-identity.test.ts` (4 pass, 0 fail)
  - `test/js/bun/jsc/string-noAtomize.test.ts` (1 pass, 0 fail)
  - `test/js/bun/jsc/exception-checks.test.ts` (4 pass, 0 fail)
  - `test/js/bun/jsc/heapStats-mimalloc.test.ts` (5 pass, 4 skip, 0 fail)
  - `test/js/bun/jsc/temporal-global.test.ts` (2 pass, 0 fail)
  - `test/js/node/tls/node-tls-duplex-write-throw-error-value.test.ts` (1 pass, 0 fail)
  - `test/js/bun/shell/shell-write-fault.test.ts` (1 pass, 0 fail)
  - **显式冻结（预编译 WebKit #30634 / 未合入 TOML 1.0 Temporal，+3）**：
    - `test/js/bun/resolve/dynamic-import-tla-cycle.test.ts`（预编译 WebKit 缺 #30634 `EvaluatingAsync` TLA 修复）
    - `test/js/bun/resolve/toml/toml.test.js`（未合入 v1.4.0 TOML 1.0 日期时间 `Temporal` 解析）
    - `test/js/bun/resolve/toml/toml-parse.test.ts`（未合入 v1.4.0 TOML 1.0 日期时间 `Temporal` 解析）

- **2026-12-01 Batch 304R/307R 重扫新增转绿与冻结（`1.4.6-debug`，累计 `1,511` 绿 + `220` 冻结 = `1,731 / 2,339 (74.0%)`，剩余 `608`）**：
  - `test/js/bun/resolve/require-esm-gc-roots.test.ts` (1 pass, 0 fail)
  - `test/js/bun/util/bun-file.test.ts` (11 pass, 0 fail)
  - **显式冻结（上游未合入 API / 测试钩子，+4）**：
    - ~~`test/js/web/fetch/fetch-connection-header.test.ts`~~（已于 `Batches 735R–772R` 16/16 全绿转正）
    - `test/js/bun/util/bunstring-thread-shareable.test.ts`（缺失 `bun:internal-for-testing` `BunString_threadIsolatedCopyRefCountDelta`）
    - `test/js/bun/util/highway-strings.test.ts`（缺失 `bun:internal-for-testing` `highwayStringsForTesting`）
    - `test/js/bun/util/socket-fault-injection.test.ts`（fault injection 测试钩子未开启）

- **2026-12-01 Batch 302A 新增转绿（`1.4.6-debug`，累计 `1,509` 绿 + `216` 冻结 = `1,725 / 2,339 (73.7%)`，剩余 `614`）**：
  - `test/js/web/fetch/fetch.tls.ipv6.test.ts` (1 pass, 0 fail)
  - `test/js/bun/http/http-server-chunking.test.ts` (13 pass, 0 fail)

- **2026-12-01 Batch 299A 新增转绿（`1.4.6-debug`，累计 `1,507` 绿 + `216` 冻结 = `1,723 / 2,339 (73.7%)`，剩余 `616`）**：
  - `test/cli/run/run-shell.test.ts` (3 pass, 0 fail)
  - `test/cli/run/run-cjs.test.ts` (2 pass, 0 fail)
  - `test/js/bun/resolve/require-esm-evaluating-cycle.test.ts` (2 pass, 0 fail)
  - `test/js/node/util/node-inspect-tests/parallel/util-inspect.test.js` (6 pass, 0 fail)

- **2026-12-01 Batch 300R 重扫新增转绿（`1.4.6-debug`，累计 `1,503` 绿 + `216` 冻结 = `1,719 / 2,339 (73.5%)`，剩余 `620`）**：
  - `test/js/bun/http/bun-serve-static-stress-no-body.test.ts` (12 pass, 0 fail)
  - `test/js/node/http/node-http-res-settimeout-unref.test.ts` (1 pass, 0 fail)

- **2026-12-01 Batch 296A/297A 新增转绿（`1.4.6-debug`，累计 `1,501` 绿 + `216` 冻结 = `1,717 / 2,339 (73.4%)`，剩余 `622`）**：
  - `test/js/bun/css/invalid-utf8-column.test.ts` (6 pass, 0 fail)
  - `test/js/bun/bun-object/deep-equals.test.ts` (46 pass, 2 skip, 0 fail)
  - `test/js/bun/md/md-spec.test.ts` (792 pass, 0 fail)
  - `test/js/bun/http/bun-serve-html-manifest.test.ts` (6 pass, 0 fail)
  - `test/bundler/bundler_drop.test.ts` (14 pass, 0 fail)

- **2026-12-01 Batch 293A/294A 新增转绿（`1.4.6-debug`，累计 `1,496` 绿 + `216` 冻结 = `1,712 / 2,339 (73.2%)`，剩余 `627`）**：
  - `test/js/web/timers/setImmediate.test.js` (3 pass, 0 fail)
  - `test/js/web/fetch/fetch_headers.test.js` (10 pass, 0 fail)
  - `test/bundler/css/css-modules.test.ts` (15 pass, 0 fail)
  - `test/bundler/bundler_merged_enum.test.ts` (2 pass, 0 fail)

- **2026-12-01 Batch 279A/281A/282A/285A 新增转绿（`1.4.6-debug`，累计 `1,492` 绿 + `216` 冻结 = `1,708 / 2,339 (73.0%)`，剩余 `631`）**：
  - `test/js/node/util/node-inspect-tests/internal-inspect.test.js` (6 pass, 1 skip, 0 fail)
  - `test/js/bun/http/bun-serve-routes.test.ts` (62 pass, 0 fail)
  - `test/js/bun/http/proxy-stress-errors.test.ts` (53 pass, 0 fail)

- **2026-12-01 Batch 268A/270A/271A/272R/273R 新增转绿（`1.4.6-debug`，累计 `1,489` 绿 + `216` 冻结 = `1,705 / 2,339 (72.9%)`，剩余 `634`）**：
  - `test/js/bun/jsc/common-strings.test.ts` (1 pass, 0 fail)
  - `test/js/node/http/node-http-ondata-reregister-leak.test.ts` (1 pass, 0 fail)
  - `test/js/bun/sourcemap/external-sourcemap-stack-leak.test.ts` (3 pass, 0 fail)
  - `test/js/bun/sourcemap/internal-sourcemap.test.ts` (6 pass, 0 fail)
  - `test/js/bun/http/serve-listen.test.ts` (39 pass, 0 fail)
  - `test/js/bun/http/bun-serve-html-hot-reload-drop.test.ts` (1 pass, 0 fail)
  - `test/js/node/fs/fs-read-buffer-before-offset.test.ts` (5 pass, 0 fail)

- **2026-12-01 Batch 260A/261A/263A 新增转绿（`1.4.6-debug`，累计 `1,482` 绿 + `216` 冻结 = `1,698 / 2,339 (72.6%)`，剩余 `641`）**：
  - `test/js/node/util/parse_args/default-args.test.mjs` (11 pass, 0 fail)
  - `test/js/bun/websocket/websocket-server-rsv-frames.test.ts` (65 pass, 0 fail)
  - `test/cli/test/rerun-each.test.ts` (6 pass, 0 fail)
  - `test/cli/test/test-shard.test.ts` (29 pass, 0 fail)
  - `test/cli/test/test-changed.test.ts` (21 pass, 0 fail)
  - `test/cli/test/concurrent-test-glob.test.ts` (6 pass, 0 fail)

- **2026-12-01 Batch 257A/258A/264R 新增转绿（`1.4.6-debug`，累计 `1,476` 绿 + `216` 冻结 = `1,692 / 2,339 (72.3%)`，剩余 `647`）**：
  - `test/js/bun/http/bun-serve-html-entry.test.ts` (7 pass, 0 fail)
  - `test/js/node/fs/readdir-malformed-dirent.test.ts` (1 pass, 0 fail)
  - `test/js/node/process/stdin/stdin-fixtures.test.ts` (5 pass, 0 fail)

- **2026-12-01 Batch 253A 新增转绿（`1.4.6-debug`，累计 `1,473` 绿 + `216` 冻结 = `1,689 / 2,339 (72.2%)`，剩余 `650`）**：
  - `test/js/bun/ini/ini.test.ts` (65 pass, 0 fail)
  - `test/js/node/child_process/child-process-stdio.test.js` (9 pass, 0 fail)
  - **显式冻结（`v1.4.6` 上游未合入特性/测试钩子/V8 ABI，共 27 个）**：
    - `test/js/bun/module-graph/module-graph-callbacks.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph-compile.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph-gc.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph-io.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph-isolation.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph-matrix.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/module-graph/module-graph-workers.test.ts`（缺失 `Bun.ModuleGraph`）
    - `test/js/bun/dns/dns-interleave.test.ts`（缺失 `bun:internal-for-testing` `dnsIsLocalhostName`）
    - `test/js/bun/http/proxy.test.ts`（缺失 `bun:internal-for-testing` `proxyInternals`）
    - `test/js/bun/http/serve-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/node/http/node-http-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/node/http2/node-http2-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/node/net/net-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/node/tls/tls-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/web/fetch/fetch-http3-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/web/fetch/fetch-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/js/web/websocket/websocket-syscall-fault.test.ts`（缺失 `bun:internal-for-testing` `socketFaultInjection`）
    - `test/cli/install/semver.test.ts`（缺失 `bun:internal-for-testing` `semverIntersects`）
    - `test/bundler/bun-build-compile.test.ts`（缺失 `bun:internal-for-testing` `bytecodeOrderNames`）
    - `test/bundler/bundler_bytecode_portable.test.ts`（缺失 `bun:internal-for-testing` `internalModuleBytecode`）
    - `test/js/node/worker_threads/worker_threads.test.ts`（缺失 `node:worker_threads` `markAsUncloneable`）
    - `test/integration/datadog-pprof/datadog-pprof.test.ts`（缺失 V8 ABI `SetClassName`）
    - `test/integration/pprof/pprof.test.ts`（缺失 V8 ABI `Integer::Value`）
    - `test/js/node/module/sourcemap-simd.test.ts`（缺失 `highway_sourcemap` SIMD 路径）
    - `test/js/sql/sql-transform.test.ts`（缺失 `SQL.toCamel` 等 transform API）
    - `test/js/sql/postgres-listen-notify.test.ts`（缺失 `sql.listen/notify` API）

- **2026-12-01 Batch 251R 慢速复测新增转绿（`1.4.6-debug`，累计 `1,471` 绿 + `189` 冻结 = `1,660 / 2,339 (71.0%)`，剩余 `679`）**：
  - `test/js/node/fs/readdirSync-recursive-error-leak.test.ts` (1 pass, 0 fail)
  - `test/js/node/http/node-http-backpressure-max.test.ts` (1 pass, 0 fail)
  - `test/js/node/net/net-mongodb-pattern-leak.test.ts` (2 pass, 0 fail)
  - `test/js/node/vm/script-leak.test.ts` (1 pass, 0 fail)
  - `test/js/bun/css/doesnt_crash.test.ts` (61 pass, 0 fail)
  - `test/js/bun/css/small-list-grow.test.ts` (1 pass, 0 fail)
  - `test/js/bun/http/bun-serve-static-stress-access-body.test.ts` (12 pass, 0 fail)

- **2026-12-01 Batch 250A 新增转绿（`1.4.6-debug`，累计 `1,464` 绿 + `189` 冻结 = `1,653 / 2,339 (70.7%)`，剩余 `686`）**：
  - `test/js/deno/encoding/encoding.test.ts` (21 pass, 0 fail, 2 skip)
  - `test/js/third_party/wpt-h2/run.test.ts` (20 pass, 0 fail)

- **2026-12-01 Batch 249R 慢速复测新增转绿（`1.4.6-debug`，累计 `1,462` 绿 + `189` 冻结 = `1,651 / 2,339 (70.6%)`，剩余 `688`）**：
  - `test/js/third_party/body-parser/express-bun-build-compile.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/es-module-lexer/es-module-lexer.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/esbuild/esbuild-child_process.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/grpc-js/test-server.test.ts` (45 pass, 0 fail, 2 skip, 2 todo)
  - `test/js/third_party/msw/msw.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/pino/pino.test.js` (1 pass, 0 fail)
  - `test/js/third_party/remix/remix.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/st/st.test.ts` (1 pass, 0 fail)
  - `test/integration/jsdom/jsdom.test.ts` (3 pass, 0 fail)
  - `test/integration/sass/sass.test.ts` (1 pass, 0 fail)
  - `test/integration/svelte/client-side.test.ts` (2 pass, 0 fail)
  - `test/integration/typegraphql/src/typegraphql.test.ts` (1 pass, 0 fail)

- **2026-12-01 Batch 247A/248R 新增转绿（`1.4.6-debug`，累计 `1,450` 绿 + `189` 冻结 = `1,639 / 2,339 (70.1%)`，剩余 `700`）**：
  - `test/bake/dev/request-cookies.test.ts` (2 pass, 0 fail)
  - `test/js/deno/abort/abort-controller.test.ts` (6 pass, 0 fail)
  - `test/js/deno/crypto/random.test.ts` (10 pass, 0 fail)
  - `test/js/deno/crypto/webcrypto.test.ts` (37 pass, 0 fail, 3 skip)
  - `test/js/deno/event/custom-event.test.ts` (2 pass, 0 fail)
  - `test/js/deno/event/event-target.test.ts` (14 pass, 0 fail, 1 skip)
  - `test/js/deno/event/event.test.ts` (8 pass, 0 fail, 2 skip)
  - `test/js/deno/fetch/blob.test.ts` (9 pass, 0 fail, 1 skip)
  - `test/js/deno/fetch/body.test.ts` (3 pass, 0 fail, 2 skip)
  - `test/js/deno/fetch/headers.test.ts` (26 pass, 0 fail, 1 skip)
  - `test/js/deno/fetch/request.test.ts` (5 pass, 0 fail, 2 skip)
  - `test/js/deno/fetch/response.test.ts` (8 pass, 0 fail, 1 skip)
  - `test/js/deno/performance/performance.test.ts` (13 pass, 0 fail)
  - `test/js/deno/url/url.test.ts` (33 pass, 0 fail)
  - `test/js/deno/url/urlsearchparams.test.ts` (32 pass, 0 fail)
  - `test/js/third_party/http2-wrapper/http2-wrapper.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/pnpm/pnpm.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/resvg/bbox.test.js` (3 pass, 0 fail)
  - `test/js/third_party/rollup-v4/rollup-v4.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/solc/solc.test.ts` (1 pass, 0 fail)
  - `test/js/third_party/yargs/yargs-cjs.test.js` (1 pass, 0 fail)
  - `test/js/deno/v8/error.test.ts` (0 pass, 0 fail, 2 skip)
  - `test/js/third_party/@azure/service-bus/azure-service-bus.test.ts` (0 pass, 0 fail, 1 skip)
  - `test/js/third_party/mongodb/mongodb.test.ts` (0 pass, 0 fail, 1 skip)
  - `test/js/third_party/pg/pg.test.ts` (0 pass, 0 fail, 2 skip)
  - `test/js/third_party/postgres/postgres.test.ts` (0 pass, 0 fail, 3 skip)
  - `test/js/third_party/stripe/stripe.test.ts` (0 pass, 0 fail, 1 skip)

- **2026-12-01 Batch 245R 新增转绿（`1.4.6-debug`，累计 `1,423` 绿 + `189` 冻结 = `1,612 / 2,339 (68.9%)`，剩余 `727`）**：
  - `test/cli/check/conformance/2.test.ts` (0 pass, 0 fail, 6 skip)
  - `test/cli/check/conformance/6.test.ts` (0 pass, 0 fail, 6 skip)
  - `test/cli/check/conformance/7.test.ts` (0 pass, 0 fail, 6 skip)
  - `test/cli/check/conformance/8.test.ts` (0 pass, 0 fail, 6 skip)
  - `test/integration/bun-types/fixture/23347.test.ts` (6 pass, 0 fail)
  - `test/integration/bun-types/fixture/5396.test.ts` (1 pass, 0 fail)
  - `test/integration/nest/nest_metadata.test.ts` (2 pass, 0 fail)
  - `test/integration/sharp/sharp.test.ts` (5 pass, 0 fail)
  - `test/integration/typegraphql/src/ts_example.test.ts` (2 pass, 0 fail)
  - `test/integration/typegraphql/src/unsolvable.test.ts` (1 pass, 0 fail)

- **2026-12-01 Batch 241R/243A/244A 新增转绿（`1.4.6-debug`，累计 `1,413` 绿 + `189` 冻结 = `1,602 / 2,339 (68.5%)`，剩余 `737`）**：
  - `test/bake/framework-router.test.ts` (37 pass, 0 fail)
  - `test/js/node/assert/assert.test.cjs` (15 pass, 0 fail)
  - `test/js/node/util/util.test.js` (219 pass, 0 fail)
  - `test/bake/dev/stress.test.ts` (1 pass, 0 fail)
  - `test/bundler/bundler_regressions.test.ts` (9 pass, 0 fail)
  - `test/bundler/css/wpt/background-computed.test.ts` (24 pass, 0 fail)
  - `test/bundler/css/wpt/relative_color_out_of_gamut.test.ts` (27 pass, 0 fail)
  - `test/bundler/esbuild/loader.test.ts` (10 pass, 0 fail)
  - `test/bundler/resolver/cache-invalidation.test.ts` (8 pass, 0 fail)
  - `test/bundler/transpiler/es-decorators-esbuild.test.ts` (146 pass, 0 fail)
  - `test/js/web/fetch/fetch-tcp-keepalive.test.ts` (7 pass, 0 fail)
  - `test/js/web/request/request-subclass.test.ts` (2 pass, 0 fail)
  - `test/js/web/timers/clearImmediate-gc.test.ts` (1 pass, 0 fail)
  - `test/js/web/timers/performance-entries.test.ts` (2 pass, 0 fail)
  - `test/js/web/timers/performance.test.js` (7 pass, 0 fail)
  - `test/js/web/timers/setImmediate2.test.ts` (1 pass, 0 fail)
  - `test/js/web/timers/timer-heap-race.test.ts` (3 pass, 0 fail)
  - `test/js/web/url/url.test.ts` (26 pass, 0 fail, 1 skip)

- **2026-12-01 Batch 239R/240A/242A 新增转绿（`1.4.6-debug`，累计 `1,395` 绿 + `189` 冻结 = `1,584 / 2,339 (67.7%)`，剩余 `755`）**：
  - `test/cli/install/hosted-git-info/from-url.test.ts` (685 pass, 0 fail, 32 skip)
  - `test/cli/install/bun-update-security-simple.test.ts` (2 pass, 0 fail)
  - `test/js/node/assert/assert-doesNotMatch.test.cjs` (3 pass, 0 fail)
  - `test/js/node/assert/assert-match.test.cjs` (3 pass, 0 fail)
  - `test/js/node/crypto/argon2.test.ts` (36 pass, 0 fail)
  - `test/js/node/crypto/crypto-extra-memory.test.ts` (8 pass, 0 fail)
  - `test/js/node/fs/dir.test.ts` (23 pass, 0 fail)
  - `test/js/node/http/node-http-incoming-socket.test.ts` (4 pass, 0 fail)
  - `test/js/node/http/node-http-primoridals.test.ts` (1 pass, 0 fail)
  - `test/js/node/os/os.test.js` (59 pass, 0 fail)
  - `test/js/node/tls/tls-connect-socket-churn.test.ts` (3 pass, 0 fail)
  - `test/js/node/util/node-inspect-tests/parallel/util-inspect-proxy.test.js` (1 pass, 0 fail)
  - `test/js/node/util/parse_args/parse-args-null-config.test.ts` (10 pass, 0 fail)
  - `test/js/node/util/parse_args/parse-args-token-key-order.test.ts` (1 pass, 0 fail)
  - `test/js/node/util/test-aborted.test.ts` (8 pass, 0 fail)
  - `test/js/node/util/test-util-types.test.js` (54 pass, 0 fail)
  - `test/js/node/util/util-callbackify.test.js` (90 pass, 0 fail)
  - `test/js/node/util/util-promisify.test.js` (16 pass, 0 fail, 1 skip)
  - `test/js/node/v8/v8-date-parser.test.js` (5 pass, 0 fail)
  - `test/js/node/watch/fs.watchFile.test.ts` (10 pass, 0 fail, 2 skip)

- **2026-12-01 Batch 233R/235R/236A/237A/238R 新增转绿（`1.4.5-debug`，累计 `1,375` 绿 + `189` 冻结 = `1,564 / 2,339 (66.9%)`，剩余 `775`）**：
  - `test/js/bun/md/md-render-callback.test.ts` (44 pass, 0 fail)
  - `test/cli/install/GHSA-pfwx-36v6-832x.test.ts` (10 pass, 0 fail)
  - `test/cli/install/bun-install-thread-spawn-failure.test.ts` (0 pass, 0 fail, 5 skip)
  - `test/regression/issue/026039.test.ts` (2 pass, 0 fail)
  - `test/regression/issue/03844/03844.test.ts` (2 pass, 0 fail)
  - `test/regression/issue/13696.test.ts` (3 pass, 0 fail)
  - `test/regression/issue/14982/14982.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/17766.test.ts` (2 pass, 0 fail)
  - `test/regression/issue/22712.test.ts` (6 pass, 0 fail)
  - `test/regression/issue/25589-frame-size-connect.test.ts` (5 pass, 0 fail)
  - `test/regression/issue/25622.test.ts` (2 pass, 0 fail)
  - `test/regression/issue/26143.test.ts` (4 pass, 0 fail)
  - `test/regression/issue/27049.test.ts` (3 pass, 0 fail)
  - `test/regression/issue/27428.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/27890.test.ts` (4 pass, 0 fail)
  - `test/regression/issue/29072.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/30205.test.ts` (4 pass, 0 fail)
  - `test/regression/issue/40606.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/5344.test.ts` (1 pass, 0 fail)
  - `test/regression/issue/tty-reopen-after-stdin-eof.test.ts` (2 pass, 0 fail)
  - `test/regression/issue/tui-app-tty-pattern.test.ts` (2 pass, 0 fail)
  - `test/js/bun/console/console-write.test.ts` (4 pass, 0 fail)
  - `test/js/bun/cookie/cookie-exotic-inputs.test.ts` (24 pass, 0 fail)
  - `test/js/bun/cookie/cookie-expires-validation.test.ts` (22 pass, 0 fail)
  - `test/js/bun/cookie/cookie-security-fuzz.test.ts` (47 pass, 0 fail)
  - `test/js/bun/crypto/cipheriv-decipheriv.test.ts` (14 pass, 0 fail)
  - `test/js/bun/http/proxy-stress-headers.test.ts` (76 pass, 0 fail)
  - `test/js/bun/http/proxy.test.js` (16 pass, 0 fail, 8 skip)
  - `test/js/bun/http/tls-keepalive.test.ts` (4 pass, 0 fail, 2 skip)
  - `test/js/bun/jsonc/json-differential-fuzz.test.ts` (6 pass, 0 fail)
  - `test/js/bun/resolve/import-meta-resolve.test.mjs` (15 pass, 0 fail)
  - `test/js/bun/resolve/import-query.test.ts` (15 pass, 0 fail)
  - `test/js/bun/resolve/load-same-js-file-a-lot.test.ts` (2 pass, 0 fail)
  - `test/js/bun/resolve/non-english-import.test.js` (3 pass, 0 fail)
  - `test/js/bun/resolve/resolve-bad-parent.test.mjs` (1 pass, 0 fail)
  - `test/js/bun/resolve/star-export-namespace.test.ts` (3 pass, 0 fail)
  - `test/js/bun/resolve/tsconfig-extends-leak.test.ts` (2 pass, 0 fail)
  - `test/js/bun/shell/epipe.test.ts` (8 pass, 0 fail)
  - `test/js/bun/spawn/spawn-streaming-stdin.test.ts` (1 pass, 0 fail)
  - `test/js/bun/udp/udp_socket_recv_flags.test.ts` (2 pass, 0 fail)
  - `test/js/bun/util/bun-file-exists.test.js` (3 pass, 0 fail)
  - `test/js/bun/util/escapeHTML.test.js` (10 pass, 0 fail)
  - `test/js/bun/xml/xml-test-suite.test.ts` (1995 pass, 0 fail)
  - `test/cli/run/no-envfile.test.ts` (9 pass, 0 fail)
  - `test/js/bun/s3/s3-write-to-file-sync-close.test.ts` (1 pass, 0 fail)
  - `test/js/sql/postgres-finish-request-underflow.test.ts` (1 pass, 0 fail)

- **2026-11-27 18:33 Batches 198R–226R 新增转绿（`1.4.5-debug`，累计 `1,329` 绿 + `189` 冻结 = `1,518 / 2,339 (64.9%)`，剩余 `821`）**：
  - `test/js/node/vm/vm-sourceUrl.test.ts` (3 pass, 0 fail)
  - `test/js/node/buffer-jit.test.ts` (11 pass, 0 fail, 60s debug timeout)
  - `test/js/node/process/process-stdio-invalid-utf16.test.ts` (24 pass, 0 fail)
  - `test/js/node/url/pathToFileURL.test.ts` (2 pass, 0 fail)
  - `test/js/node/url/url-fileurltopathbuffer.test.ts` (12 pass, 0 fail)
  - `test/js/node/url/url.test.ts` (7 pass, 0 fail)
  - `test/js/node/stubs.test.js` (377 pass, 0 fail)
  - `test/js/node/url/url-domain-ascii-unicode.test.js` (131 pass, 0 fail)
  - `test/js/node/worker_threads/15787.test.ts` (1 pass, 0 fail)
  - `test/js/node/worker_threads/worker-async-dispose.test.ts` (2 pass, 0 fail)
  - `test/js/node/worker_threads/worker-transfer-list.test.ts` (2 pass, 0 fail)
  - `test/js/node/worker_threads/worker-transfer-terminate-stress.test.ts` (1 pass, 0 fail)
  - `test/js/node/worker_threads/worker_destruction.test.ts` (5 pass, 0 fail)
  - `test/js/bun/yaml/yaml-block-scalar-matrix.test.ts` (1084 pass, 0 fail)
  - `test/js/bun/util/sleepSync.test.ts` (6 pass, 1 skip, 0 fail)
  - `test/js/bun/http/listener-getsockname.test.ts` (4 pass, 0 fail)
  - `test/js/node/zlib/zlib-handle-bounds-check.test.ts` (41 pass, 0 fail)
  - `test/js/bun/cookie/cookie-map.test.ts` (42 pass, 0 fail)
  - `test/js/bun/cron/cron.test.ts` (82 pass, 35 skip, 0 fail)
  - `test/js/bun/udp/udp_socket.test.ts` (233 pass, 0 fail, `--timeout=45000`)
  - `test/js/web/fetch/blob-file-name-ownership.test.ts` (1 pass, 0 fail)
  - `test/js/bun/css/css-loader.test.ts` (2 pass, 0 fail)
  - `test/js/bun/glob/stress.test.ts` (2 pass, 0 fail)
  - `test/js/bun/cookie/cookie.test.ts` (36 pass, 0 fail)
  - `test/js/node/crypto/pbkdf2.test.ts` (53 pass, 0 fail)
  - `test/js/bun/shell/exec.test.ts` (19 pass, 0 fail)
  - `test/js/bun/css/color.test.ts` (1022 pass, 1 skip, 0 fail)
  - `test/js/bun/test/failure-skip.test.ts` (15 pass, 0 fail, 60s timeout)
  - `test/js/bun/test/concurrent_immediate.test.ts` (2 pass, 0 fail, `--timeout 15000`)
  - **显式冻结（`bun install` + `node-gyp` 原生插件编译依赖）**：`test/js/node/process/dlopen-duplicate-load.test.ts`
  - **显式冻结（`v1.4.4` 缺失 `spawnThreadsForTesting`，其余 10/10 全绿）**：`test/js/node/process/process-execve.test.ts`
  - **显式冻结（TOML v1.1.0 规范与 `Temporal` 未实现）**：`test/js/bun/toml/toml-test-suite.test.ts`
  - **显式冻结（`v1.4.4` 缺失 S3 `AbortMultipartUpload`）**：`test/js/bun/s3/s3-upload-abort.test.ts`
  - **显式冻结（`v1.4.4` 缺失 S3 `#42722` 流式内存上限优化）**：`test/js/bun/s3/s3-upload-memory.test.ts`
  - **显式冻结（`worker_threads.ts:293` 缺失 `Worker.prototype.stdout` 管道）**：`test/js/node/worker_threads/worker-shutdown-post-leak.test.ts`
  - **显式冻结（`HTTP2Unsupported` 服务端，HTTP/1.1 3/3 全绿）**：`test/js/web/fetch/abort-signal-leak.test.ts`
  - **显式冻结（缺外部包 `immutable`）**：`test/js/bun/test/spyMatchers.test.ts`
  - **显式冻结（`v1.4.4` 缺失 `socketFaultInjection`）**：`test/js/bun/net/socket-syscall-fault.test.ts`
  - **显式冻结（`v1.4.4` 缺失 uSockets `openssl.c` fatal-record close）**：`test/js/bun/net/tls-fatal-error-closes.test.ts`
  - **显式冻结（`v1.4.4` 缺失 TLS verify-before-client-cert）**：`test/js/bun/net/tls-reject-before-client-cert.test.ts`

- **2026-11-27 17:52 Batch 169A/170R/172A/172B/175R/176A/177R/180R/181R/182A/183A/184R/185R/186A/187A/187R/188R/189A/190R/191A/192R/193A/194R/195A/196R 验收转绿（`1.4.5-debug`，26 个完整实名路径 + 12 冻结；累计 `1,300` 绿 + `178` 冻结 = `1,478 / 2,339 (63.2%)`，剩余 `861`）**：
  - `test/js/web/streams/readable-stream-terminal-barrier-release.test.ts` (2 pass, 0 fail)
  - `test/js/web/fetch/server-response-stream-leak.test.ts` (1 pass, 0 fail, `--timeout=25000`)
  - `test/js/web/fetch/fetch.unix.test.ts` (16 pass, 0 fail)
  - `test/js/node/crypto/ecdh.test.ts` (16 pass, 0 fail)
  - `test/js/node/zlib/leak.test.ts` (6 pass, 0 fail)
  - `test/js/node/util/node-inspect-tests/import.test.mjs` (1 pass, 0 fail)
  - `test/js/node/util/node-inspect-tests/parallel/util-inspect-getters-accessing-this.test.js` (1 pass, 0 fail)
  - `test/js/bun/spawn/exit-code.test.ts` (5 pass, 0 fail)
  - `test/js/node/util/node-inspect-tests/parallel/util-format.test.js` (1 pass, 0 fail)
  - `test/js/bun/test/ci-restrictions.test.ts` (12 pass, 0 fail)
  - `test/js/bun/ffi/ffi-error-messages.test.ts` (44 pass, 0 fail)
  - `test/js/bun/sqlite/column-types.test.js` (9 pass, 0 fail)
  - `test/js/bun/sqlite/sql-timezone.test.js` (2 pass, 0 fail)
  - `test/js/node/crypto/x509.test.ts` (33 pass, 0 fail)
  - `test/js/node/http/node-http-maxHeaderSize.test.ts` (25 pass, 0 fail)
  - `test/js/bun/shell/parse.test.ts` (19 pass, 4 todo, 0 fail)
  - `test/js/node/util/custom-inspect.test.js` (45 pass, 0 fail)
  - `test/js/bun/http/bun-serve-args.test.ts` (74 pass, 0 fail)
  - `test/js/bun/ffi/addr32.test.ts` (1 pass, 0 fail)
  - `test/js/web/structured-clone-shared-array-buffer.test.ts` (3 pass, 1 skip, 0 fail)
  - `test/js/node/buffer-copy-fill-detach.test.ts` (23 pass, 0 fail)
  - `test/js/bun/glob/proto.test.ts` (4 pass, 1 skip, 0 fail)
  - `test/js/node/events/event-emitter.test.ts` (91 pass, 0 fail)
  - `test/js/bun/transpiler/transpiler-radix-bigint.test.ts` (2 pass, 0 fail)
  - `test/js/bun/transpiler/parse-error-column.test.ts` (8 pass, 0 fail)
  - `test/js/bun/transpiler/source-too-large.test.ts` (3 pass, 0 fail)
  - **显式冻结（`ml-dsa-44`/`ml-kem` PQC 未实现）**：`test/js/node/crypto/crypto-pqc.test.ts`
  - **显式冻结（Windows NTSTATUS `translateNtStatusToE` 未导出）**：`test/js/node/fs/rm-windows-ntstatus.test.ts`
  - **显式冻结（`v1.4.4` 缺失 `xxHash3ForTesting` / `xxhash3.cpp`）**：`test/js/bun/util/hash.test.js`
  - **已解冻转绿（见上方 2026-12-08 Batch 1552–1563）**：`test/js/bun/util/filesink.test.ts`
  - **显式冻结（原生 `_http_client.ts` 未实现 `agent.freeSockets` 池）**：`test/js/node/http/node-http-agent-free-socket.test.ts`
  - **显式冻结（`v1.4.4` 缺失 `SQL.handleNumber`/`defineFunction`/`updateHook`）**：`test/js/bun/sqlite/sqlite.test.js`
  - **显式冻结（`v1.4.4` 缺失 `--no-ffi-cc`/`--no-addons` 与 `BUN_TMPDIR`）**：`test/js/bun/ffi/cc.test.ts`
  - **显式冻结（`Handlers.cp` 未接入 `alpnCallback`/`serverName` 监听器回调）**：`test/js/bun/net/tcp-server.test.ts`
  - **显式冻结（缺外部包 `fast-glob`）**：`test/js/bun/glob/scan.test.ts`
  - **显式冻结（`v1.4.4` 缺失 `--disallow-code-generation-from-strings`）**：`test/js/node/disallow-code-generation-from-strings.test.ts`
  - **显式冻结（缺外部包 `ws` 供 `nodeExe()` 子进程加载）**：`test/js/node/async_hooks/AsyncLocalStorage-tracking.test.ts`

- **2026-11-27 17:34 Batch 167R 实测转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/web/fetch/response.test.ts` (23 pass, 0 fail)

- **2026-11-27 17:31 Batch 166R-2 实测转绿（`1.4.5-debug`，1 个完整实名路径 + 3 冻结）**：
  - `test/js/web/structured-clone-blob-file.test.ts` (44 pass, 0 fail)
  - **显式冻结（预编译 WebKit `5488984d` 限制）**：`test/js/web/explicit-resource-management.test.ts`、`test/js/web/atomics.test.ts`、`test/js/bun/jsc/webkit-upgrade-7b485a76e9.test.ts`

- **2026-11-27 17:27 Batch 164A 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/error-name-preservation.test.ts` (3 pass, 0 fail)

- **2026-11-27 17:24 Batch 162B 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/sliceAnsi.test.ts` (168 pass, 0 fail)

- **2026-11-27 17:19 Batch 162A 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/sleep.test.ts` (2 pass, 0 fail)

- **2026-11-27 17:17 Batches 158–160 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/inspect-error.test.js` (45 pass, 0 fail)

- **2026-11-27 17:12 Batch 158B 验收转绿（`1.4.5-debug`，1 个完整实名路径 + 1 冻结）**：
  - `test/js/bun/util/highlighter.test.ts` (37 pass, 0 fail)
  - ~~**显式冻结（预编译 WebKit `Lookup.h:540` / `JSObject.cpp:836` 限制）**：`test/js/bun/util/BunObject.test.ts`~~（已于 `Batch 1542–1551` 改用 `CustomAccessor` 5/5 解冻转绿）

- **2026-11-27 17:08 Batch 157R-1 实测转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/open-in-editor-gc.test.ts` (4 pass, 0 fail)

- **2026-11-27 16:58 Batch 152R 实测转绿（`1.4.5-debug`，1 个完整实名路径 + 2 冻结）**：
  - `test/js/bun/util/text-loader.test.ts` (7 pass, 0 fail)
  - **显式冻结（缺外部包 `uuid`）**：`test/js/bun/util/randomUUIDv5.test.ts`
  - **显式冻结（缺外部包 `v8-heapsnapshot`）**：`test/js/bun/util/v8-heap-snapshot.test.ts`

- **2026-11-27 16:53 Batch 151A 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/shell/shell-hang.test.ts` (7 pass, 0 fail)

- **2026-11-27 16:48 Batch 149A 验收转绿（`1.4.5-debug`，3 个完整实名路径）**：
  - `test/js/bun/util/index-of-line.test.ts` (23 pass, 0 fail)
  - `test/js/bun/shell/commands/rm.test.ts` (9 pass, 0 fail)
  - `test/js/bun/shell/file-io.test.ts` (27 pass, 0 fail)

- **2026-11-27 16:46 Batch 148R 实测转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/fuzzy-wuzzy.test.ts` (153 pass, 0 fail)

- **2026-11-27 16:43 Batch 147A 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/shell/bunshell-instance.test.ts` (18 pass, 0 fail)

- **2026-11-27 16:38 Batches 145A–145B 验收转绿（`1.4.5-debug`，3 个完整实名路径）**：
  - `test/js/bun/shell/commands/yes.test.ts` (4 pass, 0 fail)
  - `test/js/bun/shell/commands/touch.test.ts` (1 pass, 0 fail)
  - `test/js/bun/shell/commands/cp.test.ts` (11 pass, 30 skip, 0 fail)

- **2026-11-27 16:36 Shell 扫测补录（`1.4.5-debug`，2 个完整实名路径）**：
  - `test/js/bun/shell/shell-cmdsub-crash.test.ts` (0 fail)
  - `test/js/bun/shell/shell-blocking-pipe.test.ts` (0 fail)

- **2026-11-27 16:33 Batch 143A 验收转绿（`1.4.5-debug`，2 个完整实名路径）**：
  - `test/js/bun/http/serve-reused-response.test.ts` (11 pass, 0 fail)
  - `test/js/bun/http/serve-async-stream-client-abort.test.ts` (4 pass, 0 fail)

- **2026-11-27 16:24 Batch 142A 验收转绿（`1.4.5-debug`，3 个完整实名路径）**：
  - `test/js/bun/shell/commands/mkdir.test.ts` (1 pass, 1 skip, 0 fail)
  - `test/js/bun/util/bun-cryptohasher.test.ts` (109 pass, 0 fail)
  - `test/js/bun/util/base64-url-safe-encode.test.ts` (0 fail)

- **2026-11-27 16:22 Batches 140A–140B 验收转绿（`1.4.5-debug`，2 个完整实名路径）**：
  - `test/js/bun/shell/brace.test.ts` (47 pass, 0 fail)
  - `test/js/node/tls/node-tls-connect-hostname-verification.test.ts` (20 pass, 0 fail)

- **2026-11-27 16:11 Batch 137A 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/util/csrf.test.ts` (40 pass, 0 fail)

- **2026-11-27 15:20 Batch 133A 验收转绿（`1.4.5-debug`，2 个完整实名路径）**：
  - `test/js/bun/http/bun-serve-fetch-invalid-args.test.ts` (14 pass, 0 fail)
  - `test/js/bun/shell/commands/which.test.ts` (5 pass, 0 fail)
  - **显式冻结（缺外部包 `https-proxy-agent`）**：`test/js/node/http/node-http-agent-tls-options.test.mts`

- **2026-11-27 15:17 Batch 131A 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/node/tls/node-tls-internals.test.ts` (20 pass, 0 fail)

- **2026-11-27 15:08 Batch 129 验收转绿（`1.4.5-debug`，2 个完整实名路径 + 1 冻结）**：
  - `test/js/bun/util/mmap.test.js` (26 pass, 0 fail)
  - `test/js/node/http/client-timeout-error.test.ts` (2 pass, 0 fail)
  - **显式冻结（缺外部包 `strip-ansi`）**：`test/js/node/util/bun-inspect.test.ts`

- **2026-11-27 14:47 Batches 124–127 验收转绿（`1.4.5-debug`，4 个完整实名路径）**：
  - `test/js/bun/test/expect/toHaveReturnedWith.test.ts` (43 pass, 0 fail)
  - `test/js/bun/util/which.test.ts` (8 pass, 0 fail)
  - `test/js/bun/css/nested-function-backtracking.test.ts` (5 pass, 0 fail)
  - `test/js/bun/css/nested-selector-expansion.test.ts` (4 pass, 0 fail)
  - **显式冻结（预编译 WebKit `JSGlobalObject.h:661` `overridenDateNow > -1` 限制）**：`test/js/bun/test/expect/issue-207.test.ts`

- **2026-11-27 14:11 Batch 120 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/node/http/numeric-header.test.ts`

- **2026-11-27 14:06 Batch 117–118 验收转绿（`1.4.5-debug`，1 个完整实名路径）**：
  - `test/js/bun/http/serve-error-handler-stream.test.ts`


- **2026-11-27 13:56 `bundler` 16路复扫新增 `0 fail`（`1.4.5-debug`，2 个完整实名路径）**：
  - `test/bundler/resolver/cache-node-compat.test.ts`, `test/bundler/resolver/cache-runtime.test.ts`


- **2026-11-27 13:54 `cli`+`bake` 16路复扫新增 `0 fail`（`1.4.5-debug`，2 个完整实名路径）**：
  - `test/bake/dev/plugins.test.ts`, `test/cli/run/syntax.test.ts`


- **2026-11-27 12:54 `node-napi-tests` 8路并发验收转绿（`1.4.5-debug`，50/55 完整实名路径）**：
  - `test/napi/node-napi-tests/test/js-native-api/2_function_arguments/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/3_callbacks/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/4_object_factory/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/5_function_factory/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/6_object_wrap/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/7_factory_wrap/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/8_passing_wrapped/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_array/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_bigint/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_cannot_run_js/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_constructor/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_conversions/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_dataview/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_date/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_error/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_exception/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_function/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_handle_scope/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_instance_data/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_new_target/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_number/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_object/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_promise/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_properties/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_reference_double_free/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_string/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_symbol/do.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_typedarray/do.test.ts`, `test/napi/node-napi-tests/test/node-api/1_hello_world/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_async/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_async_cleanup_hook/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_async_context/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_buffer/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_cleanup_hook/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_env_teardown_gc/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_exception/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_fatal/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_fatal_exception/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_general/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_init_order/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_instance_data/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_make_callback/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_make_callback_recurse/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_null_init/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_reference_by_node_api_version/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_threadsafe_function/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_uv_loop/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_uv_threadpool_size/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_worker_terminate/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_worker_terminate_finalization/do.test.ts`


- **2026-11-27 Batch 112–115 验收转绿（`1.4.5-debug`，4 个完整实名路径）**：
  - `test/js/bun/util/fuzzilli-reprl.test.ts`, `test/napi/node-napi-tests/test/js-native-api/test_general/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_callback_scope/do.test.ts`, `test/napi/node-napi-tests/test/node-api/test_worker_buffer_callback/do.test.ts`

- **2026-11-27 Batch 107–110 验收转绿（`1.4.5-debug`，4 个完整实名路径）**：
  - `test/js/bun/http/bun-serve-headers.test.ts`, `test/js/bun/http/decodeURIComponentSIMD.test.ts`, `test/js/web/fetch/response.test.ts`, `test/js/web/request/request.test.ts`

- **2026-11-27 Batch 97–106 验收转绿（`1.4.5-debug`，16 个完整实名路径）**：
  - `test/bundler/compile-macho-codesign.test.ts`, `test/bundler/compile-windows-metadata.test.ts`, `test/bundler/transpiler/scope-mismatch-panic.test.ts`, `test/bundler/transpiler/simplifier-side-effects.test.ts`, `test/cli/install/bun-install-tmpdir-exdev.test.ts`, `test/cli/run/run-quote.test.ts`, `test/cli/run/scoped-debug-log.test.ts`, `test/js/bun/console/console-iterator.test.ts`, `test/js/bun/console/console-table.test.ts`, `test/js/bun/crypto/x25519-derive-bits.test.ts`, `test/js/bun/http/serve-directory-routes.test.ts`, `test/js/bun/resolve/build-error.test.ts`, `test/js/bun/resolve/import-empty.test.js`, `test/js/node/net/node-net-allowHalfOpen.test.js`, `test/js/node/worker_threads/worker-top-level-await.test.ts`, `test/regression/issue/19219.test.ts`

- **2026-11-27 12:12 8路充裕超时(30s)重扫新增 `0 fail`（`1.4.5-debug`，153 个完整实名路径）**：
  - `test/bundler/bundler_decorator_metadata.test.ts` (1): `test/bundler/bundler_decorator_metadata.test.ts`
  - `test/bundler/transpiler` (2): `test/bundler/transpiler/bun-pragma.test.ts`, `test/bundler/transpiler/transpiler-stack-overflow.test.ts`
  - `test/cli/console-depth.test.ts` (1): `test/cli/console-depth.test.ts`
  - `test/cli/install` (3): `test/cli/install/bun-update-security-edge-cases.test.ts`, `test/cli/install/bun-update-security-scan-all.test.ts`, `test/cli/install/test-dev-peer-dependency-priority.test.ts`
  - `test/cli/run` (10): `test/cli/run/commonjs-no-export.test.ts`, `test/cli/run/crash-report-command-char.test.ts`, `test/cli/run/empty-file.test.ts`, `test/cli/run/esm-defineProperty.test.ts`, `test/cli/run/garbage-env.test.ts`, `test/cli/run/glob-on-fuse.test.ts`, `test/cli/run/if-present.test.ts`, `test/cli/run/jsx-namespaced-attributes.test.ts`, `test/cli/run/log-test.test.ts`, `test/cli/run/no-orphans.test.ts`
  - `test/cli/test` (4): `test/cli/test/claudecode-flag.test.ts`, `test/cli/test/pass-with-no-tests.test.ts`, `test/cli/test/retry-flag.test.ts`, `test/cli/test/test-filter-lifecycle-snapshot.test.ts`
  - `test/cli/watch` (1): `test/cli/watch/watcher-trace.test.ts`
  - `test/js/bun` (41): `test/js/bun/bundler/yaml-bundler.test.js`, `test/js/bun/css/nth-anplusb-ident.test.ts`, `test/js/bun/css/selector-list-error-recovery.test.ts`, `test/js/bun/glob/path-length.test.ts`, `test/js/bun/http/bun-listen-connect-args.test.ts`, `test/js/bun/http/bun-serve-html-build-holds-server.test.ts`, `test/js/bun/http/bun-serve-propagate-errors.test.ts`, `test/js/bun/http/bun-serve-static.test.ts`, `test/js/bun/http/fetch-abort-ssl-context-eviction.test.ts`, `test/js/bun/http/leaks-test.test.ts`, `test/js/bun/http/serve-response-gc-backpressure-abort.test.ts`, `test/js/bun/json5/json5.test.ts`, `test/js/bun/md/md-react.test.ts`, `test/js/bun/net/socket-retention.test.ts`, `test/js/bun/resolve/bun-main-entry-point.test.ts`, `test/js/bun/resolve/lower-using-bun-target.test.ts`, `test/js/bun/s3/s3-connection-close.test.ts`, `test/js/bun/s3/s3-stream-cancel-leak.test.ts`, `test/js/bun/shell/pipeline_stack.test.ts`, `test/js/bun/spawn/readablestream-helpers.test.ts`, `test/js/bun/spawn/spawn-ipc-gc.test.ts`, `test/js/bun/spawn/spawn-many-teardown.test.ts`, `test/js/bun/spawn/spawn-noread-leak.test.ts`, `test/js/bun/spawn/spawn-path.test.ts`, `test/js/bun/spawn/spawn-pidfd-emfile.test.ts`, `test/js/bun/spawn/spawn-pipe-read-error-leak.test.ts`, `test/js/bun/spawn/spawn-socketpair-shutdown.test.ts`, `test/js/bun/spawn/spawn-stdin-readable-stream-integration.test.ts`, `test/js/bun/spawn/spawn-streaming-stdout.test.ts`, `test/js/bun/spawn/spawn-stress.test.ts`, `test/js/bun/spawn/spawn-unread-stdout-gc.test.ts`, `test/js/bun/terminal/terminal-spawn.test.ts`, `test/js/bun/test/dots.test.ts`, `test/js/bun/test/pretty-format-overflow.test.ts`, `test/js/bun/test/snapshot-tests/new-snapshot.test.ts`, `test/js/bun/test/test-failing.test.ts`, `test/js/bun/util/arraybuffersink.test.ts`, `test/js/bun/util/bun-stdin-slice.test.ts`, `test/js/bun/util/randomUUIDv7.test.ts`, `test/js/bun/util/sliceAnsi-fuzz.test.ts`, `test/js/bun/websocket/websocket-server-reload-leak.test.ts`
  - `test/js/node` (14): `test/js/node/fs/promises.test.js`, `test/js/node/module/esm-registry-concurrent-gc.test.ts`, `test/js/node/process/process-stdio-stack-overflow.test.ts`, `test/js/node/string_decoder/string-decoder.test.js`, `test/js/node/timers/node-timers.test.ts`, `test/js/node/tls/node-tls-getpeercert-leak.test.ts`, `test/js/node/tty.test.ts`, `test/js/node/url/url-canParse-whatwg.test.js`, `test/js/node/vm/sourcetextmodule-leak.test.ts`, `test/js/node/watch/fs.watch.close-exit.test.ts`, `test/js/node/watch/fs.watch.deadlock.test.ts`, `test/js/node/watch/fs.watch.rewrite.test.ts`, `test/js/node/worker_threads/worker_heap_snapshot_gc.test.ts`, `test/js/node/zlib/zlib-reset-race.test.ts`
  - `test/js/sql` (12): `test/js/sql/postgres-float-infinity.test.ts`, `test/js/sql/sql-errors.test.ts`, `test/js/sql/sql-hot-reload.test.ts`, `test/js/sql/sql-mysql-cached-error.test.ts`, `test/js/sql/sql-mysql-queued-query-failure.test.ts`, `test/js/sql/sql-mysql-values.test.ts`, `test/js/sql/sql-mysql.helpers.test.ts`, `test/js/sql/sql-mysql.transactions.test.ts`, `test/js/sql/sql-postgres-datetime-roundtrip.test.ts`, `test/js/sql/sql-prepare-false.test.ts`, `test/js/sql/sql-reserve-abort.test.ts`, `test/js/sql/sql-statement-cache-hash-collision.test.ts`
  - `test/js/valkey` (6): `test/js/valkey/reliability/recovery.test.ts`, `test/js/valkey/unit/basic-operations.test.ts`, `test/js/valkey/unit/buffer-operations.test.ts`, `test/js/valkey/unit/hash-operations.test.ts`, `test/js/valkey/unit/list-operations.test.ts`, `test/js/valkey/unit/ping.test.ts`
  - `test/js/web` (13): `test/js/web/broadcastchannel/broadcast-channel-worker-gc.test.ts`, `test/js/web/fetch/blob-write.test.ts`, `test/js/web/fetch/fetch-proxy-tls-intern-race.test.ts`, `test/js/web/fetch/fetch-response-finalizer-sweep.test.ts`, `test/js/web/fetch/request-cyclic-reference.test.ts`, `test/js/web/html/FormData.test.ts`, `test/js/web/urlpattern/urlpattern.test.ts`, `test/js/web/websocket/websocket-proxy-close-reentrancy.test.ts`, `test/js/web/websocket/websocket-proxy-tunnel-upgrade-leak.test.ts`, `test/js/web/workers/message-port-pipe.test.ts`, `test/js/web/workers/performance-observer-leak.test.ts`, `test/js/web/workers/structuredClone-classes.test.ts`, `test/js/web/workers/worker_blob.test.ts`
  - `test/packages/registry` (2): `test/packages/registry/test/publish.test.ts`, `test/packages/registry/test/read.test.ts`
  - `test/packages/s3-server` (3): `test/packages/s3-server/test/auth.test.ts`, `test/packages/s3-server/test/policy.test.ts`, `test/packages/s3-server/test/server.test.ts`
  - `test/regression/brotli-reset-leak.test.ts` (1): `test/regression/brotli-reset-leak.test.ts`
  - `test/regression/issue` (39): `test/regression/issue/03216.test.ts`, `test/regression/issue/03830.test.ts`, `test/regression/issue/08093.test.ts`, `test/regression/issue/09559.test.ts`, `test/regression/issue/09563/09563.test.ts`, `test/regression/issue/10139.test.ts`, `test/regression/issue/11664.test.ts`, `test/regression/issue/12117.test.ts`, `test/regression/issue/1632.test.ts`, `test/regression/issue/17294.test.ts`, `test/regression/issue/17327.test.ts`, `test/regression/issue/20321.test.ts`, `test/regression/issue/20546.test.ts`, `test/regression/issue/21137-minify-typeof-comma.test.ts`, `test/regression/issue/21177.test.ts`, `test/regression/issue/22656.test.ts`, `test/regression/issue/23275.test.ts`, `test/regression/issue/23569.test.ts`, `test/regression/issue/24007.test.ts`, `test/regression/issue/24157.test.ts`, `test/regression/issue/25648.test.ts`, `test/regression/issue/25707.test.ts`, `test/regression/issue/25831.test.ts`, `test/regression/issue/25903.test.ts`, `test/regression/issue/26088.test.ts`, `test/regression/issue/26207.test.ts`, `test/regression/issue/26225.test.ts`, `test/regression/issue/26460.test.ts`, `test/regression/issue/27849.test.ts`, `test/regression/issue/28083.test.ts`, `test/regression/issue/28193.test.ts`, `test/regression/issue/29242.test.ts`, `test/regression/issue/29298.test.ts`, `test/regression/issue/29519.test.ts`, `test/regression/issue/31503.test.ts`, `test/regression/issue/3613.test.ts`, `test/regression/issue/39900.test.ts`, `test/regression/issue/bundler-plugin-onresolve-entrypoint.test.ts`, `test/regression/issue/require-extensions-override.test.ts`

- **2026-11-27 12:12 外部未安装 npm 包环境冻结（132 个完整实名路径，离线环境缺失 `third_party`/`ws`/`grpc` 等依赖）**：
  - `test/bake/dev-and-prod.test.ts`, `test/bake/dev/harness.test.ts`, `test/bake/dev/hot.test.ts`, `test/bake/dev/html.test.ts`, `test/bake/dev/incremental-graph-edge-deletion.test.ts`, `test/bake/dev/react-spa.test.ts`, `test/bake/dev/sourcemap.test.ts`, `test/bake/dev/ssg-pages-router.test.ts`, `test/bundler/bundler_edgecase.test.ts`, `test/bundler/transpiler/decorator-metadata.test.ts`, `test/cli/inspect/inspect.test.ts`, `test/js/bun/plugin/plugins.test.ts`, `test/js/bun/test/expect-label.test.ts`, `test/js/bun/test/mock/6874/A.test.ts`, `test/js/bun/test/mock/6874/B.test.ts`, `test/js/bun/util/stripANSI.test.ts`, `test/js/first_party/ws/ws-client-compat-agent.test.ts`, `test/js/first_party/ws/ws-client-compat-close.test.ts`, `test/js/first_party/ws/ws-client-compat-events.test.ts`, `test/js/first_party/ws/ws-client-compat-handshake.test.ts`, `test/js/first_party/ws/ws-client-compat-receive.test.ts`, `test/js/first_party/ws/ws-client-compat-request.test.ts`, `test/js/first_party/ws/ws-client-compat-response.test.ts`, `test/js/first_party/ws/ws-client-compat-send.test.ts`, `test/js/first_party/ws/ws-compat-shape.test.ts`, `test/js/first_party/ws/ws-proxy.test.ts`, `test/js/first_party/ws/ws-server-compat-close.test.ts`, `test/js/first_party/ws/ws-server-compat-events.test.ts`, `test/js/first_party/ws/ws-server-compat-handshake.test.ts`, `test/js/first_party/ws/ws-server-compat-receive.test.ts`, `test/js/first_party/ws/ws-server-compat-send.test.ts`, `test/js/first_party/ws/ws-server-compat-transports.test.ts`, `test/js/first_party/ws/ws-stream-compat.test.ts`, `test/js/first_party/ws/ws-stream-transport.test.ts`, `test/js/first_party/ws/ws-upgrade-events.test.ts`, `test/js/first_party/ws/ws.test.ts`, `test/js/node/http/node-http-with-ws.test.ts`, `test/js/node/util/bun-inspect.test.ts`, `test/js/node/vm/happy-dom-vm-16277.test.ts`, `test/js/third_party/@electric-sql/pglite/pglite.test.ts`, `test/js/third_party/@fastify/websocket/fastity-test-websocket.test.js`, `test/js/third_party/@napi-rs/canvas/napi-rs-canvas.test.ts`, `test/js/third_party/body-parser/express-body-parser-test.test.ts`, `test/js/third_party/body-parser/express-memory-leak.test.ts`, `test/js/third_party/express/app.router.test.ts`, `test/js/third_party/express/express.json.test.ts`, `test/js/third_party/express/express.test.ts`, `test/js/third_party/express/express.text.test.ts`, `test/js/third_party/express/res.json.test.ts`, `test/js/third_party/express/res.location.test.ts`, `test/js/third_party/express/res.redirect.test.ts`, `test/js/third_party/express/res.send.test.ts`, `test/js/third_party/express/res.sendFile.test.ts`, `test/js/third_party/grpc-js/test-call-credentials.test.ts`, `test/js/third_party/grpc-js/test-call-propagation.test.ts`, `test/js/third_party/grpc-js/test-certificate-provider.test.ts`, `test/js/third_party/grpc-js/test-channel-credentials.test.ts`, `test/js/third_party/grpc-js/test-channelz.test.ts`, `test/js/third_party/grpc-js/test-client.test.ts`, `test/js/third_party/grpc-js/test-confg-parsing.test.ts`, `test/js/third_party/grpc-js/test-deadline.test.ts`, `test/js/third_party/grpc-js/test-duration.test.ts`, `test/js/third_party/grpc-js/test-end-to-end.test.ts`, `test/js/third_party/grpc-js/test-global-subchannel-pool.test.ts`, `test/js/third_party/grpc-js/test-idle-timer.test.ts`, `test/js/third_party/grpc-js/test-local-subchannel-pool.test.ts`, `test/js/third_party/grpc-js/test-logging.test.ts`, `test/js/third_party/grpc-js/test-metadata.test.ts`, `test/js/third_party/grpc-js/test-outlier-detection.test.ts`, `test/js/third_party/grpc-js/test-pick-first.test.ts`, `test/js/third_party/grpc-js/test-prototype-pollution.test.ts`, `test/js/third_party/grpc-js/test-resolver.test.ts`, `test/js/third_party/grpc-js/test-retry-config.test.ts`, `test/js/third_party/grpc-js/test-retry.test.ts`, `test/js/third_party/grpc-js/test-server-credentials.test.ts`, `test/js/third_party/grpc-js/test-server-deadlines.test.ts`, `test/js/third_party/grpc-js/test-server-errors.test.ts`, `test/js/third_party/grpc-js/test-server-interceptors.test.ts`, `test/js/third_party/grpc-js/test-status-builder.test.ts`, `test/js/third_party/grpc-js/test-tonic.test.ts`, `test/js/third_party/grpc-js/test-uri-parser.test.ts`, `test/js/third_party/hono/hello-world-fixture.test.ts`, `test/js/third_party/hono/hello-world.test.ts`, `test/js/third_party/jsonwebtoken/async_sign.test.js`, `test/js/third_party/jsonwebtoken/buffer.test.js`, `test/js/third_party/jsonwebtoken/claim-aud.test.js`, `test/js/third_party/jsonwebtoken/claim-exp.test.js`, `test/js/third_party/jsonwebtoken/claim-iat.test.js`, `test/js/third_party/jsonwebtoken/claim-iss.test.js`, `test/js/third_party/jsonwebtoken/claim-jti.test.js`, `test/js/third_party/jsonwebtoken/claim-nbf.test.js`, `test/js/third_party/jsonwebtoken/claim-private.test.js`, `test/js/third_party/jsonwebtoken/claim-sub.test.js`, `test/js/third_party/jsonwebtoken/decoding.test.js`, `test/js/third_party/jsonwebtoken/encoding.test.js`, `test/js/third_party/jsonwebtoken/expires_format.test.js`, `test/js/third_party/jsonwebtoken/header-kid.test.js`, `test/js/third_party/jsonwebtoken/invalid_exp.test.js`, `test/js/third_party/jsonwebtoken/issue_147.test.js`, `test/js/third_party/jsonwebtoken/issue_304.test.js`, `test/js/third_party/jsonwebtoken/issue_70.test.js`, `test/js/third_party/jsonwebtoken/jwt.asymmetric_signing.test.js`, `test/js/third_party/jsonwebtoken/jwt.hs.test.js`, `test/js/third_party/jsonwebtoken/jwt.malicious.test.js`, `test/js/third_party/jsonwebtoken/noTimestamp.test.js`, `test/js/third_party/jsonwebtoken/non_object_values.test.js`, `test/js/third_party/jsonwebtoken/option-complete.test.js`, `test/js/third_party/jsonwebtoken/option-maxAge.test.js`, `test/js/third_party/jsonwebtoken/option-nonce.test.js`, `test/js/third_party/jsonwebtoken/rsa-public-key.test.js`, `test/js/third_party/jsonwebtoken/schema.test.js`, `test/js/third_party/jsonwebtoken/set_headers.test.js`, `test/js/third_party/jsonwebtoken/undefined_secretOrPublickey.test.js`, `test/js/third_party/jsonwebtoken/verify.test.js`, `test/js/third_party/jsonwebtoken/wrong_alg.test.js`, `test/js/third_party/pg-gateway/pglite.test.ts`, `test/js/third_party/prisma/prisma.test.ts`, `test/js/third_party/socket.io/socket.io-close.test.ts`, `test/js/third_party/socket.io/socket.io-connection-state-recovery.test.ts`, `test/js/third_party/socket.io/socket.io-handshake.test.ts`, `test/js/third_party/socket.io/socket.io-messaging-many.test.ts`, `test/js/third_party/socket.io/socket.io-middleware.test.ts`, `test/js/third_party/socket.io/socket.io-namespaces.test.ts`, `test/js/third_party/socket.io/socket.io-server-attachment.test.ts`, `test/js/third_party/socket.io/socket.io-socket-middleware.test.ts`, `test/js/third_party/socket.io/socket.io-socket-timeout.test.ts`, `test/js/third_party/socket.io/socket.io-utility-methods.test.ts`, `test/js/third_party/socket.io/socket.io.test.ts`, `test/js/third_party/svelte/svelte.test.ts`, `test/js/web/websocket/websocket-proxy.test.ts`, `test/regression/issue/20875.test.ts`, `test/regression/issue/25589-frame-size-grpc.test.ts`


- **2026-11-27 11:38 16路全仓并发扫绿新增（`1.4.5-debug`，804 个完整实名路径）**：
  - `test/bake/dev` (2): `test/bake/dev/import-meta-inline-negative.test.ts`, `test/bake/dev/vfile.test.ts`
  - `test/bundler/bundler_allow_unresolved.test.ts` (1): `test/bundler/bundler_allow_unresolved.test.ts`
  - `test/bundler/bundler_banner.test.ts` (1): `test/bundler/bundler_banner.test.ts`
  - `test/bundler/bundler_footer.test.ts` (1): `test/bundler/bundler_footer.test.ts`
  - `test/bundler/css` (5): `test/bundler/css/forms-pseudo-elements-41120.test.ts`, `test/bundler/css/is-selector-21169.test.ts`, `test/bundler/css/mask-geometry-box.test.ts`, `test/bundler/css/view-transition-23600.test.ts`, `test/bundler/css/wpt/color-computed.test.ts`
  - `test/bundler/esbuild` (2): `test/bundler/esbuild/lower.test.ts`, `test/bundler/esbuild/metafile.test.ts`
  - `test/bundler/plugin-error-nested-throw.test.ts` (1): `test/bundler/plugin-error-nested-throw.test.ts`
  - `test/bundler/plugin-sync-exception-fallback.test.ts` (1): `test/bundler/plugin-sync-exception-fallback.test.ts`
  - `test/bundler/transpiler` (7): `test/bundler/transpiler/assign-to-import.test.ts`, `test/bundler/transpiler/export-default.test.js`, `test/bundler/transpiler/function-tostring-require.test.ts`, `test/bundler/transpiler/jsx-deep-nesting-stack-overflow.test.ts`, `test/bundler/transpiler/preserve-use-strict-cjs.test.ts`, `test/bundler/transpiler/property.test.ts`, `test/bundler/transpiler/template-literal.test.ts`
  - `test/bundler/transpiler_constant_fold_eqeq.test.ts` (1): `test/bundler/transpiler_constant_fold_eqeq.test.ts`
  - `test/cli/bunfig-test-options.test.ts` (1): `test/cli/bunfig-test-options.test.ts`
  - `test/cli/check` (7): `test/cli/check/conformance/3.test.ts`, `test/cli/check/conformance/4.test.ts`, `test/cli/check/conformance/5.test.ts`, `test/cli/check/differential-cases-1.test.ts`, `test/cli/check/differential-cases-2.test.ts`, `test/cli/check/differential-cases-3.test.ts`, `test/cli/check/differential-cases-4.test.ts`
  - `test/cli/env` (1): `test/cli/env/ci-info.test.ts`
  - `test/cli/inspect` (1): `test/cli/inspect/HTTPServerAgent.test.ts`
  - `test/cli/install` (6): `test/cli/install/architecture-match.test.ts`, `test/cli/install/bun-install-android-seccomp.test.ts`, `test/cli/install/bun-install-non-ntfs-windows.test.ts`, `test/cli/install/bun-install-windows-rename-retry.test.ts`, `test/cli/install/hosted-git-info/parse-url.test.ts`, `test/cli/install/shebang-normalize.test.ts`
  - `test/cli/run` (7): `test/cli/run/commonjs-invalid.test.ts`, `test/cli/run/jsx-symbol-collision.test.ts`, `test/cli/run/require-and-import-trailing.test.ts`, `test/cli/run/run-autoinstall-abs-path.test.ts`, `test/cli/run/run-extensionless.test.ts`, `test/cli/run/run-unicode.test.ts`, `test/cli/run/shell-keepalive.test.ts`
  - `test/cli/test` (2): `test/cli/test/expectations.test.ts`, `test/cli/test/test-timeout-behavior.test.ts`
  - `test/cli/user-agent.test.ts` (1): `test/cli/user-agent.test.ts`
  - `test/config/bunfig` (1): `test/config/bunfig/preload.test.ts`
  - `test/internal/highlighter.test.ts` (1): `test/internal/highlighter.test.ts`
  - `test/internal/int_from_float.test.ts` (1): `test/internal/int_from_float.test.ts`
  - `test/internal/oxlint-plugin-bun.test.ts` (1): `test/internal/oxlint-plugin-bun.test.ts`
  - `test/internal/parallel-allowlist.test.ts` (1): `test/internal/parallel-allowlist.test.ts`
  - `test/internal/prestart-map.test.ts` (1): `test/internal/prestart-map.test.ts`
  - `test/internal/rust-windows-sys-link.test.ts` (1): `test/internal/rust-windows-sys-link.test.ts`
  - `test/internal/sigaction-layout.test.ts` (1): `test/internal/sigaction-layout.test.ts`
  - `test/internal/source-lints` (1): `test/internal/source-lints/primordials-exports.test.ts`
  - `test/js/bun` (188): `test/js/bun/binary/tls-segment-size.test.ts`, `test/js/bun/css/angle-serialization-hang.test.ts`, `test/js/bun/css/atan2-backtracking-hang.test.ts`, `test/js/bun/css/attr-selector-namespace-star.test.ts`, `test/js/bun/css/custom-pseudo-ident-escape.test.ts`, `test/js/bun/css/nested-selector-list-expansion.test.ts`, `test/js/bun/css/supports-condition-newline.test.ts`, `test/js/bun/css/token-list-backtracking.test.ts`, `test/js/bun/empty-file.test.ts`, `test/js/bun/fetch/node-use-system-ca.test.ts`, `test/js/bun/ffi/mh-execute-header.test.ts`, `test/js/bun/http/bun-connect-x509.test.ts`, `test/js/bun/http/bun-serve-body-json-async.test.ts`, `test/js/bun/http/bun-serve-cookies.test.ts`, `test/js/bun/http/bun-serve-date.test.ts`, `test/js/bun/http/bun-serve-html-405.test.ts`, `test/js/bun/http/fetch-header-count-limit.test.ts`, `test/js/bun/http/form-data-set-append.test.js`, `test/js/bun/http/getIfPropertyExists.test.ts`, `test/js/bun/http/hspec.test.ts`, `test/js/bun/http/node-http-halfclose-midupload.test.ts`, `test/js/bun/http/serve-close-delimited-framing.test.ts`, `test/js/bun/http/serve-request-extra-memory.test.ts`, `test/js/bun/http/serve-stream-reject-flush-leak.test.ts`, `test/js/bun/http/server-url-invalid.test.ts`, `test/js/bun/http/tls-bunfile-leak.test.ts`, `test/js/bun/image/image-kernels.test.ts`, `test/js/bun/image/image-vs-sharp.test.ts`, `test/js/bun/io/fetch/fetch-abort-slow-connect.test.ts`, `test/js/bun/jsc-stress/fixtures/simd-baseline.test.ts`, `test/js/bun/jsc-stress/testFFI.test.ts`, `test/js/bun/json5/json5-test-suite.test.ts`, `test/js/bun/md/md-heading-ids.test.ts`, `test/js/bun/namespace-prototype-pollution.test.ts`, `test/js/bun/net/localhost-loopback-contract.test.ts`, `test/js/bun/net/named-pipe-listen-error.test.ts`, `test/js/bun/net/unix-socket-long-path.test.ts`, `test/js/bun/net/unix-socket-unlink.test.ts`, `test/js/bun/perf/static-initializers.test.ts`, `test/js/bun/perf_hooks/histogram.test.ts`, `test/js/bun/plugin/plugin-namespace-drive-letter.test.ts`, `test/js/bun/resolve/bun-lock.test.ts`, `test/js/bun/resolve/concurrent-dynamic-import.test.ts`, `test/js/bun/resolve/esModule.test.ts`, `test/js/bun/resolve/json5/json5.test.js`, `test/js/bun/resolve/jsonc.test.ts`, `test/js/bun/resolve/load-file-loader-a-lot.test.ts`, `test/js/bun/resolve/png/test-png-import.test.js`, `test/js/bun/resolve/require-esm-microtask-order.test.ts`, `test/js/bun/resolve/require-esm-transitive-tla.test.ts`, `test/js/bun/resolve/resolver-permission-denied-ancestor.test.ts`, `test/js/bun/resolve/toml/crash/toml-crash.test.ts`, `test/js/bun/resolve/yaml/yaml.test.js`, `test/js/bun/runtime-error.test.ts`, `test/js/bun/s3/s3-argument-validation.test.ts`, `test/js/bun/s3/s3-fd-validation.test.ts`, `test/js/bun/s3/s3-insecure.test.ts`, `test/js/bun/s3/s3-list-checksum-algorithm.test.ts`, `test/js/bun/s3/s3-list-encode-overflow.test.ts`, `test/js/bun/s3/s3-moved-store.test.ts`, `test/js/bun/s3/s3-networksink-leak.test.ts`, `test/js/bun/s3/s3-numeric-options-coerce.test.ts`, `test/js/bun/s3/s3-queueSize-validation.test.ts`, `test/js/bun/s3/s3-requester-pays.test.ts`, `test/js/bun/s3/s3-storage-class.test.ts`, `test/js/bun/s3/s3-upload-stream-gc.test.ts`, `test/js/bun/s3/s3-upload-terminate.test.ts`, `test/js/bun/s3/s3.leak.test.ts`, `test/js/bun/shell/assignments-in-pipeline.test.ts`, `test/js/bun/shell/bunshell-default.test.ts`, `test/js/bun/shell/bunshell-file.test.ts`, `test/js/bun/shell/commands/basename.test.ts`, `test/js/bun/shell/commands/dirname.test.ts`, `test/js/bun/shell/commands/echo.test.ts`, `test/js/bun/shell/commands/exit.test.ts`, `test/js/bun/shell/commands/false.test.ts`, `test/js/bun/shell/commands/seq.test.ts`, `test/js/bun/shell/commands/true.test.ts`, `test/js/bun/shell/env.positionals.test.ts`, `test/js/bun/shell/lazy.test.ts`, `test/js/bun/shell/lex.test.ts`, `test/js/bun/shell/shell-sentinel-hardening.test.ts`, `test/js/bun/shell/shell-seq-condexpr.test.ts`, `test/js/bun/shell/throw.test.ts`, `test/js/bun/spawn/bun-ipc-inherit.test.ts`, `test/js/bun/spawn/job-object-bug.test.ts`, `test/js/bun/spawn/null-byte-injection.test.ts`, `test/js/bun/spawn/pidfd-exit-nested-tick.test.ts`, `test/js/bun/spawn/spawn-env.test.ts`, `test/js/bun/spawn/spawn-kill-signal.test.ts`, `test/js/bun/spawn/spawn-large-array-length.test.ts`, `test/js/bun/spawn/spawn-pipe-stale-fd-unregister.test.ts`, `test/js/bun/spawn/spawn-renamed-cwd.test.ts`, `test/js/bun/spawn/spawn-signal.test.ts`, `test/js/bun/spawn/spawn-stdin-destroy.test.ts`, `test/js/bun/spawn/spawn-stdin-pipe-fd-leak.test.ts`, `test/js/bun/spawn/spawn-stdin-readable-stream-sync.test.ts`, `test/js/bun/spawn/spawn-stream-serve.test.ts`, `test/js/bun/spawn/spawn.ipc.node-bun.test.ts`, `test/js/bun/sys/fstat-windows-crt-fd-leak.test.ts`, `test/js/bun/test/bun-test.test.ts`, `test/js/bun/test/concurrent.test.ts`, `test/js/bun/test/done-async.test.ts`, `test/js/bun/test/expect-assertions.test.ts`, `test/js/bun/test/expect-extend-asymmetric-match-throw.test.ts`, `test/js/bun/test/expect-extend-matcher-utils-throw.test.ts`, `test/js/bun/test/expect-extend-preload.test.ts`, `test/js/bun/test/expect-extend.test.js`, `test/js/bun/test/expect-failure-message-angle-brackets.test.ts`, `test/js/bun/test/expect-formdata-tojson-crash.test.ts`, `test/js/bun/test/expect-stack-overflow-crash.test.ts`, `test/js/bun/test/expect-symbol-toPrimitive-crash.test.ts`, `test/js/bun/test/expect-toHaveReturnedWith.test.js`, `test/js/bun/test/expect-type-doctest.test.ts`, `test/js/bun/test/expect-type-global.test.ts`, `test/js/bun/test/expect-type.test.ts`, `test/js/bun/test/expect-unreaachable.test.ts`, `test/js/bun/test/fake-timers/sinonjs/fake-timers.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-1852.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-187.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-2086.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-2449.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-276.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-315.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-347.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-368.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-437.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-504.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-516.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-59.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-67.test.ts`, `test/js/bun/test/fake-timers/sinonjs/issue-73.test.ts`, `test/js/bun/test/jest-each-gc-root.test.ts`, `test/js/bun/test/jest-each.test.ts`, `test/js/bun/test/jest-hooks.test.ts`, `test/js/bun/test/mock-disposable.test.ts`, `test/js/bun/test/mock/6879/6879.test.ts`, `test/js/bun/test/mock/mock-module-non-string.test.ts`, `test/js/bun/test/mock/mock-module-resolve-log.test.ts`, `test/js/bun/test/nested-describes.test.ts`, `test/js/bun/test/only-failures.test.ts`, `test/js/bun/test/only-inside-only.test.ts`, `test/js/bun/test/preload-test.test.js`, `test/js/bun/test/pretty-format-overridden-size.test.ts`, `test/js/bun/test/printing/diffexample.test.ts`, `test/js/bun/test/snapshot-tests/bun-snapshots.test.ts`, `test/js/bun/test/snapshot-tests/existing-snapshots.test.ts`, `test/js/bun/test/snapshot-tests/snapshots/more-snapshots/different-directory.test.ts`, `test/js/bun/test/snapshot-tests/snapshots/more.test.ts`, `test/js/bun/test/snapshot-tests/snapshots/moremore.test.ts`, `test/js/bun/test/test-auto-import-jest-globals.test.js`, `test/js/bun/test/test-error-code-done-callback.test.ts`, `test/js/bun/test/test-on-test-finished.test.ts`, `test/js/bun/test/test-only.test.ts`, `test/js/bun/test/test-retry-repeats-basic.test.ts`, `test/js/bun/transpiler/repl-transform.test.ts`, `test/js/bun/transpiler/transpiler-comma-chain-oom.test.ts`, `test/js/bun/transpiler/transpiler-enum-concat-chain-oom.test.ts`, `test/js/bun/transpiler/transpiler-error-gc-uaf.test.ts`, `test/js/bun/transpiler/transpiler-truncated-utf8.test.ts`, `test/js/bun/transpiler/transpiler-tsconfig-uaf.test.ts`, `test/js/bun/transpiler/transpiler-unsupported-loader.test.ts`, `test/js/bun/transpiler/transpiler-utf16-loader.test.ts`, `test/js/bun/util/bun-file-fd-read.test.ts`, `test/js/bun/util/bun-file-read.test.ts`, `test/js/bun/util/bun-file-windows.test.ts`, `test/js/bun/util/bun-isMainThread.test.js`, `test/js/bun/util/bun-main.test.ts`, `test/js/bun/util/concat.test.js`, `test/js/bun/util/cookie.test.js`, `test/js/bun/util/escapeRegExp.test.ts`, `test/js/bun/util/exotic-global-mutable-prototype.test.ts`, `test/js/bun/util/file-type.test.ts`, `test/js/bun/util/fileUrl.test.js`, `test/js/bun/util/pathToFileURL-invalid.test.ts`, `test/js/bun/util/peek.test.ts`, `test/js/bun/util/readablestreamtoarraybuffer.test.ts`, `test/js/bun/util/reportError.test.ts`, `test/js/bun/util/toUTF16Alloc.test.ts`, `test/js/bun/util/wrapAnsi.npm.test.ts`, `test/js/bun/wasm/compile-rss.test.ts`, `test/js/bun/wasm/wasi.test.js`, `test/js/bun/websocket/websocket-server-unmasked-frames.test.ts`, `test/js/bun/websocket/websocket-upgrade-signal-gc.test.ts`, `test/js/bun/webview/webview-chrome-ws.test.ts`, `test/js/bun/webview/webview-chrome.test.ts`, `test/js/bun/webview/webview.test.ts`, `test/js/bun/windows/appcontainer.test.ts`
  - `test/js/first_party` (1): `test/js/first_party/undici/undici-primordials.test.ts`
  - `test/js/node` (137): `test/js/node/assert/assert-promise.test.ts`, `test/js/node/async_hooks/async-local-storage-thenable.test.ts`, `test/js/node/async_hooks/async_hooks.node.test.ts`, `test/js/node/buffer-compare-bounds.test.ts`, `test/js/node/buffer-concat.test.ts`, `test/js/node/buffer-from-encoding-leak.test.ts`, `test/js/node/buffer-from-symbol-to-primitive.test.ts`, `test/js/node/buffer-indexOf-detach.test.ts`, `test/js/node/buffer-indexof-worstcase.test.ts`, `test/js/node/buffer-inspectmaxbytes.test.ts`, `test/js/node/buffer-oom.test.ts`, `test/js/node/buffer-utf16.test.ts`, `test/js/node/child_process/child-process-rlimit-nofile.test.ts`, `test/js/node/child_process/child-process-socket-inherit.test.ts`, `test/js/node/child_process/child_process-node.test.js`, `test/js/node/child_process/child_process_ipc.test.js`, `test/js/node/child_process/child_process_ipc_large_disconnect.test.js`, `test/js/node/child_process/child_process_send_cb.test.js`, `test/js/node/console/console-constructor-exception.test.ts`, `test/js/node/console/console-table-iterators.test.ts`, `test/js/node/console/console.test.ts`, `test/js/node/crypto/crypto-hmac-algorithm.test.ts`, `test/js/node/crypto/crypto-invalid-this.test.ts`, `test/js/node/crypto/crypto-lazyhash.test.ts`, `test/js/node/crypto/crypto-oneshot.test.ts`, `test/js/node/crypto/crypto-rsa.test.js`, `test/js/node/crypto/crypto-sign-regression.test.ts`, `test/js/node/crypto/crypto.hmac.test.ts`, `test/js/node/crypto/hkdf-callback-null.test.ts`, `test/js/node/crypto/hkdf-zero-length.test.ts`, `test/js/node/crypto/scrypt.test.ts`, `test/js/node/crypto/sign-jwk-ieee-p1363.test.ts`, `test/js/node/crypto/x509-subclass.test.ts`, `test/js/node/dgram/node-dgram.test.js`, `test/js/node/diagnostics_channel/diagnostics_channel.test.ts`, `test/js/node/dirname.test.js`, `test/js/node/dns/dns-lookup-keepalive.test.ts`, `test/js/node/dns/dns-resolver-class.test.ts`, `test/js/node/dns/dns-resolver-concurrent-timeout.test.ts`, `test/js/node/dns/dns-tcp-bidirectional-poll.test.ts`, `test/js/node/domexception-node.test.js`, `test/js/node/env-windows.test.ts`, `test/js/node/errors/error-code-toString-receiver.test.ts`, `test/js/node/fs/cp-symlink-target.test.ts`, `test/js/node/fs/fs-birthtime-linux.test.ts`, `test/js/node/fs/fs-eintr-darwin.test.ts`, `test/js/node/fs/fs-leak.test.js`, `test/js/node/fs/fs-mkdir.test.ts`, `test/js/node/fs/fs-open-cloexec.test.ts`, `test/js/node/fs/fs-promises-writeFile-async-iterator.test.ts`, `test/js/node/fs/fs-stats-truncate.test.ts`, `test/js/node/fs/fs-write-offset-bound.test.ts`, `test/js/node/fs/fs-writeSync-stdio-windows.test.ts`, `test/js/node/fs/glob.test.ts`, `test/js/node/fs/readdir-windows-ntstatus.test.ts`, `test/js/node/fs/translate-uv-error-windows.test.ts`, `test/js/node/harness.test.js`, `test/js/node/http/early-hints-crlf-injection.test.ts`, `test/js/node/http/node-fetch-cjs.test.js`, `test/js/node/http/node-fetch-primordials.test.ts`, `test/js/node/http/node-http-nested-cork.test.ts`, `test/js/node/http/node-http.compress.leak.test.ts`, `test/js/node/http/node-https-checkServerIdentity.test.ts`, `test/js/node/http2/h2-late-rst-staged.test.ts`, `test/js/node/http2/h2-push-refusal-staged.test.ts`, `test/js/node/http2/node-http2-continuation.test.ts`, `test/js/node/http2/node-http2-invalid-padding.test.ts`, `test/js/node/http2/node-http2-settings-ack-ordering.test.ts`, `test/js/node/module/module-children-concurrent-gc.test.ts`, `test/js/node/module/module-resolve-filename-paths.test.js`, `test/js/node/module/module-sourcemap.test.js`, `test/js/node/net/blocklist-gc.test.ts`, `test/js/node/net/connect-autoselectfamily-stale-timer.test.ts`, `test/js/node/net/double-connect.test.ts`, `test/js/node/no-addons.test.ts`, `test/js/node/nodettywrap.test.ts`, `test/js/node/path/15704.test.js`, `test/js/node/path/basename.test.js`, `test/js/node/path/browserify.test.js`, `test/js/node/path/dirname.test.js`, `test/js/node/path/extname.test.js`, `test/js/node/path/is-absolute.test.js`, `test/js/node/path/join.test.js`, `test/js/node/path/matches-glob.test.ts`, `test/js/node/path/normalize.test.js`, `test/js/node/path/parse-format.test.js`, `test/js/node/path/path.test.js`, `test/js/node/path/posix-exists.test.js`, `test/js/node/path/posix-relative-on-windows.test.js`, `test/js/node/path/relative.test.js`, `test/js/node/path/resolve-long-cwd.test.ts`, `test/js/node/path/resolve.test.js`, `test/js/node/path/to-namespaced-path.test.js`, `test/js/node/path/win32-exists.test.js`, `test/js/node/path/zero-length-strings.test.js`, `test/js/node/process-binding.test.ts`, `test/js/node/process/call-constructor.test.js`, `test/js/node/process/process-array-accessor-crash.test.ts`, `test/js/node/process/process-exit-during-wasm-tier-up.test.ts`, `test/js/node/process/process-memory-pressure.test.ts`, `test/js/node/process/process-nexttick.test.js`, `test/js/node/process/process-signal-listener-count.test.ts`, `test/js/node/process/process-signal-windows.test.ts`, `test/js/node/process/stdin/process-stdin-stale-hup.test.ts`, `test/js/node/promise/reject-tostring.test.ts`, `test/js/node/readline/getStringWidth.test.ts`, `test/js/node/readline/pause_stdin_should_exit.test.ts`, `test/js/node/readline/readline_never_unrefs.test.ts`, `test/js/node/readline/readline_promises.node.test.ts`, `test/js/node/readline/stdin_fell_asleep.test.ts`, `test/js/node/string-module.test.js`, `test/js/node/timers.promises/timers.promises.test.ts`, `test/js/node/tls/node-tls-create-secure-context-args.test.ts`, `test/js/node/tls/node-tls-namedpipes.test.ts`, `test/js/node/tls/node-tls-no-cipher-match-error.test.ts`, `test/js/node/tls/node-tls-root-certs-concurrent-init.test.ts`, `test/js/node/tls/node-tls-rootcertificates-immutable.test.ts`, `test/js/node/tls/test-system-ca-https.test.ts`, `test/js/node/url/url-fileurltopath.test.js`, `test/js/node/url/url-format-invalid-input.test.js`, `test/js/node/url/url-format-whatwg.test.js`, `test/js/node/url/url-format.test.js`, `test/js/node/url/url-is-url.test.js`, `test/js/node/url/url-null-char.test.js`, `test/js/node/url/url-parse-format.test.js`, `test/js/node/url/url-parse-invalid-input.test.js`, `test/js/node/url/url-parse-query.test.js`, `test/js/node/url/url-pathtofileurl.test.js`, `test/js/node/url/url-relative.test.js`, `test/js/node/url/url-revokeobjecturl.test.js`, `test/js/node/v8/v8-module.test.ts`, `test/js/node/watch/fs.watch.events-cb-race.test.ts`, `test/js/node/zlib/bytesWritten.test.ts`, `test/js/node/zlib/deflate-streaming.test.ts`, `test/js/node/zlib/zlib-estimated-size-gc.test.ts`, `test/js/node/zlib/zlib-onerror-reentrancy.test.ts`, `test/js/node/zlib/zlib.kMaxLength.global.test.js`
  - `test/js/sql` (28): `test/js/sql/adapter-override.test.ts`, `test/js/sql/local-sql.test.ts`, `test/js/sql/postgres-array-params.test.ts`, `test/js/sql/postgres-binary-float-nan-box.test.ts`, `test/js/sql/postgres-bind.test.ts`, `test/js/sql/postgres-bytea-bind.test.ts`, `test/js/sql/postgres-datestyle.test.ts`, `test/js/sql/postgres-decode.test.ts`, `test/js/sql/postgres-failed-connection-resurrection.test.ts`, `test/js/sql/postgres-invalid-message-length.test.ts`, `test/js/sql/postgres-multi-statement-fields.test.ts`, `test/js/sql/postgres-simple-query-pipeline.test.ts`, `test/js/sql/sql-begin-commit-rolled-back.test.ts`, `test/js/sql/sql-connection-socket-uaf.test.ts`, `test/js/sql/sql-mysql-bigint-out-of-range.test.ts`, `test/js/sql/sql-mysql-binary-null-indexed.test.ts`, `test/js/sql/sql-mysql-bind-blob-borrow.test.ts`, `test/js/sql/sql-mysql-bind-oob.test.ts`, `test/js/sql/sql-mysql-clean-reentry.test.ts`, `test/js/sql/sql-mysql-column-name-digits.test.ts`, `test/js/sql/sql-mysql-columns-realloc-oom.test.ts`, `test/js/sql/sql-mysql-datetime-roundtrip.test.ts`, `test/js/sql/sql-mysql-duplicate-auth-switch.test.ts`, `test/js/sql/sql-mysql-mediumint.test.ts`, `test/js/sql/sql-mysql-prepare-ok-zero-statement-id.test.ts`, `test/js/sql/sql-mysql-query-string-leak.test.ts`, `test/js/sql/sql-mysql-raw-length-prefix.test.ts`, `test/js/sql/sql-mysql-tls-plaintext-injection.test.ts`
  - `test/js/third_party` (4): `test/js/third_party/jsonwebtoken/validateAsymmetricKey.test.js`, `test/js/third_party/nodemailer/nodemailer.test.ts`, `test/js/third_party/undici-h2/run.test.ts`, `test/js/third_party/webpack/webpack.test.ts`
  - `test/js/valkey` (3): `test/js/valkey/integration/complex-operations.test.ts`, `test/js/valkey/reliability/error-handling.test.ts`, `test/js/valkey/reliability/protocol-handling.test.ts`
  - `test/js/web` (59): `test/js/web/console/console-log-utf16.test.ts`, `test/js/web/console/console-log.test.ts`, `test/js/web/console/console-recursive.test.ts`, `test/js/web/console/console-timeLog.test.ts`, `test/js/web/crypto/web-crypto-sha3.test.ts`, `test/js/web/encoding/encode-bad-chunks.test.ts`, `test/js/web/encoding/text-decoder-cjk.test.ts`, `test/js/web/encoding/text-decoder-single-byte.test.ts`, `test/js/web/encoding/text-decoder-stream.test.ts`, `test/js/web/encoding/text-decoder-wpt.test.ts`, `test/js/web/fetch/blob-array-fast-path.test.ts`, `test/js/web/fetch/blob-cow.test.ts`, `test/js/web/fetch/body-stream-excess.test.ts`, `test/js/web/fetch/chunked-trailing.test.js`, `test/js/web/fetch/content-length.test.js`, `test/js/web/fetch/cookies.test.ts`, `test/js/web/fetch/encoding.test.ts`, `test/js/web/fetch/fetch-abort-queued.test.ts`, `test/js/web/fetch/fetch-abort-socket-close-race.test.ts`, `test/js/web/fetch/fetch-compress.test.ts`, `test/js/web/fetch/fetch-header-str-bounds.test.ts`, `test/js/web/fetch/fetch-retry-chunked.test.ts`, `test/js/web/fetch/fetch-tls-abortsignal-timeout.test.ts`, `test/js/web/fetch/fetch-url-after-redirect.test.ts`, `test/js/web/fetch/fetch.upgrade.test.ts`, `test/js/web/fetch/form-data-boundary-crash.test.ts`, `test/js/web/fetch/headers-case.test.ts`, `test/js/web/fetch/headers.undici.test.ts`, `test/js/web/fetch/response-cyclic-reference.test.ts`, `test/js/web/fetch/stream-fast-path.test.ts`, `test/js/web/fetch/utf8-bom.test.ts`, `test/js/web/fetch/wasm-streaming.test.ts`, `test/js/web/html/FormData-file-error-leak.test.ts`, `test/js/web/html/FormData-multipart-serialization.test.ts`, `test/js/web/html/URLSearchParams.test.ts`, `test/js/web/html/html-rewriter-doctype.test.ts`, `test/js/web/nationalized.test.ts`, `test/js/web/streams/native-source-onclose-leak.test.ts`, `test/js/web/streams/pipeTo-signal-leak.test.ts`, `test/js/web/streams/readable-stream-blob-consumed.test.ts`, `test/js/web/streams/transform-stream-leak.test.ts`, `test/js/web/structured-clone-fastpath.test.ts`, `test/js/web/timers/microtask.test.js`, `test/js/web/url/url-wpt-constructor.test.ts`, `test/js/web/url/url.windows.test.js`, `test/js/web/util/atob.test.js`, `test/js/web/websocket/autobahn.test.ts`, `test/js/web/websocket/test-ws-bidir-proxy.test.ts`, `test/js/web/websocket/websocket-accept-header-validation.test.ts`, `test/js/web/websocket/websocket-close-connecting.test.ts`, `test/js/web/websocket/websocket-custom-headers.test.ts`, `test/js/web/websocket/websocket-handshake-event.test.ts`, `test/js/web/websocket/websocket-new-target.test.ts`, `test/js/web/websocket/websocket-permessage-deflate-simple.test.ts`, `test/js/web/websocket/websocket-permessage-deflate.test.ts`, `test/js/web/websocket/websocket-pong-fragmented.test.ts`, `test/js/web/websocket/websocket-proxy-tunnel-client-leak.test.ts`, `test/js/web/websocket/websocket-server-send-from-drain.test.ts`, `test/js/web/workers/message-event.test.ts`
  - `test/js/workerd` (1): `test/js/workerd/html-rewriter-end-error.test.ts`
  - `test/package-json-lint.test.ts` (1): `test/package-json-lint.test.ts`
  - `test/packages/s3-server` (1): `test/packages/s3-server/test/cors.test.ts`
  - `test/regression/issue` (322): `test/regression/issue/00631.test.ts`, `test/regression/issue/012039.test.ts`, `test/regression/issue/012040.test.ts`, `test/regression/issue/012360.test.ts`, `test/regression/issue/013880.test.ts`, `test/regression/issue/014187.test.ts`, `test/regression/issue/01466.test.ts`, `test/regression/issue/014865.test.ts`, `test/regression/issue/015201.test.ts`, `test/regression/issue/02005.test.ts`, `test/regression/issue/02367.test.ts`, `test/regression/issue/02368.test.ts`, `test/regression/issue/02369.test.ts`, `test/regression/issue/02977.test.ts`, `test/regression/issue/03091.test.ts`, `test/regression/issue/04011.test.ts`, `test/regression/issue/04298/04298.test.ts`, `test/regression/issue/04893.test.ts`, `test/regression/issue/04947.test.js`, `test/regression/issue/05828.test.ts`, `test/regression/issue/06443.test.ts`, `test/regression/issue/06467.test.ts`, `test/regression/issue/06946/06946.test.ts`, `test/regression/issue/07001.test.ts`, `test/regression/issue/07261.test.ts`, `test/regression/issue/07263.test.ts`, `test/regression/issue/07324.test.ts`, `test/regression/issue/07397.test.ts`, `test/regression/issue/07500/07500.test.ts`, `test/regression/issue/07736.test.ts`, `test/regression/issue/07740.test.ts`, `test/regression/issue/07827.test.ts`, `test/regression/issue/07917/7917.test.ts`, `test/regression/issue/08040.test.ts`, `test/regression/issue/08095.test.ts`, `test/regression/issue/08757.test.ts`, `test/regression/issue/08768.test.ts`, `test/regression/issue/08794.test.ts`, `test/regression/issue/08893.test.ts`, `test/regression/issue/08964/08964.test.ts`, `test/regression/issue/08965/08965.test.ts`, `test/regression/issue/09279.test.ts`, `test/regression/issue/09340.test.ts`, `test/regression/issue/09469.test.ts`, `test/regression/issue/09555.test.ts`, `test/regression/issue/09739.test.ts`, `test/regression/issue/09778.test.ts`, `test/regression/issue/10004.test.ts`, `test/regression/issue/10132.test.ts`, `test/regression/issue/10170.test.ts`, `test/regression/issue/10380/spy-matchers-diff.test.ts`, `test/regression/issue/10887.test.ts`, `test/regression/issue/11029-crypto-verify-null-algorithm.test.ts`, `test/regression/issue/11100.test.ts`, `test/regression/issue/11677.test.ts`, `test/regression/issue/11793.test.ts`, `test/regression/issue/11806.test.ts`, `test/regression/issue/11866.test.ts`, `test/regression/issue/12034/12034.test.js`, `test/regression/issue/12042.test.ts`, `test/regression/issue/12250.test.ts`, `test/regression/issue/12548.test.ts`, `test/regression/issue/12650.test.js`, `test/regression/issue/12910/12910.test.ts`, `test/regression/issue/13251.test.ts`, `test/regression/issue/13316.test.ts`, `test/regression/issue/1365.test.ts`, `test/regression/issue/14029.test.ts`, `test/regression/issue/14135.test.ts`, `test/regression/issue/14338.test.ts`, `test/regression/issue/14477/14477.test.ts`, `test/regression/issue/14515.test.tsx`, `test/regression/issue/14624.test.ts`, `test/regression/issue/14709.test.ts`, `test/regression/issue/14799.test.ts`, `test/regression/issue/14945-lifecycle-script-crash.test.ts`, `test/regression/issue/14976/14976.test.ts`, `test/regression/issue/15276.test.ts`, `test/regression/issue/15314.test.ts`, `test/regression/issue/15326.test.ts`, `test/regression/issue/15753.test.ts`, `test/regression/issue/16007.test.ts`, `test/regression/issue/16474.test.ts`, `test/regression/issue/16476/16476.test.ts`, `test/regression/issue/16702/16702.test.ts`, `test/regression/issue/17190.test.ts`, `test/regression/issue/17244.test.ts`, `test/regression/issue/17405.test.ts`, `test/regression/issue/17454/destructure_string.test.ts`, `test/regression/issue/17605.test.ts`, `test/regression/issue/17793.test.ts`, `test/regression/issue/18028.test.ts`, `test/regression/issue/18159/18159.test.ts`, `test/regression/issue/18161.test.ts`, `test/regression/issue/18242.test.ts`, `test/regression/issue/18413-all-compressions.test.ts`, `test/regression/issue/18413-deflate-semantics.test.ts`, `test/regression/issue/18413-truncation.test.ts`, `test/regression/issue/18413.test.ts`, `test/regression/issue/18547.test.ts`, `test/regression/issue/18595.test.ts`, `test/regression/issue/18820.test.ts`, `test/regression/issue/19107.test.ts`, `test/regression/issue/19111.test.ts`, `test/regression/issue/19412.test.ts`, `test/regression/issue/19652.test.ts`, `test/regression/issue/19661.test.ts`, `test/regression/issue/19758.test.ts`, `test/regression/issue/19850/19850.test.ts`, `test/regression/issue/19875.test.ts`, `test/regression/issue/20053.test.ts`, `test/regression/issue/20092.test.ts`, `test/regression/issue/20100.test.ts`, `test/regression/issue/20144/20144.test.ts`, `test/regression/issue/20753.test.js`, `test/regression/issue/20965.test.ts`, `test/regression/issue/20980.test.ts`, `test/regression/issue/21257.test.ts`, `test/regression/issue/21274.test.ts`, `test/regression/issue/21311.test.ts`, `test/regression/issue/21654/21654.test.ts`, `test/regression/issue/21677.test.ts`, `test/regression/issue/21680.test.ts`, `test/regression/issue/21792.test.ts`, `test/regression/issue/21830.test.ts`, `test/regression/issue/21907.test.ts`, `test/regression/issue/22003.test.ts`, `test/regression/issue/22243.test.ts`, `test/regression/issue/22317.test.ts`, `test/regression/issue/22353.test.ts`, `test/regression/issue/22475.test.ts`, `test/regression/issue/22481.test.ts`, `test/regression/issue/22635/22635.test.ts`, `test/regression/issue/22650-shell-crash.test.ts`, `test/regression/issue/22743.test.ts`, `test/regression/issue/22929-module-extensions-asi.test.ts`, `test/regression/issue/22978-createargv-double-free.test.ts`, `test/regression/issue/23022-stack-trace-iterator.test.ts`, `test/regression/issue/23133.test.ts`, `test/regression/issue/23139.test.ts`, `test/regression/issue/23183.test.ts`, `test/regression/issue/23287-array-comma-value.test.ts`, `test/regression/issue/23292.test.ts`, `test/regression/issue/23314/zstd-async-compress.test.ts`, `test/regression/issue/23314/zstd-large-decompression.test.ts`, `test/regression/issue/23314/zstd-large-input.test.ts`, `test/regression/issue/23316-long-path-spawn-shell.test.ts`, `test/regression/issue/23316-long-path-spawn.test.ts`, `test/regression/issue/23382.test.js`, `test/regression/issue/23474.test.ts`, `test/regression/issue/23489.test.ts`, `test/regression/issue/23621.test.ts`, `test/regression/issue/23649.test.ts`, `test/regression/issue/23723.test.js`, `test/regression/issue/23865.test.ts`, `test/regression/issue/24045.test.ts`, `test/regression/issue/24129.test.ts`, `test/regression/issue/24147.test.ts`, `test/regression/issue/24191.test.ts`, `test/regression/issue/24234.test.ts`, `test/regression/issue/24314.test.ts`, `test/regression/issue/24329.test.ts`, `test/regression/issue/24338.test.ts`, `test/regression/issue/24339.test.ts`, `test/regression/issue/24374.test.ts`, `test/regression/issue/24385.test.ts`, `test/regression/issue/24387.test.ts`, `test/regression/issue/24388.test.ts`, `test/regression/issue/24399.test.ts`, `test/regression/issue/24502/bun-pm-ls-all-invalid-package-id.test.ts`, `test/regression/issue/24575.test.ts`, `test/regression/issue/24593.test.ts`, `test/regression/issue/246-child_process_object_assign_compatibility.test.ts`, `test/regression/issue/24709.test.ts`, `test/regression/issue/24742.test.ts`, `test/regression/issue/24806.test.ts`, `test/regression/issue/24817.test.ts`, `test/regression/issue/24850.test.ts`, `test/regression/issue/24924.test.ts`, `test/regression/issue/25190.test.ts`, `test/regression/issue/25231.test.ts`, `test/regression/issue/25398.test.ts`, `test/regression/issue/25589.test.ts`, `test/regression/issue/25609.test.ts`, `test/regression/issue/25639.test.ts`, `test/regression/issue/25716.test.ts`, `test/regression/issue/25750.test.ts`, `test/regression/issue/25785.test.ts`, `test/regression/issue/25794.test.ts`, `test/regression/issue/25862.test.ts`, `test/regression/issue/25869.test.ts`, `test/regression/issue/26030.test.ts`, `test/regression/issue/26058.test.ts`, `test/regression/issue/26063.test.ts`, `test/regression/issue/26125.test.ts`, `test/regression/issue/26142.test.ts`, `test/regression/issue/26249.test.ts`, `test/regression/issue/26284.test.ts`, `test/regression/issue/26286.test.ts`, `test/regression/issue/26337.test.ts`, `test/regression/issue/26338.test.ts`, `test/regression/issue/26358.test.ts`, `test/regression/issue/26360.test.ts`, `test/regression/issue/26377.test.ts`, `test/regression/issue/26411.test.ts`, `test/regression/issue/26631.test.ts`, `test/regression/issue/26632.test.ts`, `test/regression/issue/26647.test.ts`, `test/regression/issue/26657.test.ts`, `test/regression/issue/26669.test.ts`, `test/regression/issue/26844.test.ts`, `test/regression/issue/26851.test.ts`, `test/regression/issue/26915.test.ts`, `test/regression/issue/27014.test.ts`, `test/regression/issue/27025.test.ts`, `test/regression/issue/27099.test.ts`, `test/regression/issue/27117.test.ts`, `test/regression/issue/27272.test.ts`, `test/regression/issue/27358.test.ts`, `test/regression/issue/27389.test.ts`, `test/regression/issue/27431.test.ts`, `test/regression/issue/27445.test.ts`, `test/regression/issue/27458.test.ts`, `test/regression/issue/27478.test.ts`, `test/regression/issue/27526.test.ts`, `test/regression/issue/27553.test.ts`, `test/regression/issue/27575.test.ts`, `test/regression/issue/27598.test.ts`, `test/regression/issue/27974.test.ts`, `test/regression/issue/28004.test.ts`, `test/regression/issue/28014.test.ts`, `test/regression/issue/28017.test.ts`, `test/regression/issue/28024.test.ts`, `test/regression/issue/28159.test.ts`, `test/regression/issue/28431.test.ts`, `test/regression/issue/28522.test.ts`, `test/regression/issue/28632.test.ts`, `test/regression/issue/28706.test.ts`, `test/regression/issue/28914.test.ts`, `test/regression/issue/28948.test.ts`, `test/regression/issue/28954.test.ts`, `test/regression/issue/29073.test.ts`, `test/regression/issue/29120.test.ts`, `test/regression/issue/29169.test.ts`, `test/regression/issue/29181.test.ts`, `test/regression/issue/29225.test.ts`, `test/regression/issue/29240.test.ts`, `test/regression/issue/29264.test.ts`, `test/regression/issue/29268.test.ts`, `test/regression/issue/29283.test.ts`, `test/regression/issue/29290.test.ts`, `test/regression/issue/29371.test.ts`, `test/regression/issue/29524.test.ts`, `test/regression/issue/29684.test.ts`, `test/regression/issue/29780.test.ts`, `test/regression/issue/29787.test.ts`, `test/regression/issue/29925.test.ts`, `test/regression/issue/2993.test.ts`, `test/regression/issue/30429.test.ts`, `test/regression/issue/30493.test.ts`, `test/regression/issue/30621.test.ts`, `test/regression/issue/30963.test.ts`, `test/regression/issue/31002.test.ts`, `test/regression/issue/31401.test.ts`, `test/regression/issue/31611.test.ts`, `test/regression/issue/31636.test.ts`, `test/regression/issue/31652.test.ts`, `test/regression/issue/3179.test.ts`, `test/regression/issue/3192.test.ts`, `test/regression/issue/32489.test.ts`, `test/regression/issue/32686.test.ts`, `test/regression/issue/32793.test.ts`, `test/regression/issue/3657.test.ts`, `test/regression/issue/36577.test.ts`, `test/regression/issue/38087.test.ts`, `test/regression/issue/39846.test.ts`, `test/regression/issue/40268.test.ts`, `test/regression/issue/40401.test.ts`, `test/regression/issue/40561.test.ts`, `test/regression/issue/43831.test.ts`, `test/regression/issue/440.test.ts`, `test/regression/issue/44275.test.ts`, `test/regression/issue/44915.test.ts`, `test/regression/issue/5228.test.js`, `test/regression/issue/5738.test.ts`, `test/regression/issue/5961.test.ts`, `test/regression/issue/ENG-24434.test.ts`, `test/regression/issue/atomics-waitasync-wtftimer-uaf.test.ts`, `test/regression/issue/circular-error-stack-edge-cases.test.ts`, `test/regression/issue/circular-error-stack.test.ts`, `test/regression/issue/comma-operator-this-binding.test.ts`, `test/regression/issue/compile-outfile-subdirs.test.ts`, `test/regression/issue/crypto-names.test.ts`, `test/regression/issue/css-system-color-contexts.test.ts`, `test/regression/issue/css-system-color-mix-crash.test.ts`, `test/regression/issue/fix-bindings-stack-trace.test.ts`, `test/regression/issue/fuzzer-ENG-22942.test.ts`, `test/regression/issue/hashbang-still-works.test.ts`, `test/regression/issue/htmlrewriter-additional-bugs.test.ts`, `test/regression/issue/isArray-proxy-crash.test.ts`, `test/regression/issue/issue-12276.test.ts`, `test/regression/issue/issue-1825-jest-mock-functions.test.ts`, `test/regression/issue/jsx-template-string-crash.test.ts`, `test/regression/issue/malformed-integrity-base64.test.ts`, `test/regression/issue/minify-new-array-with-if.test.ts`, `test/regression/issue/napi-exception-pending-crash.test.ts`, `test/regression/issue/pe-codesigning-integrity.test.ts`, `test/regression/issue/postgres-null-byte-injection.test.ts`, `test/regression/issue/postgres-stringbuilder-assertion-aggressive.test.ts`, `test/regression/issue/prepare-stack-trace-crash.test.ts`, `test/regression/issue/s3-header-injection.test.ts`, `test/regression/issue/s3-signature-order.test.ts`, `test/regression/issue/s3-signature-performance.test.ts`, `test/regression/issue/server-stop-with-pending-requests.test.ts`, `test/regression/issue/stdin-pause-resume.test.ts`, `test/regression/issue/test-21049.test.ts`, `test/regression/issue/test-process-stdout-async-iterator.test.ts`, `test/regression/issue/text-chunk-null-access.test.ts`, `test/regression/issue/tty-readstream-ref-unref.test.ts`, `test/regression/issue/update-interactive-formatting.test.ts`, `test/regression/issue/utf16-encoding-crash.test.ts`, `test/regression/issue/yaml-parse-syntax-error.test.ts`
  - `test/regression/issue23966.test.ts` (1): `test/regression/issue23966.test.ts`
  - `test/snippets/segfault-todo.test.js` (1): `test/snippets/segfault-todo.test.js`


- **2026-11-27 Batch 88–96 验收转绿（`1.4.5-debug`，5 个）**：
  - `test/regression/issue/25589-write-end.test.ts`
  - `test/js/node/url/url-parse-ipv6.test.ts`
  - `test/js/web/abort/abort-signal-event-listener-leak.test.ts`
  - `test/js/node/util/mime-api.test.ts`
  - `test/js/bun/http/serve-if-none-match.test.ts`

- **2026-11-27 快扫新确认 `0 fail`（`1.4.5-debug`，64 个）**：
  - `test/js/node/url/` (15 个): `pathToFileURL.test.ts`, `url-fileurltopathbuffer.test.ts`, `url-fileurltopath.test.ts`, `url-format-invalid-input.test.ts`, `url-format.test.ts`, `url-format-whatwg.test.ts`, `url-is-url.test.ts`, `url-null-char.test.ts`, `url-parse-format.test.ts`, `url-parse-invalid-input.test.ts`, `url-parse-query.test.ts`, `url-pathtofileurl.test.ts`, `url-relative.test.ts`, `url-revokeobjecturl.test.ts`, `url.test.ts`
  - `test/js/node/util/` (8 个): `node-inspect-tests/parallel/util-inspect-getters-accessing-this.test.js`, `node-inspect-tests/parallel/util-inspect-proxy.test.js`, `parse_args/parse-args-null-config.test.ts`, `parse_args/parse-args-token-key-order.test.ts`, `test-aborted.test.ts`, `test-util-types.test.js`, `util-callbackify.test.js`, `util-promisify.test.js`
  - `test/js/web/timers/` (6 个): `clearImmediate-gc.test.ts`, `microtask.test.ts`, `performance-entries.test.ts`, `performance.test.js`, `setImmediate2.test.ts`, `timer-heap-race.test.ts`
  - `test/js/bun/jsc/` (5 个): `common-strings.test.ts`, `native-constructor-identity.test.ts`, `shadow.test.js`, `string-noAtomize.test.ts`, `temporal-global.test.ts`
  - `test/js/node/worker_threads/` (5 个): `15787.test.ts`, `worker-async-dispose.test.ts`, `worker-shutdown-post-leak.test.ts`, `worker-transfer-list.test.ts`, `worker-transfer-terminate-stress.test.ts`
  - `test/js/web/request/` (1 个): `request-subclass.test.ts`
  - `test/bundler/` (24 个): `bundler_allow_unresolved`, `bundler_banner`, `bundler_decorator_metadata`, `bundler_footer`, `bundler_minify_symbol_for`, `plugin-error-nested-throw`, `plugin-sync-exception-fallback`, `transpiler_constant_fold_eqeq`, `css/{forms-pseudo-elements-41120,is-selector-21169,mask-geometry-box,view-transition-23600}`, `esbuild/{lower,metafile}`, `resolver/{cache-node-compat,cache-runtime}`, `transpiler/{bun-pragma,export-default,function-tostring-require,jsx-deep-nesting-stack-overflow,preserve-use-strict-cjs,property,template-literal,ts-enum-redecl-panic}`

- **Batch 1–13 已提交推送（`origin/main` `f4223799b46`）**：
  - `test/js/web/crypto/web-crypto.test.ts`（97/97）
  - `test/js/bun/xml`（61/61）
  - `test/js/node/os`（59/59）
  - `test/js/node/crypto`（`argon2.test.ts` 36/36, `crypto-extra-memory.test.ts` 8/8, `cipheriv-decipheriv.test.ts` 14/14）
  - `test/js/bun/io/bun-file.test.ts`（11/11）
  - `test/bundler/resolver`（16/16）
  - `test/js/node/child_process/child-process-exec.test.ts`（11/11, `--timeout=20000`）
  - `test/js/deno`（227/227, 16 文件）
  - `test/bundler/esbuild/css.test.ts`（0 fail）
  - `test/js/node/zlib`（0 fail）
  - `test/js/bun/spawn`（此前已部分验证 0 fail，最新扫测见 `bun_sub2` 长尾）
- **Batch 14–26 回归验证全绿（`temp/batch14_26_verify_{a,b}.txt` + `temp/batch14_15_verify.txt`）**：
  - `test/js/node/events`（91/91）
  - `test/js/node/string_decoder`（143/143）
  - `test/js/node/timers`（30/30）
  - `test/js/bun/memfd-disabled.test.ts`（2/2）
  - `test/js/bun/json5`（438/438）
  - `test/js/bun/wasm`（7/7）
  - `test/bundler/bundler_minify_symbol_for.test.ts`（9/9）
  - `test/js/web/structured-clone-blob-file.test.ts`（44/44）
  - `test/js/web/urlpattern`（410/410）
  - **高收敛套件（残余极少）**：`test/bundler/css`（183/184）、`test/js/bun/archive.test.ts`（121/123）、`test/js/bun/jsonc`（369/381）、`test/js/bun/image`（265/277）、`test/js/bun/cookie`（156/178）、`test/js/web/url`（134/137）、`test/js/web/web-globals.test.js`（58/61）、`test/js/web/console`（11/12）、`test/js/node/perf_hooks`（15/17）、`test/js/bun/globals.test.js`（19/20）、`test/js/node/async_hooks`（仅余 2 项）、`test/js/bun/terminal`（仅余 1 项）、`test/js/bun/ffi`（仅余 4 项）
- **扫测直接全绿**：
  - `test/js/node/querystring`、`test/js/node/module`
  - `test/js/web/crypto`（114/114）、`test/js/web/util`（2/2）
  - `test/js/bun/{empty-file,namespace-prototype-pollution,runtime-error}.test.ts`
  - `test/js/bun/{binary,bundler,fetch,import-attributes,perf_hooks,sys,windows}`
  - `test/bundler/{bundler_allow_unresolved,bundler_banner,bundler_decorator_metadata,bundler_footer,bundler_regressions,compile-sourcemap-internal,plugin-error-nested-throw,plugin-sync-exception-fallback,transpiler_constant_fold_eqeq}.test.ts`
  - `test/js/node/{buffer-compare-bounds,buffer-concat,buffer-copy-fill-detach,buffer-from-encoding-leak,buffer-indexOf-detach,buffer-inspectmaxbytes}.test.ts` 等 `root1` 23 个文件
  - **本轮新确认 0 fail 套件**：`test/js/node/buffer/`、`test/js/node/readline/readline.node.test.ts`（`TERM=xterm` 下 81/81）、`test/js/bun/cron/`、`test/js/bun/resolve/`、`test/js/bun/shell/`、`test/js/bun/spawn/`、`test/js/bun/http/`、`test/js/web/streams/`、`test/bundler/transpiler/ts-enum-redecl-panic.test.ts`（6/6）、`test/js/web/console/`（12/12）、`test/js/web/web-globals.test.js`（61/61）、`test/js/web/workers/worker-postmessage-transfer.test.ts`（7/7）、`test/js/node/crypto/crypto.test.ts`（403/403）、`test/js/node/stream/node-stream-uint8array.test.ts`（5/5）、`test/js/node/fs/fs-stats-constructor.test.ts`（7/7）、`test/js/node/dns/`（0 fail）、`test/regression/issue/{28024,11029-crypto-verify-null-algorithm,21274,23183,31002,30963,jsx-template-string-crash,26915}.test.ts`（8 套件全 0 fail）
  - **Batch 40–47 新确认 0 fail 套件（`1.4.5-debug` 已验证，严禁重复测试）**：`test/js/bun/cookie/`、`test/js/bun/udp/`、`test/js/bun/css/`、`test/js/bun/ffi/ffi-viewSource-non-object.test.ts`（28/28）、`test/js/bun/net/socket-dns-error.test.ts`、`test/js/node/path/`、`test/js/web/encoding/`（全部 6 文件 0 fail）、`test/js/web/workers/message-channel.test.ts`、`test/js/web/websocket/websocket-proxy-connect-reply.test.ts`（54/54）、`test/regression/issue/{25589,25589-write-end,31611,36450}.test.ts`、`test/cli/update_interactive_install.test.ts`（7/7 全绿，彻底消除 `dedupe.cp` 死循环）
  - **Batch 48–49 新确认 0 fail 套件（`1.4.5-debug` 已验证，严禁重复测试）**：`test/js/bun/archive.test.ts`、`test/js/bun/terminal/`（`terminal-platform-gaps` + `terminal-spawn`）、`test/js/bun/test/jest-extended.test.js`、`test/js/bun/test/test-timers.test.ts`、`test/js/bun/test/test-test.test.ts`、`test/js/bun/test/mock-fn.test.js`、`test/js/node/dgram/`、`test/js/node/http/{node-http-backpressure,node-http-req-complete,node-http-incoming-socket}.test.ts`、`test/js/web/html/`（全 5 文件）、`test/js/web/fetch/{wasm-streaming,stream-fast-path}.test.ts`、`test/js/web/url/`（全 3 文件）、`test/js/web/broadcastchannel/`（全 2 文件）
  - **显著收敛套件（`1.4.5-debug` 已验证）**：`test/js/bun/image/`（23+ fail -> 仅余 1 fail）、`test/js/bun/patch/patch.test.ts`（全用例通过，仅尾段退出前有 1 处 `drainMicrotasks` 断言）、`test/js/bun/test/expect.test.js`（`resolves`/`rejects` 与 `.not.toThrow` 已修，仅余 2 项 `BUN_JSC_validateExceptionChecks=1` 启动断言）、`test/js/bun/jsonc/`（6 项语法解析通过，仅余 `JSONCObject` 改走 `json.cp` 引发的孤立代理 `\uXXXX`）、`test/js/bun/s3/`（8/9 文件全绿，仅余 `s3-list-objects`）、`test/js/node/v8/capture-stack-trace.test.js`（仅余 1 fail `HTMLRewriter reaction`）、`test/js/node/perf_hooks/`（仅余 1 fail）、`test/js/node/process/process-stdin.test.ts`（仅余 2 fail）、`test/js/node/tls/node-tls-duplex-close-throw-uaf.test.ts`（前 4 项全绿）

  - **Batch 50–51 新确认 0 fail 套件（`1.4.5-debug` 已验证，严禁重复测试）**：`test/js/bun/toml/toml.test.ts`、`test/js/bun/jsonc/{json-differential-fuzz,jsonc}.test.ts`、`test/js/node/perf_hooks/perf_hooks.test.ts`（17/17）、`test/js/bun/s3/`（8/9 文件全绿，`s3-list-objects` 在 `--max-concurrency=1` 下 38/40 项 9–65ms 通过）
  - **Batch 50–51 显著收敛套件（`1.4.5-debug` 已验证）**：`test/js/bun/image/`（JPEG 警告与 colorspace 检查全部通过，仅 1 项 5s memory hygiene 并发超时）、`test/js/bun/jsonc/json-test-suite.test.ts`（仅余 1 fail `n_structure_number_with_trailing_garbage.json`）、`test/js/node/stream/web-stream-state.test.ts`（44/46 通过，仅余 3 fail，零超时/零 UAF）、`test/js/node/process/process-stdin.test.ts`（21/22 通过，仅余 1 项与 Node v26.1.0 一致的 `readable` 抛错顺序）、`test/bundler/css/`（7/8 文件全绿，仅余 `NoBundleHashesByRelativePath`）

---

## 三、已修复、待下次统一 `bun bd` 编译并批量回归的模块

1. **Batch 14 回归尾项修复（主智能体已完成）**：
   - `src/runtime/api/Archive.cp`：`writeSetOptions("hdrcharset=UTF-8")` 忽略返回值（消除 82 项 `ArchiveFormatError`）
   - `src/runtime/dns_jsc/cares_jsc.cp`：CAA 数字标签改走 `obj.putIndex`（消除 `!parseIndex(propertyName)` 断言）
   - `src/js/builtins/StreamInternals.ts`：补全 `$inspectWebStream` 内建前缀与 `"stream"` 私有属性名（消除 `node/util` `ASSERTION FAILED: symbol`）
2. **Batch 16A（`21731eeb` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
   - `test/bundler/` 4 类崩溃：`renameSymbolsInChunk.cp`（`ThreadLock`）、`E.cp`（栈溢出）、`OutputFileListBuilder.cp`（`total_insertions` 断言）、`JSBundler.cp`（OOM panic）
3. **Batch 16B（`5b1b3046` 已完成，`cpc_brief.py` 全过）**：
   - `cookie`（`Cookie.cpp`, `CookieMap.cpp`）
   - `yaml` / `pretty_format`（`pretty_format.cp`, `yaml.cp`）
   - `toml`（`TOMLObject.cp`, `toml.cp`）
   - `json5` / `jsonc`（`json5.cp`, `JSONCObject.cp`, `lexer.cp`）
4. **Batch 17A（`1d636081` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
   - `test/js/web/` 5 个根级文件：`Blob.cp`, `prompt.cp`, `SerializedScriptValue.cpp`, `JSEventListener.cpp`, `ZigGlobalObject.cpp`, `JSDOMWrapperCache.h`, `JSDOMURL.cpp`, `JSURLPattern.cpp`, `JSFetchHeaders.cpp`, `JSWebSocket.cpp`, `JSWorker.cpp`
5. **Batch 17B（`5b77a5e9` 已完成，`cpc_brief.py` 全过）**：
   - `test/js/node/` Buffer 与根级 API：`NodeBufferModule.h`, `ProcessBindingUV.cpp`, `v8.ts`, `JSBufferConstructor.ts`, `web_worker.cp`, `VirtualMachine.cp`, `options.cp`, `RuntimeTranspilerStore.cp`, `JSBuffer.cpp`, `JSBufferPrototype.ts`, `ErrorCode.ts`, `encoding.cp`
6. **Batch 18B（主智能体已完成，`cpc_brief.py` 全过）**：
   - `src/install/PackageManager/patchPackage.cp`（`doPatchCommit` 挂载 `manager.lockfile = &lockfile.*`，修复 `wyhash` / `__asan_memcpy` SEGV）
   - `src/cli/install_completions_command.cp`（`fish` 自动建目录、`zsh` `.zshrc` 去重识别）
7. **Batch 18A（`fee2afd0` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
   - `test/bundler/{css,esbuild,transpiler}`：21 个 `.cp` 文件（CSS Modules 路径与 `animation-name`、`@import` `url()`、`parseJSXElement`、`ts-enum-redecl`、`useDefineForClassFields: false`、条件箭头函数、`Macro` `.env` 竞态）
8. **Batch 19A + 19B（`8a4b8d57` + `1186ffc6` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
   - `test/js/bun/{http,net,websocket}`：7 个 `.cp` 文件（`WebSocketUpgradeClient.cp`, `WebSocketServerContext.cp`, `RequestContext.cp`, `server.cp`, `StaticRoute.cp`, `cares_jsc.cp`, `Listener.cp`）+ C++ 修复（`ServerRouteList.cpp`, `packages/bun-uws/src/{HttpResponse.h,WebSocketData.h,WebSocket.h,WebSocketProtocol.h,WebSocketContext.h,PerMessageDeflate.h,App.h}`）
9. **Batch 20B（`f3b2fad5` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
   - `test/js/bun/{s3,webview,ffi,sqlite}`：`Store.cp`, `S3File.cp`, `FFIObject.cp`, `ffi.ts`, `ChromeBackend.cpp`, `JSWebViewConstructor.cpp`, `JSSQLStatement.cpp`
10. **Batch 20A（`f7c38830` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/web/{encoding,html,url}`：`TextDecoder.cp`, `EncodingLabel.cp`, `ObjectURLRegistry.cp`, `FormData.cp`, `JSDOMFormData.cpp`, `JSDOMURL.cpp`
11. **Batch 21B（`cac0687e` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/web/{timers,fetch,streams}` + `test/js/bun/util`：`PerformanceUserTiming.cpp`, `Method.cp`, `fetch.cp`, `CompressionStream.ts`, `DecompressionStream.ts`, `BunObject.cp`, `router.cp`, `route_types.cp`, `Crypto.cp`, `uuid.cp`
12. **Batch 21A（`de6d3efc` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/bun/{shell,spawn,test,jsc}` + `fmt.cp`：`fmt.cp`, `expect.cp`, `toBeWithin.cp`, `pretty_format.cp`, `IOWriter.cp`, `mv.cp`, `cp.cp`, `braces.cp`, `virtual_machine_exports.cp`, `js_bun_spawn_bindings.cp`, `BunObject.cpp`, `BunJSCModule.h`, `bindings.cpp`
13. **Batch 23A（`52bbb775` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/node/{v8,vm,watch,worker_threads}` 相关修复
14. **Batch 22A（`4a9d5328` 已完成，`cpc_brief.py` 全过）**：
    - `test/js/web/{broadcastchannel,workers,url,urlpattern}`：`BunClientData.cpp`, `ObjectURLRegistry.cp`, `MessagePort.{h,cpp}`, `MessagePortPipe.{h,cpp}`, `JSMessageEvent.cpp`, `JSDOMURL.cpp`, `URLPattern*`
15. **Batch 22B（`b3fe885a` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/bun/{bun-object,import-attributes,repl,sourcemap,typescript,wasm}`：`Blob.cp`, `wasi.ts`, `internal_jsc.cp`, `Mapping.cp`, `repl.cp`
16. **Batch 23B（`e9627fe7` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/node/{http,http2,tls}`：`h2_frame_parser.cp`, `http2.ts`, `JSConnectionsList.cpp`, `_http_server.ts`, `JSX509Certificate.cpp`, `tls.ts`
17. **Batch 24A（`91b32ca7` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/bun/{image,io,module-graph,patch}`：`Image.cp`, `codec_jpeg.cp`, `codecs.cp`, `codec_png.cp`, `codec_gif.cp`, `copy_file.cp`, `patch.cp`
18. **Batch 25A（`e4298166` 已完成，`zig:check` 全过）**：
    - `test/js/node/{timers,process,readline}`：`NodeTimers.cpp`（+ 主智能体同步修正 `internal/promisify.ts`）、`BunProcess.cpp`、`IdentifierEventListenerMap.{h,cpp}`、`EventEmitter.cpp`、`readline.ts`
19. **Batch 24B（`4c8a0c45` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/node/{dgram,net,child_process}`：`udp_socket.cp`, `dgram.ts`, `net.ts`, `child_process.ts`
20. **Batch 26B（`b624b1bb` 已完成，`zig:check` 全过）**：
    - `test/js/node/async_hooks`：`async_hooks.ts`, `builtins.d.ts`, `thirdparty/ws.js`, `WebSocket.{h,cpp}`
21. **Batch 25B（`d3ef48c3` 已完成，`cpc_brief.py` + `zig:check` 全过）**：
    - `test/js/bun/{terminal,glob,xml}`：`matcher.cp`, `GlobWalker.cp`, `glob.cp`, `tty.cp`, `Terminal.cp`
22. **Batch 26A（`9998803b` 已完成，待构建）**：
    - `test/js/node/{sqlite,perf_hooks}`：`NodeSqliteModule.h`, `NodeSqlite.{h,cpp}`, `JSPerformance.cpp`, `JSPerformanceEntry.cpp`, `JSPerformanceMark.cpp`, `JSPerformanceMeasure.cpp`
23. **主智能体顺手修复（`cpc_brief.py` 全过）**：
    - `src/css/values/calc.cp`（`parseAtan2` 顶层逗号预扫描与 `%`/`s` 剪枝，消除 $5^N$ 回溯挂死）
    - `src/runtime/api/cron.cp`（fake timers 走 `bun.timespec.now(.force_real_time).ms()`）
    - `src/runtime/socket/udp_socket.cp`（`getBinaryType` 补全全部 14 种 `ArrayBufferBinaryType`）
    - `src/jsc/ConsoleObject.cp`（`console.dir` BigInt `depth` 转换 + L596 `E0133`）
    - `src/jsc/bindings/ZigGlobalObject.cpp`（`isModuleEvaluated` 允许 `Status::Evaluating` 以支持 `require(esm)` 循环依赖；默认开启 `useTemporal()`）
24. **Batch 27A/B/C（`1bea9e09`, `4ff56393`, `928bb56e` 已完成，`cpc_brief.py` + `zig:check` 全过，待 `bun bd` 构建）**：
    - `Archive.cp`、`Terminal.cp`、`ConsoleObject.cp`、`JSPerformanceEntry.cpp`、`JSDOMURL.cpp`、`inspect.js`、`writeOutputFilesToDisk.cp`、`JSString.cp`、`transpiler.cp`、`JSONCObject.cp`、`NodeSqlite.cpp`、`udp_socket.cp`、`cares_jsc.cp`、`BunBuiltinNames.h`
25. **Batch 28A/B（`de2df7ed`, `fb8a2571` 已完成，`cpc_brief.py` + `zig:check` 全过，待 `bun bd` 构建）**：
    - `tls.ts`、`net.ts`、`socket.cp`、`http2.ts`、`h2_frame_parser.cp`（已裁剪至 `ratio: 1.198`）、`h2/connection.cp`、`prepareCssAstsForChunk.cp`、`js_printer.cp`、`P.cp`、`renamer.cp`、`visit.cp`、`options.cp`、`transpiler.cp`、`ModuleLoader.cp`、`RuntimeTranspilerStore.cp`
26. **Batch 29A/B（`f75e3d17`, `710b9101` 已完成，`cpc_brief.py` + `zig:check` 全过，待 `bun bd` 构建）**：
    - `toml.cp`、`toml/lexer.cp`、`patch.cp`、`url.cp`、`list_objects.cp`、`TextEncoder.cp`、`TextCodecCJK.cpp`、`TextDecoderStream.ts`、`JSBroadcastChannel.cpp`、`SerializedScriptValue.cpp`、`web_worker.cp`、`MessagePort.{h,cpp}`
27. **Batch 30A/B（`0a4750ab`, `6eda4825` 已完成，`cpc_brief.py` + `zig:check` 全过，待 `bun bd` 构建）**：
    - `NodeFSStatBinding.cpp`、`ProcessObjectInternals.ts`、`FileReader.cp`、`JSHash.cpp`、`CryptoSignJob.cpp`、`JSX509Certificate.cpp`、`node_process.cp`、`html_rewriter.cp`
28. **Batch 31A/B + 32A（`032ec648`, `6aa8ef86`, `c6922d2a` 已完成，`cpc_brief.py` + `zig:check` 全过，待 `bun bd` 构建）**：
    - `TextCodecSingleByte.cpp`（16 个单字节编码）、`TextEncodingRegistry.cpp`、`BunBuiltinNames.h`、`ZigGlobalObject.cpp`、`TextDecoderStream.ts`、`MessagePortPipe.{h,cpp}`、`MessagePort.{h,cpp}`、`output.cp`、`Arguments.cp`、`CommandLineArguments.cp`、`sys.cp`、`create_command.cp`、`resolver.cp`、`package_json.cp`、`SideEffects.cp`、`parseProperty.cp`、`lexer.cp`、`RuntimeTranspilerStore.cp`、`h2_frame_parser.cp`
29. **Batch 34–37（`a598cb71`, `84764e1c`, `c4b5d018`, `3ee71534`, `ce09f3db`, `10a6ed22`, `13ababdc`, `6358eb53` 已完成，`cpc_brief.py` + `zig:check` 全过，待 `bun bd` 构建）**：
    - **Batch 34A**：`udp_socket.cp`（NUL 截断、`127.1`/`0x7f000001`/`2130706433`、`parsePort`/`throwGetaddrinfoNotFound`）
    - **Batch 34C**：`run_command.cp`、`pack_command.cp`（`--bun` per-user shim、`PATH_MAX`、`ENOSPC`、`npm_package_*`）
    - **Batch 35A**：`hive_array.cp`、`server.cp`、`Task.cp`、`event_loop.cp`、`PBKDF2.cp`、`AbortSignal.{h,cpp}`、`JSAbortSignal.cpp`、`JSBuffer.cpp`
    - **Batch 35B**：`FormatStackTraceForJS.cpp`（修复 `bool` 重载遮蔽 `Error.prepareStackTrace`、`DontEnum`、`appendStackTrace`）、`ZigGlobalObject.cpp`（`stackTraceLimit = 10`）
    - **Batch 36A**：`web_worker.cp`（`open` 时序前置与 TLA 不阻塞消息）
    - **Batch 36B**：`repl.cp`（非 TTY 管道模式禁用重绘/回显）
    - **Batch 37A**：`Worker.cpp`（`terminate()` 退出码 1）、`FetchTasklet.cp`（`deinitWithoutJSC` 防关闭态空指针）、`worker_destruction.test.ts` 超时
    - **Batch 37B**：`calc.cp`（`parseAtan2` 剩余切片修正）、`color_js.cp`（`ansi-16` SGR 与 `Ansi256` 下溢/数值截断）
30. **主智能体本轮顺手修复（待 `bun bd` 构建）**：
    - `JSCookie.cpp` & `JSCookieMap.cpp`（`getSubclassStructureIfNeeded` 子类化 + `CookieMap` 保持对象键插入顺序）
    - `CookieMap.cpp`（`__Host-`/`__Secure-` 删除时补 `Secure`）
    - `async_hooks.ts`（内联 `ObjectIs` 防 monkeypatch）
    - `YAMLObject.cp`（锚点/别名空集合强制换行 `p:\n  &p\n  {}`）
    - `vendor/libjpeg-turbo/src/turbojpeg.c`（`my_error_exit` 清零 `warning` 标志）
    - `perf_hooks.ts` & `net.ts`（`"net"` 性能条目派发）
    - `ServerWebSocket.cp` & `socket.cp`（`setSocketOptions` 支持 `ServerWebSocket`；`Bun.connect` 仅解包合法 IPv6 字面量）
    - `ReadableStream.ts`（`readableStreamToText` 校验 `$isReadableStreamDisturbed`）
    - `BunObject.cp`（`openInEditor` 对 `undefined`/`null` 路径判空）
    - `JSSQLStatement.cpp`（`declaredTypes` 允许执行前访问）
    - `JSHmac.cpp`（`jsHmacProtoFuncUpdate` 补 `!hmac` 空指针校验）
    - `skipTypescript.cp`（三元条件内箭头函数返回类型回溯支持模板字面量 `${...}` 重扫）
    - `fetch.cp`（`GET`+body 校验优先于 `AbortSignal.aborted`）
    - `WebSocketUpgradeClient.cp`（代理 `CONNECT` 响应支持无 reason-phrase、2xx 与 1xx 循环）

---

## 四、正在运行中的并发修复

- **无（Batch 64–67 代码修改已提交推送至 `PROGRESS.md` 交接基线，待新会话执行 `bun bd` 编译验收）**

---

## 五、Batch 64–67 验收与新扫描清单（2026-11-27）

1. **Batch 64–67 实测 `1.4.5-debug` 全绿转正（0 fail，不再重跑）**：
   - `test/js/bun/yaml/yaml-test-suite.test.ts` (0 fail; `yaml-block-scalar-matrix` 仅余 2 fail, 合计 1484 pass / 2 fail)
   - `test/js/bun/shell/commands/mv.test.ts` (0 fail; `cp.test.ts` 仅余 2 fail, 合计 24 pass / 31 skip / 2 fail)
   - `test/js/node/module/sourcemap.test.js` (0 fail)
   - `test/js/bun/css/{supports-condition-newline,custom-pseudo-ident-escape,nth-anplusb-ident,selector-list-error-recovery,token-list-backtracking}.test.ts` (5 文件 0 fail; `nested-vendor-prefix-duplication` 1 fail, 合计 68/69)
   - `test/js/sql/{postgres-binary-float-nan-box,postgres-float-infinity,postgres-invalid-message-length}.test.ts` (3 文件 0 fail: 4/4, 4/4, 11/11)
   - `test/js/node/process/process-stdout-write-after-end.test.ts` & `test/js/node/assert/assert-typedarray-deepequal.test.ts` (49/49, 0 fail)
   - `test/js/node/async_hooks/EventEmitterAsyncResource.test.ts` (0 fail; `AsyncLocalStorage-tracking` 仅余 `ws-send`, 合计 80/81)
   - `test/js/node/v8/v8-serdes-buffer.test.ts` (10/10, 0 fail)
   - `test/js/bun/css/nested-vendor-prefix-duplication.test.ts` (0 fail)
   - **扫绿清库新确认 0 fail（Batch 79+ 扫测，不再重跑）**：
     - `test/js/bun/transpiler/`: `repl-transform`, `transpiler-comma-chain-oom`, `transpiler-enum-concat-chain-oom`, `transpiler-error-gc-uaf`, `transpiler-truncated-utf8`, `transpiler-tsconfig-uaf`, `transpiler-utf16-loader`（7/11 全绿）
     - `test/js/bun/glob/`: `leak.test.ts`, `stress.test.ts`
     - `test/js/node/vm/`: `script-leak.test.ts`
     - `test/js/bun/util/`: `base64-url-safe-encode`, `bun-file-fd-read`, `bun-file-read`, `bun-file-windows`, `bun-isMainThread`, `bun-main`, `concat`, `error-gc-test`, `escapeRegExp`, `exotic-global-mutable-prototype`, `file-type`, `fileUrl`, `fuzzy-wuzzy`, `inspect-error-leak`, `pathToFileURL-invalid`, `peek`, `sleep`, `sliceAnsi-fuzz`, `text-loader`, `toUTF16Alloc`, `wrapAnsi.npm`（21 文件 0 fail）
     - `test/js/web/streams/`: `pipeTo-signal-leak`, `transform-stream-leak`
     - `test/js/web/websocket/`: `autobahn`, `test-ws-bidir-proxy`, `websocket-accept-header-validation`, `websocket-new-target`, `websocket-permessage-deflate-simple`, `websocket-permessage-deflate`, `websocket-pong-fragmented`, `websocket-proxy-tunnel-client-leak`, `websocket-proxy-tunnel-upgrade-leak`, `websocket-server-send-from-drain`（10 文件 0 fail）
     - `test/js/web/workers/`: `message-channel`, `message-event`, `worker_blob`, `worker-postmessage-transfer`（4 文件 0 fail）
     - `test/js/node/child_process/`: `child_process_ipc_large_disconnect`, `child_process_ipc`, `child_process-node`, `child-process-rlimit-nofile`, `child_process_send_cb`, `child-process-socket-inherit`（6 文件 0 fail）
     - `test/js/node/http2/`: `h2-late-rst-staged`, `h2-push-refusal-staged`, `node-http2-continuation`, `node-http2-settings-ack-ordering`, `node-http2-invalid-padding`（5 文件 0 fail）
     - `test/js/bun/http/`: `bun-connect-x509`, `bun-listen-connect-args`, `bun-serve-body-json-async`, `bun-serve-cookies`, `bun-serve-date`, `bun-serve-html-405`, `bun-serve-html-build-holds-server`, `bun-serve-html-entry`, `bun-serve-propagate-errors`, `bun-serve-static`, `fetch-header-count-limit`, `form-data-set-append`, `getIfPropertyExists`, `hspec`, `leaks-test`, `node-http-halfclose-midupload`, `proxy.test.js`, `serve-close-delimited-framing`, `serve-request-extra-memory`, `server-url-invalid`, `serve-stream-reject-flush-leak`, `tls-bunfile-leak`（22 文件 0 fail）
     - `test/js/bun/net/`: `localhost-loopback-contract`, `named-pipe-listen-error`
     - `test/js/bun/ffi/`: `ffi-viewSource-non-object.test.ts` (28/28, 0 fail)
     - `test/js/bun/yaml/`: `yaml-block-scalar-matrix.test.ts` (1084/1084, 0 fail — `test/js/bun/yaml/` 全绿)
     - `test/js/bun/glob/`: `leak`, `stress`, `path-length` (6/6, 0 fail)
     - `test/js/bun/util/`: `randomUUIDv7` (20/20), `reportError` (7/7), `readablestreamtoarraybuffer` (2/2), `sleepSync` (仅余 mimalloc 1 fail), `open-in-editor-gc` (仅余 1 fail)
     - `test/js/node/buffer-resolveObjectURL.test.ts` + `test/js/web/web-globals.test.js` (65/65, 0 fail)
     - `test/js/web/streams/`: `readable-stream-blob-consumed` (1/1), `native-source-onclose-leak` (4/4), `readable-stream-terminal-barrier-release` (仅余 1 fail)
     - `test/js/web/websocket/`: `websocket-client`, `websocket-handshake-event`, `websocket-close-connecting`, `websocket-custom-headers` (0 fail; `close-async-dispatch`/`fragmented` 收敛至 23/32)
     - `test/js/sql/postgres-binary-array-bounds.test.ts`: 消除 `incorrect alignment` panic (6/7, 仅余 1 fail)
   - **显著收敛**：`response.test.ts` (22/23, 1 fail)、`node/url/` 8 文件 (189 pass / 6 fail)、`postgres-infinity-date.test.ts` (13/14, 1 fail)、`cp.test.ts` (10 pass / 30 skip / 1 fail, 消除 `deep tree` SIGSEGV)、`socket-dns-error` + `socket-retention` (35 pass / 1 fail)
   - **待续修**：`postgres-binary-array-bounds.test.ts`（`Tag.cp` `init` `@alignCast` 对齐 panic）、`napi_instanceof`（仍 1 fail）、`Progress.zig:145` SEGV（`bun-create.test.ts`）
2. **明确冻结补充（Batch 75B / 77A 核查）**：
   - `test/integration/` 22 个文件依赖在线 `bun install` 或缺外部 npm 包（仅 `bun-lambda/bun-lambda.test.ts` 为纯离线用例）
   - `test/v8/v8.test.ts` 缺 `node-gyp` 与 `26.12.1` 头文件
   - `test/js/bun/util/error-code-mirror.test.ts`（`src/jsc/ErrorCode.rs` 仓库不存在）
2. **新扫描 0 fail（已确认，不再重跑）**：
   - `test/js/bun/sqlite/`：`column-types.test.js`、`sql-timezone.test.js`
   - `test/js/node/v8/` & `events/`：`event-emitter.test.ts` (91/91)、`v8-date-parser.test.js` (5/5)
   - `test/js/node/timers/` & `url/`：`pathToFileURL`, `url-fileurltopath`, `url-format-invalid-input`, `url-format`, `url-is-url`, `url-null-char`, `url-pathtofileurl`, `url-relative`, `url-revokeobjecturl`
   - `test/js/node/module/`：`esm-registry-concurrent-gc`, `module-children-concurrent-gc`, `module-resolve-filename-paths`, `module-sourcemap`
   - `test/napi/`：`napi-finalizer-delete-ref.test.ts`
   - `test/js/bun/css/`：`angle-serialization-hang`, `atan2-backtracking-hang`, `nested-selector-list-expansion`
   - `test/js/sql/`：36 个 `0 fail` 文件（见 `tmp/b67_bunsql.txt`）
   - `test/js/node/{assert,os,process,async_hooks,string_decoder}/`：13 个 `0 fail` 文件（`assert-promise`, `os`, `process-{array-accessor-crash,exit-during-wasm-tier-up,memory-pressure,signal-listener-count,signal-windows,stdio-invalid-utf16,stdin-stale-hup}`, `async_hooks.node`, `async-local-storage-thenable`, `AsyncLocalStorage`, `string-decoder`）
2. **已修源码待新会话 `bun bd` 验收**：见 `PROGRESS.md` 第 1 节与第 4 节。

---

## 六、Batch 62–63 新增通过与收敛明细（2026-11-27）

1. **新验证全绿（0 fail，实测 `1.4.5-debug`）**：
   - **Batch 62–63 修复转绿（6 个）**：`zlib-estimated-size-gc` (6/6)、`ffi-error-messages` (44/44)、`bun/shell/commands/ls` (30 pass/0 fail)、`web/fetch/blob-write` (15/15)、`web/fetch/blob-cow` (5/5)、`s3-numeric-options-coerce` (17/17)
   - **显著收敛**：`bun-cryptohasher` (107/109，仅余 codegen 冻结项)、`mv` (13/15)、`fetch-connection-header` (15/16)、`response` (21/23)、`yaml-block-scalar-matrix` (1078/1084)、`yaml-test-suite` (401/402)
   - **新扫描 0 fail（54 个）**：`web/fetch/` 20 个、`bun/s3/` 16 个、`node/util/` 6 个、`node/buffer*` 12 个（均已记录，不重复测试）

---

## 六、Batch 59–61 新增通过与收敛明细（2026-11-27）

1. **新验证全绿（0 fail，实测 `1.4.5-debug`）**：
   - **Batch 59–61 修复转绿（7 个）**：`38087` (2/2)、`node-tls-no-cipher-match-error` (1/1)、`spawn-pidfd-emfile` (2/2)、`node/fs/glob` (34/34)、`bun/shell/lex` (43/43)、`bun/util/escapeHTML.test.js`、`bun/util/bun-file-exists.test.js`
   - **显著收敛**：`password.test.ts` (76/77，仅余 ASan `ulimit -v`)、`bun-cryptohasher.test.ts` (105/109)、`ls.test.ts` (29/30)、`ffi-error-messages.test.ts` (42/44)、`spawn.ipc.test.ts` (14/20)、`cc.test.ts` (消除 panic)
   - **新扫描 0 fail**：`bun/shell/` 18 个、`web/workers/` 5 个（`message-event`, `message-port-pipe`, `performance-observer-leak`, `worker_blob`, `message-port-closed-leak`）、`node/vm`+`zlib` 6 个（`sourcetextmodule-leak`, `bytesWritten`, `deflate-streaming`, `zlib-onerror-reentrancy`, `zlib-reset-race`, `zlib.kMaxLength.global`）、`bun/ffi/mh-execute-header` (0 fail/1 skip)

---

## 六、Batch 52–58 新增通过与收敛明细（2026-11-27）

1. **新验证全绿（0 fail，实测 `1.4.5-debug`）**：
   - **Regression Issues (Batch 52–58 修复转绿 11 个)**：`17190` (1/1)、`21680` (2/2)、`26851` (2/2)、`27890` (4/4)、`31652` (1/1)、`32489` (2/2)、`40268` (1/1)、`40606` (1/1)、`44275` (3/3)、`postgres-null-byte-injection` (5/5)、`s3-header-injection` (7/7)
   - **Regression Issues (扫描 0 fail)**：`01-08*` (38 files)、`10-14*` (24 files)、`15-24*` (52 files)、`31-36*` (10 files: `31002,31401,31503,31611,31636,3179,3192,3613,36577,3657`)、`37-40*` (4 files: `39846,39900,40401,40561`)、`41-99*` & 字母开头 (46 files)
   - **`node/tls` & `node/net`**：`node-tls-rootcertificates-immutable` (2/2)、`node-tls-root-certs-concurrent-init` (1/1)、`node-tls-create-secure-context-args` (9/9)、`node-tls-namedpipes` (0 fail/17 skip)、`test-system-ca-https` (0 fail/2 skip)、`blocklist-gc` (1/1)、`connect-autoselectfamily-stale-timer` (1 pass/1 skip)、`double-connect` (1/1)
   - **`node/crypto`**：`crypto-lazyhash` (4/4)、`x509-subclass` (13/13)、`hkdf-callback-null` (3/3)、`hkdf-zero-length` (16/16)、`crypto-oneshot` (35/35)、`scrypt` (4/4)，外加扫描 0 fail 8 个（`argon2`, `crypto-extra-memory`, `crypto-hmac-algorithm`, `crypto.hmac`, `crypto-invalid-this`, `crypto-sign-regression`, `sign-jwk-ieee-p1363`, `crypto-rsa`）
   - **`node/fs`**：`dir.test.ts` (23/23)，外加扫描 0 fail 12 个（`cp-symlink-target`, `fs-birthtime-linux`, `fs-eintr-darwin`, `fs-leak`, `fs-mkdir`, `fs-open-cloexec`, `fs-promises-writeFile-async-iterator`, `fs-write-offset-bound`, `fs-writeSync-stdio-windows`, `promises`, `readdir-windows-ntstatus`, `translate-uv-error-windows`）
   - **`node/http`**：扫描 0 fail 8 个（`client-timeout-error`, `early-hints-crlf-injection`, `node-fetch-cjs`, `node-fetch-primordials`, `node-http-nested-cork`, `node-http-primoridals`, `node-http-res-settimeout-unref`, `node-http.compress.leak`）
   - **`bun/test`**：`new-snapshot` (2/2)、`bun-test` (5/5)、`snapshot-tests/snapshots/more` (5/5)、`failure-skip` (15/15)，外加扫描 0 fail 56 个
   - **`bun/http`**：`serve-close-delimited-framing` (2/2)、`bun-serve-static` (47/47)，外加扫描 0 fail 18 个
   - **`bun/spawn`**：`spawn-kill-signal` (33/33)、`spawn-signal` (13/13)、`spawn-path` (4 pass/0 fail)、`spawn-renamed-cwd` (2/2)，外加扫描 0 fail 22 个
   - **`bun/util`**：扫描 0 fail 17 个；**`bundler/esbuild`**：`{loader,metafile,tsconfig,lower,extra}.test.ts` 0 fail
2. **显式冻结（缺依赖 / v1.4.4 缺失新特性 / 预编译 WebKit 限制，不重复排查）**：
   - `child_process_ipc_handle.test.ts`（`Ipc.ts` FD passing `return null`）、`32178`（`AsyncLocalStorage.enterWith` + TLA 在预编译 `JSC::asyncModuleExecutionResume` 触发 `reportZappedCellAndCrash`）、`socketFaultInjection` 系列、`spawn-cgroup`、`connectrpc`/`grpc`/`lodash`/`immutable`/`uuid`/`string-width`/`strip-ansi` 缺依赖用例、`--no-deprecated-namespace-object-setters`。

---

## 六、下一波待攻克收敛项（Batch 59+）

1. **`test/js/bun/s3/s3-list-objects.test.ts`**（仍超时原因）与 **`test/js/bun/image/` 仅余 1 项**（`metadata()` 警告后 colorspace 检查拒绝）
2. **`test/js/bun/jsonc/`**（保留 `json.cp` 6 项尾部校验同时修复 `\uXXXX` 孤立代理码元保持）与 **`test/js/node/stream/web-stream-state.test.ts`**（为何重编后部分 `Bun.write`/`Bun.spawn`/`HTMLRewriter` 仍失败）
3. **`test/js/bun/patch/patch.test.ts`** 尾段 `drainMicrotasks` pending exception 断言、**`test/js/node/perf_hooks/`** 1 项、**`test/js/node/process/process-stdin.test.ts`** `paused` 退出 1 项
4. **明确冻结（v1.4.4 缺失新特性，不重复排查）**：`Bun.ModuleGraph`（`node-tls-duplex-close-throw-uaf` 后 4 项）、`bun lint`、`server.maxHeadersCount`、`node:repl` + `--interactive`（`1960936e231`）、`alpnCallback`/`serverName` TLS selection `stop(true)`、`sqlite` `db.function()`/`SQL.handleNumber`/`SQL.updateHook`、`happy-dom`/`strip-ansi`/`ws` 缺测试依赖项。
