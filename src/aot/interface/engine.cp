// Source: bun-v1.5.0 src/aot/interface/engine.rs | Eco: decouple

import opaque_mod from "./opaque.cp";
import linked from "./linked.cp";

pub const Opaque = opaque_mod.Opaque;
pub const ImageMutAndSymbols = linked.ImageMutAndSymbols;
pub const check_option_word = linked.bun_aot_check_option_word;
pub const used_features = linked.bun_aot_used_features;

pub type EngineModuleId = u32;
pub struct ExecutableIdentity { hash: [32]u8 }
pub struct RejectedOptionWord { reason: string }
pub struct StoredStrings { count: u32 }
pub enum StoredStringsForm: u8 { Latin1 = 0, Utf16 = 1 }
pub enum TargetImageForm: u8 { Native = 0, Standalone = 1 }

pub struct EngineResult {
    inner: Opaque,

    fn image(): ([]const u8)? {
        return linked.bun_aot_image(_.inner);
    }

    fn imageMutAndSymbols(*_): ImageMutAndSymbols {
        return linked.bun_aot_image_mut_and_symbols(&_.inner);
    }

    fn entryModuleIds(): []const EngineModuleId {
        return linked.bun_aot_entry_module_ids(_.inner);
    }
}
