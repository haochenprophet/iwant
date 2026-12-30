#include "tree_bplus.h"

#include <climits>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_bplus {

	// Signed iterator offset for size_t indices (O17).
	static std::ptrdiff_t bplus_off(size_t value)
	{
		return (std::ptrdiff_t)value;
	}

	// First index whose key is >= key (keys.size() when all keys are smaller).
	static size_t bplus_lower_bound(const std::vector<long long> &keys, long long key)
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
	static size_t bplus_upper_bound(const std::vector<long long> &keys, long long key)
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

	// The tree height is logarithmic in the number of keys, so a walk that
	// exceeds this many levels can only come from a corrupt child cycle.
	static const int bplus_walk_guard = 256;

	// Leftmost leaf of a subtree; nullptr for null input or a corrupt chain.
	static const Ctree_bplus::Node *bplus_leftmost_leaf(const Ctree_bplus::Node *node)
	{
		const Ctree_bplus::Node *cur = node;
		int steps = 0;

		while (cur != nullptr && !cur->leaf)
		{
			if (steps++ >= bplus_walk_guard) return nullptr;
			if (cur->children.empty() || cur->children.front() == nullptr) return nullptr;
			cur = cur->children.front();
		}
		return cur;
	}

	// Leaf in which key belongs (or would be inserted): at every internal node
	// take the last child whose separator is <= key (upper_bound).
	static const Ctree_bplus::Node *bplus_search_leaf(const Ctree_bplus::Node *root, long long key)
	{
		const Ctree_bplus::Node *cur = root;
		int steps = 0;

		while (cur != nullptr && !cur->leaf)
		{
			size_t i;

			if (steps++ >= bplus_walk_guard) return nullptr;
			i = bplus_upper_bound(cur->keys, key);
			if (i >= cur->children.size() || cur->children[i] == nullptr) return nullptr;
			cur = cur->children[i];
		}
		return cur;
	}

	// The minimum key of the path child changed to new_min. ancestors[0] is the
	// root and ancestors[k].children[indices[k]] is the next node on the path;
	// only separators whose right subtree is the path node need updating.
	static void bplus_propagate_min(const std::vector<Ctree_bplus::Node *> &ancestors,
		const std::vector<size_t> &indices, long long new_min)
	{
		size_t k = ancestors.size();

		while (k > 0)
		{
			k--;
			if (indices[k] > 0)
			{
				ancestors[k]->keys[indices[k] - 1] = new_min;
				return;
			}
		}
	}

	// Sum of the stored sizes of the children (the size of an internal node).
	static size_t bplus_children_size(const std::vector<Ctree_bplus::Node *> &children)
	{
		size_t total = 0;
		size_t i;

		for (i = 0; i < children.size(); i++)
		{
			if (children[i] != nullptr) total += children[i]->size;
		}
		return total;
	}

	// Split the overflowing child parent->children[index] (keys.size() == 2t)
	// and insert the promoted separator into parent, returning the new right
	// sibling. A leaf splits into t/t keys and the first key of the right leaf
	// is promoted; an internal node keeps keys[0..t-2] on the left, promotes
	// keys[t-1] and keeps keys[t..] on the right. Leaf links and the stored
	// sizes of both halves are rebuilt; the parent's subtree size is unchanged.
	static Ctree_bplus::Node *bplus_split_child(Ctree_bplus::Node *parent, size_t index, int degree)
	{
		Ctree_bplus::Node *full = parent->children[index];
		Ctree_bplus::Node *right = new Ctree_bplus::Node(full->leaf);
		size_t t = (size_t)degree;
		long long promoted;

		if (full->leaf)
		{
			promoted = full->keys[t];
			right->keys.assign(full->keys.begin() + bplus_off(t), full->keys.end());
			full->keys.resize(t);
			full->size = full->keys.size();
			right->size = right->keys.size();
			right->next = full->next;
			right->prev = full;
			if (full->next != nullptr) full->next->prev = right;
			full->next = right;
		}
		else
		{
			promoted = full->keys[t - 1];
			right->keys.assign(full->keys.begin() + bplus_off(t), full->keys.end());
			full->keys.resize(t - 1);
			right->children.assign(full->children.begin() + bplus_off(t), full->children.end());
			full->children.resize(t);
			full->size = bplus_children_size(full->children);
			right->size = bplus_children_size(right->children);
		}
		parent->keys.insert(parent->keys.begin() + bplus_off(index), promoted);
		parent->children.insert(parent->children.begin() + bplus_off(index + 1), right);
		return right;
	}

	// Split the full root: a new internal root receives the old root as its
	// first child and the split-off right sibling as its second child.
	static void bplus_split_root(Ctree_bplus::Node *&root, int degree)
	{
		Ctree_bplus::Node *new_root = new Ctree_bplus::Node(false);

		new_root->children.push_back(root);
		new_root->size = root->size;
		bplus_split_child(new_root, 0, degree);
		root = new_root;
	}

	// Leaf underflow fixes. Every helper expects the leaf at parent->children[index].
	static void bplus_leaf_borrow_left(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *leaf = parent->children[index];
		Ctree_bplus::Node *left = parent->children[index - 1];

		leaf->keys.insert(leaf->keys.begin(), left->keys.back());
		left->keys.pop_back();
		left->size--;
		leaf->size++;
		parent->keys[index - 1] = leaf->keys.front();
	}

	static void bplus_leaf_borrow_right(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *leaf = parent->children[index];
		Ctree_bplus::Node *right = parent->children[index + 1];

		leaf->keys.push_back(right->keys.front());
		right->keys.erase(right->keys.begin());
		right->size--;
		leaf->size++;
		parent->keys[index] = right->keys.front();
	}

	// Merge the leaf at children[index] into its left sibling (index > 0) and
	// unlink it from both the parent and the leaf chain.
	static void bplus_leaf_merge_left(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *leaf = parent->children[index];
		Ctree_bplus::Node *left = parent->children[index - 1];

		left->keys.insert(left->keys.end(), leaf->keys.begin(), leaf->keys.end());
		left->size += leaf->size;
		left->next = leaf->next;
		if (leaf->next != nullptr) leaf->next->prev = left;
		parent->keys.erase(parent->keys.begin() + bplus_off(index - 1));
		parent->children.erase(parent->children.begin() + bplus_off(index));
		delete leaf;
	}

	// Merge the right leaf children[index + 1] into the leaf at children[index].
	static void bplus_leaf_merge_right(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *leaf = parent->children[index];
		Ctree_bplus::Node *right = parent->children[index + 1];

		leaf->keys.insert(leaf->keys.end(), right->keys.begin(), right->keys.end());
		leaf->size += right->size;
		leaf->next = right->next;
		if (right->next != nullptr) right->next->prev = leaf;
		parent->keys.erase(parent->keys.begin() + bplus_off(index));
		parent->children.erase(parent->children.begin() + bplus_off(index + 1));
		delete right;
	}

	// Internal underflow fixes. A separator is the minimum key of the right
	// subtree, so rotating a child across a separator also moves the separator
	// value up or down to keep that meaning (separator keys are not data keys).
	static void bplus_internal_borrow_left(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *node = parent->children[index];
		Ctree_bplus::Node *left = parent->children[index - 1];
		Ctree_bplus::Node *moved = left->children.back();
		long long old_sep = parent->keys[index - 1];
		long long promoted = left->keys.back();

		left->keys.pop_back();
		left->children.pop_back();
		left->size -= moved->size;
		node->keys.insert(node->keys.begin(), old_sep);
		node->children.insert(node->children.begin(), moved);
		node->size += moved->size;
		parent->keys[index - 1] = promoted;
	}

	static void bplus_internal_borrow_right(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *node = parent->children[index];
		Ctree_bplus::Node *right = parent->children[index + 1];
		Ctree_bplus::Node *moved = right->children.front();
		long long old_sep = parent->keys[index];
		long long promoted = right->keys.front();

		right->children.erase(right->children.begin());
		right->keys.erase(right->keys.begin());
		right->size -= moved->size;
		node->keys.push_back(old_sep);
		node->children.push_back(moved);
		node->size += moved->size;
		parent->keys[index] = promoted;
	}

	// Merge the internal node at children[index] into its left sibling; the
	// parent separator becomes the first key of the right half.
	static void bplus_internal_merge_left(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *node = parent->children[index];
		Ctree_bplus::Node *left = parent->children[index - 1];

		left->keys.push_back(parent->keys[index - 1]);
		left->keys.insert(left->keys.end(), node->keys.begin(), node->keys.end());
		left->children.insert(left->children.end(), node->children.begin(), node->children.end());
		left->size += node->size;
		parent->keys.erase(parent->keys.begin() + bplus_off(index - 1));
		parent->children.erase(parent->children.begin() + bplus_off(index));
		delete node;
	}

	// Merge the internal node at children[index + 1] into the node at index.
	static void bplus_internal_merge_right(Ctree_bplus::Node *parent, size_t index)
	{
		Ctree_bplus::Node *node = parent->children[index];
		Ctree_bplus::Node *right = parent->children[index + 1];

		node->keys.push_back(parent->keys[index]);
		node->keys.insert(node->keys.end(), right->keys.begin(), right->keys.end());
		node->children.insert(node->children.end(), right->children.begin(), right->children.end());
		node->size += right->size;
		parent->keys.erase(parent->keys.begin() + bplus_off(index));
		parent->children.erase(parent->children.begin() + bplus_off(index + 1));
		delete right;
	}

	// Deep-copy a subtree iteratively. Leaf links are rebuilt left-to-right and
	// subtree sizes are recomputed bottom-up. A seen set keeps a corrupt source
	// with shared or cyclic child pointers from looping or copying a node twice.
	static Ctree_bplus::Node *bplus_clone(const Ctree_bplus::Node *src)
	{
		std::vector<std::pair<const Ctree_bplus::Node *, Ctree_bplus::Node *> > stack;
		std::vector<Ctree_bplus::Node *> order;
		std::vector<Ctree_bplus::Node *> leaves;
		std::vector<Ctree_bplus::Node *> walk;
		std::set<const Ctree_bplus::Node *> seen;
		Ctree_bplus::Node *root;
		size_t i;

		if (src == nullptr) return nullptr;
		root = new Ctree_bplus::Node(src->leaf);
		root->keys = src->keys;
		root->size = 0;
		seen.insert(src);
		stack.push_back(std::make_pair(src, root));
		order.push_back(root);
		while (!stack.empty())
		{
			const Ctree_bplus::Node *s = stack.back().first;
			Ctree_bplus::Node *d = stack.back().second;

			stack.pop_back();
			d->children.resize(s->children.size(), nullptr);
			for (i = 0; i < s->children.size(); i++)
			{
				const Ctree_bplus::Node *child = s->children[i];
				Ctree_bplus::Node *copy;

				if (child == nullptr) continue;
				if (!seen.insert(child).second) continue;
				copy = new Ctree_bplus::Node(child->leaf);
				copy->keys = child->keys;
				copy->size = 0;
				d->children[i] = copy;
				order.push_back(copy);
				stack.push_back(std::make_pair(child, copy));
			}
		}
		// Link cloned leaves in left-to-right order.
		walk.push_back(root);
		while (!walk.empty())
		{
			Ctree_bplus::Node *cur = walk.back();

			walk.pop_back();
			if (cur->leaf)
			{
				leaves.push_back(cur);
				continue;
			}
			for (i = cur->children.size(); i > 0; i--)
			{
				if (cur->children[i - 1] != nullptr) walk.push_back(cur->children[i - 1]);
			}
		}
		for (i = 0; i < leaves.size(); i++)
		{
			leaves[i]->prev = (i == 0) ? nullptr : leaves[i - 1];
			leaves[i]->next = (i + 1 == leaves.size()) ? nullptr : leaves[i + 1];
		}
		// order holds parents before their children, so reverse order is post-order.
		for (i = order.size(); i > 0; i--)
		{
			Ctree_bplus::Node *node = order[i - 1];

			if (node->leaf) node->size = node->keys.size();
			else node->size = bplus_children_size(node->children);
		}
		return root;
	}
}

Ctree_bplus::Node::Node(bool is_leaf)
{
	this->leaf = is_leaf;
	this->next = nullptr;
	this->prev = nullptr;
	this->size = 0;
}

int Ctree_bplus::my_init(void *p)
{
	this->name = "Ctree_bplus";
	this->alias = "tree_bplus";
	return 0;
}

Ctree_bplus::Ctree_bplus(int min_degree)
{
	this->root = nullptr;
	if (min_degree < 2) min_degree = 2;
	if (min_degree > INT_MAX / 2) min_degree = INT_MAX / 2;//keep 2*degree-1 / 2*degree in int
	this->degree = min_degree;
	this->my_init();
}

Ctree_bplus::Ctree_bplus(const Ctree_bplus &other)
{
	this->root = nullptr;
	this->degree = other.degree;
	this->my_init();
	this->root = bplus_clone(other.root);
}

Ctree_bplus &Ctree_bplus::operator = (const Ctree_bplus &other)
{
	if (this != &other)
	{
		Ctree_bplus copy(other);

		this->clear();
		this->root = copy.root;
		copy.root = nullptr;
		this->degree = copy.degree;
	}
	return *this;
}

Ctree_bplus::~Ctree_bplus()
{
	this->clear();
}

bool Ctree_bplus::insert(long long key)
{
	std::vector<Node *> ancestors;
	std::vector<size_t> indices;
	Node *cur = this->root;
	Node *node;
	Node *parent;
	size_t i;
	size_t pos;

	if (cur == nullptr)
	{
		this->root = new Node(true);
		this->root->keys.push_back(key);
		this->root->size = 1;
		return true;
	}
	while (!cur->leaf)
	{
		i = bplus_upper_bound(cur->keys, key);
		if (i >= cur->children.size() || cur->children[i] == nullptr) return false;//defensive: corrupt node
		ancestors.push_back(cur);
		indices.push_back(i);
		cur = cur->children[i];
	}
	pos = bplus_lower_bound(cur->keys, key);
	if (pos < cur->keys.size() && cur->keys[pos] == key) return false;//keys are unique
	cur->keys.insert(cur->keys.begin() + bplus_off(pos), key);
	cur->size++;
	for (i = 0; i < ancestors.size(); i++) ancestors[i]->size++;
	// A new leaf minimum changes the separator of the lowest ancestor where
	// this path is not the first child; separators above a first child do not
	// store the subtree minimum. Splits below never move the left minimum.
	if (pos == 0) bplus_propagate_min(ancestors, indices, key);
	node = cur;
	while (node->keys.size() > (size_t)this->max_keys())
	{
		if (ancestors.empty())
		{
			bplus_split_root(this->root, this->degree);
			break;
		}
		parent = ancestors.back();
		i = indices.back();
		ancestors.pop_back();
		indices.pop_back();
		bplus_split_child(parent, i, this->degree);
		node = parent;
	}
	return true;
}

bool Ctree_bplus::erase(long long key)
{
	std::vector<Node *> ancestors;
	std::vector<size_t> indices;
	Node *cur = this->root;
	Node *leaf;
	Node *node;
	Node *parent;
	Node *left;
	Node *right;
	size_t i;
	size_t pos;
	size_t ci;
	size_t min_keys = (size_t)(this->degree - 1);
	bool leaf_alive = true;
	bool parent_needs_fix = false;

	if (cur == nullptr) return false;
	while (!cur->leaf)
	{
		i = bplus_upper_bound(cur->keys, key);
		if (i >= cur->children.size() || cur->children[i] == nullptr) return false;//defensive: corrupt node
		ancestors.push_back(cur);
		indices.push_back(i);
		cur = cur->children[i];
	}
	pos = bplus_lower_bound(cur->keys, key);
	if (pos >= cur->keys.size() || cur->keys[pos] != key) return false;//key is absent
	leaf = cur;
	leaf->keys.erase(leaf->keys.begin() + bplus_off(pos));
	leaf->size--;
	for (i = 0; i < ancestors.size(); i++) ancestors[i]->size--;
	if (ancestors.empty())
	{
		//The root is a leaf; it either stays a leaf or the tree becomes empty.
		if (leaf->keys.empty())
		{
			delete this->root;
			this->root = nullptr;
		}
		return true;
	}
	parent = ancestors.back();
	ci = indices.back();
	if (leaf->keys.size() < min_keys)
	{
		left = (ci > 0) ? parent->children[ci - 1] : nullptr;
		right = (ci + 1 < parent->children.size()) ? parent->children[ci + 1] : nullptr;
		if (left != nullptr && left->keys.size() > min_keys)
		{
			bplus_leaf_borrow_left(parent, ci);
		}
		else if (right != nullptr && right->keys.size() > min_keys)
		{
			bplus_leaf_borrow_right(parent, ci);
		}
		else if (ci > 0)
		{
			bplus_leaf_merge_left(parent, ci);
			leaf_alive = false;
			parent_needs_fix = true;
		}
		else if (right != nullptr)
		{
			bplus_leaf_merge_right(parent, ci);
			parent_needs_fix = true;
		}
	}
	if (leaf_alive)
	{
		//Borrowing from the left, merging with the right sibling or deleting
		//the old minimum can change the leaf minimum and therefore separators.
		bplus_propagate_min(ancestors, indices, leaf->keys.front());
	}
	if (!parent_needs_fix) return true;
	//A leaf merge removed one separator from the parent; repair underflow in
	//internal nodes bottom-up and collapse a root that has no key left.
	ancestors.pop_back();
	indices.pop_back();
	node = parent;
	while (true)
	{
		if (ancestors.empty())
		{
			if (node->keys.empty())
			{
				Node *child = node->children.empty() ? nullptr : node->children[0];

				delete node;
				this->root = child;
			}
			break;
		}
		if (node->keys.size() >= min_keys) break;
		parent = ancestors.back();
		ci = indices.back();
		left = (ci > 0) ? parent->children[ci - 1] : nullptr;
		right = (ci + 1 < parent->children.size()) ? parent->children[ci + 1] : nullptr;
		if (left != nullptr && left->keys.size() > min_keys)
		{
			bplus_internal_borrow_left(parent, ci);
			break;
		}
		if (right != nullptr && right->keys.size() > min_keys)
		{
			bplus_internal_borrow_right(parent, ci);
			break;
		}
		if (ci > 0)
		{
			bplus_internal_merge_left(parent, ci);
		}
		else if (right != nullptr)
		{
			bplus_internal_merge_right(parent, ci);
		}
		else break;//defensive: a valid internal node always has a sibling
		ancestors.pop_back();
		indices.pop_back();
		node = parent;
	}
	return true;
}

bool Ctree_bplus::contains(long long key) const
{
	const Node *cur = this->root;
	int steps = 0;

	while (cur != nullptr)
	{
		size_t i;

		if (steps++ >= bplus_walk_guard) return false;
		if (cur->leaf)
		{
			i = bplus_lower_bound(cur->keys, key);
			return (i < cur->keys.size() && cur->keys[i] == key);
		}
		i = bplus_upper_bound(cur->keys, key);
		if (i >= cur->children.size() || cur->children[i] == nullptr) return false;//defensive: corrupt node
		cur = cur->children[i];
	}
	return false;
}

//Number of levels on the leftmost root-to-leaf path; empty tree = 0, root leaf = 1.
int Ctree_bplus::height() const
{
	const Node *cur = this->root;
	int levels = 0;

	while (cur != nullptr)
	{
		if (cur->leaf) return levels + 1;
		if (levels >= bplus_walk_guard) return 0;//defensive: corrupt child cycle
		if (cur->children.empty() || cur->children[0] == nullptr) return 0;//defensive: corrupt node
		cur = cur->children[0];
		levels++;
	}
	return 0;
}

Ctree_bplus::Node *Ctree_bplus::first_leaf() const
{
	Node *cur = this->root;
	int steps = 0;

	while (cur != nullptr && !cur->leaf)
	{
		if (steps++ >= bplus_walk_guard) return nullptr;//defensive: corrupt child cycle
		if (cur->children.empty() || cur->children[0] == nullptr) return nullptr;
		cur = cur->children[0];
	}
	return cur;
}

bool Ctree_bplus::min(long long &out) const
{
	const Node *leaf = bplus_leftmost_leaf(this->root);

	if (leaf == nullptr || leaf->keys.empty()) return false;
	out = leaf->keys.front();
	return true;
}

bool Ctree_bplus::max(long long &out) const
{
	const Node *cur = this->root;
	int steps = 0;

	if (cur == nullptr) return false;
	while (!cur->leaf)
	{
		if (steps++ >= bplus_walk_guard) return false;//defensive: corrupt child cycle
		if (cur->children.empty() || cur->children.back() == nullptr) return false;
		cur = cur->children.back();
	}
	if (cur->keys.empty()) return false;
	out = cur->keys.back();
	return true;
}

//Largest key <= key; the candidate is either in the lower-bound leaf or at the
//end of the previous leaf.
bool Ctree_bplus::floor(long long key, long long &out) const
{
	const Node *leaf = bplus_search_leaf(this->root, key);
	size_t i;

	if (leaf == nullptr) return false;
	i = bplus_lower_bound(leaf->keys, key);
	if (i < leaf->keys.size() && leaf->keys[i] == key)
	{
		out = key;
		return true;
	}
	if (i > 0)
	{
		out = leaf->keys[i - 1];
		return true;
	}
	if (leaf->prev != nullptr && !leaf->prev->keys.empty())
	{
		out = leaf->prev->keys.back();
		return true;
	}
	return false;
}

//Smallest key >= key; the candidate is either in the lower-bound leaf or at the
//front of the next leaf.
bool Ctree_bplus::ceil(long long key, long long &out) const
{
	const Node *leaf = bplus_search_leaf(this->root, key);
	size_t i;

	if (leaf == nullptr) return false;
	i = bplus_lower_bound(leaf->keys, key);
	if (i < leaf->keys.size())
	{
		out = leaf->keys[i];
		return true;
	}
	if (leaf->next != nullptr && !leaf->next->keys.empty())
	{
		out = leaf->next->keys.front();
		return true;
	}
	return false;
}

//Largest key strictly < key; the candidate is either before the lower-bound
//position in the leaf or at the end of the previous leaf.
bool Ctree_bplus::predecessor(long long key, long long &out) const
{
	const Node *leaf = bplus_search_leaf(this->root, key);
	size_t i;

	if (leaf == nullptr) return false;
	i = bplus_lower_bound(leaf->keys, key);
	if (i > 0)
	{
		out = leaf->keys[i - 1];
		return true;
	}
	if (leaf->prev != nullptr && !leaf->prev->keys.empty())
	{
		out = leaf->prev->keys.back();
		return true;
	}
	return false;
}

//Smallest key strictly > key; the candidate is the first key above key in the
//leaf or at the front of the next leaf.
bool Ctree_bplus::successor(long long key, long long &out) const
{
	const Node *leaf = bplus_search_leaf(this->root, key);
	size_t i;

	if (leaf == nullptr) return false;
	i = bplus_upper_bound(leaf->keys, key);
	if (i < leaf->keys.size())
	{
		out = leaf->keys[i];
		return true;
	}
	if (leaf->next != nullptr && !leaf->next->keys.empty())
	{
		out = leaf->next->keys.front();
		return true;
	}
	return false;
}

//0-based order statistic using the stored subtree key counts; only leaves hold
//data keys, so internal separators are skipped.
bool Ctree_bplus::kth(size_t k, long long &out) const
{
	const Node *cur = this->root;
	int steps = 0;

	if (cur == nullptr || k >= this->size()) return false;//out of range, leave out untouched
	while (!cur->leaf)
	{
		size_t i;
		bool descended = false;

		if (steps++ >= bplus_walk_guard) return false;//defensive: corrupt child cycle
		for (i = 0; i < cur->children.size(); i++)
		{
			size_t child_size;

			if (cur->children[i] == nullptr) return false;
			child_size = cur->children[i]->size;
			if (k < child_size)
			{
				cur = cur->children[i];
				descended = true;
				break;
			}
			k -= child_size;
		}
		if (!descended) return false;
	}
	if (k >= cur->keys.size()) return false;
	out = cur->keys[k];
	return true;
}

//Number of keys strictly less than key.
size_t Ctree_bplus::rank(long long key) const
{
	const Node *cur = this->root;
	size_t count = 0;
	size_t i;
	size_t j;
	int steps = 0;

	while (cur != nullptr && !cur->leaf)
	{
		if (steps++ >= bplus_walk_guard) return count;//defensive: corrupt child cycle
		i = bplus_lower_bound(cur->keys, key);
		for (j = 0; j < i && j < cur->children.size(); j++)
		{
			if (cur->children[j] != nullptr) count += cur->children[j]->size;
		}
		if (i >= cur->children.size() || cur->children[i] == nullptr) return count;
		cur = cur->children[i];
	}
	if (cur == nullptr) return count;
	return count + bplus_lower_bound(cur->keys, key);
}

//out.clear() then append the inclusive [low, high] interval in ascending order
//by scanning the leaf chain from the lower-bound leaf.
void Ctree_bplus::range(long long low, long long high, std::vector<long long> &out) const
{
	const Node *leaf;
	size_t guard;
	bool started = false;

	out.clear();
	if (this->root == nullptr || low > high) return;
	leaf = bplus_search_leaf(this->root, low);
	if (leaf == nullptr) return;
	guard = this->size() + 1;//a valid tree has at most one leaf per key
	while (leaf != nullptr && guard > 0)
	{
		size_t i = 0;
		size_t n = leaf->keys.size();

		guard--;
		if (!started)
		{
			i = bplus_lower_bound(leaf->keys, low);
			if (i < n) started = true;
		}
		for (; i < n; i++)
		{
			if (leaf->keys[i] > high) return;
			out.push_back(leaf->keys[i]);
		}
		leaf = leaf->next;
	}
}

//out.clear() then append all keys in ascending order following the leaf chain.
void Ctree_bplus::inorder(std::vector<long long> &out) const
{
	const Node *leaf;
	size_t guard;

	out.clear();
	leaf = this->first_leaf();
	guard = this->size() + 1;//a valid tree has at most one leaf per key
	while (leaf != nullptr && guard > 0)
	{
		size_t i;

		guard--;
		for (i = 0; i < leaf->keys.size(); i++) out.push_back(leaf->keys[i]);
		leaf = leaf->next;
	}
}

//out.clear() then append every node's keys in BFS order: level by level, nodes
//of a level from left to right, keys inside a node ascending.
void Ctree_bplus::level_order(std::vector<long long> &out) const
{
	std::vector<const Node *> queue;
	size_t head = 0;
	size_t i;

	out.clear();
	if (this->root == nullptr) return;
	queue.push_back(this->root);
	while (head < queue.size())
	{
		const Node *cur = queue[head++];

		for (i = 0; i < cur->keys.size(); i++) out.push_back(cur->keys[i]);
		for (i = 0; i < cur->children.size(); i++)
		{
			if (cur->children[i] != nullptr) queue.push_back(cur->children[i]);
		}
	}
}

//Iterative structural check: root/non-root occupancy, children counts, leaf
//depth equality, node key order and cross-node key ranges, separator == minimum
//of the right subtree, leaf chain links and key order, stored sizes, cycles,
//shared nodes and null pointers. Never recurses, so deep or cyclic corrupt
//structures are rejected without overflowing the call stack.
bool Ctree_bplus::validate() const
{
	struct Frame
	{
		const Node *node;
		bool is_root;
		bool has_low;
		long long low;
		bool low_inclusive;
		bool has_high;
		long long high;
		size_t depth;
		size_t next;
		size_t subtree_size;
		long long subtree_min;
		bool entered;
	};

	std::set<const Node *> seen;
	std::vector<Frame> stack;
	std::vector<const Node *> leaves;
	const Node *node;
	const Node *parent;
	Frame frame;
	Frame child_frame;
	size_t max_key_count = (size_t)this->max_keys();
	size_t min_key_count = (size_t)(this->degree - 1);
	size_t max_children = (size_t)this->max_children();
	size_t leaf_depth = 0;
	size_t total_keys = 0;
	size_t total_size = 0;
	size_t i;
	size_t j;
	bool leaf_depth_set = false;
	bool has_prev_key = false;
	long long prev_key = 0;

	if (this->degree < 2) return false;
	if (this->root == nullptr) return true;
	frame.node = this->root;
	frame.is_root = true;
	frame.has_low = false;
	frame.low = 0;
	frame.low_inclusive = false;
	frame.has_high = false;
	frame.high = 0;
	frame.depth = 0;
	frame.next = 0;
	frame.subtree_size = 0;
	frame.subtree_min = 0;
	frame.entered = false;
	stack.push_back(frame);
	while (!stack.empty())
	{
		Frame &f = stack.back();

		node = f.node;
		if (!f.entered)
		{
			size_t min_allowed = f.is_root ? 1 : min_key_count;
			size_t index;

			if (node == nullptr) return false;
			if (!seen.insert(node).second) return false;//cycle or shared node
			if (node->keys.size() < min_allowed || node->keys.size() > max_key_count) return false;
			for (index = 1; index < node->keys.size(); index++)
			{
				if (node->keys[index - 1] >= node->keys[index]) return false;//duplicate or unsorted keys
			}
			if (f.has_low)
			{
				if (f.low_inclusive)
				{
					if (node->keys.front() < f.low) return false;//outside the allowed range
				}
				else if (node->keys.front() <= f.low) return false;
			}
			if (f.has_high && node->keys.back() >= f.high) return false;//cross-node key order
			if (node->leaf)
			{
				if (!node->children.empty()) return false;//a leaf must not have children
				if (!leaf_depth_set)
				{
					leaf_depth_set = true;
					leaf_depth = f.depth;
				}
				else if (leaf_depth != f.depth) return false;//leaves at different depths
				leaves.push_back(node);
			}
			else
			{
				if (node->children.size() != node->keys.size() + 1) return false;
				if (node->children.size() < (f.is_root ? (size_t)2 : (size_t)this->degree)) return false;
				if (node->children.size() > max_children) return false;
				if (node->next != nullptr || node->prev != nullptr) return false;//internal nodes are not linked
				for (index = 0; index < node->children.size(); index++)
				{
					if (node->children[index] == nullptr) return false;//null child pointer
				}
			}
			f.entered = true;
			f.subtree_size = 0;
			f.subtree_min = 0;
			if (node->leaf)
			{
				f.subtree_size = node->keys.size();
				f.subtree_min = node->keys.front();
			}
			continue;
		}
		if (!node->leaf && f.next < node->children.size())
		{
			size_t child_index = f.next;
			const Node *child = node->children[child_index];

			if (child == nullptr) return false;
			child_frame.node = child;
			child_frame.is_root = false;
			child_frame.has_low = (child_index == 0) ? f.has_low : true;
			child_frame.low = (child_index == 0) ? f.low : node->keys[child_index - 1];
			child_frame.low_inclusive = (child_index == 0) ? f.low_inclusive : true;
			child_frame.has_high = (child_index == node->keys.size()) ? f.has_high : true;
			child_frame.high = (child_index == node->keys.size()) ? f.high : node->keys[child_index];
			child_frame.depth = f.depth + 1;
			child_frame.next = 0;
			child_frame.subtree_size = 0;
			child_frame.subtree_min = 0;
			child_frame.entered = false;
			f.next = child_index + 1;
			stack.push_back(child_frame);
			continue;
		}
		{
			size_t actual_size = node->leaf ? node->keys.size() : f.subtree_size;
			long long actual_min = node->leaf ? node->keys.front() : f.subtree_min;

			if (node->size != actual_size) return false;//stored subtree key count is wrong
			if (node->leaf) total_keys += actual_size;
			stack.pop_back();
			if (stack.empty())
			{
				total_size = actual_size;
				break;
			}
			{
				Frame &p = stack.back();
				size_t child_index = p.next - 1;

				parent = p.node;
				if (child_index > 0 && parent->keys[child_index - 1] != actual_min) return false;//separator != right subtree minimum
				if (child_index == 0) p.subtree_min = actual_min;
				p.subtree_size += actual_size;
			}
		}
	}
	if (leaves.empty()) return false;
	if (this->first_leaf() != leaves[0]) return false;
	for (i = 0; i < leaves.size(); i++)
	{
		const Node *expected_prev = (i == 0) ? nullptr : leaves[i - 1];
		const Node *expected_next = (i + 1 == leaves.size()) ? nullptr : leaves[i + 1];

		if (leaves[i]->prev != expected_prev) return false;//broken or one-way leaf link
		if (leaves[i]->next != expected_next) return false;
		for (j = 0; j < leaves[i]->keys.size(); j++)
		{
			long long key = leaves[i]->keys[j];

			if (has_prev_key && key <= prev_key) return false;//leaf chain not strictly ascending
			prev_key = key;
			has_prev_key = true;
		}
	}
	if (total_keys != total_size) return false;
	if (total_keys != this->size()) return false;
	if (this->height() != (int)leaf_depth + 1) return false;
	return true;
}

void Ctree_bplus::clear()
{
	std::vector<Node *> stack;
	std::vector<Node *> nodes;
	std::set<Node *> seen;
	Node *node;
	size_t i;

	if (this->root != nullptr) stack.push_back(this->root);
	this->root = nullptr;
	//Collect first, then release: shared or cyclic links (including leaf links)
	//are freed exactly once and no node is read after deletion.
	while (!stack.empty())
	{
		node = stack.back();
		stack.pop_back();
		if (!seen.insert(node).second) continue;
		nodes.push_back(node);
		for (i = 0; i < node->children.size(); i++)
		{
			if (node->children[i] != nullptr) stack.push_back(node->children[i]);
		}
		if (node->leaf)
		{
			if (node->next != nullptr) stack.push_back(node->next);
			if (node->prev != nullptr) stack.push_back(node->prev);
		}
	}
	for (i = 0; i < nodes.size(); i++) delete nodes[i];
}

#ifndef TREE_BPLUS_TEST
#define TREE_BPLUS_TEST 0//1
#endif

#if TREE_BPLUS_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_BPLUS_TEST\n\n";

	return 0;
}
#endif
