#ifndef TREE_RB_H
#define TREE_RB_H

#include "object/object.h"

#include <vector>

namespace n_tree_rb {

	// Red-black tree with unique long long keys and subtree sizes.
	// Invariants: BST order; root is black; no red node has a red child; every
	// root-to-null path has the same number of black nodes; each node's stored
	// size matches its real subtree. insert/erase/query/kth/rank/black_height are
	// O(log n) worst case; height()/validate() are O(n)/O(n log n). Deep copy is
	// supported.
	// Deep copy skips already-seen nodes and recomputes subtree sizes, so corrupt
	// shared/cyclic links terminate safely (O12).
	class Ctree_rb :public Object
	{
	public:
		enum Ecolor
		{
			red = 0,
			black = 1
		};
		struct Node
		{
			long long key;
			Node *left;
			Node *right;
			Node *parent;
			Ecolor color;
			size_t size;
			Node(long long key);
		};
	public:
		Node *root;
	public:
		Ctree_rb();
		Ctree_rb(const Ctree_rb &other);
		Ctree_rb &operator = (const Ctree_rb &other);
		~Ctree_rb();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_rb); }

		bool insert(long long key);
		bool erase(long long key);
		bool contains(long long key) const;
		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const;
		// Number of black nodes on any root-to-null path (empty tree = 0).
		int black_height() const;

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
		bool validate() const;
		void clear();
	private:
		Node *nil;//shared black sentinel; root==nullptr for an empty public tree
	};
}

using namespace n_tree_rb;

#endif
