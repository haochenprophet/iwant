#include "tree_leftist.h"

#include <set>
#include <utility>
#include <vector>

namespace n_tree_leftist {

	Ctree_leftist::Node::Node(long long k)
	{
		this->key = k;
		this->dist = 1;
		this->size = 1;
		this->left = nullptr;
		this->right = nullptr;
	}

	int Ctree_leftist::my_init(void *p)
	{
		this->name = "Ctree_leftist";
		this->alias = "tree_leftist";
		return 0;
	}

	Ctree_leftist::Ctree_leftist()
	{
		this->root = nullptr;
		this->element_count = 0;
		this->my_init();
	}

	//Deep copy: the shape is cloned into fresh nodes and every dist/size is
	//recomputed, so the copy shares nothing with other.
	Ctree_leftist::Ctree_leftist(const Ctree_leftist &other)
	{
		this->root = nullptr;
		this->element_count = 0;
		this->my_init();
		this->copy_from(other);
	}

	Ctree_leftist &Ctree_leftist::operator = (const Ctree_leftist &other)
	{
		if (this != &other)
		{
			this->copy_from(other);
		}
		return *this;
	}

	Ctree_leftist::~Ctree_leftist()
	{
		this->clear();
	}

	//Iterative meld over the two right spines: descend through the smaller
	//roots, then rebuild the path bottom-up.  The descent only reads links, so
	//no subtree is lost while the unwind rewires each node's right child and
	//restores dist/size.  Equal keys keep a (b->key < a->key picks b), so
	//duplicates are never collapsed.  The stack holds only right-spine nodes,
	//which is O(log n) for a valid leftist heap.
	Ctree_leftist::Node *Ctree_leftist::merge_nodes(Node *a, Node *b)
	{
		std::vector<Node *> stack;
		Node *tail;
		Node *node;

		if (a == nullptr) return b;
		if (b == nullptr) return a;
		while (a != nullptr && b != nullptr)
		{
			if (b->key < a->key) std::swap(a, b);
			stack.push_back(a);
			a = a->right;
		}
		tail = (a != nullptr) ? a : b;
		while (!stack.empty())
		{
			node = stack.back();
			stack.pop_back();
			node->right = tail;
			if (node->left == nullptr ||
				(node->right != nullptr && node->left->dist < node->right->dist))
			{
				std::swap(node->left, node->right);
			}
			node->dist = (node->right != nullptr ? node->right->dist : 0) + 1;
			node->size = 1 + (node->left != nullptr ? node->left->size : 0) +
				(node->right != nullptr ? node->right->size : 0);
			tail = node;
		}
		return tail;
	}

	//merge_nodes() refreshes root->size, so count simply follows the new root.
	bool Ctree_leftist::push(long long value)
	{
		Node *node = new Node(value);

		this->root = merge_nodes(this->root, node);
		this->element_count++;
		return true;
	}

	bool Ctree_leftist::top(long long &out) const
	{
		if (this->root == nullptr) return false;
		out = this->root->key;
		return true;
	}

	//Replace the root with the meld of its two subtrees; merge_nodes() fixes
	//every size on the rebuilt spine, then the old root node is released.
	bool Ctree_leftist::pop(long long &out)
	{
		Node *old;

		if (this->root == nullptr) return false;
		out = this->root->key;
		old = this->root;
		this->root = merge_nodes(old->left, old->right);
		delete old;
		this->element_count--;
		return true;
	}

	//Destructive meld: ownership of all other nodes moves here and other is
	//left empty.  Self-merge and merging an empty heap are no-ops because no
	//node changes hands.
	bool Ctree_leftist::merge(Ctree_leftist &other)
	{
		if (this == &other) return true;
		if (other.root == nullptr) return true;
		this->root = merge_nodes(this->root, other.root);
		this->element_count += other.element_count;
		other.root = nullptr;
		other.element_count = 0;
		return true;
	}

	//Collect first, then release: shared or cyclic corrupt links are freed
	//exactly once and no node is read after deletion.  The walk uses an
	//explicit stack, so an arbitrarily deep left chain cannot overflow the
	//call stack.
	void Ctree_leftist::clear()
	{
		std::vector<Node *> stack;
		std::vector<Node *> nodes;
		std::set<Node *> seen;
		Node *old_root = this->root;
		Node *node;
		size_t i;

		this->root = nullptr;
		this->element_count = 0;
		if (old_root == nullptr) return;
		stack.push_back(old_root);
		while (!stack.empty())
		{
			node = stack.back();
			stack.pop_back();
			if (!seen.insert(node).second) continue;
			nodes.push_back(node);
			if (node->left != nullptr) stack.push_back(node->left);
			if (node->right != nullptr) stack.push_back(node->right);
		}
		for (i = 0; i < nodes.size(); i++) delete nodes[i];
	}

	//Preorder keys with an explicit stack (root first, left subtree before
	//right); the structure itself is not modified.
	std::vector<long long> Ctree_leftist::to_vector() const
	{
		std::vector<long long> result;
		std::vector<const Node *> stack;
		const Node *node;

		if (this->root == nullptr) return result;
		stack.push_back(this->root);
		while (!stack.empty())
		{
			node = stack.back();
			stack.pop_back();
			result.push_back(node->key);
			if (node->right != nullptr) stack.push_back(node->right);
			if (node->left != nullptr) stack.push_back(node->left);
		}
		return result;
	}

	//Iterative structural check: rejection of cycles/shared nodes, min-heap
	//order on every parent edge, leftist dist invariant, exact dist/size
	//fields, and the stored element_count against the reachable node count.  Never
	//recurses, so a deep or corrupt shape cannot overflow the call stack.
	bool Ctree_leftist::validate() const
	{
		std::set<const Node *> seen;
		std::vector<const Node *> stack;
		const Node *node;
		int left_dist;
		int right_dist;
		size_t node_count = 0;

		if (this->root == nullptr) return this->element_count == 0;
		stack.push_back(this->root);
		seen.insert(this->root);
		while (!stack.empty())
		{
			node = stack.back();
			stack.pop_back();
			node_count++;
			left_dist = (node->left != nullptr) ? node->left->dist : 0;
			right_dist = (node->right != nullptr) ? node->right->dist : 0;
			if (node->dist != right_dist + 1) return false;//dist != dist(right)+1
			if (left_dist < right_dist) return false;//leftist invariant broken
			if (node->size != 1 +
				(node->left != nullptr ? node->left->size : 0) +
				(node->right != nullptr ? node->right->size : 0))
			{
				return false;//stored subtree size is wrong
			}
			if (node->left != nullptr)
			{
				if (node->left->key < node->key) return false;//min-heap broken
				if (!seen.insert(node->left).second) return false;//cycle or shared node
				stack.push_back(node->left);
			}
			if (node->right != nullptr)
			{
				if (node->right->key < node->key) return false;//min-heap broken
				if (!seen.insert(node->right).second) return false;//cycle or shared node
				stack.push_back(node->right);
			}
		}
		if (node_count != this->element_count) return false;//count disagrees with nodes
		if (this->root->size != node_count) return false;
		return true;
	}

	//Clear first, then clone the shape with an explicit stack.  Keys are copied
	//into fresh nodes and every dist/size is recomputed bottom-up from the
	//reverse preorder, so the result is an independent, valid leftist heap
	//even if the source fields were stale.  Source nodes already seen are
	//skipped, so a corrupt shared/cyclic source cannot loop or duplicate.
	void Ctree_leftist::copy_from(const Ctree_leftist &other)
	{
		std::vector<std::pair<const Node *, Node *> > stack;
		std::vector<Node *> order;
		std::set<const Node *> seen;
		Node *new_root;
		Node *copy;
		Node *node;
		const Node *source;
		size_t i;

		this->clear();
		if (other.root == nullptr) return;
		new_root = new Node(other.root->key);
		seen.insert(other.root);
		stack.push_back(std::make_pair(other.root, new_root));
		while (!stack.empty())
		{
			source = stack.back().first;
			copy = stack.back().second;
			stack.pop_back();
			order.push_back(copy);
			if (source->left != nullptr && seen.insert(source->left).second)
			{
				node = new Node(source->left->key);
				copy->left = node;
				stack.push_back(std::make_pair(source->left, node));
			}
			if (source->right != nullptr && seen.insert(source->right).second)
			{
				node = new Node(source->right->key);
				copy->right = node;
				stack.push_back(std::make_pair(source->right, node));
			}
		}
		//Parents precede children in order, so the reverse visit computes each
		//child before its parent.
		for (i = order.size(); i > 0; i--)
		{
			node = order[i - 1];
			node->dist = (node->right != nullptr ? node->right->dist : 0) + 1;
			node->size = 1 + (node->left != nullptr ? node->left->size : 0) +
				(node->right != nullptr ? node->right->size : 0);
		}
		this->root = new_root;
		this->element_count = new_root->size;
	}
}

#ifndef TREE_LEFTIST_TEST
#define TREE_LEFTIST_TEST 0//1
#endif

#if TREE_LEFTIST_TEST
#include <iostream>
int main()
{
	Ctree_leftist a;
	Ctree_leftist b;
	long long value;
	long long v;

	for (v = 5; v >= 1; v--) a.push(v);
	b.push(9);
	b.push(2);
	b.push(2);
	if (!a.validate() || !b.validate()) return 1;
	if (!a.merge(b)) return 1;
	if (!b.empty() || b.size() != 0 || !b.validate()) return 1;
	if (!a.validate() || a.size() != 8) return 1;
	std::cout << "TREE_LEFTIST_TEST:";
	while (a.pop(value)) std::cout << ' ' << value;
	std::cout << "\n";
	return (a.empty() && a.size() == 0 && a.validate()) ? 0 : 1;
}
#endif
