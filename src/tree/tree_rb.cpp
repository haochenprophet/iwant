#include "tree_rb.h"

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_rb {

	static size_t rb_node_size(const Ctree_rb::Node *node)
	{
		return (node == nullptr) ? 0 : node->size;
	}

	//A missing child is treated as a black leaf during deletion.
	static bool rb_is_black(const Ctree_rb::Node *node)
	{
		return (node == nullptr) || node->color == Ctree_rb::black;
	}

	static void rb_fix_size(Ctree_rb::Node *node)
	{
		node->size = 1 + rb_node_size(node->left) + rb_node_size(node->right);
	}

	//Rotations keep the total subtree size unchanged; only x and y need a
	//fresh subtree size.
	static void rb_rotate_left(Ctree_rb::Node *x, Ctree_rb::Node *&root)
	{
		Ctree_rb::Node *y = x->right;
		Ctree_rb::Node *middle = y->left;
		Ctree_rb::Node *parent = x->parent;

		y->parent = parent;
		if (parent == nullptr) root = y;
		else if (parent->left == x) parent->left = y;
		else parent->right = y;
		y->left = x;
		x->parent = y;
		x->right = middle;
		if (middle != nullptr) middle->parent = x;
		rb_fix_size(x);
		rb_fix_size(y);
	}

	static void rb_rotate_right(Ctree_rb::Node *x, Ctree_rb::Node *&root)
	{
		Ctree_rb::Node *y = x->left;
		Ctree_rb::Node *middle = y->right;
		Ctree_rb::Node *parent = x->parent;

		y->parent = parent;
		if (parent == nullptr) root = y;
		else if (parent->left == x) parent->left = y;
		else parent->right = y;
		y->right = x;
		x->parent = y;
		x->left = middle;
		if (middle != nullptr) middle->parent = x;
		rb_fix_size(x);
		rb_fix_size(y);
	}

	static void rb_update_sizes_up(Ctree_rb::Node *node)
	{
		while (node != nullptr)
		{
			rb_fix_size(node);
			node = node->parent;
		}
	}

	//x is the replacement child (possibly nullptr) of the removed black node;
	//x_parent is its parent while x is still nullptr.
	static void rb_erase_fixup(Ctree_rb::Node *x, Ctree_rb::Node *x_parent, Ctree_rb::Node *&root)
	{
		Ctree_rb::Node *p;
		Ctree_rb::Node *w;

		while (x != root && rb_is_black(x))
		{
			p = (x != nullptr) ? x->parent : x_parent;
			if (p == nullptr) break;//defensive: only reachable from a corrupt tree
			if (p->left == x)
			{
				w = p->right;
				if (w == nullptr) break;//a black-height deficit always has a sibling
				if (w->color == Ctree_rb::red)
				{
					w->color = Ctree_rb::black;
					p->color = Ctree_rb::red;
					rb_rotate_left(p, root);
					w = p->right;
				}
				if (rb_is_black(w->left) && rb_is_black(w->right))
				{
					w->color = Ctree_rb::red;
					x = p;
					x_parent = p->parent;
				}
				else
				{
					if (rb_is_black(w->right))
					{
						if (w->left != nullptr) w->left->color = Ctree_rb::black;
						w->color = Ctree_rb::red;
						rb_rotate_right(w, root);
						w = p->right;
					}
					w->color = p->color;
					p->color = Ctree_rb::black;
					if (w->right != nullptr) w->right->color = Ctree_rb::black;
					rb_rotate_left(p, root);
					x = root;
					x_parent = nullptr;
				}
			}
			else
			{
				w = p->left;
				if (w == nullptr) break;
				if (w->color == Ctree_rb::red)
				{
					w->color = Ctree_rb::black;
					p->color = Ctree_rb::red;
					rb_rotate_right(p, root);
					w = p->left;
				}
				if (rb_is_black(w->left) && rb_is_black(w->right))
				{
					w->color = Ctree_rb::red;
					x = p;
					x_parent = p->parent;
				}
				else
				{
					if (rb_is_black(w->left))
					{
						if (w->right != nullptr) w->right->color = Ctree_rb::black;
						w->color = Ctree_rb::red;
						rb_rotate_left(w, root);
						w = p->left;
					}
					w->color = p->color;
					p->color = Ctree_rb::black;
					if (w->left != nullptr) w->left->color = Ctree_rb::black;
					rb_rotate_right(p, root);
					x = root;
					x_parent = nullptr;
				}
			}
		}
		if (x != nullptr) x->color = Ctree_rb::black;
	}
}

Ctree_rb::Node::Node(long long key)
{
	this->key = key;
	this->left = nullptr;
	this->right = nullptr;
	this->parent = nullptr;
	this->color = red;
	this->size = 1;
}

int Ctree_rb::my_init(void *p)
{
	this->name = "Ctree_rb";
	this->alias = "tree_rb";
	return 0;
}

Ctree_rb::Ctree_rb()
{
	this->root = nullptr;
	this->nil = nullptr;//nullptr leaves; the optional shared sentinel is not allocated
	this->my_init();
}

Ctree_rb::Ctree_rb(const Ctree_rb &other)
{
	std::set<const Node *> seen;
	std::vector<std::pair<const Node *, Node *> > stack;
	std::vector<Node *> order;
	size_t i;

	this->root = nullptr;
	this->nil = nullptr;
	this->my_init();
	if (other.root == nullptr || other.root == other.nil) return;
	{
		Node *copy = new Node(other.root->key);

		copy->color = other.root->color;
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

				left->color = src->left->color;
				left->size = 1;
				left->parent = dst;
				dst->left = left;
				order.push_back(left);
				stack.push_back(std::make_pair(src->left, left));
			}
			if (src->right != nullptr && seen.insert(src->right).second)
			{
				Node *right = new Node(src->right->key);

				right->color = src->right->color;
				right->size = 1;
				right->parent = dst;
				dst->right = right;
				order.push_back(right);
				stack.push_back(std::make_pair(src->right, right));
			}
		}
		//Parents precede children in order; recompute exact subtree sizes.
		for (i = order.size(); i > 0; --i)
		{
			Node *n = order[i - 1];

			n->size = 1 + (n->left != nullptr ? n->left->size : 0) +
				(n->right != nullptr ? n->right->size : 0);
		}
	}
}

Ctree_rb &Ctree_rb::operator = (const Ctree_rb &other)
{
	if (this != &other)
	{
		Ctree_rb copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
		this->nil = nullptr;
	}
	return *this;
}

Ctree_rb::~Ctree_rb()
{
	this->clear();
}

bool Ctree_rb::insert(long long key)
{
	Node *cur = this->root;
	Node *parent = nullptr;
	Node *node;
	Node *z;
	Node *p;
	Node *g;
	Node *uncle;

	while (cur != nullptr)
	{
		if (key == cur->key) return false;//keys are unique
		parent = cur;
		cur = (key < cur->key) ? cur->left : cur->right;
	}
	node = new Node(key);
	node->parent = parent;
	if (parent == nullptr) this->root = node;
	else if (key < parent->key) parent->left = node;
	else parent->right = node;
	for (cur = parent; cur != nullptr; cur = cur->parent) cur->size++;

	//New node is red; restore black height and the no-red-red invariant.
	z = node;
	while (z->parent != nullptr && z->parent->color == red)
	{
		p = z->parent;
		g = p->parent;
		if (g == nullptr) break;//a red parent cannot be the root
		if (p == g->left)
		{
			uncle = g->right;
			if (uncle != nullptr && uncle->color == red)
			{
				p->color = black;
				uncle->color = black;
				g->color = red;
				z = g;
			}
			else
			{
				if (z == p->right)
				{
					z = p;
					rb_rotate_left(z, this->root);
					p = z->parent;
					g = p->parent;
				}
				p->color = black;
				g->color = red;
				rb_rotate_right(g, this->root);
			}
		}
		else
		{
			uncle = g->left;
			if (uncle != nullptr && uncle->color == red)
			{
				p->color = black;
				uncle->color = black;
				g->color = red;
				z = g;
			}
			else
			{
				if (z == p->left)
				{
					z = p;
					rb_rotate_right(z, this->root);
					p = z->parent;
					g = p->parent;
				}
				p->color = black;
				g->color = red;
				rb_rotate_left(g, this->root);
			}
		}
	}
	if (this->root != nullptr) this->root->color = black;
	return true;
}

bool Ctree_rb::erase(long long key)
{
	Node *z = this->root;
	Node *removed;
	Node *succ;
	Node *child;
	Node *parent;
	bool removed_black;

	while (z != nullptr && z->key != key)
	{
		z = (key < z->key) ? z->left : z->right;
	}
	if (z == nullptr) return false;//key is absent

	if (z->left != nullptr && z->right != nullptr)
	{
		//Overwrite the key with the in-order successor, then unlink the
		//successor node, which never has a left child.
		succ = z->right;
		while (succ->left != nullptr) succ = succ->left;
		z->key = succ->key;
		removed = succ;
	}
	else removed = z;

	child = (removed->left != nullptr) ? removed->left : removed->right;
	parent = removed->parent;
	removed_black = (removed->color == black);

	if (parent == nullptr) this->root = child;
	else if (parent->left == removed) parent->left = child;
	else parent->right = child;
	if (child != nullptr) child->parent = parent;
	rb_update_sizes_up(parent);

	if (removed_black) rb_erase_fixup(child, parent, this->root);
	delete removed;
	if (this->root != nullptr) this->root->color = black;
	return true;
}

bool Ctree_rb::contains(long long key) const
{
	const Node *cur = this->root;

	while (cur != nullptr)
	{
		if (key == cur->key) return true;
		cur = (key < cur->key) ? cur->left : cur->right;
	}
	return false;
}

//Number of nodes on the longest root-to-null path; empty tree = 0.
//Node keeps no height field, so this is computed iteratively in O(n).
int Ctree_rb::height() const
{
	std::vector<std::pair<const Node *, int> > stack;
	const Node *node;
	int depth;
	int best = 0;

	if (this->root == nullptr) return 0;
	stack.push_back(std::make_pair(this->root, 1));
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

//Black nodes on a root-to-null path, root included and null excluded.
int Ctree_rb::black_height() const
{
	const Node *cur = this->root;
	int count = 0;

	while (cur != nullptr)
	{
		if (cur->color == black) count++;
		cur = cur->left;
	}
	return count;
}

bool Ctree_rb::min(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->left != nullptr) cur = cur->left;
	out = cur->key;
	return true;
}

bool Ctree_rb::max(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->right != nullptr) cur = cur->right;
	out = cur->key;
	return true;
}

bool Ctree_rb::floor(long long key, long long &out) const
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

bool Ctree_rb::ceil(long long key, long long &out) const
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

bool Ctree_rb::predecessor(long long key, long long &out) const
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

bool Ctree_rb::successor(long long key, long long &out) const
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

bool Ctree_rb::kth(size_t k, long long &out) const
{
	const Node *cur = this->root;
	size_t left_size;

	if (k >= this->size()) return false;//out of range, leave out untouched
	while (cur != nullptr)
	{
		left_size = rb_node_size(cur->left);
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

size_t Ctree_rb::rank(long long key) const
{
	const Node *cur = this->root;
	size_t count = 0;

	while (cur != nullptr)
	{
		if (key <= cur->key) cur = cur->left;
		else
		{
			count += rb_node_size(cur->left) + 1;
			cur = cur->right;
		}
	}
	return count;
}

//out.clear() then fill in ascending key order
void Ctree_rb::inorder(std::vector<long long> &out) const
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
void Ctree_rb::level_order(std::vector<long long> &out) const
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

bool Ctree_rb::validate() const
{
	struct NodeInfo
	{
		size_t size;
		int black_height;
		int height;
	};

	std::set<const Node *> seen;
	std::map<const Node *, NodeInfo> info;
	std::vector<std::pair<const Node *, bool> > stack;
	std::vector<const Node *> in_stack;
	std::map<const Node *, NodeInfo>::const_iterator it;
	const Node *cur;
	const Node *prev = nullptr;
	NodeInfo left_info;
	NodeInfo right_info;
	NodeInfo actual;
	size_t actual_size;
	int actual_height;
	int actual_black_height;

	//The nil sentinel and nullptr both mean an empty, normalized tree.
	if (this->root == nullptr || this->root == this->nil) return true;
	if (this->root->parent != nullptr) return false;

	//Iterative post-order walk: rejects cycles/shared nodes, checks parent
	//links, colors, size fields, and black heights without touching the call
	//stack (so even a deep corrupt chain cannot overflow it).
	stack.push_back(std::make_pair(this->root, false));
	while (!stack.empty())
	{
		if (!stack.back().second)
		{
			cur = stack.back().first;
			if (!seen.insert(cur).second) return false;//cycle or shared node
			if (cur->color != red && cur->color != black) return false;
			if (cur->left != nullptr && cur->left->parent != cur) return false;
			if (cur->right != nullptr && cur->right->parent != cur) return false;
			if (cur->color == red)
			{
				if (cur->left != nullptr && cur->left->color == red) return false;
				if (cur->right != nullptr && cur->right->color == red) return false;
			}
			stack.back().second = true;
			if (cur->right != nullptr) stack.push_back(std::make_pair(cur->right, false));
			if (cur->left != nullptr) stack.push_back(std::make_pair(cur->left, false));
			continue;
		}
		cur = stack.back().first;
		stack.pop_back();
		left_info.size = 0;
		left_info.black_height = 0;
		left_info.height = 0;
		right_info = left_info;
		if (cur->left != nullptr)
		{
			it = info.find(cur->left);
			if (it == info.end()) return false;
			left_info = it->second;
		}
		if (cur->right != nullptr)
		{
			it = info.find(cur->right);
			if (it == info.end()) return false;
			right_info = it->second;
		}
		if (left_info.black_height != right_info.black_height) return false;
		actual_black_height = left_info.black_height + ((cur->color == black) ? 1 : 0);
		actual_size = left_info.size + right_info.size + 1;
		if (cur->size != actual_size) return false;
		actual_height = 1 + ((left_info.height > right_info.height) ? left_info.height : right_info.height);
		actual.size = actual_size;
		actual.black_height = actual_black_height;
		actual.height = actual_height;
		info.insert(std::make_pair(cur, actual));
	}

	//In-order keys must be strictly increasing (BST order).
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

	if (this->root->color != black) return false;
	it = info.find(this->root);
	if (it == info.end()) return false;
	if (it->second.size != this->size()) return false;
	if (it->second.black_height != this->black_height()) return false;
	if (it->second.height != this->height()) return false;
	return true;
}

void Ctree_rb::clear()
{
	std::vector<Node *> stack;
	std::vector<Node *> nodes;
	std::set<Node *> seen;
	Node *node;
	size_t i;

	if (this->root != nullptr) stack.push_back(this->root);
	this->root = nullptr;
	//Collect first, then release: shared or cyclic corrupt links are freed
	//exactly once and no node is read after deletion.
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

#ifndef TREE_RB_TEST
#define TREE_RB_TEST 0//1
#endif

#if TREE_RB_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_RB_TEST\n\n";

	return 0;
}
#endif
