#ifndef TREE_GENERIC_H
#define TREE_GENERIC_H

#include "object/object.h"
#include "tree_node.h"
#include "tree_payload.h"

#include <cstddef>
#include <vector>

namespace n_tree { class Ctree; }

namespace n_tree_generic {

	// Generic tree algorithms over arbitrary node payloads (round G3+).
	//
	// Every algorithm treats a node's effective value as: node->payload when it
	// is not `none`, otherwise legacy node->value wrapped as an i64 payload.
	// `tree_traits` lets callers override node compare/equal/hash/weight without
	// changing the node payload (e.g. compare by label metadata, weight from a
	// struct field inside a custom payload, hash a composite). Without traits,
	// the payload's own canonical order/equality/hash (tree_payload) is used.
	//
	// Traversal rules (`walk`, `walk_enter_leave`):
	//   - iterative, cycle/shared-node safe: a node reached again (cycle or DAG
	//     sharing) is counted in stats.repeated and skipped;
	//   - `root` is treated as a root: parent=nullptr, depth=0; forest overloads
	//     visit each root in order with parent=nullptr and index=root index;
	//   - child index is the position in parent->sub_node (null children are
	//     skipped but still occupy their index);
	//   - visit returns TREE_VISIT_CONTINUE / TREE_VISIT_SKIP (do not descend
	//     into this node's children; for postorder it is treated as continue
	//     because children are already visited; for inorder it skips the right
	//     subtree) / TREE_VISIT_STOP (stop the whole walk). Any other value marks
	//     the walk invalid and returns TREE_WALK_INVALID;
	//   - inorder is binary-only: nodes with more than two children mark the walk
	//     invalid (child(0)=left, child(1)=right);
	//   - level order uses a FIFO queue; skip prevents enqueueing children;
	//   - enter/leave DFS: enter before children, leave after; TREE_VISIT_SKIP in
	//     enter skips children but still calls leave; entry returning STOP does
	//     not call leave; leave returning STOP stops the walk;
	//   - callbacks must not modify tree topology (parent/sub_node) while a walk
	//     is running; changing payload/legacy values is allowed.

	enum TreeOrder
	{
		tree_preorder = 0,
		tree_inorder = 1,
		tree_postorder = 2,
		tree_level_order = 3
	};

	enum TreeVisitResult
	{
		tree_visit_continue = 0,
		tree_visit_skip = 1,
		tree_visit_stop = 2,
		tree_walk_invalid = -1
	};

	struct tree_walk_stats
	{
		size_t visited;//visit callbacks invoked (walk)
		size_t entered;//first-time nodes entered
		size_t left;//leave callbacks invoked (walk_enter_leave)
		size_t skipped;//nodes whose children were skipped
		size_t repeated;//cycle/shared references skipped
		int max_depth;//deepest visited depth; -1 when nothing entered
		bool stopped;
		bool invalid;
		tree_walk_stats();
		void reset();
	};

	typedef int (*tree_visit_fn)(void *ctx, tree_node *node, int depth,
		const tree_node *parent, size_t index);
	typedef int (*tree_enter_fn)(void *ctx, tree_node *node, int depth,
		const tree_node *parent, size_t index);
	typedef int (*tree_leave_fn)(void *ctx, tree_node *node, int depth,
		const tree_node *parent, size_t index);
	typedef bool (*tree_predicate_fn)(void *ctx, const tree_node *node);
	// value starts as value_of(node); on true it replaces the node payload, on
	// false the callback must leave `value` unmodified, the node is restored to
	// its original payload (or legacy-only payload-free state) and the walk stops.
	typedef bool (*tree_transform_fn)(void *ctx, const tree_node *node, tree_payload &value);
	typedef bool (*tree_filter_fn)(void *ctx, const tree_node *node);
	// Path fold callback (G5): index is 0-based along a->b; returns TreeVisitResult.
	typedef int (*tree_path_fn)(void *ctx, const tree_node *node, size_t index);
	// Object-payload visitor callback (G12): called only for nodes whose payload
	// kind is object (object may be null; owned reflects shared ownership). It
	// follows walk() return semantics (continue/skip/stop/invalid).
	typedef int (*tree_object_visit_fn)(void *ctx, tree_node *node, Object *object,
		bool owned, int depth, const tree_node *parent, size_t index);
	// Value transform callback (G11): produce a new payload for one node. Return
	// false to abort the whole operation (output is cleared).
	typedef bool (*tree_value_fn)(void *ctx, const tree_node *node, tree_payload &out);
	// Zip callback (G11): combine the effective values of two shape-compatible
	// nodes into out; return false to abort (output is cleared).
	typedef bool (*tree_zip_fn)(void *ctx, const tree_payload &a, const tree_payload &b,
		tree_payload &out);

	// What `equal`, `content_hash`, and the isomorphism functions compare besides
	// shape. Default = values only (generic payload semantics); pass
	// tree_match_values | tree_match_labels | tree_match_type_property to
	// reproduce Ctree_algo::equal / Ctree_iso's full metadata matching, or 0 for
	// pure structural shape. `data`/`node_id` are never matched.
	enum TreeMatchFlags
	{
		tree_match_none = 0,
		tree_match_values = 1u << 0,
		tree_match_labels = 1u << 1,
		tree_match_type_property = 1u << 2,
		tree_match_default = tree_match_values,
		tree_match_all = tree_match_values | tree_match_labels | tree_match_type_property
	};

	// Optional per-node overrides. A callback takes precedence over the payload
	// default; the payload default takes precedence over legacy node fields
	// (except weight_of, where legacy node->value is the fallback when the
	// payload is not numeric).
	struct tree_traits
	{
		void *ctx;
		int (*compare_node)(const tree_node *a, const tree_node *b, void *ctx);
		bool (*equal_node)(const tree_node *a, const tree_node *b, void *ctx);
		unsigned long long (*hash_node)(const tree_node *a, void *ctx);
		long long (*weight_node)(const tree_node *a, void *ctx);
		tree_traits();
	};

	// Object-oriented visitor base. Return values use TreeVisitResult; default
	// implementation continues. visit is used by traversal; enter/leave by the
	// enter/leave walk (and may also be overridden while using walk: only visit
	// is called there).
	class Ctree_visitor
	{
	public:
		virtual ~Ctree_visitor();
		virtual int visit(tree_node *node, int depth, const tree_node *parent, size_t index);
		virtual int enter(tree_node *node, int depth, const tree_node *parent, size_t index);
		virtual int leave(tree_node *node, int depth, const tree_node *parent, size_t index);
		// G12: object-payload hook used by walk_objects(). Default continues.
		// `object` is node->payload.object() (may be null) and `owned` is
		// node->payload.is_owned() (shared ownership for owned object payloads).
		virtual int visit_object(tree_node *node, Object *object, bool owned, int depth,
			const tree_node *parent, size_t index);
	};

	class Ctree_generic :public Object
	{
	public:
		Ctree_generic();
		~Ctree_generic();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_generic); }

		// Effective value / trait-based node operations.
		static tree_payload value_of(const tree_node *node);
		static long long weight_of(const tree_node *node, const tree_traits *traits = nullptr);
		static int compare_nodes(const tree_node *a, const tree_node *b,
			const tree_traits *traits = nullptr);
		static bool equal_nodes(const tree_node *a, const tree_node *b,
			const tree_traits *traits = nullptr);
		static unsigned long long hash_node(const tree_node *a,
			const tree_traits *traits = nullptr);

		// Callback traversal. stats (if non-null) is reset first and accumulated
		// across all roots of a forest walk. Returns tree_visit_continue when the
		// walk completed, tree_visit_stop when a callback stopped it, or
		// tree_walk_invalid for an unsupported order/binary violation.
		static int walk(tree_node *root, TreeOrder order, tree_visit_fn visit,
			void *ctx, tree_walk_stats *stats = nullptr);
		static int walk(const n_tree::Ctree &tree, TreeOrder order, tree_visit_fn visit,
			void *ctx, tree_walk_stats *stats = nullptr);
		static int walk_forest(const std::vector<tree_node *> &roots, TreeOrder order,
			tree_visit_fn visit, void *ctx, tree_walk_stats *stats = nullptr);
		static int walk_enter_leave(tree_node *root, tree_enter_fn enter, tree_leave_fn leave,
			void *ctx, tree_walk_stats *stats = nullptr);
		static int walk_enter_leave(const n_tree::Ctree &tree, tree_enter_fn enter,
			tree_leave_fn leave, void *ctx, tree_walk_stats *stats = nullptr);

		// Object-payload traversal (G12): walks the whole tree in the requested
		// order but dispatches only nodes whose payload kind is object to the
		// object hook; other nodes are passed through (continue) so their
		// subtrees are still traversed. Return values/stats follow walk()
		// (skip on an object node skips its children, stop ends the walk, any
		// other value marks it invalid). The visitor overload never calls
		// visit(); it calls visit_object() for object nodes. Both overloads are
		// iterative and cycle/shared-node safe like walk().
		static int walk_objects(tree_node *root, TreeOrder order, Ctree_visitor &visitor,
			tree_walk_stats *stats = nullptr);
		static int walk_objects(const n_tree::Ctree &tree, TreeOrder order,
			Ctree_visitor &visitor, tree_walk_stats *stats = nullptr);
		static int walk_objects(tree_node *root, TreeOrder order,
			tree_object_visit_fn fn, void *ctx, tree_walk_stats *stats = nullptr);
		static int walk_objects(const n_tree::Ctree &tree, TreeOrder order,
			tree_object_visit_fn fn, void *ctx, tree_walk_stats *stats = nullptr);

		// OO visitor adapters (return values follow walk()).
		static int walk(tree_node *root, TreeOrder order, Ctree_visitor &visitor,
			tree_walk_stats *stats = nullptr);
		static int walk(const n_tree::Ctree &tree, TreeOrder order, Ctree_visitor &visitor,
			tree_walk_stats *stats = nullptr);
		static int walk_enter_leave(tree_node *root, Ctree_visitor &visitor,
			tree_walk_stats *stats = nullptr);

		// Preorder, cycle-safe searches/predicates. Null root: find_if nullptr,
		// count 0, any false, all true. Predicates are not called on repeated
		// nodes.
		static tree_node *find_if(const tree_node *root, tree_predicate_fn predicate, void *ctx);
		static size_t count_if(const tree_node *root, tree_predicate_fn predicate, void *ctx);
		static bool any(const tree_node *root, tree_predicate_fn predicate, void *ctx);
		static bool all(const tree_node *root, tree_predicate_fn predicate, void *ctx);

		// Numeric aggregates over weight_of(). sum_weights: empty/null root -> 0,
		// true; addition wraps in 64-bit unsigned arithmetic then casts back (no
		// signed-overflow UB). min_weight/max_weight: false on empty/null and
		// leave `out` unchanged. A malformed tree (null child/cycle/shared node)
		// returns false and leaves `out` unchanged for all three (O6).
		static bool sum_weights(const tree_node *root, long long &out,
			const tree_traits *traits = nullptr);
		static bool min_weight(const tree_node *root, long long &out,
			const tree_traits *traits = nullptr);
		static bool max_weight(const tree_node *root, long long &out,
			const tree_traits *traits = nullptr);

		// Replace payloads in place in preorder; value starts as value_of(node).
		// On callback false (callback must leave value unmodified) the current node
		// keeps its original payload/legacy state and the walk stops; earlier nodes
		// stay transformed (documented non-transactional). *count receives the
		// number of successfully transformed nodes.
		static bool transform_payloads(tree_node *root, tree_transform_fn fn, void *ctx,
			size_t *count = nullptr);
		static bool transform_payloads(n_tree::Ctree &tree, tree_transform_fn fn, void *ctx,
			size_t *count = nullptr);

		// ---- Generic equality / predicates / isomorphism / hashing (G4) ----
		//
		// Well-formedness: every non-null tree passed to equal/is_bst/is_symmetric/
		// content_hash/rooted_isomorphic/isomorphic/rooted_iso_hash/iso_hash must
		// have non-null children, no cycles and no shared nodes; malformed input
		// yields false (never loops). equal() allows null==null; the hash and
		// isomorphism functions require non-null roots (false on null, matching
		// Ctree_iso). Binary predicates treat more than two children as invalid.
		// `traits.compare_node/equal_node` override value comparison; the iso
		// exact algorithm groups values by `compare_node` (provide compare_node
		// for custom equivalence; hash_node should agree for iso_hash). Note that
		// equal()/is_symmetric() use equal_node when supplied, while compare()
		// and iso* order/group by compare_node (or the payload default): provide
		// a consistent compare_node+equal_node pair for custom equivalence so that
		// compare()==0, equal(), and content_hash() agree.
		static bool is_binary_tree(const tree_node *root);
		// Preorder first node whose effective value equals target (cycle-safe;
		// payload canonical equality; use find_if for predicates/traits).
		static tree_node *find_value(const tree_node *root, const tree_payload &target);
		// Ordered structural equality over selected fields; null roots: both null
		// true, one null false; malformed false.
		static bool equal(const tree_node *a, const tree_node *b,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		// Binary tree predicates (null root true; malformed/non-binary false).
		// is_bst: strict increasing inorder under compare_nodes (equal keys fail).
		static bool is_bst(const tree_node *root, const tree_traits *traits = nullptr);
		// is_symmetric: mirror symmetry by value equality + shape.
		static bool is_symmetric(const tree_node *root, const tree_traits *traits = nullptr);

		// Ordered structural hash consistent with equal() (children order matters;
		// selected fields by flags); root must be non-null/well-formed. The Ctree
		// overload hashes the non-null roots in order (empty forest -> true with a
		// stable empty-forest hash; malformed root -> false).
		static bool content_hash(const tree_node *root, unsigned long long &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		static bool content_hash(const n_tree::Ctree &tree, unsigned long long &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);

		// Exact rooted/unrooted unordered tree isomorphism (AHU-style canonical
		// subtree ids over one intern map; no collision risk). rooted_isomorphic
		// compares trees with the given roots; isomorphic compares unrooted trees
		// (center-rooted, one or two centers). Values are matched by
		// compare_nodes() when tree_match_values is set; labels/type/property by
		// flags. Rejects null/malformed input and different node counts.
		static bool rooted_isomorphic(const tree_node *a, const tree_node *b,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		static bool isomorphic(const tree_node *a, const tree_node *b,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		// 64-bit unordered structural fingerprints: rooted at the root / unrooted
		// via centers (consistent with rooted_isomorphic/isomorphic for the same
		// traits/flags; collisions possible in principle, use exact iso to decide).
		static bool rooted_iso_hash(const tree_node *root, unsigned long long &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		static bool iso_hash(const tree_node *root, unsigned long long &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);

		// ---- Generic weighted DP, path folds and aggregates (G5) ----
		//
		// Weights come from weight_of(node, traits) (traits -> numeric payload ->
		// legacy value). All functions are iterative (deep-chain safe) and require
		// a well-formed tree (non-null children, no cycles/shared nodes); malformed
		// input returns false and leaves aggregate outputs unchanged unless stated.
		// max_path_sum/tree_max_independent_set reproduce Ctree_algo's formulas on
		// legacy value nodes and add >64-bit-safe wrapping arithmetic (unsigned
		// accumulation, no signed-overflow UB; results wrap modulo 2^64).
		//
		// Path operations: root defines the tree orientation (parent pointers are
		// ignored); out/iterations follow a..b inclusive in order from a to b.
		// Null root/a/b or nodes not reachable from root -> false. path_sum wraps
		// modulo 2^64; path_min/path_max are ordinary signed comparisons.
		static bool path_nodes(const tree_node *root, const tree_node *a, const tree_node *b,
			std::vector<const tree_node *> &out);
		// Fold arbitrary accumulator over a..b: stop ends early and still returns
		// true; an invalid callback result or missing path returns false; *count
		// receives the number of processed nodes. TREE_VISIT_SKIP is accepted and
		// treated as continue (the node is counted); O6.
		static bool fold_path(const tree_node *root, const tree_node *a, const tree_node *b,
			tree_path_fn fn, void *ctx, size_t *count = nullptr);
		static bool path_sum(const tree_node *root, const tree_node *a, const tree_node *b,
			long long &out, const tree_traits *traits = nullptr);
		static bool path_min(const tree_node *root, const tree_node *a, const tree_node *b,
			long long &out, const tree_traits *traits = nullptr);
		static bool path_max(const tree_node *root, const tree_node *a, const tree_node *b,
			long long &out, const tree_traits *traits = nullptr);
		// Maximum node-weight sum over any simple path; empty tree -> out=0, true;
		// single node -> its weight (may be negative).
		static bool max_path_sum(const tree_node *root, long long &out,
			const tree_traits *traits = nullptr);
		// Maximum-weight independent set of a tree; empty set allowed (result >= 0);
		// empty tree -> out=0, true.
		static bool tree_max_independent_set(const tree_node *root, long long &out,
			const tree_traits *traits = nullptr);

		// ---- Generic value transforms, pruning, zip, compare, canonical hash (G11) ----
		//
		// map_values: deep clone preserving ordered structure, labels, type/property,
		// legacy value and legacy data (O6); each node payload is replaced by
		// fn(ctx, node, out).
		// fn sees the original node (value_of for effective value). Null root /
		// empty forest -> empty out, true. Malformed input (null child/cycle/shared)
		// or fn failure -> out cleared, false. Shared roots in a forest are cloned
		// once (first occurrence). Iterative (deep-chain safe).
		static bool map_values(const tree_node *root, tree_value_fn fn, void *ctx, n_tree::Ctree &out);
		static bool map_values(const n_tree::Ctree &tree, tree_value_fn fn, void *ctx,
			n_tree::Ctree &out);
		// prune_clone: keep nodes where keep(ctx,node) is true; nodes that are
		// dropped have their kept descendants promoted to the nearest kept
		// ancestor (or become roots). Order is preserved; the kept payload and
		// legacy fields (value/type/property/data) are copied. Returns the number of kept nodes (0 for
		// null root/empty forest or a null callback, with out cleared). Cycles and
		// shared nodes are visited once (skipped on repeat); null children are
		// skipped. Iterative.
		static size_t prune_clone(const tree_node *root, tree_filter_fn keep, void *ctx,
			n_tree::Ctree &out);
		static size_t prune_clone(const n_tree::Ctree &tree, tree_filter_fn keep, void *ctx,
			n_tree::Ctree &out);
		// zip_values: build a deep clone of a's ordered shape with each node value
		// = fn(ctx, value_of(a), value_of(b)); labels/type/property/legacy value
		// and legacy data come from a (O6). Requires identical ordered shape (same
		// child counts in order); both null -> empty out, true; one null / shape
		// mismatch / malformed / callback failure -> out cleared, false. Both
		// shapes are validated and compared before fn is invoked (a shape mismatch
		// calls fn zero times); iterative.
		static bool zip_values(const tree_node *a, const tree_node *b, tree_zip_fn fn,
			void *ctx, n_tree::Ctree &out);
		// compare: lexicographic ordered-tree comparison under the same flags as
		// equal(). Returns -1/0/1 in out; out==0 iff equal(a,b,traits,flags) when
		// traits callbacks are consistent (compare_node present and equal_node
		// agrees; see G4 note). Per node: values (if flagged), label (if flagged),
		// type then property (if flagged), child_count, then children in order.
		// null == null -> 0; null < non-null (the non-null side is still
		// validated). Malformed input -> false and out unchanged. Forest overload
		// validates every non-null root first (including roots beyond a common
		// prefix), then compares roots in order and root counts. Iterative.
		static bool compare(const tree_node *a, const tree_node *b, int &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		static bool compare(const n_tree::Ctree &a, const n_tree::Ctree &b, int &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		// canonical_hash: rooted unordered structural hash (same construction as
		// rooted_iso_hash; child order independent, metadata per flags). The
		// forest overload hashes the sorted multiset of non-null root hashes, so
		// root order is also irrelevant (empty forest has a stable hash; null
		// roots are skipped; malformed roots fail). Iterative.
		static bool canonical_hash(const tree_node *root, unsigned long long &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);
		static bool canonical_hash(const n_tree::Ctree &tree, unsigned long long &out,
			const tree_traits *traits = nullptr, unsigned flags = tree_match_default);

		// Filtered deep clone into `out` (cleared first; nodes owned by out).
		// Preorder: a dropped node drops its whole subtree; kept nodes deep-copy
		// payload/legacy value/label/type/property/data. Cycle-/shared-safe
		// (already cloned nodes are skipped). Returns kept node count.
		static size_t filter_clone(const tree_node *root, tree_filter_fn keep, void *ctx,
			n_tree::Ctree &out);
		static size_t filter_clone(const n_tree::Ctree &tree, tree_filter_fn keep, void *ctx,
			n_tree::Ctree &out);
	};
}

using namespace n_tree_generic;

#endif
