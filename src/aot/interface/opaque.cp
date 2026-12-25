// Source: bun-v1.5.0 src/aot/interface/opaque.rs | Eco: standalone
pub type DropFn = *const fn (*!);

pub struct Opaque {
    ptr: *!?,
    type_tag: usize,
    drop_fn: DropFn?,

    static fn fromRaw(ptr: *!, type_tag: usize, drop_fn: DropFn?): Opaque {
        return Opaque{ ptr: ptr, type_tag: type_tag, drop_fn: drop_fn };
    }
    fn get(comptime T: type, expected_tag: usize): *const T! {
        if (_.type_tag != expected_tag || _.ptr == null) @panic("a value of another type");
        return unsafe { @ptrCast(@alignCast(_.ptr.?)) };
    }
    fn getMut(*_, comptime T: type, expected_tag: usize): *T! {
        if (_.type_tag != expected_tag || _.ptr == null) @panic("a value of another type");
        return unsafe { @ptrCast(@alignCast(_.ptr.?)) };
    }
    ~init() { if (p := _.ptr) { if (df := _.drop_fn) { df(p); } _.ptr = null; } }
}
