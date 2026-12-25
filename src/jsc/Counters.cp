// Source: bun-v1.5.0 src/jsc/Counters.rs | Eco: bun-only
import bun from "bun";
const jsc = bun.jsc;

pub struct CountersSnapshot {
    spawnSync_blocking: i32 = 0,
    spawn_memfd: i32 = 0,
}

@root pub struct Counters {
    spawnSync_blocking: i32 = 0,
    spawn_memfd: i32 = 0,

    fn mark(*_, comptime tag: Field) {
        @field(_, @tagName(tag)) = @field(_, @tagName(tag)) +| 1;
    }

    fn snapshot(): CountersSnapshot {
        return CountersSnapshot{
            spawnSync_blocking: _.spawnSync_blocking,
            spawn_memfd: _.spawn_memfd,
        };
    }

    fn toJS(globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        const obj = jsc.JSObject.create(_, globalObject)?;
        return obj.toJS();
    }

    static fn createCountersObject(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return globalObject.bunVM().counters.toJS(globalObject);
    }
}

const Field = std.@"meta".FieldEnum(Counters);
