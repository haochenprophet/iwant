#include "tree_splay.h"

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_splay {

	// Stored subtree key count; a missing child contributes zero nodes.
	static size_t splay_node_size(const Ctree_splay::Node *node)
	{
		return (node == nullptr) ? 0 : node->size;
	}

	// Recompute the stored subtree key count from both children.
	static void splay_fix_size(Ctree_splay::Node *node)
	{
		node->size = 1 + splay_node_size(node->left) + splay_node_size(node->right);
	}
}

Ctree_splay::Node::Node(long long key)
{
	this->key = key;
	this->left = nullptr;
	this->right = nullptr;
	this->parent = nullptr;
	this->size = 1;
}

int Ctree_splay::my_init(void *p)
{
	this->name = "Ctree_splay";
	this->alias = "tree_splay";
	return 0;
}

Ctree_splay::Ctree_splay()
{
	this->root = nullptr;
	this->my_init();
}

//Deep copy: keys and the exact shape are cloned, parent links and every
//subtree size are rebuilt for the copy. The source is only read.
Ctree_splay::Ctree_splay(const Ctree_splay &other)
{
	this->root = nullptr;
	this->my_init();
	this->clone_from(other);
}

Ctree_splay &Ctree_splay::operator = (const Ctree_splay &other)
{
	if (this != &other)
	{
		Ctree_splay copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
	}
	return *this;
}

Ctree_splay::~Ctree_splay()
{
	this->clear();
}

//Number of nodes on the longest root-to-null path; empty tree = 0, leaf = 1.
//Node keeps no height field, so this is computed iteratively in O(n); the
//explicit stack keeps a deep (sorted-insert) tree off the call stack.
int Ctree_splay::height() const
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

//Keys are unique. A duplicate is splayed to the root and returns false without
//changing the key set or size (the shape may change, as for any splay access).
//A new key is attached at the end of the BST search path, the path sizes are
//raised by one, then the new node is splayed to the root.
bool Ctree_splay::insert(long long key)
{
	Node *last = nullptr;
	Node *found = this->find_node(key, &last);
	Node *node;
	Node *cur;

	if (found != nullptr)
	{
		this->splay(found);
		return false;
	}
	node = new Node(key);
	if (last == nullptr)
	{
		this->root = node;
		return true;
	}
	node->parent = last;
	if (key < last->key) last->left = node;
	else last->right = node;
	for (cur = last; cur != nullptr; cur = cur->parent) cur->size++;
	this->splay(node);
	return true;
}

//Splay the target to the root, unlink it, and join its two subtrees. With both
//children, the left subtree becomes the tree and its maximum is splayed to the
//root, then the right subtree is attached to that maximum. An absent key is
//not removed; the last searched node (if any) is splayed, as in a normal
//splay-tree lookup.
bool Ctree_splay::erase(long long key)
{
	Node *last = nullptr;
	Node *target = this->find_node(key, &last);
	Node *old;
	Node *left;
	Node *right;
	Node *join;

	if (target == nullptr)
	{
		if (last != nullptr) this->splay(last);
		return false;
	}
	this->splay(target);//target becomes the root
	old = target;
	left = old->left;
	right = old->right;
	if (left == nullptr)
	{
		this->root = right;
		if (right != nullptr) right->parent = nullptr;
	}
	else if (right == nullptr)
	{
		this->root = left;
		left->parent = nullptr;
	}
	else
	{
		this->root = left;
		left->parent = nullptr;
		join = left;
		while (join->right != nullptr) join = join->right;
		this->splay(join);//maximum of the left subtree becomes the root
		join->right = right;
		right->parent = join;
		splay_fix_size(join);
	}
	delete old;
	return true;
}

//Splay the found node to the root. An absent key splays the last node visited
//on the search path (if the tree is non-empty) and leaves the key set alone.
bool Ctree_splay::contains(long long key)
{
	Node *last = nullptr;
	Node *found = this->find_node(key, &last);

	if (found != nullptr)
	{
		this->splay(found);
		return true;
	}
	if (last != nullptr) this->splay(last);
	return false;
}

//Leftmost key; splays it to the root. Empty tree leaves out untouched.
bool Ctree_splay::min(long long &out)
{
	Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->left != nullptr) cur = cur->left;
	out = cur->key;
	this->splay(cur);
	return true;
}

//Rightmost key; splays it to the root. Empty tree leaves out untouched.
bool Ctree_splay::max(long long &out)
{
	Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->right != nullptr) cur = cur->right;
	out = cur->key;
	this->splay(cur);
	return true;
}

//Largest key <= key; splays that node to the root. On failure out is untouched
//and the last searched node (if any) is splayed.
bool Ctree_splay::floor(long long key, long long &out)
{
	Node *cur = this->root;
	Node *best = nullptr;
	Node *last = nullptr;

	while (cur != nullptr)
	{
		last = cur;
		if (cur->key == key)
		{
			best = cur;
			break;
		}
		if (cur->key < key)
		{
			best = cur;
			cur = cur->right;
		}
		else cur = cur->left;
	}
	if (best == nullptr)
	{
		if (last != nullptr) this->splay(last);
		return false;
	}
	out = best->key;
	this->splay(best);
	return true;
}

//Smallest key >= key; splays that node to the root. On failure out is untouched
//and the last searched node (if any) is splayed.
bool Ctree_splay::ceil(long long key, long long &out)
{
	Node *cur = this->root;
	Node *best = nullptr;
	Node *last = nullptr;

	while (cur != nullptr)
	{
		last = cur;
		if (cur->key == key)
		{
			best = cur;
			break;
		}
		if (cur->key > key)
		{
			best = cur;
			cur = cur->left;
		}
		else cur = cur->right;
	}
	if (best == nullptr)
	{
		if (last != nullptr) this->splay(last);
		return false;
	}
	out = best->key;
	this->splay(best);
	return true;
}

//Largest key strictly less than key; splays that node to the root. On failure
//out is untouched and the last searched node (if any) is splayed.
bool Ctree_splay::predecessor(long long key, long long &out)
{
	Node *cur = this->root;
	Node *best = nullptr;
	Node *last = nullptr;

	while (cur != nullptr)
	{
		last = cur;
		if (cur->key < key)
		{
			best = cur;
			cur = cur->right;
		}
		else cur = cur->left;
	}
	if (best == nullptr)
	{
		if (last != nullptr) this->splay(last);
		return false;
	}
	out = best->key;
	this->splay(best);
	return true;
}

//Smallest key strictly greater than key; splays that node to the root. On
//failure out is untouched and the last searched node (if any) is splayed.
bool Ctree_splay::successor(long long key, long long &out)
{
	Node *cur = this->root;
	Node *best = nullptr;
	Node *last = nullptr;

	while (cur != nullptr)
	{
		last = cur;
		if (cur->key > key)
		{
			best = cur;
			cur = cur->left;
		}
		else cur = cur->right;
	}
	if (best == nullptr)
	{
		if (last != nullptr) this->splay(last);
		return false;
	}
	out = best->key;
	this->splay(best);
	return true;
}

//0-based order statistic using the stored subtree sizes; the selected node is
//splayed to the root. Out-of-range leaves out untouched and does not restructure.
bool Ctree_splay::kth(size_t k, long long &out)
{
	Node *cur = this->root;
	size_t left_size;

	if (k >= this->size()) return false;
	while (cur != nullptr)
	{
		left_size = splay_node_size(cur->left);
		if (k < left_size) cur = cur->left;
		else if (k == left_size)
		{
			out = cur->key;
			this->splay(cur);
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

//Number of keys strictly less than key. The count is accumulated with subtree
//sizes during the search; afterwards the exact (or last visited) node is
//splayed, so the result is unchanged by the restructuring.
size_t Ctree_splay::rank(long long key)
{
	Node *cur = this->root;
	Node *last = nullptr;
	size_t count = 0;

	while (cur != nullptr)
	{
		last = cur;
		if (key < cur->key) cur = cur->left;
		else if (key > cur->key)
		{
			count += splay_node_size(cur->left) + 1;
			cur = cur->right;
		}
		else
		{
			count += splay_node_size(cur->left);//exact hit: left subtree is all < key
			break;
		}
	}
	if (last != nullptr) this->splay(last);
	return count;
}

//out.clear() then fill in ascending key order using an explicit stack.
void Ctree_splay::inorder(std::vector<long long> &out) const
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

//out.clear() then fill level by level, left child before right child.
void Ctree_splay::level_order(std::vector<long long> &out) const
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

//Iterative structural check: strict BST order, parent links (root has no
//parent, every child points back to its parent), no cycles or shared nodes,
//every stored subtree size against the true size computed from the children,
//and the total key count against the root and size(). Never recurses, so a
//deep or cyclic corrupt structure is rejected without overflowing the stack.
bool Ctree_splay::validate() const
{
	std::set<const Node *> seen;
	std::map<const Node *, size_t> sizes;
	std::vector<std::pair<const Node *, bool> > stack;
	std::vector<const Node *> in_stack;
	std::map<const Node *, size_t>::const_iterator it;
	const Node *cur;
	const Node *prev = nullptr;
	size_t left_size;
	size_t right_size;
	size_t actual_size;
	size_t node_count = 0;

	if (this->root == nullptr) return true;
	if (this->root->parent != nullptr) return false;//root must not have a parent

	//Post-order walk: reject cycles/shared nodes when first entered, check
	//parent links while descending, then compute the true subtree size on exit.
	stack.push_back(std::make_pair(this->root, false));
	while (!stack.empty())
	{
		cur = stack.back().first;
		if (!stack.back().second)
		{
			stack.pop_back();
			if (!seen.insert(cur).second) return false;//cycle or shared node
			node_count++;
			if (cur->left != nullptr && cur->left->parent != cur) return false;
			if (cur->right != nullptr && cur->right->parent != cur) return false;
			stack.push_back(std::make_pair(cur, true));
			if (cur->right != nullptr) stack.push_back(std::make_pair(cur->right, false));
			if (cur->left != nullptr) stack.push_back(std::make_pair(cur->left, false));
			continue;
		}
		stack.pop_back();
		left_size = 0;
		right_size = 0;
		if (cur->left != nullptr)
		{
			it = sizes.find(cur->left);
			if (it == sizes.end()) return false;
			left_size = it->second;
		}
		if (cur->right != nullptr)
		{
			it = sizes.find(cur->right);
			if (it == sizes.end()) return false;
			right_size = it->second;
		}
		actual_size = left_size + right_size + 1;
		if (cur->size != actual_size) return false;//stored subtree size is stale
		sizes.insert(std::make_pair(cur, actual_size));
	}

	//In-order keys must be strictly increasing (strict BST order).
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

	//The root is the single entry point and must agree with the total count.
	if (this->root->size != node_count) return false;
	if (this->size() != node_count) return false;
	it = sizes.find(this->root);
	if (it == sizes.end() || it->second != node_count) return false;
	return true;
}

void Ctree_splay::clear()
{
	std::vector<Node *> stack;
	std::vector<Node *> nodes;
	std::set<Node *> seen;
	Node *node;
	size_t i;

	if (this->root == nullptr) return;
	stack.push_back(this->root);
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

//Deep-copy the other tree into this (assumed empty) one: exact shape and keys,
//correct parent links, and sizes recomputed bottom-up so the copy is valid even
//if the source size fields were stale. Source nodes already seen are skipped so
//a corrupt shared/cyclic source cannot loop or duplicate nodes forever.
void Ctree_splay::clone_from(const Ctree_splay &other)
{
	std::vector<std::pair<const Node *, Node *> > stack;
	std::vector<Node *> order;
	std::set<const Node *> seen;
	const Node *src;
	Node *dst;
	Node *copy;
	size_t i;

	this->root = nullptr;
	if (other.root == nullptr) return;
	this->root = new Node(other.root->key);
	seen.insert(other.root);
	stack.push_back(std::make_pair(other.root, this->root));
	while (!stack.empty())
	{
		src = stack.back().first;
		dst = stack.back().second;
		stack.pop_back();
		order.push_back(dst);
		if (src->left != nullptr && seen.insert(src->left).second)
		{
			copy = new Node(src->left->key);
			copy->parent = dst;
			dst->left = copy;
			stack.push_back(std::make_pair(src->left, copy));
		}
		if (src->right != nullptr && seen.insert(src->right).second)
		{
			copy = new Node(src->right->key);
			copy->parent = dst;
			dst->right = copy;
			stack.push_back(std::make_pair(src->right, copy));
		}
	}
	//Parents are pushed to order before their children, so reversing order
	//visits every child before its parent and yields exact subtree sizes.
	for (i = order.size(); i > 0; i--) splay_fix_size(order[i - 1]);
}

//Iterative BST search; no restructuring. *last receives the last node visited
//(the hit or the terminal node), and stays nullptr for an empty tree. A null
//last pointer is accepted.
Ctree_splay::Node *Ctree_splay::find_node(long long key, Node **last)
{
	Node *cur = this->root;
	Node *prev = nullptr;

	while (cur != nullptr)
	{
		prev = cur;
		if (key == cur->key) break;
		cur = (key < cur->key) ? cur->left : cur->right;
	}
	if (last != nullptr) *last = prev;
	return cur;
}

//Rotate x one level up over its parent (zig). x must have a parent. Only x and
//its old parent change subtrees; the parent first gets its new child sizes and
//x then takes the combined size. g's subtree keeps the same nodes, so g's size
//stays valid.
void Ctree_splay::rotate(Node *x)
{
	Node *y = x->parent;
	Node *g;
	Node *middle;

	if (y == nullptr) return;//defensive: nothing to rotate over
	g = y->parent;
	if (x == y->left)
	{
		middle = x->right;
		x->right = y;
		y->left = middle;
	}
	else
	{
		middle = x->left;
		x->left = y;
		y->right = middle;
	}
	if (middle != nullptr) middle->parent = y;
	y->parent = x;
	x->parent = g;
	if (g == nullptr) this->root = x;
	else if (g->left == y) g->left = x;
	else g->right = x;
	splay_fix_size(y);
	splay_fix_size(x);
}

//Iterative splay: zig, zig-zig (rotate parent then x) and zig-zag (rotate x
//twice) until x is the root. Sizes are kept current by every rotation.
void Ctree_splay::splay(Node *x)
{
	Node *p;
	Node *g;

	if (x == nullptr) return;
	while (x->parent != nullptr)
	{
		p = x->parent;
		g = p->parent;
		if (g == nullptr)
		{
			this->rotate(x);//zig
		}
		else if ((x == p->left) == (p == g->left))
		{
			this->rotate(p);//zig-zig: raise the parent first
			this->rotate(x);
		}
		else
		{
			this->rotate(x);//zig-zag: x rises two levels
			this->rotate(x);
		}
	}
	this->root = x;
	x->parent = nullptr;
}

#ifndef TREE_SPLAY_TEST
#define TREE_SPLAY_TEST 0//1
#endif

#if TREE_SPLAY_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_SPLAY_TEST\n\n";

	return 0;
}
#endif
