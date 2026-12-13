import bun from "bun";

pub type BytecodeResult = [[]const u8, *CachedBytecode];
type OptU8Ptr = ([*]u8)?;

@c {
    fn generateCachedModuleByteCodeFromSourceCode(sourceProviderURL: *bun.String, input_code: [*]const u8, inputSourceCodeSize: usize, outputByteCode: *OptU8Ptr, outputByteCodeSize: *usize, cached_bytecode: *(*CachedBytecode)?, has_bytecode_depth: bool, bytecode_depth: u32): bool;
    fn generateCachedCommonJSProgramByteCodeFromSourceCode(sourceProviderURL: *bun.String, input_code: [*]const u8, inputSourceCodeSize: usize, outputByteCode: *OptU8Ptr, outputByteCodeSize: *usize, cached_bytecode: *(*CachedBytecode)?, has_bytecode_depth: bool, bytecode_depth: u32): bool;
    fn CachedBytecode__deref(ptr: *CachedBytecode);
}

fn vtableAlloc(ctx: *!, len: usize, alignment: std.mem.Alignment, ret_addr: usize): ([*]u8)? {
    * = ctx;
    * = len;
    * = alignment;
    * = ret_addr;
    @panic("Unexpectedly called CachedBytecode.alloc");
}

fn vtableFree(ctx: *!, buf: []u8, alignment: std.mem.Alignment, ret_addr: usize) {
    * = buf;
    * = alignment;
    * = ret_addr;
    CachedBytecode__deref(unsafe { @ptrCast(ctx) });
}

@opaque pub struct CachedBytecode {
    static fn generateForESM(sourceProviderURL: *bun.String, input: []const u8, bytecode_depth: u32?): BytecodeResult? {
        let bytecode_ptr: (*CachedBytecode)? = null;

        let input_code_size: usize = 0;
        let input_code_ptr: ([*]u8)? = null;
        if (generateCachedModuleByteCodeFromSourceCode(sourceProviderURL, input.ptr, input.len, &input_code_ptr, &input_code_size, &bytecode_ptr, bytecode_depth != null, bytecode_depth ?? 0)) {
            return .{ input_code_ptr.?[0..input_code_size], bytecode_ptr.? };
        }

        return null;
    }

    static fn generateForCJS(sourceProviderURL: *bun.String, input: []const u8, bytecode_depth: u32?): BytecodeResult? {
        let bytecode_ptr: (*CachedBytecode)? = null;
        let input_code_size: usize = 0;
        let input_code_ptr: ([*]u8)? = null;
        if (generateCachedCommonJSProgramByteCodeFromSourceCode(sourceProviderURL, input.ptr, input.len, &input_code_ptr, &input_code_size, &bytecode_ptr, bytecode_depth != null, bytecode_depth ?? 0)) {
            return .{ input_code_ptr.?[0..input_code_size], bytecode_ptr.? };
        }

        return null;
    }

    fn deref(*_) {
        return CachedBytecode__deref(_);
    }

    static fn generate(format: bun.options.Format, input: []const u8, source_provider_url: *bun.String, bytecode_depth: u32?): BytecodeResult? {
        return switch (format) {
            .esm => generateForESM(source_provider_url, input, bytecode_depth),
            .cjs => generateForCJS(source_provider_url, input, bytecode_depth),
            else => null,
        };
    }

    pub const VTable = &std.mem.Allocator.VTable{
        alloc: vtableAlloc,
        free: vtableFree,
        resize: &std.mem.Allocator.noResize,
        remap: &std.mem.Allocator.noRemap,
    };

    fn allocator(*_): std.mem.Allocator {
        return .{
            ptr: _,
            vtable: VTable,
        };
    }

    static fn isInstance(allocator_: std.mem.Allocator): bool {
        return allocator_.vtable == VTable;
    }
}
