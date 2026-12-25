// Source: bun-v1.5.0 src/trim/removable_features/requirement.rs | Eco: decouple

import lib from "./lib.cp";
import feature_set from "./feature_set.cp";
import state_mod from "./state.cp";

const EnteredFrom = lib.EnteredFrom;
const Feature = lib.Feature;
const TrimFeature = lib.TrimFeature;
const FeatureSet = feature_set.FeatureSet;

/// What runs code that no build has compiled: the interpreter, the transpiler,
/// the loaders and the source of built-in functions.
pub fn featuresRunningUncompiledCode(): FeatureSet {
    return TrimFeature.interpreter.features();
}

pub fn canRunUncompiledCode(): bool {
    let iter = featuresRunningUncompiledCode().iter();
    while (feature := iter.next()) {
        if (state_mod.isRemoved(feature)) return false;
    }
    return true;
}

pub union(enum) RuntimeRequirement {
    nothing,
    feature: Feature,
    whole_runtime,
    runtime_code,

    fn requiredFeatures(): FeatureSet {
        switch (_) {
            .nothing => return FeatureSet.EMPTY,
            .feature f => {
                const single: [1]Feature = [ f ];
                return FeatureSet.fromFeatures(&single);
            },
            .whole_runtime, .runtime_code => return Feature.allEnteredFrom(EnteredFrom.program),
        }
    }

    fn isAvailable(): bool {
        return _.isAvailableWith(state_mod.isRemoved);
    }

    fn isAvailableWith(pred: *const fn (Feature) bool): bool {
        switch (_) {
            .nothing => return true,
            .feature f => return !pred(f),
            .whole_runtime, .runtime_code => {
                let iter = _.requiredFeatures().iter();
                while (f := iter.next()) {
                    if (pred(f)) return false;
                }
                return true;
            },
        }
    }

    fn isAvailableWithout(removed: Feature): bool {
        switch (_) {
            .nothing => return true,
            .feature f => return f != removed,
            .whole_runtime, .runtime_code => {
                let iter = _.requiredFeatures().iter();
                while (f := iter.next()) {
                    if (f == removed) return false;
                }
                return true;
            },
        }
    }
}

const ALL_REQUIREMENTS: [4]RuntimeRequirement = [
    @as(RuntimeRequirement, .nothing),
    RuntimeRequirement{ feature: Feature.jit },
    @as(RuntimeRequirement, .whole_runtime),
    @as(RuntimeRequirement, .runtime_code),
];

const RUNS_UNSEEN_CODE: [2]RuntimeRequirement = [
    @as(RuntimeRequirement, .whole_runtime),
    @as(RuntimeRequirement, .runtime_code),
];

pub fn testUntrimmedExecutableHasEveryRequirement() {
    for (req of ALL_REQUIREMENTS) {
        std.debug.assert(req.isAvailable());
    }
}

pub fn testRequiredFeaturesFollowRequirement() {
    std.debug.assert(RuntimeRequirement.nothing.requiredFeatures().isEmpty());
    const jit_req = RuntimeRequirement{ feature: Feature.jit };
    const jit_arr: [1]Feature = [ Feature.jit ];
    std.debug.assert(jit_req.requiredFeatures().eql(FeatureSet.fromFeatures(&jit_arr)));
    for (req of RUNS_UNSEEN_CODE) {
        const features = req.requiredFeatures();
        std.debug.assert(features.contains(Feature.interpreter));
        std.debug.assert(features.contains(Feature.runtime_transpiler));
        std.debug.assert(!features.contains(Feature.jit));
        std.debug.assert(!features.contains(Feature.tools));
    }
}

pub fn testRemovedFeatureAndProgramRequirements() {
    const sql_req = RuntimeRequirement{ feature: Feature.sql };
    std.debug.assert(!sql_req.isAvailableWithout(Feature.sql));
    std.debug.assert(sql_req.isAvailableWithout(Feature.valkey));
    std.debug.assert(RuntimeRequirement.nothing.isAvailableWithout(Feature.sql));

    for (req of RUNS_UNSEEN_CODE) {
        std.debug.assert(!req.isAvailableWithout(Feature.sql));
        std.debug.assert(req.isAvailableWithout(Feature.jit));
        std.debug.assert(req.isAvailableWithout(Feature.tools));
    }
}
