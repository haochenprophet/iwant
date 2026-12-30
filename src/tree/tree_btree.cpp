#include "tree_btree.h"

#include <climits>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_btree {

	// Signed iterator offset for size_t indices (avoids sign-conversion warnings
	// without changing the 64-bit size_t surface; O17).
	static std::ptrdiff_t btree_off(size_t value)
	{
		return (std::ptrdiff_t)value;
	}

	// First index whose key is >= key (keys.size() when all keys are smaller).
	static size_t btree_lower_bound(const std::vector<long long> &keys, long long key)
	{
		size_t lo = 0;
		size_t hi = keys.size();

		while (lo < hi)
		{
			size_t mid = lo + (hi - lo) / 2;

			if (keys[mid] < key) lo = mid + 1;
			else hi = mid;
		}
		return lo;
	}

	// First index whose key is > key (keys.size() when all keys are <= key).
	static size_t btree_upper_bound(const std::vector<long long> &keys, long long key)
	{
		size_t lo = 0;
		size_t hi = keys.size();

		while (lo < hi)
		{
			size_t mid = lo + (hi - lo) / 2;

			if (keys[mid] <= key) lo = mid + 1;
			else hi = mid;
		}
		return lo;
	}

	// Recompute the stored subtree key count of node from its keys and children.
	static void btree_fix_size(Ctree_btree::Node *node)
	{
		size_t total = node->keys.size();
		size_t i;

		for (i = 0; i < node->children.size(); i++)
		{
			if (node->children[i] != nullptr) total += node->children[i]->size;
		}
		node->size = total;
	}

	// Split the full child parent->children[index]: its median key moves up into
	// parent and the remaining keys are divided between the old node and a new
	// right sibling. The parent's subtree key count does not change.
	static void btree_split_child(Ctree_btree::Node *parent, size_t index, int degree)
	{
		Ctree_btree::Node *full = parent->children[index];
		Ctree_btree::Node *right = new Ctree_btree::Node(full->leaf);
		long long median = full->keys[(size_t)degree - 1];

		right->keys.assign(full->keys.begin() + btree_off((size_t)degree), full->keys.end());
		full->keys.resize((size_t)degree - 1);
		if (!full->leaf)
		{
			right->children.assign(full->children.begin() + btree_off((size_t)degree), full->children.end());
			full->children.resize((size_t)degree);
		}
		btree_fix_size(full);
		btree_fix_size(right);
		parent->keys.insert(parent->keys.begin() + btree_off(index), median);
		parent->children.insert(parent->children.begin() + btree_off(index + 1), right);
	}

	// Insert key into the non-full subtree rooted at node, splitting full
	// children on the way down. Duplicate keys are rejected by insert() first.
	static void btree_insert_nonfull(Ctree_btree::Node *node, long long key, int degree)
	{
		size_t i = btree_lower_bound(node->keys, key);
		size_t max_key_count = (size_t)(2 * degree - 1);

		if (node->leaf)
		{
			node->keys.insert(node->keys.begin() + btree_off(i), key);
			node->size++;
			return;
		}
		if (i >= node->children.size() || node->children[i] == nullptr) return;//defensive: corrupt node
		if (node->children[i]->keys.size() == max_key_count)
		{
			btree_split_child(node, i, degree);
			if (key > node->keys[i]) i++;
		}
		btree_insert_nonfull(node->children[i], key, degree);
		node->size++;
	}

	// Merge parent->keys[index], parent->children[index] and
	// parent->children[index + 1] into a single node (the left one). The parent
	// subtree key count does not change; only the parent's key/child counts do.
	static void btree_merge_children(Ctree_btree::Node *parent, size_t index)
	{
		Ctree_btree::Node *left = parent->children[index];
		Ctree_btree::Node *right = parent->children[index + 1];

		left->keys.push_back(parent->keys[index]);
		left->keys.insert(left->keys.end(), right->keys.begin(), right->keys.end());
		if (!left->leaf)
		{
			left->children.insert(left->children.end(), right->children.begin(), right->children.end());
		}
		btree_fix_size(left);
		parent->keys.erase(parent->keys.begin() + btree_off(index));
		parent->children.erase(parent->children.begin() + btree_off(index + 1));
		delete right;
	}

	// Move the parent key between child index-1 and index down into child index,
	// and move the last key (and last child) of the previous sibling up.
	static void btree_borrow_from_prev(Ctree_btree::Node *parent, size_t index)
	{
		Ctree_btree::Node *child = parent->children[index];
		Ctree_btree::Node *prev = parent->children[index - 1];
		size_t moved = 0;

		if (!prev->leaf && !prev->children.empty()) moved = prev->children.back()->size;
		child->keys.insert(child->keys.begin(), parent->keys[index - 1]);
		parent->keys[index - 1] = prev->keys.back();
		prev->keys.pop_back();
		if (!child->leaf && !prev->children.empty())
		{
			child->children.insert(child->children.begin(), prev->children.back());
			prev->children.pop_back();
		}
		child->size += 1 + moved;
		prev->size -= 1 + moved;
	}

	// Move the parent key between child index and index+1 down into child index,
	// and move the first key (and first child) of the next sibling up.
	static void btree_borrow_from_next(Ctree_btree::Node *parent, size_t index)
	{
		Ctree_btree::Node *child = parent->children[index];
		Ctree_btree::Node *next = parent->children[index + 1];
		size_t moved = 0;

		if (!next->leaf && !next->children.empty()) moved = next->children.front()->size;
		child->keys.push_back(parent->keys[index]);
		parent->keys[index] = next->keys.front();
		next->keys.erase(next->keys.begin());
		if (!child->leaf && !next->children.empty())
		{
			child->children.push_back(next->children.front());
			next->children.erase(next->children.begin());
		}
		child->size += 1 + moved;
		next->size -= 1 + moved;
	}

	static void btree_erase_rec(Ctree_btree::Node *node, long long key, int degree);

	// Delete the key at node->keys[index], an internal node slot: replace it
	// with the predecessor, replace it with the successor, or merge both
	// children around it and delete the key from the merged child.
	static void btree_erase_internal(Ctree_btree::Node *node, size_t index, int degree)
	{
		long long key = node->keys[index];
		Ctree_btree::Node *left = node->children[index];
		Ctree_btree::Node *right = node->children[index + 1];
		Ctree_btree::Node *cur;
		long long replacement;

		if (left->keys.size() >= (size_t)degree)
		{
			cur = left;
			while (!cur->leaf) cur = cur->children.back();
			replacement = cur->keys.back();
			node->keys[index] = replacement;
			btree_erase_rec(left, replacement, degree);
			node->size--;
			return;
		}
		if (right->keys.size() >= (size_t)degree)
		{
			cur = right;
			while (!cur->leaf) cur = cur->children.front();
			replacement = cur->keys.front();
			node->keys[index] = replacement;
			btree_erase_rec(right, replacement, degree);
			node->size--;
			return;
		}
		btree_merge_children(node, index);
		btree_erase_rec(left, key, degree);
		node->size--;
	}

	// Delete key from the subtree rooted at node. The key is known to exist
	// (erase() checks contains() first); before descending into a child with
	// only degree-1 keys, borrow from a sibling or merge so that every child we
	// enter has at least degree keys.
	static void btree_erase_rec(Ctree_btree::Node *node, long long key, int degree)
	{
		size_t i = btree_lower_bound(node->keys, key);
		size_t min_key_count = (size_t)(degree - 1);
		Ctree_btree::Node *child;

		if (i < node->keys.size() && node->keys[i] == key)
		{
			if (node->leaf)
			{
				node->keys.erase(node->keys.begin() + btree_off(i));
				node->size--;
			}
			else btree_erase_internal(node, i, degree);
			return;
		}
		if (node->leaf || i >= node->children.size() || node->children[i] == nullptr) return;//defensive: key absent
		child = node->children[i];
		if (child->keys.size() == min_key_count)
		{
			if (i > 0 && node->children[i - 1] != nullptr
				&& node->children[i - 1]->keys.size() >= (size_t)degree)
			{
				btree_borrow_from_prev(node, i);
			}
			else if (i + 1 < node->children.size() && node->children[i + 1] != nullptr
				&& node->children[i + 1]->keys.size() >= (size_t)degree)
			{
				btree_borrow_from_next(node, i);
			}
			else
			{
				if (i > 0)
				{
					btree_merge_children(node, i - 1);
					i--;
				}
				else btree_merge_children(node, i);
			}
		}
		if (node->children[i] == nullptr) return;//defensive: corrupt node
		btree_erase_rec(node->children[i], key, degree);
		node->size--;
	}

	// Deep-copy a subtree with an explicit stack, keeping the stored sizes.
	static Ctree_btree::Node *btree_clone(const Ctree_btree::Node *src)
	{
		std::vector<std::pair<const Ctree_btree::Node *, Ctree_btree::Node *> > stack;
		std::vector<Ctree_btree::Node *> order;
		std::set<const Ctree_btree::Node *> seen;
		Ctree_btree::Node *root;
		Ctree_btree::Node *copy;
		size_t i;

		if (src == nullptr) return nullptr;
		root = new Ctree_btree::Node(src->leaf);
		root->keys = src->keys;
		root->size = src->keys.size();
		seen.insert(src);
		order.push_back(root);
		stack.push_back(std::make_pair(src, root));
		while (!stack.empty())
		{
			const Ctree_btree::Node *s = stack.back().first;
			Ctree_btree::Node *d = stack.back().second;

			stack.pop_back();
			d->children.resize(s->children.size(), nullptr);
			for (i = 0; i < s->children.size(); i++)
			{
				if (s->children[i] == nullptr) continue;
				if (!seen.insert(s->children[i]).second) continue;//corrupt shared/cycle: keep one copy
				copy = new Ctree_btree::Node(s->children[i]->leaf);
				copy->keys = s->children[i]->keys;
				copy->size = s->children[i]->keys.size();
				d->children[i] = copy;
				order.push_back(copy);
				stack.push_back(std::make_pair(s->children[i], copy));
			}
		}
		//Parents precede children in order; rebuild exact subtree key counts.
		for (i = order.size(); i > 0; --i)
		{
			Ctree_btree::Node *n = order[i - 1];

			n->size = n->keys.size();
			for (size_t j = 0; j < n->children.size(); ++j)
			{
				if (n->children[j] != nullptr) n->size += n->children[j]->size;
			}
		}
		return root;
	}
}

Ctree_btree::Node::Node(bool is_leaf)
{
	this->leaf = is_leaf;
	this->size = 0;
}

int Ctree_btree::my_init(void *p)
{
	this->name = "Ctree_btree";
	this->alias = "tree_btree";
	return 0;
}

Ctree_btree::Ctree_btree(int min_degree)
{
	this->root = nullptr;
	if (min_degree < 2) min_degree = 2;
	if (min_degree > INT_MAX / 2) min_degree = INT_MAX / 2;//keep 2*degree-1 / 2*degree in int
	this->degree = min_degree;
	this->my_init();
}

Ctree_btree::Ctree_btree(const Ctree_btree &other)
{
	this->root = nullptr;
	this->degree = other.degree;
	this->my_init();
	this->root = btree_clone(other.root);
}

Ctree_btree &Ctree_btree::operator = (const Ctree_btree &other)
{
	if (this != &other)
	{
		Ctree_btree copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
		this->degree = copy.degree;
	}
	return *this;
}

Ctree_btree::~Ctree_btree()
{
	this->clear();
}

bool Ctree_btree::insert(long long key)
{
	Node *new_root;

	if (this->contains(key)) return false;//keys are unique; leave the tree untouched
	if (this->root == nullptr)
	{
		this->root = new Node(true);
		this->root->keys.push_back(key);
		this->root->size = 1;
		return true;
	}
	if (this->root->keys.size() == (size_t)this->max_keys())
	{
		new_root = new Node(false);
		new_root->children.push_back(this->root);
		new_root->size = this->root->size;
		this->root = new_root;
		btree_split_child(new_root, 0, this->degree);
	}
	btree_insert_nonfull(this->root, key, this->degree);
	return true;
}

bool Ctree_btree::erase(long long key)
{
	Node *old_root;

	if (this->root == nullptr || !this->contains(key)) return false;
	btree_erase_rec(this->root, key, this->degree);
	if (this->root != nullptr && !this->root->leaf && this->root->keys.empty())
	{
		old_root = this->root;
		if (!old_root->children.empty())
		{
			this->root = old_root->children[0];
			old_root->children.clear();
			delete old_root;
		}
		else
		{
			this->root = nullptr;
			delete old_root;
		}
	}
	if (this->root != nullptr && this->root->leaf && this->root->keys.empty())
	{
		delete this->root;
		this->root = nullptr;
	}
	return true;
}

bool Ctree_btree::contains(long long key) const
{
	const Node *cur = this->root;

	while (cur != nullptr)
	{
		size_t i = btree_lower_bound(cur->keys, key);

		if (i < cur->keys.size() && cur->keys[i] == key) return true;
		if (cur->leaf) return false;
		if (i >= cur->children.size() || cur->children[i] == nullptr) return false;
		cur = cur->children[i];
	}
	return false;
}

//Number of levels on the leftmost root-to-leaf path; empty tree = 0, root leaf = 1.
//All leaves of a valid B-tree are at the same depth, so one descent is enough.
int Ctree_btree::height() const
{
	const Node *cur = this->root;
	int levels = 0;

	while (cur != nullptr)
	{
		levels++;
		if (cur->leaf) break;
		if (cur->children.empty() || cur->children[0] == nullptr) break;//defensive: corrupt node
		cur = cur->children[0];
	}
	return levels;
}

bool Ctree_btree::min(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (!cur->leaf)
	{
		if (cur->children.empty() || cur->children[0] == nullptr) return false;
		cur = cur->children[0];
	}
	if (cur->keys.empty()) return false;
	out = cur->keys.front();
	return true;
}

bool Ctree_btree::max(long long &out) const
{
	const Node *cur = this->root;

	if (cur == nullptr) return false;
	while (!cur->leaf)
	{
		if (cur->children.empty() || cur->children.back() == nullptr) return false;
		cur = cur->children.back();
	}
	if (cur->keys.empty()) return false;
	out = cur->keys.back();
	return true;
}

bool Ctree_btree::floor(long long key, long long &out) const
{
	const Node *cur = this->root;
	long long best = 0;
	bool found = false;

	while (cur != nullptr)
	{
		size_t i = btree_lower_bound(cur->keys, key);

		if (i < cur->keys.size() && cur->keys[i] == key)
		{
			out = key;
			return true;
		}
		if (i > 0)
		{
			best = cur->keys[i - 1];
			found = true;
		}
		if (cur->leaf) break;
		if (i >= cur->children.size() || cur->children[i] == nullptr) break;//defensive: corrupt node
		cur = cur->children[i];
	}
	if (!found) return false;
	out = best;
	return true;
}

bool Ctree_btree::ceil(long long key, long long &out) const
{
	const Node *cur = this->root;
	long long best = 0;
	bool found = false;

	while (cur != nullptr)
	{
		size_t i = btree_lower_bound(cur->keys, key);

		if (i < cur->keys.size() && cur->keys[i] == key)
		{
			out = key;
			return true;
		}
		if (i < cur->keys.size())
		{
			best = cur->keys[i];
			found = true;
		}
		if (cur->leaf) break;
		if (i >= cur->children.size() || cur->children[i] == nullptr) break;
		cur = cur->children[i];
	}
	if (!found) return false;
	out = best;
	return true;
}

bool Ctree_btree::predecessor(long long key, long long &out) const
{
	const Node *cur = this->root;
	long long best = 0;
	bool found = false;

	while (cur != nullptr)
	{
		size_t i = btree_lower_bound(cur->keys, key);

		if (i > 0)
		{
			best = cur->keys[i - 1];
			found = true;
		}
		if (cur->leaf) break;
		if (i >= cur->children.size() || cur->children[i] == nullptr) break;//defensive: corrupt node
		cur = cur->children[i];
	}
	if (!found) return false;
	out = best;
	return true;
}

bool Ctree_btree::successor(long long key, long long &out) const
{
	const Node *cur = this->root;
	long long best = 0;
	bool found = false;

	while (cur != nullptr)
	{
		size_t i = btree_upper_bound(cur->keys, key);

		if (i < cur->keys.size())
		{
			best = cur->keys[i];
			found = true;
		}
		if (cur->leaf) break;
		if (i >= cur->children.size() || cur->children[i] == nullptr) break;//defensive: corrupt node
		cur = cur->children[i];
	}
	if (!found) return false;
	out = best;
	return true;
}

//0-based order statistic using the stored subtree key counts.
bool Ctree_btree::kth(size_t k, long long &out) const
{
	const Node *cur = this->root;

	if (k >= this->size()) return false;//out of range, leave out untouched
	while (cur != nullptr)
	{
		size_t i;
		bool descended = false;

		for (i = 0; i < cur->keys.size(); i++)
		{
			size_t child_size = 0;

			if (!cur->leaf && i < cur->children.size() && cur->children[i] != nullptr)
			{
				child_size = cur->children[i]->size;
			}
			if (k < child_size)
			{
				cur = cur->children[i];
				descended = true;
				break;
			}
			k -= child_size;
			if (k == 0)
			{
				out = cur->keys[i];
				return true;
			}
			k--;
		}
		if (descended) continue;
		if (!cur->leaf && cur->children.size() > cur->keys.size())
		{
			const Node *last = cur->children[cur->keys.size()];

			if (last != nullptr && k < last->size)
			{
				cur = last;
				continue;
			}
		}
		return false;
	}
	return false;
}

//Number of keys strictly less than key.
size_t Ctree_btree::rank(long long key) const
{
	const Node *cur = this->root;
	size_t count = 0;

	while (cur != nullptr)
	{
		size_t i = btree_lower_bound(cur->keys, key);
		size_t j;

		count += i;
		if (!cur->leaf)
		{
			for (j = 0; j < i && j < cur->children.size(); j++)
			{
				if (cur->children[j] != nullptr) count += cur->children[j]->size;
			}
		}
		if (i < cur->keys.size() && cur->keys[i] == key)
		{
			if (!cur->leaf && i < cur->children.size() && cur->children[i] != nullptr)
			{
				count += cur->children[i]->size;
			}
			return count;
		}
		if (cur->leaf) return count;
		if (i >= cur->children.size() || cur->children[i] == nullptr) return count;
		cur = cur->children[i];
	}
	return count;
}

//out.clear() then fill in ascending key order using an explicit stack.
void Ctree_btree::inorder(std::vector<long long> &out) const
{
	struct Frame
	{
		const Node *node;
		size_t index;
		bool after_child;
		Frame() : node(nullptr), index(0), after_child(false) {}
	};

	std::vector<Frame> stack;
	Frame frame;
	Frame child_frame;

	out.clear();
	if (this->root == nullptr) return;
	frame.node = this->root;
	frame.index = 0;
	frame.after_child = false;
	stack.push_back(frame);
	while (!stack.empty())
	{
		Frame &f = stack.back();

		if (!f.after_child && !f.node->leaf && f.index < f.node->children.size())
		{
			const Node *child = f.node->children[f.index];

			f.after_child = true;
			if (child != nullptr)
			{
				child_frame.node = child;
				child_frame.index = 0;
				child_frame.after_child = false;
				stack.push_back(child_frame);
			}
			continue;
		}
		if (f.index < f.node->keys.size())
		{
			out.push_back(f.node->keys[f.index]);
			f.index++;
			f.after_child = false;
		}
		else stack.pop_back();
	}
}

//out.clear() then fill level by level; within a node keys stay ascending and
//nodes of the same level appear from left to right.
void Ctree_btree::level_order(std::vector<long long> &out) const
{
	std::vector<const Node *> queue;
	size_t head = 0;
	const Node *cur;
	size_t i;

	out.clear();
	if (this->root == nullptr) return;
	queue.push_back(this->root);
	while (head < queue.size())
	{
		cur = queue[head++];
		for (i = 0; i < cur->keys.size(); i++) out.push_back(cur->keys[i]);
		for (i = 0; i < cur->children.size(); i++)
		{
			if (cur->children[i] != nullptr) queue.push_back(cur->children[i]);
		}
	}
}

//out.clear() then fill the inclusive [low, high] interval in ascending order
//using an explicit event stack that prunes subtrees outside the range.
void Ctree_btree::range(long long low, long long high, std::vector<long long> &out) const
{
	struct RangeItem
	{
		bool is_key;
		long long key;
		const Node *node;
	};

	std::vector<RangeItem> stack;
	RangeItem item;
	RangeItem pending;
	const Node *node;
	size_t begin;
	size_t end;
	size_t j;

	out.clear();
	if (this->root == nullptr || low > high) return;
	item.is_key = false;
	item.key = 0;
	item.node = this->root;
	stack.push_back(item);
	while (!stack.empty())
	{
		item = stack.back();
		stack.pop_back();
		if (item.is_key)
		{
			out.push_back(item.key);
			continue;
		}
		node = item.node;
		if (node == nullptr) continue;
		begin = btree_lower_bound(node->keys, low);
		end = btree_upper_bound(node->keys, high);
		if (begin > end) continue;//defensive: impossible when low <= high
		//Push in reverse output order so that popping yields:
		//child[begin], key[begin], child[begin+1], ..., key[end-1], child[end].
		if (!node->leaf && end < node->children.size() && node->children[end] != nullptr)
		{
			pending.is_key = false;
			pending.key = 0;
			pending.node = node->children[end];
			stack.push_back(pending);
		}
		j = end;
		while (j > begin)
		{
			j--;
			pending.is_key = true;
			pending.key = node->keys[j];
			pending.node = nullptr;
			stack.push_back(pending);
			if (!node->leaf && j < node->children.size() && node->children[j] != nullptr)
			{
				pending.is_key = false;
				pending.key = 0;
				pending.node = node->children[j];
				stack.push_back(pending);
			}
		}
	}
}

//Iterative structural check: root/non-root key counts, children counts, leaf
//depth equality, key order and per-subtree key ranges, cycles/shared nodes,
//null children, and every stored subtree size. Never recurses, so even a deep
//or cyclic corrupt structure is rejected without overflowing the call stack.
bool Ctree_btree::validate() const
{
	struct Frame
	{
		const Node *node;
		bool has_low;
		long long low;
		bool has_high;
		long long high;
		size_t depth;
		size_t next;
		size_t subtree_size;
		bool entered;
		Frame() : node(nullptr), has_low(false), low(0), has_high(false), high(0),
			depth(0), next(0), subtree_size(0), entered(false) {}
	};

	std::set<const Node *> seen;
	std::vector<Frame> stack;
	const Node *node;
	Frame frame;
	Frame child_frame;
	size_t max_key_count = (size_t)this->max_keys();
	size_t min_key_count = (size_t)(this->degree - 1);
	size_t leaf_depth = 0;
	bool leaf_depth_set = false;

	if (this->root == nullptr) return true;

	frame.node = this->root;
	frame.has_low = false;
	frame.low = 0;
	frame.has_high = false;
	frame.high = 0;
	frame.depth = 0;
	frame.next = 0;
	frame.subtree_size = 0;
	frame.entered = false;
	stack.push_back(frame);
	while (!stack.empty())
	{
		Frame &f = stack.back();

		node = f.node;
		if (!f.entered)
		{
			size_t min_allowed = (f.depth == 0) ? 1 : min_key_count;
			size_t index;

			if (node == nullptr) return false;
			if (!seen.insert(node).second) return false;//cycle or shared node
			if (node->keys.size() < min_allowed || node->keys.size() > max_key_count) return false;
			for (index = 1; index < node->keys.size(); index++)
			{
				if (node->keys[index - 1] >= node->keys[index]) return false;//duplicate or unsorted keys
			}
			if (f.has_low && node->keys.front() <= f.low) return false;//outside the allowed key range
			if (f.has_high && node->keys.back() >= f.high) return false;
			if (node->leaf)
			{
				if (!node->children.empty()) return false;//a leaf must not have children
				if (!leaf_depth_set)
				{
					leaf_depth_set = true;
					leaf_depth = f.depth;
				}
				else if (leaf_depth != f.depth) return false;//leaves at different depths
			}
			else
			{
				if (node->children.size() != node->keys.size() + 1) return false;
				for (index = 0; index < node->children.size(); index++)
				{
					if (node->children[index] == nullptr) return false;//null child pointer
				}
			}
			f.entered = true;
			f.subtree_size = node->keys.size();
			continue;
		}
		if (f.next < node->children.size())
		{
			size_t child_index = f.next;
			const Node *child = node->children[child_index];

			if (child == nullptr) return false;
			child_frame.node = child;
			child_frame.has_low = (child_index == 0) ? f.has_low : true;
			child_frame.low = (child_index == 0) ? f.low : node->keys[child_index - 1];
			child_frame.has_high = (child_index == node->keys.size()) ? f.has_high : true;
			child_frame.high = (child_index == node->keys.size()) ? f.high : node->keys[child_index];
			child_frame.depth = f.depth + 1;
			child_frame.next = 0;
			child_frame.subtree_size = 0;
			child_frame.entered = false;
			f.next = child_index + 1;
			stack.push_back(child_frame);
			continue;
		}
		{
			size_t actual_size = f.subtree_size;

			if (node->size != actual_size) return false;//stored subtree key count is wrong
			stack.pop_back();
			if (!stack.empty()) stack.back().subtree_size += actual_size;
		}
	}
	return true;
}

void Ctree_btree::clear()
{
	std::vector<Node *> stack;
	std::vector<Node *> nodes;
	std::set<Node *> seen;
	Node *node;
	size_t i;
	size_t c;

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
		for (c = 0; c < node->children.size(); c++)
		{
			if (node->children[c] != nullptr) stack.push_back(node->children[c]);
		}
	}
	for (i = 0; i < nodes.size(); i++) delete nodes[i];
}

#ifndef TREE_BTREE_TEST
#define TREE_BTREE_TEST 0//1
#endif

#if TREE_BTREE_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_BTREE_TEST\n\n";

	return 0;
}
#endif
