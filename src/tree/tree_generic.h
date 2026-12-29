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
		// leave `out` unchanged.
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
