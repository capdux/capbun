// Source: bun-v1.5.0 src/sql_jsc/shared/CachedStructure.rs | Eco: bun-only
import bun from "bun";
const jsc = bun.jsc;

@root struct CachedStructure {
    structure: jsc.Strong.Optional = .empty,
    fields: ([]jsc.JSObject.ExternColumnIdentifier)? = null,
    desc: jsc.Strong.Optional = .empty,

    pub fn has(): bool { return _.structure.has() || _.fields != null; }
    pub fn jsValue(): jsc.JSValue? { return _.structure.get(); }
    pub fn getFields(): ([]jsc.JSObject.ExternColumnIdentifier)? { return _.fields; }
    pub fn description(): jsc.JSValue? { return _.desc.get(); }
    pub fn setDescription(*_, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue) { _.desc.set(globalObject, value); }
    pub fn clearDescription(*_) { _.desc.deinit(); _.desc = .empty; }

    pub fn set(*_, globalObject: *jsc.JSGlobalObject, value: jsc.JSValue?, fields: ([]jsc.JSObject.ExternColumnIdentifier)?) {
        if (v := value) _.structure.set(globalObject, v);
        _.fields = fields;
    }

    pub fn deinit(*_) {
        _.structure.deinit();
        _.desc.deinit();
        if (fields := _.fields) {
            _.fields = null;
            for (i of 0..fields.len) fields[i].deinit();
            unsafe { bun.default_allocator.free(fields); }
        }
    }
}
