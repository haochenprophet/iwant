#include "tree_treap.h"

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_treap {

	// Stored subtree key count; a missing child contributes zero nodes.
	static size_t treap_node_size(const Ctree_treap::Node *node)
	{
		return (node == nullptr) ? 0 : node->size;
	}

	// Recompute the stored subtree key count from both children.
	static void treap_fix_size(Ctree_treap::Node *node)
	{
		node->size = 1 + treap_node_size(node->left) + treap_node_size(node->right);
	}

	// Deep-copy a subtree with an explicit stack. Keys, priorities and shape are
	// preserved, then every size is recomputed bottom-up (reverse pre-order) so
	// the copy is correct even if the source size fields were stale. Source
	// nodes already seen are skipped, so a corrupt shared/cyclic source cannot
	// loop or duplicate nodes forever.
	static Ctree_treap::Node *treap_clone(const Ctree_treap::Node *src)
	{
		std::vector<std::pair<const Ctree_treap::Node *, Ctree_treap::Node *> > stack;
		std::vector<Ctree_treap::Node *> order;
		std::set<const Ctree_treap::Node *> seen;
		Ctree_treap::Node *root;
		Ctree_treap::Node *copy;
		size_t i;

		if (src == nullptr) return nullptr;
		root = new Ctree_treap::Node(src->key, src->priority);
		seen.insert(src);
		stack.push_back(std::make_pair(src, root));
		while (!stack.empty())
		{
			const Ctree_treap::Node *s = stack.back().first;
			Ctree_treap::Node *d = stack.back().second;

			stack.pop_back();
			order.push_back(d);
			if (s->left != nullptr && seen.insert(s->left).second)
			{
				copy = new Ctree_treap::Node(s->left->key, s->left->priority);
				d->left = copy;
				stack.push_back(std::make_pair(s->left, copy));
			}
			if (s->right != nullptr && seen.insert(s->right).second)
			{
				copy = new Ctree_treap::Node(s->right->key, s->right->priority);
				d->right = copy;
				stack.push_back(std::make_pair(s->right, copy));
			}
		}
		// Parents were added to order before their children, so reversing order
		// visits every child before its parent and yields exact subtree sizes.
		for (i = order.size(); i > 0; i--) treap_fix_size(order[i - 1]);
		return root;
	}
}

Ctree_treap::Node::Node(long long key, unsigned long long priority)
{
	this->key = key;
	this->priority = priority;
	this->left = nullptr;
	this->right = nullptr;
	this->size = 1;
}

int Ctree_treap::my_init(void *p)
{
	this->name = "Ctree_treap";
	this->alias = "tree_treap";
	return 0;
}

Ctree_treap::Ctree_treap(unsigned long long seed)
{
	this->root = nullptr;
	this->rng_state = seed;
	this->my_init();
}

//Deep copy: shape, keys and priorities are cloned; the PRNG state is copied
//too, so a clone produces the same future priorities as the source.
Ctree_treap::Ctree_treap(const Ctree_treap &other)
{
	this->root = nullptr;
	this->rng_state = other.rng_state;
	this->my_init();
	this->root = treap_clone(other.root);
}

Ctree_treap &Ctree_treap::operator = (const Ctree_treap &other)
{
	if (this != &other)
	{
		Ctree_treap copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
		this->rng_state = copy.rng_state;
	}
	return *this;
}

Ctree_treap::~Ctree_treap()
{
	this->clear();
}

//Number of nodes on the longest root-to-null path; empty tree = 0, leaf = 1.
//Node keeps no height field, so this is computed iteratively in O(n).
int Ctree_treap::height() const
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

//Reset the PRNG state; the existing tree layout, priorities and sizes are
//left untouched, only future insert() priorities change.
void Ctree_treap::reseed(unsigned long long seed)
{
	this->rng_state = seed;
}

//splitmix64: deterministic 64-bit output with good avalanche and a full period.
unsigned long long Ctree_treap::next_priority()
{
	unsigned long long z = (this->rng_state += 0x9E3779B97F4A7C15ULL);

	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
	return z ^ (z >> 31);
}

//Insert a unique key with a fresh priority. A duplicate returns false before a
//priority is drawn, so the tree and the PRNG state are both left untouched.
bool Ctree_treap::insert(long long key)
{
	Node *node;
	Node *left;
	Node *right;

	if (this->contains(key)) return false;//keys are unique; no state change
	node = new Node(key, this->next_priority());
	//The new node is placed by priority, so a reseeded tree keeps the heap
	//invariant: left and right keep their relative order and internal heaps.
	split(this->root, key, left, right);
	this->root = merge(merge(left, node), right);
	return true;
}

//Erase key by replacing its node with the merge of its two subtrees. Returns
//false when absent; the tree is left untouched in that case.
bool Ctree_treap::erase(long long key)
{
	std::vector<Node **> path;//links from the root down to the target
	Node **link = &this->root;
	Node *cur = this->root;
	Node *sub;
	size_t i;

	while (cur != nullptr && cur->key != key)
	{
		path.push_back(link);
		link = (key < cur->key) ? &cur->left : &cur->right;
		cur = *link;
	}
	if (cur == nullptr) return false;//key is absent
	sub = merge(cur->left, cur->right);
	*link = sub;
	delete cur;
	//merge() rebuilt the sizes inside sub; every ancestor above the link lost
	//exactly one node, so refresh them from the deepest one up to the root.
	for (i = path.size(); i > 0; i--) treap_fix_size(*path[i - 1]);
	return true;
}

bool Ctree_treap::contains(long long key) const
{
	const Node *cur = this->root;

	while (cur != nullptr)
	{
		if (key == cur->key) return true;
		cur = (key < cur->key) ? cur->left : cur->right;
	}
	return false;
}

bool Ctree_treap::min(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->left != nullptr) cur = cur->left;
	out = cur->key;
	return true;
}

bool Ctree_treap::max(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (cur->right != nullptr) cur = cur->right;
	out = cur->key;
	return true;
}

bool Ctree_treap::floor(long long key, long long &out) const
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

bool Ctree_treap::ceil(long long key, long long &out) const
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

bool Ctree_treap::predecessor(long long key, long long &out) const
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

bool Ctree_treap::successor(long long key, long long &out) const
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

//0-based order statistic using the stored subtree sizes.
bool Ctree_treap::kth(size_t k, long long &out) const
{
	const Node *cur = this->root;
	size_t left_size;

	if (k >= this->size()) return false;//out of range, leave out untouched
	while (cur != nullptr)
	{
		left_size = treap_node_size(cur->left);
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

//Number of keys strictly less than key.
size_t Ctree_treap::rank(long long key) const
{
	const Node *cur = this->root;
	size_t count = 0;

	while (cur != nullptr)
	{
		if (key <= cur->key) cur = cur->left;
		else
		{
			count += treap_node_size(cur->left) + 1;
			cur = cur->right;
		}
	}
	return count;
}

//out.clear() then fill in ascending key order using an explicit stack.
void Ctree_treap::inorder(std::vector<long long> &out) const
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
void Ctree_treap::level_order(std::vector<long long> &out) const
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

//Iterative structural check: strict BST order, min-heap order on every parent
//edge, every stored subtree size, cycles/shared nodes, and the total key count
//against the root. Never recurses, so a deep or cyclic corrupt structure is
//rejected without overflowing the call stack. Empty keys mean root == nullptr.
bool Ctree_treap::validate() const
{
	struct Frame
	{
		const Node *node;
		unsigned long long parent_priority;
		bool has_parent;
		bool exit;
	};

	std::set<const Node *> seen;
	std::map<const Node *, size_t> sizes;
	std::map<const Node *, size_t>::const_iterator it;
	std::vector<Frame> stack;
	std::vector<const Node *> in_stack;
	Frame frame;
	Frame child;
	const Node *cur;
	const Node *prev = nullptr;
	size_t left_size;
	size_t right_size;
	size_t actual_size;
	size_t node_count = 0;

	if (this->root == nullptr) return true;
	frame.node = this->root;
	frame.parent_priority = 0;
	frame.has_parent = false;
	frame.exit = false;
	stack.push_back(frame);
	//Post-order walk: reject cycles/shared nodes on entry, check heap order
	//while descending, then compute the true subtree size on exit.
	while (!stack.empty())
	{
		frame = stack.back();
		stack.pop_back();
		cur = frame.node;
		if (!frame.exit)
		{
			if (!seen.insert(cur).second) return false;//cycle or shared node
			if (frame.has_parent && frame.parent_priority > cur->priority) return false;//min-heap violated
			node_count++;
			frame.exit = true;
			stack.push_back(frame);
			if (cur->right != nullptr)
			{
				child.node = cur->right;
				child.parent_priority = cur->priority;
				child.has_parent = true;
				child.exit = false;
				stack.push_back(child);
			}
			if (cur->left != nullptr)
			{
				child.node = cur->left;
				child.parent_priority = cur->priority;
				child.has_parent = true;
				child.exit = false;
				stack.push_back(child);
			}
			continue;
		}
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
		if (cur->size != actual_size) return false;//stored subtree size is wrong
		sizes.insert(std::make_pair(cur, actual_size));
	}

	//In-order keys must be strictly increasing; safe now that the structure is
	//known to be a tree without cycles or shared nodes.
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
		if (prev != nullptr && cur->key <= prev->key) return false;//BST order violated
		prev = cur;
		cur = cur->right;
	}

	//The root must be the single entry point and agree with the total count.
	if (this->root->size != node_count) return false;
	if (this->size() != node_count) return false;
	it = sizes.find(this->root);
	if (it == sizes.end() || it->second != node_count) return false;
	return true;
}

void Ctree_treap::clear()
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

//Split by key: left gets keys < key and right gets keys >= key. Only pointers
//and sizes change; no node is allocated or released, and the caller owns both
//resulting subtrees.
void Ctree_treap::split(Node *root, long long key, Node *&left, Node *&right)
{
	Node *a;
	Node *b;

	if (root == nullptr)
	{
		left = nullptr;
		right = nullptr;
		return;
	}
	if (root->key < key)
	{
		//root stays on the left side; only its right subtree straddles key.
		split(root->right, key, a, b);
		root->right = a;
		treap_fix_size(root);
		left = root;
		right = b;
	}
	else
	{
		//root stays on the right side; only its left subtree may be < key.
		split(root->left, key, a, b);
		root->left = b;
		treap_fix_size(root);
		left = a;
		right = root;
	}
}

//Join two treaps whose key ranges are ordered (all left keys < all right keys).
//The root with the smaller priority wins; equal priorities keep the left root
//(the heap order is non-strict, so either root is valid). Empty inputs return
//the other side. Only pointers and sizes change.
Ctree_treap::Node *Ctree_treap::merge(Node *left, Node *right)
{
	if (left == nullptr) return right;
	if (right == nullptr) return left;
	if (left->priority <= right->priority)
	{
		left->right = merge(left->right, right);
		treap_fix_size(left);
		return left;
	}
	right->left = merge(left, right->left);
	treap_fix_size(right);
	return right;
}

#ifndef TREE_TREAP_TEST
#define TREE_TREAP_TEST 0//1
#endif

#if TREE_TREAP_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_TREAP_TEST\n\n";

	return 0;
}
#endif
