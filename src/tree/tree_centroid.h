#ifndef TREE_CENTROID_H
#define TREE_CENTROID_H

#include "object/object.h"
#include "tree_node.h"

#include <map>
#include <string>
#include <vector>

namespace n_tree_centroid {

	// Centroid decomposition of a tree_node tree (undirected view of child links),
	// with dynamic nearest-marked-node queries.
	//
	// build(root) is iterative (O(n log n) worst case): every node becomes a
	// centroid at some decomposition level; centroid_parent/centroid_depth expose
	// the centroid tree and centroid_ancestors(node) lists the centroids whose
	// components contain node, from the root centroid down to node's own
	// centroid.  mark(node) activates a node in O(log n); nearest_marked(node,
	// out) returns the minimum edge distance to any marked node in O(log n)
	// (false when no node is marked or node is unknown); reset_marks clears marks.
	// The decomposition is a snapshot pointing to caller-owned nodes (never
	// deleted); rebuild after topology changes.  build(nullptr) is empty; cycles,
	// shared nodes and null children are rejected.  Default copy is independent.
	class Ctree_centroid :public Object
	{
	public:
		Ctree_centroid();
		explicit Ctree_centroid(tree_node *root);
		~Ctree_centroid();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_centroid); }

		bool build(tree_node *root);
		void clear();
		bool empty() const { return this->nodes.empty(); }
		size_t size() const { return this->nodes.size(); }
		tree_node *root() const { return this->root_node; }
		int max_centroid_depth() const { return this->max_depth_value; }
		bool contains(const tree_node *node) const;

		tree_node *centroid_root() const;//nullptr when empty
		tree_node *centroid_parent(const tree_node *node) const;//nullptr for root/unknown
		int centroid_depth(const tree_node *node) const;//-1 unknown; root centroid=0
		// Clears out, then appends centroid ancestors from root centroid to node's
		// own centroid; false (and empty out) when unknown/null.
		bool centroid_ancestors(const tree_node *node, std::vector<tree_node *> &out) const;

		void reset_marks();
		bool mark(const tree_node *node);//false when unknown/null; idempotent
		bool nearest_marked(const tree_node *node, int &out_distance) const;//false no marks/unknown
		size_t marked_count() const { return this->marked_count_value; }

		// Checks decomposition invariants (parents/depths/paths/distances/marks).
		bool validate(std::string *err = nullptr) const;
	private:
		struct Entry
		{
			size_t centroid;
			int distance;
			Entry(size_t c = 0, int d = 0) : centroid(c), distance(d) {}
		};
		tree_node *root_node;
		int max_depth_value;
		std::vector<tree_node *> nodes;
		std::vector<size_t> centroid_parent_index;//SIZE_MAX for root
		std::vector<int> centroid_depth_value;
		std::vector<std::vector<Entry> > paths;//root centroid -> own centroid entries
		std::vector<long long> best;//best marked distance per centroid (INF when none)
		std::vector<char> marked;
		size_t marked_count_value;
		std::map<const tree_node *, size_t> index;
	};
}

using namespace n_tree_centroid;

#endif
