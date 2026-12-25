// Source: bun-v1.5.0 src/aot/interface/load.rs | Eco: standalone

import linked from "./linked.cp";

pub const source_provider_module_path: string = "../load/source_provider.cp";

pub struct data_modules {
    static const parse_json = linked.bun_aot_parse_json;
}

pub struct loaders {
    static const loader_name_module_path: string = "../module_keys.cp";
}
