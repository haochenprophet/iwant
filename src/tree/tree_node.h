#ifndef TREE_NODE_H
#define TREE_NODE_H

#include "object/object.h"
#include "tree_func.h"

#include <list>
#include <string>
#include <vector>

namespace n_tree_node {

	typedef std::list<void *> tree_sub_node; //void* point to tree_node class
	typedef Udata tree_data;

	// Generic ordered rooted tree node.
	//
	// Legacy fields (node_id/type/property/data/sub_node/operator+=) are
	// preserved. A node has at most one parent; sub_node keeps child order.
	// Parent/child links are maintained by add_sub_node()/remove_sub_node()/
	// detach(); callers that edit sub_node directly must repair parent manually.
	// Nodes do not own/delete their children: see Ctree for arena helpers.
	class tree_node
	{
	public:
		int node_id;
		int type; //node type
		int property;
		tree_data data;
		tree_sub_node sub_node;

		// Generic payload used by tree algorithms (default 0 / empty).
		long long value;
		std::string label;

		// Parent link; null for roots. Maintained by the methods below.
		tree_node *parent;

	public:
		tree_node();
		explicit tree_node(long long value, const std::string &label = "");
		tree_node(long long value, const std::string &label, int type, int property);

		size_t sub_node_count() const { return this->sub_node.size(); }
		bool is_leaf() const { return this->sub_node.empty(); }
		bool is_root() const { return this->parent == nullptr; }
		tree_node *child(size_t index) const;
		std::vector<tree_node *> children() const;

		int depth() const;
		tree_node *root();
		const tree_node *root() const;
		bool is_ancestor_of(const tree_node *node) const;

		// Attach node as the last child. Rejects null/self/ancestor-cycle and
		// duplicate attachment; if node already has another parent it is
		// detached from that parent first. Returns true when attached.
		bool add_sub_node(tree_node *node);
		bool add_sub_node(void *node);
		// Detach node from this parent (does not delete it). Returns true if found.
		bool remove_sub_node(tree_node *node);
		// Detach all children (children become parentless roots; not deleted).
		void clear_sub_nodes();
		// Detach this node from its parent (no-op for roots).
		void detach();

		int get_id(bool display = true);
		// Pre-order walk starting at node (nullptr means this). Iterative and
		// cycle-safe; calls tree_func->runme(node) when tree_func != nullptr.
		// Returns the number of visited nodes.
		int traversal(tree_node *node = nullptr, Ctree_func *tree_func = nullptr);

	public://operator function
		void operator += (tree_node *node) { this->add_sub_node(node); }
		void operator += (void *node) { this->add_sub_node(node); }
	};

	class Ctree_node :public Object
	{
	public:
		tree_node node;
	public:
		Ctree_node();
		~Ctree_node();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_node); }
	};
}

using namespace n_tree_node;

#endif
