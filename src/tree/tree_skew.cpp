#include "tree_skew.h"

#include <map>
#include <set>
#include <utility>
#include <vector>

Ctree_skew::Node::Node(long long k)
{
	this->key = k;
	this->size = 1;
	this->left = nullptr;
	this->right = nullptr;
}

int Ctree_skew::my_init(void *p)
{
	this->name = "Ctree_skew";
	this->alias = "tree_skew";
	return 0;
}

Ctree_skew::Ctree_skew()
{
	this->root = nullptr;
	this->element_count = 0;
	this->my_init();
}

Ctree_skew::Ctree_skew(const Ctree_skew &other)
{
	this->root = nullptr;
	this->element_count = 0;
	this->my_init();
	this->copy_from(other);
}

Ctree_skew &Ctree_skew::operator = (const Ctree_skew &other)
{
	if (this != &other)
	{
		this->copy_from(other);
	}
	return *this;
}

Ctree_skew::~Ctree_skew()
{
	this->clear();
}

//Iterative merge following the right spine of the two heaps, then rebuilding
//the merge path bottom-up.  It is equivalent to the recursive skew-heap merge
//  if (b->key < a->key) swap(a, b);
//  a->right = merge_nodes(a->right, b);
//  swap(a->left, a->right);
//  fix size; return a;
//except that every selected node is kept on an explicit stack, so a degenerate
//O(n) right spine cannot overflow the call stack.  Ties keep a.  Both inputs
//must be valid heaps; on return every node on the merge path has swapped its
//two children and has a fresh subtree size.
Ctree_skew::Node *Ctree_skew::merge_nodes(Node *a, Node *b)
{
	std::vector<Node *> stack;
	Node *tail;
	Node *node;
	size_t left_size;
	size_t right_size;

	if (a == nullptr) return b;
	if (b == nullptr) return a;
	while (a != nullptr && b != nullptr)
	{
		if (b->key < a->key) std::swap(a, b);//ties select a
		stack.push_back(a);
		a = a->right;
	}
	tail = (a != nullptr) ? a : b;//the recursive call's base result
	while (!stack.empty())
	{
		node = stack.back();
		stack.pop_back();
		node->right = tail;
		std::swap(node->left, node->right);//unconditional swap on the path
		left_size = (node->left != nullptr) ? node->left->size : 0;
		right_size = (node->right != nullptr) ? node->right->size : 0;
		node->size = 1 + left_size + right_size;
		tail = node;
	}
	return tail;
}

bool Ctree_skew::push(long long value)
{
	Node *node;
	Node *merged;

	node = new Node(value);
	merged = merge_nodes(this->root, node);
	this->root = merged;
	this->element_count++;
	return true;
}

bool Ctree_skew::top(long long &out) const
{
	if (this->root == nullptr) return false;//out unchanged
	out = this->root->key;
	return true;
}

//Remove the minimum: meld the two children, release the old root.  Both
//children are valid heaps, so one merge_nodes call restores the invariant.
bool Ctree_skew::pop(long long &out)
{
	Node *old;
	Node *merged;

	if (this->root == nullptr) return false;//out unchanged
	old = this->root;
	out = old->key;
	merged = merge_nodes(old->left, old->right);
	delete old;
	this->root = merged;
	this->element_count--;
	return true;
}

//Destructive meld: ownership of every node of other moves to this heap; other
//is left empty and shares nothing, so both destructors stay safe.  Self-merge
//is a no-op rather than a duplicated or corrupted heap.
bool Ctree_skew::merge(Ctree_skew &other)
{
	if (this == &other) return true;
	if (other.root == nullptr) return true;
	this->root = merge_nodes(this->root, other.root);
	this->element_count += other.element_count;
	other.root = nullptr;
	other.element_count = 0;
	return true;
}

//Iterative release with an explicit stack.  Nodes are collected before any
//delete, so corrupt shared or cyclic links are freed exactly once (and never
//read after deletion); a valid heap is simply emptied.
void Ctree_skew::clear()
{
	std::vector<Node *> stack;
	std::vector<Node *> nodes;
	std::set<Node *> seen;
	Node *node;
	size_t i;

	if (this->root != nullptr) stack.push_back(this->root);
	this->root = nullptr;
	this->element_count = 0;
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

//Preorder keys with an explicit stack (left child before right child).  A
//valid heap yields exactly size() entries.
std::vector<long long> Ctree_skew::to_vector() const
{
	std::vector<long long> out;
	std::vector<const Node *> stack;
	const Node *node;

	if (this->root != nullptr) stack.push_back(this->root);
	while (!stack.empty())
	{
		node = stack.back();
		stack.pop_back();
		out.push_back(node->key);
		if (node->right != nullptr) stack.push_back(node->right);
		if (node->left != nullptr) stack.push_back(node->left);
	}
	return out;
}

//Iterative structural check: min-heap order on every parent edge, no cycles or
//shared nodes, every stored subtree size, and the reachable node count against
//count and root->size.  Never recurses, so a deep or cyclic corrupt heap is
//rejected without overflowing the call stack.  An empty heap is valid only
//when count is zero.
bool Ctree_skew::validate() const
{
	struct Frame
	{
		const Node *node;
		long long parent_key;
		bool has_parent;
		bool exit;
	};

	std::set<const Node *> seen;
	std::map<const Node *, size_t> sizes;
	std::map<const Node *, size_t>::const_iterator it;
	std::vector<Frame> stack;
	Frame frame;
	Frame child;
	const Node *cur;
	size_t left_size;
	size_t right_size;
	size_t actual_size;
	size_t node_count = 0;

	if (this->root == nullptr) return this->element_count == 0;
	frame.node = this->root;
	frame.parent_key = 0;
	frame.has_parent = false;
	frame.exit = false;
	stack.push_back(frame);
	//Post-order walk: reject cycles/shared nodes on entry, check heap order
	//while descending, then recompute the true subtree size on exit.
	while (!stack.empty())
	{
		frame = stack.back();
		stack.pop_back();
		cur = frame.node;
		if (!frame.exit)
		{
			if (!seen.insert(cur).second) return false;//cycle or shared node
			if (frame.has_parent && frame.parent_key > cur->key) return false;//min-heap violated
			node_count++;
			frame.exit = true;
			stack.push_back(frame);
			if (cur->right != nullptr)
			{
				child.node = cur->right;
				child.parent_key = cur->key;
				child.has_parent = true;
				child.exit = false;
				stack.push_back(child);
			}
			if (cur->left != nullptr)
			{
				child.node = cur->left;
				child.parent_key = cur->key;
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
	if (this->element_count != node_count) return false;//count must match reachable nodes
	if (this->root->size != node_count) return false;//root size must match the total
	return true;
}

//Deep copy with an explicit stack: clone keys and shape, then recompute every
//size bottom-up (reverse pre-order, children before parents).  Source nodes
//already seen are skipped, so a corrupt shared/cyclic source cannot loop
//forever and the clone is always a proper independent tree.  Destination nodes
//are released before the clone is built; a null source leaves it empty.
void Ctree_skew::copy_from(const Ctree_skew &other)
{
	std::vector<std::pair<const Node *, Node *> > stack;
	std::vector<Node *> order;
	std::set<const Node *> seen;
	const Node *src;
	Node *dst;
	Node *copy;
	Node *new_root;
	Node *node;
	size_t i;

	if (this == &other) return;
	this->clear();
	if (other.root == nullptr) return;
	new_root = new Node(other.root->key);
	seen.insert(other.root);
	stack.push_back(std::make_pair(other.root, new_root));
	while (!stack.empty())
	{
		src = stack.back().first;
		dst = stack.back().second;
		stack.pop_back();
		order.push_back(dst);
		if (src->left != nullptr && seen.insert(src->left).second)
		{
			copy = new Node(src->left->key);
			dst->left = copy;
			stack.push_back(std::make_pair(src->left, copy));
		}
		if (src->right != nullptr && seen.insert(src->right).second)
		{
			copy = new Node(src->right->key);
			dst->right = copy;
			stack.push_back(std::make_pair(src->right, copy));
		}
	}
	//Parents were added to order before their children, so reversing order
	//visits every child before its parent and yields exact subtree sizes.
	for (i = order.size(); i > 0; i--)
	{
		node = order[i - 1];
		node->size = 1 + (node->left != nullptr ? node->left->size : 0) +
			(node->right != nullptr ? node->right->size : 0);
	}
	this->root = new_root;
	this->element_count = new_root->size;
}

#ifndef TREE_SKEW_TEST
#define TREE_SKEW_TEST 0//1
#endif

#if TREE_SKEW_TEST
#include <iostream>
int main()
{
	Ctree_skew heap;
	long long out = 0;

	std::cout << "TREE_SKEW_TEST\n";
	heap.push(5);
	heap.push(1);
	heap.push(3);
	while (heap.pop(out))
	{
		std::cout << out << " ";
	}
	std::cout << "valid=" << heap.validate() << std::endl;
	return 0;
}
#endif
