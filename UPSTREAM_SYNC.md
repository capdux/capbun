# 上游代码库获取

## 1. 当前环境与文档现状：

- /data/dev/bun 仓内 UPSTREAM_SYNC.md、MODULE_MAP.md 与 scripts/upstream_sync.py 均完整存在；
- 原参考目录 ../bun-ref（/data/dev/bun-ref）当前不存在，本地 git 尚无 remotes/upstream/\*；
- SESSION.md 与 SESSION_H.md 的历史遗漏（含 2026-11-26 08:37 配置 upstream 与生成 scripts/upstream_sync.py
  的记录）刚才已全部按时间次序补全并推送至 origin/main（4f35bdb8a33）。

## 2. 拟执行的纯拉取与隔离对照方案（请确认后执行）：

- Step 1（仅拉取对象，零工作区覆盖）：在 /data/dev/bun 执行 git fetch upstream（仅拉取 upstream 远端分支/tag 到 .
  git/refs/remotes/upstream/\*，绝不执行 merge/rebase/checkout/reset）。
- Step 2（重建物理隔离的参考目录 /data/dev/bun-ref）：执行 git worktree add --detach ../bun-ref upstream/main（或检出 bun-v1.4.5），使 Rust 版 Bun
  源码位于独立的 /data/dev/bun-ref 目录，直接对接 scripts/upstream_sync.py（默认 --ref-repo ../bun-ref）与 MODULE_MAP.md。
- Step 3（严格保护本地源码与测试）：绝不用上游代码覆盖 /data/dev/bun/src/，后续仅按需只读对照 ../bun-ref（以及仅在明确需要时才对 test/
  做受控同步），现有 test/stats.md 与本地 CP 修复完整保留。

请确认是否立即按上述方案拉取 upstream 并创建 /data/dev/bun-ref（完整拉取以便 scripts/upstream_sync.py plan 查历史 commit。）

# CP-Bun 上游演进同步追踪表

- **基线 Tag**：`cp-v1.3.14-green` (`907c8096077`)
- **目标路线**：`#30412` (`23427dbc12f`) → `a215285063c` (935 commits) → `consolidation-step-1..7` → `bun-v1.4.0` → `bun-v1.4.1..1.4.5`

| 阶段   | 上游区间                                 | 状态              | 说明                                                                                                                                                                                                               |
| :----- | :--------------------------------------- | :---------------- | :----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Step 1 | `cp-v1.3.14-green` & `#30412` 坐标系     | **已完成**        | 已建 `../bun-ref` 只读 worktree 与 `MODULE_MAP.md` (`1217/1295` 自动匹配)                                                                                                                                          |
| Step 2 | `23427dbc12f..a215285063c` (935 commits) | **已完成**        | 已筛选 356 条有效修复；Wave 1 + Wave 2 + Wave 3 已完成全部高/中优安全、泄漏、UAF、边界与 Windows/Linux 修复移植，并通过 `zig:check` 5/5 全绿校验                                                                   |
| Step 3 | `a215285063c..bun-v1.4.0` (1097 commits) | **功能补全中**    | 高优安全修复已完成；`sql/sqlite`、`valkey/redis`、`install/pm`、`shell/spawn` 常规功能修复及测试已提交；`temp/module_map_100.md` 完成 100% 双向文件盘点；正补全 `http/fetch/ws` 与 `bundler/parser/css` 及缺失模块 |
| Step 4 | `bun-v1.4.0..bun-v1.4.5` (1196 commits)  | **Wave 1 已提交** | 已吸收 `1.4.0..1.4.1` (`net/tls/http/server/bake` + `jsc/alloc/gc`)、`1.4.2..1.4.3` (`jsc/alloc/gc`) 与 `1.4.4..1.4.5` (`zlib`/`zstd` 补丁)；待 Step 3 彻底闭合后逐版推进 `1.4.0 -> 1.4.5`                         |

## Step 2 Wave 1 已吸收修复摘要（`23427dbc12f..a215285063c`）

- **解析/构建/字符串**：`#31010` & `#31234` (`SemverQuery.cp`)、`#31861` (`VLQ.cp`)、`#31700` & `#31435` (`fmt.cp`)、`#31239` (`parseStmt.cp`)、`#31304`/`#31275`/`#31280`/`#31305` (`css/*`)、`#33102` (`ParseTask.cp`)、`#31264` (`immutable.cp`)、`#31221` (`HashedString.cp`)、`#32774` (`LineOffsetTable.cp`)、`#31177` (`vendor/mimalloc/src/threadlocal.c`)、`#30875` (`transpiler.cp`/`ThreadPool.cp`/`bundle_v2.cp`)
- **HTTP/Socket/WebCore/Crypto/S3**：`#32669` (`URLPath.cp`)、`#32661` & `#32735` (`NodeHTTPResponse.cp`)、`#34423` (`HTTPThread.cp`/`dns.cp`)、`#32702` (`http.cp`/`Headers.cp`)、`#33326` & `#33006` (`bun-usockets`/`main.cp`/`main_test.cp`)、`#32660` (`node/net.ts`)、`#33388` (`Handlers.cp`/`socket.cp`)、`#31029` (`s3/client.cp`)、`#34078` (`bsd.c`)、`#31959` (`ssl_wrapper.cp`)、`#33242` (`AsyncHTTP.cp`)、`#32597` (`Sink.cp`/`RequestContext.cp`/`generate-jssink.ts`)、`#32120` & `#31129` & `#31221` (`bun-uws`)、`#30875` (`http`/`HTTPThread`/`AsyncHTTP`/`websocket_client`/`WebSocketUpgradeClient`)、`#31283` (`CryptoHasher.cp`)、`#32758` (`JSCipherPrototype.cpp`)、`#32747` (`AbortSignal`/`JSAbortController`)、`#32590` & `#31221` (`SerializedScriptValue.cpp`)
- **SQL/SQLite/Valkey**：`#34186` (`JSSQLStatement.cpp`)、`#32464` & `#34436` & `#32769` & `#31606` & `#31175` & `#33179` & `#33238` & `#30875` & `#31221`（Postgres/MySQL 协议边界、TLS 握手防注入、日期范围校验、缓存复用）、`#31129` (`valkey_protocol.cp`)
- **Install/Shell/Glob/Patch/Archive/Timer/JSC/NAPI/Zlib**：`#33565` (`BunProcess.cpp` Linux `set*id` 防死锁)、`#31306` (`patch.cp`)、`#34131` (`napi.cpp`/`napi.cp`)、`#34140` (`NodeVMSourceTextModule`/`JSWorker`/`JSFFIFunction`/`Blob.cp`)、`#33131` (`Timer.cp`/`WTFTimer.cp`/`FakeTimers.cp`)、`#33145` & `#31129` & `#31221` (`resolve_path.cp`/`GlobWalker.cp`/`matcher.cp`)、`#32986`/`#32617`/`#33186`/`#33269`/`#32754`/`#31367`/`#34351`/`#31602`/`#32182`/`#32848`/`#31221` (`PipeReader`/`rm`/`seq`/`pm_pkg`/`subproc`/`Expansion`/`macho`/`install`/`TarballStream`/`PackageManager`/`bin`/`repository`/`bun.lock`/`libarchive`)、`#34035` (`DevServerSourceProvider.h`)、`#31646` (`BunClientData`)、`#31624` (`NodeVMSourceTextModule`)、`#31789` (`FormatStackTraceForJS`)、`#32671` (`MarkdownObject.cp`)、`#30875` (`ManagedTask.cp`/`event_loop.cp`)、`#31221` (`node_zlib_binding.cp`/`NativeBrotli`/`NativeZlib`/`NativeZstd`)

### 2026-11-26 Step 3 功能补全 + `bun-v1.4.0` 新增模块 Batch 1~3 + 测试同步

- **Step 3 `http/fetch/ws`（13 `.cp` + `NodeHTTPParser.cpp/.h` + `http2.ts` + 测试）**：`#39605`/`#36309`/`#37438`/`#37530`/`#36539`/`#36370`/`#36982`/`#36243`/`#36454`/`#36750`/`#36499`/`#39465`/`#32662`/`#35855`/`#35093`/`#38044`/`#36574`/`#39391`/`#32832`
- **Step 3 `bundler/parser/css`（28 `.cp` + `ModuleLoader.cpp`/`bindings.cpp` + 18 tests）**：`#39430`/`#36430`/`#36292`/`#35032`/`#34975`/`#38437`/`#37025`/`#39095`/`#35970`/`#34852`/`#35332`/`#37526`/`#36730`/`#36046`/`#35458`/`#34310`/`#37619`/`#37036`/`#34529`/`#37050`/`#34314`/`#34522`/`#34526`
- **Step 3 `net/tls/usockets`（8 `.cp` + `packages/bun-usockets/*` + 测试）**：`#31612`/`#34780`/`#36938`/`#35028`/`#34478`/`#35255`/`#36786`/`#37079`/`#37467`/`#38243`/`#35030`/`#34414`/`#39615`/`#36579`
- **Step 3 `webcore/streams`（7 `.cp` + `generate-jssink.ts`/`JSReadableStream.cpp`/TS + 测试）**：`#39611`/`#38641`/`#35278`/`#35344`/`#35365`/`#36785`/`#37407`/`#35211`/`#35189`/`#39080`/`#36590`/`#36758`/`#34773`/`#37058`/`#34593`/`#34605`
- **Step 3 `node_compat` / `jsc` / `dotenv` / `libdeflate`**：`#34872` (`NodeUtilTypesModule.cpp`)、`#37046` (`JSMockFunction.cpp`)、`#37057` (`JSX509Certificate.cpp`)、`#34667` (`events.ts`)、`#38381` & `#36709` (`vm.ts`/`NodeVM.cpp`)、`#39557` (`JSBuffer.cpp`)、`#36847` (`napi.cpp`)、`#34092` (`JSCipherConstructor.cpp`)、`#35080` (`DOMURL`/`URLSearchParams`)、`#37525` (`ModuleLoader.cpp`)、`#37157` & `#38296` (`VirtualMachine.cp`)、`#35077` (`TimerObjectInternals.cp`)、`#34895` (`Timer.cp`)、`#34001` (`env_loader.cp`)、`#34117` (`BunObject.cp`)
- **`bun-v1.4.0` 核心新增模块（Batch 1~3 + `Timings`）**：
  - `#36156` `DirectoryRoute.cp` + `#37081` `DevErrorPage.cp` (`sys.cp`/`MimeType.cp`/`resolve_path.cp`/`fmt.cp`/`ZigStackFrame.cp`/`RequestContext.cp`/`server.cp`/`packages/bun-error/*`)
  - `#32416` `fetch({ compress })` (`compress_body.cp`) + `#36598` TLS `session_cache.cp` + `#36722` `napi/libc_check.cp` + `#32594` `runtime/node/memory_pressure.cp`
  - `#37048` + `#37146` `Bun.XML` (`xml_index.cp`/`xml_types.cp`/`xml_scanner.cp`/`xml.cp`/`XMLObject.cp`/`highway.cp`/`highway_xml.cpp`/`JSONRowsToJS.cpp`) 与 `.xml` loader
  - `#36814` `bun test --timings` / `--update-timings` / `--no-isolate` (`Timings.cp`/`Context.cp`/`Arguments.cp`/`Coordinator.cp`/`runner.cp`/`test_command.cp`)
- **测试同步**：已全量同步 `test/js/node/test/` 及本轮所有改动对应的 `test/` 用例至 `bun-v1.4.0`。
- **Install / CLI / PM（#38333, #39229, #36814, `bun-v1.4.0` 收敛）**：`PackageManager.cp`、`CommandLineArguments.cp`、`install_with_manager.cp`、`workspace_selection.cp`、`lockfile/Package.cp`、`migration.cp`、`npm_lock.cp`、`dedupe.cp`、`update_scope.cp`、`update_transitive.cp`、`audit_fix.cp`、`prune.cp`、`pack_command.cp`、`pm_diff_{command,normalize,profile,relayout,semantic}.cp`、`pm_licenses_command.cp`、`Timings.cp`、`test_command.cp`
- **QUIC / WebCore / Interchange / Bundler / Collections（#32602, #37048, `bun-v1.4.0` 收敛）**：`node/quic/{endpoint,session,stream,tls}.cp`、`node_quic_binding.cp`、`collections.cp`、`index_sort.cp`、`FileReader.cp`、`compress_body.cp`、`s3/xml_response.cp`、`ServerWebSocket.cp`、`DirectoryRoute.cp`、`RequestContext.cp`、`memory_pressure.cp`、`node_crypto_binding.cp`、`BunObject.cp`、`h2_frame_parser.cp`、`socket.cp`、`http.cp`、`JSGlobalObject.cp`、`hot_reloader.cp`、`jsc.cp`、`generated_perf_trace_events.cp`、`selector.cp`、`parseJSXElement.cp`、`postProcessJSChunk.cp`、`interchange/{xml_types,xml_scanner,xml}.cp`
- **全仓校验**：`bun run zig:check` 5/5 步全绿（`check success`），对应标签 `cp-v1.4.0-sync`。

### 2026-11-26 `bun-v1.4.0 -> bun-v1.4.1` 全量同步与测试同步（Tag: `cp-v1.4.1-sync`）

- **Install / CLI / Resolver / Sys / Dotenv（28 `.cp`，含新增 `src/cli/ctrl_c.cp`）**：`#40837`、`#41086`、`#39969`、`#40864`、`#41232`、`#40806`、`#39631`、`#41323`、`#41140`、`#40359`、`#39729`、`#41228`、`#40811`、`#40809`、`#40377`、`#40463`、`#40470`、`#40564`、`#39816`、`#39735`、`#40029`、`#41149`、`#40063`、`#40495`
- **Bundler / Parser / Printer / CSS（26 `.cp`，含新增 `src/bundler/linker_context/crossChunkNames.cp`）**：`#41122`、`#40716`、`#41284`、`#40818`、`#40594`、`#41250`、`#41269`、`#41262`、`#41172`、`#41184`、`#40792`、`#40786`、`#40691`、`#40518`/`#40569`、`#38347`、`#40580`/`#40664`、`#41230`、`#39799`、`#39811`、`#41180`、`#41263`、`#41145`、`#40581`、`#40922`/`#41062`、`#40506`
- **HTTP2 / DNS / Errno / TLS / Bun.serve / Signal / Pthread / SQLite**：`#40720` (`EUNKNOWN`)、`#39512` (`NAPTR`)、`#40970`/`#40986` (`isValidHostname`)、`#40360`/`#41295`/`#41256`/`#41245`/`#37612`/`#37698`/`#37548` (`node:http2`)、`#40412` (`tls` bare FIN + `UpgradedDuplex`)、`#40825` (`root_certs` 去重)、`#41011`/`#41080`/`#41227` (`RequestContext`)、`#41177` (`PosixSignalHandle` MPSC 原子环 + `BunProcess.cpp`)、`#40978` (`__wrap_execve`/`__wrap_pthread_create` `EAGAIN` 重试)、`#40911` (`JSSQLStatement.cpp`)、`#40843` (`net.ts`)；同步全量 `test/` 与 `packages/bun-types/` 至 `bun-v1.4.1`，`bun run zig:check` 5/5 步全绿。

### 2026-11-26 `bun-v1.4.1 -> bun-v1.4.2` 全量同步与测试同步（Tag: `cp-v1.4.2-sync`）

- **核心修复**：`#41387` (`BunString.cpp` / `bindings.cpp` `JSONParseWithException`)、`#41366` (`lockfile.cp` `appendWithHash` 强制按 `slice` 计算真实哈希)、`#38354` (`PipeWriter.cp` `start()` 失败时若新建 poll 则只销毁 poll 不关闭 caller fd)、`#31898` (`image_resize.cpp` + `image/{codecs,codec_jpeg,codec_png}.cp` CMYK/YCCK JPEG SIMD 转换与 PNG 解码提速)；同步全量 `test/` 至 `bun-v1.4.2`，`bun run zig:check` 5/5 步全绿。

### 2026-11-26 `bun-v1.4.3` 全量同步闭合 (`bun-v1.4.2..bun-v1.4.3`)

- **测试与类型同步**：全量同步 `test/` 与 `packages/bun-types/` 至 `bun-v1.4.3`。
- **`install`/`cli`/`glob`/`resolver`/`sys`/`io`/`spawn`（21 `.cp`）**：吸收 `#41985`/`#43179`/`#30623`/`#43845`/`#41460`/`#43868`/`#43900`/`#42038`/`#42731`/`#43189`/`#43035`/`#43145`/`#42884`/`#44414`/`#43122`/`#33106`/`#43168`（含 `bun.lock.cp`、`runTasks.cp`、`sys.cp`、`PopulateManifestCache.cp` 等）。
- **`bundler`/`js_parser`/`js_printer`/`css`/`sourcemap`（33 `.cp` + `ident.cp`）**：吸收 `#42948`/`#34368`/`#42779`/`#42729`/`#42764`/`#43750`/`#44345`/`#43634`/`#42396`/`#42186`/`#41973`/`#41828`/`#40887`/`#41174`/`#42751`/`#42681`/`#41909`/`#44502`/`#30623`/`#42981`/`#41442`/`#42549`/`#42569`/`#42665`/`#42760`/`#42423`/`#42596`/`#42489`（含 `P.cp` `template_tag`/`setMustNotBeRenamedThroughLinks`、`Scope.cp`、`BundledAst.cp`、`import_record.cp`、`MetafileBuilder.cp`、`css/selectors/parser.cp`、`css/values/ident.cp`）。
- **`http`/`sql`/`webcore`/`server`**：吸收 `http/Decompressor.cp` & `InternalState.cp`（`#33711`）、`http/http.cp`（`#44507` `configureTLS`）、`PostgresSQLConnection.cp` & `sql.ts` & `shared.ts`（`#44235`/`#35119`/`#41761`）、`FileSink.cp`（`#43761`）、`ETag.cp` & `RangeRequest.cp` & `DirectoryRoute.cp` & `FileRoute.cp`（`#43571` `If-Range`）。
- **验证**：全部修改 `.cp` 通过 `cpc_brief.py` 4 项硬门禁，`bun run zig:check` 5/5 步通过（21s, MaxRSS 3G），打标 `cp-v1.4.3-sync`。

### 2026-11-26 `bun-v1.4.4` 全量同步闭合 (`bun-v1.4.3..bun-v1.4.4`)

- **测试与类型同步**：全量同步 `test/` 与 `packages/bun-types/` 至 `bun-v1.4.4`。
- **`install`/`cli`/`sys`（4 `.cp`）**：吸收 `#46480` (`Installer.cp` `needsCopy`)、`#46240` (`pack_command.cp`)、`#46394` (`WorkspaceMap.cp`/`Package.cp` `nameRangeOnDisk`)。
- **`bundler`/`js_parser`/`js_printer`/`css`/`sourcemap`（27 `.cp`）**：吸收 `#46229` (`ConvertESMExportsForHmr.cp`/`ImportScanner.cp`)、`#45210` (`transform.cp`)、`#45290` (`lexer.cp` `RadixInteger`)、`#46327`/`#46301`/`#46161`/`#45677`（覆盖率与源码位置映射：`S.cp`/`B.cp`/`Binding.cp`/`js_parser.cp`/`parse*.cp`/`P.cp`/`visit*.cp`/`defines.cp`/`convertStmtsForChunk.cp`/`sourcemap.cp`/`InternalSourceMap.cp`/`Chunk.cp`/`ParsedSourceMap.cp`/`js_printer.cp`/`runtime.cp`）、`#46270` & `#46021`（`bundle_v2.cp`/`doStep5.cp`/`transpiler.cp`/`selector.cp`）。
- **`http`/`tls`/`jsc`/`webcore`/`sql`**：吸收 `#46300`/`#46159`（NSS 3.131.1 根证书、`blocked_spkis.cpp` 公钥拦截、`openssl.c`、`NodeTLS.cpp/.h`、`quic/tls.cp`）、`#46456`（`h2/connection.cp` 伪头部/Content-Length/控制字节校验 + `ErrorCode.ts` `HPE_INVALID_URL`）、`#46410`/`#46387`（`SerializedScriptValue.cpp` RSA/ChaCha20-Poly1305 校验）、`#45593`（`YAMLObject.cp` 延迟属性防 UAF）、`#46379`（`http.cp` keepalive）、`#46291`（`sqlite.ts`）、`#45281`（`JSTextEncoder.cpp`）、`#45289`（`BundlerPlugin.ts`/`BunBuiltinNames.h`/`diagnostics_channel.ts`）、`#45291`（`util/inspect.js`/`NodeUtilTypesModule.h`）、`#45423`（`fs.promises.ts` `realpathNative`）、`#46405`（`VirtualMachine.cp` `--isolate` 宏上下文重置）。
- **验证**：全部修改 `.cp` 通过 `cpc_brief.py` 4 项硬门禁，`bun run zig:check` 5/5 步通过（27s, MaxRSS 3G），打标 `cp-v1.4.4-sync`。

### 2026-11-26 `bun-v1.4.5` 全量同步闭合 (`bun-v1.4.4..bun-v1.4.5`)

- **测试与类型同步**：全量同步 `test/` 与 `packages/bun-types/` 至 `bun-v1.4.5`。
- **依赖与安全补丁**：升级 `llhttp` 至 `9.4.4`（`src/jsc/bindings/node/http/llhttp/*` + `BunProcess.cpp`）、`SQLite` 至 `3.54.1`（`sqlite3.c`/`sqlite3_local.h` + `NodeSqlite.cpp`），确认 `patches/zlib/inflate-window-size.patch` 与 `patches/zstd/literals-buffer-tail.patch` 就位。
- **验证**：`bun run zig:check` 5/5 步通过（29s, MaxRSS 2G），打标 `cp-v1.4.5-sync`。
