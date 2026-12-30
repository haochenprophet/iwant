#ifndef TREE_AVL_H
#define TREE_AVL_H

#include "object/object.h"

#include <vector>

namespace n_tree_avl {

	// AVL tree (self-balancing BST) with unique long long keys.
	// Nodes keep height and subtree size; insert/erase are recursive with
	// O(log n) depth, and rotations restore |height(left)-height(right)| <= 1.
	// Deep copy recomputes height/size for the cloned shape; copy/clear skip
	// already-seen nodes, so corrupt shared/cyclic links terminate safely (O12).
	class Ctree_avl :public Object
	{
	public:
		struct Node
		{
			long long key;
			int height;
			size_t size;
			Node *left;
			Node *right;
			explicit Node(long long key);
		};
	public:
		Node *root;
	public:
		Ctree_avl();
		Ctree_avl(const Ctree_avl &other);
		Ctree_avl &operator = (const Ctree_avl &other);
		~Ctree_avl();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_avl); }

		bool insert(long long key);
		bool erase(long long key);
		bool contains(long long key) const;
		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const { return this->root == nullptr ? 0 : this->root->height; }

		bool min(long long &out) const;
		bool max(long long &out) const;
		bool floor(long long key, long long &out) const;
		bool ceil(long long key, long long &out) const;
		bool predecessor(long long key, long long &out) const;
		bool successor(long long key, long long &out) const;
		bool kth(size_t k, long long &out) const;
		size_t rank(long long key) const;

		void inorder(std::vector<long long> &out) const;
		void level_order(std::vector<long long> &out) const;
		// Checks BST order, AVL balance, stored height/size, and no cycles.
		bool validate() const;
		void clear();
	};
}

using namespace n_tree_avl;

#endif
