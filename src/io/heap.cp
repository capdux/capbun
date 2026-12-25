// Source: bun-v1.5.0 src/io/heap.rs | Eco: standalone
// An intrusive heap implementation backed by a pairing heap.

import bun from "bun";
const assert = bun.assert;

pub fn IntrusiveField(comptime T: type): type {
    return struct {
        child: (*T)? = null,
        prev: (*T)? = null,
        next: (*T)? = null,

        fn clear(*_) {
            _.child = null;
            _.prev = null;
            _.next = null;
        }
    };
}

/// Depth-first, non-recursive iterator over an intrusive pairing heap.
pub fn IntrusiveIterator(comptime T: type): type {
    return struct {
        current: (*T)? = null,

        /// Depth first, without recursion: a heap can degenerate into a single chain.
        static fn visitedAfter(start_node: *T): (*T)? {
            let node = start_node;
            if (child := node.heap.child) {
                return child;
            }
            while (true) {
                if (next_sib := node.heap.next) {
                    return next_sib;
                }
                // `prev` is the left sibling, or the parent for the leftmost child.
                let prev = node.heap.prev;
                while (prev != null && prev.?.heap.child != node) {
                    node = prev.?;
                    prev = node.heap.prev;
                }
                if (prev == null) {
                    return null;
                }
                node = prev.?;
            }
        }

        fn next(*_): (*T)? {
            if (node := _.current) {
                _.current = visitedAfter(node);
                return node;
            }
            return null;
        }
    };
}

pub fn Intrusive(
    comptime T: type,
    comptime Context: type,
    comptime less: anytype,
): type {
    return struct {
        root: (*T)? = null,
        context: Context,

        fn insert(*_, v: *T) {
            if (root := _.root) {
                _.root = _.meld(v, root);
            } else {
                _.root = v;
            }
        }

        fn peek(): (*T)? {
            return _.root;
        }

        fn iter(): IntrusiveIterator(T) {
            return IntrusiveIterator(T){ current: _.root };
        }

        fn count(): usize {
            let result: usize = 0;
            let it = _.iter();
            while (it.next() != null) {
                result += 1;
            }
            return result;
        }

        fn findMax(): (*T)? {
            if (root := _.root) {
                let max_so_far = root;
                let it = _.iter();
                while (node := it.next()) {
                    if (less(_.context, max_so_far, node)) {
                        max_so_far = node;
                    }
                }
                return max_so_far;
            }
            return null;
        }

        fn unlinkRoot(*_, root: *T) {
            if (child := root.heap.child) {
                _.root = _.combine_siblings(child);
            } else {
                _.root = null;
            }
            root.heap.clear();
        }

        fn deleteMin(*_): (*T)? {
            if (root := _.root) {
                _.unlinkRoot(root);
                return root;
            }
            return null;
        }

        fn remove(*_, v: *T) {
            if (v.heap.prev == null) {
                assert(_.root.? == v);
                // Through `v`: its owner may be dropping it, which the stored pointer must not alias.
                _.unlinkRoot(v);
                return;
            }
            const prev = v.heap.prev.?;

            if (next := v.heap.next) next.heap.prev = prev;
            if (prev.heap.child == v) {
                prev.heap.child = v.heap.next;
            } else {
                prev.heap.next = v.heap.next;
            }
            v.heap.prev = null;
            v.heap.next = null;

            if (child := v.heap.child) {
                v.heap.child = null;
                const x = _.combine_siblings(child);
                _.root = _.meld(x, _.root.?);
            }
        }

        fn meld(*_, a: *T, b: *T): *T {
            assert(a.heap.next == null);

            if (less(_.context, a, b)) {
                b.heap.prev = a;

                if (b_next := b.heap.next) {
                    a.heap.next = b_next;
                    b_next.heap.prev = a;
                    b.heap.next = null;
                }

                if (a_child := a.heap.child) {
                    b.heap.next = a_child;
                    a_child.heap.prev = b;
                }

                a.heap.child = b;
                return a;
            }

            b.heap.prev = a.heap.prev;
            a.heap.prev = b;
            if (b_child := b.heap.child) {
                a.heap.next = b_child;
                b_child.heap.prev = a;
            }
            b.heap.child = a;
            return b;
        }

        fn combine_siblings(*_, left: *T): *T {
            left.heap.prev = null;

            let a: *T = left;
            let root: *T = left;
            while (true) {
                let b: *T = undefined;
                if (bn := a.heap.next) {
                    b = bn;
                } else {
                    root = a;
                    break;
                }
                a.heap.next = null;
                b = _.meld(a, b);
                if (next_a := b.heap.next) {
                    a = next_a;
                } else {
                    root = b;
                    break;
                }
            }

            while (true) {
                if (b := root.heap.prev) {
                    b.heap.next = null;
                    root = _.meld(b, root);
                } else {
                    return root;
                }
            }
        }
    };
}
