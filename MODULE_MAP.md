# CP ↔ Rust (#30412 / `23427dbc12f`) 模块路径映射表

- **CP `.cp` 总数**：`1295` | **Rust `#30412` `.rs` 总数**：`1437` | **自动同名匹配**：`1217/1295` (93%)
- **参考 Worktree**：`../bun-ref`（当前锚定 `23427dbc12f`）

| CP 源码 (`.cp`) | Rust 对应模块 (`#30412` `.rs`) |
| :--- | :--- |
| `src/aio/ParentDeathWatchdog.cp` | `src/io/ParentDeathWatchdog.rs` |
| `src/aio/posix_event_loop.cp` | `src/io/posix_event_loop.rs` |
| `src/aio/stub_event_loop.cp` | `src/io/stub_event_loop.rs` |
| `src/aio/windows_event_loop.cp` | `src/io/windows_event_loop.rs` |
| `src/analytics/analytics.cp` | _需按子系统/函数手工定位_ |
| `src/analytics/schema.cp` | `src/analytics/schema.rs`, `src/options_types/schema.rs` |
| `src/bake/DevServer.cp` | `src/runtime/bake/DevServer.rs` |
| `src/bake/DevServer/Assets.cp` | `src/runtime/bake/DevServer/Assets.rs`, `src/runtime/bake/dev_server/assets.rs` |
| `src/bake/DevServer/DirectoryWatchStore.cp` | `src/runtime/bake/DevServer/DirectoryWatchStore.rs` |
| `src/bake/DevServer/ErrorReportRequest.cp` | `src/runtime/bake/DevServer/ErrorReportRequest.rs` |
| `src/bake/DevServer/HmrSocket.cp` | `src/runtime/bake/DevServer/HmrSocket.rs` |
| `src/bake/DevServer/HotReloadEvent.cp` | `src/runtime/bake/DevServer/HotReloadEvent.rs` |
| `src/bake/DevServer/IncrementalGraph.cp` | `src/runtime/bake/DevServer/IncrementalGraph.rs`, `src/runtime/bake/dev_server/incremental_graph.rs` |
| `src/bake/DevServer/PackedMap.cp` | `src/runtime/bake/DevServer/PackedMap.rs`, `src/runtime/bake/dev_server/packed_map.rs` |
| `src/bake/DevServer/RouteBundle.cp` | `src/runtime/bake/DevServer/RouteBundle.rs`, `src/runtime/bake/dev_server/route_bundle.rs` |
| `src/bake/DevServer/SerializedFailure.cp` | `src/runtime/bake/DevServer/SerializedFailure.rs`, `src/runtime/bake/dev_server/serialized_failure.rs` |
| `src/bake/DevServer/SourceMapStore.cp` | `src/runtime/bake/DevServer/SourceMapStore.rs`, `src/runtime/bake/dev_server/source_map_store.rs` |
| `src/bake/DevServer/WatcherAtomics.cp` | `src/runtime/bake/DevServer/WatcherAtomics.rs` |
| `src/bake/DevServer/memory_cost.cp` | `src/runtime/bake/DevServer/memory_cost.rs` |
| `src/bake/FrameworkRouter.cp` | `src/runtime/bake/FrameworkRouter.rs` |
| `src/bake/bake.cp` | _需按子系统/函数手工定位_ |
| `src/bake/production.cp` | `src/runtime/bake/production.rs` |
| `src/base64/base64.cp` | _需按子系统/函数手工定位_ |
| `src/boringssl/boringssl.cp` | `src/boringssl_sys/boringssl.rs` |
| `src/boringssl_sys/boringssl.cp` | `src/boringssl_sys/boringssl.rs` |
| `src/brotli/brotli.cp` | _需按子系统/函数手工定位_ |
| `src/brotli_sys/brotli_c.cp` | `src/brotli_sys/brotli_c.rs` |
| `src/bun.cp` | `src/bun.rs` |
| `src/bun.js.cp` | `src/bun.js.rs` |
| `src/bun_alloc/BufferFallbackAllocator.cp` | `src/bun_alloc/BufferFallbackAllocator.rs` |
| `src/bun_alloc/LinuxMemFdAllocator.cp` | `src/runtime/allocators/LinuxMemFdAllocator.rs` |
| `src/bun_alloc/MaxHeapAllocator.cp` | `src/bun_alloc/MaxHeapAllocator.rs` |
| `src/bun_alloc/MimallocArena.cp` | `src/bun_alloc/MimallocArena.rs` |
| `src/bun_alloc/NullableAllocator.cp` | `src/bun_alloc/NullableAllocator.rs` |
| `src/bun_alloc/allocation_scope.cp` | _需按子系统/函数手工定位_ |
| `src/bun_alloc/basic.cp` | `src/bun_alloc/basic.rs` |
| `src/bun_alloc/bun_alloc.cp` | _需按子系统/函数手工定位_ |
| `src/bun_alloc/fallback.cp` | `src/bun_alloc/fallback.rs` |
| `src/bun_alloc/fallback/z.cp` | `src/bun_alloc/fallback/z.rs` |
| `src/bun_alloc/heap_breakdown.cp` | `src/bun_alloc/heap_breakdown.rs` |
| `src/bun_alloc/maybe_owned.cp` | `src/bun_alloc/maybe_owned.rs` |
| `src/bun_alloc/memory.cp` | `src/bun_alloc/memory.rs` |
| `src/bun_core/Global.cp` | `src/bun_core/Global.rs` |
| `src/bun_core/Progress.cp` | `src/bun_core/Progress.rs` |
| `src/bun_core/deprecated.cp` | `src/bun_core/deprecated.rs` |
| `src/bun_core/env.cp` | `src/bun_core/env.rs`, `src/sys/windows/env.rs` |
| `src/bun_core/env_var.cp` | `src/bun_core/env_var.rs` |
| `src/bun_core/feature_flags.cp` | `src/bun_core/feature_flags.rs` |
| `src/bun_core/fmt.cp` | `src/bun_core/fmt.rs` |
| `src/bun_core/output.cp` | `src/bun_core/output.rs` |
| `src/bun_core/result.cp` | `src/bun_core/result.rs` |
| `src/bun_core/tty.cp` | `src/bun_core/tty.rs` |
| `src/bun_core/util.cp` | `src/bun_core/util.rs`, `src/runtime/shell/util.rs` |
| `src/bundler/AstBuilder.cp` | `src/bundler/AstBuilder.rs` |
| `src/bundler/BundleThread.cp` | `src/bundler/BundleThread.rs` |
| `src/bundler/Chunk.cp` | `src/bundler/Chunk.rs`, `src/sourcemap/Chunk.rs` |
| `src/bundler/DeferredBatchTask.cp` | `src/bundler/DeferredBatchTask.rs` |
| `src/bundler/Graph.cp` | `src/bundler/Graph.rs` |
| `src/bundler/HTMLImportManifest.cp` | `src/bundler/HTMLImportManifest.rs` |
| `src/bundler/HTMLScanner.cp` | `src/bundler/HTMLScanner.rs` |
| `src/bundler/IndexStringMap.cp` | `src/bundler/IndexStringMap.rs` |
| `src/bundler/LinkerContext.cp` | `src/bundler/LinkerContext.rs` |
| `src/bundler/LinkerGraph.cp` | `src/bundler/LinkerGraph.rs` |
| `src/bundler/OutputFile.cp` | `src/bundler/OutputFile.rs` |
| `src/bundler/ParseTask.cp` | `src/bundler/ParseTask.rs` |
| `src/bundler/PathToSourceIndexMap.cp` | `src/bundler/PathToSourceIndexMap.rs` |
| `src/bundler/ServerComponentParseTask.cp` | `src/bundler/ServerComponentParseTask.rs` |
| `src/bundler/ThreadPool.cp` | `src/bundler/ThreadPool.rs`, `src/threading/ThreadPool.rs` |
| `src/bundler/analyze_transpiled_module.cp` | `src/bundler/analyze_transpiled_module.rs` |
| `src/bundler/barrel_imports.cp` | `src/bundler/barrel_imports.rs` |
| `src/bundler/bundle_v2.cp` | `src/bundler/bundle_v2.rs` |
| `src/bundler/cache.cp` | `src/bundler/cache.rs` |
| `src/bundler/defines-table.cp` | _需按子系统/函数手工定位_ |
| `src/bundler/defines.cp` | `src/bundler/defines.rs` |
| `src/bundler/entry_points.cp` | `src/bundler/entry_points.rs` |
| `src/bundler/linker.cp` | `src/bundler/linker.rs` |
| `src/bundler/linker_context/MetafileBuilder.cp` | `src/bundler/linker_context/MetafileBuilder.rs` |
| `src/bundler/linker_context/OutputFileListBuilder.cp` | `src/bundler/linker_context/OutputFileListBuilder.rs` |
| `src/bundler/linker_context/StaticRouteVisitor.cp` | `src/bundler/linker_context/StaticRouteVisitor.rs` |
| `src/bundler/linker_context/computeChunks.cp` | `src/bundler/linker_context/computeChunks.rs` |
| `src/bundler/linker_context/computeCrossChunkDependencies.cp` | `src/bundler/linker_context/computeCrossChunkDependencies.rs` |
| `src/bundler/linker_context/convertStmtsForChunk.cp` | `src/bundler/linker_context/convertStmtsForChunk.rs` |
| `src/bundler/linker_context/convertStmtsForChunkForDevServer.cp` | `src/bundler/linker_context/convertStmtsForChunkForDevServer.rs` |
| `src/bundler/linker_context/doStep5.cp` | `src/bundler/linker_context/doStep5.rs` |
| `src/bundler/linker_context/findAllImportedPartsInJSOrder.cp` | `src/bundler/linker_context/findAllImportedPartsInJSOrder.rs` |
| `src/bundler/linker_context/findImportedCSSFilesInJSOrder.cp` | `src/bundler/linker_context/findImportedCSSFilesInJSOrder.rs` |
| `src/bundler/linker_context/findImportedFilesInCSSOrder.cp` | `src/bundler/linker_context/findImportedFilesInCSSOrder.rs` |
| `src/bundler/linker_context/generateChunksInParallel.cp` | `src/bundler/linker_context/generateChunksInParallel.rs` |
| `src/bundler/linker_context/generateCodeForFileInChunkJS.cp` | `src/bundler/linker_context/generateCodeForFileInChunkJS.rs` |
| `src/bundler/linker_context/generateCodeForLazyExport.cp` | `src/bundler/linker_context/generateCodeForLazyExport.rs` |
| `src/bundler/linker_context/generateCompileResultForCssChunk.cp` | `src/bundler/linker_context/generateCompileResultForCssChunk.rs` |
| `src/bundler/linker_context/generateCompileResultForHtmlChunk.cp` | `src/bundler/linker_context/generateCompileResultForHtmlChunk.rs` |
| `src/bundler/linker_context/generateCompileResultForJSChunk.cp` | `src/bundler/linker_context/generateCompileResultForJSChunk.rs` |
| `src/bundler/linker_context/postProcessCSSChunk.cp` | `src/bundler/linker_context/postProcessCSSChunk.rs` |
| `src/bundler/linker_context/postProcessHTMLChunk.cp` | `src/bundler/linker_context/postProcessHTMLChunk.rs` |
| `src/bundler/linker_context/postProcessJSChunk.cp` | `src/bundler/linker_context/postProcessJSChunk.rs` |
| `src/bundler/linker_context/prepareCssAstsForChunk.cp` | `src/bundler/linker_context/prepareCssAstsForChunk.rs` |
| `src/bundler/linker_context/renameSymbolsInChunk.cp` | `src/bundler/linker_context/renameSymbolsInChunk.rs` |
| `src/bundler/linker_context/scanImportsAndExports.cp` | `src/bundler/linker_context/scanImportsAndExports.rs` |
| `src/bundler/linker_context/writeOutputFilesToDisk.cp` | `src/bundler/linker_context/writeOutputFilesToDisk.rs` |
| `src/bundler/options.cp` | `src/bundler/options.rs` |
| `src/bundler/transpiler.cp` | `src/bundler/transpiler.rs` |
| `src/bundler_jsc/JSBundleCompletionTask.cp` | `src/runtime/api/js_bundle_completion_task.rs` |
| `src/bundler_jsc/PluginRunner.cp` | `src/bundler_jsc/PluginRunner.rs`, `src/jsc/PluginRunner.rs` |
| `src/bundler_jsc/analyze_jsc.cp` | `src/bundler_jsc/analyze_jsc.rs` |
| `src/bundler_jsc/options_jsc.cp` | `src/bundler_jsc/options_jsc.rs`, `src/runtime/dns_jsc/options_jsc.rs` |
| `src/bundler_jsc/output_file_jsc.cp` | `src/runtime/api/output_file_jsc.rs` |
| `src/bundler_jsc/source_map_mode_jsc.cp` | `src/bundler_jsc/source_map_mode_jsc.rs` |
| `src/cares_sys/c_ares.cp` | `src/cares_sys/c_ares.rs` |
| `src/clap/args.cp` | `src/clap/args.rs` |
| `src/clap/clap.cp` | _需按子系统/函数手工定位_ |
| `src/clap/comptime.cp` | `src/clap/comptime.rs` |
| `src/clap/streaming.cp` | `src/clap/streaming.rs` |
| `src/cli/Arguments.cp` | `src/bunfig/arguments.rs`, `src/runtime/cli/Arguments.rs` |
| `src/cli/add_command.cp` | `src/runtime/cli/add_command.rs` |
| `src/cli/add_completions.cp` | `src/runtime/cli/add_completions.rs` |
| `src/cli/audit_command.cp` | `src/runtime/cli/audit_command.rs` |
| `src/cli/build_command.cp` | `src/runtime/cli/build_command.rs` |
| `src/cli/bunfig.cp` | `src/bunfig/bunfig.rs` |
| `src/cli/bunx_command.cp` | `src/runtime/cli/bunx_command.rs` |
| `src/cli/ci_info.cp` | `src/runtime/cli/ci_info.rs` |
| `src/cli/cli.cp` | _需按子系统/函数手工定位_ |
| `src/cli/colon_list_type.cp` | `src/runtime/cli/colon_list_type.rs` |
| `src/cli/create/SourceFileProjectGenerator.cp` | `src/runtime/cli/create/SourceFileProjectGenerator.rs` |
| `src/cli/create_command.cp` | `src/runtime/cli/create_command.rs` |
| `src/cli/discord_command.cp` | `src/runtime/cli/discord_command.rs` |
| `src/cli/exec_command.cp` | `src/runtime/cli/exec_command.rs` |
| `src/cli/filter_arg.cp` | `src/runtime/cli/filter_arg.rs` |
| `src/cli/filter_run.cp` | `src/runtime/cli/filter_run.rs` |
| `src/cli/fuzzilli_command.cp` | `src/runtime/cli/fuzzilli_command.rs` |
| `src/cli/init_command.cp` | `src/runtime/cli/init_command.rs` |
| `src/cli/install_command.cp` | `src/runtime/cli/install_command.rs` |
| `src/cli/install_completions_command.cp` | `src/runtime/cli/install_completions_command.rs` |
| `src/cli/link_command.cp` | `src/runtime/cli/link_command.rs` |
| `src/cli/list-of-yarn-commands.cp` | `src/runtime/cli/list-of-yarn-commands.rs` |
| `src/cli/multi_run.cp` | `src/runtime/cli/multi_run.rs` |
| `src/cli/open.cp` | `src/runtime/cli/open.rs` |
| `src/cli/outdated_command.cp` | `src/runtime/cli/outdated_command.rs` |
| `src/cli/pack_command.cp` | `src/runtime/cli/pack_command.rs` |
| `src/cli/package_manager_command.cp` | `src/runtime/cli/package_manager_command.rs` |
| `src/cli/patch_command.cp` | `src/runtime/cli/patch_command.rs` |
| `src/cli/patch_commit_command.cp` | `src/runtime/cli/patch_commit_command.rs` |
| `src/cli/pm_pkg_command.cp` | `src/runtime/cli/pm_pkg_command.rs` |
| `src/cli/pm_trusted_command.cp` | `src/runtime/cli/pm_trusted_command.rs` |
| `src/cli/pm_version_command.cp` | `src/runtime/cli/pm_version_command.rs` |
| `src/cli/pm_view_command.cp` | `src/runtime/cli/pm_view_command.rs` |
| `src/cli/pm_why_command.cp` | `src/runtime/cli/pm_why_command.rs` |
| `src/cli/publish_command.cp` | `src/runtime/cli/publish_command.rs` |
| `src/cli/remove_command.cp` | `src/runtime/cli/remove_command.rs` |
| `src/cli/repl.cp` | `src/runtime/cli/repl.rs` |
| `src/cli/repl_command.cp` | `src/runtime/cli/repl_command.rs` |
| `src/cli/run_command.cp` | `src/runtime/cli/run_command.rs` |
| `src/cli/scan_command.cp` | `src/runtime/cli/scan_command.rs` |
| `src/cli/shell_completions.cp` | `src/runtime/cli/shell_completions.rs` |
| `src/cli/test/ChangedFilesFilter.cp` | `src/runtime/cli/test/ChangedFilesFilter.rs` |
| `src/cli/test/ParallelRunner.cp` | `src/runtime/cli/test/ParallelRunner.rs` |
| `src/cli/test/Scanner.cp` | `src/runtime/cli/test/Scanner.rs` |
| `src/cli/test/parallel/Channel.cp` | `src/runtime/cli/test/parallel/Channel.rs`, `src/threading/channel.rs` |
| `src/cli/test/parallel/Coordinator.cp` | `src/runtime/cli/test/parallel/Coordinator.rs` |
| `src/cli/test/parallel/FileRange.cp` | `src/runtime/cli/test/parallel/FileRange.rs` |
| `src/cli/test/parallel/Frame.cp` | `src/runtime/cli/test/parallel/Frame.rs` |
| `src/cli/test/parallel/Worker.cp` | `src/runtime/cli/test/parallel/Worker.rs` |
| `src/cli/test/parallel/aggregate.cp` | `src/runtime/cli/test/parallel/aggregate.rs` |
| `src/cli/test/parallel/runner.cp` | `src/runtime/cli/test/parallel/runner.rs` |
| `src/cli/test_command.cp` | `src/runtime/cli/test_command.rs` |
| `src/cli/unlink_command.cp` | `src/runtime/cli/unlink_command.rs` |
| `src/cli/update_command.cp` | `src/runtime/cli/update_command.rs` |
| `src/cli/update_interactive_command.cp` | `src/runtime/cli/update_interactive_command.rs` |
| `src/cli/upgrade_command.cp` | `src/runtime/cli/upgrade_command.rs` |
| `src/cli/which_npm_client.cp` | `src/runtime/cli/which_npm_client.rs` |
| `src/cli/why_command.cp` | `src/runtime/cli/why_command.rs` |
| `src/codegen/process_windows_translate_c.cp` | `src/codegen/process_windows_translate_c.rs` |
| `src/collections/StaticHashMap.cp` | `src/collections/StaticHashMap.rs` |
| `src/collections/array_list.cp` | `src/collections/array_list.rs`, `src/sql/postgres/protocol/ArrayList.rs` |
| `src/collections/baby_list.cp` | _需按子系统/函数手工定位_ |
| `src/collections/bit_set.cp` | `src/collections/bit_set.rs` |
| `src/collections/bounded_array.cp` | `src/bun_core/bounded_array.rs` |
| `src/collections/collections.cp` | _需按子系统/函数手工定位_ |
| `src/collections/comptime_string_map.cp` | `src/collections/comptime_string_map.rs` |
| `src/collections/hive_array.cp` | `src/collections/hive_array.rs` |
| `src/collections/identity_context.cp` | `src/collections/identity_context.rs` |
| `src/collections/linear_fifo.cp` | `src/collections/linear_fifo.rs` |
| `src/collections/multi_array_list.cp` | `src/collections/multi_array_list.rs` |
| `src/collections/pool.cp` | `src/collections/pool.rs` |
| `src/crash_handler/CPUFeatures.cp` | `src/crash_handler/CPUFeatures.rs` |
| `src/crash_handler/crash_handler.cp` | _需按子系统/函数手工定位_ |
| `src/crash_handler/handle_oom.cp` | `src/crash_handler/handle_oom.rs` |
| `src/csrf/csrf.cp` | _需按子系统/函数手工定位_ |
| `src/css/compat.cp` | `src/css/compat.rs` |
| `src/css/context.cp` | `src/css/context.rs`, `src/options_types/context.rs`, `src/uws_sys/quic/Context.rs` |
| `src/css/css_modules.cp` | `src/css/css_modules.rs`, `src/css/properties/css_modules.rs` |
| `src/css/css_parser.cp` | `src/css/css_parser.rs` |
| `src/css/css_parser.d.cp` | _需按子系统/函数手工定位_ |
| `src/css/declaration.cp` | `src/css/declaration.rs` |
| `src/css/dependencies.cp` | `src/css/dependencies.rs` |
| `src/css/error.cp` | `src/css/error.rs`, `src/s3_signing/error.rs`, `src/sys/Error.rs` |
| `src/css/generics.cp` | `src/css/generics.rs` |
| `src/css/logical.cp` | `src/css/logical.rs` |
| `src/css/media_query.cp` | `src/css/media_query.rs` |
| `src/css/prefixes.cp` | `src/css/prefixes.rs` |
| `src/css/printer.cp` | `src/css/printer.rs` |
| `src/css/properties/align.cp` | `src/css/properties/align.rs` |
| `src/css/properties/animation.cp` | `src/css/properties/animation.rs` |
| `src/css/properties/background.cp` | `src/css/properties/background.rs` |
| `src/css/properties/border.cp` | `src/css/properties/border.rs` |
| `src/css/properties/border_image.cp` | `src/css/properties/border_image.rs` |
| `src/css/properties/border_radius.cp` | `src/css/properties/border_radius.rs` |
| `src/css/properties/box_shadow.cp` | `src/css/properties/box_shadow.rs` |
| `src/css/properties/contain.cp` | `src/css/properties/contain.rs` |
| `src/css/properties/css_modules.cp` | `src/css/css_modules.rs`, `src/css/properties/css_modules.rs` |
| `src/css/properties/custom.cp` | `src/css/properties/custom.rs` |
| `src/css/properties/display.cp` | `src/css/properties/display.rs` |
| `src/css/properties/effects.cp` | `src/css/properties/effects.rs` |
| `src/css/properties/flex.cp` | `src/css/properties/flex.rs` |
| `src/css/properties/font.cp` | `src/css/properties/font.rs` |
| `src/css/properties/grid.cp` | `src/css/properties/grid.rs` |
| `src/css/properties/list.cp` | `src/css/properties/list.rs` |
| `src/css/properties/margin_padding.cp` | `src/css/properties/margin_padding.rs` |
| `src/css/properties/masking.cp` | `src/css/properties/masking.rs` |
| `src/css/properties/outline.cp` | `src/css/properties/outline.rs` |
| `src/css/properties/overflow.cp` | `src/css/properties/overflow.rs` |
| `src/css/properties/position.cp` | `src/css/properties/position.rs`, `src/css/values/position.rs` |
| `src/css/properties/prefix_handler.cp` | `src/css/properties/prefix_handler.rs` |
| `src/css/properties/properties.cp` | _需按子系统/函数手工定位_ |
| `src/css/properties/properties_generated.cp` | `src/css/properties/properties_generated.rs` |
| `src/css/properties/properties_impl.cp` | `src/css/properties/properties_impl.rs` |
| `src/css/properties/shape.cp` | `src/css/properties/shape.rs`, `src/dispatch/tests/shape.rs` |
| `src/css/properties/size.cp` | `src/css/properties/size.rs`, `src/css/values/size.rs` |
| `src/css/properties/svg.cp` | `src/css/properties/svg.rs` |
| `src/css/properties/text.cp` | `src/css/properties/text.rs` |
| `src/css/properties/transform.cp` | `src/css/properties/transform.rs` |
| `src/css/properties/transition.cp` | `src/css/properties/transition.rs` |
| `src/css/properties/ui.cp` | `src/css/properties/ui.rs` |
| `src/css/rules/container.cp` | `src/css/rules/container.rs` |
| `src/css/rules/counter_style.cp` | `src/css/rules/counter_style.rs` |
| `src/css/rules/custom_media.cp` | `src/css/rules/custom_media.rs` |
| `src/css/rules/document.cp` | `src/css/rules/document.rs` |
| `src/css/rules/font_face.cp` | `src/css/rules/font_face.rs` |
| `src/css/rules/font_palette_values.cp` | `src/css/rules/font_palette_values.rs` |
| `src/css/rules/import.cp` | `src/css/rules/import.rs` |
| `src/css/rules/keyframes.cp` | `src/css/rules/keyframes.rs` |
| `src/css/rules/layer.cp` | `src/css/rules/layer.rs` |
| `src/css/rules/media.cp` | `src/css/rules/media.rs` |
| `src/css/rules/namespace.cp` | `src/css/rules/namespace.rs` |
| `src/css/rules/nesting.cp` | `src/css/rules/nesting.rs` |
| `src/css/rules/page.cp` | `src/css/rules/page.rs` |
| `src/css/rules/property.cp` | `src/css/rules/property.rs` |
| `src/css/rules/rules.cp` | _需按子系统/函数手工定位_ |
| `src/css/rules/scope.cp` | `src/ast/scope.rs`, `src/css/rules/scope.rs` |
| `src/css/rules/starting_style.cp` | `src/css/rules/starting_style.rs` |
| `src/css/rules/style.cp` | `src/css/rules/style.rs` |
| `src/css/rules/supports.cp` | `src/css/rules/supports.rs` |
| `src/css/rules/tailwind.cp` | `src/css/rules/tailwind.rs` |
| `src/css/rules/unknown.cp` | `src/css/rules/unknown.rs` |
| `src/css/rules/viewport.cp` | `src/css/rules/viewport.rs` |
| `src/css/selectors/builder.cp` | `src/css/selectors/builder.rs` |
| `src/css/selectors/parser.cp` | `src/css/selectors/parser.rs`, `src/js_parser/parser.rs`, `src/md/parser.rs` |
| `src/css/selectors/selector.cp` | `src/css/selectors/selector.rs` |
| `src/css/small_list.cp` | `src/css/small_list.rs` |
| `src/css/sourcemap.cp` | `src/css/sourcemap.rs` |
| `src/css/targets.cp` | `src/css/targets.rs` |
| `src/css/values/alpha.cp` | `src/css/values/alpha.rs` |
| `src/css/values/angle.cp` | `src/css/values/angle.rs` |
| `src/css/values/calc.cp` | `src/css/values/calc.rs` |
| `src/css/values/color.cp` | `src/css/values/color.rs` |
| `src/css/values/color_generated.cp` | `src/css/values/color_generated.rs` |
| `src/css/values/css_string.cp` | `src/css/values/css_string.rs` |
| `src/css/values/easing.cp` | `src/css/values/easing.rs` |
| `src/css/values/gradient.cp` | `src/css/values/gradient.rs` |
| `src/css/values/ident.cp` | `src/css/values/ident.rs` |
| `src/css/values/image.cp` | `src/css/values/image.rs`, `src/runtime/image/Image.rs` |
| `src/css/values/length.cp` | `src/css/values/length.rs` |
| `src/css/values/number.cp` | `src/css/values/number.rs` |
| `src/css/values/percentage.cp` | `src/css/values/percentage.rs` |
| `src/css/values/position.cp` | `src/css/properties/position.rs`, `src/css/values/position.rs` |
| `src/css/values/ratio.cp` | `src/css/values/ratio.rs` |
| `src/css/values/rect.cp` | `src/css/values/rect.rs` |
| `src/css/values/resolution.cp` | `src/css/values/resolution.rs`, `src/install/resolution.rs` |
| `src/css/values/size.cp` | `src/css/properties/size.rs`, `src/css/values/size.rs` |
| `src/css/values/syntax.cp` | `src/css/values/syntax.rs` |
| `src/css/values/time.cp` | `src/css/values/time.rs` |
| `src/css/values/url.cp` | `src/css/values/url.rs`, `src/jsc/URL.rs` |
| `src/css/values/values.cp` | _需按子系统/函数手工定位_ |
| `src/css_jsc/color_js.cp` | `src/css_jsc/color_js.rs` |
| `src/css_jsc/css_internals.cp` | `src/css_jsc/css_internals.rs` |
| `src/css_jsc/error_jsc.cp` | `src/css_jsc/error_jsc.rs`, `src/runtime/webcore/s3/error_jsc.rs`, `src/sql_jsc/postgres/error_jsc.rs` (+1) |
| `src/dns/dns.cp` | `src/runtime/dns_jsc/dns.rs` |
| `src/dotenv/env_loader.cp` | `src/dotenv/env_loader.rs` |
| `src/errno/darwin_errno.cp` | `src/errno/darwin_errno.rs` |
| `src/errno/freebsd_errno.cp` | `src/errno/freebsd_errno.rs` |
| `src/errno/linux_errno.cp` | `src/errno/linux_errno.rs` |
| `src/errno/windows_errno.cp` | `src/errno/windows_errno.rs` |
| `src/event_loop/AnyEventLoop.cp` | `src/event_loop/AnyEventLoop.rs` |
| `src/event_loop/AnyTask.cp` | `src/event_loop/AnyTask.rs` |
| `src/event_loop/AnyTaskWithExtraContext.cp` | `src/event_loop/AnyTaskWithExtraContext.rs` |
| `src/event_loop/AutoFlusher.cp` | `src/event_loop/AutoFlusher.rs` |
| `src/event_loop/ConcurrentTask.cp` | `src/event_loop/ConcurrentTask.rs` |
| `src/event_loop/DeferredTaskQueue.cp` | `src/event_loop/DeferredTaskQueue.rs` |
| `src/event_loop/EventLoopTimer.cp` | `src/event_loop/EventLoopTimer.rs` |
| `src/event_loop/ManagedTask.cp` | `src/event_loop/ManagedTask.rs` |
| `src/event_loop/MiniEventLoop.cp` | `src/event_loop/MiniEventLoop.rs` |
| `src/event_loop/SpawnSyncEventLoop.cp` | `src/event_loop/SpawnSyncEventLoop.rs` |
| `src/exe_format/elf.cp` | `src/exe_format/elf.rs` |
| `src/exe_format/macho.cp` | `src/exe_format/macho.rs` |
| `src/exe_format/pe.cp` | `src/exe_format/pe.rs` |
| `src/glob/GlobWalker.cp` | `src/glob/GlobWalker.rs` |
| `src/glob/glob.cp` | `src/runtime/api/glob.rs` |
| `src/glob/matcher.cp` | `src/glob/matcher.rs` |
| `src/highway/highway.cp` | _需按子系统/函数手工定位_ |
| `src/http/AsyncHTTP.cp` | `src/http/AsyncHTTP.rs` |
| `src/http/CertificateInfo.cp` | `src/http/CertificateInfo.rs` |
| `src/http/Decompressor.cp` | `src/http/Decompressor.rs` |
| `src/http/H2Client.cp` | `src/http/H2Client.rs` |
| `src/http/H2FrameParser.cp` | `src/runtime/api/bun/h2_frame_parser.rs` |
| `src/http/H3Client.cp` | `src/http/H3Client.rs` |
| `src/http/HTTPCertError.cp` | `src/http/HTTPCertError.rs` |
| `src/http/HTTPContext.cp` | `src/http/HTTPContext.rs` |
| `src/http/HTTPRequestBody.cp` | `src/http/HTTPRequestBody.rs` |
| `src/http/HTTPThread.cp` | `src/http/HTTPThread.rs` |
| `src/http/HeaderBuilder.cp` | `src/http/HeaderBuilder.rs` |
| `src/http/HeaderValueIterator.cp` | `src/http/HeaderValueIterator.rs` |
| `src/http/Headers.cp` | `src/http/Headers.rs` |
| `src/http/InitError.cp` | `src/http/InitError.rs` |
| `src/http/InternalState.cp` | `src/http/InternalState.rs` |
| `src/http/ProxyTunnel.cp` | `src/http/ProxyTunnel.rs` |
| `src/http/SendFile.cp` | `src/http/SendFile.rs` |
| `src/http/Signals.cp` | `src/http/Signals.rs` |
| `src/http/ThreadSafeStreamBuffer.cp` | `src/http/ThreadSafeStreamBuffer.rs` |
| `src/http/h2_client/ClientSession.cp` | `src/http/h2_client/ClientSession.rs`, `src/http/h3_client/ClientSession.rs` |
| `src/http/h2_client/PendingConnect.cp` | `src/http/h2_client/PendingConnect.rs`, `src/http/h3_client/PendingConnect.rs`, `src/uws_sys/quic/PendingConnect.rs` |
| `src/http/h2_client/Stream.cp` | `src/http/h2_client/Stream.rs`, `src/http/h3_client/Stream.rs`, `src/uws_sys/quic/Stream.rs` |
| `src/http/h2_client/dispatch.cp` | `src/http/h2_client/dispatch.rs`, `src/runtime/dispatch.rs` |
| `src/http/h2_client/encode.cp` | `src/http/h2_client/encode.rs`, `src/http/h3_client/encode.rs` |
| `src/http/h3_client/AltSvc.cp` | `src/http/h3_client/AltSvc.rs` |
| `src/http/h3_client/ClientContext.cp` | `src/http/h3_client/ClientContext.rs` |
| `src/http/h3_client/ClientSession.cp` | `src/http/h2_client/ClientSession.rs`, `src/http/h3_client/ClientSession.rs` |
| `src/http/h3_client/PendingConnect.cp` | `src/http/h2_client/PendingConnect.rs`, `src/http/h3_client/PendingConnect.rs`, `src/uws_sys/quic/PendingConnect.rs` |
| `src/http/h3_client/Stream.cp` | `src/http/h2_client/Stream.rs`, `src/http/h3_client/Stream.rs`, `src/uws_sys/quic/Stream.rs` |
| `src/http/h3_client/callbacks.cp` | `src/http/h3_client/callbacks.rs` |
| `src/http/h3_client/encode.cp` | `src/http/h2_client/encode.rs`, `src/http/h3_client/encode.rs` |
| `src/http/http.cp` | _需按子系统/函数手工定位_ |
| `src/http/lshpack.cp` | `src/http/lshpack.rs` |
| `src/http/websocket.cp` | `src/http/websocket.rs`, `src/uws_sys/WebSocket.rs` |
| `src/http/websocket_http_client.cp` | `src/http/websocket_http_client.rs` |
| `src/http/zlib.cp` | `src/http/zlib.rs` |
| `src/http_jsc/fetch_enums_jsc.cp` | `src/http_jsc/fetch_enums_jsc.rs` |
| `src/http_jsc/headers_jsc.cp` | `src/http_jsc/headers_jsc.rs` |
| `src/http_jsc/method_jsc.cp` | `src/http_jsc/method_jsc.rs` |
| `src/http_jsc/websocket_client.cp` | `src/http_jsc/websocket_client.rs` |
| `src/http_jsc/websocket_client/CppWebSocket.cp` | `src/http_jsc/websocket_client/CppWebSocket.rs` |
| `src/http_jsc/websocket_client/WebSocketDeflate.cp` | `src/http_jsc/websocket_client/WebSocketDeflate.rs` |
| `src/http_jsc/websocket_client/WebSocketProxy.cp` | `src/http_jsc/websocket_client/WebSocketProxy.rs` |
| `src/http_jsc/websocket_client/WebSocketProxyTunnel.cp` | `src/http_jsc/websocket_client/WebSocketProxyTunnel.rs` |
| `src/http_jsc/websocket_client/WebSocketUpgradeClient.cp` | `src/http_jsc/websocket_client/WebSocketUpgradeClient.rs` |
| `src/http_types/ETag.cp` | `src/http_types/ETag.rs` |
| `src/http_types/Encoding.cp` | `src/http_types/Encoding.rs`, `src/runtime/webcore/encoding.rs` |
| `src/http_types/FetchCacheMode.cp` | `src/http_types/FetchCacheMode.rs` |
| `src/http_types/FetchRedirect.cp` | `src/http_types/FetchRedirect.rs` |
| `src/http_types/FetchRequestMode.cp` | `src/http_types/FetchRequestMode.rs` |
| `src/http_types/Method.cp` | `src/http_types/Method.rs` |
| `src/http_types/MimeType.cp` | `src/http_types/MimeType.rs` |
| `src/http_types/URLPath.cp` | `src/http_types/URLPath.rs` |
| `src/http_types/mime_type_list_enum.cp` | `src/http_types/mime_type_list_enum.rs` |
| `src/ini/ini.cp` | _需按子系统/函数手工定位_ |
| `src/install/ConfigVersion.cp` | `src/install/ConfigVersion.rs` |
| `src/install/ExternalSlice.cp` | `src/install/ExternalSlice.rs` |
| `src/install/NetworkTask.cp` | `src/install/NetworkTask.rs` |
| `src/install/PackageInstall.cp` | `src/install/PackageInstall.rs` |
| `src/install/PackageInstaller.cp` | `src/install/PackageInstaller.rs` |
| `src/install/PackageManager.cp` | `src/install/PackageManager.rs` |
| `src/install/PackageManager/CommandLineArguments.cp` | `src/install/PackageManager/CommandLineArguments.rs` |
| `src/install/PackageManager/PackageJSONEditor.cp` | `src/install/PackageManager/PackageJSONEditor.rs` |
| `src/install/PackageManager/PackageManagerDirectories.cp` | `src/install/PackageManager/PackageManagerDirectories.rs` |
| `src/install/PackageManager/PackageManagerEnqueue.cp` | `src/install/PackageManager/PackageManagerEnqueue.rs` |
| `src/install/PackageManager/PackageManagerLifecycle.cp` | `src/install/PackageManager/PackageManagerLifecycle.rs` |
| `src/install/PackageManager/PackageManagerOptions.cp` | `src/install/PackageManager/PackageManagerOptions.rs` |
| `src/install/PackageManager/PackageManagerResolution.cp` | `src/install/PackageManager/PackageManagerResolution.rs` |
| `src/install/PackageManager/PopulateManifestCache.cp` | `src/install/PackageManager/PopulateManifestCache.rs` |
| `src/install/PackageManager/ProgressStrings.cp` | `src/install/PackageManager/ProgressStrings.rs` |
| `src/install/PackageManager/UpdateRequest.cp` | `src/install/PackageManager/UpdateRequest.rs` |
| `src/install/PackageManager/WorkspacePackageJSONCache.cp` | `src/install/PackageManager/WorkspacePackageJSONCache.rs` |
| `src/install/PackageManager/install_with_manager.cp` | `src/install/PackageManager/install_with_manager.rs` |
| `src/install/PackageManager/patchPackage.cp` | `src/install/PackageManager/patchPackage.rs` |
| `src/install/PackageManager/processDependencyList.cp` | `src/install/PackageManager/processDependencyList.rs` |
| `src/install/PackageManager/runTasks.cp` | `src/install/PackageManager/runTasks.rs` |
| `src/install/PackageManager/security_scanner.cp` | `src/install/PackageManager/security_scanner.rs` |
| `src/install/PackageManager/updatePackageJSONAndInstall.cp` | `src/install/PackageManager/updatePackageJSONAndInstall.rs` |
| `src/install/PackageManagerTask.cp` | `src/install/PackageManagerTask.rs` |
| `src/install/PackageManifestMap.cp` | `src/install/PackageManifestMap.rs` |
| `src/install/PnpmMatcher.cp` | _需按子系统/函数手工定位_ |
| `src/install/TarballStream.cp` | `src/install/TarballStream.rs` |
| `src/install/bin.cp` | `src/install/bin.rs` |
| `src/install/dependency.cp` | `src/install/dependency.rs` |
| `src/install/extract_tarball.cp` | `src/install/extract_tarball.rs` |
| `src/install/hoisted_install.cp` | `src/install/hoisted_install.rs` |
| `src/install/hosted_git_info.cp` | `src/install/hosted_git_info.rs` |
| `src/install/install.cp` | _需按子系统/函数手工定位_ |
| `src/install/integrity.cp` | `src/install/integrity.rs` |
| `src/install/isolated_install.cp` | `src/install/isolated_install.rs` |
| `src/install/isolated_install/FileCloner.cp` | `src/install/isolated_install/FileCloner.rs` |
| `src/install/isolated_install/FileCopier.cp` | `src/install/isolated_install/FileCopier.rs` |
| `src/install/isolated_install/Hardlinker.cp` | `src/install/isolated_install/Hardlinker.rs` |
| `src/install/isolated_install/Installer.cp` | `src/install/isolated_install/Installer.rs` |
| `src/install/isolated_install/Store.cp` | `src/install/isolated_install/Store.rs`, `src/runtime/webcore/blob/Store.rs` |
| `src/install/isolated_install/Symlinker.cp` | `src/install/isolated_install/Symlinker.rs` |
| `src/install/lifecycle_script_runner.cp` | `src/install/lifecycle_script_runner.rs` |
| `src/install/lockfile.cp` | `src/install/lockfile.rs` |
| `src/install/lockfile/Buffers.cp` | `src/install/lockfile/Buffers.rs` |
| `src/install/lockfile/CatalogMap.cp` | `src/install/lockfile/CatalogMap.rs` |
| `src/install/lockfile/OverrideMap.cp` | `src/install/lockfile/OverrideMap.rs` |
| `src/install/lockfile/Package.cp` | `src/install/lockfile/Package.rs` |
| `src/install/lockfile/Package/Meta.cp` | `src/install/lockfile/Package/Meta.rs`, `src/ptr/meta.rs` |
| `src/install/lockfile/Package/Scripts.cp` | `src/install/lockfile/Package/Scripts.rs` |
| `src/install/lockfile/Package/WorkspaceMap.cp` | `src/install/lockfile/Package/WorkspaceMap.rs` |
| `src/install/lockfile/Tree.cp` | `src/install/lockfile/Tree.rs` |
| `src/install/lockfile/bun.lock.cp` | `src/install/lockfile/bun.lock.rs` |
| `src/install/lockfile/bun.lockb.cp` | `src/install/lockfile/bun.lockb.rs` |
| `src/install/lockfile/lockfile_json_stringify_for_debugging.cp` | `src/install/lockfile/lockfile_json_stringify_for_debugging.rs` |
| `src/install/lockfile/printer/Yarn.cp` | `src/install/lockfile/printer/Yarn.rs`, `src/install/yarn.rs` |
| `src/install/lockfile/printer/tree_printer.cp` | `src/install/lockfile/printer/tree_printer.rs` |
| `src/install/migration.cp` | `src/install/migration.rs` |
| `src/install/npm.cp` | `src/install/npm.rs` |
| `src/install/padding_checker.cp` | `src/install/padding_checker.rs` |
| `src/install/patch_install.cp` | `src/install/patch_install.rs` |
| `src/install/pnpm.cp` | `src/install/pnpm.rs` |
| `src/install/postinstall_optimizer.cp` | `src/install/postinstall_optimizer.rs` |
| `src/install/repository.cp` | `src/install/repository.rs` |
| `src/install/resolution.cp` | `src/css/values/resolution.rs`, `src/install/resolution.rs` |
| `src/install/resolvers/folder_resolver.cp` | `src/install/resolvers/folder_resolver.rs` |
| `src/install/versioned_url.cp` | `src/install/versioned_url.rs` |
| `src/install/windows-shim/BinLinkingShim.cp` | `src/install/windows-shim/BinLinkingShim.rs` |
| `src/install/windows-shim/bun_shim_impl.cp` | `src/install/windows-shim/bun_shim_impl.rs` |
| `src/install/yarn.cp` | `src/install/lockfile/printer/Yarn.rs`, `src/install/yarn.rs` |
| `src/install_jsc/dependency_jsc.cp` | `src/install_jsc/dependency_jsc.rs` |
| `src/install_jsc/hosted_git_info_jsc.cp` | `src/install_jsc/hosted_git_info_jsc.rs` |
| `src/install_jsc/ini_jsc.cp` | `src/install_jsc/ini_jsc.rs` |
| `src/install_jsc/install_binding.cp` | `src/install_jsc/install_binding.rs` |
| `src/install_jsc/npm_jsc.cp` | `src/install_jsc/npm_jsc.rs` |
| `src/install_jsc/update_request_jsc.cp` | `src/install_jsc/update_request_jsc.rs` |
| `src/install_types/ExternalString.cp` | _需按子系统/函数手工定位_ |
| `src/install_types/NodeLinker.cp` | `src/install_types/NodeLinker.rs` |
| `src/install_types/SemverString.cp` | _需按子系统/函数手工定位_ |
| `src/install_types/SlicedString.cp` | _需按子系统/函数手工定位_ |
| `src/interchange/interchange.cp` | _需按子系统/函数手工定位_ |
| `src/interchange/json.cp` | `src/parsers/json.rs`, `src/sql_jsc/postgres/types/json.rs` |
| `src/interchange/json5.cp` | `src/parsers/json5.rs` |
| `src/interchange/toml.cp` | `src/parsers/toml.rs` |
| `src/interchange/toml/lexer.cp` | `src/js_parser/lexer.rs`, `src/parsers/toml/lexer.rs` |
| `src/interchange/yaml.cp` | `src/parsers/yaml.rs` |
| `src/io/MaxBuf.cp` | `src/io/MaxBuf.rs` |
| `src/io/PipeReader.cp` | `src/io/PipeReader.rs` |
| `src/io/PipeWriter.cp` | `src/io/PipeWriter.rs` |
| `src/io/heap.cp` | `src/bun_core/heap.rs`, `src/io/heap.rs` |
| `src/io/io.cp` | `src/runtime/shell/IO.rs` |
| `src/io/openForWriting.cp` | `src/io/openForWriting.rs` |
| `src/io/pipes.cp` | `src/io/pipes.rs` |
| `src/io/source.cp` | `src/io/source.rs` |
| `src/js_parser/ast/ASTMemoryAllocator.cp` | `src/ast/ast_memory_allocator.rs` |
| `src/js_parser/ast/Ast.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/B.cp` | `src/ast/b.rs` |
| `src/js_parser/ast/Binding.cp` | `src/ast/binding.rs` |
| `src/js_parser/ast/BundledAst.cp` | `src/bundler/bundled_ast.rs` |
| `src/js_parser/ast/CharFreq.cp` | `src/ast/char_freq.rs` |
| `src/js_parser/ast/ConvertESMExportsForHmr.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/E.cp` | `src/ast/e.rs` |
| `src/js_parser/ast/Expr.cp` | `src/ast/expr.rs` |
| `src/js_parser/ast/G.cp` | `src/ast/g.rs` |
| `src/js_parser/ast/ImportScanner.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/KnownGlobal.cp` | `src/ast/known_global.rs` |
| `src/js_parser/ast/NewStore.cp` | `src/ast/new_store.rs` |
| `src/js_parser/ast/Op.cp` | `src/ast/op.rs` |
| `src/js_parser/ast/P.cp` | `src/js_parser/p.rs` |
| `src/js_parser/ast/Parser.cp` | `src/css/selectors/parser.rs`, `src/js_parser/parser.rs`, `src/md/parser.rs` |
| `src/js_parser/ast/S.cp` | `src/ast/s.rs` |
| `src/js_parser/ast/Scope.cp` | `src/ast/scope.rs`, `src/css/rules/scope.rs` |
| `src/js_parser/ast/ServerComponentBoundary.cp` | `src/ast/server_component_boundary.rs` |
| `src/js_parser/ast/SideEffects.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/Stmt.cp` | `src/ast/stmt.rs`, `src/runtime/shell/states/Stmt.rs` |
| `src/js_parser/ast/Symbol.cp` | `src/ast/symbol.rs` |
| `src/js_parser/ast/TS.cp` | `src/ast/ts.rs` |
| `src/js_parser/ast/TypeScript.cp` | `src/js_parser/typescript.rs` |
| `src/js_parser/ast/UseDirective.cp` | `src/ast/use_directive.rs` |
| `src/js_parser/ast/base.cp` | `src/ast/base.rs`, `src/runtime/shell/states/Base.rs` |
| `src/js_parser/ast/foldStringAddition.cp` | `src/ast/fold_string_addition.rs` |
| `src/js_parser/ast/lowerDecorators.cp` | `src/js_parser/lower/lower_decorators.rs` |
| `src/js_parser/ast/maybe.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/parse.cp` | `src/shell_parser/parse.rs`, `src/sql/postgres/protocol/Parse.rs` |
| `src/js_parser/ast/parseFn.cp` | `src/js_parser/parse/parse_fn.rs` |
| `src/js_parser/ast/parseImportExport.cp` | `src/js_parser/parse/parse_import_export.rs` |
| `src/js_parser/ast/parseJSXElement.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/parsePrefix.cp` | `src/js_parser/parse/parse_prefix.rs` |
| `src/js_parser/ast/parseProperty.cp` | `src/js_parser/parse/parse_property.rs` |
| `src/js_parser/ast/parseStmt.cp` | `src/js_parser/parse/parse_stmt.rs` |
| `src/js_parser/ast/parseSuffix.cp` | `src/js_parser/parse/parse_suffix.rs` |
| `src/js_parser/ast/parseTypescript.cp` | `src/js_parser/parse/parse_typescript.rs` |
| `src/js_parser/ast/repl_transforms.cp` | `src/js_parser/repl_transforms.rs` |
| `src/js_parser/ast/skipTypescript.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/symbols.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/visit.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/visitBinaryExpression.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/ast/visitExpr.cp` | `src/js_parser/visit/visit_expr.rs` |
| `src/js_parser/ast/visitStmt.cp` | `src/js_parser/visit/visit_stmt.rs` |
| `src/js_parser/js_parser.cp` | _需按子系统/函数手工定位_ |
| `src/js_parser/lexer.cp` | `src/js_parser/lexer.rs`, `src/parsers/toml/lexer.rs` |
| `src/js_parser/lexer/identifier.cp` | `src/bun_core/string/identifier.rs` |
| `src/js_parser/lexer_tables.cp` | `src/ast/lexer_tables.rs` |
| `src/js_parser/parser.cp` | `src/css/selectors/parser.rs`, `src/js_parser/parser.rs`, `src/md/parser.rs` |
| `src/js_parser/runtime.cp` | `src/ast/runtime.rs` |
| `src/js_parser_jsc/Macro.cp` | `src/js_parser_jsc/Macro.rs` |
| `src/js_parser_jsc/expr_jsc.cp` | `src/js_parser_jsc/expr_jsc.rs` |
| `src/js_printer/js_printer.cp` | _需按子系统/函数手工定位_ |
| `src/js_printer/renamer.cp` | `src/js_printer/renamer.rs` |
| `src/jsc/AbortSignal.cp` | `src/jsc/AbortSignal.rs` |
| `src/jsc/AnyPromise.cp` | `src/jsc/AnyPromise.rs` |
| `src/jsc/AsyncModule.cp` | `src/jsc/AsyncModule.rs` |
| `src/jsc/BuildMessage.cp` | `src/jsc/BuildMessage.rs` |
| `src/jsc/BunCPUProfiler.cp` | `src/jsc/BunCPUProfiler.rs` |
| `src/jsc/BunHeapProfiler.cp` | `src/jsc/BunHeapProfiler.rs` |
| `src/jsc/CachedBytecode.cp` | `src/jsc/CachedBytecode.rs` |
| `src/jsc/CallFrame.cp` | `src/jsc/CallFrame.rs` |
| `src/jsc/CommonAbortReason.cp` | `src/jsc/CommonAbortReason.rs` |
| `src/jsc/CommonStrings.cp` | `src/jsc/CommonStrings.rs` |
| `src/jsc/ConcurrentPromiseTask.cp` | `src/jsc/ConcurrentPromiseTask.rs` |
| `src/jsc/ConsoleObject.cp` | `src/jsc/ConsoleObject.rs` |
| `src/jsc/Counters.cp` | `src/jsc/Counters.rs` |
| `src/jsc/CppTask.cp` | `src/jsc/CppTask.rs` |
| `src/jsc/CustomGetterSetter.cp` | `src/jsc/CustomGetterSetter.rs` |
| `src/jsc/DOMFormData.cp` | `src/jsc/DOMFormData.rs` |
| `src/jsc/DOMURL.cp` | `src/jsc/DOMURL.rs` |
| `src/jsc/Debugger.cp` | `src/jsc/Debugger.rs` |
| `src/jsc/DecodedJSValue.cp` | `src/jsc/DecodedJSValue.rs` |
| `src/jsc/DeferredError.cp` | `src/jsc/DeferredError.rs` |
| `src/jsc/DeprecatedStrong.cp` | `src/jsc/DeprecatedStrong.rs` |
| `src/jsc/ErrorCode.cp` | `src/jsc/ErrorCode.rs` |
| `src/jsc/Errorable.cp` | `src/jsc/Errorable.rs` |
| `src/jsc/EventLoopHandle.cp` | `src/jsc/EventLoopHandle.rs` |
| `src/jsc/EventType.cp` | `src/jsc/EventType.rs` |
| `src/jsc/Exception.cp` | `src/jsc/Exception.rs` |
| `src/jsc/FFI.cp` | `src/jsc/FFI.rs` |
| `src/jsc/FetchHeaders.cp` | `src/jsc/FetchHeaders.rs` |
| `src/jsc/GarbageCollectionController.cp` | `src/jsc/GarbageCollectionController.rs` |
| `src/jsc/GetterSetter.cp` | `src/jsc/GetterSetter.rs` |
| `src/jsc/HTTPServerAgent.cp` | `src/jsc/HTTPServerAgent.rs` |
| `src/jsc/JSArray.cp` | `src/jsc/JSArray.rs` |
| `src/jsc/JSArrayIterator.cp` | `src/jsc/JSArrayIterator.rs` |
| `src/jsc/JSBigInt.cp` | `src/jsc/JSBigInt.rs` |
| `src/jsc/JSCScheduler.cp` | `src/jsc/JSCScheduler.rs` |
| `src/jsc/JSCell.cp` | `src/jsc/JSCell.rs` |
| `src/jsc/JSErrorCode.cp` | `src/jsc/JSErrorCode.rs` |
| `src/jsc/JSFunction.cp` | `src/jsc/JSFunction.rs` |
| `src/jsc/JSGlobalObject.cp` | `src/jsc/JSGlobalObject.rs` |
| `src/jsc/JSInternalPromise.cp` | `src/jsc/JSInternalPromise.rs` |
| `src/jsc/JSMap.cp` | `src/jsc/JSMap.rs` |
| `src/jsc/JSModuleLoader.cp` | `src/jsc/JSModuleLoader.rs` |
| `src/jsc/JSONLineBuffer.cp` | `src/jsc/JSONLineBuffer.rs` |
| `src/jsc/JSObject.cp` | `src/jsc/JSObject.rs` |
| `src/jsc/JSPromise.cp` | `src/jsc/JSPromise.rs` |
| `src/jsc/JSPromiseRejectionOperation.cp` | `src/jsc/JSPromiseRejectionOperation.rs` |
| `src/jsc/JSPropertyIterator.cp` | `src/jsc/JSPropertyIterator.rs` |
| `src/jsc/JSRef.cp` | `src/jsc/JSRef.rs` |
| `src/jsc/JSRuntimeType.cp` | `src/jsc/JSRuntimeType.rs` |
| `src/jsc/JSSecrets.cp` | `src/jsc/JSSecrets.rs` |
| `src/jsc/JSString.cp` | `src/jsc/JSString.rs` |
| `src/jsc/JSType.cp` | `src/jsc/JSType.rs` |
| `src/jsc/JSUint8Array.cp` | `src/jsc/JSUint8Array.rs` |
| `src/jsc/JSValue.cp` | `src/jsc/JSValue.rs` |
| `src/jsc/MarkedArgumentBuffer.cp` | `src/jsc/MarkedArgumentBuffer.rs` |
| `src/jsc/ModuleLoader.cp` | `src/jsc/ModuleLoader.rs` |
| `src/jsc/NodeModuleModule.cp` | `src/jsc/NodeModuleModule.rs` |
| `src/jsc/PosixSignalHandle.cp` | `src/jsc/PosixSignalHandle.rs` |
| `src/jsc/ProcessAutoKiller.cp` | `src/jsc/ProcessAutoKiller.rs` |
| `src/jsc/RefString.cp` | `src/jsc/RefString.rs` |
| `src/jsc/RegularExpression.cp` | `src/jsc/RegularExpression.rs` |
| `src/jsc/ResolveMessage.cp` | `src/jsc/ResolveMessage.rs` |
| `src/jsc/ResolvedSource.cp` | `src/jsc/ResolvedSource.rs` |
| `src/jsc/RuntimeTranspilerCache.cp` | `src/jsc/RuntimeTranspilerCache.rs` |
| `src/jsc/RuntimeTranspilerStore.cp` | `src/jsc/RuntimeTranspilerStore.rs` |
| `src/jsc/SavedSourceMap.cp` | `src/jsc/SavedSourceMap.rs` |
| `src/jsc/ScriptExecutionStatus.cp` | `src/jsc/ScriptExecutionStatus.rs` |
| `src/jsc/SourceProvider.cp` | `src/jsc/SourceProvider.rs`, `src/sourcemap_jsc/source_provider.rs` |
| `src/jsc/SourceType.cp` | `src/jsc/SourceType.rs` |
| `src/jsc/StringBuilder.cp` | `src/bun_core/string/StringBuilder.rs`, `src/jsc/StringBuilder.rs` |
| `src/jsc/Strong.cp` | `src/jsc/Strong.rs` |
| `src/jsc/SystemError.cp` | `src/jsc/SystemError.rs` |
| `src/jsc/Task.cp` | `src/jsc/Task.rs` |
| `src/jsc/TextCodec.cp` | `src/jsc/TextCodec.rs` |
| `src/jsc/TopExceptionScope.cp` | `src/jsc/TopExceptionScope.rs` |
| `src/jsc/URL.cp` | `src/css/values/url.rs`, `src/jsc/URL.rs` |
| `src/jsc/URLSearchParams.cp` | `src/jsc/URLSearchParams.rs` |
| `src/jsc/VM.cp` | `src/jsc/VM.rs` |
| `src/jsc/VirtualMachine.cp` | `src/jsc/VirtualMachine.rs` |
| `src/jsc/WTF.cp` | `src/bun_core/string/wtf.rs`, `src/bun_core/wtf.rs`, `src/jsc/WTF.rs` |
| `src/jsc/Weak.cp` | `src/jsc/Weak.rs` |
| `src/jsc/WorkTask.cp` | `src/jsc/WorkTask.rs` |
| `src/jsc/ZigErrorType.cp` | `src/jsc/ZigErrorType.rs` |
| `src/jsc/ZigException.cp` | `src/jsc/ZigException.rs` |
| `src/jsc/ZigStackFrame.cp` | `src/jsc/ZigStackFrame.rs` |
| `src/jsc/ZigStackFrameCode.cp` | `src/jsc/ZigStackFrameCode.rs` |
| `src/jsc/ZigStackFramePosition.cp` | `src/jsc/ZigStackFramePosition.rs` |
| `src/jsc/ZigStackTrace.cp` | `src/jsc/ZigStackTrace.rs` |
| `src/jsc/ZigString.cp` | `src/jsc/ZigString.rs` |
| `src/jsc/array_buffer.cp` | `src/jsc/array_buffer.rs` |
| `src/jsc/bindgen.cp` | `src/jsc/bindgen.rs` |
| `src/jsc/bindgen_test.cp` | `src/jsc/bindgen_test.rs` |
| `src/jsc/bindings/GeneratedBindings.cp` | `src/jsc/bindings/GeneratedBindings.rs` |
| `src/jsc/bindings/GeneratedJS2Native.cp` | `src/jsc/bindings/GeneratedJS2Native.rs`, `src/runtime/generated_js2native.rs` |
| `src/jsc/btjs.cp` | `src/jsc/btjs.rs` |
| `src/jsc/bun_string_jsc.cp` | `src/jsc/bun_string_jsc.rs` |
| `src/jsc/codegen.cp` | `src/jsc/codegen.rs` |
| `src/jsc/comptime_string_map_jsc.cp` | `src/jsc/comptime_string_map_jsc.rs` |
| `src/jsc/config.cp` | `src/jsc/config.rs` |
| `src/jsc/event_loop.cp` | `src/jsc/event_loop.rs` |
| `src/jsc/fmt_jsc.cp` | `src/jsc/fmt_jsc.rs` |
| `src/jsc/generated_classes_list.cp` | `src/jsc/generated_classes_list.rs` |
| `src/jsc/host_fn.cp` | `src/jsc/host_fn.rs` |
| `src/jsc/hot_reloader.cp` | `src/jsc/hot_reloader.rs` |
| `src/jsc/ipc.cp` | `src/jsc/ipc.rs` |
| `src/jsc/javascript_core_c_api.cp` | `src/jsc/javascript_core_c_api.rs` |
| `src/jsc/jsc.cp` | `src/sql_jsc/jsc.rs` |
| `src/jsc/rare_data.cp` | `src/jsc/rare_data.rs` |
| `src/jsc/resolve_path_jsc.cp` | `src/jsc/resolve_path_jsc.rs` |
| `src/jsc/resolver_jsc.cp` | `src/jsc/resolver_jsc.rs` |
| `src/jsc/sizes.cp` | `src/jsc/sizes.rs` |
| `src/jsc/static_export.cp` | `src/jsc/static_export.rs` |
| `src/jsc/uuid.cp` | `src/jsc/uuid.rs` |
| `src/jsc/virtual_machine_exports.cp` | `src/jsc/virtual_machine_exports.rs` |
| `src/jsc/web_worker.cp` | `src/jsc/web_worker.rs` |
| `src/jsc_stub.cp` | `src/jsc_stub.rs` |
| `src/libarchive/libarchive.cp` | _需按子系统/函数手工定位_ |
| `src/libarchive_sys/bindings.cp` | `src/libarchive_sys/bindings.rs` |
| `src/libdeflate_sys/libdeflate.cp` | `src/libdeflate_sys/libdeflate.rs` |
| `src/libuv_sys/libuv.cp` | `src/libuv_sys/libuv.rs` |
| `src/logger/logger.cp` | _需按子系统/函数手工定位_ |
| `src/logger_jsc/logger_jsc.cp` | _需按子系统/函数手工定位_ |
| `src/lolhtml_sys/lol_html.cp` | `src/lolhtml_sys/lol_html.rs` |
| `src/main.cp` | `src/install/windows-shim/main.rs` |
| `src/main_test.cp` | `src/main_test.rs` |
| `src/main_wasm.cp` | `src/main_wasm.rs` |
| `src/md/ansi_renderer.cp` | `src/md/ansi_renderer.rs` |
| `src/md/autolinks.cp` | `src/md/autolinks.rs` |
| `src/md/blocks.cp` | `src/md/blocks.rs` |
| `src/md/containers.cp` | `src/md/containers.rs` |
| `src/md/entity.cp` | `src/md/entity.rs` |
| `src/md/helpers.cp` | `src/md/helpers.rs` |
| `src/md/html_renderer.cp` | `src/md/html_renderer.rs` |
| `src/md/inlines.cp` | `src/md/inlines.rs` |
| `src/md/line_analysis.cp` | `src/md/line_analysis.rs` |
| `src/md/links.cp` | `src/md/links.rs` |
| `src/md/parser.cp` | `src/css/selectors/parser.rs`, `src/js_parser/parser.rs`, `src/md/parser.rs` |
| `src/md/ref_defs.cp` | `src/md/ref_defs.rs` |
| `src/md/render_blocks.cp` | `src/md/render_blocks.rs` |
| `src/md/root.cp` | `src/md/root.rs` |
| `src/md/types.cp` | `src/md/types.rs`, `src/runtime/node/types.rs` |
| `src/md/unicode.cp` | `src/bun_core/string/immutable/unicode.rs`, `src/md/unicode.rs` |
| `src/meta/bits.cp` | `src/meta/bits.rs` |
| `src/meta/meta.cp` | `src/install/lockfile/Package/Meta.rs`, `src/ptr/meta.rs` |
| `src/meta/tagged_union.cp` | `src/meta/tagged_union.rs` |
| `src/meta/traits.cp` | `src/meta/traits.rs` |
| `src/mimalloc_sys/mimalloc.cp` | `src/mimalloc_sys/mimalloc.rs` |
| `src/napi/napi.cp` | _需按子系统/函数手工定位_ |
| `src/options_types/BundleEnums.cp` | `src/options_types/bundle_enums.rs` |
| `src/options_types/CodeCoverageOptions.cp` | `src/options_types/code_coverage_options.rs` |
| `src/options_types/CommandTag.cp` | `src/options_types/command_tag.rs`, `src/sql/postgres/CommandTag.rs` |
| `src/options_types/CompileTarget.cp` | `src/options_types/compile_target.rs` |
| `src/options_types/Context.cp` | `src/css/context.rs`, `src/options_types/context.rs`, `src/uws_sys/quic/Context.rs` |
| `src/options_types/GlobalCache.cp` | `src/options_types/global_cache.rs` |
| `src/options_types/OfflineMode.cp` | `src/options_types/offline_mode.rs` |
| `src/options_types/import_record.cp` | `src/ast/import_record.rs` |
| `src/options_types/schema.cp` | `src/analytics/schema.rs`, `src/options_types/schema.rs` |
| `src/patch/patch.cp` | _需按子系统/函数手工定位_ |
| `src/patch_jsc/testing.cp` | `src/patch_jsc/testing.rs` |
| `src/paths/EnvPath.cp` | `src/paths/EnvPath.rs` |
| `src/paths/Path.cp` | `src/paths/Path.rs`, `src/runtime/node/path.rs` |
| `src/paths/path_buffer_pool.cp` | `src/paths/path_buffer_pool.rs` |
| `src/paths/paths.cp` | _需按子系统/函数手工定位_ |
| `src/paths/resolve_path.cp` | `src/paths/resolve_path.rs` |
| `src/perf/generated_perf_trace_events.cp` | `src/perf/generated_perf_trace_events.rs` |
| `src/perf/hw_timer.cp` | `src/perf/hw_timer.rs` |
| `src/perf/perf.cp` | _需按子系统/函数手工定位_ |
| `src/perf/system_timer.cp` | `src/perf/system_timer.rs` |
| `src/perf/tracy.cp` | `src/perf/tracy.rs` |
| `src/picohttp/picohttp.cp` | _需按子系统/函数手工定位_ |
| `src/picohttp_sys/picohttpparser.cp` | `src/picohttp_sys/picohttpparser.rs` |
| `src/platform/darwin.cp` | `src/platform/darwin.rs` |
| `src/platform/linux.cp` | `src/platform/linux.rs` |
| `src/ptr/Cow.cp` | `src/ptr/Cow.rs` |
| `src/ptr/CowSlice.cp` | `src/ptr/CowSlice.rs` |
| `src/ptr/external_shared.cp` | `src/bun_core/external_shared.rs` |
| `src/ptr/meta.cp` | `src/install/lockfile/Package/Meta.rs`, `src/ptr/meta.rs` |
| `src/ptr/owned.cp` | `src/ptr/owned.rs` |
| `src/ptr/ptr.cp` | _需按子系统/函数手工定位_ |
| `src/ptr/raw_ref_count.cp` | `src/ptr/raw_ref_count.rs` |
| `src/ptr/ref_count.cp` | `src/ptr/ref_count.rs` |
| `src/ptr/shared.cp` | `src/ptr/shared.rs`, `src/zlib_sys/shared.rs` |
| `src/ptr/tagged_pointer.cp` | `src/ptr/tagged_pointer.rs` |
| `src/ptr/weak_ptr.cp` | `src/ptr/weak_ptr.rs` |
| `src/resolve_builtins/HardcodedModule.cp` | `src/resolve_builtins/HardcodedModule.rs` |
| `src/resolver/data_url.cp` | `src/resolver/data_url.rs` |
| `src/resolver/dir_info.cp` | `src/resolver/dir_info.rs` |
| `src/resolver/fs.cp` | `src/resolver/fs.rs` |
| `src/resolver/fs/stat_hash.cp` | `src/resolver/fs/stat_hash.rs` |
| `src/resolver/node_fallbacks.cp` | `src/resolver/node_fallbacks.rs` |
| `src/resolver/package_json.cp` | `src/resolver/package_json.rs` |
| `src/resolver/resolver.cp` | _需按子系统/函数手工定位_ |
| `src/resolver/tsconfig_json.cp` | `src/resolver/tsconfig_json.rs` |
| `src/router/ParamMap.cp` | _需按子系统/函数手工定位_ |
| `src/router/Route.cp` | _需按子系统/函数手工定位_ |
| `src/router/Router.cp` | _需按子系统/函数手工定位_ |
| `src/router/route_types.cp` | _需按子系统/函数手工定位_ |
| `src/router/router.cp` | _需按子系统/函数手工定位_ |
| `src/runtime/api.cp` | `src/runtime/api.rs` |
| `src/runtime/api/Archive.cp` | `src/runtime/api/Archive.rs` |
| `src/runtime/api/BunObject.cp` | `src/runtime/api/BunObject.rs` |
| `src/runtime/api/HashObject.cp` | `src/runtime/api/HashObject.rs` |
| `src/runtime/api/JSBundler.cp` | `src/runtime/api/JSBundler.rs` |
| `src/runtime/api/JSON5Object.cp` | `src/runtime/api/JSON5Object.rs` |
| `src/runtime/api/JSONCObject.cp` | `src/runtime/api/JSONCObject.rs` |
| `src/runtime/api/JSTranspiler.cp` | `src/runtime/api/JSTranspiler.rs` |
| `src/runtime/api/MarkdownObject.cp` | `src/runtime/api/MarkdownObject.rs` |
| `src/runtime/api/NativePromiseContext.cp` | `src/runtime/api/NativePromiseContext.rs` |
| `src/runtime/api/TOMLObject.cp` | `src/runtime/api/TOMLObject.rs` |
| `src/runtime/api/UnsafeObject.cp` | `src/runtime/api/UnsafeObject.rs` |
| `src/runtime/api/YAMLObject.cp` | `src/runtime/api/YAMLObject.rs` |
| `src/runtime/api/bun/SSLContextCache.cp` | `src/runtime/api/bun/SSLContextCache.rs` |
| `src/runtime/api/bun/SecureContext.cp` | `src/runtime/api/bun/SecureContext.rs` |
| `src/runtime/api/bun/Terminal.cp` | `src/runtime/api/bun/Terminal.rs` |
| `src/runtime/api/bun/h2_frame_parser.cp` | `src/runtime/api/bun/h2_frame_parser.rs` |
| `src/runtime/api/bun/js_bun_spawn_bindings.cp` | `src/runtime/api/bun/js_bun_spawn_bindings.rs` |
| `src/runtime/api/bun/process.cp` | `src/runtime/api/bun/process.rs`, `src/spawn/process.rs` |
| `src/runtime/api/bun/spawn.cp` | `src/runtime/api/bun/spawn.rs` |
| `src/runtime/api/bun/spawn/stdio.cp` | `src/runtime/api/bun/spawn/stdio.rs` |
| `src/runtime/api/bun/subprocess.cp` | `src/runtime/api/bun/subprocess.rs` |
| `src/runtime/api/bun/subprocess/Readable.cp` | `src/runtime/api/bun/subprocess/Readable.rs` |
| `src/runtime/api/bun/subprocess/ResourceUsage.cp` | `src/runtime/api/bun/subprocess/ResourceUsage.rs` |
| `src/runtime/api/bun/subprocess/StaticPipeWriter.cp` | `src/runtime/api/bun/subprocess/StaticPipeWriter.rs`, `src/spawn/static_pipe_writer.rs` |
| `src/runtime/api/bun/subprocess/SubprocessPipeReader.cp` | `src/runtime/api/bun/subprocess/SubprocessPipeReader.rs` |
| `src/runtime/api/bun/subprocess/Writable.cp` | `src/runtime/api/bun/subprocess/Writable.rs` |
| `src/runtime/api/bun/x509.cp` | `src/runtime/api/bun/x509.rs` |
| `src/runtime/api/crash_handler_jsc.cp` | `src/runtime/api/crash_handler_jsc.rs` |
| `src/runtime/api/cron.cp` | `src/runtime/api/cron.rs` |
| `src/runtime/api/cron_parser.cp` | `src/runtime/api/cron_parser.rs` |
| `src/runtime/api/csrf_jsc.cp` | `src/runtime/api/csrf_jsc.rs` |
| `src/runtime/api/filesystem_router.cp` | `src/runtime/api/filesystem_router.rs` |
| `src/runtime/api/glob.cp` | `src/runtime/api/glob.rs` |
| `src/runtime/api/html_rewriter.cp` | `src/runtime/api/html_rewriter.rs` |
| `src/runtime/api/lolhtml_jsc.cp` | `src/runtime/api/lolhtml_jsc.rs` |
| `src/runtime/api/standalone_graph_jsc.cp` | `src/runtime/api/standalone_graph_jsc.rs` |
| `src/runtime/crypto/CryptoHasher.cp` | `src/runtime/crypto/CryptoHasher.rs` |
| `src/runtime/crypto/EVP.cp` | `src/runtime/crypto/EVP.rs` |
| `src/runtime/crypto/HMAC.cp` | `src/runtime/crypto/HMAC.rs`, `src/sha_hmac/hmac.rs` |
| `src/runtime/crypto/PBKDF2.cp` | `src/runtime/crypto/PBKDF2.rs` |
| `src/runtime/crypto/PasswordObject.cp` | `src/runtime/crypto/PasswordObject.rs` |
| `src/runtime/crypto/boringssl_jsc.cp` | `src/runtime/crypto/boringssl_jsc.rs` |
| `src/runtime/crypto/crypto.cp` | `src/runtime/webcore/Crypto.rs` |
| `src/runtime/dns_jsc/cares_jsc.cp` | `src/runtime/dns_jsc/cares_jsc.rs` |
| `src/runtime/dns_jsc/dns.cp` | `src/runtime/dns_jsc/dns.rs` |
| `src/runtime/dns_jsc/options_jsc.cp` | `src/bundler_jsc/options_jsc.rs`, `src/runtime/dns_jsc/options_jsc.rs` |
| `src/runtime/ffi/FFIObject.cp` | `src/runtime/ffi/FFIObject.rs` |
| `src/runtime/ffi/ffi.cp` | `src/jsc/FFI.rs` |
| `src/runtime/image/Image.cp` | `src/css/values/image.rs`, `src/runtime/image/Image.rs` |
| `src/runtime/image/backend_coregraphics.cp` | `src/runtime/image/backend_coregraphics.rs` |
| `src/runtime/image/backend_wic.cp` | `src/runtime/image/backend_wic.rs` |
| `src/runtime/image/codec_bmp.cp` | `src/runtime/image/codec_bmp.rs` |
| `src/runtime/image/codec_gif.cp` | `src/runtime/image/codec_gif.rs` |
| `src/runtime/image/codec_jpeg.cp` | `src/runtime/image/codec_jpeg.rs` |
| `src/runtime/image/codec_png.cp` | `src/runtime/image/codec_png.rs` |
| `src/runtime/image/codec_webp.cp` | `src/runtime/image/codec_webp.rs` |
| `src/runtime/image/codecs.cp` | `src/runtime/image/codecs.rs` |
| `src/runtime/image/exif.cp` | `src/runtime/image/exif.rs` |
| `src/runtime/image/quantize.cp` | `src/runtime/image/quantize.rs` |
| `src/runtime/image/thumbhash.cp` | `src/runtime/image/thumbhash.rs` |
| `src/runtime/node.cp` | `src/runtime/node.rs` |
| `src/runtime/node/Stat.cp` | `src/runtime/node/Stat.rs` |
| `src/runtime/node/StatFS.cp` | `src/runtime/node/StatFS.rs` |
| `src/runtime/node/assert/myers_diff.cp` | `src/runtime/node/assert/myers_diff.rs` |
| `src/runtime/node/buffer.cp` | `src/runtime/node/buffer.rs` |
| `src/runtime/node/dir_iterator.cp` | `src/runtime/node/dir_iterator.rs` |
| `src/runtime/node/fs_events.cp` | `src/runtime/node/fs_events.rs` |
| `src/runtime/node/net/BlockList.cp` | `src/runtime/node/net/BlockList.rs` |
| `src/runtime/node/node_assert.cp` | `src/runtime/node/node_assert.rs` |
| `src/runtime/node/node_assert_binding.cp` | `src/runtime/node/node_assert_binding.rs` |
| `src/runtime/node/node_cluster_binding.cp` | `src/runtime/node/node_cluster_binding.rs` |
| `src/runtime/node/node_crypto_binding.cp` | `src/runtime/node/node_crypto_binding.rs` |
| `src/runtime/node/node_error_binding.cp` | `src/runtime/node/node_error_binding.rs` |
| `src/runtime/node/node_fs.cp` | `src/runtime/node/node_fs.rs` |
| `src/runtime/node/node_fs_binding.cp` | `src/runtime/node/node_fs_binding.rs` |
| `src/runtime/node/node_fs_constant.cp` | `src/runtime/node/node_fs_constant.rs` |
| `src/runtime/node/node_fs_stat_watcher.cp` | `src/runtime/node/node_fs_stat_watcher.rs` |
| `src/runtime/node/node_fs_watcher.cp` | `src/runtime/node/node_fs_watcher.rs` |
| `src/runtime/node/node_http_binding.cp` | `src/runtime/node/node_http_binding.rs` |
| `src/runtime/node/node_net_binding.cp` | `src/runtime/node/node_net_binding.rs` |
| `src/runtime/node/node_os.cp` | `src/runtime/node/node_os.rs` |
| `src/runtime/node/node_process.cp` | `src/runtime/node/node_process.rs` |
| `src/runtime/node/node_util_binding.cp` | `src/runtime/node/node_util_binding.rs` |
| `src/runtime/node/node_zlib_binding.cp` | `src/runtime/node/node_zlib_binding.rs` |
| `src/runtime/node/nodejs_error_code.cp` | `src/runtime/node/nodejs_error_code.rs` |
| `src/runtime/node/os/constants.cp` | `src/runtime/node/os/constants.rs` |
| `src/runtime/node/path.cp` | `src/paths/Path.rs`, `src/runtime/node/path.rs` |
| `src/runtime/node/path_watcher.cp` | `src/runtime/node/path_watcher.rs` |
| `src/runtime/node/time_like.cp` | `src/runtime/node/time_like.rs` |
| `src/runtime/node/types.cp` | `src/md/types.rs`, `src/runtime/node/types.rs` |
| `src/runtime/node/util/parse_args.cp` | `src/runtime/node/util/parse_args.rs` |
| `src/runtime/node/util/parse_args_utils.cp` | `src/runtime/node/util/parse_args_utils.rs` |
| `src/runtime/node/util/validators.cp` | `src/runtime/node/util/validators.rs` |
| `src/runtime/node/uv_signal_handle_windows.cp` | `src/runtime/node/uv_signal_handle_windows.rs` |
| `src/runtime/node/win_watcher.cp` | `src/runtime/node/win_watcher.rs` |
| `src/runtime/node/zlib/NativeBrotli.cp` | `src/runtime/node/zlib/NativeBrotli.rs` |
| `src/runtime/node/zlib/NativeZlib.cp` | `src/runtime/node/zlib/NativeZlib.rs` |
| `src/runtime/node/zlib/NativeZstd.cp` | `src/runtime/node/zlib/NativeZstd.rs` |
| `src/runtime/server/AnyRequestContext.cp` | `src/runtime/server/AnyRequestContext.rs` |
| `src/runtime/server/FileResponseStream.cp` | `src/runtime/server/FileResponseStream.rs` |
| `src/runtime/server/FileRoute.cp` | `src/runtime/server/FileRoute.rs` |
| `src/runtime/server/HTMLBundle.cp` | `src/runtime/server/HTMLBundle.rs` |
| `src/runtime/server/HTTPStatusText.cp` | `src/runtime/server/HTTPStatusText.rs` |
| `src/runtime/server/InspectorBunFrontendDevServerAgent.cp` | `src/runtime/server/InspectorBunFrontendDevServerAgent.rs` |
| `src/runtime/server/NodeHTTPResponse.cp` | `src/runtime/server/NodeHTTPResponse.rs` |
| `src/runtime/server/RangeRequest.cp` | `src/runtime/server/RangeRequest.rs` |
| `src/runtime/server/RequestContext.cp` | `src/runtime/server/RequestContext.rs` |
| `src/runtime/server/ServerConfig.cp` | `src/runtime/server/ServerConfig.rs` |
| `src/runtime/server/ServerWebSocket.cp` | `src/runtime/server/ServerWebSocket.rs` |
| `src/runtime/server/StaticRoute.cp` | `src/runtime/server/StaticRoute.rs` |
| `src/runtime/server/WebSocketServerContext.cp` | `src/runtime/server/WebSocketServerContext.rs` |
| `src/runtime/server/server.cp` | _需按子系统/函数手工定位_ |
| `src/runtime/socket/Handlers.cp` | `src/runtime/socket/Handlers.rs` |
| `src/runtime/socket/Listener.cp` | `src/runtime/socket/Listener.rs` |
| `src/runtime/socket/SSLConfig.cp` | `src/http/ssl_config.rs`, `src/runtime/socket/SSLConfig.rs` |
| `src/runtime/socket/SocketAddress.cp` | `src/runtime/socket/SocketAddress.rs` |
| `src/runtime/socket/UpgradedDuplex.cp` | `src/runtime/socket/UpgradedDuplex.rs` |
| `src/runtime/socket/WindowsNamedPipe.cp` | `src/runtime/socket/WindowsNamedPipe.rs` |
| `src/runtime/socket/WindowsNamedPipeContext.cp` | `src/runtime/socket/WindowsNamedPipeContext.rs` |
| `src/runtime/socket/socket.cp` | `src/uws_sys/quic/Socket.rs`, `src/uws_sys/socket.rs` |
| `src/runtime/socket/ssl_wrapper.cp` | _需按子系统/函数手工定位_ |
| `src/runtime/socket/tls_socket_functions.cp` | `src/runtime/socket/tls_socket_functions.rs` |
| `src/runtime/socket/udp_socket.cp` | `src/runtime/socket/udp_socket.rs` |
| `src/runtime/socket/uws_dispatch.cp` | `src/runtime/socket/uws_dispatch.rs` |
| `src/runtime/socket/uws_handlers.cp` | `src/runtime/socket/uws_handlers.rs` |
| `src/runtime/socket/uws_jsc.cp` | `src/runtime/socket/uws_jsc.rs` |
| `src/runtime/timer/DateHeaderTimer.cp` | `src/runtime/timer/DateHeaderTimer.rs` |
| `src/runtime/timer/EventLoopDelayMonitor.cp` | `src/runtime/timer/EventLoopDelayMonitor.rs` |
| `src/runtime/timer/ImmediateObject.cp` | `src/runtime/timer/ImmediateObject.rs` |
| `src/runtime/timer/TimeoutObject.cp` | `src/runtime/timer/TimeoutObject.rs` |
| `src/runtime/timer/Timer.cp` | `src/runtime/timer/Timer.rs`, `src/uws_sys/Timer.rs` |
| `src/runtime/timer/TimerObjectInternals.cp` | `src/runtime/timer/timer_object_internals.rs` |
| `src/runtime/timer/WTFTimer.cp` | `src/runtime/timer/WTFTimer.rs` |
| `src/runtime/valkey_jsc/ValkeyCommand.cp` | `src/runtime/valkey_jsc/ValkeyCommand.rs` |
| `src/runtime/valkey_jsc/ValkeyContext.cp` | `src/runtime/valkey_jsc/ValkeyContext.rs` |
| `src/runtime/valkey_jsc/index.cp` | `src/runtime/valkey_jsc/index.rs` |
| `src/runtime/valkey_jsc/js_valkey.cp` | `src/runtime/valkey_jsc/js_valkey.rs` |
| `src/runtime/valkey_jsc/js_valkey_functions.cp` | `src/runtime/valkey_jsc/js_valkey_functions.rs` |
| `src/runtime/valkey_jsc/protocol_jsc.cp` | `src/runtime/valkey_jsc/protocol_jsc.rs` |
| `src/runtime/valkey_jsc/valkey.cp` | `src/runtime/valkey_jsc/valkey.rs` |
| `src/runtime/webcore.cp` | `src/runtime/webcore.rs` |
| `src/runtime/webcore/ArrayBufferSink.cp` | `src/runtime/webcore/ArrayBufferSink.rs` |
| `src/runtime/webcore/BakeResponse.cp` | `src/runtime/webcore/BakeResponse.rs` |
| `src/runtime/webcore/Blob.cp` | `src/runtime/webcore/Blob.rs` |
| `src/runtime/webcore/Body.cp` | `src/runtime/webcore/Body.rs` |
| `src/runtime/webcore/ByteBlobLoader.cp` | `src/runtime/webcore/ByteBlobLoader.rs` |
| `src/runtime/webcore/ByteStream.cp` | `src/runtime/webcore/ByteStream.rs` |
| `src/runtime/webcore/CookieMap.cp` | `src/runtime/webcore/CookieMap.rs` |
| `src/runtime/webcore/Crypto.cp` | `src/runtime/webcore/Crypto.rs` |
| `src/runtime/webcore/EncodingLabel.cp` | `src/runtime/webcore/EncodingLabel.rs` |
| `src/runtime/webcore/FileReader.cp` | `src/runtime/webcore/FileReader.rs` |
| `src/runtime/webcore/FileSink.cp` | `src/runtime/webcore/FileSink.rs` |
| `src/runtime/webcore/FormData.cp` | `src/runtime/webcore/FormData.rs` |
| `src/runtime/webcore/ObjectURLRegistry.cp` | `src/runtime/webcore/ObjectURLRegistry.rs` |
| `src/runtime/webcore/ReadableStream.cp` | `src/runtime/webcore/ReadableStream.rs` |
| `src/runtime/webcore/Request.cp` | `src/runtime/webcore/Request.rs`, `src/uws_sys/Request.rs` |
| `src/runtime/webcore/Response.cp` | `src/runtime/webcore/Response.rs`, `src/uws_sys/Response.rs` |
| `src/runtime/webcore/ResumableSink.cp` | `src/runtime/webcore/ResumableSink.rs` |
| `src/runtime/webcore/S3Client.cp` | `src/runtime/webcore/S3Client.rs` |
| `src/runtime/webcore/S3File.cp` | `src/runtime/webcore/S3File.rs` |
| `src/runtime/webcore/S3Stat.cp` | `src/runtime/webcore/S3Stat.rs` |
| `src/runtime/webcore/ScriptExecutionContext.cp` | `src/runtime/webcore/ScriptExecutionContext.rs` |
| `src/runtime/webcore/Sink.cp` | `src/runtime/webcore/Sink.rs` |
| `src/runtime/webcore/TextDecoder.cp` | `src/runtime/webcore/TextDecoder.rs` |
| `src/runtime/webcore/TextEncoder.cp` | `src/runtime/webcore/TextEncoder.rs` |
| `src/runtime/webcore/TextEncoderStreamEncoder.cp` | `src/runtime/webcore/TextEncoderStreamEncoder.rs` |
| `src/runtime/webcore/blob/Store.cp` | `src/install/isolated_install/Store.rs`, `src/runtime/webcore/blob/Store.rs` |
| `src/runtime/webcore/blob/copy_file.cp` | `src/runtime/webcore/blob/copy_file.rs`, `src/sys/copy_file.rs` |
| `src/runtime/webcore/blob/read_file.cp` | `src/runtime/webcore/blob/read_file.rs` |
| `src/runtime/webcore/blob/write_file.cp` | `src/runtime/webcore/blob/write_file.rs` |
| `src/runtime/webcore/encoding.cp` | `src/http_types/Encoding.rs`, `src/runtime/webcore/encoding.rs` |
| `src/runtime/webcore/fetch.cp` | `src/runtime/webcore/fetch.rs` |
| `src/runtime/webcore/fetch/FetchTasklet.cp` | `src/runtime/webcore/fetch/FetchTasklet.rs` |
| `src/runtime/webcore/prompt.cp` | `src/runtime/webcore/prompt.rs` |
| `src/runtime/webcore/s3/client.cp` | `src/runtime/webcore/s3/client.rs` |
| `src/runtime/webcore/s3/credentials_jsc.cp` | `src/runtime/webcore/s3/credentials_jsc.rs` |
| `src/runtime/webcore/s3/download_stream.cp` | `src/runtime/webcore/s3/download_stream.rs` |
| `src/runtime/webcore/s3/error_jsc.cp` | `src/css_jsc/error_jsc.rs`, `src/runtime/webcore/s3/error_jsc.rs`, `src/sql_jsc/postgres/error_jsc.rs` (+1) |
| `src/runtime/webcore/s3/list_objects.cp` | `src/runtime/webcore/s3/list_objects.rs` |
| `src/runtime/webcore/s3/multipart.cp` | `src/runtime/webcore/s3/multipart.rs` |
| `src/runtime/webcore/s3/multipart_options.cp` | `src/runtime/webcore/s3/multipart_options.rs` |
| `src/runtime/webcore/s3/simple_request.cp` | `src/runtime/webcore/s3/simple_request.rs` |
| `src/runtime/webcore/streams.cp` | `src/runtime/webcore/streams.rs` |
| `src/runtime/webview/ChromeProcess.cp` | `src/runtime/webview/ChromeProcess.rs` |
| `src/runtime/webview/HostProcess.cp` | `src/runtime/webview/HostProcess.rs` |
| `src/s3_signing/acl.cp` | `src/s3_signing/acl.rs` |
| `src/s3_signing/credentials.cp` | `src/s3_signing/credentials.rs` |
| `src/s3_signing/error.cp` | `src/css/error.rs`, `src/s3_signing/error.rs`, `src/sys/Error.rs` |
| `src/s3_signing/storage_class.cp` | `src/s3_signing/storage_class.rs` |
| `src/safety/CriticalSection.cp` | `src/safety/CriticalSection.rs` |
| `src/safety/ThreadLock.cp` | `src/safety/ThreadLock.rs` |
| `src/safety/alloc.cp` | `src/safety/alloc.rs` |
| `src/safety/asan.cp` | `src/safety/asan.rs` |
| `src/safety/safety.cp` | _需按子系统/函数手工定位_ |
| `src/safety/thread_id.cp` | `src/bun_core/thread_id.rs`, `src/safety/thread_id.rs` |
| `src/semver/SemverQuery.cp` | `src/semver/SemverQuery.rs` |
| `src/semver/SemverRange.cp` | `src/semver/SemverRange.rs` |
| `src/semver/Version.cp` | `src/semver/Version.rs` |
| `src/semver/semver.cp` | _需按子系统/函数手工定位_ |
| `src/semver_jsc/SemverObject.cp` | `src/semver_jsc/SemverObject.rs` |
| `src/semver_jsc/SemverString_jsc.cp` | `src/semver_jsc/SemverString_jsc.rs` |
| `src/sha_hmac/hmac.cp` | `src/runtime/crypto/HMAC.rs`, `src/sha_hmac/hmac.rs` |
| `src/sha_hmac/sha.cp` | `src/sha_hmac/sha.rs` |
| `src/shell/AllocScope.cp` | _需按子系统/函数手工定位_ |
| `src/shell/Builtin.cp` | `src/runtime/shell/Builtin.rs` |
| `src/shell/EnvMap.cp` | `src/runtime/shell/EnvMap.rs` |
| `src/shell/EnvStr.cp` | `src/runtime/shell/EnvStr.rs` |
| `src/shell/IO.cp` | `src/runtime/shell/IO.rs` |
| `src/shell/IOReader.cp` | `src/runtime/shell/IOReader.rs` |
| `src/shell/IOWriter.cp` | `src/runtime/shell/IOWriter.rs` |
| `src/shell/ParsedShellScript.cp` | `src/runtime/shell/ParsedShellScript.rs` |
| `src/shell/RefCountedStr.cp` | `src/runtime/shell/RefCountedStr.rs` |
| `src/shell/Yield.cp` | `src/runtime/shell/Yield.rs` |
| `src/shell/builtin/basename.cp` | `src/runtime/shell/builtin/basename.rs` |
| `src/shell/builtin/cat.cp` | `src/runtime/shell/builtin/cat.rs` |
| `src/shell/builtin/cd.cp` | `src/runtime/shell/builtin/cd.rs` |
| `src/shell/builtin/cp.cp` | `src/runtime/shell/builtin/cp.rs` |
| `src/shell/builtin/dirname.cp` | `src/runtime/shell/builtin/dirname.rs` |
| `src/shell/builtin/echo.cp` | `src/runtime/shell/builtin/echo.rs` |
| `src/shell/builtin/exit.cp` | `src/runtime/shell/builtin/exit.rs` |
| `src/shell/builtin/export.cp` | `src/runtime/shell/builtin/export.rs` |
| `src/shell/builtin/ls.cp` | `src/runtime/shell/builtin/ls.rs` |
| `src/shell/builtin/mkdir.cp` | `src/runtime/shell/builtin/mkdir.rs` |
| `src/shell/builtin/mv.cp` | `src/runtime/shell/builtin/mv.rs` |
| `src/shell/builtin/pwd.cp` | `src/runtime/shell/builtin/pwd.rs` |
| `src/shell/builtin/rm.cp` | `src/runtime/shell/builtin/rm.rs` |
| `src/shell/builtin/seq.cp` | `src/runtime/shell/builtin/seq.rs` |
| `src/shell/builtin/touch.cp` | `src/runtime/shell/builtin/touch.rs` |
| `src/shell/builtin/which.cp` | `src/runtime/shell/builtin/which.rs` |
| `src/shell/builtin/yes.cp` | `src/runtime/shell/builtin/yes.rs` |
| `src/shell/interpreter.cp` | `src/runtime/shell/interpreter.rs` |
| `src/shell/shell.cp` | _需按子系统/函数手工定位_ |
| `src/shell/states/Assigns.cp` | `src/runtime/shell/states/Assigns.rs` |
| `src/shell/states/Async.cp` | `src/runtime/shell/states/Async.rs` |
| `src/shell/states/Base.cp` | `src/ast/base.rs`, `src/runtime/shell/states/Base.rs` |
| `src/shell/states/Binary.cp` | `src/runtime/shell/states/Binary.rs` |
| `src/shell/states/Cmd.cp` | `src/runtime/shell/states/Cmd.rs` |
| `src/shell/states/CondExpr.cp` | `src/runtime/shell/states/CondExpr.rs` |
| `src/shell/states/Expansion.cp` | `src/runtime/shell/states/Expansion.rs` |
| `src/shell/states/If.cp` | `src/runtime/shell/states/If.rs` |
| `src/shell/states/Pipeline.cp` | `src/runtime/shell/states/Pipeline.rs` |
| `src/shell/states/Script.cp` | `src/runtime/shell/states/Script.rs` |
| `src/shell/states/Stmt.cp` | `src/ast/stmt.rs`, `src/runtime/shell/states/Stmt.rs` |
| `src/shell/states/Subshell.cp` | `src/runtime/shell/states/Subshell.rs` |
| `src/shell/subproc.cp` | `src/runtime/shell/subproc.rs` |
| `src/shell/util.cp` | `src/bun_core/util.rs`, `src/runtime/shell/util.rs` |
| `src/shell_parser/braces.cp` | `src/shell_parser/braces.rs` |
| `src/simdutf_sys/simdutf.cp` | `src/simdutf_sys/simdutf.rs` |
| `src/sourcemap/Chunk.cp` | `src/bundler/Chunk.rs`, `src/sourcemap/Chunk.rs` |
| `src/sourcemap/InternalSourceMap.cp` | `src/sourcemap/InternalSourceMap.rs` |
| `src/sourcemap/LineOffsetTable.cp` | `src/sourcemap/LineOffsetTable.rs` |
| `src/sourcemap/Mapping.cp` | `src/sourcemap/Mapping.rs` |
| `src/sourcemap/ParsedSourceMap.cp` | `src/sourcemap/ParsedSourceMap.rs` |
| `src/sourcemap/VLQ.cp` | _需按子系统/函数手工定位_ |
| `src/sourcemap/sourcemap.cp` | `src/css/sourcemap.rs` |
| `src/sourcemap_jsc/CodeCoverage.cp` | `src/sourcemap_jsc/CodeCoverage.rs` |
| `src/sourcemap_jsc/JSSourceMap.cp` | `src/sourcemap_jsc/JSSourceMap.rs` |
| `src/sourcemap_jsc/internal_jsc.cp` | `src/sourcemap_jsc/internal_jsc.rs` |
| `src/sourcemap_jsc/source_provider.cp` | `src/jsc/SourceProvider.rs`, `src/sourcemap_jsc/source_provider.rs` |
| `src/sql/mysql/AuthMethod.cp` | `src/sql/mysql/AuthMethod.rs` |
| `src/sql/mysql/Capabilities.cp` | `src/sql/mysql/Capabilities.rs` |
| `src/sql/mysql/ConnectionState.cp` | `src/sql/mysql/ConnectionState.rs` |
| `src/sql/mysql/MySQLParam.cp` | `src/sql/mysql/MySQLParam.rs` |
| `src/sql/mysql/MySQLQueryResult.cp` | `src/sql/mysql/MySQLQueryResult.rs` |
| `src/sql/mysql/MySQLRequest.cp` | `src/sql/mysql/MySQLRequest.rs` |
| `src/sql/mysql/MySQLTypes.cp` | `src/sql/mysql/MySQLTypes.rs` |
| `src/sql/mysql/QueryStatus.cp` | `src/sql/mysql/QueryStatus.rs` |
| `src/sql/mysql/SSLMode.cp` | `src/sql/mysql/SSLMode.rs`, `src/sql/postgres/SSLMode.rs` |
| `src/sql/mysql/StatusFlags.cp` | `src/sql/mysql/StatusFlags.rs` |
| `src/sql/mysql/TLSStatus.cp` | `src/sql/mysql/TLSStatus.rs`, `src/sql/postgres/TLSStatus.rs` |
| `src/sql/mysql/protocol/AnyMySQLError.cp` | `src/sql/mysql/protocol/AnyMySQLError.rs` |
| `src/sql/mysql/protocol/Auth.cp` | `src/sql/mysql/protocol/Auth.rs` |
| `src/sql/mysql/protocol/AuthSwitchRequest.cp` | `src/sql/mysql/protocol/AuthSwitchRequest.rs` |
| `src/sql/mysql/protocol/AuthSwitchResponse.cp` | `src/sql/mysql/protocol/AuthSwitchResponse.rs` |
| `src/sql/mysql/protocol/CharacterSet.cp` | `src/sql/mysql/protocol/CharacterSet.rs` |
| `src/sql/mysql/protocol/ColumnDefinition41.cp` | `src/sql/mysql/protocol/ColumnDefinition41.rs` |
| `src/sql/mysql/protocol/CommandType.cp` | `src/sql/mysql/protocol/CommandType.rs` |
| `src/sql/mysql/protocol/EOFPacket.cp` | `src/sql/mysql/protocol/EOFPacket.rs` |
| `src/sql/mysql/protocol/EncodeInt.cp` | `src/sql/mysql/protocol/EncodeInt.rs` |
| `src/sql/mysql/protocol/ErrorPacket.cp` | `src/sql/mysql/protocol/ErrorPacket.rs` |
| `src/sql/mysql/protocol/HandshakeResponse41.cp` | `src/sql/mysql/protocol/HandshakeResponse41.rs` |
| `src/sql/mysql/protocol/HandshakeV10.cp` | `src/sql/mysql/protocol/HandshakeV10.rs` |
| `src/sql/mysql/protocol/LocalInfileRequest.cp` | `src/sql/mysql/protocol/LocalInfileRequest.rs` |
| `src/sql/mysql/protocol/NewReader.cp` | `src/sql/mysql/protocol/NewReader.rs`, `src/sql/postgres/protocol/NewReader.rs` |
| `src/sql/mysql/protocol/NewWriter.cp` | `src/sql/mysql/protocol/NewWriter.rs`, `src/sql/postgres/protocol/NewWriter.rs` |
| `src/sql/mysql/protocol/OKPacket.cp` | `src/sql/mysql/protocol/OKPacket.rs` |
| `src/sql/mysql/protocol/PacketHeader.cp` | `src/sql/mysql/protocol/PacketHeader.rs` |
| `src/sql/mysql/protocol/PacketType.cp` | `src/sql/mysql/protocol/PacketType.rs` |
| `src/sql/mysql/protocol/PreparedStatement.cp` | `src/sql/mysql/protocol/PreparedStatement.rs` |
| `src/sql/mysql/protocol/Query.cp` | `src/sql/mysql/protocol/Query.rs` |
| `src/sql/mysql/protocol/ResultSetHeader.cp` | `src/sql/mysql/protocol/ResultSetHeader.rs` |
| `src/sql/mysql/protocol/SSLRequest.cp` | `src/sql/mysql/protocol/SSLRequest.rs` |
| `src/sql/mysql/protocol/StackReader.cp` | `src/sql/mysql/protocol/StackReader.rs`, `src/sql/postgres/protocol/StackReader.rs` |
| `src/sql/mysql/protocol/StmtPrepareOKPacket.cp` | `src/sql/mysql/protocol/StmtPrepareOKPacket.rs` |
| `src/sql/postgres/AnyPostgresError.cp` | `src/sql/postgres/AnyPostgresError.rs` |
| `src/sql/postgres/CommandTag.cp` | `src/options_types/command_tag.rs`, `src/sql/postgres/CommandTag.rs` |
| `src/sql/postgres/DebugSocketMonitorReader.cp` | _需按子系统/函数手工定位_ |
| `src/sql/postgres/DebugSocketMonitorWriter.cp` | _需按子系统/函数手工定位_ |
| `src/sql/postgres/PostgresProtocol.cp` | `src/sql/postgres/PostgresProtocol.rs` |
| `src/sql/postgres/PostgresTypes.cp` | `src/sql/postgres/PostgresTypes.rs` |
| `src/sql/postgres/SSLMode.cp` | `src/sql/mysql/SSLMode.rs`, `src/sql/postgres/SSLMode.rs` |
| `src/sql/postgres/SocketMonitor.cp` | `src/sql/postgres/SocketMonitor.rs` |
| `src/sql/postgres/Status.cp` | `src/sql/postgres/Status.rs` |
| `src/sql/postgres/TLSStatus.cp` | `src/sql/mysql/TLSStatus.rs`, `src/sql/postgres/TLSStatus.rs` |
| `src/sql/postgres/protocol/ArrayList.cp` | `src/collections/array_list.rs`, `src/sql/postgres/protocol/ArrayList.rs` |
| `src/sql/postgres/protocol/Authentication.cp` | `src/sql/postgres/protocol/Authentication.rs` |
| `src/sql/postgres/protocol/BackendKeyData.cp` | `src/sql/postgres/protocol/BackendKeyData.rs` |
| `src/sql/postgres/protocol/Close.cp` | `src/sql/postgres/protocol/Close.rs` |
| `src/sql/postgres/protocol/CommandComplete.cp` | `src/sql/postgres/protocol/CommandComplete.rs` |
| `src/sql/postgres/protocol/CopyData.cp` | `src/sql/postgres/protocol/CopyData.rs` |
| `src/sql/postgres/protocol/CopyFail.cp` | `src/sql/postgres/protocol/CopyFail.rs` |
| `src/sql/postgres/protocol/CopyInResponse.cp` | `src/sql/postgres/protocol/CopyInResponse.rs` |
| `src/sql/postgres/protocol/CopyOutResponse.cp` | `src/sql/postgres/protocol/CopyOutResponse.rs` |
| `src/sql/postgres/protocol/DataRow.cp` | `src/sql/postgres/protocol/DataRow.rs` |
| `src/sql/postgres/protocol/DecoderWrap.cp` | `src/sql/postgres/protocol/DecoderWrap.rs` |
| `src/sql/postgres/protocol/Describe.cp` | `src/sql/postgres/protocol/Describe.rs` |
| `src/sql/postgres/protocol/ErrorResponse.cp` | `src/sql/postgres/protocol/ErrorResponse.rs` |
| `src/sql/postgres/protocol/Execute.cp` | `src/sql/postgres/protocol/Execute.rs` |
| `src/sql/postgres/protocol/FieldDescription.cp` | `src/sql/postgres/protocol/FieldDescription.rs` |
| `src/sql/postgres/protocol/FieldMessage.cp` | `src/sql/postgres/protocol/FieldMessage.rs` |
| `src/sql/postgres/protocol/FieldType.cp` | `src/sql/postgres/protocol/FieldType.rs` |
| `src/sql/postgres/protocol/NegotiateProtocolVersion.cp` | `src/sql/postgres/protocol/NegotiateProtocolVersion.rs` |
| `src/sql/postgres/protocol/NewReader.cp` | `src/sql/mysql/protocol/NewReader.rs`, `src/sql/postgres/protocol/NewReader.rs` |
| `src/sql/postgres/protocol/NewWriter.cp` | `src/sql/mysql/protocol/NewWriter.rs`, `src/sql/postgres/protocol/NewWriter.rs` |
| `src/sql/postgres/protocol/NoticeResponse.cp` | `src/sql/postgres/protocol/NoticeResponse.rs` |
| `src/sql/postgres/protocol/NotificationResponse.cp` | `src/sql/postgres/protocol/NotificationResponse.rs` |
| `src/sql/postgres/protocol/ParameterDescription.cp` | `src/sql/postgres/protocol/ParameterDescription.rs` |
| `src/sql/postgres/protocol/ParameterStatus.cp` | `src/sql/postgres/protocol/ParameterStatus.rs` |
| `src/sql/postgres/protocol/Parse.cp` | `src/shell_parser/parse.rs`, `src/sql/postgres/protocol/Parse.rs` |
| `src/sql/postgres/protocol/PasswordMessage.cp` | `src/sql/postgres/protocol/PasswordMessage.rs` |
| `src/sql/postgres/protocol/PortalOrPreparedStatement.cp` | `src/sql/postgres/protocol/PortalOrPreparedStatement.rs` |
| `src/sql/postgres/protocol/ReadyForQuery.cp` | `src/sql/postgres/protocol/ReadyForQuery.rs` |
| `src/sql/postgres/protocol/RowDescription.cp` | `src/sql/postgres/protocol/RowDescription.rs` |
| `src/sql/postgres/protocol/SASLInitialResponse.cp` | `src/sql/postgres/protocol/SASLInitialResponse.rs` |
| `src/sql/postgres/protocol/SASLResponse.cp` | `src/sql/postgres/protocol/SASLResponse.rs` |
| `src/sql/postgres/protocol/StackReader.cp` | `src/sql/mysql/protocol/StackReader.rs`, `src/sql/postgres/protocol/StackReader.rs` |
| `src/sql/postgres/protocol/StartupMessage.cp` | `src/sql/postgres/protocol/StartupMessage.rs` |
| `src/sql/postgres/protocol/TransactionStatusIndicator.cp` | `src/sql/postgres/protocol/TransactionStatusIndicator.rs` |
| `src/sql/postgres/protocol/WriteWrap.cp` | `src/sql/postgres/protocol/WriteWrap.rs` |
| `src/sql/postgres/protocol/zHelpers.cp` | `src/sql/postgres/protocol/zHelpers.rs` |
| `src/sql/postgres/types/Tag.cp` | `src/sql/postgres/types/Tag.rs` |
| `src/sql/postgres/types/int_types.cp` | `src/sql/postgres/types/int_types.rs` |
| `src/sql/shared/ColumnIdentifier.cp` | `src/sql/shared/ColumnIdentifier.rs` |
| `src/sql/shared/ConnectionFlags.cp` | `src/sql/shared/ConnectionFlags.rs` |
| `src/sql/shared/Data.cp` | `src/sql/shared/Data.rs` |
| `src/sql/shared/SQLQueryResultMode.cp` | `src/sql/shared/SQLQueryResultMode.rs` |
| `src/sql_jsc/mysql.cp` | `src/sql_jsc/mysql.rs` |
| `src/sql_jsc/mysql/JSMySQLConnection.cp` | `src/sql_jsc/mysql/JSMySQLConnection.rs` |
| `src/sql_jsc/mysql/JSMySQLQuery.cp` | `src/sql_jsc/mysql/JSMySQLQuery.rs` |
| `src/sql_jsc/mysql/MySQLConnection.cp` | `src/sql_jsc/mysql/MySQLConnection.rs` |
| `src/sql_jsc/mysql/MySQLContext.cp` | `src/sql_jsc/mysql/MySQLContext.rs` |
| `src/sql_jsc/mysql/MySQLQuery.cp` | `src/sql_jsc/mysql/MySQLQuery.rs` |
| `src/sql_jsc/mysql/MySQLRequestQueue.cp` | `src/sql_jsc/mysql/MySQLRequestQueue.rs` |
| `src/sql_jsc/mysql/MySQLStatement.cp` | `src/sql_jsc/mysql/MySQLStatement.rs` |
| `src/sql_jsc/mysql/MySQLValue.cp` | `src/sql_jsc/mysql/MySQLValue.rs` |
| `src/sql_jsc/mysql/protocol/DecodeBinaryValue.cp` | `src/sql_jsc/mysql/protocol/DecodeBinaryValue.rs` |
| `src/sql_jsc/mysql/protocol/ResultSet.cp` | `src/sql_jsc/mysql/protocol/ResultSet.rs` |
| `src/sql_jsc/mysql/protocol/Signature.cp` | `src/sql_jsc/mysql/protocol/Signature.rs`, `src/sql_jsc/postgres/Signature.rs` |
| `src/sql_jsc/mysql/protocol/any_mysql_error_jsc.cp` | `src/sql_jsc/mysql/protocol/any_mysql_error_jsc.rs` |
| `src/sql_jsc/mysql/protocol/error_packet_jsc.cp` | `src/sql_jsc/mysql/protocol/error_packet_jsc.rs` |
| `src/sql_jsc/postgres.cp` | `src/sql_jsc/postgres.rs` |
| `src/sql_jsc/postgres/AuthenticationState.cp` | `src/sql_jsc/postgres/AuthenticationState.rs` |
| `src/sql_jsc/postgres/DataCell.cp` | `src/sql_jsc/postgres/DataCell.rs` |
| `src/sql_jsc/postgres/PostgresRequest.cp` | `src/sql_jsc/postgres/PostgresRequest.rs` |
| `src/sql_jsc/postgres/PostgresSQLConnection.cp` | `src/sql_jsc/postgres/PostgresSQLConnection.rs` |
| `src/sql_jsc/postgres/PostgresSQLContext.cp` | `src/sql_jsc/postgres/PostgresSQLContext.rs` |
| `src/sql_jsc/postgres/PostgresSQLQuery.cp` | `src/sql_jsc/postgres/PostgresSQLQuery.rs` |
| `src/sql_jsc/postgres/PostgresSQLStatement.cp` | `src/sql_jsc/postgres/PostgresSQLStatement.rs` |
| `src/sql_jsc/postgres/SASL.cp` | `src/sql_jsc/postgres/SASL.rs` |
| `src/sql_jsc/postgres/Signature.cp` | `src/sql_jsc/mysql/protocol/Signature.rs`, `src/sql_jsc/postgres/Signature.rs` |
| `src/sql_jsc/postgres/command_tag_jsc.cp` | `src/sql_jsc/postgres/command_tag_jsc.rs` |
| `src/sql_jsc/postgres/error_jsc.cp` | `src/css_jsc/error_jsc.rs`, `src/runtime/webcore/s3/error_jsc.rs`, `src/sql_jsc/postgres/error_jsc.rs` (+1) |
| `src/sql_jsc/postgres/protocol/error_response_jsc.cp` | `src/sql_jsc/postgres/protocol/error_response_jsc.rs` |
| `src/sql_jsc/postgres/protocol/notice_response_jsc.cp` | `src/sql_jsc/postgres/protocol/notice_response_jsc.rs` |
| `src/sql_jsc/postgres/types/PostgresString.cp` | `src/sql_jsc/postgres/types/PostgresString.rs` |
| `src/sql_jsc/postgres/types/bool.cp` | `src/sql_jsc/postgres/types/bool.rs` |
| `src/sql_jsc/postgres/types/bytea.cp` | `src/sql_jsc/postgres/types/bytea.rs` |
| `src/sql_jsc/postgres/types/date.cp` | `src/sql_jsc/postgres/types/date.rs` |
| `src/sql_jsc/postgres/types/json.cp` | `src/parsers/json.rs`, `src/sql_jsc/postgres/types/json.rs` |
| `src/sql_jsc/postgres/types/tag_jsc.cp` | `src/sql_jsc/postgres/types/tag_jsc.rs` |
| `src/sql_jsc/shared/CachedStructure.cp` | `src/sql_jsc/shared/CachedStructure.rs` |
| `src/sql_jsc/shared/ObjectIterator.cp` | `src/sql_jsc/shared/ObjectIterator.rs` |
| `src/sql_jsc/shared/QueryBindingIterator.cp` | `src/sql_jsc/shared/QueryBindingIterator.rs` |
| `src/sql_jsc/shared/SQLDataCell.cp` | `src/sql_jsc/shared/SQLDataCell.rs` |
| `src/standalone_graph/StandaloneModuleGraph.cp` | `src/standalone_graph/StandaloneModuleGraph.rs` |
| `src/string/HashedString.cp` | `src/bun_core/string/HashedString.rs` |
| `src/string/MutableString.cp` | `src/bun_core/string/MutableString.rs` |
| `src/string/PathString.cp` | `src/bun_core/string/PathString.rs` |
| `src/string/SmolStr.cp` | `src/bun_core/string/SmolStr.rs` |
| `src/string/StringBuilder.cp` | `src/bun_core/string/StringBuilder.rs`, `src/jsc/StringBuilder.rs` |
| `src/string/StringJoiner.cp` | `src/bun_core/string/StringJoiner.rs` |
| `src/string/escapeRegExp.cp` | `src/bun_core/string/escapeRegExp.rs` |
| `src/string/immutable.cp` | `src/bun_core/string/immutable.rs` |
| `src/string/immutable/escapeHTML.cp` | `src/bun_core/string/immutable/escapeHTML.rs` |
| `src/string/immutable/exact_size_matcher.cp` | `src/bun_core/string/immutable/exact_size_matcher.rs` |
| `src/string/immutable/grapheme.cp` | `src/bun_core/string/immutable/grapheme.rs` |
| `src/string/immutable/grapheme_tables.cp` | `src/bun_core/string/immutable/grapheme_tables.rs` |
| `src/string/immutable/paths.cp` | _需按子系统/函数手工定位_ |
| `src/string/immutable/unicode.cp` | `src/bun_core/string/immutable/unicode.rs`, `src/md/unicode.rs` |
| `src/string/immutable/visible.cp` | `src/bun_core/string/immutable/visible.rs` |
| `src/string/string.cp` | _需按子系统/函数手工定位_ |
| `src/string/wtf.cp` | `src/bun_core/string/wtf.rs`, `src/bun_core/wtf.rs`, `src/jsc/WTF.rs` |
| `src/sys/Error.cp` | `src/css/error.rs`, `src/s3_signing/error.rs`, `src/sys/Error.rs` |
| `src/sys/File.cp` | `src/sys/file.rs` |
| `src/sys/PosixStat.cp` | `src/sys/PosixStat.rs` |
| `src/sys/SignalCode.cp` | `src/sys/SignalCode.rs` |
| `src/sys/copy_file.cp` | `src/runtime/webcore/blob/copy_file.rs`, `src/sys/copy_file.rs` |
| `src/sys/coreutils_error_map.cp` | `src/sys/coreutils_error_map.rs` |
| `src/sys/dir.cp` | `src/sys/dir.rs` |
| `src/sys/fd.cp` | `src/sys/fd.rs` |
| `src/sys/libuv_error_map.cp` | `src/sys/libuv_error_map.rs` |
| `src/sys/sys.cp` | _需按子系统/函数手工定位_ |
| `src/sys/sys_uv.cp` | `src/sys/sys_uv.rs` |
| `src/sys/tmp.cp` | `src/sys/tmp.rs` |
| `src/sys/walker_skippable.cp` | `src/sys/walker_skippable.rs` |
| `src/sys/windows/env.cp` | `src/bun_core/env.rs`, `src/sys/windows/env.rs` |
| `src/sys/windows/windows.cp` | _需按子系统/函数手工定位_ |
| `src/sys_jsc/error_jsc.cp` | `src/css_jsc/error_jsc.rs`, `src/runtime/webcore/s3/error_jsc.rs`, `src/sql_jsc/postgres/error_jsc.rs` (+1) |
| `src/sys_jsc/fd_jsc.cp` | `src/sys_jsc/fd_jsc.rs` |
| `src/sys_jsc/signal_code_jsc.cp` | `src/sys_jsc/signal_code_jsc.rs` |
| `src/tcc_sys/tcc.cp` | `src/tcc_sys/tcc.rs` |
| `src/test_runner/Collection.cp` | `src/runtime/test_runner/Collection.rs` |
| `src/test_runner/DoneCallback.cp` | `src/runtime/test_runner/DoneCallback.rs` |
| `src/test_runner/Execution.cp` | `src/runtime/test_runner/Execution.rs` |
| `src/test_runner/Order.cp` | `src/runtime/test_runner/Order.rs` |
| `src/test_runner/ScopeFunctions.cp` | `src/runtime/test_runner/ScopeFunctions.rs` |
| `src/test_runner/bun_test.cp` | `src/runtime/test_runner/bun_test.rs` |
| `src/test_runner/debug.cp` | `src/runtime/test_runner/debug.rs` |
| `src/test_runner/diff/diff_match_patch.cp` | `src/runtime/test_runner/diff/diff_match_patch.rs` |
| `src/test_runner/diff/printDiff.cp` | `src/runtime/test_runner/diff/printDiff.rs` |
| `src/test_runner/diff_format.cp` | `src/runtime/test_runner/diff_format.rs` |
| `src/test_runner/expect.cp` | `src/runtime/test_runner/expect.rs` |
| `src/test_runner/expect/toBe.cp` | `src/runtime/test_runner/expect/toBe.rs` |
| `src/test_runner/expect/toBeArray.cp` | `src/runtime/test_runner/expect/toBeArray.rs` |
| `src/test_runner/expect/toBeArrayOfSize.cp` | `src/runtime/test_runner/expect/toBeArrayOfSize.rs` |
| `src/test_runner/expect/toBeBoolean.cp` | `src/runtime/test_runner/expect/toBeBoolean.rs` |
| `src/test_runner/expect/toBeCloseTo.cp` | `src/runtime/test_runner/expect/toBeCloseTo.rs` |
| `src/test_runner/expect/toBeDate.cp` | `src/runtime/test_runner/expect/toBeDate.rs` |
| `src/test_runner/expect/toBeDefined.cp` | `src/runtime/test_runner/expect/toBeDefined.rs` |
| `src/test_runner/expect/toBeEmpty.cp` | `src/runtime/test_runner/expect/toBeEmpty.rs` |
| `src/test_runner/expect/toBeEmptyObject.cp` | `src/runtime/test_runner/expect/toBeEmptyObject.rs` |
| `src/test_runner/expect/toBeEven.cp` | `src/runtime/test_runner/expect/toBeEven.rs` |
| `src/test_runner/expect/toBeFalse.cp` | `src/runtime/test_runner/expect/toBeFalse.rs` |
| `src/test_runner/expect/toBeFalsy.cp` | `src/runtime/test_runner/expect/toBeFalsy.rs` |
| `src/test_runner/expect/toBeFinite.cp` | `src/runtime/test_runner/expect/toBeFinite.rs` |
| `src/test_runner/expect/toBeFunction.cp` | `src/runtime/test_runner/expect/toBeFunction.rs` |
| `src/test_runner/expect/toBeGreaterThan.cp` | `src/runtime/test_runner/expect/toBeGreaterThan.rs` |
| `src/test_runner/expect/toBeGreaterThanOrEqual.cp` | `src/runtime/test_runner/expect/toBeGreaterThanOrEqual.rs` |
| `src/test_runner/expect/toBeInstanceOf.cp` | `src/runtime/test_runner/expect/toBeInstanceOf.rs` |
| `src/test_runner/expect/toBeInteger.cp` | `src/runtime/test_runner/expect/toBeInteger.rs` |
| `src/test_runner/expect/toBeLessThan.cp` | `src/runtime/test_runner/expect/toBeLessThan.rs` |
| `src/test_runner/expect/toBeLessThanOrEqual.cp` | `src/runtime/test_runner/expect/toBeLessThanOrEqual.rs` |
| `src/test_runner/expect/toBeNaN.cp` | `src/runtime/test_runner/expect/toBeNaN.rs` |
| `src/test_runner/expect/toBeNegative.cp` | `src/runtime/test_runner/expect/toBeNegative.rs` |
| `src/test_runner/expect/toBeNil.cp` | `src/runtime/test_runner/expect/toBeNil.rs` |
| `src/test_runner/expect/toBeNull.cp` | `src/runtime/test_runner/expect/toBeNull.rs` |
| `src/test_runner/expect/toBeNumber.cp` | `src/runtime/test_runner/expect/toBeNumber.rs` |
| `src/test_runner/expect/toBeObject.cp` | `src/runtime/test_runner/expect/toBeObject.rs` |
| `src/test_runner/expect/toBeOdd.cp` | `src/runtime/test_runner/expect/toBeOdd.rs` |
| `src/test_runner/expect/toBeOneOf.cp` | `src/runtime/test_runner/expect/toBeOneOf.rs` |
| `src/test_runner/expect/toBePositive.cp` | `src/runtime/test_runner/expect/toBePositive.rs` |
| `src/test_runner/expect/toBeString.cp` | `src/runtime/test_runner/expect/toBeString.rs` |
| `src/test_runner/expect/toBeSymbol.cp` | `src/runtime/test_runner/expect/toBeSymbol.rs` |
| `src/test_runner/expect/toBeTrue.cp` | `src/runtime/test_runner/expect/toBeTrue.rs` |
| `src/test_runner/expect/toBeTruthy.cp` | `src/runtime/test_runner/expect/toBeTruthy.rs` |
| `src/test_runner/expect/toBeTypeOf.cp` | `src/runtime/test_runner/expect/toBeTypeOf.rs` |
| `src/test_runner/expect/toBeUndefined.cp` | `src/runtime/test_runner/expect/toBeUndefined.rs` |
| `src/test_runner/expect/toBeValidDate.cp` | `src/runtime/test_runner/expect/toBeValidDate.rs` |
| `src/test_runner/expect/toBeWithin.cp` | `src/runtime/test_runner/expect/toBeWithin.rs` |
| `src/test_runner/expect/toContain.cp` | `src/runtime/test_runner/expect/toContain.rs` |
| `src/test_runner/expect/toContainAllKeys.cp` | `src/runtime/test_runner/expect/toContainAllKeys.rs` |
| `src/test_runner/expect/toContainAllValues.cp` | `src/runtime/test_runner/expect/toContainAllValues.rs` |
| `src/test_runner/expect/toContainAnyKeys.cp` | `src/runtime/test_runner/expect/toContainAnyKeys.rs` |
| `src/test_runner/expect/toContainAnyValues.cp` | `src/runtime/test_runner/expect/toContainAnyValues.rs` |
| `src/test_runner/expect/toContainEqual.cp` | `src/runtime/test_runner/expect/toContainEqual.rs` |
| `src/test_runner/expect/toContainKey.cp` | `src/runtime/test_runner/expect/toContainKey.rs` |
| `src/test_runner/expect/toContainKeys.cp` | `src/runtime/test_runner/expect/toContainKeys.rs` |
| `src/test_runner/expect/toContainValue.cp` | `src/runtime/test_runner/expect/toContainValue.rs` |
| `src/test_runner/expect/toContainValues.cp` | `src/runtime/test_runner/expect/toContainValues.rs` |
| `src/test_runner/expect/toEndWith.cp` | `src/runtime/test_runner/expect/toEndWith.rs` |
| `src/test_runner/expect/toEqual.cp` | `src/runtime/test_runner/expect/toEqual.rs` |
| `src/test_runner/expect/toEqualIgnoringWhitespace.cp` | `src/runtime/test_runner/expect/toEqualIgnoringWhitespace.rs` |
| `src/test_runner/expect/toHaveBeenCalled.cp` | `src/runtime/test_runner/expect/toHaveBeenCalled.rs` |
| `src/test_runner/expect/toHaveBeenCalledOnce.cp` | `src/runtime/test_runner/expect/toHaveBeenCalledOnce.rs` |
| `src/test_runner/expect/toHaveBeenCalledTimes.cp` | `src/runtime/test_runner/expect/toHaveBeenCalledTimes.rs` |
| `src/test_runner/expect/toHaveBeenCalledWith.cp` | `src/runtime/test_runner/expect/toHaveBeenCalledWith.rs` |
| `src/test_runner/expect/toHaveBeenLastCalledWith.cp` | `src/runtime/test_runner/expect/toHaveBeenLastCalledWith.rs` |
| `src/test_runner/expect/toHaveBeenNthCalledWith.cp` | `src/runtime/test_runner/expect/toHaveBeenNthCalledWith.rs` |
| `src/test_runner/expect/toHaveLastReturnedWith.cp` | `src/runtime/test_runner/expect/toHaveLastReturnedWith.rs` |
| `src/test_runner/expect/toHaveLength.cp` | `src/runtime/test_runner/expect/toHaveLength.rs` |
| `src/test_runner/expect/toHaveNthReturnedWith.cp` | `src/runtime/test_runner/expect/toHaveNthReturnedWith.rs` |
| `src/test_runner/expect/toHaveProperty.cp` | `src/runtime/test_runner/expect/toHaveProperty.rs` |
| `src/test_runner/expect/toHaveReturned.cp` | `src/runtime/test_runner/expect/toHaveReturned.rs` |
| `src/test_runner/expect/toHaveReturnedTimes.cp` | `src/runtime/test_runner/expect/toHaveReturnedTimes.rs` |
| `src/test_runner/expect/toHaveReturnedWith.cp` | `src/runtime/test_runner/expect/toHaveReturnedWith.rs` |
| `src/test_runner/expect/toInclude.cp` | `src/runtime/test_runner/expect/toInclude.rs` |
| `src/test_runner/expect/toIncludeRepeated.cp` | `src/runtime/test_runner/expect/toIncludeRepeated.rs` |
| `src/test_runner/expect/toMatch.cp` | `src/runtime/test_runner/expect/toMatch.rs` |
| `src/test_runner/expect/toMatchInlineSnapshot.cp` | `src/runtime/test_runner/expect/toMatchInlineSnapshot.rs` |
| `src/test_runner/expect/toMatchObject.cp` | `src/runtime/test_runner/expect/toMatchObject.rs` |
| `src/test_runner/expect/toMatchSnapshot.cp` | `src/runtime/test_runner/expect/toMatchSnapshot.rs` |
| `src/test_runner/expect/toSatisfy.cp` | `src/runtime/test_runner/expect/toSatisfy.rs` |
| `src/test_runner/expect/toStartWith.cp` | `src/runtime/test_runner/expect/toStartWith.rs` |
| `src/test_runner/expect/toStrictEqual.cp` | `src/runtime/test_runner/expect/toStrictEqual.rs` |
| `src/test_runner/expect/toThrow.cp` | `src/runtime/test_runner/expect/toThrow.rs` |
| `src/test_runner/expect/toThrowErrorMatchingInlineSnapshot.cp` | `src/runtime/test_runner/expect/toThrowErrorMatchingInlineSnapshot.rs` |
| `src/test_runner/expect/toThrowErrorMatchingSnapshot.cp` | `src/runtime/test_runner/expect/toThrowErrorMatchingSnapshot.rs` |
| `src/test_runner/harness/fixtures.cp` | `src/runtime/test_runner/harness/fixtures.rs` |
| `src/test_runner/harness/recover.cp` | `src/runtime/test_runner/harness/recover.rs` |
| `src/test_runner/jest.cp` | `src/runtime/test_runner/jest.rs` |
| `src/test_runner/pretty_format.cp` | `src/runtime/test_runner/pretty_format.rs` |
| `src/test_runner/snapshot.cp` | `src/runtime/test_runner/snapshot.rs` |
| `src/test_runner/timers/FakeTimers.cp` | `src/runtime/test_runner/timers/FakeTimers.rs` |
| `src/threading/Condition.cp` | `src/threading/Condition.rs` |
| `src/threading/Futex.cp` | `src/threading/Futex.rs` |
| `src/threading/Mutex.cp` | `src/threading/Mutex.rs` |
| `src/threading/ThreadPool.cp` | `src/bundler/ThreadPool.rs`, `src/threading/ThreadPool.rs` |
| `src/threading/WaitGroup.cp` | `src/threading/WaitGroup.rs` |
| `src/threading/channel.cp` | `src/runtime/cli/test/parallel/Channel.rs`, `src/threading/channel.rs` |
| `src/threading/guarded.cp` | `src/threading/guarded.rs` |
| `src/threading/threading.cp` | _需按子系统/函数手工定位_ |
| `src/threading/unbounded_queue.cp` | `src/threading/unbounded_queue.rs` |
| `src/threading/work_pool.cp` | `src/threading/work_pool.rs` |
| `src/unicode/uucode/grapheme_gen.cp` | `src/unicode/uucode/grapheme_gen.rs` |
| `src/unicode/uucode/lut.cp` | `src/unicode/uucode/lut.rs` |
| `src/unicode/uucode/uucode_config.cp` | `src/unicode/uucode/uucode_config.rs` |
| `src/unicode/uucode_lib/build.cp` | `src/install/build.rs`, `src/jsc/build.rs`, `src/runtime/build.rs` |
| `src/unicode/uucode_lib/src/ascii.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/config.cp` | `src/jsc/config.rs` |
| `src/unicode/uucode_lib/src/get.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/grapheme.cp` | `src/bun_core/string/immutable/grapheme.rs` |
| `src/unicode/uucode_lib/src/root.cp` | `src/md/root.rs` |
| `src/unicode/uucode_lib/src/types.cp` | `src/md/types.rs`, `src/runtime/node/types.rs` |
| `src/unicode/uucode_lib/src/utf8.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/x/config.x.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/x/config_x/grapheme_break.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/x/config_x/wcwidth.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/x/grapheme.cp` | `src/bun_core/string/immutable/grapheme.rs` |
| `src/unicode/uucode_lib/src/x/root.cp` | `src/md/root.rs` |
| `src/unicode/uucode_lib/src/x/types.x.cp` | _需按子系统/函数手工定位_ |
| `src/unicode/uucode_lib/src/x/types_x/grapheme.cp` | `src/bun_core/string/immutable/grapheme.rs` |
| `src/unit_test.cp` | `src/unit_test.rs` |
| `src/url/url.cp` | `src/css/values/url.rs`, `src/jsc/URL.rs` |
| `src/url_jsc/url_jsc.cp` | _需按子系统/函数手工定位_ |
| `src/uws/uws.cp` | _需按子系统/函数手工定位_ |
| `src/uws_sys/App.cp` | `src/uws_sys/App.rs` |
| `src/uws_sys/BodyReaderMixin.cp` | `src/uws_sys/BodyReaderMixin.rs` |
| `src/uws_sys/ConnectingSocket.cp` | `src/uws_sys/ConnectingSocket.rs` |
| `src/uws_sys/InternalLoopData.cp` | `src/uws_sys/InternalLoopData.rs` |
| `src/uws_sys/ListenSocket.cp` | `src/uws_sys/ListenSocket.rs` |
| `src/uws_sys/Loop.cp` | `src/uws_sys/Loop.rs` |
| `src/uws_sys/Request.cp` | `src/runtime/webcore/Request.rs`, `src/uws_sys/Request.rs` |
| `src/uws_sys/Response.cp` | `src/runtime/webcore/Response.rs`, `src/uws_sys/Response.rs` |
| `src/uws_sys/SocketContext.cp` | `src/uws_sys/SocketContext.rs` |
| `src/uws_sys/SocketGroup.cp` | `src/uws_sys/SocketGroup.rs` |
| `src/uws_sys/SocketKind.cp` | `src/uws_sys/SocketKind.rs` |
| `src/uws_sys/Timer.cp` | `src/runtime/timer/Timer.rs`, `src/uws_sys/Timer.rs` |
| `src/uws_sys/WebSocket.cp` | `src/http/websocket.rs`, `src/uws_sys/WebSocket.rs` |
| `src/uws_sys/h3.cp` | `src/uws_sys/h3.rs` |
| `src/uws_sys/quic.cp` | `src/uws_sys/quic.rs` |
| `src/uws_sys/quic/Context.cp` | `src/css/context.rs`, `src/options_types/context.rs`, `src/uws_sys/quic/Context.rs` |
| `src/uws_sys/quic/Header.cp` | `src/uws_sys/quic/Header.rs` |
| `src/uws_sys/quic/PendingConnect.cp` | `src/http/h2_client/PendingConnect.rs`, `src/http/h3_client/PendingConnect.rs`, `src/uws_sys/quic/PendingConnect.rs` |
| `src/uws_sys/quic/Socket.cp` | `src/uws_sys/quic/Socket.rs`, `src/uws_sys/socket.rs` |
| `src/uws_sys/quic/Stream.cp` | `src/http/h2_client/Stream.rs`, `src/http/h3_client/Stream.rs`, `src/uws_sys/quic/Stream.rs` |
| `src/uws_sys/socket.cp` | `src/uws_sys/quic/Socket.rs`, `src/uws_sys/socket.rs` |
| `src/uws_sys/udp.cp` | `src/uws_sys/udp.rs` |
| `src/uws_sys/us_socket_t.cp` | `src/uws_sys/us_socket_t.rs` |
| `src/uws_sys/vtable.cp` | `src/uws_sys/vtable.rs` |
| `src/valkey/valkey_protocol.cp` | `src/valkey/valkey_protocol.rs` |
| `src/watcher/INotifyWatcher.cp` | `src/watcher/INotifyWatcher.rs` |
| `src/watcher/KEventWatcher.cp` | `src/watcher/KEventWatcher.rs` |
| `src/watcher/Watcher.cp` | `src/watcher/Watcher.rs` |
| `src/watcher/WatcherTrace.cp` | `src/watcher/WatcherTrace.rs` |
| `src/watcher/WindowsWatcher.cp` | `src/watcher/WindowsWatcher.rs` |
| `src/which/which.cp` | `src/runtime/shell/builtin/which.rs` |
| `src/windows_sys/externs.cp` | `src/windows_sys/externs.rs` |
| `src/workaround_missing_symbols.cp` | `src/workaround_missing_symbols.rs` |
| `src/wyhash/wyhash.cp` | _需按子系统/函数手工定位_ |
| `src/zlib/zlib.cp` | `src/http/zlib.rs` |
| `src/zlib_sys/posix.cp` | `src/zlib_sys/posix.rs` |
| `src/zlib_sys/shared.cp` | `src/ptr/shared.rs`, `src/zlib_sys/shared.rs` |
| `src/zlib_sys/win32.cp` | `src/zlib_sys/win32.rs` |
| `src/zstd/zstd.cp` | _需按子系统/函数手工定位_ |

## Bun 1.5.0 新增/同步 CP ↔ Rust 映射表

| CapBun (`.cp`) | 上游 `bun-v1.5.0` (`.rs`) | 批次 | 行数比 |
| :--- | :--- | :---: | ---: |
| `src/text_diff/vec.cp` | `(RAII Vec container)` | 1.5.0 | N/A |
| `src/text_diff/core.cp` | `src/text_diff/lib.rs` | 1.5.0 | 0.261x |
| `src/text_diff/bit_rows.cp` | `src/text_diff/bit_rows.rs` | 1.5.0 | 1.232x |
| `src/text_diff/lines.cp` | `src/text_diff/lines.rs` | 1.5.0 | 1.312x |
| `src/text_diff/tokens.cp` | `src/text_diff/tokens.rs` | 1.5.0 | 0.945x |
| `src/text_diff/patch.cp` | `src/text_diff/patch.rs` | 1.5.0 | 1.944x |
| `src/text_diff/mod.cp` | `(module facade)` | 1.5.0 | N/A |
| `src/runtime/api/DiffObject.cp` | `src/runtime/api/DiffObject.rs` | 1.5.0 | 1.609x |
| `src/ptr/aliasable_box.cp` | `src/ptr/aliasable_box.rs` | 1.5.0-B1 | 1.029x |
| `src/ptr/cell_ext.cp` | `src/ptr/cell_ext.rs` | 1.5.0-B1 | 1.157x |
| `src/ptr/intrusive_ptr.cp` | `src/ptr/intrusive_ptr.rs` | 1.5.0-B1 | 0.930x |
| `src/ptr/parent_ref.cp` | `src/ptr/parent_ref.rs` | 1.5.0-B1 | 1.024x |
| `src/bun_core/c_str_list.cp` | `src/bun_core/c_str_list.rs` | 1.5.0-B1 | 1.070x |
| `src/bun_core/racy_bytes.cp` | `src/bun_core/racy_bytes.rs` | 1.5.0-B1 | 1.164x |
| `src/bun_core/round_trip.cp` | `src/bun_core/round_trip.rs` | 1.5.0-B1 | 1.178x |
| `src/bun_core/scoped.cp` | `src/bun_core/scoped.rs` | 1.5.0-B1 | 1.093x |
| `src/bun_core/signal.cp` | `src/bun_core/signal.rs` | 1.5.0-B1 | 1.138x |
| `src/bun_core/unfinished_file.cp` | `src/bun_core/unfinished_file.rs` | 1.5.0-B1 | 1.071x |
| `src/bun_core/current_work.cp` | `src/bun_core/current_work.rs` | 1.5.0-B2 | 1.053x |
| `src/bun_core/file_steps.cp` | `src/bun_core/file_steps.rs` | 1.5.0-B2 | 1.135x |
| `src/bun_core/idna.cp` | `src/bun_core/idna.rs` | 1.5.0-B2 | 1.192x |
| `src/bun_core/string/code_units.cp` | `src/bun_core/string/code_units.rs` | 1.5.0-B2 | 1.176x |
| `src/bun_core/string/immutable/icu_idna.cp` | `src/bun_core/string/immutable/icu_idna.rs` | 1.5.0-B2 | 1.091x |
| `src/bun_core/string/immutable/icu_properties.cp` | `src/bun_core/string/immutable/icu_properties.rs` | 1.5.0-B2 | 1.000x |
| `src/paths/portable.cp` | `src/paths/portable.rs` | 1.5.0-B2 | 1.194x |
| `src/paths/path_unit.cp` | `src/paths/path_unit.rs` | 1.5.0-B2 | 1.127x |
| `src/paths/path_backend.cp` | `src/paths/path_backend.rs` | 1.5.0-B2 | 0.908x |
| `src/paths/path_style.cp` | `src/paths/path_style.rs` | 1.5.0-B2 | 1.136x |
| `src/paths/path_ops.cp` | `src/paths/path_ops.rs` | 1.5.0-B3 | 1.130x |
| `src/collections/id.cp` | `src/collections/id.rs` | 1.5.0-B3 | 0.921x |
| `src/sys/beneath.cp` | `src/sys/beneath.rs` | 1.5.0-B3 | 1.198x |
| `src/sys/mmap.cp` | `src/sys/mmap.rs` | 1.5.0-B3 | 0.988x |
| `src/sys/iovec.cp` | `src/sys/iovec.rs` | 1.5.0-B3 | 1.043x |
| `src/sys/memory_limit.cp` | `src/sys/memory_limit.rs` | 1.5.0-B3 | 1.029x |
| `src/sys/private_copy.cp` | `src/sys/private_copy.rs` | 1.5.0-B3 | 1.109x |
| `src/sys/close_on_fork.cp` | `src/sys/close_on_fork.rs` | 1.5.0-B3 | 1.132x |
| `src/io/owner.cp` | `src/io/owner.rs` | 1.5.0-B3 | 1.023x |
| `src/io/console_signals.cp` | `src/io/console_signals.rs` | 1.5.0-B3 | 1.157x |
| `src/http_types/h2/frame.cp` | `src/http_types/h2/frame.rs` | 1.5.0-B4 | 1.078x |
| `src/http_types/h2/header_block.cp` | `src/http_types/h2/header_block.rs` | 1.5.0-B4 | 1.157x |
| `src/http_types/h2/settings.cp` | `src/http_types/h2/settings.rs` | 1.5.0-B4 | 0.908x |
| `src/http_types/h2/stream.cp` | `src/http_types/h2/stream.rs` | 1.5.0-B4 | 0.710x |
| `src/http_types/h2/flow_control.cp` | `src/http_types/h2/flow_control.rs` | 1.5.0-B4 | 0.993x |
| `src/http_types/h2/fields.cp` | `src/http_types/h2/fields.rs` | 1.5.0-B4 | 1.075x |
| `src/http_types/date.cp` | `src/http_types/date.rs` | 1.5.0-B4 | 1.159x |
| `src/options_types/trim.cp` | `src/options_types/trim.rs` | 1.5.0-B4 | 1.184x |
| `src/options_types/output_options.cp` | `src/options_types/output_options.rs` | 1.5.0-B4 | 0.980x |
| `src/options_types/tsconfig.cp` | `src/options_types/tsconfig.rs` | 1.5.0-B4 | 0.875x |
| `src/io/fd_wait.cp` | `src/io/fd_wait.rs` | 1.5.0-B5 | 0.925x |
| `src/io/source/console.cp` | `src/io/source/console.rs` | 1.5.0-B5 | 1.181x |
| `src/io/source/pipe.cp` | `src/io/source/pipe.rs` | 1.5.0-B5 | 0.967x |
| `src/io/source/pipe_server.cp` | `src/io/source/pipe_server.rs` | 1.5.0-B5 | 1.189x |
| `src/io/source/mod.cp` | `src/io/source/mod.rs` | 1.5.0-B5 | 1.199x |
| `src/io/source/file.cp` | `src/io/source/file.rs` | 1.5.0-B5 | 1.117x |
| `src/io/source/state.cp` | `src/io/source/state.rs` | 1.5.0-B5 | 1.149x |
| `src/io/source/owners.cp` | `src/io/source/owners.rs` | 1.5.0-B5 | 1.121x |
| `src/bun_alloc/miri.cp` | `src/bun_alloc/miri.rs` | 1.5.0-B5 | 1.181x |
| `src/sys/native_test_shims.cp` | `src/sys/native_test_shims.rs` | 1.5.0-B5 | 0.871x |

### Batch 6（Layer 1 轻量协议/算法库，含类型与 CP 生态适配标注）

| CapBun (`.cp`) | 上游 `bun-v1.5.0` (`.rs`) | 批次 | 类型 | 行数比 | CP 生态适配 |
| :--- | :--- | :---: | :---: | ---: | :--- |
| `src/histogram/mod.cp` | `src/histogram/lib.rs` | 1.5.0-B6 | 新增 | 1.353x | standalone (零JSC) |
| `src/websocket/deflate.cp` | `src/websocket/deflate.rs` | 1.5.0-B6 | 新增 | 1.476x | standalone (零JSC) |
| `src/websocket/frame.cp` | `src/websocket/frame.rs` | 1.5.0-B6 | 新增 | 1.081x | standalone (零JSC) |
| `src/websocket/handshake.cp` | `src/websocket/handshake.rs` | 1.5.0-B6 | 新增 | 1.194x | standalone (零JSC) |
| `src/websocket/reader.cp` | `src/websocket/reader.rs` | 1.5.0-B6 | 新增 | 1.188x | standalone (零JSC) |
| `src/websocket/topics.cp` | `src/websocket/topics.rs` | 1.5.0-B6 | 新增 | 1.180x | standalone (零JSC) |
| `src/hpack/error.cp` | `src/hpack/error.rs` | 1.5.0-B6 | 新增 | 1.111x | standalone (零JSC) |
| `src/hpack/integer.cp` | `src/hpack/integer.rs` | 1.5.0-B6 | 新增 | 1.188x | standalone (零JSC) |
| `src/hpack/static_table.cp` | `src/hpack/static_table.rs` | 1.5.0-B6 | 新增 | 1.099x | standalone (零JSC) |
| `src/hpack/huffman.cp` | `src/hpack/huffman.rs` | 1.5.0-B6 | 新增 | 1.049x | standalone (零JSC) |
| `src/websocket/mod.cp` | `src/websocket/lib.rs` | 1.5.0-B7 | 新增 | 0.889x | standalone (零JSC) |
| `src/hpack/dynamic_table.cp` | `src/hpack/dynamic_table.rs` | 1.5.0-B7 | 新增 | 1.157x | standalone (零JSC) |
| `src/hpack/decoder.cp` | `src/hpack/decoder.rs` | 1.5.0-B7 | 新增 | 1.114x | standalone (零JSC) |
| `src/hpack/encoder.cp` | `src/hpack/encoder.rs` | 1.5.0-B7 | 新增 | 1.129x | standalone (零JSC) |
| `src/hpack/mod.cp` | `src/hpack/lib.rs` | 1.5.0-B7 | 新增 | 0.864x | standalone (零JSC) |
| `src/http1/error.cp` | `src/http1/error.rs` | 1.5.0-B7 | 新增 | 1.091x | standalone (零JSC) |
| `src/http1/byte_sets.cp` | `src/http1/byte_sets.rs` | 1.5.0-B7 | 新增 | 1.082x | standalone (零JSC) |
| `src/http1/chunked.cp` | `src/http1/chunked.rs` | 1.5.0-B7 | 新增 | 1.143x | standalone (零JSC) |
| `src/http1/message/method.cp` | `src/http1/message/method.rs` | 1.5.0-B7 | 新增 | 1.154x | standalone (零JSC) |
| `src/http1/message/error.cp` | `src/http1/message/error.rs` | 1.5.0-B7 | 新增 | 0.889x | standalone (零JSC) |
| `src/http1/message/chunks.cp` | `src/http1/message/chunks.rs` | 1.5.0-B8 | 新增 | 1.050x | standalone (零JSC) |
| `src/http1/message/fields.cp` | `src/http1/message/fields.rs` | 1.5.0-B8 | 新增 | 1.114x | standalone (零JSC) |
| `src/http1/message/start_line.cp` | `src/http1/message/start_line.rs` | 1.5.0-B8 | 新增 | 1.140x | standalone (零JSC) |
| `src/http1/message/mod.cp` | `src/http1/message/mod.rs` | 1.5.0-B8 | 新增 | 0.985x | standalone (零JSC) |
| `src/http1/message/texts.cp` | `src/http1/message/texts.rs` | 1.5.0-B8 | 新增 | 1.133x | standalone (零JSC) |
| `src/http1/request/error.cp` | `src/http1/request/error.rs` | 1.5.0-B8 | 新增 | 0.881x | standalone (零JSC) |
| `src/http1/request/chunks.cp` | `src/http1/request/chunks.rs` | 1.5.0-B8 | 新增 | 1.126x | standalone (零JSC) |
| `src/http1/request/framing.cp` | `src/http1/request/framing.rs` | 1.5.0-B8 | 新增 | 1.062x | standalone (零JSC) |
| `src/http1/request/head.cp` | `src/http1/request/head.rs` | 1.5.0-B8 | 新增 | 1.044x | standalone (零JSC) |
| `src/http1/request/mod.cp` | `src/http1/request/mod.rs` | 1.5.0-B8 | 新增 | 1.115x | standalone (零JSC) |
| `src/http1/response.cp` | `src/http1/response.rs` | 1.5.0-B9 | 新增 | 1.184x | standalone (零JSC) |
| `src/http1/mod.cp` | `src/http1/lib.rs` | 1.5.0-B9 | 新增 | 0.696x | standalone (零JSC) |
| `src/sort/shared.cp` | `src/sort/shared.rs` | 1.5.0-B9 | 新增 | 0.811x | standalone (零JSC) |
| `src/sort/by_text.cp` | `src/sort/by_text.rs` | 1.5.0-B9 | 新增 | 1.008x | standalone (零JSC) |
| `src/sort/by_number.cp` | `src/sort/by_number.rs` | 1.5.0-B9 | 新增 | 0.955x | standalone (零JSC) |
| `src/sort/index_sort.cp` | `src/sort/index_sort.rs` | 1.5.0-B9 | 新增 | 1.103x | standalone (零JSC) |
| `src/sort/mod.cp` | `src/sort/lib.rs` | 1.5.0-B9 | 新增 | 0.938x | standalone (零JSC) |
| `src/exe_format/error.cp` | `src/exe_format/error.rs` | 1.5.0-B9 | 新增 | 1.028x | standalone (零JSC) |
| `src/exe_format/build_id.cp` | `src/exe_format/build_id.rs` | 1.5.0-B9 | 新增 | 1.151x | standalone (零JSC) |
| `src/exe_format/cut_model.cp` | `src/exe_format/cut_model.rs` | 1.5.0-B9 | 新增 | 1.139x | standalone (零JSC) |
| `src/exe_format/elf.cp` | `src/exe_format/elf.rs` | 1.5.0-B10 | 修改 | 1.119x | standalone (零JSC) |
| `src/exe_format/elf_ranges.cp` | `src/exe_format/elf_ranges.rs` | 1.5.0-B10 | 新增 | 1.519x | standalone (零JSC) |
| `src/exe_format/elf_relocations.cp` | `src/exe_format/elf_relocations.rs` | 1.5.0-B10 | 新增 | 0.825x | standalone (零JSC) |
| `src/exe_format/section.cp` | `src/exe_format/section.rs` | 1.5.0-B10 | 新增 | 0.955x | standalone (零JSC) |
| `src/exe_format/macho_types.cp` | `src/exe_format/macho_types.rs` | 1.5.0-B10 | 新增 | 1.150x | standalone (零JSC) |
| `src/exe_format/pe_unwind.cp` | `src/exe_format/pe_unwind.rs` | 1.5.0-B10 | 新增 | 1.192x | standalone (零JSC) |
| `src/exe_format/executable_memory_filter.cp` | `src/exe_format/executable_memory_filter.rs` | 1.5.0-B10 | 新增 | 0.974x | standalone (零JSC) |
| `src/exe_format/cut_choice.cp` | `src/exe_format/cut_choice.rs` | 1.5.0-B10 | 新增 | 0.823x | standalone (零JSC) |
| `src/exe_format/builtins.cp` | `src/exe_format/builtins.rs` | 1.5.0-B10 | 新增 | 0.824x | standalone (零JSC) |
| `src/exe_format/mod.cp` | `src/exe_format/lib.rs` | 1.5.0-B10 | 新增 | 0.873x | standalone (零JSC) |
| `src/exe_format/elf_program_headers.cp` | `src/exe_format/elf_program_headers.rs` | 1.5.0-B11 | 新增 | 1.062x | standalone (零JSC) |
| `src/exe_format/elf_symbols.cp` | `src/exe_format/elf_symbols.rs` | 1.5.0-B11 | 新增 | 0.937x | standalone (零JSC) |
| `src/exe_format/image.cp` | `src/exe_format/image.rs` | 1.5.0-B11 | 新增 | 0.954x | standalone (零JSC) |
| `src/exe_format/mapped_file.cp` | `src/exe_format/mapped_file.rs` | 1.5.0-B11 | 新增 | 1.050x | standalone (零JSC) |
| `src/exe_format/macho_fixups.cp` | `src/exe_format/macho_fixups.rs` | 1.5.0-B11 | 新增 | 0.988x | standalone (零JSC) |
| `src/exe_format/macho_symbols.cp` | `src/exe_format/macho_symbols.rs` | 1.5.0-B11 | 新增 | 1.029x | standalone (零JSC) |
| `src/exe_format/macho_ranges.cp` | `src/exe_format/macho_ranges.rs` | 1.5.0-B11 | 新增 | 1.170x | standalone (零JSC) |
| `src/exe_format/pe_ranges.cp` | `src/exe_format/pe_ranges.rs` | 1.5.0-B11 | 新增 | 1.162x | standalone (零JSC) |
| `src/exe_format/identity.cp` | `src/exe_format/identity.rs` | 1.5.0-B11 | 新增 | 0.381x | standalone (零JSC) |
| `src/exe_format/elf_payload.cp` | `src/exe_format/elf_payload.rs` | 1.5.0-B11 | 新增 | 0.691x | standalone (零JSC) |
| `src/cron/crontab.cp` | `src/cron/crontab.rs` | 1.5.0-B12 | 新增 | 1.172x | standalone (零JSC) |
| `src/cron/expression.cp` | `src/cron/expression.rs` | 1.5.0-B12 | 新增 | 1.170x | standalone (零JSC) |
| `src/cron/launchd.cp` | `src/cron/launchd.rs` | 1.5.0-B12 | 新增 | 1.139x | standalone (零JSC) |
| `src/cron/schtasks.cp` | `src/cron/schtasks.rs` | 1.5.0-B12 | 新增 | 1.078x | standalone (零JSC) |
| `src/cron/mod.cp` | `src/cron/lib.rs` | 1.5.0-B12 | 新增 | 1.133x | standalone (零JSC) |
| `src/pod/foreign.cp` | `src/pod/foreign.rs` | 1.5.0-B12 | 新增 | 1.163x | standalone (零JSC) |
| `src/pod/mod.cp` | `src/pod/lib.rs` | 1.5.0-B12 | 新增 | 1.189x | standalone (零JSC) |
| `src/global_allocator/c_library.cp` | `src/global_allocator/c_library.rs` | 1.5.0-B12 | 新增 | 1.190x | decouple (去Bun桥接后可进生态) |
| `src/global_allocator/sorted.cp` | `src/global_allocator/sorted.rs` | 1.5.0-B12 | 新增 | 1.105x | decouple (去Bun桥接后可进生态) |
| `src/global_allocator/mod.cp` | `src/global_allocator/lib.rs` | 1.5.0-B12 | 新增 | 1.064x | decouple (去Bun桥接后可进生态) |
| `src/crash_handler/build_id.cp` | `src/crash_handler/build_id.rs` | 1.5.0-B13 | 新增 | 1.067x | standalone (零JSC) |
| `src/crash_handler/compiled_frames.cp` | `src/crash_handler/compiled_frames.rs` | 1.5.0-B13 | 新增 | 1.171x | decouple (去Bun桥接后可进生态) |
| `src/crash_handler/fault_registers.cp` | `src/crash_handler/fault_registers.rs` | 1.5.0-B13 | 新增 | 1.157x | decouple (去Bun桥接后可进生态) |
| `src/crash_handler/packed_text.cp` | `src/crash_handler/packed_text.rs` | 1.5.0-B13 | 新增 | 0.943x | standalone (零JSC) |
| `src/crash_handler/program_file.cp` | `src/crash_handler/program_file.rs` | 1.5.0-B13 | 新增 | 1.118x | decouple (去Bun桥接后可进生态) |
| `src/crash_handler/stopped_builds.cp` | `src/crash_handler/stopped_builds.rs` | 1.5.0-B13 | 新增 | 0.848x | decouple (去Bun桥接后可进生态) |
| `src/ast/number_literal.cp` | `src/ast/number_literal.rs` | 1.5.0-B13 | 新增 | 1.200x | standalone (零JSC) |
| `src/ast/trivia.cp` | `src/ast/trivia.rs` | 1.5.0-B13 | 新增 | 1.155x | standalone (零JSC) |
| `src/ast/known_value.cp` | `src/ast/known_value.rs` | 1.5.0-B13 | 新增 | 1.190x | decouple (去Bun桥接后可进生态) |
| `src/ast/simplify.cp` | `src/ast/simplify.rs` | 1.5.0-B13 | 新增 | 1.176x | decouple (去Bun桥接后可进生态) |
| `src/trim/removable_features/trap.cp` | `src/trim/removable_features/trap.rs` | 1.5.0-B14 | 新增 | 1.000x | standalone (零JSC) |
| `src/trim/removable_features/build.cp` | `src/trim/removable_features/build.rs` | 1.5.0-B14 | 新增 | 1.094x | standalone (零JSC) |
| `src/trim/removable_features/requirement.cp` | `src/trim/removable_features/requirement.rs` | 1.5.0-B14 | 新增 | 1.044x | decouple (去Bun桥接后可进生态) |
| `src/trim/removable_features/feature_set.cp` | `src/trim/removable_features/feature_set.rs` | 1.5.0-B14 | 新增 | 1.191x | decouple (去Bun桥接后可进生态) |
| `src/trim/removable_features/state.cp` | `src/trim/removable_features/state.rs` | 1.5.0-B14 | 新增 | 0.832x | decouple (去Bun桥接后可进生态) |
| `src/trim/removable_features/entry_point.cp` | `src/trim/removable_features/entry_point.rs` | 1.5.0-B14 | 新增 | 0.959x | decouple (去Bun桥接后可进生态) |
| `src/trim/removable_features/mod.cp` | `src/trim/removable_features/lib.rs` | 1.5.0-B14 | 新增 | 1.182x | decouple (去Bun桥接后可进生态) |
| `src/trim/edges.cp` | `src/trim/edges.rs` | 1.5.0-B14 | 新增 | 1.133x | decouple (去Bun桥接后可进生态) |
| `src/trim/settings.cp` | `src/trim/settings.rs` | 1.5.0-B14 | 新增 | 1.093x | decouple (去Bun桥接后可进生态) |
| `src/trim/summary.cp` | `src/trim/summary.rs` | 1.5.0-B14 | 新增 | 1.037x | decouple (去Bun桥接后可进生态) |
| `src/trim/error.cp` | `src/trim/error.rs` | 1.5.0-B15 | 新增 | 1.121x | decouple (去Bun桥接后可进生态) |
| `src/trim/locales.cp` | `src/trim/locales.rs` | 1.5.0-B15 | 新增 | 1.097x | decouple (去Bun桥接后可进生态) |
| `src/trim/model.cp` | `src/trim/model.rs` | 1.5.0-B15 | 新增 | 1.074x | decouple (去Bun桥接后可进生态) |
| `src/trim/table.cp` | `src/trim/table.rs` | 1.5.0-B15 | 新增 | 1.178x | decouple (去Bun桥接后可进生态) |
| `src/trim/icu_data.cp` | `src/trim/icu_data.rs` | 1.5.0-B15 | 新增 | 0.823x | decouple (去Bun桥接后可进生态) |
| `src/trim/plan.cp` | `src/trim/plan.rs` | 1.5.0-B15 | 新增 | 1.179x | decouple (去Bun桥接后可进生态) |
| `src/trim/decide.cp` | `src/trim/decide.rs` | 1.5.0-B15 | 新增 | 1.162x | decouple (去Bun桥接后可进生态) |
| `src/trim/apply.cp` | `src/trim/apply.rs` | 1.5.0-B15 | 新增 | 0.374x | decouple (去Bun桥接后可进生态) |
| `src/trim/mod.cp` | `src/trim/lib.rs` | 1.5.0-B15 | 新增 | 1.121x | decouple (去Bun桥接后可进生态) |
| `src/http/RequestOwner.cp` | `src/http/RequestOwner.rs` | 1.5.0-B15 | 新增 | 1.195x | decouple (去Bun桥接后可进生态) |
| `src/http/verbose.cp` | `src/http/verbose.rs` | 1.5.0-B16 | 新增 | 1.130x | decouple (去Bun桥接后可进生态) |
| `src/http/RequestTrace.cp` | `src/http/RequestTrace.rs` | 1.5.0-B16 | 新增 | 1.151x | decouple (去Bun桥接后可进生态) |
| `src/css/comments.cp` | `src/css/comments.rs` | 1.5.0-B16 | 新增 | 1.153x | decouple (去Bun桥接后可进生态) |
| `src/css/properties/longhands.cp` | `src/css/properties/longhands.rs` | 1.5.0-B16 | 新增 | 1.109x | decouple (去Bun桥接后可进生态) |
| `src/css/properties/property_table.cp` | `src/css/properties/property_table.rs` | 1.5.0-B16 | 新增 | 0.912x | decouple (去Bun桥接后可进生态) |
| `src/css/rules/known.cp` | `src/css/rules/known.rs` | 1.5.0-B16 | 新增 | 1.156x | decouple (去Bun桥接后可进生态) |
| `src/css/rules/mangle.cp` | `src/css/rules/mangle.rs` | 1.5.0-B16 | 新增 | 1.212x | decouple (去Bun桥接后可进生态) |
| `src/valkey/listeners.cp` | `src/valkey/listeners.rs` | 1.5.0-B16 | 新增 | 1.149x | decouple (去Bun桥接后可进生态) |
| `src/valkey/command.cp` | `src/valkey/command.rs` | 1.5.0-B16 | 新增 | 1.160x | decouple (去Bun桥接后可进生态) |
| `src/valkey/client.cp` | `src/valkey/client.rs` | 1.5.0-B16 | 新增 | 1.165x | decouple (去Bun桥接后可进生态) |
| `src/js_printer/line_limit.cp` | `src/js_printer/line_limit.rs` | 1.5.0-B17 | 新增 | 1.160x | standalone (零JSC) |
| `src/js_printer/print_jsx.cp` | `src/js_printer/print_jsx.rs` | 1.5.0-B17 | 新增 | 1.192x | decouple (去Bun桥接后可进生态) |
| `src/js_printer/late_fold.cp` | `src/js_printer/late_fold.rs` | 1.5.0-B17 | 新增 | 1.192x | decouple (去Bun桥接后可进生态) |
| `src/js_printer/keep_names.cp` | `src/js_printer/keep_names.rs` | 1.5.0-B17 | 新增 | 1.147x | decouple (去Bun桥接后可进生态) |
| `src/sql/mysql/protocol/PacketWriter.cp` | `src/sql/mysql/protocol/PacketWriter.rs` | 1.5.0-B17 | 新增 | 1.190x | decouple (去Bun桥接后可进生态) |
| `src/sql/mysql/Session.cp` | `src/sql/mysql/Session.rs` | 1.5.0-B17 | 新增 | 1.182x | decouple (去Bun桥接后可进生态) |
| `src/sql/postgres/frontend.cp` | `src/sql/postgres/frontend.rs` | 1.5.0-B17 | 新增 | 1.404x | standalone (零JSC) |
| `src/sql/postgres/handshake.cp` | `src/sql/postgres/handshake.rs` | 1.5.0-B17 | 新增 | 1.105x | decouple (去Bun桥接后可进生态) |
| `src/sql/postgres/pipeline.cp` | `src/sql/postgres/pipeline.rs` | 1.5.0-B17 | 新增 | 1.064x | decouple (去Bun桥接后可进生态) |
| `src/resolver/esm_failure.cp` | `src/resolver/esm_failure.rs` | 1.5.0-B17 | 新增 | 1.548x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/scan/scan_unused_parts.cp` | `src/js_parser/scan/scan_unused_parts.rs` | 1.5.0-B18 | 新增 | 1.397x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/trivia.cp` | `src/js_parser/trivia.rs` | 1.5.0-B18 | 新增 | 1.264x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/parse/reassignments.cp` | `src/js_parser/parse/reassignments.rs` | 1.5.0-B18 | 新增 | 1.214x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/commonjs_variables.cp` | `src/js_parser/commonjs_variables.rs` | 1.5.0-B18 | 新增 | 1.100x | decouple (去Bun桥接后可进生态) |
| `src/resolver/browser_map.cp` | `src/resolver/browser_map.rs` | 1.5.0-B18 | 新增 | 1.168x | decouple (去Bun桥接后可进生态) |
| `src/resolver/import_meta_glob.cp` | `src/resolver/import_meta_glob.rs` | 1.5.0-B18 | 新增 | 1.120x | decouple (去Bun桥接后可进生态) |
| `src/resolver/package_names.cp` | `src/resolver/package_names.rs` | 1.5.0-B18 | 新增 | 1.197x | decouple (去Bun桥接后可进生态) |
| `src/standalone_graph/program_file.cp` | `src/standalone_graph/program_file.rs` | 1.5.0-B18 | 新增 | 1.143x | decouple (去Bun桥接后可进生态) |
| `src/standalone_graph/executable_request.cp` | `src/standalone_graph/executable_request.rs` | 1.5.0-B18 | 新增 | 1.156x | decouple (去Bun桥接后可进生态) |
| `src/standalone_graph/executable_file.cp` | `src/standalone_graph/executable_file.rs` | 1.5.0-B18 | 新增 | 1.114x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/scan/scan_inlinable.cp` | `src/js_parser/scan/scan_inlinable.rs` | 1.5.0-B19 | 新增 | 0.991x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/visit/visit_define.cp` | `src/js_parser/visit/visit_define.rs` | 1.5.0-B19 | 新增 | 0.805x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/defines.cp` | `src/js_parser/defines.rs` | 1.5.0-B19 | 新增 | 1.296x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/lower/hoist_test_mocks.cp` | `src/js_parser/lower/hoist_test_mocks.rs` | 1.5.0-B19 | 新增 | 1.102x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/lower/defer_requires.cp` | `src/js_parser/lower/defer_requires.rs` | 1.5.0-B19 | 新增 | 1.191x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/lower/import_meta_glob.cp` | `src/js_parser/lower/import_meta_glob.rs` | 1.5.0-B19 | 新增 | 1.009x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/visit/mangle_expr.cp` | `src/js_parser/visit/mangle_expr.rs` | 1.5.0-B19 | 新增 | 1.159x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/visit/visit_jsx.cp` | `src/js_parser/visit/visit_jsx.rs` | 1.5.0-B19 | 新增 | 1.176x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/visit/substitute.cp` | `src/js_parser/visit/substitute.rs` | 1.5.0-B19 | 新增 | 1.188x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/visit/mangle_stmts.cp` | `src/js_parser/visit/mangle_stmts.rs` | 1.5.0-B19 | 新增 | 1.114x | decouple (去Bun桥接后可进生态) |
| `src/js_parser/lower/lower_class.cp` | `src/js_parser/lower/lower_class.rs` | 1.5.0-B20 | 新增 | 1.184x | decouple (去Bun桥接后可进生态) |
| `src/bundler/css_module_graph.cp` | `src/bundler/css_module_graph.rs` | 1.5.0-B20 | 新增 | 0.965x | decouple (去Bun桥接后可进生态) |
| `src/bundler/css_stubs.cp` | `src/bundler/css_stubs.rs` | 1.5.0-B20 | 新增 | 1.096x | decouple (去Bun桥接后可进生态) |
| `src/bundler/inline_runtime.cp` | `src/bundler/inline_runtime.rs` | 1.5.0-B20 | 新增 | 1.075x | decouple (去Bun桥接后可进生态) |
| `src/bundler/input_source_map.cp` | `src/bundler/input_source_map.rs` | 1.5.0-B20 | 新增 | 1.344x | decouple (去Bun桥接后可进生态) |
| `src/bundler/no_bundle.cp` | `src/bundler/no_bundle.rs` | 1.5.0-B20 | 新增 | 0.935x | decouple (去Bun桥接后可进生态) |
| `src/bundler/plugin_data.cp` | `src/bundler/plugin_data.rs` | 1.5.0-B20 | 新增 | 1.772x | decouple (去Bun桥接后可进生态) |
| `src/bundler/resolve_for_plugin.cp` | `src/bundler/resolve_for_plugin.rs` | 1.5.0-B20 | 新增 | 1.021x | decouple (去Bun桥接后可进生态) |
| `src/bundler/entry_point_globs.cp` | `src/bundler/entry_point_globs.rs` | 1.5.0-B20 | 新增 | 1.080x | decouple (去Bun桥接后可进生态) |
| `src/bundler/overwrite.cp` | `src/bundler/overwrite.rs` | 1.5.0-B20 | 新增 | 1.339x | decouple (去Bun桥接后可进生态) |
| `src/bundler/resolve_import.cp` | `src/bundler/resolve_import.rs` | 1.5.0-B21 | 新增 | 1.160x | decouple (去Bun桥接后可进生态) |
| `src/bundler/scanned_imports.cp` | `src/bundler/scanned_imports.rs` | 1.5.0-B21 | 新增 | 1.194x | decouple (去Bun桥接后可进生态) |
| `src/bundler/source_map.cp` | `src/bundler/source_map.rs` | 1.5.0-B21 | 新增 | 1.149x | decouple (去Bun桥接后可进生态) |
| `src/bundler/source_phase_imports.cp` | `src/bundler/source_phase_imports.rs` | 1.5.0-B21 | 新增 | 0.980x | decouple (去Bun桥接后可进生态) |
| `src/bundler/encoded_file.cp` | `src/bundler/encoded_file.rs` | 1.5.0-B21 | 新增 | 1.190x | decouple (去Bun桥接后可进生态) |
| `src/bundler/legal_comments.cp` | `src/bundler/legal_comments.rs` | 1.5.0-B21 | 新增 | 1.176x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/findDuplicateCSSRules.cp` | `src/bundler/linker_context/findDuplicateCSSRules.rs` | 1.5.0-B21 | 新增 | 1.167x | decouple (去Bun桥接后可进生态) |
| `src/bundler/native_test_shims.cp` | `src/bundler/native_test_shims.rs` | 1.5.0-B21 | 新增 | 0.860x | bun-only (紧耦合JSC/Bun) |
| `src/uws_sys/Router.cp` | `src/uws_sys/Router.rs` | 1.5.0-B21 | 新增 | 0.960x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/http1.cp` | `src/uws_sys/http1.rs` | 1.5.0-B21 | 新增 | 1.043x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/hpack.cp` | `src/uws_sys/hpack.rs` | 1.5.0-B22 | 新增 | 1.135x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/quic/Driver.cp` | `src/uws_sys/quic/Driver.rs` | 1.5.0-B22 | 新增 | 1.064x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/iocp.cp` | `src/uws_sys/iocp.rs` | 1.5.0-B22 | 新增 | 1.175x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/SocketOwner.cp` | `src/uws_sys/SocketOwner.rs` | 1.5.0-B22 | 新增 | 1.181x | decouple (去Bun桥接后可进生态) |
| `src/format/conformance/settled.cp` | `src/format/conformance/settled.rs` | 1.5.0-B22 | 新增 | 1.047x | standalone (零JSC) |
| `src/format/js/settled/tree.cp` | `src/format/js/settled/tree.rs` | 1.5.0-B22 | 新增 | 1.043x | standalone (零JSC) |
| `src/format/js/settled/parser/tailwind.cp` | `src/format/js/settled/parser/tailwind.rs` | 1.5.0-B22 | 新增 | 1.198x | standalone (零JSC) |
| `src/format/js/settled/parser/jsx.cp` | `src/format/js/settled/parser/jsx.rs` | 1.5.0-B22 | 新增 | 1.183x | standalone (零JSC) |
| `src/format/js/settled/emit/module.cp` | `src/format/js/settled/emit/module.rs` | 1.5.0-B22 | 新增 | 1.415x | standalone (零JSC) |
| `src/format/js/settled/emit/expression.cp` | `src/format/js/settled/emit/expression.rs` | 1.5.0-B22 | 新增 | 1.199x | standalone (零JSC) |
| `src/format/js/settled/emit/class.cp` | `src/format/js/settled/emit/class.rs` | 1.5.0-B23 | 新增 | 1.111x | standalone (零JSC) |
| `src/format/js/settled/emit/object.cp` | `src/format/js/settled/emit/object.rs` | 1.5.0-B23 | 新增 | 1.166x | standalone (零JSC) |
| `src/format/js/settled/emit/types.cp` | `src/format/js/settled/emit/types.rs` | 1.5.0-B23 | 新增 | 1.116x | standalone (零JSC) |
| `src/format/js/settled/emit/member_chain.cp` | `src/format/js/settled/emit/member_chain.rs` | 1.5.0-B23 | 新增 | 1.194x | standalone (零JSC) |
| `src/format/js/settled/emit/parentheses.cp` | `src/format/js/settled/emit/parentheses.rs` | 1.5.0-B23 | 新增 | 0.973x | standalone (零JSC) |
| `src/format/js/settled/emit/comments.cp` | `src/format/js/settled/emit/comments.rs` | 1.5.0-B23 | 新增 | 1.189x | standalone (零JSC) |
| `src/format/js/settled/emit/statement.cp` | `src/format/js/settled/emit/statement.rs` | 1.5.0-B23 | 新增 | 1.064x | standalone (零JSC) |
| `src/format/js/settled/emit/binary.cp` | `src/format/js/settled/emit/binary.rs` | 1.5.0-B23 | 新增 | 1.037x | standalone (零JSC) |
| `src/format/js/settled/emit/mod.cp` | `src/format/js/settled/emit/mod.rs` | 1.5.0-B23 | 新增 | 0.932x | standalone (零JSC) |
| `src/format/js/settled/emit/jsx.cp` | `src/format/js/settled/emit/jsx.rs` | 1.5.0-B23 | 新增 | 0.887x | standalone (零JSC) |
| `src/format/js/settled/emit/assignment.cp` | `src/format/js/settled/emit/assignment.rs` | 1.5.0-B24 | 新增 | 1.024x | standalone (零JSC) |
| `src/format/js/settled/emit/follow.cp` | `src/format/js/settled/emit/follow.rs` | 1.5.0-B24 | 新增 | 1.032x | standalone (零JSC) |
| `src/format/js/settled/emit/sink.cp` | `src/format/js/settled/emit/sink.rs` | 1.5.0-B24 | 新增 | 1.154x | standalone (零JSC) |
| `src/format/js/settled/emit/function.cp` | `src/format/js/settled/emit/function.rs` | 1.5.0-B24 | 新增 | 0.979x | standalone (零JSC) |
| `src/format/js/settled/emit/call.cp` | `src/format/js/settled/emit/call.rs` | 1.5.0-B24 | 新增 | 1.050x | standalone (零JSC) |
| `src/format/js/settled/parser/class.cp` | `src/format/js/settled/parser/class.rs` | 1.5.0-B24 | 新增 | 1.186x | standalone (零JSC) |
| `src/format/js/settled/parser/types.cp` | `src/format/js/settled/parser/types.rs` | 1.5.0-B24 | 新增 | 1.185x | standalone (零JSC) |
| `src/format/js/settled/parser/mod.cp` | `src/format/js/settled/parser/mod.rs` | 1.5.0-B24 | 新增 | 1.079x | standalone (零JSC) |
| `src/format/js/settled/parser/statement.cp` | `src/format/js/settled/parser/statement.rs` | 1.5.0-B24 | 新增 | 1.091x | standalone (零JSC) |
| `src/format/js/settled/mod.cp` | `src/format/js/settled/mod.rs` | 1.5.0-B24 | 新增 | 0.923x | standalone (零JSC) |
| `src/format/js/settled/lexer.cp` | `src/format/js/settled/lexer.rs` | 1.5.0-B25 | 新增 | 1.147x | standalone (零JSC) |
| `src/format/js/settled/parser/expression.cp` | `src/format/js/settled/parser/expression.rs` | 1.5.0-B25 | 新增 | 1.151x | standalone (零JSC) |
| `src/sys/windows_format/wtf16.cp` | `src/sys/windows_format/wtf16.rs` | 1.5.0-B25 | 新增 | 1.261x | standalone (零JSC) |
| `src/sys/windows_format/addr_info.cp` | `src/sys/windows_format/addr_info.rs` | 1.5.0-B25 | 新增 | 1.000x | standalone (零JSC) |
| `src/sys/windows_format/priority_class.cp` | `src/sys/windows_format/priority_class.rs` | 1.5.0-B25 | 新增 | 1.129x | standalone (零JSC) |
| `src/sys/windows_format/crt_descriptors.cp` | `src/sys/windows_format/crt_descriptors.rs` | 1.5.0-B25 | 新增 | 3.099x | standalone (零JSC) |
| `src/sys/windows_format/icon.cp` | `src/sys/windows_format/icon.rs` | 1.5.0-B25 | 新增 | 2.039x | standalone (零JSC) |
| `src/sys/windows_format/directory_changes.cp` | `src/sys/windows_format/directory_changes.rs` | 1.5.0-B25 | 新增 | 1.361x | standalone (零JSC) |
| `src/sys/windows_format/cpu_time.cp` | `src/sys/windows_format/cpu_time.rs` | 1.5.0-B25 | 新增 | 0.723x | standalone (零JSC) |
| `src/sys/windows_format/environment.cp` | `src/sys/windows_format/environment.rs` | 1.5.0-B25 | 新增 | 1.944x | standalone (零JSC) |
| `src/sys/windows_format/product_name.cp` | `src/sys/windows_format/product_name.rs` | 1.5.0-B26 | 新增 | 2.205x | standalone (零JSC) |
| `src/sys/windows_format/file_time.cp` | `src/sys/windows_format/file_time.rs` | 1.5.0-B26 | 新增 | 0.841x | standalone (零JSC) |
| `src/sys/windows_format/version_info.cp` | `src/sys/windows_format/version_info.rs` | 1.5.0-B26 | 新增 | 1.091x | standalone (零JSC) |
| `src/sys/windows_format/open_flags.cp` | `src/sys/windows_format/open_flags.rs` | 1.5.0-B26 | 新增 | 1.018x | standalone (零JSC) |
| `src/sys/windows_format/ipc_frame.cp` | `src/sys/windows_format/ipc_frame.rs` | 1.5.0-B26 | 新增 | 0.766x | standalone (零JSC) |
| `src/sys/windows_format/path_syntax.cp` | `src/sys/windows_format/path_syntax.rs` | 1.5.0-B26 | 新增 | 1.127x | standalone (零JSC) |
| `src/sys/windows_format/key_input.cp` | `src/sys/windows_format/key_input.rs` | 1.5.0-B26 | 新增 | 1.026x | standalone (零JSC) |
| `src/sys/windows_format/reparse.cp` | `src/sys/windows_format/reparse.rs` | 1.5.0-B26 | 新增 | 1.125x | standalone (零JSC) |
| `src/sys/windows_format/command_line.cp` | `src/sys/windows_format/command_line.rs` | 1.5.0-B26 | 新增 | 1.011x | standalone (零JSC) |
| `src/sys/windows_format/adapter_addresses.cp` | `src/sys/windows_format/adapter_addresses.rs` | 1.5.0-B26 | 新增 | 0.697x | standalone (零JSC) |
| `src/sys/windows_format/mod.cp` | `src/sys/windows_format/mod.rs` | 1.5.0-B27 | 新增 | 1.760x | standalone (零JSC) |
| `src/sys/windows/user.cp` | `src/sys/windows/user.rs` | 1.5.0-B27 | 新增 | 4.512x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/console_title.cp` | `src/sys/windows/console_title.rs` | 1.5.0-B27 | 新增 | 2.565x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/pseudo_console.cp` | `src/sys/windows/pseudo_console.rs` | 1.5.0-B27 | 新增 | 2.133x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/pipe_readers.cp` | `src/sys/windows/pipe_readers.rs` | 1.5.0-B27 | 新增 | 2.590x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/cpu.cp` | `src/sys/windows/cpu.rs` | 1.5.0-B27 | 新增 | 3.229x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/network_interfaces.cp` | `src/sys/windows/network_interfaces.rs` | 1.5.0-B27 | 新增 | 2.042x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/startup.cp` | `src/sys/windows/startup.rs` | 1.5.0-B27 | 新增 | 1.732x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/system.cp` | `src/sys/windows/system.rs` | 1.5.0-B27 | 新增 | 1.674x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/nt.cp` | `src/sys/windows/nt.rs` | 1.5.0-B27 | 新增 | 1.270x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/interrupt.cp` | `src/sys/windows/interrupt.rs` | 1.5.0-B28 | 新增 | 1.577x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/crash_dump.cp` | `src/sys/windows/crash_dump.rs` | 1.5.0-B28 | 新增 | 2.182x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/registry.cp` | `src/sys/windows/registry.rs` | 1.5.0-B28 | 新增 | 2.000x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/process_info.cp` | `src/sys/windows/process_info.rs` | 1.5.0-B28 | 新增 | 2.470x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/resolver.cp` | `src/sys/windows/resolver.rs` | 1.5.0-B28 | 新增 | 1.018x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/pipe.cp` | `src/sys/windows/pipe.rs` | 1.5.0-B28 | 新增 | 1.229x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/named_pipe.cp` | `src/sys/windows/named_pipe.rs` | 1.5.0-B28 | 新增 | 2.381x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/sync_io.cp` | `src/sys/windows/sync_io.rs` | 1.5.0-B28 | 新增 | 1.953x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/console.cp` | `src/sys/windows/console.rs` | 1.5.0-B28 | 新增 | 1.170x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/rescle.cp` | `src/sys/windows/rescle.rs` | 1.5.0-B28 | 新增 | 1.221x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/process.cp` | `src/sys/windows/process.rs` | 1.5.0-B29 | 新增 | 2.006x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/private_folder.cp` | `src/sys/windows/private_folder.rs` | 1.5.0-B29 | 新增 | 1.648x | decouple (去Bun桥接后可进生态) |
| `src/sys/windows/fs.cp` | `src/sys/windows/fs.rs` | 1.5.0-B29 | 新增 | 1.198x | decouple (去Bun桥接后可进生态) |
| `src/jsc/WorkerRoomTimer.cp` | `src/jsc/WorkerRoomTimer.rs` | 1.5.0-B29 | 新增 | 2.676x | bun-only (紧耦合JSC/VM) |
| `src/jsc/ProcessEnv.cp` | `src/jsc/ProcessEnv.rs` | 1.5.0-B29 | 新增 | 1.268x | bun-only (紧耦合JSC/VM) |
| `src/jsc/ErrorInstance.cp` | `src/jsc/ErrorInstance.rs` | 1.5.0-B29 | 新增 | 0.912x | bun-only (紧耦合JSC/VM) |
| `src/jsc/AbortSignalTimeout.cp` | `src/jsc/AbortSignalTimeout.rs` | 1.5.0-B29 | 新增 | 2.414x | bun-only (紧耦合JSC/VM) |
| `src/jsc/WebAssembly.cp` | `src/jsc/WebAssembly.rs` | 1.5.0-B29 | 新增 | 1.033x | bun-only (紧耦合JSC/VM) |
| `src/jsc/unsettled_top_level_await.cp` | `src/jsc/unsettled_top_level_await.rs` | 1.5.0-B29 | 新增 | 2.296x | bun-only (紧耦合JSC/VM) |
| `src/jsc/MarkedList.cp` | `src/jsc/MarkedList.rs` | 1.5.0-B29 | 新增 | 0.994x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/MessageChannel.cp` | `src/jsc/webcore/MessageChannel.rs` | 1.5.0-B30 | 新增 | 2.091x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/CustomEvent.cp` | `src/jsc/webcore/CustomEvent.rs` | 1.5.0-B30 | 新增 | 1.667x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/AbortController.cp` | `src/jsc/webcore/AbortController.rs` | 1.5.0-B30 | 新增 | 2.471x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/HTTPHeaderName.cp` | `src/jsc/webcore/HTTPHeaderName.rs` | 1.5.0-B30 | 新增 | 3.539x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/active_object.cp` | `src/jsc/webcore/active_object.rs` | 1.5.0-B30 | 新增 | 2.613x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/DOMException.cp` | `src/jsc/webcore/DOMException.rs` | 1.5.0-B30 | 新增 | 1.645x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/CloseEvent.cp` | `src/jsc/webcore/CloseEvent.rs` | 1.5.0-B30 | 新增 | 1.816x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/ErrorEvent.cp` | `src/jsc/webcore/ErrorEvent.rs` | 1.5.0-B30 | 新增 | 2.059x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/inspect.cp` | `src/jsc/webcore/inspect.rs` | 1.5.0-B30 | 新增 | 3.565x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/GlobalScope.cp` | `src/jsc/webcore/GlobalScope.rs` | 1.5.0-B30 | 新增 | 2.338x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/ordered.cp` | `src/jsc/webcore/ordered.rs` | 1.5.0-B31 | 新增 | 2.254x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/worker_options.cp` | `src/jsc/webcore/worker_options.rs` | 1.5.0-B31 | 新增 | 3.647x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/transfer_list.cp` | `src/jsc/webcore/transfer_list.rs` | 1.5.0-B31 | 新增 | 1.966x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/worker_threads.cp` | `src/jsc/webcore/worker_threads.rs` | 1.5.0-B31 | 新增 | 1.470x | bun-only (紧耦合JSC/VM) |
| `src/jsc/declared_results_testing.cp` | `src/jsc/declared_results_testing.rs` | 1.5.0-B31 | 新增 | 1.417x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/webidl.cp` | `src/jsc/webcore/webidl.rs` | 1.5.0-B31 | 新增 | 0.882x | bun-only (紧耦合JSC/VM) |
| `src/jsc/SpawnSyncEventLoop.cp` | `src/jsc/SpawnSyncEventLoop.rs` | 1.5.0-B31 | 新增 | 1.173x | bun-only (紧耦合JSC/VM) |
| `src/jsc/CryptoKey.cp` | `src/jsc/CryptoKey.rs` | 1.5.0-B31 | 新增 | 1.363x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/Event.cp` | `src/jsc/webcore/Event.rs` | 1.5.0-B31 | 新增 | 1.159x | bun-only (紧耦合JSC/VM) |
| `src/jsc/lazy_transpiler.cp` | `src/jsc/lazy_transpiler.rs` | 1.5.0-B31 | 新增 | 1.496x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/envelope.cp` | `src/jsc/webcore/envelope.rs` | 1.5.0-B32 | 新增 | 2.447x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/MessageEvent.cp` | `src/jsc/webcore/MessageEvent.rs` | 1.5.0-B32 | 新增 | 2.241x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/value.cp` | `src/jsc/webcore/structured_clone/value.rs` | 1.5.0-B32 | 新增 | 2.070x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/crypto_key.cp` | `src/jsc/webcore/structured_clone/crypto_key.rs` | 1.5.0-B32 | 新增 | 2.393x | bun-only (紧耦合JSC/VM) |
| `src/jsc/bindgen/native.cp` | `src/jsc/bindgen/native.rs` | 1.5.0-B32 | 新增 | 2.443x | bun-only (紧耦合JSC/VM) |
| `src/jsc/bindgen/reg_exp.cp` | `src/jsc/bindgen/reg_exp.rs` | 1.5.0-B32 | 新增 | 1.741x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/names.cp` | `src/jsc/webcore/structured_clone/names.rs` | 1.5.0-B32 | 新增 | 2.249x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/message_pipe.cp` | `src/jsc/webcore/message_pipe.rs` | 1.5.0-B32 | 新增 | 2.033x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/PerformanceObserver.cp` | `src/jsc/webcore/PerformanceObserver.rs` | 1.5.0-B32 | 新增 | 1.719x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/PerformanceEntry.cp` | `src/jsc/webcore/PerformanceEntry.rs` | 1.5.0-B32 | 新增 | 1.955x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/BroadcastChannel.cp` | `src/jsc/webcore/BroadcastChannel.rs` | 1.5.0-B33 | 新增 | 1.454x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/message.cp` | `src/jsc/webcore/structured_clone/message.rs` | 1.5.0-B33 | 新增 | 1.904x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone.cp` | `src/jsc/webcore/structured_clone.rs` | 1.5.0-B33 | 新增 | 2.032x | bun-only (紧耦合JSC/VM) |
| `src/jsc/JSArrayBuffer.cp` | `src/jsc/JSArrayBuffer.rs` | 1.5.0-B33 | 新增 | 1.096x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/table.cp` | `src/jsc/webcore/structured_clone/table.rs` | 1.5.0-B33 | 新增 | 1.510x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/worker_mailbox.cp` | `src/jsc/webcore/worker_mailbox.rs` | 1.5.0-B33 | 新增 | 1.906x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/Performance.cp` | `src/jsc/webcore/Performance.rs` | 1.5.0-B33 | 新增 | 2.089x | bun-only (紧耦合JSC/VM) |
| `src/jsc/bindgen/cells.cp` | `src/jsc/bindgen/cells.rs` | 1.5.0-B33 | 新增 | 1.427x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/URLSearchParams.cp` | `src/jsc/webcore/URLSearchParams.rs` | 1.5.0-B33 | 新增 | 2.044x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/DomContext.cp` | `src/jsc/webcore/DomContext.rs` | 1.5.0-B33 | 新增 | 1.729x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/copier.cp` | `src/jsc/webcore/structured_clone/copier.rs` | 1.5.0-B34 | 新增 | 1.616x | bun-only (紧耦合JSC/VM) |
| `src/jsc/import_order.cp` | `src/jsc/import_order.rs` | 1.5.0-B34 | 新增 | 2.214x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/MessagePort.cp` | `src/jsc/webcore/MessagePort.rs` | 1.5.0-B34 | 新增 | 1.537x | bun-only (紧耦合JSC/VM) |
| `src/jsc/JSFinalObject.cp` | `src/jsc/JSFinalObject.rs` | 1.5.0-B34 | 新增 | 1.291x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/Worker.cp` | `src/jsc/webcore/Worker.rs` | 1.5.0-B34 | 新增 | 1.972x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/AbortSignal.cp` | `src/jsc/webcore/AbortSignal.rs` | 1.5.0-B34 | 新增 | 2.324x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/EventTarget.cp` | `src/jsc/webcore/EventTarget.rs` | 1.5.0-B34 | 新增 | 1.568x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/DOMURL.cp` | `src/jsc/webcore/DOMURL.rs` | 1.5.0-B34 | 新增 | 1.707x | bun-only (紧耦合JSC/VM) |
| `src/jsc/compiled_program.cp` | `src/jsc/compiled_program.rs` | 1.5.0-B34 | 新增 | 1.136x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/format.cp` | `src/jsc/webcore/structured_clone/format.rs` | 1.5.0-B34 | 新增 | 1.062x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/FetchHeaders.cp` | `src/jsc/webcore/FetchHeaders.rs` | 1.5.0-B35 | 新增 | 1.198x | bun-only (紧耦合JSC/VM) |
| `src/jsc/webcore/structured_clone/deserializer.cp` | `src/jsc/webcore/structured_clone/deserializer.rs` | 1.5.0-B35 | 新增 | 1.196x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/serializable.cp` | `src/runtime/webcore/serializable.rs` | 1.5.0-B35 | 新增 | 3.175x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/url_pattern/component.cp` | `src/runtime/webcore/url_pattern/component.rs` | 1.5.0-B35 | 新增 | 5.138x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/WebSocketProxy.cp` | `src/runtime/webcore/websocket/WebSocketProxy.rs` | 1.5.0-B35 | 新增 | 2.178x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/native.cp` | `src/runtime/webcore/websocket/native.rs` | 1.5.0-B35 | 新增 | 2.169x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/payload.cp` | `src/runtime/webcore/websocket/payload.rs` | 1.5.0-B35 | 新增 | 4.133x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/WebSocketDeflate.cp` | `src/runtime/webcore/websocket/WebSocketDeflate.rs` | 1.5.0-B35 | 新增 | 2.776x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/blob/memfd.cp` | `src/runtime/webcore/blob/memfd.rs` | 1.5.0-B35 | 新增 | 3.287x | bun-only (紧耦合JSC/VM) |
| `src/runtime/server/PendingRequest.cp` | `src/runtime/server/PendingRequest.rs` | 1.5.0-B35 | 新增 | 3.098x | bun-only (紧耦合JSC/VM) |
| `src/runtime/server/ServerRouteList.cp` | `src/runtime/server/ServerRouteList.rs` | 1.5.0-B36 | 新增 | 4.000x | bun-only (紧耦合JSC/VM) |
| `src/runtime/server/BunRequest.cp` | `src/runtime/server/BunRequest.rs` | 1.5.0-B36 | 新增 | 2.709x | bun-only (紧耦合JSC/VM) |
| `src/runtime/socket/pending_writes.cp` | `src/runtime/socket/pending_writes.rs` | 1.5.0-B36 | 新增 | 1.921x | decouple (去Bun桥接后可进生态) |
| `src/runtime/shell/StdinPipe.cp` | `src/runtime/shell/StdinPipe.rs` | 1.5.0-B36 | 新增 | 2.983x | bun-only (紧耦合JSC/VM) |
| `src/runtime/shell/builtin/batch.cp` | `src/runtime/shell/builtin/batch.rs` | 1.5.0-B36 | 新增 | 4.042x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/node_process_windows.cp` | `src/runtime/node/node_process_windows.rs` | 1.5.0-B36 | 新增 | 2.017x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/quic/state_and_stats.cp` | `src/runtime/node/quic/state_and_stats.rs` | 1.5.0-B36 | 新增 | 1.878x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/node_url_binding.cp` | `src/runtime/node/node_url_binding.rs` | 1.5.0-B36 | 新增 | 3.683x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/bun/h2/inbound_fields.cp` | `src/runtime/api/bun/h2/inbound_fields.rs` | 1.5.0-B36 | 新增 | 3.423x | bun-only (紧耦合JSC/VM) |
| `src/runtime/typescript_front.cp` | `src/runtime/typescript_front.rs` | 1.5.0-B36 | 新增 | 4.514x | decouple (去Bun桥接后可进生态) |
| `src/runtime/cli/compile_command/stored_strings.cp` | `src/runtime/cli/compile_command/stored_strings.rs` | 1.5.0-B37 | 新增 | 3.440x | standalone (零JSC) |
| `src/runtime/cli/compile_command/library/entry_points.cp` | `src/runtime/cli/compile_command/library/entry_points.rs` | 1.5.0-B37 | 新增 | 3.932x | standalone (零JSC) |
| `src/runtime/cli/compile_command/failure.cp` | `src/runtime/cli/compile_command/failure.rs` | 1.5.0-B37 | 新增 | 2.031x | standalone (零JSC) |
| `src/runtime/test_runner/expect/mock.cp` | `src/runtime/test_runner/expect/mock.rs` | 1.5.0-B37 | 新增 | 3.217x | bun-only (紧耦合JSC/VM) |
| `src/runtime/valkey_jsc/hold.cp` | `src/runtime/valkey_jsc/hold.rs` | 1.5.0-B37 | 新增 | 2.217x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/fetch/RequestInit.cp` | `src/runtime/webcore/fetch/RequestInit.rs` | 1.5.0-B37 | 新增 | 2.353x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/url_pattern/init.cp` | `src/runtime/webcore/url_pattern/init.rs` | 1.5.0-B37 | 新增 | 3.059x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/blob/fd_job.cp` | `src/runtime/webcore/blob/fd_job.rs` | 1.5.0-B37 | 新增 | 2.761x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/tls.cp` | `src/runtime/webcore/websocket/tls.rs` | 1.5.0-B37 | 新增 | 2.045x | bun-only (紧耦合JSC/VM) |
| `src/runtime/timer/js_timer.cp` | `src/runtime/timer/js_timer.rs` | 1.5.0-B37 | 新增 | 1.462x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/compile_command/command.cp` | `src/runtime/cli/compile_command/command.rs` | 1.5.0-B38 | 新增 | 3.603x | standalone (零JSC) |
| `src/runtime/cli/compile_command/printing.cp` | `src/runtime/cli/compile_command/printing.rs` | 1.5.0-B38 | 新增 | 3.037x | standalone (零JSC) |
| `src/runtime/test_runner/expect/numbers.cp` | `src/runtime/test_runner/expect/numbers.rs` | 1.5.0-B38 | 新增 | 3.158x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/equality.cp` | `src/runtime/test_runner/expect/equality.rs` | 1.5.0-B38 | 新增 | 3.074x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/text.cp` | `src/runtime/test_runner/expect/text.rs` | 1.5.0-B38 | 新增 | 3.219x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/blob/windows/write_file.cp` | `src/runtime/webcore/blob/windows/write_file.rs` | 1.5.0-B38 | 新增 | 2.155x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/blob/windows/job_file.cp` | `src/runtime/webcore/blob/windows/job_file.rs` | 1.5.0-B38 | 新增 | 2.857x | decouple (去Bun桥接后可进生态) |
| `src/runtime/webcore/blob/windows/read_file.cp` | `src/runtime/webcore/blob/windows/read_file.rs` | 1.5.0-B38 | 新增 | 2.463x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/vi_utils.cp` | `src/runtime/test_runner/vi_utils.rs` | 1.5.0-B38 | 新增 | 1.945x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/node_os_windows.cp` | `src/runtime/node/node_os_windows.rs` | 1.5.0-B38 | 新增 | 2.267x | bun-only (紧耦合JSC/VM) |
| `src/runtime/bin_entry/bti.cp` | `src/runtime/bin_entry/bti.rs` | 1.5.0-B39 | 新增 | 2.647x | bun-only (紧耦合JSC/VM) |
| `src/runtime/checker_queries_testing.cp` | `src/runtime/checker_queries_testing.rs` | 1.5.0-B39 | 新增 | 3.310x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/test_context_parameter.cp` | `src/runtime/test_runner/test_context_parameter.rs` | 1.5.0-B39 | 新增 | 2.763x | bun-only (紧耦合JSC/VM) |
| `src/runtime/napi/uv_windows.cp` | `src/runtime/napi/uv_windows.rs` | 1.5.0-B39 | 新增 | 1.630x | standalone (零JSC) |
| `src/runtime/webcore/blob/windows/blocking.cp` | `src/runtime/webcore/blob/windows/blocking.rs` | 1.5.0-B39 | 新增 | 4.588x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/addEqualityTesters.cp` | `src/runtime/test_runner/expect/addEqualityTesters.rs` | 1.5.0-B39 | 新增 | 2.317x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/getState.cp` | `src/runtime/test_runner/expect/getState.rs` | 1.5.0-B39 | 新增 | 2.528x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/snapshots.cp` | `src/runtime/test_runner/expect/snapshots.rs` | 1.5.0-B39 | 新增 | 3.015x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/predicates.cp` | `src/runtime/test_runner/expect/predicates.rs` | 1.5.0-B39 | 新增 | 3.225x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/to_throw.cp` | `src/runtime/test_runner/expect/to_throw.rs` | 1.5.0-B39 | 新增 | 2.576x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/compile_command/reports.cp` | `src/runtime/cli/compile_command/reports.rs` | 1.5.0-B40 | 新增 | 3.043x | standalone (零JSC) |
| `src/runtime/cli/compile_command/library/typed_files.cp` | `src/runtime/cli/compile_command/library/typed_files.rs` | 1.5.0-B40 | 新增 | 3.617x | standalone (零JSC) |
| `src/runtime/cli/compile_command/trimming.cp` | `src/runtime/cli/compile_command/trimming.rs` | 1.5.0-B40 | 新增 | 2.367x | standalone (零JSC) |
| `src/runtime/socket/FdPipe.cp` | `src/runtime/socket/FdPipe.rs` | 1.5.0-B40 | 新增 | 1.452x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/url_pattern/tokenizer.cp` | `src/runtime/webcore/url_pattern/tokenizer.rs` | 1.5.0-B40 | 新增 | 1.853x | standalone (零JSC) |
| `src/runtime/cli/compile_command.cp` | `src/runtime/cli/compile_command.rs` | 1.5.0-B40 | 新增 | 1.787x | standalone (零JSC) |
| `src/runtime/cli/compile_command/library.cp` | `src/runtime/cli/compile_command/library.rs` | 1.5.0-B40 | 新增 | 3.063x | standalone (零JSC) |
| `src/runtime/cli/check_command/compile_check.cp` | `src/runtime/cli/check_command/compile_check.rs` | 1.5.0-B40 | 新增 | 2.395x | standalone (零JSC) |
| `src/runtime/api/bun/h2/field_checks.cp` | `src/runtime/api/bun/h2/field_checks.rs` | 1.5.0-B40 | 新增 | 1.626x | standalone (零JSC) |
| `src/runtime/api/bundler_plugin.cp` | `src/runtime/api/bundler_plugin.rs` | 1.5.0-B40 | 新增 | 2.325x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/for_ws.cp` | `src/runtime/webcore/websocket/for_ws.rs` | 1.5.0-B41 | 新增 | 3.216x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/options.cp` | `src/runtime/webcore/websocket/options.rs` | 1.5.0-B41 | 新增 | 2.906x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/pm_diff_unseen.cp` | `src/runtime/cli/pm_diff_unseen.rs` | 1.5.0-B41 | 新增 | 3.167x | standalone (零JSC) |
| `src/runtime/webcore/url_pattern/constructor_string.cp` | `src/runtime/webcore/url_pattern/constructor_string.rs` | 1.5.0-B41 | 新增 | 2.068x | bun-only (紧耦合JSC/VM) |
| `src/runtime/server/node_http_headers.cp` | `src/runtime/server/node_http_headers.rs` | 1.5.0-B41 | 新增 | 2.627x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/compile_ahead_of_time.cp` | `src/runtime/api/compile_ahead_of_time.rs` | 1.5.0-B41 | 新增 | 2.278x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/JSSourceMap.cp` | `src/runtime/api/JSSourceMap.rs` | 1.5.0-B41 | 新增 | 2.174x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/matcher.cp` | `src/runtime/test_runner/expect/matcher.rs` | 1.5.0-B41 | 新增 | 1.577x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/trim_testing.cp` | `src/runtime/api/trim_testing.rs` | 1.5.0-B41 | 新增 | 1.700x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/environment.cp` | `src/runtime/test_runner/environment.rs` | 1.5.0-B41 | 新增 | 1.877x | bun-only (紧耦合JSC/VM) |
| `src/runtime/napi/uv_stubs.cp` | `src/runtime/napi/uv_stubs.rs` | 1.5.0-B42 | 新增 | 1.084x | standalone (零JSC) |
| `src/runtime/webcore/websocket/request.cp` | `src/runtime/webcore/websocket/request.rs` | 1.5.0-B42 | 新增 | 2.878x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/bun/h2/outbound_fields.cp` | `src/runtime/api/bun/h2/outbound_fields.rs` | 1.5.0-B42 | 新增 | 2.469x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/fetch/FetchTrace.cp` | `src/runtime/webcore/fetch/FetchTrace.rs` | 1.5.0-B42 | 新增 | 2.852x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/url_pattern/canonicalize.cp` | `src/runtime/webcore/url_pattern/canonicalize.rs` | 1.5.0-B42 | 新增 | 2.603x | standalone (零JSC) |
| `src/runtime/test_runner/expect/mock_calls.cp` | `src/runtime/test_runner/expect/mock_calls.rs` | 1.5.0-B42 | 新增 | 1.870x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/DOMFormData.cp` | `src/runtime/webcore/DOMFormData.rs` | 1.5.0-B42 | 新增 | 2.090x | bun-only (紧耦合JSC/VM) |
| `src/runtime/socket/node_http_socket.cp` | `src/runtime/socket/node_http_socket.rs` | 1.5.0-B42 | 新增 | 1.221x | bun-only (紧耦合JSC/VM) |
| `src/runtime/dns_jsc/answer_jsc.cp` | `src/runtime/dns_jsc/answer_jsc.rs` | 1.5.0-B42 | 新增 | 1.427x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/collections.cp` | `src/runtime/test_runner/expect/collections.rs` | 1.5.0-B42 | 新增 | 2.106x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/test_context_around.cp` | `src/runtime/test_runner/test_context_around.rs` | 1.5.0-B43 | 新增 | 1.436x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/check_command/typed_files.cp` | `src/runtime/cli/check_command/typed_files.rs` | 1.5.0-B43 | 新增 | 1.834x | decouple (去Bun桥接后可进生态) |
| `src/runtime/cli/test/ShardsByReach.cp` | `src/runtime/cli/test/ShardsByReach.rs` | 1.5.0-B43 | 新增 | 2.392x | standalone (零JSC) |
| `src/runtime/node/histogram.cp` | `src/runtime/node/histogram.rs` | 1.5.0-B43 | 新增 | 1.658x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/diagnostics.cp` | `src/runtime/webcore/websocket/diagnostics.rs` | 1.5.0-B43 | 新增 | 1.367x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/compile_command/entry_points.cp` | `src/runtime/cli/compile_command/entry_points.rs` | 1.5.0-B43 | 新增 | 2.238x | standalone (零JSC) |
| `src/runtime/webcore/websocket/WebSocketProxyTunnel.cp` | `src/runtime/webcore/websocket/WebSocketProxyTunnel.rs` | 1.5.0-B43 | 新增 | 1.390x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/MIMEType.cp` | `src/runtime/node/MIMEType.rs` | 1.5.0-B43 | 新增 | 1.561x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/bundle_thread.cp` | `src/runtime/api/bundle_thread.rs` | 1.5.0-B43 | 新增 | 1.774x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/blob/windows/copy_file.cp` | `src/runtime/webcore/blob/windows/copy_file.rs` | 1.5.0-B43 | 新增 | 2.133x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect/mock_results.cp` | `src/runtime/test_runner/expect/mock_results.rs` | 1.5.0-B44 | 新增 | 1.996x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/URLPattern.cp` | `src/runtime/webcore/URLPattern.rs` | 1.5.0-B44 | 新增 | 1.511x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/vi_wait.cp` | `src/runtime/test_runner/vi_wait.rs` | 1.5.0-B44 | 新增 | 1.365x | bun-only (紧耦合JSC/VM) |
| `src/runtime/api/cron_os.cp` | `src/runtime/api/cron_os.rs` | 1.5.0-B44 | 新增 | 1.949x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/node_http_parser.cp` | `src/runtime/node/node_http_parser.rs` | 1.5.0-B44 | 新增 | 1.401x | bun-only (紧耦合JSC/VM) |
| `src/runtime/read_ahead.cp` | `src/runtime/read_ahead.rs` | 1.5.0-B44 | 新增 | 1.166x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/WebSocket.cp` | `src/runtime/webcore/WebSocket.rs` | 1.5.0-B44 | 新增 | 1.411x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/content_mapper_process.cp` | `src/runtime/cli/content_mapper_process.rs` | 1.5.0-B44 | 新增 | 1.753x | decouple (去Bun桥接后可进生态) |
| `src/runtime/webcore/url_pattern/parser.cp` | `src/runtime/webcore/url_pattern/parser.rs` | 1.5.0-B44 | 新增 | 1.810x | standalone (零JSC) |
| `src/runtime/test_runner/test_context.cp` | `src/runtime/test_runner/test_context.rs` | 1.5.0-B44 | 新增 | 1.625x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/startup_options.cp` | `src/runtime/cli/startup_options.rs` | 1.5.0-B45 | 新增 | 1.499x | decouple (去Bun桥接后可进生态) |
| `src/runtime/webcore/Cookie.cp` | `src/runtime/webcore/Cookie.rs` | 1.5.0-B45 | 新增 | 1.730x | decouple (去Bun桥接后可进生态) |
| `src/runtime/cli/compile_command/library/package_files.cp` | `src/runtime/cli/compile_command/library/package_files.rs` | 1.5.0-B45 | 新增 | 1.384x | standalone (零JSC) |
| `src/runtime/code_resolver_testing.cp` | `src/runtime/code_resolver_testing.rs` | 1.5.0-B45 | 新增 | 0.767x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/fuzzilli_compile_loop.cp` | `src/runtime/cli/fuzzilli_compile_loop.rs` | 1.5.0-B45 | 新增 | 1.545x | standalone (零JSC) |
| `src/runtime/webcore/blob/windows/mod.cp` | `src/runtime/webcore/blob/windows/mod.rs` | 1.5.0-B45 | 新增 | 1.727x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/short_run.cp` | `src/runtime/cli/short_run.rs` | 1.5.0-B45 | 新增 | 1.438x | decouple (去Bun桥接后可进生态) |
| `src/runtime/removed_feature.cp` | `src/runtime/removed_feature.rs` | 1.5.0-B45 | 新增 | 0.955x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/module_mock.cp` | `src/runtime/test_runner/module_mock.rs` | 1.5.0-B45 | 新增 | 0.750x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webview/chrome_socket.cp` | `src/runtime/webview/chrome_socket.rs` | 1.5.0-B45 | 新增 | 1.900x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/compile_command/library/declarations.cp` | `src/runtime/cli/compile_command/library/declarations.rs` | 1.5.0-B46 | 新增 | 2.964x | standalone (零JSC) |
| `src/runtime/test_runner/dom_format.cp` | `src/runtime/test_runner/dom_format.rs` | 1.5.0-B46 | 新增 | 1.709x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/compile_command/configuration.cp` | `src/runtime/cli/compile_command/configuration.rs` | 1.5.0-B46 | 新增 | 1.051x | standalone (零JSC) |
| `src/runtime/webcore/websocket/events.cp` | `src/runtime/webcore/websocket/events.rs` | 1.5.0-B46 | 新增 | 1.611x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/fuzzilli_run_comparison.cp` | `src/runtime/cli/fuzzilli_run_comparison.rs` | 1.5.0-B46 | 新增 | 2.050x | standalone (零JSC) |
| `src/runtime/cli/check_command/declarations.cp` | `src/runtime/cli/check_command/declarations.rs` | 1.5.0-B46 | 新增 | 1.423x | decouple (去Bun桥接后可进生态) |
| `src/runtime/test_runner/test_context_fixtures.cp` | `src/runtime/test_runner/test_context_fixtures.rs` | 1.5.0-B46 | 新增 | 1.892x | bun-only (紧耦合JSC/VM) |
| `src/runtime/node/node_zip_binding.cp` | `src/runtime/node/node_zip_binding.rs` | 1.5.0-B46 | 新增 | 1.024x | bun-only (紧耦合JSC/VM) |
| `src/runtime/test_runner/expect_deferred.cp` | `src/runtime/test_runner/expect_deferred.rs` | 1.5.0-B46 | 新增 | 1.157x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/WebSocketUpgradeClient.cp` | `src/runtime/webcore/websocket/WebSocketUpgradeClient.rs` | 1.5.0-B46 | 新增 | 1.111x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/compile_options.cp` | `src/runtime/cli/compile_options.rs` | 1.5.0-B47 | 新增 | 1.189x | decouple (去Bun桥接后可进生态) |
| `src/runtime/cli/compile_command/build.cp` | `src/runtime/cli/compile_command/build.rs` | 1.5.0-B47 | 新增 | 1.199x | decouple (去Bun桥接后可进生态) |
| `src/runtime/napi/uv.cp` | `src/runtime/napi/uv.rs` | 1.5.0-B47 | 新增 | 1.113x | bun-only (紧耦合JSC/VM) |
| `src/runtime/cli/run_compiled.cp` | `src/runtime/cli/run_compiled.rs` | 1.5.0-B47 | 新增 | 1.199x | bun-only (紧耦合JSC/VM) |
| `src/runtime/webcore/websocket/websocket_client.cp` | `src/runtime/webcore/websocket/websocket_client.rs` | 1.5.0-B47 | 新增 | 1.174x | bun-only (紧耦合JSC/VM) |
| `src/sema/erasure.cp` | `src/sema/erasure.rs` | 1.5.0-B47 | 新增 | 4.667x | standalone (零JSC) |
| `src/sema/module_format/esm_syntax.cp` | `src/sema/module_format/esm_syntax.rs` | 1.5.0-B47 | 新增 | 3.515x | standalone (零JSC) |
| `src/sema/module_format/main_module.cp` | `src/sema/module_format/main_module.rs` | 1.5.0-B47 | 新增 | 2.394x | standalone (零JSC) |
| `src/sema/module_format.cp` | `src/sema/module_format.rs` | 1.5.0-B47 | 新增 | 1.506x | standalone (零JSC) |
| `src/sema/bind/property_place.cp` | `src/sema/bind/property_place.rs` | 1.5.0-B47 | 新增 | 5.647x | standalone (零JSC) |
| `src/sema/bind/runtime/bits.cp` | `src/sema/bind/runtime/bits.rs` | 1.5.0-B48 | 新增 | 2.580x | standalone (零JSC) |
| `src/sema/driver/compile/parts.cp` | `src/sema/driver/compile/parts.rs` | 1.5.0-B48 | 新增 | 2.667x | standalone (零JSC) |
| `src/sema/bind/closed_module.cp` | `src/sema/bind/closed_module.rs` | 1.5.0-B48 | 新增 | 6.784x | standalone (零JSC) |
| `src/sema/util/helpers.cp` | `src/sema/util/helpers.rs` | 1.5.0-B48 | 新增 | 2.964x | standalone (零JSC) |
| `src/sema/driver/compile/runtime_json.cp` | `src/sema/driver/compile/runtime_json.rs` | 1.5.0-B48 | 新增 | 5.794x | standalone (零JSC) |
| `src/sema/resolve/project_resolvers.cp` | `src/sema/resolve/project_resolvers.rs` | 1.5.0-B48 | 新增 | 6.422x | standalone (零JSC) |
| `src/sema/resolve/code/declarations.cp` | `src/sema/resolve/code/declarations.rs` | 1.5.0-B48 | 新增 | 5.426x | standalone (零JSC) |
| `src/sema/driver/compile/disk.cp` | `src/sema/driver/compile/disk.rs` | 1.5.0-B48 | 新增 | 2.071x | standalone (零JSC) |
| `src/sema/driver/compile/queue.cp` | `src/sema/driver/compile/queue.rs` | 1.5.0-B48 | 新增 | 2.274x | standalone (零JSC) |
| `src/sema/driver/compile/locator.cp` | `src/sema/driver/compile/locator.rs` | 1.5.0-B48 | 新增 | 2.931x | standalone (零JSC) |
| `src/sema/check/shared_indexes.cp` | `src/sema/check/shared_indexes.rs` | 1.5.0-B49 | 新增 | 2.493x | standalone (零JSC) |
| `src/sema/hir_from_data.cp` | `src/sema/hir_from_data.rs` | 1.5.0-B49 | 新增 | 2.347x | standalone (零JSC) |
| `src/sema/import_sites/encoders.cp` | `src/sema/import_sites/encoders.rs` | 1.5.0-B49 | 新增 | 2.724x | standalone (零JSC) |
| `src/sema/driver/incremental/moved.cp` | `src/sema/driver/incremental/moved.rs` | 1.5.0-B49 | 新增 | 3.057x | standalone (零JSC) |
| `src/sema/parser/summarize/compile.cp` | `src/sema/parser/summarize/compile.rs` | 1.5.0-B49 | 新增 | 2.456x | standalone (零JSC) |
| `src/sema/file_analysis/top_level_await.cp` | `src/sema/file_analysis/top_level_await.rs` | 1.5.0-B49 | 新增 | 3.547x | standalone (零JSC) |
| `src/sema/bind/runtime/type_only_code.cp` | `src/sema/bind/runtime/type_only_code.rs` | 1.5.0-B49 | 新增 | 3.323x | standalone (零JSC) |
| `src/sema/import_sites/exported_paths.cp` | `src/sema/import_sites/exported_paths.rs` | 1.5.0-B49 | 新增 | 2.930x | standalone (零JSC) |
| `src/sema/bind/runtime/namespace_exports.cp` | `src/sema/bind/runtime/namespace_exports.rs` | 1.5.0-B49 | 新增 | 3.731x | standalone (零JSC) |
| `src/sema/check/symbol_ids.cp` | `src/sema/check/symbol_ids.rs` | 1.5.0-B49 | 新增 | 1.361x | standalone (零JSC) |
| `src/sema/import_sites/wrapper_variables.cp` | `src/sema/import_sites/wrapper_variables.rs` | 1.5.0-B50 | 新增 | 2.924x | standalone (零JSC) |
| `src/sema/bind/runtime/private_names.cp` | `src/sema/bind/runtime/private_names.rs` | 1.5.0-B50 | 新增 | 3.887x | standalone (零JSC) |
| `src/sema/import_sites/written_arms.cp` | `src/sema/import_sites/written_arms.rs` | 1.5.0-B50 | 新增 | 2.862x | standalone (零JSC) |
| `src/sema/fold/folder_imports.cp` | `src/sema/fold/folder_imports.rs` | 1.5.0-B50 | 新增 | 3.522x | standalone (零JSC) |
| `src/sema/parser/head.cp` | `src/sema/parser/head.rs` | 1.5.0-B50 | 新增 | 1.605x | standalone (零JSC) |
| `src/sema/bind/binder/runtime_hooks.cp` | `src/sema/bind/binder/runtime_hooks.rs` | 1.5.0-B50 | 新增 | 2.452x | standalone (零JSC) |
| `src/sema/parser/parser/json.cp` | `src/sema/parser/parser/json.rs` | 1.5.0-B50 | 新增 | 1.310x | standalone (零JSC) |
| `src/sema/check/order.cp` | `src/sema/check/order.rs` | 1.5.0-B50 | 新增 | 0.966x | standalone (零JSC) |
| `src/sema/messages.cp` | `src/sema/messages.rs` | 1.5.0-B50 | 新增 | 1.118x | standalone (零JSC) |
| `src/sema/check/infer_traces.cp` | `src/sema/check/infer_traces.rs` | 1.5.0-B50 | 新增 | 1.097x | standalone (零JSC) |
| `src/sema/check/aot/type_identity/lanes.cp` | `src/sema/check/aot/type_identity/lanes.rs` | 1.5.0-B51 | 新增 | 1.161x | standalone (零JSC) |
| `src/sema/check/aot/type_identity.cp` | `src/sema/check/aot/type_identity.rs` | 1.5.0-B51 | 新增 | 1.103x | standalone (零JSC) |
| `src/sema/check/aot/early_errors.cp` | `src/sema/check/aot/early_errors.rs` | 1.5.0-B51 | 新增 | 1.372x | standalone (零JSC) |
| `src/sema/check/aot/diagnostic_location.cp` | `src/sema/check/aot/diagnostic_location.rs` | 1.5.0-B51 | 新增 | 1.816x | standalone (零JSC) |
| `src/sema/check/aot/alias_mentions.cp` | `src/sema/check/aot/alias_mentions.rs` | 1.5.0-B51 | 新增 | 1.641x | standalone (零JSC) |
| `src/sema/check/aot/diagnostic_subject.cp` | `src/sema/check/aot/diagnostic_subject.rs` | 1.5.0-B51 | 新增 | 1.676x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/syntax_class.cp` | `src/sema/check/aot/early_errors/syntax_class.rs` | 1.5.0-B51 | 新增 | 1.295x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/primitives.cp` | `src/sema/check/aot/type_shape/primitives.rs` | 1.5.0-B51 | 新增 | 1.750x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/sink.cp` | `src/sema/check/aot/early_errors/sink.rs` | 1.5.0-B51 | 新增 | 0.959x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/unions.cp` | `src/sema/check/aot/type_shape/unions.rs` | 1.5.0-B51 | 新增 | 1.061x | standalone (零JSC) |
| `src/sema/check/aot/lowering_hooks.cp` | `src/sema/check/aot/lowering_hooks.rs` | 1.5.0-B52 | 新增 | 1.000x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/report.cp` | `src/sema/check/aot/early_errors/report.rs` | 1.5.0-B52 | 新增 | 1.346x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/names.cp` | `src/sema/check/aot/early_errors/names.rs` | 1.5.0-B52 | 新增 | 1.176x | standalone (零JSC) |
| `src/sema/check/related.cp` | `src/sema/check/related.rs` | 1.5.0-B52 | 新增 | 1.046x | standalone (零JSC) |
| `src/sema/check/aot/mod.cp` | `src/sema/check/aot/mod.rs` | 1.5.0-B52 | 新增 | 0.988x | standalone (零JSC) |
| `src/sema/check/aot/const_inlining.cp` | `src/sema/check/aot/const_inlining.rs` | 1.5.0-B52 | 新增 | 1.288x | standalone (零JSC) |
| `src/sema/check/errors_js.cp` | `src/sema/check/errors_js.rs` | 1.5.0-B52 | 新增 | 1.095x | standalone (零JSC) |
| `src/sema/driver/incremental/ahead.cp` | `src/sema/driver/incremental/ahead.rs` | 1.5.0-B52 | 新增 | 1.353x | standalone (零JSC) |
| `src/sema/fold/folder_commonjs.cp` | `src/sema/fold/folder_commonjs.rs` | 1.5.0-B52 | 新增 | 1.098x | standalone (零JSC) |
| `src/sema/import_sites/scan.cp` | `src/sema/import_sites/scan.rs` | 1.5.0-B52 | 新增 | 1.107x | standalone (零JSC) |
| `src/sema/fold/known_constructors.cp` | `src/sema/fold/known_constructors.rs` | 1.5.0-B53 | 新增 | 1.250x | standalone (零JSC) |
| `src/sema/hir/module_syntax.cp` | `src/sema/hir/module_syntax.rs` | 1.5.0-B53 | 新增 | 1.427x | standalone (零JSC) |
| `src/sema/program/explain_files.cp` | `src/sema/program/explain_files.rs` | 1.5.0-B53 | 新增 | 1.339x | standalone (零JSC) |
| `src/sema/check/aot/type_arguments.cp` | `src/sema/check/aot/type_arguments.rs` | 1.5.0-B53 | 新增 | 1.320x | standalone (零JSC) |
| `src/sema/parser/parser/pure_calls.cp` | `src/sema/parser/parser/pure_calls.rs` | 1.5.0-B53 | 新增 | 1.398x | standalone (零JSC) |
| `src/sema/bind/runtime/binding_kinds.cp` | `src/sema/bind/runtime/binding_kinds.rs` | 1.5.0-B53 | 新增 | 1.191x | standalone (零JSC) |
| `src/sema/bind/runtime/metadata_references.cp` | `src/sema/bind/runtime/metadata_references.rs` | 1.5.0-B53 | 新增 | 1.182x | standalone (零JSC) |
| `src/sema/check/related_expected.cp` | `src/sema/check/related_expected.rs` | 1.5.0-B53 | 新增 | 1.164x | standalone (零JSC) |
| `src/sema/driver/compile/log_message.cp` | `src/sema/driver/compile/log_message.rs` | 1.5.0-B53 | 新增 | 1.179x | standalone (零JSC) |
| `src/sema/check/aot/builtin_types.cp` | `src/sema/check/aot/builtin_types.rs` | 1.5.0-B53 | 新增 | 1.193x | standalone (零JSC) |
| `src/sema/fold/inputs.cp` | `src/sema/fold/inputs.rs` | 1.5.0-B54 | 新增 | 0.972x | standalone (零JSC) |
| `src/sema/check/aot/program_symbols.cp` | `src/sema/check/aot/program_symbols.rs` | 1.5.0-B54 | 新增 | 1.155x | standalone (零JSC) |
| `src/sema/standalone/lib.cp` | `src/sema/standalone/lib.rs` | 1.5.0-B54 | 新增 | 0.938x | standalone (零JSC) |
| `src/sema/ecmascript.cp` | `src/sema/ecmascript.rs` | 1.5.0-B54 | 新增 | 1.131x | standalone (零JSC) |
| `src/sema/program/aliases_in_progress.cp` | `src/sema/program/aliases_in_progress.rs` | 1.5.0-B54 | 新增 | 1.083x | standalone (零JSC) |
| `src/sema/parser/lexer/runtime_text.cp` | `src/sema/parser/lexer/runtime_text.rs` | 1.5.0-B54 | 新增 | 1.185x | standalone (零JSC) |
| `src/sema/check/aot/type_relations.cp` | `src/sema/check/aot/type_relations.rs` | 1.5.0-B54 | 新增 | 1.177x | standalone (零JSC) |
| `src/sema/parser/pragmas/code_pragmas.cp` | `src/sema/parser/pragmas/code_pragmas.rs` | 1.5.0-B54 | 新增 | 1.173x | standalone (零JSC) |
| `src/sema/driver/compile/roles.cp` | `src/sema/driver/compile/roles.rs` | 1.5.0-B54 | 新增 | 1.169x | standalone (零JSC) |
| `src/sema/standalone/visit_node.cp` | `src/sema/standalone/visit_node.rs` | 1.5.0-B54 | 新增 | 1.117x | standalone (零JSC) |
| `src/sema/check/aot/super_calls.cp` | `src/sema/check/aot/super_calls.rs` | 1.5.0-B55 | 新增 | 1.135x | standalone (零JSC) |
| `src/sema/check/aot/declared_signatures.cp` | `src/sema/check/aot/declared_signatures.rs` | 1.5.0-B55 | 新增 | 1.159x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/objects.cp` | `src/sema/check/aot/type_shape/objects.rs` | 1.5.0-B55 | 新增 | 1.102x | standalone (零JSC) |
| `src/sema/bind/runtime/implicit_references.cp` | `src/sema/bind/runtime/implicit_references.rs` | 1.5.0-B55 | 新增 | 1.190x | standalone (零JSC) |
| `src/sema/lib.cp` | `src/sema/lib.rs` | 1.5.0-B55 | 新增 | 1.028x | standalone (零JSC) |
| `src/sema/module_format/this_of_file.cp` | `src/sema/module_format/this_of_file.rs` | 1.5.0-B55 | 新增 | 1.309x | standalone (零JSC) |
| `src/sema/check/aot/type_shape.cp` | `src/sema/check/aot/type_shape.rs` | 1.5.0-B55 | 新增 | 0.898x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/recursive_conditionals.cp` | `src/sema/check/aot/type_shape/recursive_conditionals.rs` | 1.5.0-B55 | 新增 | 1.189x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/classes.cp` | `src/sema/check/aot/early_errors/classes.rs` | 1.5.0-B55 | 新增 | 1.165x | standalone (零JSC) |
| `src/sema/check/aot/diagnostic_class.cp` | `src/sema/check/aot/diagnostic_class.rs` | 1.5.0-B55 | 新增 | 0.830x | standalone (零JSC) |
| `src/sema/check/aot/diagnostic_effect.cp` | `src/sema/check/aot/diagnostic_effect.rs` | 1.5.0-B56 | 新增 | 0.968x | standalone (零JSC) |
| `src/sema/fold/feature_flags.cp` | `src/sema/fold/feature_flags.rs` | 1.5.0-B56 | 新增 | 1.178x | standalone (零JSC) |
| `src/sema/import_sites/macro_calls.cp` | `src/sema/import_sites/macro_calls.rs` | 1.5.0-B56 | 新增 | 1.177x | standalone (零JSC) |
| `src/sema/check/explain.cp` | `src/sema/check/explain.rs` | 1.5.0-B56 | 新增 | 0.905x | standalone (零JSC) |
| `src/sema/check/errors_implicit.cp` | `src/sema/check/errors_implicit.rs` | 1.5.0-B56 | 新增 | 1.159x | standalone (零JSC) |
| `src/sema/fold/folder_members.cp` | `src/sema/fold/folder_members.rs` | 1.5.0-B56 | 新增 | 1.169x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/intersections.cp` | `src/sema/check/aot/type_shape/intersections.rs` | 1.5.0-B56 | 新增 | 1.199x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/walk.cp` | `src/sema/check/aot/type_shape/walk.rs` | 1.5.0-B56 | 新增 | 1.186x | standalone (零JSC) |
| `src/sema/components.cp` | `src/sema/components.rs` | 1.5.0-B56 | 新增 | 1.342x | standalone (零JSC) |
| `src/sema/program/late_parse.cp` | `src/sema/program/late_parse.rs` | 1.5.0-B56 | 新增 | 1.189x | standalone (零JSC) |
| `src/sema/import_sites/jsx.cp` | `src/sema/import_sites/jsx.rs` | 1.5.0-B57 | 新增 | 1.177x | standalone (零JSC) |
| `src/sema/bind/static_referent.cp` | `src/sema/bind/static_referent.rs` | 1.5.0-B57 | 新增 | 1.155x | standalone (零JSC) |
| `src/sema/program/earlier_outputs.cp` | `src/sema/program/earlier_outputs.rs` | 1.5.0-B57 | 新增 | 1.193x | standalone (零JSC) |
| `src/sema/hir/expr_flags.cp` | `src/sema/hir/expr_flags.rs` | 1.5.0-B57 | 新增 | 1.074x | standalone (零JSC) |
| `src/sema/bind/runtime/duplicate_names.cp` | `src/sema/bind/runtime/duplicate_names.rs` | 1.5.0-B57 | 新增 | 1.137x | standalone (零JSC) |
| `src/sema/check/aot/left_out_bodies.cp` | `src/sema/check/aot/left_out_bodies.rs` | 1.5.0-B57 | 新增 | 1.187x | standalone (零JSC) |
| `src/sema/resolve/code/options.cp` | `src/sema/resolve/code/options.rs` | 1.5.0-B57 | 新增 | 1.085x | standalone (零JSC) |
| `src/sema/check/aot/compiled_file.cp` | `src/sema/check/aot/compiled_file.rs` | 1.5.0-B57 | 新增 | 1.192x | standalone (零JSC) |
| `src/sema/parser/parser/pattern.cp` | `src/sema/parser/parser/pattern.rs` | 1.5.0-B57 | 新增 | 1.047x | standalone (零JSC) |
| `src/sema/program/trim.cp` | `src/sema/program/trim.rs` | 1.5.0-B57 | 新增 | 1.107x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/patterns.cp` | `src/sema/check/aot/early_errors/patterns.rs` | 1.5.0-B58 | 新增 | 1.179x | standalone (零JSC) |
| `src/sema/standalone/main.cp` | `src/sema/standalone/main.rs` | 1.5.0-B58 | 新增 | 1.185x | standalone (零JSC) |
| `src/sema/parser/parser/js_syntax.cp` | `src/sema/parser/parser/js_syntax.rs` | 1.5.0-B58 | 新增 | 1.181x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/error_classes.cp` | `src/sema/check/aot/early_errors/error_classes.rs` | 1.5.0-B58 | 新增 | 1.145x | standalone (零JSC) |
| `src/sema/import_sites/import_uses.cp` | `src/sema/import_sites/import_uses.rs` | 1.5.0-B58 | 新增 | 1.191x | standalone (零JSC) |
| `src/sema/import_sites/touched_exports.cp` | `src/sema/import_sites/touched_exports.rs` | 1.5.0-B58 | 新增 | 1.188x | standalone (零JSC) |
| `src/sema/bind/runtime/block_functions.cp` | `src/sema/bind/runtime/block_functions.rs` | 1.5.0-B58 | 新增 | 1.167x | standalone (零JSC) |
| `src/sema/fold/dead_code.cp` | `src/sema/fold/dead_code.rs` | 1.5.0-B58 | 新增 | 1.181x | standalone (零JSC) |
| `src/sema/fold/data_literals.cp` | `src/sema/fold/data_literals.rs` | 1.5.0-B58 | 新增 | 1.187x | standalone (零JSC) |
| `src/sema/standalone/type_writer.cp` | `src/sema/standalone/type_writer.rs` | 1.5.0-B58 | 新增 | 1.164x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/declarations.cp` | `src/sema/check/aot/early_errors/declarations.rs` | 1.5.0-B59 | 新增 | 1.172x | standalone (零JSC) |
| `src/sema/parser/pragmas.cp` | `src/sema/parser/pragmas.rs` | 1.5.0-B59 | 新增 | 1.050x | standalone (零JSC) |
| `src/sema/hir/trimmable.cp` | `src/sema/hir/trimmable.rs` | 1.5.0-B59 | 新增 | 0.934x | standalone (零JSC) |
| `src/sema/check/aot/dead_code.cp` | `src/sema/check/aot/dead_code.rs` | 1.5.0-B59 | 新增 | 1.197x | standalone (零JSC) |
| `src/sema/check/aot/trust.cp` | `src/sema/check/aot/trust.rs` | 1.5.0-B59 | 新增 | 1.135x | standalone (零JSC) |
| `src/sema/check/services/visited.cp` | `src/sema/check/services/visited.rs` | 1.5.0-B59 | 新增 | 1.173x | standalone (零JSC) |
| `src/sema/bind/runtime/storage.cp` | `src/sema/bind/runtime/storage.rs` | 1.5.0-B59 | 新增 | 1.300x | standalone (零JSC) |
| `src/sema/program/code_order.cp` | `src/sema/program/code_order.rs` | 1.5.0-B59 | 新增 | 1.151x | standalone (零JSC) |
| `src/sema/file_analysis.cp` | `src/sema/file_analysis.rs` | 1.5.0-B59 | 新增 | 1.133x | standalone (零JSC) |
| `src/sema/fold/children.cp` | `src/sema/fold/children.rs` | 1.5.0-B59 | 新增 | 0.982x | standalone (零JSC) |
| `src/sema/program/code_types.cp` | `src/sema/program/code_types.rs` | 1.5.0-B60 | 新增 | 1.049x | standalone (零JSC) |
| `src/sema/check/aot/type_shape/builtin_subtypes.cp` | `src/sema/check/aot/type_shape/builtin_subtypes.rs` | 1.5.0-B60 | 新增 | 1.073x | standalone (零JSC) |
| `src/sema/file_analysis/analyze.cp` | `src/sema/file_analysis/analyze.rs` | 1.5.0-B60 | 新增 | 1.094x | standalone (零JSC) |
| `src/sema/resolve/code.cp` | `src/sema/resolve/code.rs` | 1.5.0-B60 | 新增 | 1.014x | standalone (零JSC) |
| `src/sema/check/creation_order.cp` | `src/sema/check/creation_order.rs` | 1.5.0-B60 | 新增 | 1.190x | standalone (零JSC) |
| `src/sema/parser/parser/ahead.cp` | `src/sema/parser/parser/ahead.rs` | 1.5.0-B60 | 新增 | 1.172x | standalone (零JSC) |
| `src/sema/parser/parser/runtime_syntax.cp` | `src/sema/parser/parser/runtime_syntax.rs` | 1.5.0-B60 | 新增 | 1.114x | standalone (零JSC) |
| `src/sema/check/aot/type_identity/description.cp` | `src/sema/check/aot/type_identity/description.rs` | 1.5.0-B60 | 新增 | 1.017x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/typescript_syntax.cp` | `src/sema/check/aot/early_errors/typescript_syntax.rs` | 1.5.0-B60 | 新增 | 1.189x | standalone (零JSC) |
| `src/sema/fold/run_order.cp` | `src/sema/fold/run_order.rs` | 1.5.0-B60 | 新增 | 1.156x | standalone (零JSC) |
| `src/sema/check/aot/query_writer/notation.cp` | `src/sema/check/aot/query_writer/notation.rs` | 1.5.0-B61 | 新增 | 1.153x | standalone (零JSC) |
| `src/sema/driver/incremental/inputs.cp` | `src/sema/driver/incremental/inputs.rs` | 1.5.0-B61 | 新增 | 1.152x | standalone (零JSC) |
| `src/sema/fold/define_trie.cp` | `src/sema/fold/define_trie.rs` | 1.5.0-B61 | 新增 | 1.122x | standalone (零JSC) |
| `src/sema/import_sites.cp` | `src/sema/import_sites.rs` | 1.5.0-B61 | 新增 | 0.973x | standalone (零JSC) |
| `src/sema/program/code_graph.cp` | `src/sema/program/code_graph.rs` | 1.5.0-B61 | 新增 | 0.943x | standalone (零JSC) |
| `src/sema/fold/folder_calls.cp` | `src/sema/fold/folder_calls.rs` | 1.5.0-B61 | 新增 | 1.123x | standalone (零JSC) |
| `src/sema/check/aot/constructor_functions.cp` | `src/sema/check/aot/constructor_functions.rs` | 1.5.0-B61 | 新增 | 1.193x | standalone (零JSC) |
| `src/sema/check/aot/kept_answers.cp` | `src/sema/check/aot/kept_answers.rs` | 1.5.0-B61 | 新增 | 1.070x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/statements.cp` | `src/sema/check/aot/early_errors/statements.rs` | 1.5.0-B61 | 新增 | 0.989x | standalone (零JSC) |
| `src/sema/program/ambient_patterns.cp` | `src/sema/program/ambient_patterns.rs` | 1.5.0-B61 | 新增 | 1.155x | standalone (零JSC) |
| `src/sema/bind/runtime/declaration_kinds.cp` | `src/sema/bind/runtime/declaration_kinds.rs` | 1.5.0-B62 | 新增 | 1.119x | standalone (零JSC) |
| `src/sema/fold/folder_enums.cp` | `src/sema/fold/folder_enums.rs` | 1.5.0-B62 | 新增 | 1.065x | standalone (零JSC) |
| `src/sema/bind/static_referent/stored_by_calls.cp` | `src/sema/bind/static_referent/stored_by_calls.rs` | 1.5.0-B62 | 新增 | 1.050x | standalone (零JSC) |
| `src/sema/driver/compile.cp` | `src/sema/driver/compile.rs` | 1.5.0-B62 | 新增 | 1.084x | standalone (零JSC) |
| `src/sema/import_sites/parameters.cp` | `src/sema/import_sites/parameters.rs` | 1.5.0-B62 | 新增 | 1.086x | standalone (零JSC) |
| `src/sema/import_sites/statements.cp` | `src/sema/import_sites/statements.rs` | 1.5.0-B62 | 新增 | 1.171x | standalone (零JSC) |
| `src/sema/check/aot/enum_constants.cp` | `src/sema/check/aot/enum_constants.rs` | 1.5.0-B62 | 新增 | 1.169x | standalone (零JSC) |
| `src/sema/baselines/content_mappers.cp` | `src/sema/baselines/content_mappers.rs` | 1.5.0-B62 | 新增 | 1.179x | standalone (零JSC) |
| `src/sema/driver/compile/check.cp` | `src/sema/driver/compile/check.rs` | 1.5.0-B62 | 新增 | 1.193x | standalone (零JSC) |
| `src/sema/program/code_finish.cp` | `src/sema/program/code_finish.rs` | 1.5.0-B62 | 新增 | 1.138x | standalone (零JSC) |
| `src/sema/bind/runtime.cp` | `src/sema/bind/runtime.rs` | 1.5.0-B63 | 新增 | 1.018x | standalone (零JSC) |
| `src/sema/module_format/decide.cp` | `src/sema/module_format/decide.rs` | 1.5.0-B63 | 新增 | 1.194x | standalone (零JSC) |
| `src/sema/parser/parser/skipped_blocks.cp` | `src/sema/parser/parser/skipped_blocks.rs` | 1.5.0-B63 | 新增 | 1.092x | standalone (零JSC) |
| `src/sema/bind/runtime/lookup.cp` | `src/sema/bind/runtime/lookup.rs` | 1.5.0-B63 | 新增 | 1.181x | standalone (零JSC) |
| `src/sema/check/aot/early_errors/expressions.cp` | `src/sema/check/aot/early_errors/expressions.rs` | 1.5.0-B63 | 新增 | 1.176x | standalone (零JSC) |
| `src/sema/bind/runtime/stability.cp` | `src/sema/bind/runtime/stability.rs` | 1.5.0-B63 | 新增 | 1.180x | standalone (零JSC) |
| `src/sema/program/projects.cp` | `src/sema/program/projects.rs` | 1.5.0-B63 | 新增 | 1.183x | standalone (零JSC) |
| `src/sema/hir/runtime_syntax.cp` | `src/sema/hir/runtime_syntax.rs` | 1.5.0-B63 | 新增 | 1.188x | standalone (零JSC) |
| `src/sema/bind/runtime/stores.cp` | `src/sema/bind/runtime/stores.rs` | 1.5.0-B63 | 新增 | 1.457x | standalone (零JSC) |
| `src/sema/bind/runtime/direct_evals.cp` | `src/sema/bind/runtime/direct_evals.rs` | 1.5.0-B63 | 新增 | 1.310x | standalone (零JSC) |
| `src/sema/config/build_options.cp` | `src/sema/config/build_options.rs` | 1.5.0-B64 | 新增 | 1.265x | standalone (零JSC) |
| `src/sema/program/code_barrels/object_reads.cp` | `src/sema/program/code_barrels/object_reads.rs` | 1.5.0-B64 | 新增 | 1.200x | standalone (零JSC) |
| `src/sema/driver/incremental/affected.cp` | `src/sema/driver/incremental/affected.rs` | 1.5.0-B64 | 新增 | 1.419x | standalone (零JSC) |
| `src/sema/fold/removed_by_bun_run.cp` | `src/sema/fold/removed_by_bun_run.rs` | 1.5.0-B64 | 新增 | 1.260x | standalone (零JSC) |
| `src/sema/check/aot/call_target.cp` | `src/sema/check/aot/call_target.rs` | 1.5.0-B64 | 新增 | 1.168x | standalone (零JSC) |
| `src/sema/program/code_load.cp` | `src/sema/program/code_load.rs` | 1.5.0-B64 | 新增 | 1.177x | standalone (零JSC) |
| `src/sema/check/aot/answers.cp` | `src/sema/check/aot/answers.rs` | 1.5.0-B64 | 新增 | 1.077x | standalone (零JSC) |
| `src/sema/bind/runtime/declarations.cp` | `src/sema/bind/runtime/declarations.rs` | 1.5.0-B64 | 新增 | 1.193x | standalone (零JSC) |
| `src/sema/fold/folder_operators.cp` | `src/sema/fold/folder_operators.rs` | 1.5.0-B64 | 新增 | 1.191x | standalone (零JSC) |
| `src/sema/check/aot/builtin_types/resolve.cp` | `src/sema/check/aot/builtin_types/resolve.rs` | 1.5.0-B64 | 新增 | 1.196x | standalone (零JSC) |
| `src/sema/hir_from_data/builder.cp` | `src/sema/hir_from_data/builder.rs` | 1.5.0-B65 | 新增 | 1.119x | standalone (零JSC) |
| `src/sema/driver/incremental/state.cp` | `src/sema/driver/incremental/state.rs` | 1.5.0-B65 | 新增 | 1.126x | standalone (零JSC) |
| `src/sema/fold/folder_fields.cp` | `src/sema/fold/folder_fields.rs` | 1.5.0-B65 | 新增 | 1.097x | standalone (零JSC) |
| `src/sema/bind/decorator_metadata.cp` | `src/sema/bind/decorator_metadata.rs` | 1.5.0-B65 | 新增 | 0.875x | standalone (零JSC) |
| `src/sema/check/class_members_by_name.cp` | `src/sema/check/class_members_by_name.rs` | 1.5.0-B65 | 新增 | 1.058x | standalone (零JSC) |
| `src/sema/fold/folder.cp` | `src/sema/fold/folder.rs` | 1.5.0-B65 | 新增 | 1.022x | standalone (零JSC) |
| `src/sema/standalone/native_libraries.cp` | `src/sema/standalone/native_libraries.rs` | 1.5.0-B65 | 新增 | 1.072x | standalone (零JSC) |
| `src/sema/bind/runtime/references.cp` | `src/sema/bind/runtime/references.rs` | 1.5.0-B65 | 新增 | 1.194x | standalone (零JSC) |
| `src/sema/check/aot/type_identity/walk.cp` | `src/sema/check/aot/type_identity/walk.rs` | 1.5.0-B65 | 新增 | 1.138x | standalone (零JSC) |
| `src/sema/resolve/code_host.cp` | `src/sema/resolve/code_host.rs` | 1.5.0-B65 | 新增 | 1.132x | standalone (零JSC) |
| `src/sema/bind/runtime/merged_declarations.cp` | `src/sema/bind/runtime/merged_declarations.rs` | 1.5.0-B66 | 新增 | 1.179x | standalone (零JSC) |
| `src/sema/fold/evaluate.cp` | `src/sema/fold/evaluate.rs` | 1.5.0-B66 | 新增 | 1.144x | standalone (零JSC) |
| `src/sema/check/aot/object_members.cp` | `src/sema/check/aot/object_members.rs` | 1.5.0-B66 | 新增 | 1.198x | standalone (零JSC) |
| `src/sema/fold.cp` | `src/sema/fold.rs` | 1.5.0-B66 | 新增 | 0.831x | standalone (零JSC) |
| `src/sema/resolve/code/config.cp` | `src/sema/resolve/code/config.rs` | 1.5.0-B66 | 新增 | 1.146x | standalone (零JSC) |
| `src/sema/import_sites/named_paths.cp` | `src/sema/import_sites/named_paths.rs` | 1.5.0-B66 | 新增 | 1.097x | standalone (零JSC) |
| `src/sema/program/retire.cp` | `src/sema/program/retire.rs` | 1.5.0-B66 | 新增 | 1.057x | standalone (零JSC) |
| `src/sema/check/aot/member_types.cp` | `src/sema/check/aot/member_types.rs` | 1.5.0-B66 | 新增 | 0.913x | standalone (零JSC) |
| `src/sema/fold/folder_names.cp` | `src/sema/fold/folder_names.rs` | 1.5.0-B66 | 新增 | 1.185x | standalone (零JSC) |
| `src/sema/check/flow/dominators.cp` | `src/sema/check/flow/dominators.rs` | 1.5.0-B66 | 新增 | 1.014x | standalone (零JSC) |
| `src/sema/program/code_barrels.cp` | `src/sema/program/code_barrels.rs` | 1.5.0-B67 | 新增 | 1.191x | standalone (零JSC) |
| `src/sema/driver/compile/threads.cp` | `src/sema/driver/compile/threads.rs` | 1.5.0-B67 | 新增 | 1.039x | standalone (零JSC) |
| `src/sema/program/code_file.cp` | `src/sema/program/code_file.rs` | 1.5.0-B67 | 新增 | 1.168x | standalone (零JSC) |
| `src/sema/check/aot/query_writer.cp` | `src/sema/check/aot/query_writer.rs` | 1.5.0-B67 | 新增 | 1.016x | standalone (零JSC) |
| `src/sema/fold/known_to_bun_run.cp` | `src/sema/fold/known_to_bun_run.rs` | 1.5.0-B67 | 新增 | 1.182x | standalone (零JSC) |
| `src/sema/fold/known_sets.cp` | `src/sema/fold/known_sets.rs` | 1.5.0-B67 | 新增 | 1.120x | standalone (零JSC) |
| `src/sema/driver/compile/load.cp` | `src/sema/driver/compile/load.rs` | 1.5.0-B67 | 新增 | 1.155x | standalone (零JSC) |
| `src/sema/driver/incremental.cp` | `src/sema/driver/incremental.rs` | 1.5.0-B67 | 新增 | 1.074x | standalone (零JSC) |
| `src/sema/driver/compile/effects.cp` | `src/sema/driver/compile/effects.rs` | 1.5.0-B67 | 新增 | 1.183x | standalone (零JSC) |
| `src/sema/resolve/code/memory_host.cp` | `src/sema/resolve/code/memory_host.rs` | 1.5.0-B67 | 新增 | 1.164x | standalone (零JSC) |
| `src/sema/program/code_walk/imported_constants.cp` | `src/sema/program/code_walk/imported_constants.rs` | 1.5.0-B68 | 新增 | 1.179x | standalone (零JSC) |
| `src/sema/check/aot/class_shape.cp` | `src/sema/check/aot/class_shape.rs` | 1.5.0-B68 | 新增 | 1.140x | standalone (零JSC) |
| `src/sema/bind/runtime/queries.cp` | `src/sema/bind/runtime/queries.rs` | 1.5.0-B68 | 新增 | 1.046x | standalone (零JSC) |
| `src/sema/resolve/code/computed.cp` | `src/sema/resolve/code/computed.rs` | 1.5.0-B68 | 新增 | 1.175x | standalone (零JSC) |
| `src/sema/hir/stretch.cp` | `src/sema/hir/stretch.rs` | 1.5.0-B68 | 新增 | 0.965x | standalone (零JSC) |
| `src/sema/check/aot/written_type.cp` | `src/sema/check/aot/written_type.rs` | 1.5.0-B68 | 新增 | 1.071x | standalone (零JSC) |
| `src/sema/erasure/type_ranges.cp` | `src/sema/erasure/type_ranges.rs` | 1.5.0-B68 | 新增 | 1.070x | standalone (零JSC) |
| `src/sema/check/errors_declaration_emit/publish.cp` | `src/sema/check/errors_declaration_emit/publish.rs` | 1.5.0-B68 | 新增 | 1.192x | standalone (零JSC) |
| `src/sema/resolve/code/search.cp` | `src/sema/resolve/code/search.rs` | 1.5.0-B68 | 新增 | 1.123x | standalone (零JSC) |
| `src/sema/program/code_test_host.cp` | `src/sema/program/code_test_host.rs` | 1.5.0-B68 | 新增 | 1.144x | standalone (零JSC) |
| `src/sema/check/aot/constructor_function_parents.cp` | `src/sema/check/aot/constructor_function_parents.rs` | 1.5.0-B69 | 新增 | 1.170x | standalone (零JSC) |
| `src/sema/driver/declaration_imports.cp` | `src/sema/driver/declaration_imports.rs` | 1.5.0-B69 | 新增 | 1.185x | standalone (零JSC) |
| `src/sema/standalone/questions.cp` | `src/sema/standalone/questions.rs` | 1.5.0-B69 | 新增 | 0.981x | standalone (零JSC) |
| `src/sema/program/code_walk/only_imported.cp` | `src/sema/program/code_walk/only_imported.rs` | 1.5.0-B69 | 新增 | 1.116x | standalone (零JSC) |
| `src/sema/fold/string_affixes.cp` | `src/sema/fold/string_affixes.rs` | 1.5.0-B69 | 新增 | 1.192x | standalone (零JSC) |
| `src/sema/check/aot/prototype_links.cp` | `src/sema/check/aot/prototype_links.rs` | 1.5.0-B69 | 新增 | 0.985x | standalone (零JSC) |
| `src/sema/program/surface.cp` | `src/sema/program/surface.rs` | 1.5.0-B69 | 新增 | 1.047x | standalone (零JSC) |
| `src/sema/program/code_imports.cp` | `src/sema/program/code_imports.rs` | 1.5.0-B69 | 新增 | 1.137x | standalone (零JSC) |
| `src/sema/resolve/code/manifest.cp` | `src/sema/resolve/code/manifest.rs` | 1.5.0-B69 | 新增 | 1.007x | standalone (零JSC) |
| `src/sema/import_sites/changed_files.cp` | `src/sema/import_sites/changed_files.rs` | 1.5.0-B69 | 新增 | 1.134x | standalone (零JSC) |
| `src/sema/check/aot/constructor_evidence.cp` | `src/sema/check/aot/constructor_evidence.rs` | 1.5.0-B70 | 新增 | 1.148x | standalone (零JSC) |
| `src/sema/bind/static_referent/walk.cp` | `src/sema/bind/static_referent/walk.rs` | 1.5.0-B70 | 新增 | 1.171x | standalone (零JSC) |
| `src/sema/check/aot/class_stores.cp` | `src/sema/check/aot/class_stores.rs` | 1.5.0-B70 | 新增 | 1.110x | standalone (零JSC) |
| `src/sema/import_sites/made_requires.cp` | `src/sema/import_sites/made_requires.rs` | 1.5.0-B70 | 新增 | 1.170x | standalone (零JSC) |
| `src/sema/check/aot/queries.cp` | `src/sema/check/aot/queries.rs` | 1.5.0-B70 | 新增 | 1.152x | standalone (零JSC) |
| `src/sema/import_sites/call_sites.cp` | `src/sema/import_sites/call_sites.rs` | 1.5.0-B70 | 新增 | 1.193x | standalone (零JSC) |
| `src/sema/content_mapper.cp` | `src/sema/content_mapper.rs` | 1.5.0-B70 | 新增 | 1.087x | standalone (零JSC) |
| `src/sema/program/code_walk.cp` | `src/sema/program/code_walk.rs` | 1.5.0-B70 | 新增 | 1.153x | standalone (零JSC) |
| `src/sema/import_sites/alternatives/execution.cp` | `src/sema/import_sites/alternatives/execution.rs` | 1.5.0-B70 | 新增 | 1.171x | standalone (零JSC) |
| `src/sourcemap/url.cp` | `src/sourcemap/url.rs` | 1.5.0-B70 | 新增 | 1.180x | standalone (零JSC) |
| `src/hash/fx.cp` | `src/hash/fx.rs` | 1.5.0-B71 | 新增 | 1.000x | standalone (零JSC) |
| `src/sql/mysql/protocol/PacketReader.cp` | `src/sql/mysql/protocol/PacketReader.rs` | 1.5.0-B71 | 新增 | 1.175x | standalone (零JSC) |
| `src/errno/uv.cp` | `src/errno/uv.rs` | 1.5.0-B71 | 新增 | 0.936x | standalone (零JSC) |
| `src/url/form_urlencoded.cp` | `src/url/form_urlencoded.rs` | 1.5.0-B71 | 新增 | 1.174x | standalone (零JSC) |
| `src/url/uri_component.cp` | `src/url/uri_component.rs` | 1.5.0-B71 | 新增 | 1.153x | standalone (零JSC) |
| `src/sourcemap/InputSourceMap.cp` | `src/sourcemap/InputSourceMap.rs` | 1.5.0-B71 | 新增 | 1.194x | standalone (零JSC) |
| `src/node_path/tidy.cp` | `src/node_path/tidy.rs` | 1.5.0-B71 | 新增 | 0.862x | standalone (零JSC) |
| `src/lint/js_plugin/types.cp` | `src/lint/js_plugin/types.rs` | 1.5.0-B71 | 新增 | 1.183x | standalone (零JSC) |
| `src/lint/utils/words.cp` | `src/lint/utils/words.rs` | 1.5.0-B71 | 新增 | 1.133x | standalone (零JSC) |
| `src/icu_data/lib.cp` | `src/icu_data/lib.rs` | 1.5.0-B71 | 新增 | 1.150x | standalone (零JSC) |
| `src/test_schedule/lib.cp` | `src/test_schedule/lib.rs` | 1.5.0-B72 | 新增 | 1.133x | standalone (零JSC) |
| `src/lint/driver/walk.cp` | `src/lint/driver/walk.rs` | 1.5.0-B72 | 新增 | 1.202x | standalone (零JSC) |
| `src/react_compiler/observer.cp` | `src/react_compiler/observer.rs` | 1.5.0-B72 | 新增 | 1.122x | standalone (零JSC) |
| `src/pod/lib.cp` | `src/pod/lib.rs` | 1.5.0-B72 | 新增 | 0.882x | standalone (零JSC) |
| `src/trim/removable_features/lib.cp` | `src/trim/removable_features/lib.rs` | 1.5.0-B72 | 新增 | 0.944x | standalone (零JSC) |
| `src/hpack/lib.cp` | `src/hpack/lib.rs` | 1.5.0-B72 | 新增 | 1.099x | standalone (零JSC) |
| `src/jsc/webcore.cp` | `src/jsc/webcore.rs` | 1.5.0-B72 | 新增 | 1.009x | bun-only (紧耦合JSC/VM) |
| `src/install/windows-shim/command_line.cp` | `src/install/windows-shim/command_line.rs` | 1.5.0-B72 | 新增 | 0.840x | standalone (零JSC) |
| `src/histogram/lib.cp` | `src/histogram/lib.rs` | 1.5.0-B72 | 新增 | 1.136x | standalone (零JSC) |
| `src/options_types/aot_options.cp` | `src/options_types/aot_options.rs` | 1.5.0-B72 | 新增 | 1.028x | standalone (零JSC) |
| `src/s3_signing/upload.cp` | `src/s3_signing/upload.rs` | 1.5.0-B73 | 新增 | 1.158x | standalone (零JSC) |
| `src/builtin_sources/lib.cp` | `src/builtin_sources/lib.rs` | 1.5.0-B73 | 新增 | 1.136x | decouple (去Bun桥接后可进生态) |
| `src/text_diff/bits.cp` | `src/text_diff/bits.rs` | 1.5.0-B73 | 新增 | 1.027x | standalone (零JSC) |
| `src/bundler/aot/css_modules.cp` | `src/bundler/aot/css_modules.rs` | 1.5.0-B73 | 新增 | 1.048x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/components.cp` | `src/bundler/aot/components.rs` | 1.5.0-B73 | 新增 | 1.018x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/database_log.cp` | `src/bundler/aot/database_log.rs` | 1.5.0-B73 | 新增 | 1.116x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/testing.cp` | `src/bundler/aot/testing.rs` | 1.5.0-B73 | 新增 | 1.033x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/native_plugins.cp` | `src/bundler/aot/native_plugins.rs` | 1.5.0-B73 | 新增 | 1.036x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/paths.cp` | `src/bundler/aot/paths.rs` | 1.5.0-B73 | 新增 | 0.979x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/mod.cp` | `src/bundler/aot/mod.rs` | 1.5.0-B73 | 新增 | 0.975x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/output.cp` | `src/bundler/aot/output.rs` | 1.5.0-B74 | 新增 | 0.972x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/metafile.cp` | `src/bundler/aot/metafile.rs` | 1.5.0-B74 | 新增 | 1.066x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/defines.cp` | `src/bundler/aot/defines.rs` | 1.5.0-B74 | 新增 | 1.118x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/page_bundles.cp` | `src/bundler/aot/page_bundles.rs` | 1.5.0-B74 | 新增 | 0.938x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/data_values.cp` | `src/bundler/aot/data_values.rs` | 1.5.0-B74 | 新增 | 1.188x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/data_loaders.cp` | `src/bundler/aot/data_loaders.rs` | 1.5.0-B74 | 新增 | 0.812x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/options.cp` | `src/bundler/aot/options.rs` | 1.5.0-B74 | 新增 | 1.198x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/assets.cp` | `src/bundler/aot/assets.rs` | 1.5.0-B74 | 新增 | 0.898x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/plugins.cp` | `src/bundler/aot/plugins.rs` | 1.5.0-B74 | 新增 | 0.832x | decouple (去Bun桥接后可进生态) |
| `src/bundler/aot/services.cp` | `src/bundler/aot/services.rs` | 1.5.0-B74 | 新增 | 1.176x | decouple (去Bun桥接后可进生态) |
| `src/executable/lib.cp` | `src/executable/lib.rs` | 1.5.0-B75 | 新增 | 1.000x | standalone (零JSC) |
| `src/css_jsc/generated_bindgen.cp` | `src/css_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/http_jsc/generated_bindgen.cp` | `src/http_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/install_jsc/generated_bindgen.cp` | `src/install_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/js_parser_jsc/generated_bindgen.cp` | `src/js_parser_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/patch_jsc/generated_bindgen.cp` | `src/patch_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/sourcemap_jsc/generated_bindgen.cp` | `src/sourcemap_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/sys_jsc/generated_bindgen.cp` | `src/sys_jsc/generated_bindgen.rs` | 1.5.0-B75 | 新增 | 1.000x | bun-only (紧耦合JSC/VM) |
| `src/websocket/lib.cp` | `src/websocket/lib.rs` | 1.5.0-B75 | 新增 | 0.889x | standalone (零JSC) |
| `src/icu_macros/lib.cp` | `src/icu_macros/lib.rs` | 1.5.0-B75 | 新增 | 1.167x | standalone (零JSC) |
| `src/sort/lib.cp` | `src/sort/lib.rs` | 1.5.0-B76 | 新增 | 1.000x | standalone (零JSC) |
| `src/http1/lib.cp` | `src/http1/lib.rs` | 1.5.0-B76 | 新增 | 0.739x | standalone (零JSC) |
| `src/trim/lib.cp` | `src/trim/lib.rs` | 1.5.0-B76 | 新增 | 1.061x | standalone (零JSC) |
| `src/cron/lib.cp` | `src/cron/lib.rs` | 1.5.0-B76 | 新增 | 1.133x | standalone (零JSC) |
| `src/global_allocator/lib.cp` | `src/global_allocator/lib.rs` | 1.5.0-B76 | 新增 | 1.064x | standalone (零JSC) |
| `src/jsc/webcore/structured_clone/serializer.cp` | `src/jsc/webcore/structured_clone/serializer.rs` | 1.5.0-B76 | 新增 | 1.342x | bun-only (紧耦合JSC/VM) |
| `src/resolver/compiled_program.cp` | `src/resolver/compiled_program.rs` | 1.5.0-B76 | 新增 | 1.144x | decouple (去Bun桥接后可进生态) |
| `src/standalone_graph/compiled_program.cp` | `src/standalone_graph/compiled_program.rs` | 1.5.0-B76 | 新增 | 1.147x | decouple (去Bun桥接后可进生态) |
| `src/sema/driver/typed_files.cp` | `src/sema/driver/typed_files.rs` | 1.5.0-B76 | 新增 | 1.924x | standalone (零JSC) |
| `src/sema/check/aot/inferred_from_use.cp` | `src/sema/check/aot/inferred_from_use.rs` | 1.5.0-B76 | 新增 | 1.128x | standalone (零JSC) |
| `src/sema/import_sites/alternatives.cp` | `src/sema/import_sites/alternatives.rs` | 1.5.0-B76 | 新增 | 0.909x | standalone (零JSC) |
| `src/bun_alloc/MimallocArena.cp` | `src/bun_alloc/MimallocArena.rs` | 1.5.0-B77 | 修改 | 0.687x | decouple (去Bun桥接后可进生态) |
| `src/bun_alloc/basic.cp` | `src/bun_alloc/basic.rs` | 1.5.0-B77 | 修改 | 6.731x | standalone (零JSC) |
| `src/bun_alloc/heap_breakdown.cp` | `src/bun_alloc/heap_breakdown.rs` | 1.5.0-B77 | 修改 | 49.667x | standalone (零JSC) |
| `src/bun_core/Global.cp` | `src/bun_core/Global.rs` | 1.5.0-B77 | 修改 | 0.444x | decouple (去Bun桥接后可进生态) |
| `src/bun_core/Progress.cp` | `src/bun_core/Progress.rs` | 1.5.0-B77 | 修改 | 0.984x | standalone (零JSC) |
| `src/bun_core/env.cp` | `src/bun_core/env.rs` | 1.5.0-B77 | 修改 | 0.922x | standalone (零JSC) |
| `src/bun_core/env_var.cp` | `src/bun_core/env_var.rs` | 1.5.0-B77 | 修改 | 0.653x | standalone (零JSC) |
| `src/bun_core/feature_flags.cp` | `src/bun_core/feature_flags.rs` | 1.5.0-B77 | 修改 | 1.312x | standalone (零JSC) |
| `src/bun_core/ip_address.cp` | `src/bun_core/ip_address.rs` | 1.5.0-B77 | 修改 | 1.110x | standalone (零JSC) |
| `src/bun_core/result.cp` | `src/bun_core/result.rs` | 1.5.0-B77 | 修改 | 0.937x | standalone (零JSC) |
| `src/bun_core/tty.cp` | `src/bun_core/tty.rs` | 1.5.0-B78 | 修改 | 0.706x | standalone (零JSC) |
| `src/collections/StaticHashMap.cp` | `src/collections/StaticHashMap.rs` | 1.5.0-B78 | 修改 | 1.518x | standalone (零JSC) |
| `src/collections/bit_set.cp` | `src/collections/bit_set.rs` | 1.5.0-B78 | 修改 | 1.834x | standalone (零JSC) |
| `src/collections/hive_array.cp` | `src/collections/hive_array.rs` | 1.5.0-B78 | 修改 | 0.416x | standalone (零JSC) |
| `src/collections/index_sort.cp` | `src/collections/index_sort.rs` | 1.5.0-B78 | 修改 | 2.836x | standalone (零JSC) |
| `src/collections/linear_fifo.cp` | `src/collections/linear_fifo.rs` | 1.5.0-B78 | 修改 | 0.532x | standalone (零JSC) |
| `src/errno/darwin_errno.cp` | `src/errno/darwin_errno.rs` | 1.5.0-B78 | 修改 | 1.354x | standalone (零JSC) |
| `src/errno/freebsd_errno.cp` | `src/errno/freebsd_errno.rs` | 1.5.0-B78 | 修改 | 1.335x | standalone (零JSC) |
| `src/collections/multi_array_list.cp` | `src/collections/multi_array_list.rs` | 1.5.0-B78 | 修改 | 0.612x | standalone (零JSC) |
| `src/collections/pool.cp` | `src/collections/pool.rs` | 1.5.0-B78 | 修改 | 0.483x | standalone (零JSC) |
| `src/http_types/ETag.cp` | `src/http_types/ETag.rs` | 1.5.0-B79 | 修改 | 0.224x | standalone (零JSC) |
| `src/http_types/Method.cp` | `src/http_types/Method.rs` | 1.5.0-B79 | 修改 | 0.551x | standalone (零JSC) |
| `src/http_types/MimeType.cp` | `src/http_types/MimeType.rs` | 1.5.0-B79 | 修改 | 1.057x | standalone (零JSC) |
| `src/http_types/URLPath.cp` | `src/http_types/URLPath.rs` | 1.5.0-B79 | 修改 | 1.851x | standalone (零JSC) |
| `src/io/MaxBuf.cp` | `src/io/MaxBuf.rs` | 1.5.0-B79 | 修改 | 1.881x | standalone (零JSC) |
| `src/io/heap.cp` | `src/io/heap.rs` | 1.5.0-B79 | 修改 | 0.777x | standalone (零JSC) |
| `src/io/openForWriting.cp` | `src/io/openForWriting.rs` | 1.5.0-B79 | 修改 | 0.988x | standalone (零JSC) |
| `src/io/pipes.cp` | `src/io/pipes.rs` | 1.5.0-B79 | 修改 | 1.081x | standalone (零JSC) |
| `src/errno/windows_errno.cp` | `src/errno/windows_errno.rs` | 1.5.0-B79 | 修改 | 2.317x | standalone (零JSC) |
| `src/dotenv/env_loader.cp` | `src/dotenv/env_loader.rs` | 1.5.0-B79 | 修改 | 1.043x | standalone (零JSC) |
| `src/io/PipeReader.cp` | `src/io/PipeReader.rs` | 1.5.0-B80 | 修改 | 1.202x | decouple (去Bun桥接后可进生态) |
| `src/io/PipeWriter.cp` | `src/io/PipeWriter.rs` | 1.5.0-B80 | 修改 | 1.008x | decouple (去Bun桥接后可进生态) |
| `src/glob/GlobWalker.cp` | `src/glob/GlobWalker.rs` | 1.5.0-B80 | 修改 | 0.919x | standalone (零JSC) |
| `src/glob/matcher.cp` | `src/glob/matcher.rs` | 1.5.0-B80 | 修改 | 0.093x | standalone (零JSC) |
| `src/paths/EnvPath.cp` | `src/paths/EnvPath.rs` | 1.5.0-B80 | 修改 | 4.022x | standalone (零JSC) |
| `src/paths/Path.cp` | `src/paths/Path.rs` | 1.5.0-B80 | 修改 | 2.369x | standalone (零JSC) |
| `src/paths/path_buffer_pool.cp` | `src/paths/path_buffer_pool.rs` | 1.5.0-B80 | 修改 | 0.444x | standalone (零JSC) |
| `src/ptr/parent_ref.cp` | `src/ptr/parent_ref.rs` | 1.5.0-B80 | 修改 | 1.067x | standalone (零JSC) |
| `src/ptr/ref_count.cp` | `src/ptr/ref_count.rs` | 1.5.0-B80 | 修改 | 0.627x | standalone (零JSC) |
| `src/ptr/tagged_pointer.cp` | `src/ptr/tagged_pointer.rs` | 1.5.0-B80 | 修改 | 1.833x | standalone (零JSC) |
| `src/ptr/weak_ptr.cp` | `src/ptr/weak_ptr.rs` | 1.5.0-B81 | 修改 | 0.373x | standalone (零JSC) |
| `src/sourcemap/Chunk.cp` | `src/sourcemap/Chunk.rs` | 1.5.0-B81 | 修改 | 0.536x | standalone (零JSC) |
| `src/sourcemap/InternalSourceMap.cp` | `src/sourcemap/InternalSourceMap.rs` | 1.5.0-B81 | 修改 | 1.014x | standalone (零JSC) |
| `src/sourcemap/LineOffsetTable.cp` | `src/sourcemap/LineOffsetTable.rs` | 1.5.0-B81 | 修改 | 0.835x | standalone (零JSC) |
| `src/sourcemap/Mapping.cp` | `src/sourcemap/Mapping.rs` | 1.5.0-B81 | 修改 | 0.801x | standalone (零JSC) |
| `src/sourcemap/ParsedSourceMap.cp` | `src/sourcemap/ParsedSourceMap.rs` | 1.5.0-B81 | 修改 | 0.707x | standalone (零JSC) |
| `src/s3_signing/credentials.cp` | `src/s3_signing/credentials.rs` | 1.5.0-B81 | 修改 | 0.818x | decouple (去Bun桥接后可进生态) |
| `src/s3_signing/error.cp` | `src/s3_signing/error.rs` | 1.5.0-B81 | 修改 | 0.635x | decouple (去Bun桥接后可进生态) |
| `src/semver/SemverQuery.cp` | `src/semver/SemverQuery.rs` | 1.5.0-B81 | 修改 | 0.910x | standalone (零JSC) |
| `src/semver/Version.cp` | `src/semver/Version.rs` | 1.5.0-B81 | 修改 | 0.787x | standalone (零JSC) |
| `src/sha_hmac/sha.cp` | `src/sha_hmac/sha.rs` | 1.5.0-B82 | 修改 | 0.769x | decouple (去Bun桥接后可进生态) |
| `src/options_types/schema.cp` | `src/options_types/schema.rs` | 1.5.0-B82 | 修改 | 4.796x | decouple (去Bun桥接后可进生态) |
| `src/sys/Error.cp` | `src/sys/Error.rs` | 1.5.0-B82 | 修改 | 0.738x | decouple (去Bun桥接后可进生态) |
| `src/sys/PosixStat.cp` | `src/sys/PosixStat.rs` | 1.5.0-B82 | 修改 | 0.572x | standalone (零JSC) |
| `src/sys/copy_file.cp` | `src/sys/copy_file.rs` | 1.5.0-B82 | 修改 | 0.691x | standalone (零JSC) |
| `src/sys/dir.cp` | `src/sys/dir.rs` | 1.5.0-B82 | 修改 | 0.124x | standalone (零JSC) |
| `src/sys/fd.cp` | `src/sys/fd.rs` | 1.5.0-B82 | 修改 | 3.182x | standalone (零JSC) |
| `src/sys/tmp.cp` | `src/sys/tmp.rs` | 1.5.0-B82 | 修改 | 1.552x | standalone (零JSC) |
| `src/sys/walker_skippable.cp` | `src/sys/walker_skippable.rs` | 1.5.0-B82 | 修改 | 0.924x | standalone (零JSC) |
| `src/sys/windows/env.cp` | `src/sys/windows/env.rs` | 1.5.0-B82 | 修改 | 1.692x | standalone (零JSC) |
| `src/threading/Condition.cp` | `src/threading/Condition.rs` | 1.5.0-B83 | 修改 | 0.335x | standalone (零JSC) |
| `src/threading/Futex.cp` | `src/threading/Futex.rs` | 1.5.0-B83 | 修改 | 0.878x | standalone (零JSC) |
| `src/threading/Mutex.cp` | `src/threading/Mutex.rs` | 1.5.0-B83 | 修改 | 0.525x | standalone (零JSC) |
| `src/threading/ThreadPool.cp` | `src/threading/ThreadPool.rs` | 1.5.0-B83 | 修改 | 0.503x | standalone (零JSC) |
| `src/threading/WaitGroup.cp` | `src/threading/WaitGroup.rs` | 1.5.0-B83 | 修改 | 0.353x | standalone (零JSC) |
| `src/threading/guarded.cp` | `src/threading/guarded.rs` | 1.5.0-B83 | 修改 | 0.401x | standalone (零JSC) |
| `src/threading/unbounded_queue.cp` | `src/threading/unbounded_queue.rs` | 1.5.0-B83 | 修改 | 0.622x | standalone (零JSC) |
| `src/threading/work_pool.cp` | `src/threading/work_pool.rs` | 1.5.0-B83 | 修改 | 0.328x | standalone (零JSC) |
| `src/bun_core/fmt.cp` | `src/bun_core/fmt.rs` | 1.5.0-B83 | 修改 | 0.585x | standalone (零JSC) |
| `src/bun_core/output.cp` | `src/bun_core/output.rs` | 1.5.0-B83 | 修改 | 0.606x | decouple (去Bun桥接后可进生态) |
| `src/bun_core/util.cp` | `src/bun_core/util.rs` | 1.5.0-B83 | 修改 | 0.075x | standalone (零JSC) |
| `src/event_loop/AnyEventLoop.cp` | `src/event_loop/AnyEventLoop.rs` | 1.5.0-B84 | 修改 | 0.381x | decouple (去Bun桥接后可进生态) |
| `src/event_loop/AnyTaskWithExtraContext.cp` | `src/event_loop/AnyTaskWithExtraContext.rs` | 1.5.0-B84 | 修改 | 3.037x | decouple (去Bun桥接后可进生态) |
| `src/event_loop/ConcurrentTask.cp` | `src/event_loop/ConcurrentTask.rs` | 1.5.0-B84 | 修改 | 0.276x | decouple (去Bun桥接后可进生态) |
| `src/event_loop/DeferredTaskQueue.cp` | `src/event_loop/DeferredTaskQueue.rs` | 1.5.0-B84 | 修改 | 0.345x | decouple (去Bun桥接后可进生态) |
| `src/event_loop/EventLoopTimer.cp` | `src/event_loop/EventLoopTimer.rs` | 1.5.0-B84 | 修改 | 0.643x | decouple (去Bun桥接后可进生态) |
| `src/event_loop/MiniEventLoop.cp` | `src/event_loop/MiniEventLoop.rs` | 1.5.0-B84 | 修改 | 1.467x | decouple (去Bun桥接后可进生态) |
| `src/exe_format/macho.cp` | `src/exe_format/macho.rs` | 1.5.0-B84 | 修改 | 0.596x | standalone (零JSC) |
| `src/exe_format/pe.cp` | `src/exe_format/pe.rs` | 1.5.0-B84 | 修改 | 0.841x | standalone (零JSC) |
| `src/watcher/INotifyWatcher.cp` | `src/watcher/INotifyWatcher.rs` | 1.5.0-B84 | 修改 | 1.170x | decouple (去Bun桥接后可进生态) |
| `src/watcher/KEventWatcher.cp` | `src/watcher/KEventWatcher.rs` | 1.5.0-B84 | 修改 | 1.051x | decouple (去Bun桥接后可进生态) |
| `src/watcher/Watcher.cp` | `src/watcher/Watcher.rs` | 1.5.0-B85 | 修改 | 1.016x | decouple (去Bun桥接后可进生态) |
| `src/watcher/WatcherTrace.cp` | `src/watcher/WatcherTrace.rs` | 1.5.0-B85 | 修改 | 0.752x | standalone (零JSC) |
| `src/watcher/WindowsWatcher.cp` | `src/watcher/WindowsWatcher.rs` | 1.5.0-B85 | 修改 | 0.761x | decouple (去Bun桥接后可进生态) |
| `src/md/types.cp` | `src/md/types.rs` | 1.5.0-B85 | 修改 | 0.974x | standalone (零JSC) |
| `src/md/root.cp` | `src/md/root.rs` | 1.5.0-B85 | 修改 | 0.606x | standalone (零JSC) |
| `src/md/containers.cp` | `src/md/containers.rs` | 1.5.0-B85 | 修改 | 0.607x | standalone (零JSC) |
| `src/md/render_blocks.cp` | `src/md/render_blocks.rs` | 1.5.0-B85 | 修改 | 0.778x | standalone (零JSC) |
| `src/md/ref_defs.cp` | `src/md/ref_defs.rs` | 1.5.0-B85 | 修改 | 0.993x | standalone (零JSC) |
| `src/md/helpers.cp` | `src/md/helpers.rs` | 1.5.0-B85 | 修改 | 0.986x | standalone (零JSC) |
| `src/md/html_renderer.cp` | `src/md/html_renderer.rs` | 1.5.0-B85 | 修改 | 1.010x | standalone (零JSC) |
| `src/md/parser.cp` | `src/md/parser.rs` | 1.5.0-B86 | 修改 | 0.695x | standalone (零JSC) |
| `src/md/line_analysis.cp` | `src/md/line_analysis.rs` | 1.5.0-B86 | 修改 | 0.610x | standalone (零JSC) |
| `src/md/links.cp` | `src/md/links.rs` | 1.5.0-B86 | 修改 | 0.570x | standalone (零JSC) |
| `src/md/blocks.cp` | `src/md/blocks.rs` | 1.5.0-B86 | 修改 | 0.770x | standalone (零JSC) |
| `src/md/inlines.cp` | `src/md/inlines.rs` | 1.5.0-B86 | 修改 | 0.493x | standalone (零JSC) |
| `src/md/ansi_renderer.cp` | `src/md/ansi_renderer.rs` | 1.5.0-B86 | 修改 | 0.853x | standalone (零JSC) |
| `src/resolver/data_url.cp` | `src/resolver/data_url.rs` | 1.5.0-B86 | 修改 | 0.788x | standalone (零JSC) |
| `src/resolver/dir_info.cp` | `src/resolver/dir_info.rs` | 1.5.0-B86 | 修改 | 0.260x | decouple (去Bun桥接后可进生态) |
| `src/resolver/fs.cp` | `src/resolver/fs.rs` | 1.5.0-B86 | 修改 | 2.977x | decouple (去Bun桥接后可进生态) |
| `src/resolver/fs/stat_hash.cp` | `src/resolver/fs/stat_hash.rs` | 1.5.0-B86 | 修改 | 0.828x | standalone (零JSC) |
| `src/resolver/node_fallbacks.cp` | `src/resolver/node_fallbacks.rs` | 1.5.0-B87 | 修改 | 0.495x | standalone (零JSC) |
| `src/resolver/package_json.cp` | `src/resolver/package_json.rs` | 1.5.0-B87 | 修改 | 1.060x | decouple (去Bun桥接后可进生态) |
| `src/resolver/tsconfig_json.cp` | `src/resolver/tsconfig_json.rs` | 1.5.0-B87 | 修改 | 0.539x | decouple (去Bun桥接后可进生态) |
| `src/resolver/resolver.cp` | `src/resolver/resolver.rs` | 1.5.0-B87 | 修改 | 0.850x | decouple (去Bun桥接后可进生态) |
| `src/http/h2_client/ClientSession.cp` | `src/http/h2_client/ClientSession.rs` | 1.5.0-B87 | 修改 | 0.842x | decouple (去Bun桥接后可进生态) |
| `src/http/h2_client/PendingConnect.cp` | `src/http/h2_client/PendingConnect.rs` | 1.5.0-B87 | 修改 | 0.726x | decouple (去Bun桥接后可进生态) |
| `src/http/h2_client/Stream.cp` | `src/http/h2_client/Stream.rs` | 1.5.0-B87 | 修改 | 0.759x | decouple (去Bun桥接后可进生态) |
| `src/http/h2_client/dispatch.cp` | `src/http/h2_client/dispatch.rs` | 1.5.0-B87 | 修改 | 1.207x | decouple (去Bun桥接后可进生态) |
| `src/http/h2_client/encode.cp` | `src/http/h2_client/encode.rs` | 1.5.0-B87 | 修改 | 0.698x | standalone (零JSC) |
| `src/http/h3_client/AltSvc.cp` | `src/http/h3_client/AltSvc.rs` | 1.5.0-B87 | 修改 | 0.574x | standalone (零JSC) |
| `src/http/h3_client/ClientContext.cp` | `src/http/h3_client/ClientContext.rs` | 1.5.0-B88 | 修改 | 0.570x | decouple (去Bun桥接后可进生态) |
| `src/http/h3_client/ClientSession.cp` | `src/http/h3_client/ClientSession.rs` | 1.5.0-B88 | 修改 | 0.713x | decouple (去Bun桥接后可进生态) |
| `src/http/h3_client/PendingConnect.cp` | `src/http/h3_client/PendingConnect.rs` | 1.5.0-B88 | 修改 | 0.735x | decouple (去Bun桥接后可进生态) |
| `src/http/h3_client/Stream.cp` | `src/http/h3_client/Stream.rs` | 1.5.0-B88 | 修改 | 0.516x | decouple (去Bun桥接后可进生态) |
| `src/http/h3_client/callbacks.cp` | `src/http/h3_client/callbacks.rs` | 1.5.0-B88 | 修改 | 0.586x | decouple (去Bun桥接后可进生态) |
| `src/http/h3_client/encode.cp` | `src/http/h3_client/encode.rs` | 1.5.0-B88 | 修改 | 0.716x | standalone (零JSC) |
| `src/http/ProxyTunnel.cp` | `src/http/ProxyTunnel.rs` | 1.5.0-B88 | 修改 | 1.178x | decouple (去Bun桥接后可进生态) |
| `src/http/SendFile.cp` | `src/http/SendFile.rs` | 1.5.0-B88 | 修改 | 1.026x | decouple (去Bun桥接后可进生态) |
| `src/http/Signals.cp` | `src/http/Signals.rs` | 1.5.0-B88 | 修改 | 0.833x | decouple (去Bun桥接后可进生态) |
| `src/http/ThreadSafeStreamBuffer.cp` | `src/http/ThreadSafeStreamBuffer.rs` | 1.5.0-B88 | 修改 | 3.577x | standalone (零JSC) |
| `src/http/AsyncHTTP.cp` | `src/http/AsyncHTTP.rs` | 1.5.0-B89 | 修改 | 0.745x | decouple (去Bun桥接后可进生态) |
| `src/http/Decompressor.cp` | `src/http/Decompressor.rs` | 1.5.0-B89 | 修改 | 0.963x | decouple (去Bun桥接后可进生态) |
| `src/http/H2Client.cp` | `src/http/H2Client.rs` | 1.5.0-B89 | 修改 | 0.391x | decouple (去Bun桥接后可进生态) |
| `src/http/H3Client.cp` | `src/http/H3Client.rs` | 1.5.0-B89 | 修改 | 0.411x | decouple (去Bun桥接后可进生态) |
| `src/http/HTTPContext.cp` | `src/http/HTTPContext.rs` | 1.5.0-B89 | 修改 | 0.776x | decouple (去Bun桥接后可进生态) |
| `src/http/HTTPRequestBody.cp` | `src/http/HTTPRequestBody.rs` | 1.5.0-B89 | 修改 | 1.093x | decouple (去Bun桥接后可进生态) |
| `src/http/HTTPThread.cp` | `src/http/HTTPThread.rs` | 1.5.0-B89 | 修改 | 0.895x | decouple (去Bun桥接后可进生态) |
| `src/http/HeaderValueIterator.cp` | `src/http/HeaderValueIterator.rs` | 1.5.0-B89 | 修改 | 1.442x | standalone (零JSC) |
| `src/http/Headers.cp` | `src/http/Headers.rs` | 1.5.0-B89 | 修改 | 10.409x | decouple (去Bun桥接后可进生态) |
| `src/http/InternalState.cp` | `src/http/InternalState.rs` | 1.5.0-B89 | 修改 | 0.904x | decouple (去Bun桥接后可进生态) |
| `src/http/compress_body.cp` | `src/http/compress_body.rs` | 1.5.0-B90 | 修改 | 1.285x | decouple (去Bun桥接后可进生态) |
| `src/http/session_cache.cp` | `src/http/session_cache.rs` | 1.5.0-B90 | 修改 | 1.176x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/App.cp` | `src/uws_sys/App.rs` | 1.5.0-B90 | 修改 | 0.854x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/BodyReaderMixin.cp` | `src/uws_sys/BodyReaderMixin.rs` | 1.5.0-B90 | 修改 | 1.153x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/ConnectingSocket.cp` | `src/uws_sys/ConnectingSocket.rs` | 1.5.0-B90 | 修改 | 1.080x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/InternalLoopData.cp` | `src/uws_sys/InternalLoopData.rs` | 1.5.0-B90 | 修改 | 0.923x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/ListenSocket.cp` | `src/uws_sys/ListenSocket.rs` | 1.5.0-B90 | 修改 | 2.000x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/Loop.cp` | `src/uws_sys/Loop.rs` | 1.5.0-B90 | 修改 | 0.924x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/quic/Context.cp` | `src/uws_sys/quic/Context.rs` | 1.5.0-B90 | 修改 | 0.762x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/quic/PendingConnect.cp` | `src/uws_sys/quic/PendingConnect.rs` | 1.5.0-B90 | 修改 | 1.441x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/Request.cp` | `src/uws_sys/Request.rs` | 1.5.0-B91 | 修改 | 0.833x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/Response.cp` | `src/uws_sys/Response.rs` | 1.5.0-B91 | 修改 | 0.505x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/SocketContext.cp` | `src/uws_sys/SocketContext.rs` | 1.5.0-B91 | 修改 | 0.445x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/SocketGroup.cp` | `src/uws_sys/SocketGroup.rs` | 1.5.0-B91 | 修改 | 0.520x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/SocketKind.cp` | `src/uws_sys/SocketKind.rs` | 1.5.0-B91 | 修改 | 0.691x | standalone (零JSC) |
| `src/uws_sys/WebSocket.cp` | `src/uws_sys/WebSocket.rs` | 1.5.0-B91 | 修改 | 0.255x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/h3.cp` | `src/uws_sys/h3.rs` | 1.5.0-B91 | 修改 | 0.802x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/quic.cp` | `src/uws_sys/quic.rs` | 1.5.0-B91 | 修改 | 0.742x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/quic/Socket.cp` | `src/uws_sys/quic/Socket.rs` | 1.5.0-B91 | 修改 | 0.523x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/quic/Stream.cp` | `src/uws_sys/quic/Stream.rs` | 1.5.0-B91 | 修改 | 0.789x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/socket.cp` | `src/uws_sys/socket.rs` | 1.5.0-B92 | 修改 | 1.112x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/udp.cp` | `src/uws_sys/udp.rs` | 1.5.0-B92 | 修改 | 0.647x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/us_socket_t.cp` | `src/uws_sys/us_socket_t.rs` | 1.5.0-B92 | 修改 | 0.759x | decouple (去Bun桥接后可进生态) |
| `src/uws_sys/vtable.cp` | `src/uws_sys/vtable.rs` | 1.5.0-B92 | 修改 | 0.519x | decouple (去Bun桥接后可进生态) |
| `src/sql/mysql/AuthMethod.cp` | `src/sql/mysql/AuthMethod.rs` | 1.5.0-B92 | 修改 | 0.383x | standalone (零JSC) |
| `src/sql/mysql/Capabilities.cp` | `src/sql/mysql/Capabilities.rs` | 1.5.0-B92 | 修改 | 1.885x | standalone (零JSC) |
| `src/sql/mysql/MySQLRequest.cp` | `src/sql/mysql/MySQLRequest.rs` | 1.5.0-B92 | 修改 | 0.829x | decouple (去Bun桥接后可进生态) |
| `src/sql/mysql/StatusFlags.cp` | `src/sql/mysql/StatusFlags.rs` | 1.5.0-B92 | 修改 | 1.739x | standalone (零JSC) |
| `src/sql/mysql/protocol/AnyMySQLError.cp` | `src/sql/mysql/protocol/AnyMySQLError.rs` | 1.5.0-B92 | 修改 | 0.605x | standalone (零JSC) |
| `src/sql/mysql/protocol/Auth.cp` | `src/sql/mysql/protocol/Auth.rs` | 1.5.0-B92 | 修改 | 1.282x | standalone (零JSC) |
| `src/sql/mysql/protocol/AuthSwitchRequest.cp` | `src/sql/mysql/protocol/AuthSwitchRequest.rs` | 1.5.0-B93 | 修改 | 0.909x | standalone (零JSC) |
| `src/sql/mysql/protocol/ColumnDefinition41.cp` | `src/sql/mysql/protocol/ColumnDefinition41.rs` | 1.5.0-B93 | 修改 | 0.532x | standalone (零JSC) |
| `src/sql/mysql/protocol/EOFPacket.cp` | `src/sql/mysql/protocol/EOFPacket.rs` | 1.5.0-B93 | 修改 | 0.667x | standalone (零JSC) |
| `src/sql/mysql/protocol/EncodeInt.cp` | `src/sql/mysql/protocol/EncodeInt.rs` | 1.5.0-B93 | 修改 | 0.847x | standalone (零JSC) |
| `src/sql/mysql/protocol/ErrorPacket.cp` | `src/sql/mysql/protocol/ErrorPacket.rs` | 1.5.0-B93 | 修改 | 0.846x | standalone (零JSC) |
| `src/sql/mysql/protocol/HandshakeResponse41.cp` | `src/sql/mysql/protocol/HandshakeResponse41.rs` | 1.5.0-B93 | 修改 | 1.269x | standalone (零JSC) |
| `src/sql/mysql/protocol/HandshakeV10.cp` | `src/sql/mysql/protocol/HandshakeV10.rs` | 1.5.0-B93 | 修改 | 0.853x | standalone (零JSC) |
| `src/sql/mysql/protocol/OKPacket.cp` | `src/sql/mysql/protocol/OKPacket.rs` | 1.5.0-B93 | 修改 | 1.179x | standalone (零JSC) |
| `src/sql/mysql/protocol/PacketHeader.cp` | `src/sql/mysql/protocol/PacketHeader.rs` | 1.5.0-B93 | 修改 | 0.966x | standalone (零JSC) |
| `src/sql/mysql/protocol/PacketType.cp` | `src/sql/mysql/protocol/PacketType.rs` | 1.5.0-B93 | 修改 | 0.632x | standalone (零JSC) |
| `src/sql/mysql/protocol/PreparedStatement.cp` | `src/sql/mysql/protocol/PreparedStatement.rs` | 1.5.0-B94 | 修改 | 1.896x | standalone (零JSC) |
| `src/sql/mysql/protocol/StmtPrepareOKPacket.cp` | `src/sql/mysql/protocol/StmtPrepareOKPacket.rs` | 1.5.0-B94 | 修改 | 0.906x | standalone (零JSC) |
| `src/sql/postgres/AnyPostgresError.cp` | `src/sql/postgres/AnyPostgresError.rs` | 1.5.0-B94 | 修改 | 0.740x | standalone (零JSC) |
| `src/sql/postgres/PostgresProtocol.cp` | `src/sql/postgres/PostgresProtocol.rs` | 1.5.0-B94 | 修改 | 1.714x | standalone (零JSC) |
| `src/sql/postgres/protocol/CommandComplete.cp` | `src/sql/postgres/protocol/CommandComplete.rs` | 1.5.0-B94 | 修改 | 1.600x | standalone (零JSC) |
| `src/sql/postgres/protocol/DataRow.cp` | `src/sql/postgres/protocol/DataRow.rs` | 1.5.0-B94 | 修改 | 0.600x | standalone (零JSC) |
| `src/sql/postgres/protocol/ErrorResponse.cp` | `src/sql/postgres/protocol/ErrorResponse.rs` | 1.5.0-B94 | 修改 | 0.786x | standalone (零JSC) |
| `src/sql/postgres/protocol/NewReader.cp` | `src/sql/postgres/protocol/NewReader.rs` | 1.5.0-B94 | 修改 | 0.708x | standalone (零JSC) |
| `src/sql/postgres/protocol/NotificationResponse.cp` | `src/sql/postgres/protocol/NotificationResponse.rs` | 1.5.0-B94 | 修改 | 1.478x | standalone (零JSC) |
| `src/sql/postgres/protocol/ParameterDescription.cp` | `src/sql/postgres/protocol/ParameterDescription.rs` | 1.5.0-B94 | 修改 | 1.143x | standalone (零JSC) |
| `src/sql/postgres/protocol/ParameterStatus.cp` | `src/sql/postgres/protocol/ParameterStatus.rs` | 1.5.0-B95 | 修改 | 1.474x | standalone (零JSC) |
| `src/sql/postgres/types/Tag.cp` | `src/sql/postgres/types/Tag.rs` | 1.5.0-B95 | 修改 | 1.773x | standalone (零JSC) |
| `src/sql/postgres/types/int_types.cp` | `src/sql/postgres/types/int_types.rs` | 1.5.0-B95 | 修改 | 1.714x | standalone (零JSC) |
| `src/sql/shared/ColumnIdentifier.cp` | `src/sql/shared/ColumnIdentifier.rs` | 1.5.0-B95 | 修改 | 1.333x | standalone (零JSC) |
| `src/sql/shared/StackReader.cp` | `src/sql/shared/StackReader.rs` | 1.5.0-B95 | 修改 | 0.918x | standalone (零JSC) |
| `src/sql_jsc/mysql.cp` | `src/sql_jsc/mysql.rs` | 1.5.0-B95 | 修改 | 0.838x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/JSMySQLConnection.cp` | `src/sql_jsc/mysql/JSMySQLConnection.rs` | 1.5.0-B95 | 修改 | 0.986x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/JSMySQLQuery.cp` | `src/sql_jsc/mysql/JSMySQLQuery.rs` | 1.5.0-B95 | 修改 | 0.830x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/MySQLContext.cp` | `src/sql_jsc/mysql/MySQLContext.rs` | 1.5.0-B95 | 修改 | 1.000x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/MySQLRequestQueue.cp` | `src/sql_jsc/mysql/MySQLRequestQueue.rs` | 1.5.0-B95 | 修改 | 2.211x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/MySQLStatement.cp` | `src/sql_jsc/mysql/MySQLStatement.rs` | 1.5.0-B96 | 修改 | 0.946x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/MySQLValue.cp` | `src/sql_jsc/mysql/MySQLValue.rs` | 1.5.0-B96 | 修改 | 1.586x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/protocol/DecodeBinaryValue.cp` | `src/sql_jsc/mysql/protocol/DecodeBinaryValue.rs` | 1.5.0-B96 | 修改 | 0.720x | bun-only (强绑JSC) |
| `src/sql_jsc/mysql/protocol/ResultSet.cp` | `src/sql_jsc/mysql/protocol/ResultSet.rs` | 1.5.0-B96 | 修改 | 1.444x | bun-only (强绑JSC) |
| `src/sql_jsc/shared/CachedStructure.cp` | `src/sql_jsc/shared/CachedStructure.rs` | 1.5.0-B96 | 修改 | 0.150x | bun-only (强绑JSC) |
| `src/sql_jsc/shared/ConnectionCtorArgs.cp` | `src/sql_jsc/shared/ConnectionCtorArgs.rs` | 1.5.0-B96 | 修改 | 1.000x | bun-only (强绑JSC) |
| `src/sql_jsc/shared/QueryCtorArgs.cp` | `src/sql_jsc/shared/QueryCtorArgs.rs` | 1.5.0-B96 | 修改 | 2.818x | bun-only (强绑JSC) |
| `src/sql_jsc/shared/SQLDataCell.cp` | `src/sql_jsc/shared/SQLDataCell.rs` | 1.5.0-B96 | 修改 | 0.607x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres.cp` | `src/sql_jsc/postgres.rs` | 1.5.0-B96 | 修改 | 0.795x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/DataCell.cp` | `src/sql_jsc/postgres/DataCell.rs` | 1.5.0-B96 | 修改 | 2.289x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/PostgresRequest.cp` | `src/sql_jsc/postgres/PostgresRequest.rs` | 1.5.0-B97 | 修改 | 1.944x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/PostgresSQLConnection.cp` | `src/sql_jsc/postgres/PostgresSQLConnection.rs` | 1.5.0-B97 | 修改 | 2.016x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/PostgresSQLContext.cp` | `src/sql_jsc/postgres/PostgresSQLContext.rs` | 1.5.0-B97 | 修改 | 0.774x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/PostgresSQLQuery.cp` | `src/sql_jsc/postgres/PostgresSQLQuery.rs` | 1.5.0-B97 | 修改 | 2.297x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/PostgresSQLStatement.cp` | `src/sql_jsc/postgres/PostgresSQLStatement.rs` | 1.5.0-B97 | 修改 | 1.921x | bun-only (强绑JSC) |
| `src/sql_jsc/postgres/types/date.cp` | `src/sql_jsc/postgres/types/date.rs` | 1.5.0-B97 | 修改 | 1.082x | bun-only (强绑JSC) |
| `src/css/context.cp` | `src/css/context.rs` | 1.5.0-B97 | 修改 | 0.829x | standalone (零JSC) |
| `src/css/css_modules.cp` | `src/css/css_modules.rs` | 1.5.0-B97 | 修改 | 1.188x | standalone (零JSC) |
| `src/css/declaration.cp` | `src/css/declaration.rs` | 1.5.0-B97 | 修改 | 1.002x | standalone (零JSC) |
| `src/css/error.cp` | `src/css/error.rs` | 1.5.0-B97 | 修改 | 1.070x | standalone (零JSC) |
| `src/css/generics.cp` | `src/css/generics.rs` | 1.5.0-B98 | 修改 | 0.494x | standalone (零JSC) |
| `src/css/media_query.cp` | `src/css/media_query.rs` | 1.5.0-B98 | 修改 | 1.003x | standalone (零JSC) |
| `src/css/printer.cp` | `src/css/printer.rs` | 1.5.0-B98 | 修改 | 0.845x | standalone (零JSC) |
| `src/css/properties/animation.cp` | `src/css/properties/animation.rs` | 1.5.0-B98 | 修改 | 1.252x | standalone (零JSC) |
| `src/css/properties/border_radius.cp` | `src/css/properties/border_radius.rs` | 1.5.0-B98 | 修改 | 0.603x | standalone (零JSC) |
| `src/css/properties/box_shadow.cp` | `src/css/properties/box_shadow.rs` | 1.5.0-B98 | 修改 | 0.957x | standalone (零JSC) |
| `src/css/properties/size.cp` | `src/css/properties/size.rs` | 1.5.0-B98 | 修改 | 0.758x | standalone (零JSC) |
| `src/css/properties/transform.cp` | `src/css/properties/transform.rs` | 1.5.0-B98 | 修改 | 1.284x | standalone (零JSC) |
| `src/css/properties/transition.cp` | `src/css/properties/transition.rs` | 1.5.0-B98 | 修改 | 0.693x | standalone (零JSC) |
| `src/css/properties/ui.cp` | `src/css/properties/ui.rs` | 1.5.0-B98 | 修改 | 1.419x | standalone (零JSC) |
| `src/css/rules/container.cp` | `src/css/rules/container.rs` | 1.5.0-B99 | 修改 | 1.061x | standalone (零JSC) |
| `src/css/rules/counter_style.cp` | `src/css/rules/counter_style.rs` | 1.5.0-B99 | 修改 | 1.000x | standalone (零JSC) |
| `src/css/rules/custom_media.cp` | `src/css/rules/custom_media.rs` | 1.5.0-B99 | 修改 | 1.118x | standalone (零JSC) |
| `src/css/rules/document.cp` | `src/css/rules/document.rs` | 1.5.0-B99 | 修改 | 0.673x | standalone (零JSC) |
| `src/css/rules/font_face.cp` | `src/css/rules/font_face.rs` | 1.5.0-B99 | 修改 | 1.051x | standalone (零JSC) |
| `src/css/rules/font_palette_values.cp` | `src/css/rules/font_palette_values.rs` | 1.5.0-B99 | 修改 | 1.031x | standalone (零JSC) |
| `src/css/rules/import.cp` | `src/css/rules/import.rs` | 1.5.0-B99 | 修改 | 1.592x | standalone (零JSC) |
| `src/css/rules/keyframes.cp` | `src/css/rules/keyframes.rs` | 1.5.0-B99 | 修改 | 0.934x | standalone (零JSC) |
| `src/css/rules/layer.cp` | `src/css/rules/layer.rs` | 1.5.0-B99 | 修改 | 1.191x | standalone (零JSC) |
| `src/css/rules/media.cp` | `src/css/rules/media.rs` | 1.5.0-B99 | 修改 | 0.911x | standalone (零JSC) |
| `src/css/rules/namespace.cp` | `src/css/rules/namespace.rs` | 1.5.0-B100 | 修改 | 1.086x | standalone (零JSC) |
| `src/css/rules/nesting.cp` | `src/css/rules/nesting.rs` | 1.5.0-B100 | 修改 | 0.217x | standalone (零JSC) |
| `src/css/rules/page.cp` | `src/css/rules/page.rs` | 1.5.0-B100 | 修改 | 1.063x | standalone (零JSC) |
| `src/css/rules/property.cp` | `src/css/rules/property.rs` | 1.5.0-B100 | 修改 | 1.240x | standalone (零JSC) |
| `src/css/rules/scope.cp` | `src/css/rules/scope.rs` | 1.5.0-B100 | 修改 | 0.779x | standalone (零JSC) |
| `src/css/rules/starting_style.cp` | `src/css/rules/starting_style.rs` | 1.5.0-B100 | 修改 | 1.083x | standalone (零JSC) |
| `src/css/rules/style.cp` | `src/css/rules/style.rs` | 1.5.0-B100 | 修改 | 0.687x | standalone (零JSC) |
| `src/css/rules/supports.cp` | `src/css/rules/supports.rs` | 1.5.0-B100 | 修改 | 1.030x | standalone (零JSC) |
| `src/css/rules/unknown.cp` | `src/css/rules/unknown.rs` | 1.5.0-B100 | 修改 | 1.083x | standalone (零JSC) |
| `src/css/rules/viewport.cp` | `src/css/rules/viewport.rs` | 1.5.0-B100 | 修改 | 1.000x | standalone (零JSC) |
| `src/css/properties/align.cp` | `src/css/properties/align.rs` | 1.5.0-B101 | 修改 | 0.990x | standalone (零JSC) |
| `src/css/properties/background.cp` | `src/css/properties/background.rs` | 1.5.0-B101 | 修改 | 0.928x | standalone (零JSC) |
| `src/css/properties/border.cp` | `src/css/properties/border.rs` | 1.5.0-B101 | 修改 | 0.906x | standalone (零JSC) |
| `src/css/properties/border_image.cp` | `src/css/properties/border_image.rs` | 1.5.0-B101 | 修改 | 0.979x | standalone (零JSC) |
| `src/css/properties/css_modules.cp` | `src/css/properties/css_modules.rs` | 1.5.0-B101 | 修改 | 0.840x | standalone (零JSC) |
| `src/css/properties/custom.cp` | `src/css/properties/custom.rs` | 1.5.0-B101 | 修改 | 1.179x | standalone (零JSC) |
| `src/css/properties/display.cp` | `src/css/properties/display.rs` | 1.5.0-B101 | 修改 | 0.993x | standalone (零JSC) |
| `src/css/properties/flex.cp` | `src/css/properties/flex.rs` | 1.5.0-B101 | 修改 | 0.999x | standalone (零JSC) |
| `src/css/properties/font.cp` | `src/css/properties/font.rs` | 1.5.0-B101 | 修改 | 1.060x | standalone (零JSC) |
| `src/css/properties/margin_padding.cp` | `src/css/properties/margin_padding.rs` | 1.5.0-B101 | 修改 | 0.720x | standalone (零JSC) |
| `src/css/properties/masking.cp` | `src/css/properties/masking.rs` | 1.5.0-B102 | 修改 | 1.360x | standalone (零JSC) |
| `src/css/properties/prefix_handler.cp` | `src/css/properties/prefix_handler.rs` | 1.5.0-B102 | 修改 | 0.787x | standalone (零JSC) |
| `src/css/selectors/builder.cp` | `src/css/selectors/builder.rs` | 1.5.0-B102 | 修改 | 1.391x | standalone (零JSC) |
| `src/css/selectors/selector.cp` | `src/css/selectors/selector.rs` | 1.5.0-B102 | 修改 | 1.114x | standalone (零JSC) |
| `src/css/small_list.cp` | `src/css/small_list.rs` | 1.5.0-B102 | 修改 | 3.090x | standalone (零JSC) |
| `src/css/targets.cp` | `src/css/targets.rs` | 1.5.0-B102 | 修改 | 1.008x | standalone (零JSC) |
| `src/css/values/angle.cp` | `src/css/values/angle.rs` | 1.5.0-B102 | 修改 | 1.288x | standalone (零JSC) |
| `src/css/values/css_string.cp` | `src/css/values/css_string.rs` | 1.5.0-B102 | 修改 | 1.308x | standalone (零JSC) |
| `src/css/values/easing.cp` | `src/css/values/easing.rs` | 1.5.0-B102 | 修改 | 1.104x | standalone (零JSC) |
| `src/css/values/ident.cp` | `src/css/values/ident.rs` | 1.5.0-B102 | 修改 | 1.161x | standalone (零JSC) |
| `src/css/values/image.cp` | `src/css/values/image.rs` | 1.5.0-B103 | 修改 | 0.922x | standalone (零JSC) |
| `src/css/values/length.cp` | `src/css/values/length.rs` | 1.5.0-B103 | 修改 | 1.174x | standalone (零JSC) |
| `src/css/values/number.cp` | `src/css/values/number.rs` | 1.5.0-B103 | 修改 | 1.000x | standalone (零JSC) |
| `src/css/values/percentage.cp` | `src/css/values/percentage.rs` | 1.5.0-B103 | 修改 | 1.385x | standalone (零JSC) |
| `src/css/values/position.cp` | `src/css/values/position.rs` | 1.5.0-B103 | 修改 | 1.009x | standalone (零JSC) |
| `src/css/values/rect.cp` | `src/css/values/rect.rs` | 1.5.0-B103 | 修改 | 0.847x | standalone (零JSC) |
| `src/css/values/size.cp` | `src/css/values/size.rs` | 1.5.0-B103 | 修改 | 1.025x | standalone (零JSC) |
| `src/css/values/syntax.cp` | `src/css/values/syntax.rs` | 1.5.0-B103 | 修改 | 1.047x | standalone (零JSC) |
| `src/css/values/url.cp` | `src/css/values/url.rs` | 1.5.0-B103 | 修改 | 1.837x | standalone (零JSC) |
| `src/css/selectors/parser.cp` | `src/css/selectors/parser.rs` | 1.5.0-B103 | 修改 | 0.960x | standalone (零JSC) |
| `src/css/css_parser.cp` | `src/css/css_parser.rs` | 1.5.0-B104 | 修改 | 1.267x | standalone (零JSC) |
| `src/bundler/AstBuilder.cp` | `src/bundler/AstBuilder.rs` | 1.5.0-B104 | 修改 | 0.714x | standalone (零JSC) |
| `src/bundler/Chunk.cp` | `src/bundler/Chunk.rs` | 1.5.0-B104 | 修改 | 0.750x | decouple (去Bun桥接后可进生态) |
| `src/bundler/DeferredBatchTask.cp` | `src/bundler/DeferredBatchTask.rs` | 1.5.0-B104 | 修改 | 1.630x | decouple (去Bun桥接后可进生态) |
| `src/bundler/Graph.cp` | `src/bundler/Graph.rs` | 1.5.0-B104 | 修改 | 0.544x | decouple (去Bun桥接后可进生态) |
| `src/bundler/HTMLImportManifest.cp` | `src/bundler/HTMLImportManifest.rs` | 1.5.0-B104 | 修改 | 0.977x | standalone (零JSC) |
| `src/bundler/HTMLScanner.cp` | `src/bundler/HTMLScanner.rs` | 1.5.0-B104 | 修改 | 0.873x | standalone (零JSC) |
| `src/bundler/LinkerGraph.cp` | `src/bundler/LinkerGraph.rs` | 1.5.0-B104 | 修改 | 0.627x | decouple (去Bun桥接后可进生态) |
| `src/bundler/OutputFile.cp` | `src/bundler/OutputFile.rs` | 1.5.0-B104 | 修改 | 1.136x | decouple (去Bun桥接后可进生态) |
| `src/bundler/PathToSourceIndexMap.cp` | `src/bundler/PathToSourceIndexMap.rs` | 1.5.0-B104 | 修改 | 0.713x | standalone (零JSC) |
| `src/css/values/calc.cp` | `src/css/values/calc.rs` | 1.5.0-B105 | 修改 | 1.129x | standalone (零JSC) |
| `src/css/values/color.cp` | `src/css/values/color.rs` | 1.5.0-B105 | 修改 | 1.398x | standalone (零JSC) |
| `src/css/values/gradient.cp` | `src/css/values/gradient.rs` | 1.5.0-B105 | 修改 | 1.161x | standalone (零JSC) |
| `src/bundler/ServerComponentParseTask.cp` | `src/bundler/ServerComponentParseTask.rs` | 1.5.0-B105 | 修改 | 0.790x | decouple (去Bun桥接后可进生态) |
| `src/bundler/ThreadPool.cp` | `src/bundler/ThreadPool.rs` | 1.5.0-B105 | 修改 | 1.060x | decouple (去Bun桥接后可进生态) |
| `src/bundler/analyze_transpiled_module.cp` | `src/bundler/analyze_transpiled_module.rs` | 1.5.0-B105 | 修改 | 0.861x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/findAllImportedPartsInJSOrder.cp` | `src/bundler/linker_context/findAllImportedPartsInJSOrder.rs` | 1.5.0-B105 | 修改 | 0.165x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/findImportedFilesInCSSOrder.cp` | `src/bundler/linker_context/findImportedFilesInCSSOrder.rs` | 1.5.0-B105 | 修改 | 0.768x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/generateChunksInParallel.cp` | `src/bundler/linker_context/generateChunksInParallel.rs` | 1.5.0-B105 | 修改 | 0.507x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/generateCodeForFileInChunkJS.cp` | `src/bundler/linker_context/generateCodeForFileInChunkJS.rs` | 1.5.0-B105 | 修改 | 0.682x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/generateCodeForLazyExport.cp` | `src/bundler/linker_context/generateCodeForLazyExport.rs` | 1.5.0-B106 | 修改 | 1.302x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/generateCompileResultForCssChunk.cp` | `src/bundler/linker_context/generateCompileResultForCssChunk.rs` | 1.5.0-B106 | 修改 | 0.471x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/generateCompileResultForHtmlChunk.cp` | `src/bundler/linker_context/generateCompileResultForHtmlChunk.rs` | 1.5.0-B106 | 修改 | 0.949x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/generateCompileResultForJSChunk.cp` | `src/bundler/linker_context/generateCompileResultForJSChunk.rs` | 1.5.0-B106 | 修改 | 1.333x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/postProcessCSSChunk.cp` | `src/bundler/linker_context/postProcessCSSChunk.rs` | 1.5.0-B106 | 修改 | 1.007x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/postProcessHTMLChunk.cp` | `src/bundler/linker_context/postProcessHTMLChunk.rs` | 1.5.0-B106 | 修改 | 1.241x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/postProcessJSChunk.cp` | `src/bundler/linker_context/postProcessJSChunk.rs` | 1.5.0-B106 | 修改 | 0.848x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/renameSymbolsInChunk.cp` | `src/bundler/linker_context/renameSymbolsInChunk.rs` | 1.5.0-B106 | 修改 | 0.655x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/scanImportsAndExports.cp` | `src/bundler/linker_context/scanImportsAndExports.rs` | 1.5.0-B106 | 修改 | 0.594x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/writeOutputFilesToDisk.cp` | `src/bundler/linker_context/writeOutputFilesToDisk.rs` | 1.5.0-B106 | 修改 | 1.007x | decouple (去Bun桥接后可进生态) |
| `src/bundler/barrel_imports.cp` | `src/bundler/barrel_imports.rs` | 1.5.0-B107 | 修改 | 0.706x | decouple (去Bun桥接后可进生态) |
| `src/bundler/cache.cp` | `src/bundler/cache.rs` | 1.5.0-B107 | 修改 | 4.094x | decouple (去Bun桥接后可进生态) |
| `src/bundler/defines.cp` | `src/bundler/defines.rs` | 1.5.0-B107 | 修改 | 4.870x | decouple (去Bun桥接后可进生态) |
| `src/bundler/entry_points.cp` | `src/bundler/entry_points.rs` | 1.5.0-B107 | 修改 | 1.086x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker.cp` | `src/bundler/linker.rs` | 1.5.0-B107 | 修改 | 1.438x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/MetafileBuilder.cp` | `src/bundler/linker_context/MetafileBuilder.rs` | 1.5.0-B107 | 修改 | 0.661x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/OutputFileListBuilder.cp` | `src/bundler/linker_context/OutputFileListBuilder.rs` | 1.5.0-B107 | 修改 | 0.819x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/StaticRouteVisitor.cp` | `src/bundler/linker_context/StaticRouteVisitor.rs` | 1.5.0-B107 | 修改 | 0.591x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/computeChunks.cp` | `src/bundler/linker_context/computeChunks.rs` | 1.5.0-B107 | 修改 | 0.801x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/computeCrossChunkDependencies.cp` | `src/bundler/linker_context/computeCrossChunkDependencies.rs` | 1.5.0-B107 | 修改 | 0.746x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/convertStmtsForChunk.cp` | `src/bundler/linker_context/convertStmtsForChunk.rs` | 1.5.0-B108 | 修改 | 0.846x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/convertStmtsForChunkForDevServer.cp` | `src/bundler/linker_context/convertStmtsForChunkForDevServer.rs` | 1.5.0-B108 | 修改 | 0.374x | decouple (去Bun桥接后可进生态) |
| `src/bundler/linker_context/crossChunkNames.cp` | `src/bundler/linker_context/crossChunkNames.rs` | 1.5.0-B108 | 修改 | 1.066x | standalone (零JSC) |
| `src/bundler/linker_context/doStep5.cp` | `src/bundler/linker_context/doStep5.rs` | 1.5.0-B108 | 修改 | 0.663x | decouple (去Bun桥接后可进生态) |
| `src/bundler/ParseTask.cp` | `src/bundler/ParseTask.rs` | 1.5.0-B108 | 修改 | 0.630x | decouple (去Bun桥接后可进生态) |
| `src/bundler/options.cp` | `src/bundler/options.rs` | 1.5.0-B108 | 修改 | 1.169x | decouple (去Bun桥接后可进生态) |
| `src/bundler/transpiler.cp` | `src/bundler/transpiler.rs` | 1.5.0-B108 | 修改 | 0.596x | decouple (去Bun桥接后可进生态) |
| `src/bundler/LinkerContext.cp` | `src/bundler/LinkerContext.rs` | 1.5.0-B108 | 修改 | 0.613x | decouple (去Bun桥接后可进生态) |
| `src/bundler/bundle_v2.cp` | `src/bundler/bundle_v2.rs` | 1.5.0-B108 | 修改 | 0.611x | decouple (去Bun桥接后可进生态) |
| `src/jsc/AnyPromise.cp` | `src/jsc/AnyPromise.rs` | 1.5.0-B108 | 修改 | 1.028x | bun-only (强绑JSC) |
| `src/jsc/BuildMessage.cp` | `src/jsc/BuildMessage.rs` | 1.5.0-B109 | 修改 | 1.384x | bun-only (强绑JSC) |
| `src/jsc/BunCPUProfiler.cp` | `src/jsc/BunCPUProfiler.rs` | 1.5.0-B109 | 修改 | 0.802x | bun-only (强绑JSC) |
| `src/jsc/BunHeapProfiler.cp` | `src/jsc/BunHeapProfiler.rs` | 1.5.0-B109 | 修改 | 2.045x | bun-only (强绑JSC) |
| `src/jsc/CachedBytecode.cp` | `src/jsc/CachedBytecode.rs` | 1.5.0-B109 | 修改 | 0.197x | bun-only (强绑JSC) |
| `src/jsc/CallFrame.cp` | `src/jsc/CallFrame.rs` | 1.5.0-B109 | 修改 | 2.594x | bun-only (强绑JSC) |
| `src/jsc/CommonAbortReason.cp` | `src/jsc/CommonAbortReason.rs` | 1.5.0-B109 | 修改 | 1.105x | bun-only (强绑JSC) |
| `src/jsc/CommonStrings.cp` | `src/jsc/CommonStrings.rs` | 1.5.0-B109 | 修改 | 0.572x | bun-only (强绑JSC) |
| `src/jsc/Counters.cp` | `src/jsc/Counters.rs` | 1.5.0-B109 | 修改 | 0.921x | bun-only (强绑JSC) |
| `src/jsc/CppTask.cp` | `src/jsc/CppTask.rs` | 1.5.0-B109 | 修改 | 0.941x | bun-only (强绑JSC) |
| `src/jsc/Debugger.cp` | `src/jsc/Debugger.rs` | 1.5.0-B109 | 修改 | 0.614x | bun-only (强绑JSC) |
| `src/jsc/ErrorCode.cp` | `src/jsc/ErrorCode.rs` | 1.5.0-B110 | 修改 | 0.301x | bun-only (强绑JSC) |
| `src/jsc/GarbageCollectionController.cp` | `src/jsc/GarbageCollectionController.rs` | 1.5.0-B110 | 修改 | 1.088x | bun-only (强绑JSC) |
| `src/jsc/HTTPServerAgent.cp` | `src/jsc/HTTPServerAgent.rs` | 1.5.0-B110 | 修改 | 1.136x | bun-only (强绑JSC) |
| `src/jsc/JSArray.cp` | `src/jsc/JSArray.rs` | 1.5.0-B110 | 修改 | 0.557x | bun-only (强绑JSC) |
| `src/jsc/JSArrayIterator.cp` | `src/jsc/JSArrayIterator.rs` | 1.5.0-B110 | 修改 | 0.800x | bun-only (强绑JSC) |
| `src/jsc/JSBigInt.cp` | `src/jsc/JSBigInt.rs` | 1.5.0-B110 | 修改 | 0.625x | bun-only (强绑JSC) |
| `src/jsc/JSCScheduler.cp` | `src/jsc/JSCScheduler.rs` | 1.5.0-B110 | 修改 | 1.208x | bun-only (强绑JSC) |
| `src/jsc/JSCell.cp` | `src/jsc/JSCell.rs` | 1.5.0-B110 | 修改 | 6.500x | bun-only (强绑JSC) |
| `src/jsc/JSGlobalObject.cp` | `src/jsc/JSGlobalObject.rs` | 1.5.0-B110 | 修改 | 0.710x | bun-only (强绑JSC) |
| `src/jsc/JSMap.cp` | `src/jsc/JSMap.rs` | 1.5.0-B110 | 修改 | 0.234x | bun-only (强绑JSC) |
| `src/jsc/JSModuleLoader.cp` | `src/jsc/JSModuleLoader.rs` | 1.5.0-B111 | 修改 | 1.308x | bun-only (强绑JSC) |
| `src/jsc/JSObject.cp` | `src/jsc/JSObject.rs` | 1.5.0-B111 | 修改 | 0.207x | bun-only (强绑JSC) |
| `src/jsc/JSPromise.cp` | `src/jsc/JSPromise.rs` | 1.5.0-B111 | 修改 | 1.053x | bun-only (强绑JSC) |
| `src/jsc/JSPropertyIterator.cp` | `src/jsc/JSPropertyIterator.rs` | 1.5.0-B111 | 修改 | 0.526x | bun-only (强绑JSC) |
| `src/jsc/JSRef.cp` | `src/jsc/JSRef.rs` | 1.5.0-B111 | 修改 | 1.097x | bun-only (强绑JSC) |
| `src/jsc/JSSecrets.cp` | `src/jsc/JSSecrets.rs` | 1.5.0-B111 | 修改 | 1.207x | bun-only (强绑JSC) |
| `src/jsc/JSString.cp` | `src/jsc/JSString.rs` | 1.5.0-B111 | 修改 | 0.145x | bun-only (强绑JSC) |
| `src/jsc/JSType.cp` | `src/jsc/JSType.rs` | 1.5.0-B111 | 修改 | 1.019x | bun-only (强绑JSC) |
| `src/jsc/JSUint8Array.cp` | `src/jsc/JSUint8Array.rs` | 1.5.0-B111 | 修改 | 1.053x | bun-only (强绑JSC) |
| `src/jsc/MarkedArgumentBuffer.cp` | `src/jsc/MarkedArgumentBuffer.rs` | 1.5.0-B111 | 修改 | 0.782x | bun-only (强绑JSC) |
| `src/jsc/NodeModuleModule.cp` | `src/jsc/NodeModuleModule.rs` | 1.5.0-B112 | 修改 | 1.055x | bun-only (强绑JSC) |
| `src/jsc/PosixSignalHandle.cp` | `src/jsc/PosixSignalHandle.rs` | 1.5.0-B112 | 修改 | 0.836x | bun-only (强绑JSC) |
| `src/jsc/ProcessAutoKiller.cp` | `src/jsc/ProcessAutoKiller.rs` | 1.5.0-B112 | 修改 | 0.943x | bun-only (强绑JSC) |
| `src/jsc/ResolveMessage.cp` | `src/jsc/ResolveMessage.rs` | 1.5.0-B112 | 修改 | 0.827x | bun-only (强绑JSC) |
| `src/jsc/ResolvedSource.cp` | `src/jsc/ResolvedSource.rs` | 1.5.0-B112 | 修改 | 0.379x | bun-only (强绑JSC) |
| `src/jsc/RuntimeTranspilerCache.cp` | `src/jsc/RuntimeTranspilerCache.rs` | 1.5.0-B112 | 修改 | 0.940x | bun-only (强绑JSC) |
| `src/jsc/RuntimeTranspilerStore.cp` | `src/jsc/RuntimeTranspilerStore.rs` | 1.5.0-B112 | 修改 | 0.670x | bun-only (强绑JSC) |
| `src/jsc/SavedSourceMap.cp` | `src/jsc/SavedSourceMap.rs` | 1.5.0-B112 | 修改 | 1.960x | bun-only (强绑JSC) |
| `src/jsc/SourceProvider.cp` | `src/jsc/SourceProvider.rs` | 1.5.0-B112 | 修改 | 1.467x | bun-only (强绑JSC) |
| `src/jsc/Strong.cp` | `src/jsc/Strong.rs` | 1.5.0-B112 | 修改 | 0.724x | bun-only (强绑JSC) |
| `src/jsc/SystemError.cp` | `src/jsc/SystemError.rs` | 1.5.0-B113 | 修改 | 0.693x | bun-only (强绑JSC) |
| `src/jsc/Task.cp` | `src/jsc/Task.rs` | 1.5.0-B113 | 修改 | 12.630x | bun-only (强绑JSC) |
| `src/jsc/TopExceptionScope.cp` | `src/jsc/TopExceptionScope.rs` | 1.5.0-B113 | 修改 | 0.357x | bun-only (强绑JSC) |
| `src/jsc/VM.cp` | `src/jsc/VM.rs` | 1.5.0-B113 | 修改 | 1.409x | bun-only (强绑JSC) |
| `src/jsc/ConsoleObject.cp` | `src/jsc/ConsoleObject.rs` | 1.5.0-B113 | 修改 | 0.772x | bun-only (强绑JSC) |
| `src/jsc/JSValue.cp` | `src/jsc/JSValue.rs` | 1.5.0-B113 | 修改 | 0.956x | bun-only (强绑JSC) |
| `src/jsc/ModuleLoader.cp` | `src/jsc/ModuleLoader.rs` | 1.5.0-B113 | 修改 | 3.191x | bun-only (强绑JSC) |
| `src/jsc/VmHandle.cp` | `src/jsc/VmHandle.rs` | 1.5.0-B113 | 修改 | 0.711x | bun-only (强绑JSC) |
| `src/jsc/Weak.cp` | `src/jsc/Weak.rs` | 1.5.0-B113 | 修改 | 1.375x | bun-only (强绑JSC) |
| `src/jsc/ZigException.cp` | `src/jsc/ZigException.rs` | 1.5.0-B113 | 修改 | 1.879x | bun-only (强绑JSC) |
| `src/jsc/ZigStackFrame.cp` | `src/jsc/ZigStackFrame.rs` | 1.5.0-B114 | 修改 | 1.021x | bun-only (强绑JSC) |
| `src/jsc/ZigStackTrace.cp` | `src/jsc/ZigStackTrace.rs` | 1.5.0-B114 | 修改 | 0.883x | bun-only (强绑JSC) |
| `src/jsc/array_buffer.cp` | `src/jsc/array_buffer.rs` | 1.5.0-B114 | 修改 | 0.757x | bun-only (强绑JSC) |
| `src/jsc/bindgen.cp` | `src/jsc/bindgen.rs` | 1.5.0-B114 | 修改 | 0.132x | bun-only (强绑JSC) |
| `src/jsc/btjs.cp` | `src/jsc/btjs.rs` | 1.5.0-B114 | 修改 | 0.641x | bun-only (强绑JSC) |
| `src/jsc/bun_string_jsc.cp` | `src/jsc/bun_string_jsc.rs` | 1.5.0-B114 | 修改 | 1.262x | bun-only (强绑JSC) |
| `src/jsc/event_loop.cp` | `src/jsc/event_loop.rs` | 1.5.0-B114 | 修改 | 0.553x | bun-only (强绑JSC) |
| `src/jsc/host_fn.cp` | `src/jsc/host_fn.rs` | 1.5.0-B114 | 修改 | 3.220x | bun-only (强绑JSC) |
| `src/jsc/hot_reloader.cp` | `src/jsc/hot_reloader.rs` | 1.5.0-B114 | 修改 | 0.987x | bun-only (强绑JSC) |
| `src/jsc/rare_data.cp` | `src/jsc/rare_data.rs` | 1.5.0-B114 | 修改 | 1.061x | bun-only (强绑JSC) |
| `src/jsc/VirtualMachine.cp` | `src/jsc/VirtualMachine.rs` | 1.5.0-B115 | 修改 | 0.686x | bun-only (强绑JSC) |
| `src/jsc/resolve_path_jsc.cp` | `src/jsc/resolve_path_jsc.rs` | 1.5.0-B115 | 修改 | 3.286x | bun-only (强绑JSC) |
| `src/jsc/resolver_jsc.cp` | `src/jsc/resolver_jsc.rs` | 1.5.0-B115 | 修改 | 1.284x | bun-only (强绑JSC) |
| `src/jsc/uuid.cp` | `src/jsc/uuid.rs` | 1.5.0-B115 | 修改 | 1.023x | bun-only (强绑JSC) |
| `src/jsc/virtual_machine_exports.cp` | `src/jsc/virtual_machine_exports.rs` | 1.5.0-B115 | 修改 | 1.097x | bun-only (强绑JSC) |
| `src/jsc/web_worker.cp` | `src/jsc/web_worker.rs` | 1.5.0-B115 | 修改 | 0.857x | bun-only (强绑JSC) |
| `src/install/PackageManager.cp` | `src/install/PackageManager.rs` | 1.5.0-B115 | 修改 | 0.726x | decouple (包管理核心) |
| `src/install/PackageManager/add_remove_with_filter.cp` | `src/install/PackageManager/add_remove_with_filter.rs` | 1.5.0-B115 | 修改 | 1.001x | decouple (包管理过滤) |
| `src/install/PackageManager/install_with_manager.cp` | `src/install/PackageManager/install_with_manager.rs` | 1.5.0-B115 | 修改 | 0.610x | decouple (包管理安装) |
| `src/install/PackageManager/package_json_write_back.cp` | `src/install/PackageManager/package_json_write_back.rs` | 1.5.0-B115 | 修改 | 0.921x | decouple (package.json 回写) |
| `src/install/PackageManager/patchPackage.cp` | `src/install/PackageManager/patchPackage.rs` | 1.5.0-B116 | 修改 | 0.690x | decouple (包补丁安装) |
| `src/install/PackageManager/processDependencyList.cp` | `src/install/PackageManager/processDependencyList.rs` | 1.5.0-B116 | 修改 | 0.504x | decouple (依赖列表解析) |
| `src/install/PackageManager/runTasks.cp` | `src/install/PackageManager/runTasks.rs` | 1.5.0-B116 | 修改 | 0.909x | decouple (安装任务调度) |
| `src/install/PackageManager/security_scanner.cp` | `src/install/PackageManager/security_scanner.rs` | 1.5.0-B116 | 修改 | 1.047x | decouple (安全扫描器) |
| `src/install/PackageManager/updatePackageJSONAndInstall.cp` | `src/install/PackageManager/updatePackageJSONAndInstall.rs` | 1.5.0-B116 | 修改 | 1.046x | decouple (更新安装编排) |
| `src/install/PackageManager/workspace_manifests.cp` | `src/install/PackageManager/workspace_manifests.rs` | 1.5.0-B116 | 修改 | 0.332x | decouple (Workspace 清单) |
| `src/install/PackageManager/workspace_selection.cp` | `src/install/PackageManager/workspace_selection.rs` | 1.5.0-B116 | 修改 | 0.922x | decouple (Workspace 选择) |
| `src/install/PackageManagerTask.cp` | `src/install/PackageManagerTask.rs` | 1.5.0-B116 | 修改 | 0.971x | decouple (包管理任务) |
| `src/install/PackageManifestMap.cp` | `src/install/PackageManifestMap.rs` | 1.5.0-B116 | 修改 | 0.667x | decouple (包清单映射) |
| `src/install/TarballStream.cp` | `src/install/TarballStream.rs` | 1.5.0-B116 | 修改 | 1.316x | decouple (Tarball 流解压) |
| `src/install/audit_fix.cp` | `src/install/audit_fix.rs` | 1.5.0-B117 | 修改 | 0.824x | decouple (安全审计修复) |
| `src/install/NetworkTask.cp` | `src/install/NetworkTask.rs` | 1.5.0-B117 | 修改 | 0.720x | decouple (包网络下载任务) |
| `src/install/PackageInstall.cp` | `src/install/PackageInstall.rs` | 1.5.0-B117 | 修改 | 0.772x | decouple (包安装策略) |
| `src/install/PackageInstaller.cp` | `src/install/PackageInstaller.rs` | 1.5.0-B117 | 修改 | 0.655x | decouple (包安装执行器) |
| `src/install/PackageManager/CommandLineArguments.cp` | `src/install/PackageManager/CommandLineArguments.rs` | 1.5.0-B117 | 修改 | 0.588x | decouple (包管理 CLI 参数) |
| `src/install/PackageManager/PackageJSONEditor.cp` | `src/install/PackageManager/PackageJSONEditor.rs` | 1.5.0-B117 | 修改 | 0.610x | decouple (package.json 编辑器) |
| `src/install/PackageManager/PackageManagerDirectories.cp` | `src/install/PackageManager/PackageManagerDirectories.rs` | 1.5.0-B117 | 修改 | 0.702x | decouple (包管理目录) |
| `src/install/PackageManager/PackageManagerEnqueue.cp` | `src/install/PackageManager/PackageManagerEnqueue.rs` | 1.5.0-B117 | 修改 | 0.512x | decouple (包任务入队) |
| `src/install/PackageManager/PackageManagerLifecycle.cp` | `src/install/PackageManager/PackageManagerLifecycle.rs` | 1.5.0-B117 | 修改 | 0.801x | decouple (生命周期脚本日志) |
| `src/install/PackageManager/PackageManagerOptions.cp` | `src/install/PackageManager/PackageManagerOptions.rs` | 1.5.0-B117 | 修改 | 0.603x | decouple (包管理选项) |
| `src/install/PackageManager/PackageManagerResolution.cp` | `src/install/PackageManager/PackageManagerResolution.rs` | 1.5.0-B118 | 修改 | 1.082x | decouple (包依赖解析) |
| `src/install/PackageManager/PopulateManifestCache.cp` | `src/install/PackageManager/PopulateManifestCache.rs` | 1.5.0-B118 | 修改 | 0.728x | decouple (清单缓存预热) |
| `src/install/PackageManager/ProgressStrings.cp` | `src/install/PackageManager/ProgressStrings.rs` | 1.5.0-B118 | 修改 | 0.667x | decouple (进度条文案) |
| `src/install/PackageManager/UpdateRequest.cp` | `src/install/PackageManager/UpdateRequest.rs` | 1.5.0-B118 | 修改 | 0.732x | decouple (更新请求模型) |
| `src/install/PackageManager/WorkspacePackageJSONCache.cp` | `src/install/PackageManager/WorkspacePackageJSONCache.rs` | 1.5.0-B118 | 修改 | 0.669x | decouple (Workspace JSON 缓存) |
| `src/install/PackageManager/add_catalog.cp` | `src/install/PackageManager/add_catalog.rs` | 1.5.0-B118 | 修改 | 1.024x | decouple (Catalog 依赖添加) |
| `src/install/audit_fix/json.cp` | `src/install/audit_fix/json.rs` | 1.5.0-B118 | 修改 | 1.140x | bun-only (审计 JSON 输出) |
| `src/install/bin.cp` | `src/install/bin.rs` | 1.5.0-B118 | 修改 | 0.752x | bun-only (bin 链接与路径校验) |
| `src/install/dedupe.cp` | `src/install/dedupe.rs` | 1.5.0-B118 | 修改 | 1.093x | bun-only (依赖去重) |
| `src/install/dependency.cp` | `src/install/dependency.rs` | 1.5.0-B118 | 修改 | 0.977x | bun-only (依赖规范解析) |
| `src/install/extract_tarball.cp` | `src/install/extract_tarball.rs` | 1.5.0-B119 | 修改 | 1.098x | bun-only (Tarball 解压) |
| `src/install/hoisted_install.cp` | `src/install/hoisted_install.rs` | 1.5.0-B119 | 修改 | 0.906x | bun-only (提升式安装) |
| `src/install/hosted_git_info.cp` | `src/install/hosted_git_info.rs` | 1.5.0-B119 | 修改 | 1.203x | bun-only (Git 托管信息解析) |
| `src/install/integrity.cp` | `src/install/integrity.rs` | 1.5.0-B119 | 修改 | 0.749x | decouple (SRI 完整性校验) |
| `src/install/isolated_install/FileCloner.cp` | `src/install/isolated_install/FileCloner.rs` | 1.5.0-B119 | 修改 | 1.000x | bun-only (隔离安装克隆器) |
| `src/install/isolated_install/FileCopier.cp` | `src/install/isolated_install/FileCopier.rs` | 1.5.0-B119 | 修改 | 1.504x | bun-only (隔离安装拷贝器) |
| `src/install/isolated_install/Hardlinker.cp` | `src/install/isolated_install/Hardlinker.rs` | 1.5.0-B119 | 修改 | 1.794x | bun-only (隔离安装硬链接) |
| `src/install/isolated_install/Store.cp` | `src/install/isolated_install/Store.rs` | 1.5.0-B119 | 修改 | 1.096x | bun-only (隔离安装存储) |
| `src/install/isolated_install/Symlinker.cp` | `src/install/isolated_install/Symlinker.rs` | 1.5.0-B119 | 修改 | 0.914x | bun-only (隔离安装符号链接) |
| `src/install/lifecycle_script_runner.cp` | `src/install/lifecycle_script_runner.rs` | 1.5.0-B119 | 修改 | 0.624x | bun-only (生命周期脚本运行器) |
| `src/install/padding_checker.cp` | `src/install/padding_checker.rs` | 1.5.0-B120 | 修改 | 1.069x | standalone (结构体布局填充检查) |
| `src/install/postinstall_optimizer.cp` | `src/install/postinstall_optimizer.rs` | 1.5.0-B120 | 修改 | 0.747x | bun-only (postinstall 优化器) |
| `src/install/lockfile/Buffers.cp` | `src/install/lockfile/Buffers.rs` | 1.5.0-B120 | 修改 | 1.071x | decouple (锁文件二进制缓冲) |
| `src/install/lockfile/CatalogMap.cp` | `src/install/lockfile/CatalogMap.rs` | 1.5.0-B120 | 修改 | 0.822x | decouple (Catalog 映射) |
| `src/install/lockfile/OverrideMap.cp` | `src/install/lockfile/OverrideMap.rs` | 1.5.0-B120 | 修改 | 0.276x | decouple (Override 映射) |
| `src/install/lockfile/Package/Meta.cp` | `src/install/lockfile/Package/Meta.rs` | 1.5.0-B120 | 修改 | 0.765x | decouple (锁文件包元数据) |
| `src/install/lockfile/Package/Scripts.cp` | `src/install/lockfile/Package/Scripts.rs` | 1.5.0-B120 | 修改 | 0.894x | decouple (锁文件包脚本) |
| `src/install/lockfile/Package/WorkspaceMap.cp` | `src/install/lockfile/Package/WorkspaceMap.rs` | 1.5.0-B120 | 修改 | 0.814x | decouple (Workspace 映射) |
| `src/install/lockfile/Tree.cp` | `src/install/lockfile/Tree.rs` | 1.5.0-B120 | 修改 | 0.404x | decouple (依赖树结构) |
| `src/install/lockfile/bun.lockb.cp` | `src/install/lockfile/bun.lockb.rs` | 1.5.0-B120 | 修改 | 1.029x | decouple (二进制锁文件编解码) |
| `src/install/lockfile/lockfile_json_stringify_for_debugging.cp` | `src/install/lockfile/lockfile_json_stringify_for_debugging.rs` | 1.5.0-B121 | 修改 | 0.640x | decouple (锁文件调试序列化) |
| `src/install/lockfile/printer/Yarn.cp` | `src/install/lockfile/printer/Yarn.rs` | 1.5.0-B121 | 修改 | 0.918x | decouple (Yarn 锁文件打印) |
| `src/install/lockfile/printer/tree_printer.cp` | `src/install/lockfile/printer/tree_printer.rs` | 1.5.0-B121 | 修改 | 0.612x | bun-only (依赖树打印) |
| `src/install/lockfile/pruned_workspaces.cp` | `src/install/lockfile/pruned_workspaces.rs` | 1.5.0-B121 | 修改 | 1.148x | decouple (裁剪 Workspace) |
| `src/install/lockfile/reachable.cp` | `src/install/lockfile/reachable.rs` | 1.5.0-B121 | 修改 | 0.495x | decouple (依赖可达性分析) |
| `src/install/migration.cp` | `src/install/migration.rs` | 1.5.0-B121 | 修改 | 0.681x | bun-only (锁文件迁移) |
| `src/install/migration/npm_lock.cp` | `src/install/migration/npm_lock.rs` | 1.5.0-B121 | 修改 | 0.819x | decouple (npm 锁文件迁移) |
| `src/install/patch_install.cp` | `src/install/patch_install.rs` | 1.5.0-B121 | 修改 | 0.980x | bun-only (补丁安装任务) |
| `src/install/isolated_install/Installer.cp` | `src/install/isolated_install/Installer.rs` | 1.5.0-B121 | 修改 | 0.842x | bun-only (隔离安装器核心) |
| `src/install/lockfile.cp` | `src/install/lockfile.rs` | 1.5.0-B121 | 修改 | 0.680x | bun-only (锁文件主控核心) |
| `src/install/lockfile/Package.cp` | `src/install/lockfile/Package.rs` | 1.5.0-B122 | 修改 | 0.697x | bun-only (锁文件包条目) |
| `src/install/lockfile/bun.lock.cp` | `src/install/lockfile/bun.lock.rs` | 1.5.0-B122 | 修改 | 0.720x | bun-only (文本锁文件解析) |
| `src/install/npm.cp` | `src/install/npm.rs` | 1.5.0-B122 | 修改 | 0.896x | bun-only (npm 注册表客户端) |
| `src/install/pnpm.cp` | `src/install/pnpm.rs` | 1.5.0-B122 | 修改 | 0.825x | bun-only (pnpm 锁文件迁移) |
| `src/install/isolated_install.cp` | `src/install/isolated_install.rs` | 1.5.0-B122 | 修改 | 0.928x | bun-only (隔离安装管线) |
| `src/install/prune.cp` | `src/install/prune.rs` | 1.5.0-B122 | 修改 | 0.681x | bun-only (依赖树裁剪) |
| `src/install/repository.cp` | `src/install/repository.rs` | 1.5.0-B122 | 修改 | 2.159x | bun-only (Git 仓库依赖) |
| `src/install/resolution.cp` | `src/install/resolution.rs` | 1.5.0-B122 | 修改 | 0.575x | decouple (依赖解析结果) |
| `src/install/resolvers/folder_resolver.cp` | `src/install/resolvers/folder_resolver.rs` | 1.5.0-B122 | 修改 | 1.068x | bun-only (本地目录依赖解析) |
| `src/install/update_scope.cp` | `src/install/update_scope.rs` | 1.5.0-B122 | 修改 | 1.004x | bun-only (更新范围判定) |
| `src/install/update_transitive.cp` | `src/install/update_transitive.rs` | 1.5.0-B123 | 修改 | 0.914x | bun-only (传递依赖更新) |
| `src/install/windows-shim/BinLinkingShim.cp` | `src/install/windows-shim/BinLinkingShim.rs` | 1.5.0-B123 | 修改 | 0.731x | standalone (Windows Bin Shim) |
| `src/install/windows-shim/bun_shim_impl.cp` | `src/install/windows-shim/bun_shim_impl.rs` | 1.5.0-B123 | 修改 | 1.156x | bun-only (Windows Shim 实现) |
| `src/install/yarn.cp` | `src/install/yarn.rs` | 1.5.0-B123 | 修改 | 2.057x | bun-only (Yarn 锁文件解析) |
| `src/bun.js.cp` | `src/bun.js.rs` | 1.5.0-B123 | 修改 | 27.308x | bun-only (Bun.js 入口桥接) |
| `src/bundler_jsc/analyze_jsc.cp` | `src/bundler_jsc/analyze_jsc.rs` | 1.5.0-B123 | 修改 | 0.368x | bun-only (Bundler 分析桥接) |
| `src/clap/args.cp` | `src/clap/args.rs` | 1.5.0-B123 | 修改 | 2.587x | decouple (CLI 参数迭代器) |
| `src/clap/comptime.cp` | `src/clap/comptime.rs` | 1.5.0-B123 | 修改 | 0.313x | decouple (CLI 编译期解析) |
| `src/clap/streaming.cp` | `src/clap/streaming.rs` | 1.5.0-B123 | 修改 | 0.192x | decouple (CLI 流式解析) |
| `src/css_jsc/color_js.cp` | `src/css_jsc/color_js.rs` | 1.5.0-B123 | 修改 | 0.965x | bun-only (Bun.color JSC 桥接) |
| `src/css_jsc/css_internals.cp` | `src/css_jsc/css_internals.rs` | 1.5.0-B124 | 修改 | 1.218x | bun-only (CSS 内部测试桥接) |
| `src/http_jsc/fetch_enums_jsc.cp` | `src/http_jsc/fetch_enums_jsc.rs` | 1.5.0-B124 | 修改 | 0.581x | bun-only (Fetch 枚举桥接) |
| `src/http_jsc/headers_jsc.cp` | `src/http_jsc/headers_jsc.rs` | 1.5.0-B124 | 修改 | 0.612x | bun-only (Headers JSC 桥接) |
| `src/http_jsc/method_jsc.cp` | `src/http_jsc/method_jsc.rs` | 1.5.0-B124 | 修改 | 0.188x | bun-only (HTTP Method 桥接) |
| `src/install_jsc/hosted_git_info_jsc.cp` | `src/install_jsc/hosted_git_info_jsc.rs` | 1.5.0-B124 | 修改 | 1.943x | bun-only (Git 托管信息桥接) |
| `src/install_jsc/ini_jsc.cp` | `src/install_jsc/ini_jsc.rs` | 1.5.0-B124 | 修改 | 0.642x | bun-only (INI 解析桥接) |
| `src/install_jsc/install_binding.cp` | `src/install_jsc/install_binding.rs` | 1.5.0-B124 | 修改 | 0.974x | bun-only (Install 绑定) |
| `src/install_jsc/npm_jsc.cp` | `src/install_jsc/npm_jsc.rs` | 1.5.0-B124 | 修改 | 1.619x | bun-only (npm JSC 桥接) |
| `src/install_types/NodeLinker.cp` | `src/install_types/NodeLinker.rs` | 1.5.0-B124 | 修改 | 0.065x | decouple (NodeLinker 枚举) |
| `src/js_parser_jsc/Macro.cp` | `src/js_parser_jsc/Macro.rs` | 1.5.0-B124 | 修改 | 0.901x | bun-only (JS 编译期 Macro) |
| `src/js_parser_jsc/expr_jsc.cp` | `src/js_parser_jsc/expr_jsc.rs` | 1.5.0-B125 | 修改 | 0.431x | bun-only (JSON/Expr JSC 桥接) |
| `src/perf/system_timer.cp` | `src/perf/system_timer.rs` | 1.5.0-B125 | 修改 | 0.600x | standalone (系统高精度计时器) |
| `src/semver_jsc/SemverObject.cp` | `src/semver_jsc/SemverObject.rs` | 1.5.0-B125 | 修改 | 2.452x | bun-only (Bun.semver JSC 桥接) |
| `src/sys_jsc/error_jsc.cp` | `src/sys_jsc/error_jsc.rs` | 1.5.0-B125 | 修改 | 0.768x | bun-only (系统错误 JSC 桥接) |
| `src/boringssl_sys/boringssl.cp` | `src/boringssl_sys/boringssl.rs` | 1.5.0-B125 | 修改 | 16.061x | standalone (BoringSSL C-FFI) |
| `src/js_parser/lexer.cp` | `src/js_parser/lexer.rs` | 1.5.0-B125 | 修改 | 1.027x | decouple (JS/TS 词法分析器) |
| `src/js_parser/parser.cp` | `src/js_parser/parser.rs` | 1.5.0-B125 | 修改 | 0.737x | decouple (JS/TS 语法分析器) |
| `src/js_printer/renamer.cp` | `src/js_printer/renamer.rs` | 1.5.0-B125 | 修改 | 0.764x | decouple (JS 标识符重命名器) |
| `src/resolver/package_json.cp` | `src/resolver/package_json.rs` | 1.5.0-B125 | 修改 | 1.067x | decouple (package.json 解析) |
| `src/standalone_graph/StandaloneModuleGraph.cp` | `src/standalone_graph/StandaloneModuleGraph.rs` | 1.5.0-B125 | 修改 | 0.462x | bun-only (单文件可执行模块图) |
| `src/resolve_builtins/HardcodedModule.cp` | `src/resolve_builtins/HardcodedModule.rs` | 1.5.0-B126 | 修改 | 0.515x | decouple (内置模块注册表) |
| `src/shell_parser/braces.cp` | `src/shell_parser/braces.rs` | 1.5.0-B126 | 修改 | 0.668x | decouple (Shell 花括号展开) |
| `src/simdutf_sys/simdutf.cp` | `src/simdutf_sys/simdutf.rs` | 1.5.0-B126 | 修改 | 1.129x | standalone (simdutf FFI 封装) |
| `src/sourcemap_jsc/CodeCoverage.cp` | `src/sourcemap_jsc/CodeCoverage.rs` | 1.5.0-B126 | 修改 | 0.840x | bun-only (代码覆盖率桥接) |
| `src/sourcemap_jsc/internal_jsc.cp` | `src/sourcemap_jsc/internal_jsc.rs` | 1.5.0-B126 | 修改 | 1.127x | bun-only (内部 SourceMap 桥接) |
| `src/sys_jsc/fd_jsc.cp` | `src/sys_jsc/fd_jsc.rs` | 1.5.0-B126 | 修改 | 0.721x | bun-only (文件描述符 JSC 桥接) |
| `src/tcc_sys/tcc.cp` | `src/tcc_sys/tcc.rs` | 1.5.0-B126 | 修改 | 0.979x | standalone (TinyCC FFI 封装) |
| `src/text_diff/bit_rows.cp` | `src/text_diff/bit_rows.rs` | 1.5.0-B126 | 修改 | 1.234x | standalone (文本 Diff 位矩阵) |
| `src/text_diff/lines.cp` | `src/text_diff/lines.rs` | 1.5.0-B126 | 修改 | 1.315x | standalone (文本行 Diff) |
| `src/text_diff/patch.cp` | `src/text_diff/patch.rs` | 1.5.0-B126 | 修改 | 1.945x | standalone (Unified Patch 生成) |
| `src/text_diff/tokens.cp` | `src/text_diff/tokens.rs` | 1.5.0-B127 | 修改 | 0.946x | standalone (文本 Token Diff) |
| `src/valkey/valkey_protocol.cp` | `src/valkey/valkey_protocol.rs` | 1.5.0-B127 | 修改 | 1.050x | standalone (Valkey RESP 协议) |
| `src/windows_sys/externs.cp` | `src/windows_sys/externs.rs` | 1.5.0-B127 | 修改 | 0.083x | standalone (Win32/NT FFI) |
| `src/runtime/webcore/ArrayBufferSink.cp` | `src/runtime/webcore/ArrayBufferSink.rs` | 1.5.0-B127 | 修改 | 1.722x | bun-only (ArrayBufferSink) |
| `src/runtime/webcore/ByteBlobLoader.cp` | `src/runtime/webcore/ByteBlobLoader.rs` | 1.5.0-B127 | 修改 | 0.968x | bun-only (字节 Blob 加载器) |
| `src/runtime/webcore/CookieMap.cp` | `src/runtime/webcore/CookieMap.rs` | 1.5.0-B127 | 修改 | 0.039x | bun-only (CookieMap 桥接) |
| `src/runtime/webcore/Crypto.cp` | `src/runtime/webcore/Crypto.rs` | 1.5.0-B127 | 修改 | 1.374x | bun-only (WebCrypto 入口) |
| `src/runtime/webcore/EncodingLabel.cp` | `src/runtime/webcore/EncodingLabel.rs` | 1.5.0-B127 | 修改 | 0.361x | standalone (WHATWG 编码标签) |
| `src/runtime/webcore/ObjectURLRegistry.cp` | `src/runtime/webcore/ObjectURLRegistry.rs` | 1.5.0-B127 | 修改 | 1.444x | bun-only (Blob URL 注册表) |
| `src/runtime/webcore/TextDecoder.cp` | `src/runtime/webcore/TextDecoder.rs` | 1.5.0-B127 | 修改 | 0.729x | bun-only (Web TextDecoder) |
| `src/runtime/webcore/TextEncoder.cp` | `src/runtime/webcore/TextEncoder.rs` | 1.5.0-B128 | 修改 | 2.430x | bun-only (Web TextEncoder) |
| `src/runtime/webcore/TextEncoderStreamEncoder.cp` | `src/runtime/webcore/TextEncoderStreamEncoder.rs` | 1.5.0-B128 | 修改 | 0.707x | bun-only (流式 UTF-8 编码器) |
| `src/runtime/webcore/blob/Store.cp` | `src/runtime/webcore/blob/Store.rs` | 1.5.0-B128 | 修改 | 2.358x | bun-only (Blob 存储后端) |
| `src/runtime/webcore/blob/copy_file.cp` | `src/runtime/webcore/blob/copy_file.rs` | 1.5.0-B128 | 修改 | 2.265x | bun-only (Blob 异步拷贝) |
| `src/runtime/webcore/blob/read_file.cp` | `src/runtime/webcore/blob/read_file.rs` | 1.5.0-B128 | 修改 | 2.589x | bun-only (Blob 异步读文件) |
| `src/runtime/webcore/blob/write_file.cp` | `src/runtime/webcore/blob/write_file.rs` | 1.5.0-B128 | 修改 | 2.963x | bun-only (Blob 异步写文件) |
| `src/runtime/webcore/encoding.cp` | `src/runtime/webcore/encoding.rs` | 1.5.0-B128 | 修改 | 0.780x | decouple (字符集编解码) |
| `src/runtime/webcore/fetch/compress_body.cp` | `src/runtime/webcore/fetch/compress_body.rs` | 1.5.0-B128 | 修改 | 0.969x | decouple (Fetch 请求体压缩) |
| `src/runtime/webcore/prompt.cp` | `src/runtime/webcore/prompt.rs` | 1.5.0-B128 | 修改 | 0.855x | bun-only (alert/prompt/confirm) |
| `src/runtime/webcore/s3/credentials_jsc.cp` | `src/runtime/webcore/s3/credentials_jsc.rs` | 1.5.0-B128 | 修改 | 1.023x | bun-only (S3 凭据 JSC 桥接) |
| `src/runtime/webcore/s3/error_jsc.cp` | `src/runtime/webcore/s3/error_jsc.rs` | 1.5.0-B129 | 修改 | 0.378x | bun-only (S3 错误 JSC 桥接) |
| `src/runtime/webcore/Blob.cp` | `src/runtime/webcore/Blob.rs` | 1.5.0-B129 | 修改 | 0.913x | bun-only (Web Blob / Bun.file) |
| `src/runtime/webcore/Body.cp` | `src/runtime/webcore/Body.rs` | 1.5.0-B129 | 修改 | 1.280x | bun-only (Fetch Body 混入) |
| `src/runtime/webcore/fetch.cp` | `src/runtime/webcore/fetch.rs` | 1.5.0-B129 | 修改 | 1.033x | bun-only (Fetch API 核心) |
| `src/runtime/webcore/fetch/FetchTasklet.cp` | `src/runtime/webcore/fetch/FetchTasklet.rs` | 1.5.0-B129 | 修改 | 0.643x | bun-only (Fetch 异步任务) |
| `src/runtime/webcore/streams.cp` | `src/runtime/webcore/streams.rs` | 1.5.0-B129 | 修改 | 0.857x | bun-only (Web Streams 核心) |
| `src/runtime/webcore.cp` | `src/runtime/webcore.rs` | 1.5.0-B129 | 修改 | 0.374x | bun-only (WebCore 导出入口) |
| `src/runtime/webcore/FileReader.cp` | `src/runtime/webcore/FileReader.rs` | 1.5.0-B129 | 修改 | 0.740x | bun-only (Web FileReader) |
| `src/runtime/webcore/FileSink.cp` | `src/runtime/webcore/FileSink.rs` | 1.5.0-B129 | 修改 | 0.586x | bun-only (文件流写入器) |
| `src/runtime/webcore/FormData.cp` | `src/runtime/webcore/FormData.rs` | 1.5.0-B129 | 修改 | 1.165x | bun-only (Web FormData) |
| `src/runtime/webcore/ReadableStream.cp` | `src/runtime/webcore/ReadableStream.rs` | 1.5.0-B130 | 修改 | 0.806x | bun-only (Web ReadableStream) |
| `src/runtime/webcore/Request.cp` | `src/runtime/webcore/Request.rs` | 1.5.0-B130 | 修改 | 1.159x | bun-only (Web Request) |
| `src/runtime/webcore/Response.cp` | `src/runtime/webcore/Response.rs` | 1.5.0-B130 | 修改 | 0.930x | bun-only (Web Response) |
| `src/runtime/webcore/S3Client.cp` | `src/runtime/webcore/S3Client.rs` | 1.5.0-B130 | 修改 | 0.539x | bun-only (Bun.S3Client) |
| `src/runtime/webcore/S3File.cp` | `src/runtime/webcore/S3File.rs` | 1.5.0-B130 | 修改 | 1.349x | bun-only (S3File 封装) |
| `src/runtime/webcore/Sink.cp` | `src/runtime/webcore/Sink.rs` | 1.5.0-B130 | 修改 | 0.803x | bun-only (流式写入抽象) |
| `src/runtime/webcore/fetch/FetchSession.cp` | `src/runtime/webcore/fetch/FetchSession.rs` | 1.5.0-B130 | 修改 | 1.056x | bun-only (Fetch 会话管理) |
| `src/runtime/webcore/s3/client.cp` | `src/runtime/webcore/s3/client.rs` | 1.5.0-B130 | 修改 | 1.261x | bun-only (S3 客户端实现) |
| `src/runtime/webcore/s3/download_stream.cp` | `src/runtime/webcore/s3/download_stream.rs` | 1.5.0-B130 | 修改 | 0.951x | bun-only (S3 下载流) |
| `src/runtime/webcore/s3/multipart.cp` | `src/runtime/webcore/s3/multipart.rs` | 1.5.0-B130 | 修改 | 1.773x | bun-only (S3 分片上传) |
| `src/runtime/webcore/s3/simple_request.cp` | `src/runtime/webcore/s3/simple_request.rs` | 1.5.0-B131 | 修改 | 0.834x | bun-only (S3 简单请求) |
| `src/runtime/webcore/s3/xml_response.cp` | `src/runtime/webcore/s3/xml_response.rs` | 1.5.0-B131 | 修改 | 1.139x | decouple (S3 XML 响应解析) |
| `src/runtime/crypto/CryptoHasher.cp` | `src/runtime/crypto/CryptoHasher.rs` | 1.5.0-B131 | 修改 | 1.442x | bun-only (Bun.CryptoHasher) |
| `src/runtime/crypto/EVP.cp` | `src/runtime/crypto/EVP.rs` | 1.5.0-B131 | 修改 | 0.919x | decouple (BoringSSL EVP 摘要) |
| `src/runtime/crypto/HMAC.cp` | `src/runtime/crypto/HMAC.rs` | 1.5.0-B131 | 修改 | 0.788x | decouple (BoringSSL HMAC) |
| `src/runtime/crypto/PBKDF2.cp` | `src/runtime/crypto/PBKDF2.rs` | 1.5.0-B131 | 修改 | 1.763x | bun-only (PBKDF2 密钥派生) |
| `src/runtime/crypto/PasswordObject.cp` | `src/runtime/crypto/PasswordObject.rs` | 1.5.0-B131 | 修改 | 1.504x | bun-only (Bun.password Argon2/bcrypt) |
| `src/runtime/crypto/boringssl_jsc.cp` | `src/runtime/crypto/boringssl_jsc.rs` | 1.5.0-B131 | 修改 | 0.236x | bun-only (BoringSSL 错误桥接) |
| `src/runtime/timer/DateHeaderTimer.cp` | `src/runtime/timer/DateHeaderTimer.rs` | 1.5.0-B131 | 修改 | 1.622x | bun-only (HTTP Date 头定时器) |
| `src/runtime/timer/ImmediateObject.cp` | `src/runtime/timer/ImmediateObject.rs` | 1.5.0-B131 | 修改 | 0.573x | bun-only (setImmediate 对象) |
| `src/runtime/timer/TimeoutObject.cp` | `src/runtime/timer/TimeoutObject.rs` | 1.5.0-B132 | 修改 | 0.444x | bun-only (setTimeout/setInterval 对象) |
| `src/runtime/timer/Timer.cp` | `src/runtime/timer/Timer.rs` | 1.5.0-B132 | 修改 | 1.481x | bun-only (定时器调度核心) |
| `src/runtime/timer/WTFTimer.cp` | `src/runtime/timer/WTFTimer.rs` | 1.5.0-B132 | 修改 | 0.662x | bun-only (WTF 定时器桥接) |
| `src/runtime/ffi/FFIObject.cp` | `src/runtime/ffi/FFIObject.rs` | 1.5.0-B132 | 修改 | 1.051x | bun-only (bun:ffi FFIObject) |
| `src/runtime/webview/ChromeProcess.cp` | `src/runtime/webview/ChromeProcess.rs` | 1.5.0-B132 | 修改 | 0.580x | bun-only (WebView Chrome 进程) |
| `src/runtime/webview/HostProcess.cp` | `src/runtime/webview/HostProcess.rs` | 1.5.0-B132 | 修改 | 0.806x | bun-only (WebView 宿主进程) |
| `src/runtime/valkey_jsc/js_valkey.cp` | `src/runtime/valkey_jsc/js_valkey.rs` | 1.5.0-B132 | 修改 | 1.152x | bun-only (Bun.redis JS 客户端) |
| `src/runtime/valkey_jsc/js_valkey_functions.cp` | `src/runtime/valkey_jsc/js_valkey_functions.rs` | 1.5.0-B132 | 修改 | 1.218x | bun-only (Valkey 命令函数绑定) |
| `src/runtime/valkey_jsc/protocol_jsc.cp` | `src/runtime/valkey_jsc/protocol_jsc.rs` | 1.5.0-B132 | 修改 | 0.951x | bun-only (Valkey 协议 JSC 桥接) |
| `src/runtime/valkey_jsc/valkey.cp` | `src/runtime/valkey_jsc/valkey.rs` | 1.5.0-B132 | 修改 | 9.290x | bun-only (Valkey 客户端连接核心) |
| `src/runtime/api.cp` | `src/runtime/api.rs` | 1.5.0-B133 | 修改 | 0.416x | bun-only (Runtime API 导出入口) |
| `src/runtime/node.cp` | `src/runtime/node.rs` | 1.5.0-B133 | 修改 | 2.438x | bun-only (Node 兼容层导出入口) |
| `src/runtime/dns_jsc/dns.cp` | `src/runtime/dns_jsc/dns.rs` | 1.5.0-B133 | 修改 | 1.498x | bun-only (node:dns JSC 绑定) |
| `src/runtime/dns_jsc/options_jsc.cp` | `src/runtime/dns_jsc/options_jsc.rs` | 1.5.0-B133 | 修改 | 1.688x | bun-only (DNS 选项 JSC 桥接) |
| `src/runtime/image/Image.cp` | `src/runtime/image/Image.rs` | 1.5.0-B133 | 修改 | 0.714x | bun-only (Bun.Image 核心) |
| `src/runtime/image/backend_coregraphics.cp` | `src/runtime/image/backend_coregraphics.rs` | 1.5.0-B133 | 修改 | 0.497x | bun-only (macOS CoreGraphics 后端) |
| `src/runtime/image/backend_wic.cp` | `src/runtime/image/backend_wic.rs` | 1.5.0-B133 | 修改 | 0.633x | bun-only (Windows WIC 后端) |
| `src/runtime/image/codec_bmp.cp` | `src/runtime/image/codec_bmp.rs` | 1.5.0-B133 | 修改 | 0.840x | decouple (BMP 编解码) |
| `src/runtime/image/codec_jpeg.cp` | `src/runtime/image/codec_jpeg.rs` | 1.5.0-B133 | 修改 | 1.925x | bun-only (JPEG TurboJPEG 编解码) |
| `src/runtime/image/codec_png.cp` | `src/runtime/image/codec_png.rs` | 1.5.0-B133 | 修改 | 3.040x | bun-only (PNG libspng 编解码) |
| `src/runtime/image/codec_webp.cp` | `src/runtime/image/codec_webp.rs` | 1.5.0-B134 | 修改 | 3.647x | bun-only (WebP libwebp 编解码) |
| `src/runtime/image/codecs.cp` | `src/runtime/image/codecs.rs` | 1.5.0-B134 | 修改 | 0.738x | bun-only (图像编解码统一接口) |
| `src/runtime/image/exif.cp` | `src/runtime/image/exif.rs` | 1.5.0-B134 | 修改 | 0.670x | decouple (EXIF 方向与元数据) |
| `src/runtime/image/quantize.cp` | `src/runtime/image/quantize.rs` | 1.5.0-B134 | 修改 | 1.066x | decouple (图像色彩量化) |
| `src/runtime/image/thumbhash.cp` | `src/runtime/image/thumbhash.rs` | 1.5.0-B134 | 修改 | 0.831x | standalone (ThumbHash 编解码) |
| `src/runtime/socket/Handlers.cp` | `src/runtime/socket/Handlers.rs` | 1.5.0-B134 | 修改 | 0.602x | bun-only (Socket 事件处理器) |
| `src/runtime/socket/JSSocketHandlers.cp` | `src/runtime/socket/JSSocketHandlers.rs` | 1.5.0-B134 | 修改 | 0.626x | bun-only (JS Socket 回调表) |
| `src/runtime/socket/Listener.cp` | `src/runtime/socket/Listener.rs` | 1.5.0-B134 | 修改 | 1.030x | bun-only (TCP/TLS 监听器) |
| `src/runtime/socket/SSLConfig.cp` | `src/runtime/socket/SSLConfig.rs` | 1.5.0-B134 | 修改 | 1.438x | bun-only (TLS SSLConfig 注册表) |
| `src/runtime/socket/SocketAddress.cp` | `src/runtime/socket/SocketAddress.rs` | 1.5.0-B134 | 修改 | 0.692x | decouple (Socket 地址解析) |
| `src/runtime/socket/UpgradedDuplex.cp` | `src/runtime/socket/UpgradedDuplex.rs` | 1.5.0-B135 | 修改 | 0.758x | bun-only (升级双工 Socket) |
| `src/runtime/socket/WindowsNamedPipe.cp` | `src/runtime/socket/WindowsNamedPipe.rs` | 1.5.0-B135 | 修改 | 0.823x | bun-only (Windows 命名管道) |
| `src/runtime/socket/tls_socket_functions.cp` | `src/runtime/socket/tls_socket_functions.rs` | 1.5.0-B135 | 修改 | 0.775x | bun-only (TLS Socket 函数) |
| `src/runtime/socket/udp_socket.cp` | `src/runtime/socket/udp_socket.rs` | 1.5.0-B135 | 修改 | 0.640x | bun-only (Bun.udpSocket) |
| `src/runtime/socket/uws_dispatch.cp` | `src/runtime/socket/uws_dispatch.rs` | 1.5.0-B135 | 修改 | 0.402x | bun-only (uWS 事件分发) |
| `src/runtime/socket/uws_handlers.cp` | `src/runtime/socket/uws_handlers.rs` | 1.5.0-B135 | 修改 | 4.507x | bun-only (uWS 监听器处理器) |
| `src/runtime/socket/uws_jsc.cp` | `src/runtime/socket/uws_jsc.rs` | 1.5.0-B135 | 修改 | 0.681x | bun-only (uWS JSC 桥接) |
| `src/runtime/server/AnyRequestContext.cp` | `src/runtime/server/AnyRequestContext.rs` | 1.5.0-B135 | 修改 | 0.379x | bun-only (HTTP 请求上下文抽象) |
| `src/runtime/server/DevErrorPage.cp` | `src/runtime/server/DevErrorPage.rs` | 1.5.0-B135 | 修改 | 0.950x | bun-only (开发错误页渲染) |
| `src/runtime/server/DirectoryRoute.cp` | `src/runtime/server/DirectoryRoute.rs` | 1.5.0-B135 | 修改 | 1.167x | bun-only (目录路由服务) |
| `src/runtime/server/FileResponseStream.cp` | `src/runtime/server/FileResponseStream.rs` | 1.5.0-B136 | 修改 | 0.824x | bun-only (文件响应流) |
| `src/runtime/server/FileRoute.cp` | `src/runtime/server/FileRoute.rs` | 1.5.0-B136 | 修改 | 0.842x | bun-only (静态文件路由) |
| `src/runtime/server/RangeRequest.cp` | `src/runtime/server/RangeRequest.rs` | 1.5.0-B136 | 修改 | 0.386x | decouple (HTTP Range 解析) |
| `src/runtime/server/HTMLBundle.cp` | `src/runtime/server/HTMLBundle.rs` | 1.5.0-B136 | 修改 | 0.879x | bun-only (HTMLBundle 路由) |
| `src/runtime/server/NodeHTTPResponse.cp` | `src/runtime/server/NodeHTTPResponse.rs` | 1.5.0-B136 | 修改 | 0.494x | bun-only (node:http 响应桥接) |
| `src/runtime/server/RequestContext.cp` | `src/runtime/server/RequestContext.rs` | 1.5.0-B136 | 修改 | 0.764x | bun-only (Bun.serve 请求上下文) |
| `src/runtime/server/ServerConfig.cp` | `src/runtime/server/ServerConfig.rs` | 1.5.0-B136 | 修改 | 0.900x | bun-only (Bun.serve 配置解析) |
| `src/runtime/server/ServerWebSocket.cp` | `src/runtime/server/ServerWebSocket.rs` | 1.5.0-B136 | 修改 | 1.040x | bun-only (服务端 WebSocket) |
| `src/runtime/server/StaticRoute.cp` | `src/runtime/server/StaticRoute.rs` | 1.5.0-B136 | 修改 | 1.077x | bun-only (静态内存路由) |
| `src/runtime/server/WebSocketServerContext.cp` | `src/runtime/server/WebSocketServerContext.rs` | 1.5.0-B136 | 修改 | 0.850x | bun-only (WebSocket 服务端上下文) |
| `src/runtime/node/Stat.cp` | `src/runtime/node/Stat.rs` | 1.5.0-B137 | 修改 | 1.043x | bun-only (node:fs Stats) |
| `src/runtime/node/StatFS.cp` | `src/runtime/node/StatFS.rs` | 1.5.0-B137 | 修改 | 0.844x | bun-only (node:fs StatFS) |
| `src/runtime/node/assert/myers_diff.cp` | `src/runtime/node/assert/myers_diff.rs` | 1.5.0-B137 | 修改 | 0.899x | standalone (node:assert Myers Diff) |
| `src/runtime/node/buffer.cp` | `src/runtime/node/buffer.rs` | 1.5.0-B137 | 修改 | 0.942x | bun-only (node:buffer 底层辅助) |
| `src/runtime/node/memory_pressure.cp` | `src/runtime/node/memory_pressure.rs` | 1.5.0-B137 | 修改 | 0.606x | bun-only (内存压力监听) |
| `src/runtime/node/net/BlockList.cp` | `src/runtime/node/net/BlockList.rs` | 1.5.0-B137 | 修改 | 0.981x | bun-only (node:net BlockList) |
| `src/runtime/node/time_like.cp` | `src/runtime/node/time_like.rs` | 1.5.0-B137 | 修改 | 1.045x | bun-only (node:fs TimeLike) |
| `src/runtime/node/util/parse_args_utils.cp` | `src/runtime/node/util/parse_args_utils.rs` | 1.5.0-B137 | 修改 | 0.680x | decouple (parseArgs 词法辅助) |
| `src/runtime/node/fs_events.cp` | `src/runtime/node/fs_events.rs` | 1.5.0-B137 | 修改 | 1.018x | bun-only (macOS FSEvents 监听) |
| `src/runtime/node/node_cluster_binding.cp` | `src/runtime/node/node_cluster_binding.rs` | 1.5.0-B137 | 修改 | 0.541x | bun-only (node:cluster 绑定) |
| `src/runtime/node/node_crypto_binding.cp` | `src/runtime/node/node_crypto_binding.rs` | 1.5.0-B138 | 修改 | 0.802x | bun-only (node:crypto 绑定) |
| `src/runtime/node/node_fs_binding.cp` | `src/runtime/node/node_fs_binding.rs` | 1.5.0-B138 | 修改 | 0.475x | bun-only (node:fs 绑定) |
| `src/runtime/node/node_fs_stat_watcher.cp` | `src/runtime/node/node_fs_stat_watcher.rs` | 1.5.0-B138 | 修改 | 0.775x | bun-only (fs.watchFile 监听) |
| `src/runtime/node/node_fs_watcher.cp` | `src/runtime/node/node_fs_watcher.rs` | 1.5.0-B138 | 修改 | 1.072x | bun-only (fs.watch 监听) |
| `src/runtime/node/node_http_binding.cp` | `src/runtime/node/node_http_binding.rs` | 1.5.0-B138 | 修改 | 0.259x | bun-only (node:http 绑定) |
| `src/runtime/node/node_net_binding.cp` | `src/runtime/node/node_net_binding.rs` | 1.5.0-B138 | 修改 | 2.925x | bun-only (node:net 绑定) |
| `src/runtime/node/node_os.cp` | `src/runtime/node/node_os.rs` | 1.5.0-B138 | 修改 | 1.095x | bun-only (node:os 模块) |
| `src/runtime/node/node_process.cp` | `src/runtime/node/node_process.rs` | 1.5.0-B138 | 修改 | 0.673x | bun-only (node:process 绑定) |
| `src/runtime/node/node_quic_binding.cp` | `src/runtime/node/node_quic_binding.rs` | 1.5.0-B138 | 修改 | 0.687x | bun-only (node:quic 绑定) |
| `src/runtime/node/node_util_binding.cp` | `src/runtime/node/node_util_binding.rs` | 1.5.0-B138 | 修改 | 0.898x | bun-only (node:util 绑定) |
| `src/runtime/node/node_zlib_binding.cp` | `src/runtime/node/node_zlib_binding.rs` | 1.5.0-B139 | 修改 | 0.342x | bun-only (node:zlib 绑定) |
| `src/runtime/node/util/validators.cp` | `src/runtime/node/util/validators.rs` | 1.5.0-B139 | 修改 | 0.755x | bun-only (node:util 参数校验) |
| `src/runtime/node/win_watcher.cp` | `src/runtime/node/win_watcher.rs` | 1.5.0-B139 | 修改 | 1.245x | bun-only (Windows 文件监听) |
| `src/runtime/node/node_fs.cp` | `src/runtime/node/node_fs.rs` | 1.5.0-B139 | 修改 | 0.918x | bun-only (node:fs 核心实现) |
| `src/runtime/api/Archive.cp` | `src/runtime/api/Archive.rs` | 1.5.0-B139 | 修改 | 0.534x | bun-only (Bun.Archive) |
| `src/runtime/api/BunObject.cp` | `src/runtime/api/BunObject.rs` | 1.5.0-B139 | 修改 | 1.284x | bun-only (Bun 全局对象) |
| `src/runtime/api/DiffObject.cp` | `src/runtime/api/DiffObject.rs` | 1.5.0-B139 | 修改 | 1.611x | bun-only (Bun.diff) |
| `src/runtime/api/JSON5Object.cp` | `src/runtime/api/JSON5Object.rs` | 1.5.0-B139 | 修改 | 1.200x | bun-only (Bun.JSON5) |
| `src/runtime/api/JSONCObject.cp` | `src/runtime/api/JSONCObject.rs` | 1.5.0-B139 | 修改 | 1.032x | bun-only (Bun.JSONC) |
| `src/runtime/api/JSTranspiler.cp` | `src/runtime/api/JSTranspiler.rs` | 1.5.0-B139 | 修改 | 1.024x | bun-only (Bun.Transpiler) |
| `src/runtime/api/MarkdownObject.cp` | `src/runtime/api/MarkdownObject.rs` | 1.5.0-B140 | 修改 | 0.869x | bun-only (Bun.markdown) |
| `src/runtime/api/NativePromiseContext.cp` | `src/runtime/api/NativePromiseContext.rs` | 1.5.0-B140 | 修改 | 0.651x | bun-only (原生 Promise 上下文) |
| `src/runtime/api/TOMLObject.cp` | `src/runtime/api/TOMLObject.rs` | 1.5.0-B140 | 修改 | 0.843x | bun-only (Bun.TOML) |
| `src/runtime/api/UnsafeObject.cp` | `src/runtime/api/UnsafeObject.rs` | 1.5.0-B140 | 修改 | 1.115x | bun-only (Bun.unsafe) |
| `src/runtime/api/XMLObject.cp` | `src/runtime/api/XMLObject.rs` | 1.5.0-B140 | 修改 | 0.861x | bun-only (Bun.XML) |
| `src/runtime/api/YAMLObject.cp` | `src/runtime/api/YAMLObject.rs` | 1.5.0-B140 | 修改 | 1.051x | bun-only (Bun.YAML) |
| `src/runtime/api/crash_handler_jsc.cp` | `src/runtime/api/crash_handler_jsc.rs` | 1.5.0-B140 | 修改 | 0.449x | bun-only (崩溃处理 JSC 桥接) |
| `src/runtime/api/filesystem_router.cp` | `src/runtime/api/filesystem_router.rs` | 1.5.0-B140 | 修改 | 1.790x | bun-only (Bun.FileSystemRouter) |
| `src/runtime/api/glob.cp` | `src/runtime/api/glob.rs` | 1.5.0-B140 | 修改 | 1.092x | bun-only (Bun.Glob) |
| `src/runtime/api/standalone_graph_jsc.cp` | `src/runtime/api/standalone_graph_jsc.rs` | 1.5.0-B140 | 修改 | 0.667x | bun-only (单文件模块图桥接) |
| `src/runtime/api/JSBundler.cp` | `src/runtime/api/JSBundler.rs` | 1.5.0-B141 | 修改 | 0.734x | bun-only (Bun.build 绑定) |
| `src/runtime/api/cron.cp` | `src/runtime/api/cron.rs` | 1.5.0-B141 | 修改 | 6.026x | bun-only (Bun.cron 调度器) |
| `src/runtime/api/html_rewriter.cp` | `src/runtime/api/html_rewriter.rs` | 1.5.0-B141 | 修改 | 1.097x | bun-only (HTMLRewriter) |
| `src/runtime/api/bun/SSLContextCache.cp` | `src/runtime/api/bun/SSLContextCache.rs` | 1.5.0-B141 | 修改 | 0.780x | bun-only (SSL 上下文缓存) |
| `src/runtime/api/bun/SecureContext.cp` | `src/runtime/api/bun/SecureContext.rs` | 1.5.0-B141 | 修改 | 0.350x | bun-only (TLS SecureContext) |
| `src/runtime/api/bun/Terminal.cp` | `src/runtime/api/bun/Terminal.rs` | 1.5.0-B141 | 修改 | 0.891x | bun-only (Bun.Terminal PTY) |
| `src/runtime/api/bun/h2/connection.cp` | `src/runtime/api/bun/h2/connection.rs` | 1.5.0-B141 | 修改 | 0.942x | bun-only (HTTP/2 连接管理) |
| `src/runtime/api/bun/h2/stream.cp` | `src/runtime/api/bun/h2/stream.rs` | 1.5.0-B141 | 修改 | 0.315x | standalone (HTTP/2 流类型) |
| `src/runtime/api/bun/h2_frame_parser.cp` | `src/runtime/api/bun/h2_frame_parser.rs` | 1.5.0-B141 | 修改 | 1.298x | standalone (HTTP/2 帧解析器) |
| `src/runtime/api/bun/js_bun_spawn_bindings.cp` | `src/runtime/api/bun/js_bun_spawn_bindings.rs` | 1.5.0-B141 | 修改 | 0.746x | bun-only (Bun.spawn 绑定) |
| `src/runtime/api/bun/spawn/stdio.cp` | `src/runtime/api/bun/spawn/stdio.rs` | 1.5.0-B142 | 修改 | 0.842x | bun-only (子进程 stdio 配置) |
| `src/runtime/api/bun/subprocess.cp` | `src/runtime/api/bun/subprocess.rs` | 1.5.0-B142 | 修改 | 0.937x | bun-only (Bun.Subprocess) |
| `src/runtime/api/bun/subprocess/Readable.cp` | `src/runtime/api/bun/subprocess/Readable.rs` | 1.5.0-B142 | 修改 | 1.295x | bun-only (子进程可读流) |
| `src/runtime/api/bun/subprocess/SubprocessPipeReader.cp` | `src/runtime/api/bun/subprocess/SubprocessPipeReader.rs` | 1.5.0-B142 | 修改 | 1.640x | bun-only (子进程管道读器) |
| `src/runtime/api/bun/subprocess/Writable.cp` | `src/runtime/api/bun/subprocess/Writable.rs` | 1.5.0-B142 | 修改 | 1.962x | bun-only (子进程可写流) |
| `src/runtime/api/bun/x509.cp` | `src/runtime/api/bun/x509.rs` | 1.5.0-B142 | 修改 | 2.353x | bun-only (X.509 证书桥接) |
| `src/runtime/node/path.cp` | `src/runtime/node/path.rs` | 1.5.0-B142 | 修改 | 3.019x | decouple (node:path 模块) |
| `src/runtime/node/path_watcher.cp` | `src/runtime/node/path_watcher.rs` | 1.5.0-B142 | 修改 | 0.895x | bun-only (跨平台路径监听) |
| `src/runtime/node/quic/endpoint.cp` | `src/runtime/node/quic/endpoint.rs` | 1.5.0-B142 | 修改 | 0.933x | bun-only (QUIC 端点) |
| `src/runtime/node/quic/session.cp` | `src/runtime/node/quic/session.rs` | 1.5.0-B142 | 修改 | 0.913x | bun-only (QUIC 会话) |
| `src/runtime/node/quic/stream.cp` | `src/runtime/node/quic/stream.rs` | 1.5.0-B143 | 修改 | 0.770x | bun-only (QUIC 流) |
| `src/runtime/node/quic/tls.cp` | `src/runtime/node/quic/tls.rs` | 1.5.0-B143 | 修改 | 1.102x | bun-only (QUIC TLS/SessionTicket) |
| `src/runtime/node/types.cp` | `src/runtime/node/types.rs` | 1.5.0-B143 | 修改 | 0.892x | bun-only (Node 公共类型) |
| `src/runtime/node/util/parse_args.cp` | `src/runtime/node/util/parse_args.rs` | 1.5.0-B143 | 修改 | 0.854x | bun-only (node:util parseArgs) |
| `src/runtime/node/zlib/NativeBrotli.cp` | `src/runtime/node/zlib/NativeBrotli.rs` | 1.5.0-B143 | 修改 | 0.761x | bun-only (node:zlib Brotli 绑定) |
| `src/runtime/node/zlib/NativeZlib.cp` | `src/runtime/node/zlib/NativeZlib.rs` | 1.5.0-B143 | 修改 | 0.731x | bun-only (node:zlib Zlib 绑定) |
| `src/runtime/node/zlib/NativeZstd.cp` | `src/runtime/node/zlib/NativeZstd.rs` | 1.5.0-B143 | 修改 | 0.619x | bun-only (node:zlib Zstd 绑定) |
| `src/aot/prelude/mod.cp` | `src/aot/prelude/mod.rs` | 1.5.0-B144 | 新增 | 1.000x | standalone (AOT 公共 Prelude) |
| `src/aot/statistics/limit_values.cp` | `src/aot/statistics/limit_values.rs` | 1.5.0-B144 | 新增 | 1.082x | standalone (AOT 统计限值) |
| `src/aot/standalone/engine_stubs.cp` | `src/aot/standalone/engine_stubs.rs` | 1.5.0-B144 | 新增 | 1.017x | bun-only (AOT 独立运行引擎桩) |
| `src/aot/interface/build.cp` | `src/aot/interface/build.rs` | 1.5.0-B144 | 新增 | 1.088x | standalone (AOT 构建接口) |
| `src/aot/interface/builtins.cp` | `src/aot/interface/builtins.rs` | 1.5.0-B144 | 新增 | 2.000x | standalone (AOT 内置表接口) |
| `src/aot/interface/compile.cp` | `src/aot/interface/compile.rs` | 1.5.0-B144 | 新增 | 1.125x | standalone (AOT 编译接口) |
| `src/aot/interface/diagnostics.cp` | `src/aot/interface/diagnostics.rs` | 1.5.0-B144 | 新增 | 1.400x | standalone (AOT 诊断接口) |
| `src/aot/interface/engine.cp` | `src/aot/interface/engine.rs` | 1.5.0-B144 | 新增 | 1.103x | decouple (AOT 引擎接口) |
| `src/aot/interface/generated.cp` | `src/aot/interface/generated.rs` | 1.5.0-B144 | 新增 | 1.750x | standalone (AOT 生成表接口) |
| `src/aot/interface/ir.cp` | `src/aot/interface/ir.rs` | 1.5.0-B144 | 新增 | 1.200x | standalone (AOT IR 接口) |
| `src/aot/interface/lib.cp` | `src/aot/interface/lib.rs` | 1.5.0-B145 | 新增 | 1.160x | standalone (AOT 接口主入口) |
| `src/aot/interface/linked.cp` | `src/aot/interface/linked.rs` | 1.5.0-B145 | 新增 | 1.196x | decouple (AOT 链接产物接口) |
| `src/aot/interface/load.cp` | `src/aot/interface/load.rs` | 1.5.0-B145 | 新增 | 1.300x | standalone (AOT 加载接口) |
| `src/aot/interface/opaque.cp` | `src/aot/interface/opaque.rs` | 1.5.0-B145 | 新增 | 1.235x | standalone (AOT 不透明句柄接口) |
| `src/aot/interface/report.cp` | `src/aot/interface/report.rs` | 1.5.0-B145 | 新增 | 1.080x | standalone (AOT 报告接口) |
| `src/aot/interface/statistics.cp` | `src/aot/interface/statistics.rs` | 1.5.0-B145 | 新增 | 1.200x | standalone (AOT 统计接口) |
| `src/aot/ir/generated.cp` | `src/aot/ir/generated.rs` | 1.5.0-B145 | 新增 | 0.818x | standalone (AOT IR 生成表) |
| `src/aot/ir/limits.cp` | `src/aot/ir/limits.rs` | 1.5.0-B145 | 新增 | 0.900x | standalone (AOT IR 限值常量) |
| `src/aot/ir/type_constants.cp` | `src/aot/ir/type_constants.rs` | 1.5.0-B145 | 新增 | 1.167x | standalone (AOT IR 类型常量) |
| `src/aot/ir/wtf8.cp` | `src/aot/ir/wtf8.rs` | 1.5.0-B145 | 新增 | 1.188x | standalone (AOT IR WTF-8 编解码) |
| `src/aot/ir/ids.cp` | `src/aot/ir/ids.rs` | 1.5.0-B146 | 新增 | 0.539x | standalone (AOT IR 强类型 ID) |
| `src/aot/ir/name_class.cp` | `src/aot/ir/name_class.rs` | 1.5.0-B146 | 新增 | 1.033x | standalone (AOT IR 名称分类) |
| `src/aot/ir/entry_parameters.cp` | `src/aot/ir/entry_parameters.rs` | 1.5.0-B146 | 新增 | 1.038x | standalone (AOT IR 入口参数) |
| `src/aot/ir/program.cp` | `src/aot/ir/program.rs` | 1.5.0-B146 | 新增 | 0.948x | standalone (AOT IR 程序结构) |
| `src/aot/ir/sections.cp` | `src/aot/ir/sections.rs` | 1.5.0-B146 | 新增 | 1.113x | standalone (AOT IR 分段定义) |
| `src/aot/ir/references.cp` | `src/aot/ir/references.rs` | 1.5.0-B146 | 新增 | 1.090x | standalone (AOT IR 引用追踪) |
| `src/aot/ir/declared.cp` | `src/aot/ir/declared.rs` | 1.5.0-B146 | 新增 | 0.636x | standalone (AOT IR 声明集合) |
| `src/aot/ir/type_union.cp` | `src/aot/ir/type_union.rs` | 1.5.0-B146 | 新增 | 1.191x | standalone (AOT IR 联合类型) |
| `src/aot/ir/body_walk.cp` | `src/aot/ir/body_walk.rs` | 1.5.0-B146 | 新增 | 0.910x | standalone (AOT IR 函数体遍历) |
| `src/aot/ir/print_body.cp` | `src/aot/ir/print_body.rs` | 1.5.0-B146 | 新增 | 1.087x | standalone (AOT IR 函数体打印) |
| `src/aot/ir/print.cp` | `src/aot/ir/print.rs` | 1.5.0-B147 | 新增 | 0.663x | standalone (AOT IR 程序打印) |
| `src/aot/diagnostics/engine_records.cp` | `src/aot/diagnostics/engine_records.rs` | 1.5.0-B147 | 新增 | 1.353x | decouple (AOT 引擎诊断记录) |
| `src/aot/diagnostics/front_end.cp` | `src/aot/diagnostics/front_end.rs` | 1.5.0-B147 | 新增 | 0.968x | decouple (AOT 前端诊断渲染) |
| `src/aot/diagnostics/ignore_comments.cp` | `src/aot/diagnostics/ignore_comments.rs` | 1.5.0-B147 | 新增 | 1.018x | decouple (AOT 忽略注释解析) |
| `src/aot/diagnostics/int32_flows.cp` | `src/aot/diagnostics/int32_flows.rs` | 1.5.0-B147 | 新增 | 0.662x | standalone (AOT Int32 流分析诊断) |
| `src/aot/diagnostics/shared.cp` | `src/aot/diagnostics/shared.rs` | 1.5.0-B147 | 新增 | 1.080x | decouple (AOT 诊断公共类型) |
| `src/aot/diagnostics/sink.cp` | `src/aot/diagnostics/sink.rs` | 1.5.0-B147 | 新增 | 1.333x | decouple (AOT 诊断收集器) |
| `src/aot/diagnostics/spans.cp` | `src/aot/diagnostics/spans.rs` | 1.5.0-B147 | 新增 | 3.000x | decouple (AOT 诊断源码跨度) |
| `src/aot/emit/external_bodies.cp` | `src/aot/emit/external_bodies.rs` | 1.5.0-B147 | 新增 | 0.805x | decouple (AOT 外部函数体发射) |
| `src/aot/emit/functions.cp` | `src/aot/emit/functions.rs` | 1.5.0-B147 | 新增 | 1.133x | decouple (AOT 函数发射) |
| `src/aot/emit/layout.cp` | `src/aot/emit/layout.rs` | 1.5.0-B148 | 新增 | 1.110x | decouple (AOT 产物布局计算) |
| `src/aot/emit/mod.cp` | `src/aot/emit/mod.rs` | 1.5.0-B148 | 新增 | 0.913x | decouple (AOT 发射主控) |
| `src/aot/emit/output.cp` | `src/aot/emit/output.rs` | 1.5.0-B148 | 新增 | 1.162x | standalone (AOT 输出缓冲) |
| `src/aot/emit/positions.cp` | `src/aot/emit/positions.rs` | 1.5.0-B148 | 新增 | 1.784x | standalone (AOT 源码位置映射) |
| `src/aot/emit/tables.cp` | `src/aot/emit/tables.rs` | 1.5.0-B148 | 新增 | 1.278x | decouple (AOT 发射数据表) |
| `src/aot/engine/records.cp` | `src/aot/engine/records.rs` | 1.5.0-B148 | 新增 | 1.086x | standalone (AOT 引擎记录) |
| `src/aot/engine/shared.cp` | `src/aot/engine/shared.rs` | 1.5.0-B148 | 新增 | 1.347x | bun-only (AOT 引擎共享状态) |
| `src/aot/engine/used_features.cp` | `src/aot/engine/used_features.rs` | 1.5.0-B148 | 新增 | 1.534x | decouple (AOT 特性使用追踪) |
| `src/aot/ir/mod.cp` | `src/aot/ir/mod.rs` | 1.5.0-B148 | 新增 | 0.925x | standalone (AOT IR 根入口) |
| `src/aot/ir/body.cp` | `src/aot/ir/body.rs` | 1.5.0-B148 | 新增 | 1.184x | standalone (AOT IR 函数体编码) |
| `src/aot/ir/body_decode.cp` | `src/aot/ir/body_decode.rs` | 1.5.0-B149 | 新增 | 0.933x | standalone (AOT IR 函数体解码) |
| `src/aot/ir/keys.cp` | `src/aot/ir/keys.rs` | 1.5.0-B149 | 新增 | 0.857x | standalone (AOT IR 键集合) |
| `src/aot/ir/packed_body.cp` | `src/aot/ir/packed_body.rs` | 1.5.0-B149 | 新增 | 1.007x | standalone (AOT IR 紧凑函数体) |
| `src/aot/ir/packed_function.cp` | `src/aot/ir/packed_function.rs` | 1.5.0-B149 | 新增 | 0.982x | standalone (AOT IR 紧凑函数) |
| `src/aot/ir/packed_layout.cp` | `src/aot/ir/packed_layout.rs` | 1.5.0-B149 | 新增 | 0.959x | standalone (AOT IR 紧凑布局) |
| `src/aot/ir/parallel.cp` | `src/aot/ir/parallel.rs` | 1.5.0-B149 | 新增 | 1.118x | standalone (AOT IR 并行构造) |
| `src/aot/ir/print_names.cp` | `src/aot/ir/print_names.rs` | 1.5.0-B149 | 新增 | 1.165x | standalone (AOT IR 符号名打印) |
| `src/aot/ir/property_keys.cp` | `src/aot/ir/property_keys.rs` | 1.5.0-B149 | 新增 | 0.930x | standalone (AOT IR 属性键池) |
| `src/aot/ir/strings.cp` | `src/aot/ir/strings.rs` | 1.5.0-B149 | 新增 | 1.086x | standalone (AOT IR 字符串池) |
| `src/aot/builtins/build.cp` | `src/aot/builtins/build.rs` | 1.5.0-B149 | 新增 | 1.049x | standalone (AOT 内置表构建) |
| `src/aot/builtins/generated.cp` | `src/aot/builtins/generated.rs` | 1.5.0-B150 | 新增 | 2.000x | standalone (AOT 内置生成表) |
| `src/aot/builtins/id.cp` | `src/aot/builtins/id.rs` | 1.5.0-B150 | 新增 | 2.400x | standalone (AOT 内置 ID) |
| `src/aot/builtins/intrinsics.cp` | `src/aot/builtins/intrinsics.rs` | 1.5.0-B150 | 新增 | 1.121x | standalone (AOT 内置原语) |
| `src/aot/builtins/lib.cp` | `src/aot/builtins/lib.rs` | 1.5.0-B150 | 新增 | 1.222x | standalone (AOT 内置库入口) |
| `src/aot/builtins/mod.cp` | `src/aot/builtins/mod.rs` | 1.5.0-B150 | 新增 | 1.467x | standalone (AOT 内置模块入口) |
| `src/aot/builtins/names.cp` | `src/aot/builtins/names.rs` | 1.5.0-B150 | 新增 | 1.181x | standalone (AOT 内置名称表) |
| `src/aot/builtins/prototype_operations.cp` | `src/aot/builtins/prototype_operations.rs` | 1.5.0-B150 | 新增 | 1.167x | standalone (AOT 原型操作表) |
| `src/aot/builtins/table.cp` | `src/aot/builtins/table.rs` | 1.5.0-B150 | 新增 | 2.739x | standalone (AOT 内置表导出) |
| `src/aot/builtins/type_paths.cp` | `src/aot/builtins/type_paths.rs` | 1.5.0-B150 | 新增 | 1.031x | standalone (AOT 类型路径表) |
| `src/aot/builtins/table/by_name.cp` | `src/aot/builtins/table/by_name.rs` | 1.5.0-B150 | 新增 | 1.222x | standalone (AOT 按名查表) |
| `src/aot/builtins/table/entries.cp` | `src/aot/builtins/table/entries.rs` | 1.5.0-B151 | 新增 | 1.097x | standalone (AOT 内置表条目) |
| `src/aot/builtins/table/ids.cp` | `src/aot/builtins/table/ids.rs` | 1.5.0-B151 | 新增 | 1.198x | standalone (AOT 内置表 ID) |
| `src/aot/builtins/table/lookup.cp` | `src/aot/builtins/table/lookup.rs` | 1.5.0-B151 | 新增 | 0.951x | standalone (AOT 内置表查找) |
| `src/aot/builtins/table/syntax.cp` | `src/aot/builtins/table/syntax.rs` | 1.5.0-B151 | 新增 | 0.981x | standalone (AOT 内置表语法) |
| `src/aot/ir/builder.cp` | `src/aot/ir/builder.rs` | 1.5.0-B151 | 新增 | 1.125x | standalone (AOT IR 构造器) |
| `src/aot/ir/finish.cp` | `src/aot/ir/finish.rs` | 1.5.0-B151 | 新增 | 1.190x | standalone (AOT IR 封包定稿) |
| `src/aot/ir/ssa.cp` | `src/aot/ir/ssa.rs` | 1.5.0-B151 | 新增 | 1.185x | standalone (AOT IR SSA 构造) |
| `src/aot/ir/types.cp` | `src/aot/ir/types.rs` | 1.5.0-B151 | 新增 | 1.198x | standalone (AOT IR 类型系统) |
| `src/aot/builtins/resolve.cp` | `src/aot/builtins/resolve.rs` | 1.5.0-B151 | 新增 | 1.154x | decouple (AOT 内置解析主控) |
| `src/aot/builtins/resolve/aliases.cp` | `src/aot/builtins/resolve/aliases.rs` | 1.5.0-B151 | 新增 | 1.194x | decouple (AOT 内置别名解析) |
| `src/aot/builtins/resolve/evaluated_text.cp` | `src/aot/builtins/resolve/evaluated_text.rs` | 1.5.0-B152 | 新增 | 1.183x | decouple (AOT 常量文本求值) |
| `src/aot/builtins/resolve/imports.cp` | `src/aot/builtins/resolve/imports.rs` | 1.5.0-B152 | 新增 | 1.138x | decouple (AOT 内置导入解析) |
| `src/aot/builtins/resolve/mention_use.cp` | `src/aot/builtins/resolve/mention_use.rs` | 1.5.0-B152 | 新增 | 1.113x | decouple (AOT 符号引用解析) |
| `src/aot/builtins/resolve/module_cache.cp` | `src/aot/builtins/resolve/module_cache.rs` | 1.5.0-B152 | 新增 | 1.068x | decouple (AOT 模块缓存) |
| `src/aot/builtins/resolve/module_objects.cp` | `src/aot/builtins/resolve/module_objects.rs` | 1.5.0-B152 | 新增 | 1.172x | decouple (AOT 模块对象解析) |
| `src/aot/builtins/resolve/module_values.cp` | `src/aot/builtins/resolve/module_values.rs` | 1.5.0-B152 | 新增 | 1.136x | decouple (AOT 模块值解析) |
| `src/aot/builtins/resolve/paths.cp` | `src/aot/builtins/resolve/paths.rs` | 1.5.0-B152 | 新增 | 1.128x | decouple (AOT 路径解析) |
| `src/aot/builtins/resolve/runtime_dialect.cp` | `src/aot/builtins/resolve/runtime_dialect.rs` | 1.5.0-B152 | 新增 | 1.153x | decouple (AOT 运行时方言) |
| `src/aot/known_helpers/canonical.cp` | `src/aot/known_helpers/canonical.rs` | 1.5.0-B152 | 新增 | 0.884x | decouple (AOT 已知辅助规范化) |
| `src/aot/known_helpers/held_early.cp` | `src/aot/known_helpers/held_early.rs` | 1.5.0-B152 | 新增 | 1.202x | decouple (AOT 早期持有检查) |
| `src/aot/builtins/runtime_uses.cp` | `src/aot/builtins/runtime_uses.rs` | 1.5.0-B153 | 新增 | 1.198x | decouple (AOT 运行时使用分析) |
| `src/aot/builtins/resolve/mentions.cp` | `src/aot/builtins/resolve/mentions.rs` | 1.5.0-B153 | 新增 | 1.107x | decouple (AOT 符号提及分析) |
| `src/aot/builtins/resolve/resolver.cp` | `src/aot/builtins/resolve/resolver.rs` | 1.5.0-B153 | 新增 | 1.198x | decouple (AOT 内置解析器核心) |
| `src/aot/builtins/resolve/unnamed_uses.cp` | `src/aot/builtins/resolve/unnamed_uses.rs` | 1.5.0-B153 | 新增 | 1.186x | decouple (AOT 匿名引用分析) |
| `src/aot/builtins/resolve/written_members.cp` | `src/aot/builtins/resolve/written_members.rs` | 1.5.0-B153 | 新增 | 1.157x | decouple (AOT 写入成员追踪) |
| `src/aot/known_helpers/quiet.cp` | `src/aot/known_helpers/quiet.rs` | 1.5.0-B153 | 新增 | 1.182x | decouple (AOT 静默调用检查) |
| `src/aot/known_helpers/table.cp` | `src/aot/known_helpers/table.rs` | 1.5.0-B153 | 新增 | 1.119x | decouple (AOT 已知辅助表) |
| `src/aot/known_helpers/wrappers.cp` | `src/aot/known_helpers/wrappers.rs` | 1.5.0-B153 | 新增 | 0.976x | decouple (AOT 辅助包装识别) |
| `src/aot/known_helpers/find.cp` | `src/aot/known_helpers/find.rs` | 1.5.0-B153 | 新增 | 1.190x | decouple (AOT 辅助查找器) |
| `src/aot/known_helpers/private_state.cp` | `src/aot/known_helpers/private_state.rs` | 1.5.0-B153 | 新增 | 1.152x | decouple (AOT 私有状态分析) |
| `src/aot/known_helpers/published.cp` | `src/aot/known_helpers/published.rs` | 1.5.0-B154 | 新增 | 0.949x | decouple (AOT 公开辅助分析) |
| `src/aot/known_helpers/resolve.cp` | `src/aot/known_helpers/resolve.rs` | 1.5.0-B154 | 新增 | 1.111x | decouple (AOT 辅助解析器) |
| `src/aot/report/model.cp` | `src/aot/report/model.rs` | 1.5.0-B154 | 新增 | 1.053x | decouple (AOT 报告数据模型) |
| `src/aot/report/statistics.cp` | `src/aot/report/statistics.rs` | 1.5.0-B154 | 新增 | 1.193x | decouple (AOT 报告统计项) |
| `src/aot/report/file_counts.cp` | `src/aot/report/file_counts.rs` | 1.5.0-B154 | 新增 | 1.052x | decouple (AOT 报告文件计数) |
| `src/aot/report/guards.cp` | `src/aot/report/guards.rs` | 1.5.0-B154 | 新增 | 1.096x | decouple (AOT 报告守卫分析) |
| `src/aot/report/message.cp` | `src/aot/report/message.rs` | 1.5.0-B154 | 新增 | 1.175x | decouple (AOT 报告消息格式) |
| `src/aot/report/build_rows.cp` | `src/aot/report/build_rows.rs` | 1.5.0-B154 | 新增 | 1.203x | decouple (AOT 报告表格行构造) |
| `src/aot/report/blocks.cp` | `src/aot/report/blocks.rs` | 1.5.0-B154 | 新增 | 1.083x | standalone (AOT 报告文本块排版) |
| `src/aot/report/mod.cp` | `src/aot/report/mod.rs` | 1.5.0-B154 | 新增 | 0.811x | decouple (AOT 报告主入口) |
| `src/aot/report/code_forms.cp` | `src/aot/report/code_forms.rs` | 1.5.0-B155 | 新增 | 0.851x | decouple (AOT 报告代码形态) |
| `src/aot/report/summary.cp` | `src/aot/report/summary.rs` | 1.5.0-B155 | 新增 | 1.116x | decouple (AOT 报告摘要) |
| `src/aot/report/positions.cp` | `src/aot/report/positions.rs` | 1.5.0-B155 | 新增 | 0.924x | decouple (AOT 报告源码位置) |
| `src/aot/report/format.cp` | `src/aot/report/format.rs` | 1.5.0-B155 | 新增 | 0.858x | standalone (AOT 报告格式化) |
| `src/aot/report/obfuscation_map.cp` | `src/aot/report/obfuscation_map.rs` | 1.5.0-B155 | 新增 | 1.011x | decouple (AOT 混淆映射表) |
| `src/aot/report/allocations.cp` | `src/aot/report/allocations.rs` | 1.5.0-B155 | 新增 | 0.860x | decouple (AOT 分配分析报告) |
| `src/aot/report/entry.cp` | `src/aot/report/entry.rs` | 1.5.0-B155 | 新增 | 0.925x | decouple (AOT 报告条目) |
| `src/aot/report/json.cp` | `src/aot/report/json.rs` | 1.5.0-B155 | 新增 | 0.993x | decouple (AOT 报告 JSON 序列化) |
| `src/aot/report/levels.cp` | `src/aot/report/levels.rs` | 1.5.0-B155 | 新增 | 1.156x | decouple (AOT 报告级别分类) |
| `src/aot/report/names.cp` | `src/aot/report/names.rs` | 1.5.0-B155 | 新增 | 1.044x | decouple (AOT 报告符号名展示) |
| `src/aot/report/outline.cp` | `src/aot/report/outline.rs` | 1.5.0-B156 | 新增 | 1.035x | decouple (AOT 报告大纲主控) |
| `src/aot/report/runtime_use.cp` | `src/aot/report/runtime_use.rs` | 1.5.0-B156 | 新增 | 0.998x | decouple (AOT 运行时使用报告) |
| `src/aot/report/source_texts.cp` | `src/aot/report/source_texts.rs` | 1.5.0-B156 | 新增 | 1.105x | decouple (AOT 报告源码片段) |
| `src/aot/report/wording.cp` | `src/aot/report/wording.rs` | 1.5.0-B156 | 新增 | 1.161x | decouple (AOT 报告措辞模板) |
| `src/aot/report/outline/waits.cp` | `src/aot/report/outline/waits.rs` | 1.5.0-B156 | 新增 | 1.183x | decouple (AOT 大纲等待分析) |
| `src/aot/load/bun_run_parser.cp` | `src/aot/load/bun_run_parser.rs` | 1.5.0-B156 | 新增 | 1.154x | decouple (AOT bun run 解析器) |
| `src/aot/load/globals_of_a_window.cp` | `src/aot/load/globals_of_a_window.rs` | 1.5.0-B156 | 新增 | 0.986x | standalone (Window 全局表) |
| `src/aot/load/manual_mocks.cp` | `src/aot/load/manual_mocks.rs` | 1.5.0-B156 | 新增 | 1.195x | decouple (AOT 手动 Mock 加载) |
| `src/aot/load/import_phases.cp` | `src/aot/load/import_phases.rs` | 1.5.0-B156 | 新增 | 1.179x | decouple (AOT 导入阶段分类) |
| `src/aot/load/project.cp` | `src/aot/load/project.rs` | 1.5.0-B156 | 新增 | 0.938x | standalone (AOT 项目根解析) |
| `src/aot/load/disk_delegation.cp` | `src/aot/load/disk_delegation.rs` | 1.5.0-B157 | 新增 | 1.020x | decouple (AOT 磁盘委托加载) |
| `src/aot/load/loader_aliases.cp` | `src/aot/load/loader_aliases.rs` | 1.5.0-B157 | 新增 | 0.982x | decouple (AOT 加载器别名) |
| `src/aot/load/compiler_declarations.cp` | `src/aot/load/compiler_declarations.rs` | 1.5.0-B157 | 新增 | 0.930x | standalone (AOT 编译器声明表) |
| `src/aot/load/mod.cp` | `src/aot/load/mod.rs` | 1.5.0-B157 | 新增 | 0.487x | decouple (AOT Load 根入口) |
| `src/aot/load/bundled_commonjs.cp` | `src/aot/load/bundled_commonjs.rs` | 1.5.0-B157 | 新增 | 1.047x | standalone (AOT 打包 CJS 识别) |
| `src/aot/load/runtime_types.cp` | `src/aot/load/runtime_types.rs` | 1.5.0-B157 | 新增 | 1.115x | decouple (AOT 运行时类型表) |
| `src/aot/load/made_own_require.cp` | `src/aot/load/made_own_require.rs` | 1.5.0-B157 | 新增 | 1.093x | decouple (AOT 自定义 require 识别) |
| `src/aot/load/builtin_uses.cp` | `src/aot/load/builtin_uses.rs` | 1.5.0-B157 | 新增 | 1.027x | decouple (AOT 内置使用收集) |
| `src/aot/load/defined_paths.cp` | `src/aot/load/defined_paths.rs` | 1.5.0-B157 | 新增 | 1.180x | decouple (AOT 预定义路径) |
| `src/aot/load/text_for_json_parse.cp` | `src/aot/load/text_for_json_parse.rs` | 1.5.0-B157 | 新增 | 0.829x | standalone (AOT JSON.parse 常量文本) |
| `src/aot/load/locked_builtin_defines.cp` | `src/aot/load/locked_builtin_defines.rs` | 1.5.0-B158 | 新增 | 1.095x | decouple (AOT 锁定内置定义) |
| `src/aot/load/modules_with_queries.cp` | `src/aot/load/modules_with_queries.rs` | 1.5.0-B158 | 新增 | 1.163x | decouple (AOT 带查询串模块) |
| `src/aot/load/runtime_host.cp` | `src/aot/load/runtime_host.rs` | 1.5.0-B158 | 新增 | 1.120x | decouple (AOT 运行时宿主抽象) |
| `src/aot/load/externals.cp` | `src/aot/load/externals.rs` | 1.5.0-B158 | 新增 | 0.965x | decouple (AOT 外部依赖标记) |
| `src/aot/load/loaders.cp` | `src/aot/load/loaders.rs` | 1.5.0-B158 | 新增 | 0.980x | decouple (AOT 加载器类型表) |
| `src/aot/load/top_level_constants.cp` | `src/aot/load/top_level_constants.rs` | 1.5.0-B158 | 新增 | 1.197x | decouple (AOT 顶层常量折叠) |
| `src/aot/load/objects_created_below.cp` | `src/aot/load/objects_created_below.rs` | 1.5.0-B158 | 新增 | 1.170x | decouple (AOT 下层对象追踪) |
| `src/aot/load/installed_packages.cp` | `src/aot/load/installed_packages.rs` | 1.5.0-B158 | 新增 | 0.990x | decouple (AOT 已安装包索引) |
| `src/aot/load/import_functions.cp` | `src/aot/load/import_functions.rs` | 1.5.0-B158 | 新增 | 1.199x | decouple (AOT 导入函数解析) |
| `src/aot/load/format_grid.cp` | `src/aot/load/format_grid.rs` | 1.5.0-B158 | 新增 | 1.110x | decouple (AOT 格式网格映射) |
| `src/aot/load/sources/freeze.cp` | `src/aot/load/sources/freeze.rs` | 1.5.0-B159 | 新增 | 1.112x | decouple (AOT 源码冻结表) |
| `src/aot/load/sources.cp` | `src/aot/load/sources.rs` | 1.5.0-B159 | 新增 | 1.076x | decouple (AOT 源码管理器) |
| `src/aot/load/react_compiler.cp` | `src/aot/load/react_compiler.rs` | 1.5.0-B159 | 新增 | 1.099x | decouple (AOT React 编译器入口) |
| `src/aot/load/react_compiler/module_items.cp` | `src/aot/load/react_compiler/module_items.rs` | 1.5.0-B159 | 新增 | 1.162x | decouple (React 编译器模块项) |
| `src/aot/load/react_compiler/names_bound_again.cp` | `src/aot/load/react_compiler/names_bound_again.rs` | 1.5.0-B159 | 新增 | 1.194x | decouple (React 编译器重绑定检查) |
| `src/aot/load/react_compiler/write_bindings.cp` | `src/aot/load/react_compiler/write_bindings.rs` | 1.5.0-B159 | 新增 | 1.119x | decouple (React 编译器绑定输出) |
| `src/aot/load/react_compiler/write_expressions.cp` | `src/aot/load/react_compiler/write_expressions.rs` | 1.5.0-B159 | 新增 | 0.816x | decouple (React 编译器表达式输出) |
| `src/aot/load/react_compiler/write_statements.cp` | `src/aot/load/react_compiler/write_statements.rs` | 1.5.0-B159 | 新增 | 0.908x | decouple (React 编译器语句输出) |
| `src/aot/load/react_compiler/writer.cp` | `src/aot/load/react_compiler/writer.rs` | 1.5.0-B159 | 新增 | 1.085x | decouple (React 编译器代码写入器) |
| `src/aot/load/import_meta_glob.cp` | `src/aot/load/import_meta_glob.rs` | 1.5.0-B159 | 新增 | 0.991x | decouple (AOT import.meta.glob) |
| `src/aot/report/causes.cp` | `src/aot/report/causes.rs` | 1.5.0-B160 | 新增 | 1.199x | decouple (AOT 降级原因归因引擎) |
| `src/aot/report/outline/calls.cp` | `src/aot/report/outline/calls.rs` | 1.5.0-B160 | 新增 | 1.087x | decouple (AOT 大纲调用分析) |
| `src/aot/report/outline/handovers.cp` | `src/aot/report/outline/handovers.rs` | 1.5.0-B160 | 新增 | 1.189x | decouple (AOT 大纲移交分析) |
| `src/aot/report/outline/readings.cp` | `src/aot/report/outline/readings.rs` | 1.5.0-B160 | 新增 | 1.002x | decouple (AOT 大纲读取分析) |
| `src/aot/report/outline/tree.cp` | `src/aot/report/outline/tree.rs` | 1.5.0-B160 | 新增 | 1.183x | decouple (AOT 大纲树构建) |
| `src/aot/report/outline/values.cp` | `src/aot/report/outline/values.rs` | 1.5.0-B160 | 新增 | 1.132x | decouple (AOT 大纲值分析) |
| `src/aot/load/source_provider.cp` | `src/aot/load/source_provider.rs` | 1.5.0-B160 | 新增 | 0.921x | decouple (AOT 源码提供器) |
| `src/aot/load/known_evaluations/scripts.cp` | `src/aot/load/known_evaluations/scripts.rs` | 1.5.0-B160 | 新增 | 1.193x | decouple (AOT 已知脚本求值) |
| `src/aot/load/known_evaluations/strings.cp` | `src/aot/load/known_evaluations/strings.rs` | 1.5.0-B160 | 新增 | 1.153x | decouple (AOT 已知字符串求值) |
| `src/aot/load/contents/scan.cp` | `src/aot/load/contents/scan.rs` | 1.5.0-B160 | 新增 | 1.200x | decouple (AOT 模块内容扫描) |

### Phase 3 · Batch 161（`src/aot/load/` 10 个核心模块，累计 1,609 / 1,609，AOT 180 / 479 = 37.6%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/load/known_evaluations/values.cp` | `src/aot/load/known_evaluations/values.rs` | 新增 | `decouple` | 367 | 435 | 1.185x |
| `src/aot/load/contents/held_requires.cp` | `src/aot/load/contents/held_requires.rs` | 新增 | `decouple` | 535 | 717 | 1.340x |
| `src/aot/load/copied_factories/copier.cp` | `src/aot/load/copied_factories/copier.rs` | 新增 | `decouple` | 608 | 609 | 1.002x |
| `src/aot/load/known_evaluations.cp` | `src/aot/load/known_evaluations.rs` | 新增 | `decouple` | 634 | 723 | 1.140x |
| `src/aot/load/data_modules.cp` | `src/aot/load/data_modules.rs` | 新增 | `decouple` | 636 | 513 | 0.807x |
| `src/aot/load/contents/worker_entries/texts.cp` | `src/aot/load/contents/worker_entries/texts.rs` | 新增 | `decouple` | 670 | 791 | 1.181x |
| `src/aot/load/plugin_modules.cp` | `src/aot/load/plugin_modules.rs` | 新增 | `decouple` | 696 | 654 | 0.940x |
| `src/aot/load/contents.cp` | `src/aot/load/contents.rs` | 新增 | `decouple` | 771 | 875 | 1.135x |
| `src/aot/load/runtime_roots.cp` | `src/aot/load/runtime_roots.rs` | 新增 | `decouple` | 881 | 1,041 | 1.182x |
| `src/aot/load/copied_factories.cp` | `src/aot/load/copied_factories.rs` | 新增 | `decouple` | 986 | 1,142 | 1.158x |

### Phase 3 · Batch 162（7 个 `src/aot/load/` 大模块 + 3 个 `src/aot/link/` 起步，累计 1,619 / 1,619，AOT 190 / 479 = 39.7%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/load/module_paths.cp` | `src/aot/load/module_paths.rs` | 新增 | `decouple` | 1,015 | 1,023 | 1.008x |
| `src/aot/load/runtime_modules.cp` | `src/aot/load/runtime_modules.rs` | 新增 | `decouple` | 1,041 | 890 | 0.855x |
| `src/aot/load/hoisted_mocks.cp` | `src/aot/load/hoisted_mocks.rs` | 新增 | `decouple` | 1,056 | 1,264 | 1.197x |
| `src/aot/load/fold_inputs.cp` | `src/aot/load/fold_inputs.rs` | 新增 | `decouple` | 1,065 | 870 | 0.817x |
| `src/aot/load/contents/load_names.cp` | `src/aot/load/contents/load_names.rs` | 新增 | `decouple` | 1,478 | 1,730 | 1.171x |
| `src/aot/load/known_evaluations/settled.cp` | `src/aot/load/known_evaluations/settled.rs` | 新增 | `decouple` | 1,714 | 2,000 | 1.167x |
| `src/aot/load/contents/worker_entries.cp` | `src/aot/load/contents/worker_entries.rs` | 新增 | `decouple` | 1,965 | 2,117 | 1.077x |
| `src/aot/link/rings_of_bases.cp` | `src/aot/link/rings_of_bases.rs` | 新增 | `decouple` | 44 | 48 | 1.091x |
| `src/aot/link/grouped.cp` | `src/aot/link/grouped.rs` | 新增 | `standalone` | 52 | 62 | 1.192x |
| `src/aot/link/entries.cp` | `src/aot/link/entries.rs` | 新增 | `decouple` | 91 | 109 | 1.198x |

### Phase 3 · Batch 163（`src/aot/link/` 10 个核心模块，累计 1,629 / 1,629，AOT 200 / 479 = 41.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/link/state.cp` | `src/aot/link/state.rs` | 新增 | `decouple` | 110 | 129 | 1.173x |
| `src/aot/link/parents_by_names.cp` | `src/aot/link/parents_by_names.rs` | 新增 | `decouple` | 123 | 146 | 1.187x |
| `src/aot/link/fields_of_base_functions.cp` | `src/aot/link/fields_of_base_functions.rs` | 新增 | `decouple` | 145 | 151 | 1.041x |
| `src/aot/link/beside.cp` | `src/aot/link/beside.rs` | 新增 | `standalone` | 167 | 194 | 1.162x |
| `src/aot/link/unit.cp` | `src/aot/link/unit.rs` | 新增 | `decouple` | 180 | 209 | 1.161x |
| `src/aot/link/literal_slots.cp` | `src/aot/link/literal_slots.rs` | 新增 | `decouple` | 226 | 247 | 1.093x |
| `src/aot/link/linked_functions.cp` | `src/aot/link/linked_functions.rs` | 新增 | `decouple` | 262 | 282 | 1.076x |
| `src/aot/link/merge_property_keys.cp` | `src/aot/link/merge_property_keys.rs` | 新增 | `decouple` | 296 | 305 | 1.030x |
| `src/aot/link/tables.cp` | `src/aot/link/tables.rs` | 新增 | `decouple` | 316 | 296 | 0.937x |
| `src/aot/link/module_table.cp` | `src/aot/link/module_table.rs` | 新增 | `decouple` | 317 | 266 | 0.839x |

### Phase 3 · Batch 164（`src/aot/load/` 59/59 & Layer A2 88/88 闭环 + 7 个 `src/aot/link/`，累计 1,639 / 1,639，AOT 210 / 479 = 43.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/load/contents/entry_points.cp` | `src/aot/load/contents/entry_points.rs` | 新增 | `decouple` | 2,208 | 2,403 | 1.088x |
| `src/aot/load/known_evaluations/evaluator.cp` | `src/aot/load/known_evaluations/evaluator.rs` | 新增 | `decouple` | 2,392 | 2,858 | 1.195x |
| `src/aot/load/host.cp` | `src/aot/load/host.rs` | 新增 | `decouple` | 2,515 | 2,089 | 0.831x |
| `src/aot/link/program_keys.cp` | `src/aot/link/program_keys.rs` | 新增 | `decouple` | 409 | 441 | 1.078x |
| `src/aot/link/merge_strings.cp` | `src/aot/link/merge_strings.rs` | 新增 | `decouple` | 465 | 486 | 1.045x |
| `src/aot/link/unused_records.cp` | `src/aot/link/unused_records.rs` | 新增 | `decouple` | 485 | 470 | 0.969x |
| `src/aot/link/mod.cp` | `src/aot/link/mod.rs` | 新增 | `decouple` | 518 | 527 | 1.017x |
| `src/aot/link/merged_keys.cp` | `src/aot/link/merged_keys.rs` | 新增 | `decouple` | 541 | 556 | 1.028x |
| `src/aot/link/move_records.cp` | `src/aot/link/move_records.rs` | 新增 | `decouple` | 698 | 785 | 1.125x |
| `src/aot/link/numbering.cp` | `src/aot/link/numbering.rs` | 新增 | `decouple` | 733 | 723 | 0.986x |

### Phase 3 · Batch 165（`src/aot/link/` 24/24 全部闭环 + 6 个 `src/aot/modules/` 起步，累计 1,649 / 1,649，AOT 220 / 479 = 45.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/link/united_layouts.cp` | `src/aot/link/united_layouts.rs` | 新增 | `decouple` | 861 | 831 | 0.965x |
| `src/aot/link/definitions.cp` | `src/aot/link/definitions.rs` | 新增 | `decouple` | 887 | 1,043 | 1.176x |
| `src/aot/link/merge_types.cp` | `src/aot/link/merge_types.rs` | 新增 | `decouple` | 1,359 | 1,506 | 1.108x |
| `src/aot/link/module_records.cp` | `src/aot/link/module_records.rs` | 新增 | `decouple` | 2,042 | 2,375 | 1.163x |
| `src/aot/modules/written_descriptor.cp` | `src/aot/modules/written_descriptor.rs` | 新增 | `decouple` | 90 | 93 | 1.033x |
| `src/aot/modules/unlinked_files.cp` | `src/aot/modules/unlinked_files.rs` | 新增 | `decouple` | 116 | 133 | 1.147x |
| `src/aot/modules/interop.cp` | `src/aot/modules/interop.rs` | 新增 | `decouple` | 118 | 103 | 0.873x |
| `src/aot/modules/deferred_exports.cp` | `src/aot/modules/deferred_exports.rs` | 新增 | `decouple` | 139 | 166 | 1.194x |
| `src/aot/modules/side_effects.cp` | `src/aot/modules/side_effects.rs` | 新增 | `standalone` | 141 | 162 | 1.149x |
| `src/aot/modules/commonjs_exports/inline_star.cp` | `src/aot/modules/commonjs_exports/inline_star.rs` | 新增 | `decouple` | 176 | 207 | 1.176x |

### Phase 3 · Batch 166（`src/aot/modules/` 10 个核心模块，累计 1,659 / 1,659，AOT 230 / 479 = 48.0%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/modules/names_of_mocks.cp` | `src/aot/modules/names_of_mocks.rs` | 新增 | `decouple` | 178 | 208 | 1.169x |
| `src/aot/modules/failures.cp` | `src/aot/modules/failures.rs` | 新增 | `decouple` | 233 | 234 | 1.004x |
| `src/aot/modules/spelled_files.cp` | `src/aot/modules/spelled_files.rs` | 新增 | `decouple` | 245 | 291 | 1.188x |
| `src/aot/modules/unread_exports.cp` | `src/aot/modules/unread_exports.rs` | 新增 | `decouple` | 245 | 274 | 1.118x |
| `src/aot/modules/classes_passed_to_mixins.cp` | `src/aot/modules/classes_passed_to_mixins.rs` | 新增 | `decouple` | 259 | 308 | 1.189x |
| `src/aot/modules/quiet_files.cp` | `src/aot/modules/quiet_files.rs` | 新增 | `decouple` | 304 | 306 | 1.007x |
| `src/aot/modules/names_of_import_calls.cp` | `src/aot/modules/names_of_import_calls.rs` | 新增 | `decouple` | 308 | 353 | 1.146x |
| `src/aot/modules/bindings.cp` | `src/aot/modules/bindings.rs` | 新增 | `decouple` | 323 | 363 | 1.124x |
| `src/aot/modules/link_lookups.cp` | `src/aot/modules/link_lookups.rs` | 新增 | `decouple` | 328 | 392 | 1.195x |
| `src/aot/modules/exports/asked.cp` | `src/aot/modules/exports/asked.rs` | 新增 | `decouple` | 354 | 393 | 1.110x |

### Phase 3 · Batch 167（`src/aot/modules/` 10 个核心模块，累计 1,669 / 1,669，**AOT 突破半程 240 / 479 = 50.1%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/modules/reexport_paths.cp` | `src/aot/modules/reexport_paths.rs` | 新增 | `decouple` | 400 | 475 | 1.188x |
| `src/aot/modules/instances.cp` | `src/aot/modules/instances.rs` | 新增 | `decouple` | 425 | 506 | 1.191x |
| `src/aot/modules/synthetic_exports.cp` | `src/aot/modules/synthetic_exports.rs` | 新增 | `decouple` | 494 | 421 | 0.852x |
| `src/aot/modules/referents.cp` | `src/aot/modules/referents.rs` | 新增 | `decouple` | 501 | 533 | 1.064x |
| `src/aot/modules/known_members/stored_enums.cp` | `src/aot/modules/known_members/stored_enums.rs` | 新增 | `decouple` | 503 | 595 | 1.183x |
| `src/aot/modules/exports/entries.cp` | `src/aot/modules/exports/entries.rs` | 新增 | `decouple` | 561 | 571 | 1.018x |
| `src/aot/modules/commonjs_exports/helper_calls.cp` | `src/aot/modules/commonjs_exports/helper_calls.rs` | 新增 | `decouple` | 602 | 719 | 1.194x |
| `src/aot/modules/wrapped/browserify.cp` | `src/aot/modules/wrapped/browserify.rs` | 新增 | `decouple` | 687 | 816 | 1.188x |
| `src/aot/modules/exports/commonjs.cp` | `src/aot/modules/exports/commonjs.rs` | 新增 | `decouple` | 695 | 664 | 0.955x |
| `src/aot/modules/commonjs_exports/facades.cp` | `src/aot/modules/commonjs_exports/facades.rs` | 新增 | `decouple` | 730 | 824 | 1.129x |

### Phase 3 · Batch 168（`src/aot/modules/` 10 个千行级核心大模块，累计 1,679 / 1,679，AOT 250 / 479 = 52.2%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/modules/module_set.cp` | `src/aot/modules/module_set.rs` | 新增 | `decouple` | 788 | 941 | 1.194x |
| `src/aot/modules/unloadable.cp` | `src/aot/modules/unloadable.rs` | 新增 | `decouple` | 850 | 979 | 1.152x |
| `src/aot/modules/graph.cp` | `src/aot/modules/graph.rs` | 新增 | `decouple` | 1,111 | 1,271 | 1.144x |
| `src/aot/modules/mod.cp` | `src/aot/modules/mod.rs` | 新增 | `decouple` | 1,222 | 1,254 | 1.026x |
| `src/aot/modules/requests.cp` | `src/aot/modules/requests.rs` | 新增 | `decouple` | 1,226 | 1,372 | 1.119x |
| `src/aot/modules/wrapped/bootstrap.cp` | `src/aot/modules/wrapped/bootstrap.rs` | 新增 | `decouple` | 1,264 | 1,482 | 1.172x |
| `src/aot/modules/known_members.cp` | `src/aot/modules/known_members.rs` | 新增 | `decouple` | 1,280 | 1,449 | 1.132x |
| `src/aot/modules/evicted.cp` | `src/aot/modules/evicted.rs` | 新增 | `decouple` | 1,303 | 1,543 | 1.184x |
| `src/aot/modules/order.cp` | `src/aot/modules/order.rs` | 新增 | `decouple` | 1,407 | 1,623 | 1.154x |
| `src/aot/modules/namespace_members.cp` | `src/aot/modules/namespace_members.rs` | 新增 | `decouple` | 1,409 | 1,439 | 1.021x |

### Phase 3 · Batch 169（4 个 `src/aot/modules/` 超大模块 + 6 个 `src/aot/lower/` 起步，累计 1,689 / 1,689，AOT 260 / 479 = 54.3%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/modules/commonjs_exports/summary.cp` | `src/aot/modules/commonjs_exports/summary.rs` | 新增 | `decouple` | 1,441 | 1,690 | 1.173x |
| `src/aot/modules/imports.cp` | `src/aot/modules/imports.rs` | 新增 | `decouple` | 1,642 | 1,910 | 1.163x |
| `src/aot/modules/exports.cp` | `src/aot/modules/exports.rs` | 新增 | `decouple` | 1,913 | 2,186 | 1.143x |
| `src/aot/modules/wrapped.cp` | `src/aot/modules/wrapped.rs` | 新增 | `decouple` | 2,304 | 2,391 | 1.038x |
| `src/aot/lower/scope/plan/loop_updates.cp` | `src/aot/lower/scope/plan/loop_updates.rs` | 新增 | `decouple` | 78 | 89 | 1.141x |
| `src/aot/lower/typescript/aliases.cp` | `src/aot/lower/typescript/aliases.rs` | 新增 | `decouple` | 81 | 86 | 1.062x |
| `src/aot/lower/operator/delete.cp` | `src/aot/lower/operator/delete.rs` | 新增 | `decouple` | 85 | 80 | 0.941x |
| `src/aot/lower/scope/called_declarations.cp` | `src/aot/lower/scope/called_declarations.rs` | 新增 | `decouple` | 98 | 110 | 1.122x |
| `src/aot/lower/module/left_out.cp` | `src/aot/lower/module/left_out.rs` | 新增 | `decouple` | 99 | 113 | 1.141x |
| `src/aot/lower/expression/global_path.cp` | `src/aot/lower/expression/global_path.rs` | 新增 | `decouple` | 102 | 97 | 0.951x |

### Phase 3 · Batch 170（`src/aot/lower/` 10 个子模块，累计 1,699 / 1,699，AOT 270 / 479 = 56.4%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/layouts/reached.cp` | `src/aot/lower/layouts/reached.rs` | 新增 | `decouple` | 110 | 127 | 1.155x |
| `src/aot/lower/scope/walk/prepass.cp` | `src/aot/lower/scope/walk/prepass.rs` | 新增 | `decouple` | 111 | 133 | 1.198x |
| `src/aot/lower/layouts/birth_targets.cp` | `src/aot/lower/layouts/birth_targets.rs` | 新增 | `decouple` | 112 | 130 | 1.161x |
| `src/aot/lower/scope/plan/storage.cp` | `src/aot/lower/scope/plan/storage.rs` | 新增 | `decouple` | 114 | 134 | 1.175x |
| `src/aot/lower/class/slots.cp` | `src/aot/lower/class/slots.rs` | 新增 | `decouple` | 121 | 135 | 1.116x |
| `src/aot/lower/control/cleanup.cp` | `src/aot/lower/control/cleanup.rs` | 新增 | `decouple` | 127 | 151 | 1.189x |
| `src/aot/lower/class/accessors.cp` | `src/aot/lower/class/accessors.rs` | 新增 | `decouple` | 133 | 133 | 1.000x |
| `src/aot/lower/types/shape_edges.cp` | `src/aot/lower/types/shape_edges.rs` | 新增 | `decouple` | 134 | 121 | 0.903x |
| `src/aot/lower/convert/patterns.cp` | `src/aot/lower/convert/patterns.rs` | 新增 | `decouple` | 136 | 157 | 1.154x |
| `src/aot/lower/scope/lexical_owners.cp` | `src/aot/lower/scope/lexical_owners.rs` | 新增 | `decouple` | 137 | 156 | 1.139x |

### Phase 3 · Batch 171（`src/aot/modules/plan.cp` 2,344L + 9 个 `src/aot/lower/` 子模块，累计 1,709 / 1,709，AOT 280 / 479 = 58.5%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/modules/plan.cp` | `src/aot/modules/plan.rs` | 新增 | `decouple` | 2,344 | 2,729 | 1.164x |
| `src/aot/lower/call/copied_factory.cp` | `src/aot/lower/call/copied_factory.rs` | 新增 | `decouple` | 146 | 152 | 1.041x |
| `src/aot/lower/scope/dead_zone.cp` | `src/aot/lower/scope/dead_zone.rs` | 新增 | `decouple` | 146 | 156 | 1.068x |
| `src/aot/lower/pattern/object.cp` | `src/aot/lower/pattern/object.rs` | 新增 | `decouple` | 147 | 157 | 1.068x |
| `src/aot/lower/scope/state.cp` | `src/aot/lower/scope/state.rs` | 新增 | `decouple` | 148 | 172 | 1.162x |
| `src/aot/lower/layouts/dictionaries.cp` | `src/aot/lower/layouts/dictionaries.rs` | 新增 | `decouple` | 17 | 18 | 1.059x |
| `src/aot/lower/types/contents.cp` | `src/aot/lower/types/contents.rs` | 新增 | `decouple` | 36 | 39 | 1.083x |
| `src/aot/lower/module/library_functions.cp` | `src/aot/lower/module/library_functions.rs` | 新增 | `decouple` | 37 | 42 | 1.135x |
| `src/aot/lower/expression/builtin_path.cp` | `src/aot/lower/expression/builtin_path.rs` | 新增 | `decouple` | 41 | 45 | 1.098x |
| `src/aot/lower/convert/family_facts.cp` | `src/aot/lower/convert/family_facts.rs` | 新增 | `decouple` | 42 | 49 | 1.167x |

### Phase 3 · Batch 172（`src/aot/lower/` 10 个轻量叶子模块，累计 1,719 / 1,719，**AOT 突破 60%：290 / 479 = 60.5%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/parameters/arguments.cp` | `src/aot/lower/parameters/arguments.rs` | 新增 | `decouple` | 42 | 41 | 0.976x |
| `src/aot/lower/operator/type_of.cp` | `src/aot/lower/operator/type_of.rs` | 新增 | `decouple` | 46 | 52 | 1.130x |
| `src/aot/lower/scope/called_initializers.cp` | `src/aot/lower/scope/called_initializers.rs` | 新增 | `decouple` | 46 | 50 | 1.087x |
| `src/aot/lower/expression/unused.cp` | `src/aot/lower/expression/unused.rs` | 新增 | `decouple` | 48 | 55 | 1.146x |
| `src/aot/lower/private_names/resolve.cp` | `src/aot/lower/private_names/resolve.rs` | 新增 | `decouple` | 59 | 54 | 0.915x |
| `src/aot/lower/decorators/plan.cp` | `src/aot/lower/decorators/plan.rs` | 新增 | `decouple` | 71 | 78 | 1.099x |
| `src/aot/lower/scope/registries.cp` | `src/aot/lower/scope/registries.rs` | 新增 | `decouple` | 74 | 69 | 0.932x |
| `src/aot/lower/pattern/array.cp` | `src/aot/lower/pattern/array.rs` | 新增 | `decouple` | 75 | 77 | 1.027x |
| `src/aot/lower/function/body.cp` | `src/aot/lower/function/body.rs` | 新增 | `decouple` | 77 | 87 | 1.130x |
| `src/aot/lower/expression/chain.cp` | `src/aot/lower/expression/chain.rs` | 新增 | `decouple` | 78 | 73 | 0.936x |

### Phase 3 · Batch 173（`src/aot/lower/` 10 个中型子模块，累计 1,729 / 1,729，AOT 300 / 479 = 62.6%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/context/private_names.cp` | `src/aot/lower/context/private_names.rs` | 新增 | `decouple` | 242 | 287 | 1.186x |
| `src/aot/lower/convert/members.cp` | `src/aot/lower/convert/members.rs` | 新增 | `decouple` | 243 | 253 | 1.041x |
| `src/aot/lower/call/intrinsic_operation.cp` | `src/aot/lower/call/intrinsic_operation.rs` | 新增 | `decouple` | 245 | 273 | 1.114x |
| `src/aot/lower/call/assignment_of_literals.cp` | `src/aot/lower/call/assignment_of_literals.rs` | 新增 | `decouple` | 257 | 307 | 1.195x |
| `src/aot/lower/types/mapping.cp` | `src/aot/lower/types/mapping.rs` | 新增 | `decouple` | 258 | 236 | 0.915x |
| `src/aot/lower/class/definition.cp` | `src/aot/lower/class/definition.rs` | 新增 | `decouple` | 259 | 278 | 1.073x |
| `src/aot/lower/pattern/view.cp` | `src/aot/lower/pattern/view.rs` | 新增 | `decouple` | 260 | 287 | 1.104x |
| `src/aot/lower/typescript/enums.cp` | `src/aot/lower/typescript/enums.rs` | 新增 | `decouple` | 265 | 315 | 1.189x |
| `src/aot/lower/commonjs/path_comparisons.cp` | `src/aot/lower/commonjs/path_comparisons.rs` | 新增 | `decouple` | 266 | 294 | 1.105x |
| `src/aot/lower/class/members.cp` | `src/aot/lower/class/members.rs` | 新增 | `decouple` | 271 | 293 | 1.081x |

### Phase 3 · Batch 174（`src/aot/lower/` 10 个中型子模块，累计 1,739 / 1,739，AOT 310 / 479 = 64.7%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/convert/edges.cp` | `src/aot/lower/convert/edges.rs` | 新增 | `decouple` | 276 | 295 | 1.069x |
| `src/aot/lower/scope/walk.cp` | `src/aot/lower/scope/walk.rs` | 新增 | `decouple` | 286 | 324 | 1.133x |
| `src/aot/lower/scope/walk/statements.cp` | `src/aot/lower/scope/walk/statements.rs` | 新增 | `decouple` | 286 | 325 | 1.136x |
| `src/aot/lower/scope/dynamic.cp` | `src/aot/lower/scope/dynamic.rs` | 新增 | `decouple` | 289 | 290 | 1.003x |
| `src/aot/lower/scope/variables.cp` | `src/aot/lower/scope/variables.rs` | 新增 | `decouple` | 290 | 286 | 0.986x |
| `src/aot/lower/scope/walk/classes.cp` | `src/aot/lower/scope/walk/classes.rs` | 新增 | `decouple` | 290 | 342 | 1.179x |
| `src/aot/lower/context/function.cp` | `src/aot/lower/context/function.rs` | 新增 | `decouple` | 294 | 243 | 0.827x |
| `src/aot/lower/expression/assignment.cp` | `src/aot/lower/expression/assignment.rs` | 新增 | `decouple` | 299 | 298 | 0.997x |
| `src/aot/lower/member/reference.cp` | `src/aot/lower/member/reference.rs` | 新增 | `decouple` | 302 | 272 | 0.901x |
| `src/aot/lower/call/assignment_to_new_object.cp` | `src/aot/lower/call/assignment_to_new_object.rs` | 新增 | `decouple` | 303 | 347 | 1.145x |

### Phase 3 · Batch 175（`src/aot/lower/` 10 个子模块，累计 1,749 / 1,749，AOT 320 / 479 = 66.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/module/runtime_value.cp` | `src/aot/lower/module/runtime_value.rs` | 新增 | `decouple` | 156 | 174 | 1.115x |
| `src/aot/lower/types/exploration.cp` | `src/aot/lower/types/exploration.rs` | 新增 | `decouple` | 158 | 184 | 1.165x |
| `src/aot/lower/typescript/containers.cp` | `src/aot/lower/typescript/containers.rs` | 新增 | `decouple` | 165 | 182 | 1.103x |
| `src/aot/lower/decorators/legacy.cp` | `src/aot/lower/decorators/legacy.rs` | 新增 | `decouple` | 167 | 158 | 0.946x |
| `src/aot/lower/layouts/namespace_literals.cp` | `src/aot/lower/layouts/namespace_literals.rs` | 新增 | `decouple` | 168 | 195 | 1.161x |
| `src/aot/lower/module/facades.cp` | `src/aot/lower/module/facades.rs` | 新增 | `decouple` | 172 | 150 | 0.872x |
| `src/aot/lower/convert/flows/members.cp` | `src/aot/lower/convert/flows/members.rs` | 新增 | `decouple` | 175 | 168 | 0.960x |
| `src/aot/lower/function/closures.cp` | `src/aot/lower/function/closures.rs` | 新增 | `decouple` | 181 | 169 | 0.934x |
| `src/aot/lower/context/function_table.cp` | `src/aot/lower/context/function_table.rs` | 新增 | `decouple` | 182 | 170 | 0.934x |
| `src/aot/lower/object/builder.cp` | `src/aot/lower/object/builder.rs` | 新增 | `decouple` | 185 | 220 | 1.189x |

### Phase 3 · Batch 176（`src/aot/lower/` 10 个子模块，累计 1,759 / 1,759，AOT 330 / 479 = 68.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/layouts/own_fields.cp` | `src/aot/lower/layouts/own_fields.rs` | 新增 | `decouple` | 186 | 178 | 0.957x |
| `src/aot/lower/jsx/props.cp` | `src/aot/lower/jsx/props.rs` | 新增 | `decouple` | 195 | 211 | 1.082x |
| `src/aot/lower/quoted_source/jsx.cp` | `src/aot/lower/quoted_source/jsx.rs` | 新增 | `decouple` | 197 | 222 | 1.127x |
| `src/aot/lower/convert/flows/parts.cp` | `src/aot/lower/convert/flows/parts.rs` | 新增 | `decouple` | 212 | 222 | 1.047x |
| `src/aot/lower/parameters/binding.cp` | `src/aot/lower/parameters/binding.rs` | 新增 | `decouple` | 214 | 240 | 1.121x |
| `src/aot/lower/captures/values.cp` | `src/aot/lower/captures/values.rs` | 新增 | `decouple` | 216 | 227 | 1.051x |
| `src/aot/lower/decorators/metadata.cp` | `src/aot/lower/decorators/metadata.rs` | 新增 | `decouple` | 223 | 200 | 0.897x |
| `src/aot/lower/switch/dispatch.cp` | `src/aot/lower/switch/dispatch.rs` | 新增 | `decouple` | 225 | 209 | 0.929x |
| `src/aot/lower/module/throwing.cp` | `src/aot/lower/module/throwing.rs` | 新增 | `decouple` | 229 | 241 | 1.052x |
| `src/aot/lower/function/this.cp` | `src/aot/lower/function/this.rs` | 新增 | `decouple` | 235 | 258 | 1.098x |

### Phase 3 · Batch 177（`src/aot/lower/` 10 个中型子模块，累计 1,769 / 1,769，**AOT 突破 70%：340 / 479 = 71.0%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/expression/array.cp` | `src/aot/lower/expression/array.rs` | 新增 | `decouple` | 363 | 361 | 0.994x |
| `src/aot/lower/call/array_makers.cp` | `src/aot/lower/call/array_makers.rs` | 新增 | `decouple` | 369 | 371 | 1.005x |
| `src/aot/lower/convert/flows.cp` | `src/aot/lower/convert/flows.rs` | 新增 | `decouple` | 370 | 348 | 0.941x |
| `src/aot/lower/context/shown_names.cp` | `src/aot/lower/context/shown_names.rs` | 新增 | `decouple` | 373 | 417 | 1.118x |
| `src/aot/lower/private_names/access.cp` | `src/aot/lower/private_names/access.rs` | 新增 | `decouple` | 387 | 441 | 1.140x |
| `src/aot/lower/scope/walk/functions.cp` | `src/aot/lower/scope/walk/functions.rs` | 新增 | `decouple` | 387 | 458 | 1.183x |
| `src/aot/lower/typescript/enum_values.cp` | `src/aot/lower/typescript/enum_values.rs` | 新增 | `decouple` | 393 | 409 | 1.041x |
| `src/aot/lower/commonjs/body.cp` | `src/aot/lower/commonjs/body.rs` | 新增 | `decouple` | 404 | 458 | 1.134x |
| `src/aot/lower/scope/plan/tables.cp` | `src/aot/lower/scope/plan/tables.rs` | 新增 | `decouple` | 413 | 494 | 1.196x |
| `src/aot/lower/captures/needs.cp` | `src/aot/lower/captures/needs.rs` | 新增 | `decouple` | 422 | 498 | 1.180x |

### Phase 3 · Batch 178（`src/aot/lower/` 10 个中型子模块，累计 1,779 / 1,779，AOT 350 / 479 = 73.1%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/types/shape_table.cp` | `src/aot/lower/types/shape_table.rs` | 新增 | `decouple` | 424 | 469 | 1.106x |
| `src/aot/lower/module/library.cp` | `src/aot/lower/module/library.rs` | 新增 | `decouple` | 439 | 506 | 1.153x |
| `src/aot/lower/convert/calls.cp` | `src/aot/lower/convert/calls.rs` | 新增 | `decouple` | 447 | 442 | 0.989x |
| `src/aot/lower/call/intrinsic_call.cp` | `src/aot/lower/call/intrinsic_call.rs` | 新增 | `decouple` | 304 | 328 | 1.079x |
| `src/aot/lower/decorators/standard.cp` | `src/aot/lower/decorators/standard.rs` | 新增 | `decouple` | 308 | 332 | 1.078x |
| `src/aot/lower/function/text_of_jsx.cp` | `src/aot/lower/function/text_of_jsx.rs` | 新增 | `decouple` | 324 | 371 | 1.145x |
| `src/aot/lower/statement/loops.cp` | `src/aot/lower/statement/loops.rs` | 新增 | `decouple` | 324 | 381 | 1.176x |
| `src/aot/lower/member/key.cp` | `src/aot/lower/member/key.rs` | 新增 | `decouple` | 331 | 387 | 1.169x |
| `src/aot/lower/scope/plan/forms.cp` | `src/aot/lower/scope/plan/forms.rs` | 新增 | `decouple` | 331 | 370 | 1.118x |
| `src/aot/lower/expression/logical.cp` | `src/aot/lower/expression/logical.rs` | 新增 | `decouple` | 337 | 397 | 1.178x |

### Phase 3 · Batch 179（`src/aot/lower/` 10 个中型子模块，累计 1,789 / 1,789，**AOT 突破 3/4：360 / 479 = 75.2%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/statement/suspending_loops.cp` | `src/aot/lower/statement/suspending_loops.rs` | 新增 | `decouple` | 343 | 402 | 1.172x |
| `src/aot/lower/call/evaluated_text.cp` | `src/aot/lower/call/evaluated_text.rs` | 新增 | `decouple` | 345 | 407 | 1.180x |
| `src/aot/lower/data/values.cp` | `src/aot/lower/data/values.rs` | 新增 | `decouple` | 345 | 380 | 1.101x |
| `src/aot/lower/jsx/element.cp` | `src/aot/lower/jsx/element.rs` | 新增 | `decouple` | 346 | 362 | 1.046x |
| `src/aot/lower/scope/plan.cp` | `src/aot/lower/scope/plan.rs` | 新增 | `decouple` | 346 | 370 | 1.069x |
| `src/aot/lower/switch/loops_by_case.cp` | `src/aot/lower/switch/loops_by_case.rs` | 新增 | `decouple` | 357 | 420 | 1.176x |
| `src/aot/lower/call/intrinsic.cp` | `src/aot/lower/call/intrinsic.rs` | 新增 | `decouple` | 362 | 397 | 1.097x |
| `src/aot/lower/scope/identifiers.cp` | `src/aot/lower/scope/identifiers.rs` | 新增 | `decouple` | 362 | 364 | 1.006x |
| `src/aot/lower/function/header.cp` | `src/aot/lower/function/header.rs` | 新增 | `decouple` | 456 | 530 | 1.162x |
| `src/aot/lower/module/body.cp` | `src/aot/lower/module/body.rs` | 新增 | `decouple` | 458 | 541 | 1.181x |

### Phase 3 · Batch 180（`src/aot/lower/` 10 个中型子模块，累计 1,799 / 1,799，AOT 370 / 479 = 77.2%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/positions/functions.cp` | `src/aot/lower/positions/functions.rs` | 新增 | `decouple` | 458 | 546 | 1.192x |
| `src/aot/lower/call/callee.cp` | `src/aot/lower/call/callee.rs` | 新增 | `decouple` | 466 | 538 | 1.155x |
| `src/aot/lower/object/emitted_enum.cp` | `src/aot/lower/object/emitted_enum.rs` | 新增 | `decouple` | 469 | 544 | 1.160x |
| `src/aot/lower/class/fields.cp` | `src/aot/lower/class/fields.rs` | 新增 | `decouple` | 475 | 470 | 0.989x |
| `src/aot/lower/scope/bindings.cp` | `src/aot/lower/scope/bindings.rs` | 新增 | `decouple` | 478 | 574 | 1.201x |
| `src/aot/lower/scope/environments.cp` | `src/aot/lower/scope/environments.rs` | 新增 | `decouple` | 480 | 570 | 1.188x |
| `src/aot/lower/types/memo.cp` | `src/aot/lower/types/memo.rs` | 新增 | `decouple` | 483 | 503 | 1.041x |
| `src/aot/lower/scope/eval.cp` | `src/aot/lower/scope/eval.rs` | 新增 | `decouple` | 484 | 548 | 1.132x |
| `src/aot/lower/positions/written.cp` | `src/aot/lower/positions/written.rs` | 新增 | `decouple` | 516 | 467 | 0.905x |
| `src/aot/lower/scope/analysis.cp` | `src/aot/lower/scope/analysis.rs` | 新增 | `decouple` | 517 | 577 | 1.116x |

### Phase 3 · Batch 181（`src/aot/lower/` 10 个中大型子模块，累计 1,809 / 1,809，AOT 380 / 479 = 79.3%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/positions/bindings.cp` | `src/aot/lower/positions/bindings.rs` | 新增 | `decouple` | 520 | 605 | 1.163x |
| `src/aot/lower/function/text.cp` | `src/aot/lower/function/text.rs` | 新增 | `decouple` | 522 | 616 | 1.180x |
| `src/aot/lower/function/text_of_heads.cp` | `src/aot/lower/function/text_of_heads.rs` | 新增 | `decouple` | 527 | 627 | 1.190x |
| `src/aot/lower/scope/plan/sharing.cp` | `src/aot/lower/scope/plan/sharing.rs` | 新增 | `decouple` | 538 | 612 | 1.138x |
| `src/aot/lower/convert/int32_flows.cp` | `src/aot/lower/convert/int32_flows.rs` | 新增 | `decouple` | 540 | 642 | 1.189x |
| `src/aot/lower/statement/declarations.cp` | `src/aot/lower/statement/declarations.rs` | 新增 | `decouple` | 617 | 723 | 1.172x |
| `src/aot/lower/scope/enter.cp` | `src/aot/lower/scope/enter.rs` | 新增 | `decouple` | 619 | 658 | 1.063x |
| `src/aot/lower/class/plan.cp` | `src/aot/lower/class/plan.rs` | 新增 | `decouple` | 661 | 750 | 1.135x |
| `src/aot/lower/scope/eval/bindings.cp` | `src/aot/lower/scope/eval/bindings.rs` | 新增 | `decouple` | 662 | 761 | 1.150x |
| `src/aot/lower/scope/walk/walker.cp` | `src/aot/lower/scope/walk/walker.rs` | 新增 | `decouple` | 754 | 839 | 1.113x |

### Phase 3 · Batch 182（`src/aot/lower/` 10 个大型核心子模块，累计 1,819 / 1,819，**AOT 突破 80%：390 / 479 = 81.4%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/object/literal.cp` | `src/aot/lower/object/literal.rs` | 新增 | `decouple` | 824 | 898 | 1.090x |
| `src/aot/lower/layouts/containers.cp` | `src/aot/lower/layouts/containers.rs` | 新增 | `decouple` | 832 | 960 | 1.154x |
| `src/aot/lower/scope/walk/expressions.cp` | `src/aot/lower/scope/walk/expressions.rs` | 新增 | `decouple` | 843 | 983 | 1.166x |
| `src/aot/lower/function/text_replaced_by_bundling.cp` | `src/aot/lower/function/text_replaced_by_bundling.rs` | 新增 | `decouple` | 850 | 1,015 | 1.194x |
| `src/aot/lower/function/original_asked_for.cp` | `src/aot/lower/function/original_asked_for.rs` | 新增 | `decouple` | 907 | 1,060 | 1.169x |
| `src/aot/lower/class/constructor.cp` | `src/aot/lower/class/constructor.rs` | 新增 | `decouple` | 942 | 1,028 | 1.091x |
| `src/aot/lower/function/text_read_back.cp` | `src/aot/lower/function/text_read_back.rs` | 新增 | `decouple` | 986 | 1,145 | 1.161x |
| `src/aot/lower/commonjs/exports.cp` | `src/aot/lower/commonjs/exports.rs` | 新增 | `decouple` | 1,020 | 1,183 | 1.160x |
| `src/aot/lower/call/written_operands.cp` | `src/aot/lower/call/written_operands.rs` | 新增 | `decouple` | 1,022 | 1,187 | 1.161x |
| `src/aot/lower/module/imports.cp` | `src/aot/lower/module/imports.rs` | 新增 | `decouple` | 1,044 | 1,199 | 1.148x |

### Phase 3 · Batch 183（5 个 `src/aot/lower/` 千行级子模块 + 5 个 `lower` 根门面，累计 1,829 / 1,829，**AOT 突破 400：400 / 479 = 83.5%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/statement/loose_loops.cp` | `src/aot/lower/statement/loose_loops.rs` | 新增 | `decouple` | 1,136 | 1,221 | 1.075x |
| `src/aot/lower/commonjs/variables.cp` | `src/aot/lower/commonjs/variables.rs` | 新增 | `decouple` | 1,231 | 1,399 | 1.136x |
| `src/aot/lower/call/prototype_makers.cp` | `src/aot/lower/call/prototype_makers.rs` | 新增 | `decouple` | 1,271 | 1,488 | 1.171x |
| `src/aot/lower/quoted_source/functions.cp` | `src/aot/lower/quoted_source/functions.rs` | 新增 | `decouple` | 1,393 | 1,620 | 1.163x |
| `src/aot/lower/layouts/classes.cp` | `src/aot/lower/layouts/classes.rs` | 新增 | `decouple` | 1,443 | 1,570 | 1.088x |
| `src/aot/lower/typescript.cp` | `src/aot/lower/typescript.rs` | 新增 | `decouple` | 4 | 6 | 1.500x |
| `src/aot/lower/commonjs.cp` | `src/aot/lower/commonjs.rs` | 新增 | `decouple` | 14 | 24 | 1.714x |
| `src/aot/lower/jsx.cp` | `src/aot/lower/jsx.rs` | 新增 | `decouple` | 26 | 30 | 1.154x |
| `src/aot/lower/function.cp` | `src/aot/lower/function.rs` | 新增 | `decouple` | 29 | 33 | 1.138x |
| `src/aot/lower/async_function.cp` | `src/aot/lower/async_function.rs` | 新增 | `decouple` | 38 | 36 | 0.947x |

### Phase 3 · Batch 184（`src/aot/lower/` 10 个轻量根文件，累计 1,839 / 1,839，AOT 410 / 479 = 85.6%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/captures.cp` | `src/aot/lower/captures.rs` | 新增 | `decouple` | 49 | 58 | 1.184x |
| `src/aot/lower/parameters.cp` | `src/aot/lower/parameters.rs` | 新增 | `decouple` | 57 | 65 | 1.140x |
| `src/aot/lower/exception.cp` | `src/aot/lower/exception.rs` | 新增 | `decouple` | 63 | 63 | 1.000x |
| `src/aot/lower/decorators.cp` | `src/aot/lower/decorators.rs` | 新增 | `decouple` | 65 | 66 | 1.015x |
| `src/aot/lower/known_function.cp` | `src/aot/lower/known_function.rs` | 新增 | `decouple` | 70 | 84 | 1.200x |
| `src/aot/lower/said_types.cp` | `src/aot/lower/said_types.rs` | 新增 | `decouple` | 78 | 90 | 1.154x |
| `src/aot/lower/yield_star.cp` | `src/aot/lower/yield_star.rs` | 新增 | `decouple` | 86 | 101 | 1.174x |
| `src/aot/lower/object.cp` | `src/aot/lower/object.rs` | 新增 | `decouple` | 104 | 122 | 1.173x |
| `src/aot/lower/template.cp` | `src/aot/lower/template.rs` | 新增 | `decouple` | 114 | 134 | 1.175x |
| `src/aot/lower/function_types.cp` | `src/aot/lower/function_types.rs` | 新增 | `decouple` | 148 | 173 | 1.169x |

### Phase 3 · Batch 185（`src/aot/lower/` 10 个中小型根文件，累计 1,849 / 1,849，AOT 420 / 479 = 87.7%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/generator.cp` | `src/aot/lower/generator.rs` | 新增 | `decouple` | 150 | 173 | 1.153x |
| `src/aot/lower/module.cp` | `src/aot/lower/module.rs` | 新增 | `decouple` | 159 | 182 | 1.145x |
| `src/aot/lower/types.cp` | `src/aot/lower/types.rs` | 新增 | `decouple` | 159 | 174 | 1.094x |
| `src/aot/lower/data.cp` | `src/aot/lower/data.rs` | 新增 | `decouple` | 189 | 218 | 1.153x |
| `src/aot/lower/scope.cp` | `src/aot/lower/scope.rs` | 新增 | `decouple` | 199 | 202 | 1.015x |
| `src/aot/lower/switch.cp` | `src/aot/lower/switch.rs` | 新增 | `decouple` | 217 | 234 | 1.078x |
| `src/aot/lower/expected_result.cp` | `src/aot/lower/expected_result.rs` | 新增 | `decouple` | 222 | 264 | 1.189x |
| `src/aot/lower/iteration.cp` | `src/aot/lower/iteration.rs` | 新增 | `decouple` | 241 | 257 | 1.066x |
| `src/aot/lower/convert.cp` | `src/aot/lower/convert.rs` | 新增 | `decouple` | 246 | 277 | 1.126x |
| `src/aot/lower/pattern.cp` | `src/aot/lower/pattern.rs` | 新增 | `decouple` | 255 | 220 | 0.863x |

### Phase 3 · Batch 186（`src/aot/lower/` 子目录 142/142 全部闭环 + 8 个 `lower` 中型根文件，累计 1,859 / 1,859，AOT 430 / 479 = 89.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/layouts/object_types.cp` | `src/aot/lower/layouts/object_types.rs` | 新增 | `decouple` | 2,312 | 2,759 | 1.193x |
| `src/aot/lower/module/loads.cp` | `src/aot/lower/module/loads.rs` | 新增 | `decouple` | 3,548 | 3,904 | 1.100x |
| `src/aot/lower/operator.cp` | `src/aot/lower/operator.rs` | 新增 | `decouple` | 258 | 275 | 1.066x |
| `src/aot/lower/mod.cp` | `src/aot/lower/mod.rs` | 新增 | `decouple` | 275 | 318 | 1.156x |
| `src/aot/lower/dispose.cp` | `src/aot/lower/dispose.rs` | 新增 | `decouple` | 316 | 373 | 1.180x |
| `src/aot/lower/class.cp` | `src/aot/lower/class.rs` | 新增 | `decouple` | 327 | 374 | 1.144x |
| `src/aot/lower/statement.cp` | `src/aot/lower/statement.rs` | 新增 | `decouple` | 369 | 433 | 1.173x |
| `src/aot/lower/layouts.cp` | `src/aot/lower/layouts.rs` | 新增 | `decouple` | 382 | 447 | 1.170x |
| `src/aot/lower/private_names.cp` | `src/aot/lower/private_names.rs` | 新增 | `decouple` | 384 | 339 | 0.883x |
| `src/aot/lower/self_tail_calls.cp` | `src/aot/lower/self_tail_calls.rs` | 新增 | `decouple` | 400 | 463 | 1.157x |

### Phase 3 · Batch 187（`src/aot/lower/` 10 个中大型根文件，累计 1,869 / 1,869，**AOT 突破 90%：440 / 479 = 91.9%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/control.cp` | `src/aot/lower/control.rs` | 新增 | `decouple` | 409 | 484 | 1.183x |
| `src/aot/lower/positions.cp` | `src/aot/lower/positions.rs` | 新增 | `decouple` | 436 | 496 | 1.138x |
| `src/aot/lower/tables.cp` | `src/aot/lower/tables.rs` | 新增 | `decouple` | 484 | 448 | 0.926x |
| `src/aot/lower/member.cp` | `src/aot/lower/member.rs` | 新增 | `decouple` | 495 | 463 | 0.935x |
| `src/aot/lower/super_calls.cp` | `src/aot/lower/super_calls.rs` | 新增 | `decouple` | 509 | 566 | 1.112x |
| `src/aot/lower/appended_pieces.cp` | `src/aot/lower/appended_pieces.rs` | 新增 | `decouple` | 566 | 656 | 1.159x |
| `src/aot/lower/condition.cp` | `src/aot/lower/condition.rs` | 新增 | `decouple` | 613 | 625 | 1.020x |
| `src/aot/lower/context.cp` | `src/aot/lower/context.rs` | 新增 | `decouple` | 640 | 596 | 0.931x |
| `src/aot/lower/definitions_of_getters.cp` | `src/aot/lower/definitions_of_getters.rs` | 新增 | `decouple` | 675 | 796 | 1.179x |
| `src/aot/lower/call.cp` | `src/aot/lower/call.rs` | 新增 | `decouple` | 869 | 916 | 1.054x |

### Phase 3 · Batch 188（**`src/aot/lower/**` 191/191 全部闭环** + 4 个 `src/aot/compile/` 起步，累计 1,879 / 1,879，AOT 450 / 479 = 93.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/counted_places.cp` | `src/aot/lower/counted_places.rs` | 新增 | `decouple` | 874 | 1,032 | 1.181x |
| `src/aot/lower/parts.cp` | `src/aot/lower/parts.rs` | 新增 | `decouple` | 875 | 870 | 0.994x |
| `src/aot/lower/fragment.cp` | `src/aot/lower/fragment.rs` | 新增 | `decouple` | 1,012 | 1,201 | 1.187x |
| `src/aot/lower/expression.cp` | `src/aot/lower/expression.rs` | 新增 | `decouple` | 1,039 | 1,238 | 1.192x |
| `src/aot/lower/quoted_source.cp` | `src/aot/lower/quoted_source.rs` | 新增 | `decouple` | 2,214 | 2,636 | 1.191x |
| `src/aot/lower/known_call.cp` | `src/aot/lower/known_call.rs` | 新增 | `decouple` | 2,219 | 2,412 | 1.087x |
| `src/aot/compile/paths.cp` | `src/aot/compile/paths.rs` | 新增 | `standalone` | 18 | 20 | 1.111x |
| `src/aot/compile/order_names.cp` | `src/aot/compile/order_names.rs` | 新增 | `decouple` | 94 | 109 | 1.160x |
| `src/aot/compile/removable/heritage.cp` | `src/aot/compile/removable/heritage.rs` | 新增 | `decouple` | 127 | 139 | 1.094x |
| `src/aot/compile/runtime_reach/module_reads.cp` | `src/aot/compile/runtime_reach/module_reads.rs` | 新增 | `decouple` | 189 | 212 | 1.122x |

### Phase 3 · Batch 189（9 个 `src/aot/compile/` 模块 + `src/aot/lib.cp`，累计 1,889 / 1,889，AOT 460 / 479 = 96.0%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/compile/program_reach/elements.cp` | `src/aot/compile/program_reach/elements.rs` | 新增 | `decouple` | 197 | 233 | 1.183x |
| `src/aot/compile/guessed_workers.cp` | `src/aot/compile/guessed_workers.rs` | 新增 | `decouple` | 235 | 263 | 1.119x |
| `src/aot/compile/runtime_reach/while_loading.cp` | `src/aot/compile/runtime_reach/while_loading.rs` | 新增 | `decouple` | 239 | 258 | 1.079x |
| `src/aot/compile/removable/dead_zone.cp` | `src/aot/compile/removable/dead_zone.rs` | 新增 | `decouple` | 251 | 291 | 1.159x |
| `src/aot/compile/link_stage.cp` | `src/aot/compile/link_stage.rs` | 新增 | `decouple` | 355 | 334 | 0.941x |
| `src/aot/compile/removable/unused.cp` | `src/aot/compile/removable/unused.rs` | 新增 | `decouple` | 368 | 385 | 1.046x |
| `src/aot/compile/program_reach/functions.cp` | `src/aot/compile/program_reach/functions.rs` | 新增 | `decouple` | 396 | 435 | 1.098x |
| `src/aot/compile/summary.cp` | `src/aot/compile/summary.rs` | 新增 | `decouple` | 548 | 571 | 1.042x |
| `src/aot/compile/module_list.cp` | `src/aot/compile/module_list.rs` | 新增 | `decouple` | 667 | 754 | 1.130x |
| `src/aot/lib.cp` | `src/aot/lib.rs` | 新增 | `decouple` | 40 | 47 | 1.175x |

### Phase 3 · Batch 190（`src/aot/` 10 个核心根模块，累计 1,899 / 1,899，**AOT 达 470 / 479 = 98.1%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/build.cp` | `src/aot/build.rs` | 新增 | `standalone` | 42 | 48 | 1.143x |
| `src/aot/module_list.cp` | `src/aot/module_list.rs` | 新增 | `standalone` | 61 | 71 | 1.164x |
| `src/aot/linked.cp` | `src/aot/linked.rs` | 新增 | `decouple` | 172 | 166 | 0.965x |
| `src/aot/diagnostic_codes.cp` | `src/aot/diagnostic_codes.rs` | 新增 | `decouple` | 264 | 271 | 1.027x |
| `src/aot/diagnostics.cp` | `src/aot/diagnostics.rs` | 新增 | `decouple` | 334 | 333 | 0.997x |
| `src/aot/known_helpers.cp` | `src/aot/known_helpers.rs` | 新增 | `decouple` | 408 | 455 | 1.115x |
| `src/aot/options.cp` | `src/aot/options.rs` | 新增 | `decouple` | 466 | 385 | 0.826x |
| `src/aot/engine.cp` | `src/aot/engine.rs` | 新增 | `decouple` | 510 | 440 | 0.863x |
| `src/aot/module_keys.cp` | `src/aot/module_keys.rs` | 新增 | `standalone` | 522 | 480 | 0.920x |
| `src/aot/statistics.cp` | `src/aot/statistics.rs` | 新增 | `decouple` | 538 | 446 | 0.829x |

### Phase 3 · Batch 191（**Phase 3 AOT 全部 479/479 = 100.0% 圆满收官！** 累计 1,908 / 1,908）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/compile.cp` | `src/aot/compile.rs` | 新增 | `decouple` | 911 | 851 | 0.934x |
| `src/aot/compile/program_reach/loaded_objects.cp` | `src/aot/compile/program_reach/loaded_objects.rs` | 新增 | `decouple` | 1,096 | 1,216 | 1.109x |
| `src/aot/compile/removable.cp` | `src/aot/compile/removable.rs` | 新增 | `decouple` | 1,222 | 1,338 | 1.095x |
| `src/aot/compile/lower_stage.cp` | `src/aot/compile/lower_stage.rs` | 新增 | `decouple` | 1,519 | 1,727 | 1.137x |
| `src/aot/compile/runtime_reach.cp` | `src/aot/compile/runtime_reach.rs` | 新增 | `decouple` | 1,789 | 2,036 | 1.138x |
| `src/aot/compile/load_stage.cp` | `src/aot/compile/load_stage.rs` | 新增 | `decouple` | 1,903 | 2,229 | 1.171x |
| `src/aot/compile/bind_stage.cp` | `src/aot/compile/bind_stage.rs` | 新增 | `decouple` | 2,119 | 2,468 | 1.165x |
| `src/aot/modules/commonjs_exports.cp` | `src/aot/modules/commonjs_exports.rs` | 新增 | `decouple` | 4,795 | 5,987 | 1.249x |
| `src/aot/compile/program_reach.cp` | `src/aot/compile/program_reach.rs` | 新增 | `decouple` | 4,976 | 5,913 | 1.188x |

### Phase 4 · Batch 192（AOT 测试文件解冻首批 10 文件，累计 1,918 / 1,918，Phase 4：10 / 201 = 5.0%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/tests/support/mod.cp` | `src/aot/tests/support/mod.rs` | 新增 | `decouple` | 18 | 18 | 1.000x |
| `src/aot/builtins/table/tests.cp` | `src/aot/builtins/table/tests.rs` | 新增 | `decouple` | 20 | 26 | 1.300x |
| `src/aot/compile/runtime_reach/known_regions_tests.cp` | `src/aot/compile/runtime_reach/known_regions_tests.rs` | 新增 | `decouple` | 23 | 35 | 1.522x |
| `src/aot/builtins/table/tests/by_name.cp` | `src/aot/builtins/table/tests/by_name.rs` | 新增 | `decouple` | 31 | 30 | 0.968x |
| `src/aot/modules/kept_frames_tests.cp` | `src/aot/modules/kept_frames_tests.rs` | 新增 | `decouple` | 47 | 52 | 1.106x |
| `src/aot/lower/call/callee/tests.cp` | `src/aot/lower/call/callee/tests.rs` | 新增 | `decouple` | 55 | 56 | 1.018x |
| `src/aot/emit/tests/output.cp` | `src/aot/emit/tests/output.rs` | 新增 | `standalone` | 61 | 61 | 1.000x |
| `src/aot/lower/call/tests.cp` | `src/aot/lower/call/tests.rs` | 新增 | `decouple` | 61 | 60 | 0.984x |
| `src/aot/builtins/resolve/tests/parts_of_a_file.cp` | `src/aot/builtins/resolve/tests/parts_of_a_file.rs` | 新增 | `decouple` | 62 | 66 | 1.065x |
| `src/aot/lower/expression/tests.cp` | `src/aot/lower/expression/tests.rs` | 新增 | `decouple` | 63 | 68 | 1.079x |

### Phase 4 · Batch 193（AOT 测试文件第 2 批 10 文件，累计 1,928 / 1,928，Phase 4：20 / 201 = 10.0%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/typescript/enums/tests.cp` | `src/aot/lower/typescript/enums/tests.rs` | 新增 | `decouple` | 65 | 55 | 0.846x |
| `src/aot/link/definitions/library_base_tests.cp` | `src/aot/link/definitions/library_base_tests.rs` | 新增 | `decouple` | 78 | 88 | 1.128x |
| `src/aot/load/made_own_require/tests_of_reads.cp` | `src/aot/load/made_own_require/tests_of_reads.rs` | 新增 | `decouple` | 80 | 71 | 0.887x |
| `src/aot/lower/scope/plan/tests/holders.cp` | `src/aot/lower/scope/plan/tests/holders.rs` | 新增 | `decouple` | 85 | 97 | 1.141x |
| `src/aot/builtins/resolve/tests/bindings.cp` | `src/aot/builtins/resolve/tests/bindings.rs` | 新增 | `decouple` | 86 | 103 | 1.198x |
| `src/aot/ir/tests/mod.cp` | `src/aot/ir/tests/mod.rs` | 新增 | `decouple` | 86 | 83 | 0.965x |
| `src/aot/diagnostics/tests.cp` | `src/aot/diagnostics/tests.rs` | 新增 | `decouple` | 87 | 89 | 1.023x |
| `src/aot/builtins/resolve/tests/stores_behind_tests.cp` | `src/aot/builtins/resolve/tests/stores_behind_tests.rs` | 新增 | `decouple` | 91 | 79 | 0.868x |
| `src/aot/load/import_functions/tests.cp` | `src/aot/load/import_functions/tests.rs` | 新增 | `decouple` | 91 | 73 | 0.802x |
| `src/aot/lower/switch/tests.cp` | `src/aot/lower/switch/tests.rs` | 新增 | `decouple` | 92 | 100 | 1.087x |

### Phase 4 · Batch 194（AOT 测试文件第 3 批 10 文件，累计 1,938 / 1,938，Phase 4：30 / 201 = 14.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/call/written_operands/tests.cp` | `src/aot/lower/call/written_operands/tests.rs` | 新增 | `decouple` | 94 | 81 | 0.862x |
| `src/aot/ir/testing.cp` | `src/aot/ir/testing.rs` | 新增 | `decouple` | 95 | 89 | 0.937x |
| `src/aot/report/wording/tests.cp` | `src/aot/report/wording/tests.rs` | 新增 | `decouple` | 97 | 97 | 1.000x |
| `src/aot/lower/call/intrinsic/tests/keys.cp` | `src/aot/lower/call/intrinsic/tests/keys.rs` | 新增 | `decouple` | 99 | 102 | 1.030x |
| `src/aot/emit/tests/positions.cp` | `src/aot/emit/tests/positions.rs` | 新增 | `standalone` | 104 | 119 | 1.144x |
| `src/aot/lower/scope/walk/tests.cp` | `src/aot/lower/scope/walk/tests.rs` | 新增 | `decouple` | 104 | 112 | 1.077x |
| `src/aot/builtins/table/tests/ids.cp` | `src/aot/builtins/table/tests/ids.rs` | 新增 | `decouple` | 105 | 123 | 1.171x |
| `src/aot/modules/tests/code_unit_order.cp` | `src/aot/modules/tests/code_unit_order.rs` | 新增 | `standalone` | 106 | 116 | 1.094x |
| `src/aot/builtins/resolve/tests/folding.cp` | `src/aot/builtins/resolve/tests/folding.rs` | 新增 | `decouple` | 108 | 126 | 1.167x |
| `src/aot/lower/control/tests.cp` | `src/aot/lower/control/tests.rs` | 新增 | `decouple` | 108 | 122 | 1.130x |

### Phase 4 · Batch 195（AOT 测试文件第 4 批 10 文件，累计 1,948 / 1,948，Phase 4：40 / 201 = 19.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/prelude/tests.cp` | `src/aot/prelude/tests.rs` | 新增 | `decouple` | 108 | 118 | 1.093x |
| `src/aot/builtins/names/tests.cp` | `src/aot/builtins/names/tests.rs` | 新增 | `decouple` | 109 | 109 | 1.000x |
| `src/aot/builtins/prototype_operations/tests.cp` | `src/aot/builtins/prototype_operations/tests.rs` | 新增 | `decouple` | 109 | 124 | 1.138x |
| `src/aot/lower/scope/plan/tests/stores_before_captures.cp` | `src/aot/lower/scope/plan/tests/stores_before_captures.rs` | 新增 | `decouple` | 109 | 109 | 1.000x |
| `src/aot/lower/module/left_out/tests.cp` | `src/aot/lower/module/left_out/tests.rs` | 新增 | `decouple` | 110 | 93 | 0.845x |
| `src/aot/lower/call/intrinsic/tests/control_flow.cp` | `src/aot/lower/call/intrinsic/tests/control_flow.rs` | 新增 | `decouple` | 112 | 116 | 1.036x |
| `src/aot/lower/module/library_functions/tests.cp` | `src/aot/lower/module/library_functions/tests.rs` | 新增 | `decouple` | 113 | 115 | 1.018x |
| `src/aot/modules/classes_passed_to_mixins/tests.cp` | `src/aot/modules/classes_passed_to_mixins/tests.rs` | 新增 | `decouple` | 123 | 102 | 0.829x |
| `src/aot/builtins/resolve/tests/calls_for_texts.cp` | `src/aot/builtins/resolve/tests/calls_for_texts.rs` | 新增 | `decouple` | 125 | 109 | 0.872x |
| `src/aot/modules/known_members/tests.cp` | `src/aot/modules/known_members/tests.rs` | 新增 | `decouple` | 125 | 122 | 0.976x |

### Phase 4 · Batch 196（AOT 测试文件第 5 批 10 文件，累计 1,958 / 1,958，Phase 4：50 / 201 = 24.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/link/definitions/family_tests.cp` | `src/aot/link/definitions/family_tests.rs` | 新增 | `decouple` | 131 | 134 | 1.023x |
| `src/aot/builtins/resolve/tests/quiet_calls.cp` | `src/aot/builtins/resolve/tests/quiet_calls.rs` | 新增 | `decouple` | 132 | 120 | 0.909x |
| `src/aot/modules/written_descriptor/tests.cp` | `src/aot/modules/written_descriptor/tests.rs` | 新增 | `decouple` | 133 | 143 | 1.075x |
| `src/aot/emit/tests/tasks.cp` | `src/aot/emit/tests/tasks.rs` | 新增 | `decouple` | 144 | 117 | 0.812x |
| `src/aot/ir/tests/sections.cp` | `src/aot/ir/tests/sections.rs` | 新增 | `decouple` | 144 | 139 | 0.965x |
| `src/aot/engine/testing.cp` | `src/aot/engine/testing.rs` | 新增 | `decouple` | 145 | 159 | 1.097x |
| `src/aot/lower/call/intrinsic/tests/misuses.cp` | `src/aot/lower/call/intrinsic/tests/misuses.rs` | 新增 | `decouple` | 146 | 124 | 0.849x |
| `src/aot/compile/imported_constant_tests.cp` | `src/aot/compile/imported_constant_tests.rs` | 新增 | `decouple` | 147 | 137 | 0.932x |
| `src/aot/report/statistics/tests.cp` | `src/aot/report/statistics/tests.rs` | 新增 | `decouple` | 147 | 139 | 0.946x |
| `src/aot/builtins/resolve/tests/module_cache.cp` | `src/aot/builtins/resolve/tests/module_cache.rs` | 新增 | `decouple` | 148 | 126 | 0.851x |

### Phase 4 · Batch 197（AOT 测试文件第 6 批 10 文件，累计 1,968 / 1,968，Phase 4：60 / 201 = 29.9%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/builtins/resolve/tests/unknown_loads.cp` | `src/aot/builtins/resolve/tests/unknown_loads.rs` | 新增 | `decouple` | 156 | 171 | 1.096x |
| `src/aot/ir/tests/entry_parameters.cp` | `src/aot/ir/tests/entry_parameters.rs` | 新增 | `decouple` | 157 | 180 | 1.146x |
| `src/aot/load/asked_by_test_runner.cp` | `src/aot/load/asked_by_test_runner.rs` | 新增 | `decouple` | 160 | 147 | 0.919x |
| `src/aot/builtins/intrinsics/tests.cp` | `src/aot/builtins/intrinsics/tests.rs` | 新增 | `decouple` | 165 | 188 | 1.139x |
| `src/aot/ir/name_class/tests.cp` | `src/aot/ir/name_class/tests.rs` | 新增 | `decouple` | 167 | 174 | 1.042x |
| `src/aot/lower/module/runtime_value/tests.cp` | `src/aot/lower/module/runtime_value/tests.rs` | 新增 | `decouple` | 170 | 165 | 0.971x |
| `src/aot/builtins/resolve/tests/evaluated_text.cp` | `src/aot/builtins/resolve/tests/evaluated_text.rs` | 新增 | `decouple` | 173 | 206 | 1.191x |
| `src/aot/load/source_provider/tests.cp` | `src/aot/load/source_provider/tests.rs` | 新增 | `decouple` | 190 | 220 | 1.158x |
| `src/aot/lower/scope/plan/tests/loop_updates.cp` | `src/aot/lower/scope/plan/tests/loop_updates.rs` | 新增 | `decouple` | 192 | 173 | 0.901x |
| `src/aot/modules/test_run_names_handed_on.cp` | `src/aot/modules/test_run_names_handed_on.rs` | 新增 | `decouple` | 196 | 221 | 1.128x |

### Phase 4 · Batch 198（AOT 测试文件第 7 批 10 文件，累计 1,978 / 1,978，Phase 4：70 / 201 = 34.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/builtins/resolve/tests/aliases.cp` | `src/aot/builtins/resolve/tests/aliases.rs` | 新增 | `decouple` | 203 | 174 | 0.857x |
| `src/aot/ir/tests/property_keys.cp` | `src/aot/ir/tests/property_keys.rs` | 新增 | `decouple` | 208 | 214 | 1.029x |
| `src/aot/lower/scope/plan/tests.cp` | `src/aot/lower/scope/plan/tests.rs` | 新增 | `decouple` | 209 | 214 | 1.024x |
| `src/aot/lower/condition/tested_field.cp` | `src/aot/lower/condition/tested_field.rs` | 新增 | `decouple` | 218 | 191 | 0.876x |
| `src/aot/builtins/resolve/tests/runtime_dialect.cp` | `src/aot/builtins/resolve/tests/runtime_dialect.rs` | 新增 | `decouple` | 220 | 188 | 0.855x |
| `src/aot/builtins/type_paths/tests.cp` | `src/aot/builtins/type_paths/tests.rs` | 新增 | `decouple` | 224 | 217 | 0.969x |
| `src/aot/ir/tests/references.cp` | `src/aot/ir/tests/references.rs` | 新增 | `decouple` | 225 | 219 | 0.973x |
| `src/aot/report/testing.cp` | `src/aot/report/testing.rs` | 新增 | `decouple` | 225 | 215 | 0.956x |
| `src/aot/builtins/table/tests/syntax.cp` | `src/aot/builtins/table/tests/syntax.rs` | 新增 | `decouple` | 226 | 257 | 1.137x |
| `src/aot/diagnostics/tests/effects.cp` | `src/aot/diagnostics/tests/effects.rs` | 新增 | `decouple` | 336 | 281 | 0.836x |

### Phase 4 · Batch 199（AOT 测试文件第 8 批 10 文件，累计 1,988 / 1,988，Phase 4：80 / 201 = 39.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/scope/testing.cp` | `src/aot/lower/scope/testing.rs` | 新增 | `decouple` | 226 | 230 | 1.018x |
| `src/aot/lower/call/intrinsic/tests/operations.cp` | `src/aot/lower/call/intrinsic/tests/operations.rs` | 新增 | `decouple` | 227 | 241 | 1.062x |
| `src/aot/lower/scope/plan/tests/evals.cp` | `src/aot/lower/scope/plan/tests/evals.rs` | 新增 | `decouple` | 228 | 235 | 1.031x |
| `src/aot/modules/failures/tests.cp` | `src/aot/modules/failures/tests.rs` | 新增 | `decouple` | 238 | 282 | 1.185x |
| `src/aot/modules/requests/tests/module_set.cp` | `src/aot/modules/requests/tests/module_set.rs` | 新增 | `decouple` | 238 | 225 | 0.945x |
| `src/aot/builtins/table/tests/modules.cp` | `src/aot/builtins/table/tests/modules.rs` | 新增 | `decouple` | 240 | 250 | 1.042x |
| `src/aot/lower/counted_places/tests.cp` | `src/aot/lower/counted_places/tests.rs` | 新增 | `decouple` | 246 | 204 | 0.829x |
| `src/aot/emit/layout/tests.cp` | `src/aot/emit/layout/tests.rs` | 新增 | `decouple` | 247 | 237 | 0.960x |
| `src/aot/report/file_counts/tests.cp` | `src/aot/report/file_counts/tests.rs` | 新增 | `decouple` | 250 | 209 | 0.836x |
| `src/aot/report/build_rows/tests.cp` | `src/aot/report/build_rows/tests.rs` | 新增 | `decouple` | 261 | 235 | 0.900x |

### Phase 4 · Batch 200（AOT 测试文件第 9 批 10 文件，累计 1,998 / 1,998，Phase 4：90 / 201 = 44.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/ir/wtf8/tests.cp` | `src/aot/ir/wtf8/tests.rs` | 新增 | `decouple` | 265 | 233 | 0.879x |
| `src/aot/lower/scope/plan/tests/namespaces.cp` | `src/aot/lower/scope/plan/tests/namespaces.rs` | 新增 | `decouple` | 268 | 230 | 0.858x |
| `src/aot/modules/referents/named_value_tests.cp` | `src/aot/modules/referents/named_value_tests.rs` | 新增 | `decouple` | 275 | 234 | 0.851x |
| `src/aot/modules/evicted/tests.cp` | `src/aot/modules/evicted/tests.rs` | 新增 | `decouple` | 291 | 233 | 0.801x |
| `src/aot/builtins/resolve/stores_behind_tests.cp` | `src/aot/builtins/resolve/stores_behind_tests.rs` | 新增 | `decouple` | 294 | 336 | 1.143x |
| `src/aot/report/guards/tests.cp` | `src/aot/report/guards/tests.rs` | 新增 | `decouple` | 299 | 290 | 0.970x |
| `src/aot/ir/tests/edge_results.cp` | `src/aot/ir/tests/edge_results.rs` | 新增 | `decouple` | 306 | 270 | 0.882x |
| `src/aot/lower/scope/plan/tests/module_level.cp` | `src/aot/lower/scope/plan/tests/module_level.rs` | 新增 | `decouple` | 317 | 258 | 0.814x |
| `src/aot/lower/call/intrinsic/tests/calls.cp` | `src/aot/lower/call/intrinsic/tests/calls.rs` | 新增 | `decouple` | 320 | 261 | 0.816x |
| `src/aot/ir/print_body/tests.cp` | `src/aot/ir/print_body/tests.rs` | 新增 | `decouple` | 327 | 263 | 0.804x |

### Phase 4 · Batch 201（`test_run_loads`/`test_run_report`/`test_runs` 全部 10 文件闭环，**累计突破 2,000：2,008 / 2,008**，Phase 4：100 / 201 = 49.8%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/test_run_loads/factories_in_flight.cp` | `src/aot/test_run_loads/factories_in_flight.rs` | 新增 | `decouple` | 188 | 222 | 1.181x |
| `src/aot/test_run_loads/changed_on_disk.cp` | `src/aot/test_run_loads/changed_on_disk.rs` | 新增 | `decouple` | 240 | 281 | 1.171x |
| `src/aot/test_runs/out_of_sight.cp` | `src/aot/test_runs/out_of_sight.rs` | 新增 | `decouple` | 245 | 232 | 0.947x |
| `src/aot/test_run_loads/keys_of_cache.cp` | `src/aot/test_run_loads/keys_of_cache.rs` | 新增 | `decouple` | 338 | 384 | 1.136x |
| `src/aot/test_run_report/mod.cp` | `src/aot/test_run_report/mod.rs` | 新增 | `decouple` | 353 | 373 | 1.057x |
| `src/aot/test_run_loads/mod.cp` | `src/aot/test_run_loads/mod.rs` | 新增 | `decouple` | 425 | 496 | 1.167x |
| `src/aot/test_runs/mod.cp` | `src/aot/test_runs/mod.rs` | 新增 | `decouple` | 643 | 770 | 1.198x |
| `src/aot/test_runs/texts.cp` | `src/aot/test_runs/texts.rs` | 新增 | `decouple` | 970 | 1,135 | 1.170x |
| `src/aot/test_runs/names_from_outside.cp` | `src/aot/test_runs/names_from_outside.rs` | 新增 | `decouple` | 1,089 | 1,095 | 1.006x |
| `src/aot/test_runs/files_of_run.cp` | `src/aot/test_runs/files_of_run.rs` | 新增 | `decouple` | 1,759 | 2,095 | 1.191x |

### Phase 4 · Batch 202（AOT 测试文件第 11 批 10 文件，累计 2,018 / 2,018，**Phase 4 正式过半：110 / 201 = 54.7%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/load/react_compiler/tests.cp` | `src/aot/load/react_compiler/tests.rs` | 新增 | `decouple` | 440 | 463 | 1.052x |
| `src/aot/lower/condition/leaf_test.cp` | `src/aot/lower/condition/leaf_test.rs` | 新增 | `decouple` | 441 | 473 | 1.073x |
| `src/aot/lower/fragment/tests.cp` | `src/aot/lower/fragment/tests.rs` | 新增 | `decouple` | 441 | 528 | 1.197x |
| `src/aot/load/runtime_host/tests.cp` | `src/aot/load/runtime_host/tests.rs` | 新增 | `decouple` | 442 | 374 | 0.846x |
| `src/aot/modules/interop/tests.cp` | `src/aot/modules/interop/tests.rs` | 新增 | `decouple` | 448 | 362 | 0.808x |
| `src/aot/ir/tests/builder.cp` | `src/aot/ir/tests/builder.rs` | 新增 | `decouple` | 454 | 439 | 0.967x |
| `src/aot/compile/program_reach/tests.cp` | `src/aot/compile/program_reach/tests.rs` | 新增 | `decouple` | 470 | 395 | 0.840x |
| `src/aot/ir/tests/random_graphs.cp` | `src/aot/ir/tests/random_graphs.rs` | 新增 | `decouple` | 473 | 381 | 0.805x |
| `src/aot/builtins/resolve/tests/imports.cp` | `src/aot/builtins/resolve/tests/imports.rs` | 新增 | `decouple` | 476 | 420 | 0.882x |
| `src/aot/ir/tests/graphs.cp` | `src/aot/ir/tests/graphs.rs` | 新增 | `decouple` | 481 | 421 | 0.875x |

### Phase 4 · Batch 203（AOT 测试文件第 12 批 10 文件，累计 2,028 / 2,028，Phase 4：120 / 201 = 59.7%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/scope/plan/tests/forms.cp` | `src/aot/lower/scope/plan/tests/forms.rs` | 新增 | `decouple` | 489 | 397 | 0.812x |
| `src/aot/report/summary/tests.cp` | `src/aot/report/summary/tests.rs` | 新增 | `decouple` | 495 | 470 | 0.949x |
| `src/aot/ir/type_union/tests.cp` | `src/aot/ir/type_union/tests.rs` | 新增 | `decouple` | 342 | 410 | 1.199x |
| `src/aot/builtins/resolve/tests/long_sources.cp` | `src/aot/builtins/resolve/tests/long_sources.rs` | 新增 | `decouple` | 349 | 318 | 0.911x |
| `src/aot/lower/layouts/containers/tests.cp` | `src/aot/lower/layouts/containers/tests.rs` | 新增 | `decouple` | 349 | 299 | 0.857x |
| `src/aot/ir/tests/strings.cp` | `src/aot/ir/tests/strings.rs` | 新增 | `decouple` | 351 | 299 | 0.852x |
| `src/aot/lower/scope/walk/tests/functions.cp` | `src/aot/lower/scope/walk/tests/functions.rs` | 新增 | `decouple` | 355 | 302 | 0.851x |
| `src/aot/builtins/resolve/tests/module_values.cp` | `src/aot/builtins/resolve/tests/module_values.rs` | 新增 | `decouple` | 361 | 298 | 0.825x |
| `src/aot/load/react_compiler/tests/unchanged.cp` | `src/aot/load/react_compiler/tests/unchanged.rs` | 新增 | `decouple` | 363 | 295 | 0.813x |
| `src/aot/link/program_keys/tests.cp` | `src/aot/link/program_keys/tests.rs` | 新增 | `decouple` | 374 | 339 | 0.906x |

### Phase 4 · Batch 204（AOT 测试文件第 13 批 10 文件，累计 2,038 / 2,038，Phase 4：130 / 201 = 64.7%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/scope/walk/tests/evals.cp` | `src/aot/lower/scope/walk/tests/evals.rs` | 新增 | `decouple` | 375 | 310 | 0.827x |
| `src/aot/compile/removable/tests.cp` | `src/aot/compile/removable/tests.rs` | 新增 | `decouple` | 378 | 324 | 0.857x |
| `src/aot/diagnostics/tests/sink.cp` | `src/aot/diagnostics/tests/sink.rs` | 新增 | `decouple` | 380 | 343 | 0.903x |
| `src/aot/ir/tests/body.cp` | `src/aot/ir/tests/body.rs` | 新增 | `decouple` | 381 | 317 | 0.832x |
| `src/aot/diagnostics/tests/front_end.cp` | `src/aot/diagnostics/tests/front_end.rs` | 新增 | `decouple` | 384 | 310 | 0.807x |
| `src/aot/compile/program_reach/function_tests.cp` | `src/aot/compile/program_reach/function_tests.rs` | 新增 | `decouple` | 388 | 317 | 0.817x |
| `src/aot/lower/scope/plan/tests/classes.cp` | `src/aot/lower/scope/plan/tests/classes.rs` | 新增 | `decouple` | 393 | 317 | 0.807x |
| `src/aot/load/import_meta_glob/tests.cp` | `src/aot/load/import_meta_glob/tests.rs` | 新增 | `decouple` | 396 | 422 | 1.066x |
| `src/aot/diagnostics/tests/engine_records.cp` | `src/aot/diagnostics/tests/engine_records.rs` | 新增 | `decouple` | 400 | 401 | 1.002x |
| `src/aot/builtins/resolve/tests/paths.cp` | `src/aot/builtins/resolve/tests/paths.rs` | 新增 | `decouple` | 402 | 323 | 0.803x |

### Phase 4 · Batch 205（AOT 测试文件第 14 批 10 文件，累计 2,048 / 2,048，Phase 4：140 / 201 = 69.7%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/compile/runtime_reach_tests.cp` | `src/aot/compile/runtime_reach_tests.rs` | 新增 | `decouple` | 402 | 331 | 0.823x |
| `src/aot/lower/scope/plan/tests/tables.cp` | `src/aot/lower/scope/plan/tests/tables.rs` | 新增 | `decouple` | 406 | 350 | 0.862x |
| `src/aot/load/react_compiler/tests/types.cp` | `src/aot/load/react_compiler/tests/types.rs` | 新增 | `decouple` | 407 | 328 | 0.806x |
| `src/aot/modules/testing.cp` | `src/aot/modules/testing.rs` | 新增 | `decouple` | 410 | 354 | 0.863x |
| `src/aot/lower/data/values/tests.cp` | `src/aot/lower/data/values/tests.rs` | 新增 | `decouple` | 418 | 341 | 0.816x |
| `src/aot/modules/referents/tests.cp` | `src/aot/modules/referents/tests.rs` | 新增 | `decouple` | 419 | 337 | 0.804x |
| `src/aot/lower/scope/walk/tests/classes.cp` | `src/aot/lower/scope/walk/tests/classes.rs` | 新增 | `decouple` | 422 | 339 | 0.803x |
| `src/aot/lower/call/intrinsic/tests.cp` | `src/aot/lower/call/intrinsic/tests.rs` | 新增 | `decouple` | 427 | 342 | 0.801x |
| `src/aot/ir/print_names/tests.cp` | `src/aot/ir/print_names/tests.rs` | 新增 | `decouple` | 433 | 361 | 0.834x |
| `src/aot/modules/evicted/tests_of_test_runs.cp` | `src/aot/modules/evicted/tests_of_test_runs.rs` | 新增 | `decouple` | 433 | 352 | 0.813x |

### Phase 4 · Batch 206（AOT 测试文件第 15 批 10 文件，累计 2,058 / 2,058，**Phase 4 达 150 / 201 = 74.6%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/engine/used_features/tests.cp` | `src/aot/engine/used_features/tests.rs` | 新增 | `decouple` | 435 | 368 | 0.846x |
| `src/aot/compile/barrel_tests.cp` | `src/aot/compile/barrel_tests.rs` | 新增 | `decouple` | 439 | 361 | 0.822x |
| `src/aot/lower/scope/plan/tests/captures.cp` | `src/aot/lower/scope/plan/tests/captures.rs` | 新增 | `decouple` | 496 | 516 | 1.040x |
| `src/aot/report/obfuscation_map/tests.cp` | `src/aot/report/obfuscation_map/tests.rs` | 新增 | `decouple` | 498 | 528 | 1.060x |
| `src/aot/test_run_report/tests.cp` | `src/aot/test_run_report/tests.rs` | 新增 | `decouple` | 509 | 497 | 0.976x |
| `src/aot/load/builtin_uses/tests.cp` | `src/aot/load/builtin_uses/tests.rs` | 新增 | `decouple` | 518 | 474 | 0.915x |
| `src/aot/engine/tests.cp` | `src/aot/engine/tests.rs` | 新增 | `decouple` | 522 | 461 | 0.883x |
| `src/aot/link/tests.cp` | `src/aot/link/tests.rs` | 新增 | `decouple` | 536 | 457 | 0.853x |
| `src/aot/load/react_compiler/tests/output.cp` | `src/aot/load/react_compiler/tests/output.rs` | 新增 | `decouple` | 536 | 455 | 0.849x |
| `src/aot/compile/known_member_tests.cp` | `src/aot/compile/known_member_tests.rs` | 新增 | `decouple` | 543 | 448 | 0.825x |

### Phase 4 · Batch 207（AOT 测试文件第 16 批 10 文件，累计 2,068 / 2,068，Phase 4：160 / 201 = 79.6%）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/lower/scope/walk/tests/statements.cp` | `src/aot/lower/scope/walk/tests/statements.rs` | 新增 | `decouple` | 559 | 459 | 0.821x |
| `src/aot/builtins/resolve/tests.cp` | `src/aot/builtins/resolve/tests.rs` | 新增 | `decouple` | 562 | 468 | 0.833x |
| `src/aot/link/testing.cp` | `src/aot/link/testing.rs` | 新增 | `decouple` | 574 | 487 | 0.848x |
| `src/aot/ir/tests/handlers.cp` | `src/aot/ir/tests/handlers.rs` | 新增 | `decouple` | 586 | 669 | 1.142x |
| `src/aot/modules/order/tests.cp` | `src/aot/modules/order/tests.rs` | 新增 | `decouple` | 594 | 598 | 1.007x |
| `src/aot/lower/module/library/tests.cp` | `src/aot/lower/module/library/tests.rs` | 新增 | `decouple` | 634 | 649 | 1.024x |
| `src/aot/link/definitions/tests.cp` | `src/aot/link/definitions/tests.rs` | 新增 | `decouple` | 644 | 685 | 1.064x |
| `src/aot/lower/captures/tests.cp` | `src/aot/lower/captures/tests.rs` | 新增 | `decouple` | 650 | 700 | 1.077x |
| `src/aot/builtins/resolve/tests/module_objects.cp` | `src/aot/builtins/resolve/tests/module_objects.rs` | 新增 | `decouple` | 653 | 530 | 0.812x |
| `src/aot/tests/support/check_lines.cp` | `src/aot/tests/support/check_lines.rs` | 新增 | `decouple` | 665 | 741 | 1.114x |

### Phase 4 · Batch 208（AOT 测试文件第 17 批 10 文件，累计 2,078 / 2,078，**Phase 4 突破 80%：170 / 201 = 84.6%**）
| CP 文件 | 来源 (`bun-v1.5.0`) | 类型 | CP 生态适配 | Rust 行 | CP 行 | 比例 |
|---|---|---|---|---:|---:|---:|
| `src/aot/tests/support/commands.cp` | `src/aot/tests/support/commands.rs` | 新增 | `decouple` | 675 | 630 | 0.933x |
| `src/aot/ir/tests/types.cp` | `src/aot/ir/tests/types.rs` | 新增 | `decouple` | 681 | 620 | 0.910x |
| `src/aot/builtins/runtime_uses/tests.cp` | `src/aot/builtins/runtime_uses/tests.rs` | 新增 | `decouple` | 738 | 765 | 1.037x |
| `src/aot/report/outline/tests.cp` | `src/aot/report/outline/tests.rs` | 新增 | `decouple` | 742 | 800 | 1.078x |
| `src/aot/lower/context/tests.cp` | `src/aot/lower/context/tests.rs` | 新增 | `decouple` | 752 | 699 | 0.930x |
| `src/aot/builtins/resolve/tests/written_members.cp` | `src/aot/builtins/resolve/tests/written_members.rs` | 新增 | `decouple` | 759 | 631 | 0.831x |
| `src/aot/report/runtime_use/tests.cp` | `src/aot/report/runtime_use/tests.rs` | 新增 | `decouple` | 761 | 719 | 0.945x |
| `src/aot/load/plugin_modules/tests.cp` | `src/aot/load/plugin_modules/tests.rs` | 新增 | `decouple` | 776 | 665 | 0.857x |
| `src/aot/modules/test_replacements.cp` | `src/aot/modules/test_replacements.rs` | 新增 | `decouple` | 783 | 815 | 1.041x |
| `src/aot/modules/tests.cp` | `src/aot/modules/tests.rs` | 新增 | `decouple` | 794 | 659 | 0.830x |
| `src/aot/builtins/table/tests/lookup.cp` | `src/aot/builtins/table/tests/lookup.rs` | 新增 | `decouple` | 801 | 930 | 1.161x |
| `src/aot/builtins/resolve/tests/unknown_keys.cp` | `src/aot/builtins/resolve/tests/unknown_keys.rs` | 新增 | `decouple` | 806 | 819 | 1.016x |
| `src/aot/emit/tests.cp` | `src/aot/emit/tests.rs` | 新增 | `decouple` | 853 | 761 | 0.892x |
| `src/aot/compile/testing.cp` | `src/aot/compile/testing.rs` | 新增 | `decouple` | 856 | 725 | 0.847x |
| `src/aot/modules/graph/tests.cp` | `src/aot/modules/graph/tests.rs` | 新增 | `decouple` | 865 | 788 | 0.911x |
| `src/aot/lower/expression/global_path/tests.cp` | `src/aot/lower/expression/global_path/tests.rs` | 新增 | `decouple` | 917 | 768 | 0.838x |
| `src/aot/test_run_loads/tests.cp` | `src/aot/test_run_loads/tests.rs` | 新增 | `decouple` | 920 | 748 | 0.813x |
| `src/aot/load/sources/tests.cp` | `src/aot/load/sources/tests.rs` | 新增 | `decouple` | 947 | 1115 | 1.177x |
| `src/aot/modules/test_run_evictions.cp` | `src/aot/modules/test_run_evictions.rs` | 新增 | `decouple` | 956 | 1145 | 1.198x |
| `src/aot/tests/support/test_file.cp` | `src/aot/tests/support/test_file.rs` | 新增 | `decouple` | 1029 | 1122 | 1.090x |
| `src/aot/modules/requests/tests.cp` | `src/aot/modules/requests/tests.rs` | 新增 | `decouple` | 1076 | 921 | 0.856x |
| `src/aot/ir/finish/tests.cp` | `src/aot/ir/finish/tests.rs` | 新增 | `decouple` | 1088 | 1171 | 1.076x |
| `src/aot/lower/types/tests.cp` | `src/aot/lower/types/tests.rs` | 新增 | `decouple` | 1145 | 917 | 0.801x |
| `src/aot/compile/module_reach_tests.cp` | `src/aot/compile/module_reach_tests.rs` | 新增 | `decouple` | 1278 | 1473 | 1.153x |
| `src/aot/link/module_records/tests.cp` | `src/aot/link/module_records/tests.rs` | 新增 | `decouple` | 1297 | 1512 | 1.166x |
| `src/aot/lower/module/test_run_ways.cp` | `src/aot/lower/module/test_run_ways.rs` | 新增 | `decouple` | 1372 | 1598 | 1.165x |
| `src/aot/tests/ir_tests.cp` | `src/aot/tests/ir_tests.rs` | 新增 | `decouple` | 1374 | 1483 | 1.079x |
| `src/aot/modules/exports/tests.cp` | `src/aot/modules/exports/tests.rs` | 新增 | `decouple` | 1418 | 1260 | 0.889x |
| `src/aot/ir/ssa/tests.cp` | `src/aot/ir/ssa/tests.rs` | 新增 | `decouple` | 1419 | 1693 | 1.193x |
| `src/aot/builtins/resolve/tests/exposure.cp` | `src/aot/builtins/resolve/tests/exposure.rs` | 新增 | `decouple` | 1462 | 1754 | 1.200x |
| `src/aot/load/test_runner_names.cp` | `src/aot/load/test_runner_names.rs` | 新增 | `decouple` | 1480 | 1251 | 0.845x |
| `src/aot/modules/plan/tests.cp` | `src/aot/modules/plan/tests.rs` | 新增 | `decouple` | 1541 | 1562 | 1.014x |
| `src/aot/load/host/tests.cp` | `src/aot/load/host/tests.rs` | 新增 | `decouple` | 1575 | 1821 | 1.156x |
| `src/aot/known_helpers/tests.cp` | `src/aot/known_helpers/tests.rs` | 新增 | `decouple` | 1578 | 1842 | 1.167x |
| `src/aot/modules/imports/tests.cp` | `src/aot/modules/imports/tests.rs` | 新增 | `decouple` | 1607 | 1908 | 1.187x |
| `src/aot/test_runs/tests.cp` | `src/aot/test_runs/tests.rs` | 新增 | `decouple` | 1722 | 1411 | 0.819x |
| `src/aot/lower/module/test_run_tests.cp` | `src/aot/lower/module/test_run_tests.rs` | 新增 | `decouple` | 1810 | 1444 | 0.798x |
| `src/aot/compile/tests.cp` | `src/aot/compile/tests.rs` | 新增 | `decouple` | 1826 | 2136 | 1.170x |
| `src/aot/modules/commonjs_exports/tests.cp` | `src/aot/modules/commonjs_exports/tests.rs` | 新增 | `decouple` | 2022 | 2200 | 1.088x |
| `src/aot/report/causes/tests.cp` | `src/aot/report/causes/tests.rs` | 新增 | `decouple` | 2574 | 3057 | 1.188x |
| `src/aot/load/contents/tests.cp` | `src/aot/load/contents/tests.rs` | 新增 | `decouple` | 2911 | 2415 | 0.830x |
| `src/dns/client/error.cp` | `src/dns/client/error.rs` | 新增 | `standalone` | 56 | 53 | 0.946x |
| `src/dns/client/name.cp` | `src/dns/client/name.rs` | 新增 | `standalone` | 172 | 176 | 1.023x |
| `src/dns/client/sort.cp` | `src/dns/client/sort.rs` | 新增 | `standalone` | 104 | 121 | 1.163x |
| `src/dns/client/hosts.cp` | `src/dns/client/hosts.rs` | 新增 | `standalone` | 92 | 113 | 1.228x |
| `src/dns/client/cache.cp` | `src/dns/client/cache.rs` | 新增 | `standalone` | 107 | 119 | 1.112x |
| `src/dns/client/system.cp` | `src/dns/client/system.rs` | 新增 | `standalone` | 114 | 135 | 1.184x |
| `src/dns/os/macos.cp` | `src/dns/os/macos.rs` | 新增 | `standalone` | 104 | 116 | 1.115x |
| `src/dns/os/windows.cp` | `src/dns/os/windows.rs` | 新增 | `standalone` | 269 | 317 | 1.178x |
| `src/dns/os.cp` | `src/dns/os.rs` | 新增 | `standalone` | 335 | 364 | 1.087x |
| `src/dns/client/config.cp` | `src/dns/client/config.rs` | 新增 | `standalone` | 228 | 269 | 1.180x |
| `src/dns/client/servers.cp` | `src/dns/client/servers.rs` | 新增 | `standalone` | 285 | 292 | 1.025x |
| `src/dns/client/message.cp` | `src/dns/client/message.rs` | 新增 | `standalone` | 581 | 676 | 1.164x |
| `src/dns/client/lib.cp` | `src/dns/client/lib.rs` | 新增 | `standalone` | 39 | 42 | 1.077x |
| `src/dns/client/client.cp` | `src/dns/client/client.rs` | 新增 | `standalone` | 280 | 332 | 1.186x |
| `src/dns/client/lookup.cp` | `src/dns/client/lookup.rs` | 新增 | `standalone` | 367 | 437 | 1.191x |
| `src/dns/client/transport.cp` | `src/dns/client/transport.rs` | 新增 | `standalone` | 1099 | 1306 | 1.188x |
| `src/dns/lib.cp` | `src/dns/lib.rs` | 修改 | `decouple` | 665 | 701 | 1.054x |
| `src/dns/client/tests/client/main.cp` | `src/dns/client/tests/client/main.rs` | 新增 | `standalone` | 16 | 16 | 1.000x |
| `src/dns/client/tests/client/reverse.cp` | `src/dns/client/tests/client/reverse.rs` | 新增 | `standalone` | 79 | 90 | 1.139x |
| `src/dns/client/tests/client/wire.cp` | `src/dns/client/tests/client/wire.rs` | 新增 | `standalone` | 87 | 92 | 1.057x |
| `src/dns/client/tests/client/hosts.cp` | `src/dns/client/tests/client/hosts.rs` | 新增 | `standalone` | 141 | 145 | 1.028x |
| `src/dns/client/tests/client/sort.cp` | `src/dns/client/tests/client/sort.rs` | 新增 | `standalone` | 174 | 184 | 1.057x |
| `src/dns/client/tests/client/names.cp` | `src/dns/client/tests/client/names.rs` | 新增 | `standalone` | 178 | 190 | 1.067x |
| `src/dns/client/tests/client/cache.cp` | `src/dns/client/tests/client/cache.rs` | 新增 | `standalone` | 206 | 230 | 1.117x |
| `src/dns/client/tests/client/records.cp` | `src/dns/client/tests/client/records.rs` | 新增 | `standalone` | 386 | 462 | 1.197x |
| `src/dns/client/tests/client/config.cp` | `src/dns/client/tests/client/config.rs` | 新增 | `standalone` | 447 | 470 | 1.051x |
| `src/dns/client/tests/client/machine.cp` | `src/dns/client/tests/client/machine.rs` | 新增 | `standalone` | 607 | 723 | 1.191x |
| `src/dns/client/tests/client/lookup.cp` | `src/dns/client/tests/client/lookup.rs` | 新增 | `standalone` | 641 | 738 | 1.151x |
| `src/dns/client/tests/client/servers.cp` | `src/dns/client/tests/client/servers.rs` | 新增 | `standalone` | 1062 | 1232 | 1.160x |
| `src/dns/client/tests/client/transport.cp` | `src/dns/client/tests/client/transport.rs` | 新增 | `standalone` | 1668 | 1910 | 1.145x |
