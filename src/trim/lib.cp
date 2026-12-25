// Source: bun-v1.5.0 src/trim/lib.rs | Eco: standalone
//! Binary trimming planner, policy engine, and executable patcher facade.

import apply_mod from "./apply.cp";
import decide_mod from "./decide.cp";
import edges_mod from "./edges.cp";
import error_mod from "./error.cp";
import icu_data_mod from "./icu_data.cp";
import locales_mod from "./locales.cp";
import model_mod from "./model.cp";
import plan_mod from "./plan.cp";
import settings_mod from "./settings.cp";
import summary_mod from "./summary.cp";
pub import table from "./table.cp";
import cut_model from "../exe_format/cut_model.cp";
import rf from "./removable_features/mod.cp";

pub const apply = apply_mod;
pub const decide = decide_mod;
pub const edges = edges_mod;
pub const trim_error = error_mod;
pub const icu_data = icu_data_mod;
pub const locales = locales_mod;
pub const model = model_mod;
pub const plan = plan_mod;
pub const settings = settings_mod;
pub const summary = summary_mod;
pub const NoCutReason = cut_model.NoCutReason;
pub const Uncut = cut_model.Uncut;
pub const UncutReason = cut_model.UncutReason;
pub const EnteredFrom = rf.EnteredFrom;
pub const Feature = rf.Feature;
pub const FeatureSet = rf.FeatureSet;
pub const Removal = rf.Removal;
pub const TrimFeature = rf.TrimFeature;
