#ifndef TREE_ALGO_H
#define TREE_ALGO_H

#include "object/object.h"
#include "tree_node.h"

#include <string>
#include <vector>

// Static generic-tree algorithms for caller-owned tree_node trees.
//
// Conventions:
//   - Empty tree: size/leaves/height/width/diameter/sum_depths/max_path_sum are 0.
//   - A single node has height 1, diameter 0, depth 0, degree 0.
//   - Binary-tree helpers use child(0) as left and child(1) as right; a node with
//     more than two children is invalid for those helpers.
//   - All traversals and measurements are iterative unless the name ends in
//     "_recursive"; the recursive variants are provided for small/shallow trees.
//   - Nodes are never allocated/deleted by Ctree_algo.
//   - sum_depths/max_path_sum/tree_max_independent_set wrap in 64-bit
//     two's-complement (defined, matching Ctree_generic G5); equal skips already
//     verified node pairs so cyclic/shared graphs terminate (O11).
namespace n_tree_algo {

	class Ctree_algo :public Object
	{
	public:
		Ctree_algo();
		~Ctree_algo();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_algo); }

		// ---- traversals (iterative) ----
		static void preorder(const tree_node *root, std::vector<tree_node *> &out);
		static void postorder(const tree_node *root, std::vector<tree_node *> &out);
		static void level_order(const tree_node *root, std::vector<tree_node *> &out);
		// In-order of a binary tree: left subtree, node, right subtree.
		static void inorder(const tree_node *root, std::vector<tree_node *> &out);
		// Recursive variants (depth limited by the call stack).
		static void preorder_recursive(const tree_node *root, std::vector<tree_node *> &out);
		static void postorder_recursive(const tree_node *root, std::vector<tree_node *> &out);
		static void inorder_recursive(const tree_node *root, std::vector<tree_node *> &out);

		// ---- basic measurements ----
		static size_t size(const tree_node *root);
		static int height(const tree_node *root);              // nodes on longest root->leaf path
		static size_t leaves(const tree_node *root);
		static int degree(const tree_node *node);
		static int depth(const tree_node *node);               // edges from root
		static size_t max_width(const tree_node *root);        // maximum nodes at one level
		static long long sum_depths(const tree_node *root);    // sum of all node depths

		// ---- paths / connectivity ----
		static tree_node *lca(tree_node *a, tree_node *b);            // nullptr if disconnected
		static int distance(const tree_node *a, const tree_node *b);   // edges; -1 if disconnected
		static bool path_between(const tree_node *a, const tree_node *b,
			std::vector<tree_node *> &path);                           // a..b inclusive
		static void ancestors(const tree_node *node, std::vector<tree_node *> &out);
		static bool is_ancestor(const tree_node *a, const tree_node *b);
		static size_t subtree_size(const tree_node *node);

		// ---- diameter / center / centroid ----
		// Unweighted diameter in edges; optional path lists nodes from one end to the other.
		static int diameter(const tree_node *root, std::vector<tree_node *> *path = nullptr);
		static tree_node *center(const tree_node *root);               // first of centers; nullptr if empty
		static void centers(const tree_node *root, std::vector<tree_node *> &out); // 1 or 2 nodes
		static tree_node *centroid(const tree_node *root);             // one centroid; nullptr if empty

		// ---- weighted tree DP ----
		// Maximum sum of node values on any simple path. For an empty tree returns 0;
		// for a non-empty tree a single node is a valid path (result may be negative).
		static long long max_path_sum(const tree_node *root);
		// Maximum-weight independent set on a tree; empty set allowed, so result >= 0.
		static long long tree_max_independent_set(const tree_node *root);

		// ---- binary-tree properties and transforms ----
		static bool is_balanced(const tree_node *root);   // height-balanced at every node
		static bool is_full(const tree_node *root);       // 0 or 2 children per node
		static bool is_complete(const tree_node *root);   // complete binary tree
		static bool is_perfect(const tree_node *root);    // all levels full
		static bool is_bst(const tree_node *root);        // strict: left < node < right, unique values
		static bool is_symmetric(const tree_node *root);  // mirror symmetry by value/structure
		static void mirror(tree_node *root);              // reverse child order at every node

		// ---- search / structure utilities ----
		static tree_node *find(const tree_node *root, long long value); // first pre-order match
		// value/label/type/property + ordered shape; repeated node pairs are
		// skipped, so cyclic/shared graphs terminate (O11; G4 Ctree_generic::equal
		// remains the strict malformed-input-rejecting variant).
		static bool equal(const tree_node *a, const tree_node *b);
		static bool has_cycle(const tree_node *root);                   // repeated node/broken parent link
	};
}

using namespace n_tree_algo;

#endif
