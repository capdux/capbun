// Source: bun-v1.5.0 src/options_types/tsconfig.rs
//! The `compilerOptions` of a tsconfig.json that decide how a file becomes JavaScript. `null` is an option it leaves out.

pub struct TSConfig {
    emit_decorator_metadata: bool? = null,
    experimental_decorators: bool? = null,
    use_define_for_class_fields: bool? = null,
}
