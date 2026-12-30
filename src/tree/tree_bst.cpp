#include "tree_bst.h"

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_bst {

	// Subtree height computed with an explicit stack, so even a degenerate
	// (sorted-insert) tree cannot overflow the call stack.
	static int bst_height(const Ctree_bst::Node *root)
	{
		std::vector<std::pair<const Ctree_bst::Node *, int>> stack;
		const Ctree_bst::Node *node;
		int depth;
		int best = 0;

		if (root == nullptr) return 0;
		stack.push_back(std::make_pair(root, 1));
		while (!stack.empty())
		{
			node = stack.back().first;
			depth = stack.back().second;
			stack.pop_back();
			if (depth > best) best = depth;
			if (node->left != nullptr) stack.push_back(std::make_pair(node->left, depth + 1));
			if (node->right != nullptr) stack.push_back(std::make_pair(node->right, depth + 1));
		}
		return best;
	}
}

Ctree_bst::Node::Node(long long key)
{
	this->key = key;
	this->left = nullptr;
	this->right = nullptr;
	this->size = 1;
}

int Ctree_bst::my_init(void *p)
{
	this->name = "Ctree_bst";
	this->alias = "tree_bst";
	return 0;
}

Ctree_bst::Ctree_bst()
{
	this->root = nullptr;
	this->my_init();
}

Ctree_bst::Ctree_bst(const Ctree_bst &other)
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

				left->size = 1;
				dst->left = left;
				order.push_back(left);
				stack.push_back(std::make_pair(src->left, left));
			}
			if (src->right != nullptr && seen.insert(src->right).second)
			{
				Node *right = new Node(src->right->key);

				right->size = 1;
				dst->right = right;
				order.push_back(right);
				stack.push_back(std::make_pair(src->right, right));
			}
		}
		//Parents precede children in order: recompute exact sizes backwards.
		for (i = order.size(); i > 0; --i)
		{
			Node *n = order[i - 1];

			n->size = 1 + (n->left != nullptr ? n->left->size : 0) +
				(n->right != nullptr ? n->right->size : 0);
		}
	}
}

Ctree_bst &Ctree_bst::operator = (const Ctree_bst &other)
{
	if (this != &other)
	{
		Ctree_bst copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
	}
	return *this;
}

Ctree_bst::~Ctree_bst()
{
	this->clear();
}

bool Ctree_bst::insert(long long key)
{
	std::vector<Node *> path;//ancestors of the new node, root first
	Node *cur = this->root;
	size_t i;

	if (cur == nullptr)//first key becomes the root
	{
		this->root = new Node(key);
		return true;
	}
	while (cur != nullptr)
	{
		if (key == cur->key) return false;//keys are unique
		path.push_back(cur);
		if (key < cur->key)
		{
			if (cur->left == nullptr)
			{
				cur->left = new Node(key);
				for (i = 0; i < path.size(); i++) path[i]->size++;
				return true;
			}
			cur = cur->left;
		}
		else
		{
			if (cur->right == nullptr)
			{
				cur->right = new Node(key);
				for (i = 0; i < path.size(); i++) path[i]->size++;
				return true;
			}
			cur = cur->right;
		}
	}
	return false;
}

bool Ctree_bst::erase(long long key)
{
	std::vector<Node *> path;//ancestors of the target, root first
	std::vector<int> dirs;//0 = target is a left link, 1 = right link
	std::vector<Node *> inner;//nodes above the successor under cur->right
	Node *cur = this->root;
	Node *parent;
	Node *child;
	Node *succ_parent;
	Node *succ;
	size_t i;

	while (cur != nullptr && cur->key != key)
	{
		path.push_back(cur);
		if (key < cur->key)
		{
			dirs.push_back(0);
			cur = cur->left;
		}
		else
		{
			dirs.push_back(1);
			cur = cur->right;
		}
	}
	if (cur == nullptr) return false;//key is absent

	if (cur->left != nullptr && cur->right != nullptr)
	{
		//Replace cur's key with its in-order successor (the minimum of the right
		//subtree), then unlink the successor, which has no left child.
		succ_parent = cur;
		succ = cur->right;
		while (succ->left != nullptr)
		{
			inner.push_back(succ);
			succ_parent = succ;
			succ = succ->left;
		}
		cur->key = succ->key;
		if (inner.empty()) cur->right = succ->right;
		else succ_parent->left = succ->right;
		delete succ;
		//Every ancestor of cur and every node above succ lost exactly one node.
		for (i = 0; i < path.size(); i++) path[i]->size--;
		cur->size--;
		for (i = 0; i < inner.size(); i++) inner[i]->size--;
		return true;
	}

	child = (cur->left != nullptr) ? cur->left : cur->right;
	if (path.empty()) this->root = child;
	else
	{
		parent = path.back();
		if (dirs.back() == 0) parent->left = child;
		else parent->right = child;
	}
	delete cur;
	for (i = 0; i < path.size(); i++) path[i]->size--;
	return true;
}

bool Ctree_bst::contains(long long key) const
{
	const Node *cur = this->root;

	while (cur != nullptr)
	{
		if (key == cur->key) return true;
		cur = (key < cur->key) ? cur->left : cur->right;
	}
	return false;
}

int Ctree_bst::height() const
{
	return bst_height(this->root);
}

bool Ctree_bst::min(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->left != nullptr) cur = cur->left;
	out = cur->key;
	return true;
}

bool Ctree_bst::max(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->right != nullptr) cur = cur->right;
	out = cur->key;
	return true;
}

bool Ctree_bst::floor(long long key, long long &out) const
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

bool Ctree_bst::ceil(long long key, long long &out) const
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

bool Ctree_bst::predecessor(long long key, long long &out) const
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

bool Ctree_bst::successor(long long key, long long &out) const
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

bool Ctree_bst::kth(size_t k, long long &out) const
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

size_t Ctree_bst::rank(long long key) const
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
void Ctree_bst::inorder(std::vector<long long> &out) const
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
void Ctree_bst::level_order(std::vector<long long> &out) const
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

bool Ctree_bst::validate() const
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
	int left_height;
	int right_height;
	int actual_height;

	if (this->root == nullptr) return true;

	//Postorder walk: rejects cycles/shared nodes and checks every size field.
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
		if (cur->size != left_size + right_size + 1) return false;
		actual_height = 1 + ((left_height > right_height) ? left_height : right_height);
		info.insert(std::make_pair(cur, std::make_pair(left_size + right_size + 1, actual_height)));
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

void Ctree_bst::clear()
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

#ifndef TREE_BST_TEST
#define TREE_BST_TEST 0//1
#endif

#if TREE_BST_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_BST_TEST\n\n";

	return 0;
}
#endif
