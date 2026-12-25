// Source: bun-v1.5.0 src/trim/removable_features/feature_set.rs | Eco: decouple

import lib from "./lib.cp";

const Feature = lib.Feature;

const WORD_BITS: usize = 64;
const WORD_COUNT: usize = Feature.INDEX_LIMIT / WORD_BITS;

fn wordPosition(feature: Feature): usize {
    return @as(usize, feature.index()) / WORD_BITS;
}

fn wordMask(feature: Feature): u64 {
    return @as(u64, 1) << @intCast(@as(usize, feature.index()) % WORD_BITS);
}

pub struct FeatureSetIter {
    set: FeatureSet,
    pos: usize = 0,

    fn next(*_): Feature? {
        while (_.pos < Feature.ALL.len) {
            const feature = Feature.ALL[_.pos];
            _.pos += 1;
            if (_.set.contains(feature)) return feature;
        }
        return null;
    }
}

pub struct FeatureSet {
    words: [WORD_COUNT]u64 = std.mem.zeroes([WORD_COUNT]u64),

    static const EMPTY: FeatureSet = FeatureSet{ words: std.mem.zeroes([WORD_COUNT]u64) };

    static fn fromFeatures(features: []const Feature): FeatureSet {
        let words = std.mem.zeroes([WORD_COUNT]u64);
        let position: usize = 0;
        while (position < features.len) : (position += 1) {
            words[wordPosition(features[position])] |= wordMask(features[position]);
        }
        return FeatureSet{ words: words };
    }

    static fn all(): FeatureSet {
        return FeatureSet.fromFeatures(Feature.ALL);
    }

    fn insert(*_, feature: Feature) {
        _.words[wordPosition(feature)] |= wordMask(feature);
    }

    fn remove(*_, feature: Feature) {
        _.words[wordPosition(feature)] &= ~wordMask(feature);
    }

    fn contains(feature: Feature): bool {
        return (_.words[wordPosition(feature)] & wordMask(feature)) != 0;
    }

    fn unionWith(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            _.words[i] |= other.words[i];
        }
    }

    fn subtract(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            _.words[i] &= ~other.words[i];
        }
    }

    fn intersects(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            if ((_.words[i] & other.words[i]) != 0) return true;
        }
        return false;
    }

    fn isSubsetOf(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            if ((_.words[i] & ~other.words[i]) != 0) return false;
        }
        return true;
    }

    fn eql(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            if (_.words[i] != other.words[i]) return false;
        }
        return true;
    }

    fn isEmpty(): bool {
        return _.eql(FeatureSet.EMPTY);
    }

    fn len(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            total += @popCount(_.words[i]);
        }
        return total;
    }

    fn iter(): FeatureSetIter {
        return FeatureSetIter{ set: _, pos: 0 };
    }
}

struct FeatureBuf {
    items: [Feature.INDEX_LIMIT]Feature = undefined,
    len: usize = 0,

    fn push(*_, f: Feature) {
        _.items[_.len] = f;
        _.len += 1;
    }

    fn slice(): []const Feature {
        return _.items[0.._.len];
    }

    fn contains(target: Feature): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.items[i] == target) return true;
        }
        return false;
    }
}

fn wordBoundaryFeatures(): FeatureBuf {
    let out = FeatureBuf{};
    const highest = Feature.ALL[Feature.ALL.len - 1];
    for (feature of Feature.ALL) {
        const bit = @as(usize, feature.index()) % WORD_BITS;
        if (bit == 0 || bit == 63) out.push(feature);
    }
    if (!out.contains(highest)) out.push(highest);
    return out;
}

fn everyNthFeature(step: usize): FeatureBuf {
    let out = FeatureBuf{};
    let i: usize = 0;
    while (i < Feature.ALL.len) : (i += step) {
        out.push(Feature.ALL[i]);
    }
    return out;
}

pub fn testInsertRemoveContainsAtWordBoundaries() {
    const boundaries = wordBoundaryFeatures();
    std.debug.assert(boundaries.contains(Feature.jit) && boundaries.contains(Feature.tools));
    for (feature of boundaries.slice()) {
        let set = FeatureSet.EMPTY;
        std.debug.assert(!set.contains(feature));
        set.insert(feature);
        set.insert(feature);
        std.debug.assert(set.contains(feature) && set.len() == 1);
        set.remove(feature);
        set.remove(feature);
        std.debug.assert(!set.contains(feature) && set.isEmpty());
    }
}

pub fn testIterIsAscendingAndEqualsInserted() {
    const expected = wordBoundaryFeatures();
    let set = FeatureSet.EMPTY;
    let i = expected.len;
    while (i > 0) {
        i -= 1;
        set.insert(expected.items[i]);
    }
    let iter = set.iter();
    let idx: usize = 0;
    while (f := iter.next()) {
        std.debug.assert(f == expected.items[idx]);
        idx += 1;
    }
    std.debug.assert(idx == expected.len && set.eql(FeatureSet.fromFeatures(expected.slice())));
}

pub fn testAllHoldsEveryDeclaredFeature() {
    const all_set = FeatureSet.all();
    std.debug.assert(all_set.len() == Feature.ALL.len);
    let iter = all_set.iter();
    let idx: usize = 0;
    while (f := iter.next()) {
        std.debug.assert(f == Feature.ALL[idx]);
        idx += 1;
    }
    std.debug.assert(idx == Feature.ALL.len);
}

pub fn testSetOperationsMatchModel() {
    const left = everyNthFeature(2);
    const right = everyNthFeature(3);
    const left_set = FeatureSet.fromFeatures(left.slice());
    const right_set = FeatureSet.fromFeatures(right.slice());
    let union_set = left_set;
    union_set.unionWith(right_set);
    let diff_set = left_set;
    diff_set.subtract(right_set);
    for (feature of Feature.ALL) {
        const in_left = left.contains(feature);
        const in_right = right.contains(feature);
        std.debug.assert(union_set.contains(feature) == (in_left || in_right));
        std.debug.assert(diff_set.contains(feature) == (in_left && !in_right));
    }
    std.debug.assert(left_set.intersects(right_set) && !left_set.isSubsetOf(right_set));
}

pub fn testSubsetOfBoundsAndDisjoint() {
    const half = everyNthFeature(2);
    const set = FeatureSet.fromFeatures(half.slice());
    std.debug.assert(FeatureSet.EMPTY.isSubsetOf(set) && set.isSubsetOf(FeatureSet.all()));
    std.debug.assert(!FeatureSet.all().isSubsetOf(FeatureSet.EMPTY) && !FeatureSet.EMPTY.intersects(FeatureSet.all()));
    let engine_buf = FeatureBuf{};
    let embedder_buf = FeatureBuf{};
    for (feature of Feature.ALL) {
        if (feature.isEngine()) engine_buf.push(feature) else embedder_buf.push(feature);
    }
    const engine = FeatureSet.fromFeatures(engine_buf.slice());
    const embedder = FeatureSet.fromFeatures(embedder_buf.slice());
    let result = engine;
    result.subtract(embedder);
    std.debug.assert(result.eql(engine));
}
