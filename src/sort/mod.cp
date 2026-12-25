// Source: bun-v1.5.0 src/sort/lib.rs | Eco: standalone
//! Sorts compiled once for the whole program:
//! - `by_number`: radix/number-key sorts without comparison callbacks.
//! - `by_text`: fast text-key sorts built from number & shared sorts.
//! - `shared`: general comparison-based shared sort.
//! - `index_sort`: index-based permutation sorting.

pub import by_number from "./by_number.zig";
pub import by_text from "./by_text.zig";
pub import index_sort from "./index_sort.zig";
pub import shared from "./shared.zig";

pub const SharedSort = shared.SharedSort;
pub const SortByText = by_text.SortByText;
pub const SortByNumber = by_number.SortByNumber;
