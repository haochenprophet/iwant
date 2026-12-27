#ifndef TREE_SPLAY_H
#define TREE_SPLAY_H

#include "object/object.h"

#include <vector>

namespace n_tree_splay {

	// Splay tree with unique long long keys and subtree sizes. Every access
	// (contains/min/max/floor/ceil/predecessor/successor/kth/rank) splays the
	// located node to the root; insert splays the new (or duplicate) node;
	// erase splays the removed node then joins its left/right subtrees.
	// Amortized O(log n) per operation (worst-case single operation O(n)).
	// Queries are non-const because they restructure the tree; inorder,
	// level_order, height, size and validate do not mutate. Deep copy is
	// supported; parent pointers and subtree sizes are always maintained.
	class Ctree_splay :public Object
	{
	public:
		struct Node
		{
			long long key;
			Node *left;
			Node *right;
			Node *parent;
			size_t size;
			explicit Node(long long key);
		};
	public:
		Node *root;
	public:
		Ctree_splay();
		Ctree_splay(const Ctree_splay &other);
		Ctree_splay &operator = (const Ctree_splay &other);
		~Ctree_splay();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_splay); }

		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const;//nodes on longest path; empty=0, leaf=1

		bool insert(long long key);
		bool erase(long long key);
		bool contains(long long key);
		bool min(long long &out);
		bool max(long long &out);
		bool floor(long long key, long long &out);
		bool ceil(long long key, long long &out);
		bool predecessor(long long key, long long &out);
		bool successor(long long key, long long &out);
		bool kth(size_t k, long long &out);//0-based; splays the selected node
		size_t rank(long long key);//number of keys strictly less than key

		void inorder(std::vector<long long> &out) const;
		void level_order(std::vector<long long> &out) const;
		bool validate() const;
		void clear();
	private:
		void rotate(Node *x);
		void splay(Node *x);
		Node *find_node(long long key, Node **last);
		void clone_from(const Ctree_splay &other);
	};
}

using namespace n_tree_splay;

#endif
