// Source: bun-v1.5.0 src/jsc/resolve_path_jsc.rs | Eco: bun-only
//! C++ export that joins a path against the VM's cwd. Lives in `jsc/` because
//! it reaches into `globalObject.bunVM().transpiler.fs`; `paths/` is JSC-free.
//! Referenced from `PathInlines.h`.

struct DeinitGuard<T> { val: T, ~init() { _.val.deinit(); } }

fn copyTrailingSep(buf: *std.array_list.Managed(u8), input: []const u8) {
    if (input.len == 0) return;
    const last = input[input.len - 1];
    if (!bun.path.Platform.auto.isSeparator(last)) return;
    if (buf.items.len > 0 && bun.path.Platform.auto.isSeparator(buf.items[buf.items.len - 1])) return;
    bun.handleOom(buf.append(std.fs.path.sep));
}

pub fn resolveInWorkingDirectory(in_str: bun.String): bun.String {
    let str_guard = DeinitGuard<bun.ZigString.Slice>{ val: in_str.toUTF8WithoutRef(bun.default_allocator) };
    const cwd = bun.Global.workingDirectoryInExecutable() ?? bun.fs.FileSystem.instance.top_level_dir;
    const input = str_guard.val.slice();

    let buf_guard = DeinitGuard<std.array_list.Managed(u8)>{ val: std.array_list.Managed(u8).init(bun.default_allocator) };
    bun.handleOom(buf_guard.val.resize(cwd.len + input.len + 2));

    const out_slice = bun.path.joinAbsStringBuf(cwd, buf_guard.val.items, &.{ input }, .auto);
    buf_guard.val.shrinkRetainingCapacity(out_slice.len);
    copyTrailingSep(&buf_guard.val, input);
    return bun.String.cloneUTF8(buf_guard.val.items);
}

@export fn ResolvePath__joinAbsStringBufCurrentPlatformBunString(globalObject: *bun.jsc.JSGlobalObject, in_str: bun.String): bun.String {
    let str_guard = DeinitGuard<bun.ZigString.Slice>{ val: in_str.toUTF8WithoutRef(bun.default_allocator) };
    const cwd = bun.Global.workingDirectoryInExecutable() ?? globalObject.bunVM().transpiler.fs.top_level_dir;
    const input = str_guard.val.slice();

    // The input is user-controlled and may be arbitrarily long. The
    // threadlocal `join_buf` is only 4096 bytes, so use a managed buffer.
    let buf_guard = DeinitGuard<std.array_list.Managed(u8)>{ val: std.array_list.Managed(u8).init(bun.default_allocator) };
    bun.handleOom(buf_guard.val.resize(cwd.len + input.len + 2));

    const out_slice = bun.path.joinAbsStringBuf(cwd, buf_guard.val.items, &.{ input }, .auto);
    buf_guard.val.shrinkRetainingCapacity(out_slice.len);
    copyTrailingSep(&buf_guard.val, input);
    return bun.String.cloneUTF8(buf_guard.val.items);
}

import bun from "bun";
