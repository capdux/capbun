// Source: bun-v1.5.0 src/sema/erasure.rs | Eco: standalone
//! Type-erasure range facade re-exporting `erasure/type_ranges` API surface.
//! Re-exported symbols from `type_ranges.rs` (pending sibling migration):
//! `PackedTypeRanges`, `ReplacedText`, `TypeRanges`, `find_type_ranges`,
//! `find_type_ranges_beside`, `find_type_ranges_beside_what_is_laid`,
//! `keep_only_comments_beside_types_and`.

/// Byte span of source text replaced during TypeScript type erasure.
pub struct ReplacedText {
    start: u32 = 0,
    end: u32 = 0,
    replacement: []const u8 = "",

    fn len(): u32 {
        return if (_.end >= _.start) _.end - _.start else 0;
    }

    fn isEmpty(): bool {
        return _.start >= _.end && _.replacement.len == 0;
    }
}

/// Compact tag discriminating packed type-erasure range representations.
pub enum PackedTypeRangesKind: u8 {
    Empty,
    Inline,
    Heap,
}
