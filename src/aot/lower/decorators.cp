// Source: bun-v1.5.0 src/aot/lower/decorators.rs | Eco: decouple

pub import legacy from "./decorators/legacy.cp";
pub import metadata from "./decorators/metadata.cp";
pub import plan from "./decorators/plan.cp";
pub import standard from "./decorators/standard.cp";
import ir_ids from "../ir/ids.cp";

pub const ValueId = ir_ids.ValueId;
pub const MemberId = u32;

pub const has_legacy_decorators = legacy.has_legacy_decorators;
pub const move_decorated_fields = legacy.move_decorated_fields;
pub const InitializerLists = plan.InitializerLists;
pub const plan_decorations = plan.plan_decorations;

pub enum DecoratedKind: u8 {
    Method,
    Getter,
    Setter,
    Accessor,
    Field,
}

pub enum DecorationGroup: u8 {
    StaticMethod,
    InstanceMethod,
    StaticField,
    InstanceField,
}

pub enum ClassSide: u8 {
    Instance,
    Static,
}

pub struct ValueInitializers {
    value: u32,
    extra: u32,
}

pub struct Decoration {
    member: MemberId,
    kind: DecoratedKind,
    side: ClassSide,
    is_private: bool,
    initializers: ValueInitializers?,

    fn group(): DecorationGroup {
        return switch (_.kind) {
            .Method, .Getter, .Setter, .Accessor => switch (_.side) {
                .Static => DecorationGroup.StaticMethod,
                .Instance => DecorationGroup.InstanceMethod,
            },
            .Field => switch (_.side) {
                .Static => DecorationGroup.StaticField,
                .Instance => DecorationGroup.InstanceField,
            },
        };
    }
}

pub struct StandardDecorationResult {
    decorated_class: ValueId? = null,
    class_initializers: ValueId? = null,
}
