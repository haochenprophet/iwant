#include "tree_avl.h"

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_avl {

	static int avl_node_height(const Ctree_avl::Node *node)
	{
		return (node == nullptr) ? 0 : node->height;
	}

	static size_t avl_node_size(const Ctree_avl::Node *node)
	{
		return (node == nullptr) ? 0 : node->size;
	}

	static int avl_balance_factor(const Ctree_avl::Node *node)
	{
		return avl_node_height(node->left) - avl_node_height(node->right);
	}

	// Recompute the stored height and subtree size after a child change.
	static void avl_fix(Ctree_avl::Node *node)
	{
		int left_height = avl_node_height(node->left);
		int right_height = avl_node_height(node->right);

		node->height = 1 + ((left_height > right_height) ? left_height : right_height);
		node->size = 1 + avl_node_size(node->left) + avl_node_size(node->right);
	}

	static Ctree_avl::Node *avl_rotate_right(Ctree_avl::Node *y)
	{
		Ctree_avl::Node *x = y->left;
		Ctree_avl::Node *middle = x->right;

		x->right = y;
		y->left = middle;
		avl_fix(y);
		avl_fix(x);
		return x;
	}

	static Ctree_avl::Node *avl_rotate_left(Ctree_avl::Node *x)
	{
		Ctree_avl::Node *y = x->right;
		Ctree_avl::Node *middle = y->left;

		y->left = x;
		x->right = middle;
		avl_fix(x);
		avl_fix(y);
		return y;
	}

	// Restore the AVL invariant at node (children already balanced) and return
	// the new subtree root.
	static Ctree_avl::Node *avl_balance(Ctree_avl::Node *node)
	{
		int bf = avl_balance_factor(node);

		if (bf > 1)
		{
			if (avl_balance_factor(node->left) < 0) node->left = avl_rotate_left(node->left);
			return avl_rotate_right(node);
		}
		if (bf < -1)
		{
			if (avl_balance_factor(node->right) > 0) node->right = avl_rotate_right(node->right);
			return avl_rotate_left(node);
		}
		return node;
	}

	static Ctree_avl::Node *avl_insert(Ctree_avl::Node *node, long long key, bool &inserted)
	{
		if (node == nullptr)
		{
			inserted = true;
			return new Ctree_avl::Node(key);
		}
		if (key == node->key)
		{
			inserted = false;//duplicate key: leave the tree untouched
			return node;
		}
		if (key < node->key) node->left = avl_insert(node->left, key, inserted);
		else node->right = avl_insert(node->right, key, inserted);
		if (!inserted) return node;
		avl_fix(node);
		return avl_balance(node);
	}

	static Ctree_avl::Node *avl_min_node(Ctree_avl::Node *node)
	{
		while (node->left != nullptr) node = node->left;
		return node;
	}

	static Ctree_avl::Node *avl_erase(Ctree_avl::Node *node, long long key, bool &removed)
	{
		Ctree_avl::Node *child;
		Ctree_avl::Node *succ;

		if (node == nullptr)
		{
			removed = false;
			return nullptr;
		}
		if (key < node->key)
		{
			node->left = avl_erase(node->left, key, removed);
			if (!removed) return node;
		}
		else if (key > node->key)
		{
			node->right = avl_erase(node->right, key, removed);
			if (!removed) return node;
		}
		else
		{
			removed = true;
			if (node->left == nullptr || node->right == nullptr)
			{
				child = (node->left != nullptr) ? node->left : node->right;
				delete node;
				return child;
			}
			//Two children: overwrite the key with the in-order successor, then
			//delete the successor node from the right subtree.
			succ = avl_min_node(node->right);
			node->key = succ->key;
			node->right = avl_erase(node->right, succ->key, removed);
		}
		avl_fix(node);
		return avl_balance(node);
	}
}

Ctree_avl::Node::Node(long long key)
{
	this->key = key;
	this->height = 1;
	this->size = 1;
	this->left = nullptr;
	this->right = nullptr;
}

int Ctree_avl::my_init(void *p)
{
	this->name = "Ctree_avl";
	this->alias = "tree_avl";
	return 0;
}

Ctree_avl::Ctree_avl()
{
	this->root = nullptr;
	this->my_init();
}

Ctree_avl::Ctree_avl(const Ctree_avl &other)
{
	std::set<const Node *> seen;
	std::vector<std::pair<const Node *, Node *> > stack;
	std::vector<Node *> order;
	size_t i;

	this->root = nullptr;
	this->my_init();
	if (other.root == nullptr) return;
	{
		Node *copy = new Node(other.root->key);

		copy->height = 1;
		copy->size = 1;
		this->root = copy;
		seen.insert(other.root);
		stack.push_back(std::make_pair(other.root, copy));
		order.push_back(copy);
		while (!stack.empty())
		{
			const Node *src = stack.back().first;
			Node *dst = stack.back().second;

			stack.pop_back();
			if (src->left != nullptr && seen.insert(src->left).second)
			{
				Node *left = new Node(src->left->key);

				left->height = 1;
				left->size = 1;
				dst->left = left;
				order.push_back(left);
				stack.push_back(std::make_pair(src->left, left));
			}
			if (src->right != nullptr && seen.insert(src->right).second)
			{
				Node *right = new Node(src->right->key);

				right->height = 1;
				right->size = 1;
				dst->right = right;
				order.push_back(right);
				stack.push_back(std::make_pair(src->right, right));
			}
		}
		for (i = order.size(); i > 0; --i)
		{
			Node *n = order[i - 1];
			int hl = (n->left != nullptr) ? n->left->height : 0;
			int hr = (n->right != nullptr) ? n->right->height : 0;

			n->height = 1 + (hl > hr ? hl : hr);
			n->size = 1 + (n->left != nullptr ? n->left->size : 0) +
				(n->right != nullptr ? n->right->size : 0);
		}
	}
}

Ctree_avl &Ctree_avl::operator = (const Ctree_avl &other)
{
	if (this != &other)
	{
		Ctree_avl copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
	}
	return *this;
}

Ctree_avl::~Ctree_avl()
{
	this->clear();
}

bool Ctree_avl::insert(long long key)
{
	bool inserted = false;

	this->root = avl_insert(this->root, key, inserted);
	return inserted;
}

bool Ctree_avl::erase(long long key)
{
	bool removed = false;

	this->root = avl_erase(this->root, key, removed);
	return removed;
}

bool Ctree_avl::contains(long long key) const
{
	const Node *cur = this->root;

	while (cur != nullptr)
	{
		if (key == cur->key) return true;
		cur = (key < cur->key) ? cur->left : cur->right;
	}
	return false;
}

bool Ctree_avl::min(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->left != nullptr) cur = cur->left;
	out = cur->key;
	return true;
}

bool Ctree_avl::max(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->right != nullptr) cur = cur->right;
	out = cur->key;
	return true;
}

bool Ctree_avl::floor(long long key, long long &out) const
{
	const Node *cur = this->root;
	const Node *best = nullptr;

	while (cur != nullptr)
	{
		if (cur->key == key)
		{
			out = cur->key;
			return true;
		}
		if (cur->key < key)
		{
			best = cur;
			cur = cur->right;
		}
		else cur = cur->left;
	}
	if (best == nullptr) return false;
	out = best->key;
	return true;
}

bool Ctree_avl::ceil(long long key, long long &out) const
{
	const Node *cur = this->root;
	const Node *best = nullptr;

	while (cur != nullptr)
	{
		if (cur->key == key)
		{
			out = cur->key;
			return true;
		}
		if (cur->key > key)
		{
			best = cur;
			cur = cur->left;
		}
		else cur = cur->right;
	}
	if (best == nullptr) return false;
	out = best->key;
	return true;
}

bool Ctree_avl::predecessor(long long key, long long &out) const
{
	const Node *cur = this->root;
	const Node *best = nullptr;

	while (cur != nullptr)
	{
		if (cur->key < key)
		{
			best = cur;
			cur = cur->right;
		}
		else cur = cur->left;
	}
	if (best == nullptr) return false;
	out = best->key;
	return true;
}

bool Ctree_avl::successor(long long key, long long &out) const
{
	const Node *cur = this->root;
	const Node *best = nullptr;

	while (cur != nullptr)
	{
		if (cur->key > key)
		{
			best = cur;
			cur = cur->left;
		}
		else cur = cur->right;
	}
	if (best == nullptr) return false;
	out = best->key;
	return true;
}

bool Ctree_avl::kth(size_t k, long long &out) const
{
	const Node *cur = this->root;
	size_t left_size;

	while (cur != nullptr)
	{
		left_size = (cur->left != nullptr) ? cur->left->size : 0;
		if (k < left_size) cur = cur->left;
		else if (k == left_size)
		{
			out = cur->key;
			return true;
		}
		else
		{
			k -= left_size + 1;
			cur = cur->right;
		}
	}
	return false;
}

size_t Ctree_avl::rank(long long key) const
{
	const Node *cur = this->root;
	size_t count = 0;
	size_t left_size;

	while (cur != nullptr)
	{
		if (key <= cur->key) cur = cur->left;
		else
		{
			left_size = (cur->left != nullptr) ? cur->left->size : 0;
			count += left_size + 1;
			cur = cur->right;
		}
	}
	return count;
}

//out.clear() then fill in ascending key order
void Ctree_avl::inorder(std::vector<long long> &out) const
{
	std::vector<const Node *> stack;
	const Node *cur = this->root;

	out.clear();
	while (cur != nullptr || !stack.empty())
	{
		while (cur != nullptr)
		{
			stack.push_back(cur);
			cur = cur->left;
		}
		cur = stack.back();
		stack.pop_back();
		out.push_back(cur->key);
		cur = cur->right;
	}
}

//out.clear() then fill level by level, left child before right child
void Ctree_avl::level_order(std::vector<long long> &out) const
{
	std::vector<const Node *> queue;
	size_t head = 0;
	const Node *cur;

	out.clear();
	if (this->root == nullptr) return;
	queue.push_back(this->root);
	while (head < queue.size())
	{
		cur = queue[head++];
		out.push_back(cur->key);
		if (cur->left != nullptr) queue.push_back(cur->left);
		if (cur->right != nullptr) queue.push_back(cur->right);
	}
}

bool Ctree_avl::validate() const
{
	std::set<const Node *> seen;
	std::map<const Node *, std::pair<size_t, int>> info;
	std::vector<std::pair<const Node *, bool>> stack;
	std::vector<const Node *> in_stack;
	std::map<const Node *, std::pair<size_t, int>>::const_iterator it;
	const Node *cur;
	const Node *prev = nullptr;
	size_t left_size;
	size_t right_size;
	size_t actual_size;
	int left_height;
	int right_height;
	int actual_height;
	int balance;

	if (this->root == nullptr) return true;

	//Postorder walk: rejects cycles/shared nodes, then checks the stored
	//height/size and the AVL balance factor of every node.
	stack.push_back(std::make_pair(this->root, false));
	while (!stack.empty())
	{
		cur = stack.back().first;
		if (!stack.back().second)
		{
			stack.pop_back();
			if (!seen.insert(cur).second) return false;//cycle or shared node
			stack.push_back(std::make_pair(cur, true));
			if (cur->right != nullptr) stack.push_back(std::make_pair(cur->right, false));
			if (cur->left != nullptr) stack.push_back(std::make_pair(cur->left, false));
			continue;
		}
		stack.pop_back();
		left_size = 0;
		right_size = 0;
		left_height = 0;
		right_height = 0;
		if (cur->left != nullptr)
		{
			it = info.find(cur->left);
			if (it == info.end()) return false;
			left_size = it->second.first;
			left_height = it->second.second;
		}
		if (cur->right != nullptr)
		{
			it = info.find(cur->right);
			if (it == info.end()) return false;
			right_size = it->second.first;
			right_height = it->second.second;
		}
		actual_size = left_size + right_size + 1;
		actual_height = 1 + ((left_height > right_height) ? left_height : right_height);
		balance = left_height - right_height;
		if (cur->size != actual_size) return false;
		if (cur->height != actual_height) return false;
		if (balance < -1 || balance > 1) return false;
		info.insert(std::make_pair(cur, std::make_pair(actual_size, actual_height)));
	}

	//In-order keys must be strictly increasing.
	cur = this->root;
	while (cur != nullptr || !in_stack.empty())
	{
		while (cur != nullptr)
		{
			in_stack.push_back(cur);
			cur = cur->left;
		}
		cur = in_stack.back();
		in_stack.pop_back();
		if (prev != nullptr && cur->key <= prev->key) return false;
		prev = cur;
		cur = cur->right;
	}

	it = info.find(this->root);
	if (it == info.end()) return false;
	if (it->second.first != this->size()) return false;
	if (it->second.second != this->height()) return false;
	return true;
}

void Ctree_avl::clear()
{
	std::vector<Node *> stack;
	std::vector<Node *> nodes;
	std::set<Node *> seen;
	Node *node;

	if (this->root == nullptr) return;
	stack.push_back(this->root);
	this->root = nullptr;
	//Collect first: shared or cyclic corrupt links are released exactly once.
	while (!stack.empty())
	{
		node = stack.back();
		stack.pop_back();
		if (!seen.insert(node).second) continue;
		nodes.push_back(node);
		if (node->left != nullptr) stack.push_back(node->left);
		if (node->right != nullptr) stack.push_back(node->right);
	}
	for (size_t i = 0; i < nodes.size(); i++) delete nodes[i];
}

#ifndef TREE_AVL_TEST
#define TREE_AVL_TEST 0//1
#endif

#if TREE_AVL_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_AVL_TEST\n\n";

	return 0;
}
#endif
