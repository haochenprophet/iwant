#ifndef TREE_LCT_H
#define TREE_LCT_H

#include "object/object.h"
#include "tree_node.h"

#include <map>
#include <vector>

namespace n_tree_lct {

	// Optional weight projection applied when a node is first registered (G5).
	// Initial value = provider(ctx, node) when set, otherwise node->value.
	typedef long long (*tree_lct_weight_fn)(void *ctx, const tree_node *node);

	// Link-Cut Tree over caller-owned tree_node nodes: a dynamic forest supporting
	// link/cut, connectivity, path aggregates sum/min/max/add, point set/add,
	// path node listing, evert (make_root), find_root and lca with respect to the
	// current represented root. Nodes are registered lazily on first use with
	// initial value = node->value; later point/path updates modify the LCT's
	// stored values, not node->value. All internal nodes are indices into a pool,
	// so default copy/assignment produce an independent LCT snapshot (same
	// node pointers, independent preferred paths/values). Operations are
	// amortized O(log n); path_nodes is O(path length). Unknown/null nodes are
	// rejected (except that link/cut/query on a never-seen node registers it as
	// an isolated node first).
	// Overflow: sum/min/max values, lazy additions and path_add wrap in 64-bit
	// two's-complement arithmetic (defined unsigned helpers), matching
	// Ctree_segment/Ctree_hld; min/max are exact min/max of the wrapped values:
	// a wrapping lazy add marks the splay subtree stale and path_min/path_max
	// refresh exact aggregates from the leaves (normal path queries stay O(log n);
	// refresh is only paid after a wrapping add) (O11).
	class Ctree_lct :public Object
	{
	public:
		Ctree_lct();
		Ctree_lct(const Ctree_lct &other);
		Ctree_lct &operator = (const Ctree_lct &other);
		~Ctree_lct();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_lct); }

		bool contains(const tree_node *node) const;
		size_t size() const { return this->pool.size(); }
		void clear();
		// Set/clear the lazy-registration weight provider (G5). It affects only
		// nodes registered afterwards (use clear() to re-register existing nodes);
		// clear() keeps the provider; copy/assignment copies it.
		void set_weight_provider(tree_lct_weight_fn provider, void *ctx = nullptr);
		tree_lct_weight_fn weight_provider() const { return this->provider; }
		void *weight_provider_ctx() const { return this->provider_ctx; }

		// Add an undirected edge between two different trees (false when null,
		// same node, or already connected). Direction only affects the resulting
		// represented root: it becomes the root of b's tree.
		bool link(const tree_node *a, const tree_node *b);
		// Remove an existing direct edge; false when not adjacent/connected.
		bool cut(const tree_node *a, const tree_node *b);
		bool connected(const tree_node *a, const tree_node *b);
		// Root of a's represented tree; nullptr when node is null.
		tree_node *find_root(const tree_node *node);
		// Evert: make node the represented root of its tree.
		bool make_root(const tree_node *node);
		// LCA with respect to the current represented root; nullptr when
		// disconnected or null.
		tree_node *lca(const tree_node *a, const tree_node *b);

		bool path_sum(const tree_node *a, const tree_node *b, long long &out);
		bool path_min(const tree_node *a, const tree_node *b, long long &out);
		bool path_max(const tree_node *a, const tree_node *b, long long &out);
		bool path_add(const tree_node *a, const tree_node *b, long long delta);
		// Path from a to b inclusive (out cleared first); false when disconnected.
		bool path_nodes(const tree_node *a, const tree_node *b, std::vector<tree_node *> &out);

		bool point_set(const tree_node *node, long long value);
		bool point_add(const tree_node *node, long long delta);
		bool value_at(const tree_node *node, long long &out);

	private:
		struct Node
		{
			int ch[2];
			int fa;
			bool rev;
			long long val;
			long long sum;
			long long mn;
			long long mx;
			long long lazy;
			size_t sz;
			bool stale;
			tree_node *ref;
			Node();
		};
		std::vector<Node> pool;
		std::map<const tree_node *, int> index;
		tree_lct_weight_fn provider;
		void *provider_ctx;

		int ensure(const tree_node *node);
		bool is_root(int x) const;
		void pull(int x);
		void refresh_minmax(int root);
		void apply_rev(int x);
		void apply_add(int x, long long delta);
		void push_down(int x);
		void rotate(int x);
		void splay(int x);
		int access(int x);
		void split(const tree_node *a, const tree_node *b, int &ia, int &ib);
	};
}

using namespace n_tree_lct;

#endif
