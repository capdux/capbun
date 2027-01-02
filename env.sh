# === 1. 构建并发（多个 agy 共用一台机器，必须限流） ===
# 单次编译最多 24 个并行任务；系统负载超过 72 时不再启动新任务（-l）
export AGY_BUILD_JOBS=24
export AGY_BUILD_LOAD=72
export MAKEFLAGS="-j${AGY_BUILD_JOBS} -l${AGY_BUILD_LOAD}"
export NINJA_FLAGS="-j${AGY_BUILD_JOBS} -l${AGY_BUILD_LOAD}"
export CMAKE_BUILD_PARALLEL_LEVEL=${AGY_BUILD_JOBS}
export MAX_JOBS=${AGY_BUILD_JOBS}
export NINJA_STATUS="[%f/%t %s] "
# 注意：ninja 本身不读 NINJA_FLAGS；真正的限流由 /usr/local/sbin/ninja 包装脚本强制执行

# === 2. 编译器与链接器优化 ===
export CMAKE_GENERATOR=Ninja
export CC="clang"
export CXX="clang++"
export CFLAGS="-pipe"
export CXXFLAGS="-pipe"
export LDFLAGS="-fuse-ld=lld"

# === 3. 缓存与临时目录控制（全部落 /data，避免占满 /） ===
export ZIG_GLOBAL_CACHE_DIR="/data/bun-cache/zig/global"
export ZIG_LOCAL_CACHE_DIR="/data/bun-cache/zig/local"
export CCACHE_DIR="/data/ccache"
export CCACHE_MAXSIZE=15G
export BUN_INSTALL_CACHE_DIR="/data/bun-cache/install"
export XDG_CACHE_HOME="/data/cache"

export TMPDIR="/data/tmp"
export BUN_TMPDIR="/data/tmp"
export TEMP="/data/tmp"
export TMP="/data/tmp"
export AOT_ENGINE_DIRECTORY="/root/.bun/build-cache/webkit-98ba5155977261a0/Source/JavaScriptCore/aot"
export BUN_ENABLE_AOT_CODEGEN=1
mkdir -p "$ZIG_GLOBAL_CACHE_DIR" "$ZIG_LOCAL_CACHE_DIR" "$CCACHE_DIR" "$BUN_INSTALL_CACHE_DIR" "$XDG_CACHE_HOME" "$TMPDIR"
chmod 1777 "$TMPDIR"

# === 4. 工具链路径劫持与版本锁定 ===
# 注意顺序：先劫持本地 clang，再加载 zig 0.15.2，确保优先级
export PATH="$(pwd)/.local-bin:$PATH"
export PATH="/root/.local/share/zvm/0.15.2:$PATH"
# ninja 限流包装必须排在最前面，确保任何 ninja 调用都经过它
export PATH="/usr/local/sbin:$PATH"

echo "✅ 编译环境加载完毕 (TMPDIR=${TMPDIR}, 并发≤${AGY_BUILD_JOBS}, 负载上限${AGY_BUILD_LOAD})"
