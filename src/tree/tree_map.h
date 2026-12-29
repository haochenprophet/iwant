#ifndef TREE_MAP_H
#define TREE_MAP_H

#include "object/object.h"
#include "tree_payload.h"

#include <cstddef>
#include <functional>
#include <set>
#include <utility>
#include <vector>

namespace n_tree_map {

	// Generic ordered map (G9): unique keys ordered by Compare, values attached
	// to keys, AVL-balanced so insert/erase/find/kth/rank are O(log n) worst case.
	//
	// Design notes:
	// - Ctree_map<Key, Value, Compare> is header-only and makes no assumption
	//   about Key/Value beyond what the operations used require: Compare is a
	//   strict weak ordering, copied into the map; Key/Value are copied or moved
	//   into nodes. Keys are unique under Compare (neither a<b nor b<a).
	// - Nodes carry parent links, height and subtree size; every rotation/parent
	//   update preserves them. The tree is AVL-balanced after every mutation, so
	//   recursion depth in insert/erase/copy/validate is O(log n); clear, find,
	//   order-stat queries and iteration are iterative and safe on any shape.
	// - find() returns a pointer valid until the next mutation/clear (the value
	//   field of a node); get() copies. min/max/floor/ceil/predecessor/successor/
	//   kth write their out-parameters only on success.
	// - kth(k) is 0-based; rank(key) counts keys strictly smaller than key;
	//   floor/ceil are <= / >=; predecessor/successor are strict </>.
	// - insert returns false when an equivalent key already exists (old value
	//   kept); insert_or_assign returns true when a new key was inserted and
	//   false when an existing value was replaced; operator[] inserts Value().
	// - validate() checks ordering, strict bounds, AVL balance, stored heights/
	//   sizes, parent links, cycles/shared nodes and key uniqueness; it is
	//   iterative and works on corrupted trees.
	// - Copy/assignment deep-copy keys/values (owned custom payloads clone via
	//   tree_payload copy); move steals nodes. clear() deletes every node.
	template <typename Key, typename Value, typename Compare = std::less<Key> >
	class Ctree_map
	{
	public:
		typedef Key key_type;
		typedef Value mapped_type;
		typedef Compare key_compare;
		typedef std::pair<Key, Value> value_type;

		struct Node
		{
			Key key;
			Value value;
			int height;
			size_t size;
			Node *left;
			Node *right;
			Node *parent;

			Node(const Key &k, const Value &v)
				: key(k), value(v), height(1), size(1), left(nullptr), right(nullptr), parent(nullptr)
			{
			}
			Node(Key &&k, Value &&v)
				: key(std::move(k)), value(std::move(v)), height(1), size(1), left(nullptr), right(nullptr), parent(nullptr)
			{
			}
		};

		Node *root;

		Ctree_map() : root(nullptr), comp() {}
		explicit Ctree_map(const Compare &cmp) : root(nullptr), comp(cmp) {}
		Ctree_map(const Ctree_map &other) : root(nullptr), comp(other.comp)
		{
			this->root = clone_subtree(other.root, nullptr);
		}
		Ctree_map(Ctree_map &&other) : root(other.root), comp(other.comp)
		{
			other.root = nullptr;
		}
		Ctree_map &operator = (const Ctree_map &other)
		{
			if (this != &other)
			{
				this->clear();
				this->comp = other.comp;
				this->root = clone_subtree(other.root, nullptr);
			}
			return *this;
		}
		Ctree_map &operator = (Ctree_map &&other)
		{
			if (this != &other)
			{
				this->clear();
				this->root = other.root;
				this->comp = other.comp;
				other.root = nullptr;
			}
			return *this;
		}
		~Ctree_map()
		{
			this->clear();
		}

		const Compare &key_comp() const { return this->comp; }
		bool empty() const { return this->root == nullptr; }
		size_t size() const { return this->root == nullptr ? 0 : this->root->size; }
		int height() const { return this->root == nullptr ? 0 : this->root->height; }

		bool insert(const Key &key, const Value &value)
		{
			bool inserted = false;
			Node *nr;

			if (this->root == nullptr)
			{
				this->root = this->insert_rec(nullptr, nullptr, key, value, inserted);
				if (this->root != nullptr) this->root->parent = nullptr;
				return inserted;
			}
			nr = this->insert_rec(this->root, nullptr, key, value, inserted);
			this->root = nr;
			if (this->root != nullptr) this->root->parent = nullptr;
			return inserted;
		}

		bool insert(Key &&key, Value &&value)
		{
			bool inserted = false;
			Node *nr;

			if (this->root == nullptr)
			{
				this->root = this->insert_move_rec(nullptr, nullptr, key, value, inserted);
				if (this->root != nullptr) this->root->parent = nullptr;
				return inserted;
			}
			nr = this->insert_move_rec(this->root, nullptr, key, value, inserted);
			this->root = nr;
			if (this->root != nullptr) this->root->parent = nullptr;
			return inserted;
		}

		bool insert_or_assign(const Key &key, const Value &value)
		{
			bool inserted = false;
			Node *nr;

			if (this->root == nullptr)
			{
				this->root = this->insert_or_assign_rec(nullptr, nullptr, key, value, inserted);
				if (this->root != nullptr) this->root->parent = nullptr;
				return inserted;
			}
			nr = this->insert_or_assign_rec(this->root, nullptr, key, value, inserted);
			this->root = nr;
			if (this->root != nullptr) this->root->parent = nullptr;
			return inserted;
		}

		bool insert_or_assign(Key &&key, Value &&value)
		{
			bool inserted = false;
			Node *nr;

			if (this->root == nullptr)
			{
				this->root = this->insert_or_assign_move_rec(nullptr, nullptr, key, value, inserted);
				if (this->root != nullptr) this->root->parent = nullptr;
				return inserted;
			}
			nr = this->insert_or_assign_move_rec(this->root, nullptr, key, value, inserted);
			this->root = nr;
			if (this->root != nullptr) this->root->parent = nullptr;
			return inserted;
		}

		bool erase(const Key &key)
		{
			bool erased = false;

			if (this->root == nullptr) return false;
			this->root = this->erase_rec(this->root, key, erased);
			if (this->root != nullptr) this->root->parent = nullptr;
			return erased;
		}

		bool contains(const Key &key) const
		{
			return this->find_node(key) != nullptr;
		}

		// Pointer valid until the next mutation/clear; null when absent.
		const Value *find(const Key &key) const
		{
			Node *n = this->find_node(key);

			return (n == nullptr) ? nullptr : &n->value;
		}

		Value *find(const Key &key)
		{
			Node *n = this->find_node(key);

			return (n == nullptr) ? nullptr : &n->value;
		}

		bool get(const Key &key, Value &out) const
		{
			Node *n = this->find_node(key);

			if (n == nullptr) return false;
			out = n->value;
			return true;
		}

		// Inserts Value() when absent; requires Value to be default-constructible.
		Value &operator [] (const Key &key)
		{
			Node *n = this->find_node(key);

			if (n != nullptr) return n->value;
			this->insert(key, Value());
			n = this->find_node(key);
			return n->value;
		}

		size_t count(const Key &key) const
		{
			return this->contains(key) ? 1 : 0;
		}

		bool min(Key &key, Value &value) const
		{
			Node *n = this->root;

			if (n == nullptr) return false;
			while (n->left != nullptr) n = n->left;
			key = n->key;
			value = n->value;
			return true;
		}

		bool max(Key &key, Value &value) const
		{
			Node *n = this->root;

			if (n == nullptr) return false;
			while (n->right != nullptr) n = n->right;
			key = n->key;
			value = n->value;
			return true;
		}

		// Greatest key <= key.
		bool floor(const Key &key, Key &out_key, Value &out_value) const
		{
			Node *n = this->root;
			Node *best = nullptr;

			while (n != nullptr)
			{
				if (!this->comp(key, n->key))
				{
					best = n;
					n = n->right;
				}
				else
				{
					n = n->left;
				}
			}
			if (best == nullptr) return false;
			out_key = best->key;
			out_value = best->value;
			return true;
		}

		// Smallest key >= key.
		bool ceil(const Key &key, Key &out_key, Value &out_value) const
		{
			Node *n = this->root;
			Node *best = nullptr;

			while (n != nullptr)
			{
				if (!this->comp(n->key, key))
				{
					best = n;
					n = n->left;
				}
				else
				{
					n = n->right;
				}
			}
			if (best == nullptr) return false;
			out_key = best->key;
			out_value = best->value;
			return true;
		}

		// Greatest key < key.
		bool predecessor(const Key &key, Key &out_key, Value &out_value) const
		{
			Node *n = this->root;
			Node *best = nullptr;

			while (n != nullptr)
			{
				if (this->comp(n->key, key))
				{
					best = n;
					n = n->right;
				}
				else
				{
					n = n->left;
				}
			}
			if (best == nullptr) return false;
			out_key = best->key;
			out_value = best->value;
			return true;
		}

		// Smallest key > key.
		bool successor(const Key &key, Key &out_key, Value &out_value) const
		{
			Node *n = this->root;
			Node *best = nullptr;

			while (n != nullptr)
			{
				if (this->comp(key, n->key))
				{
					best = n;
					n = n->left;
				}
				else
				{
					n = n->right;
				}
			}
			if (best == nullptr) return false;
			out_key = best->key;
			out_value = best->value;
			return true;
		}

		// 0-based k-th smallest entry.
		bool kth(size_t k, Key &out_key, Value &out_value) const
		{
			Node *n = this->root;

			if (n == nullptr || k >= n->size) return false;
			while (n != nullptr)
			{
				size_t ls = (n->left == nullptr) ? 0 : n->left->size;

				if (k < ls)
				{
					n = n->left;
				}
				else if (k == ls)
				{
					out_key = n->key;
					out_value = n->value;
					return true;
				}
				else
				{
					k -= ls + 1;
					n = n->right;
				}
			}
			return false;
		}

		// Number of keys strictly smaller than key.
		size_t rank(const Key &key) const
		{
			Node *n = this->root;
			size_t result = 0;

			while (n != nullptr)
			{
				if (this->comp(n->key, key))
				{
					result += ((n->left == nullptr) ? 0 : n->left->size) + 1;
					n = n->right;
				}
				else
				{
					n = n->left;
				}
			}
			return result;
		}

		void inorder(std::vector<std::pair<Key, Value> > &out) const
		{
			std::vector<Node *> stack;
			Node *n = this->root;

			out.clear();
			while (n != nullptr || !stack.empty())
			{
				while (n != nullptr)
				{
					stack.push_back(n);
					n = n->left;
				}
				n = stack.back();
				stack.pop_back();
				out.push_back(std::make_pair(n->key, n->value));
				n = n->right;
			}
		}

		void inorder_keys(std::vector<Key> &out) const
		{
			std::vector<Node *> stack;
			Node *n = this->root;

			out.clear();
			while (n != nullptr || !stack.empty())
			{
				while (n != nullptr)
				{
					stack.push_back(n);
					n = n->left;
				}
				n = stack.back();
				stack.pop_back();
				out.push_back(n->key);
				n = n->right;
			}
		}

		void inorder_values(std::vector<Value> &out) const
		{
			std::vector<Node *> stack;
			Node *n = this->root;

			out.clear();
			while (n != nullptr || !stack.empty())
			{
				while (n != nullptr)
				{
					stack.push_back(n);
					n = n->left;
				}
				n = stack.back();
				stack.pop_back();
				out.push_back(n->value);
				n = n->right;
			}
		}

		void clear()
		{
			std::vector<Node *> stack;

			if (this->root == nullptr) return;
			stack.push_back(this->root);
			while (!stack.empty())
			{
				Node *n = stack.back();

				stack.pop_back();
				if (n->left != nullptr) stack.push_back(n->left);
				if (n->right != nullptr) stack.push_back(n->right);
				delete n;
			}
			this->root = nullptr;
		}

		void swap(Ctree_map &other)
		{
			std::swap(this->root, other.root);
			std::swap(this->comp, other.comp);
		}

		//Structural invariant check (BST order, AVL balance, heights/sizes,
		//parent links, cycle/shared node detection, uniqueness).
		bool validate() const
		{
			struct Frame
			{
				Node *node;
				Node *parent;
				const Key *lower;
				const Key *upper;
				bool has_lower;
				bool has_upper;
			};
			std::vector<Node *> order;
			std::vector<Frame> stack;
			std::set<const Node *> seen;
			size_t i;

			if (this->root == nullptr) return true;
			if (this->root->parent != nullptr) return false;
			{
				Frame f;

				f.node = this->root;
				f.parent = nullptr;
				f.lower = nullptr;
				f.upper = nullptr;
				f.has_lower = false;
				f.has_upper = false;
				stack.push_back(f);
			}
			while (!stack.empty())
			{
				Frame f = stack.back();

				stack.pop_back();
				if (f.node == nullptr) continue;
				if (seen.count(f.node) != 0) return false;
				seen.insert(f.node);
				if (f.node->parent != f.parent) return false;
				if (f.has_lower && !this->comp(*f.lower, f.node->key)) return false;
				if (f.has_upper && !this->comp(f.node->key, *f.upper)) return false;
				order.push_back(f.node);
				if (f.node->right != nullptr)
				{
					Frame rf;

					rf.node = f.node->right;
					rf.parent = f.node;
					rf.lower = &f.node->key;
					rf.upper = f.upper;
					rf.has_lower = true;
					rf.has_upper = f.has_upper;
					stack.push_back(rf);
				}
				if (f.node->left != nullptr)
				{
					Frame lf;

					lf.node = f.node->left;
					lf.parent = f.node;
					lf.lower = f.lower;
					lf.upper = &f.node->key;
					lf.has_lower = f.has_lower;
					lf.has_upper = true;
					stack.push_back(lf);
				}
			}
			for (i = order.size(); i > 0; --i)
			{
				Node *n = order[i - 1];
				int hl = (n->left == nullptr) ? 0 : n->left->height;
				int hr = (n->right == nullptr) ? 0 : n->right->height;
				int diff = hl - hr;
				size_t ls = (n->left == nullptr) ? 0 : n->left->size;
				size_t rs = (n->right == nullptr) ? 0 : n->right->size;

				if (diff < -1 || diff > 1) return false;
				if (n->height != 1 + (hl > hr ? hl : hr)) return false;
				if (n->size != 1 + ls + rs) return false;
			}
			if (order.size() != this->root->size) return false;
			return true;
		}

	private:
		Compare comp;

		static int node_height(const Node *n) { return n == nullptr ? 0 : n->height; }
		static size_t node_size(const Node *n) { return n == nullptr ? 0 : n->size; }

		static void fix(Node *n)
		{
			int hl;
			int hr;

			if (n == nullptr) return;
			hl = node_height(n->left);
			hr = node_height(n->right);
			n->height = 1 + (hl > hr ? hl : hr);
			n->size = 1 + node_size(n->left) + node_size(n->right);
		}

		Node *rotate_left(Node *x)
		{
			Node *y = x->right;
			Node *p = x->parent;

			x->right = y->left;
			if (y->left != nullptr) y->left->parent = x;
			y->left = x;
			x->parent = y;
			y->parent = p;
			fix(x);
			fix(y);
			return y;
		}

		Node *rotate_right(Node *x)
		{
			Node *y = x->left;
			Node *p = x->parent;

			x->left = y->right;
			if (y->right != nullptr) y->right->parent = x;
			y->right = x;
			x->parent = y;
			y->parent = p;
			fix(x);
			fix(y);
			return y;
		}

		Node *rebalance(Node *n)
		{
			int hl;
			int hr;

			if (n == nullptr) return nullptr;
			fix(n);
			hl = node_height(n->left);
			hr = node_height(n->right);
			if (hl - hr > 1)
			{
				if (node_height(n->left->left) < node_height(n->left->right))
				{
					n->left = this->rotate_left(n->left);
					n->left->parent = n;
				}
				return this->rotate_right(n);
			}
			if (hr - hl > 1)
			{
				if (node_height(n->right->right) < node_height(n->right->left))
				{
					n->right = this->rotate_right(n->right);
					n->right->parent = n;
				}
				return this->rotate_left(n);
			}
			return n;
		}

		static Node *clone_subtree(Node *src, Node *parent)
		{
			Node *copy;

			if (src == nullptr) return nullptr;
			copy = new Node(src->key, src->value);
			copy->parent = parent;
			copy->left = clone_subtree(src->left, copy);
			copy->right = clone_subtree(src->right, copy);
			copy->height = src->height;
			copy->size = src->size;
			return copy;
		}

		Node *find_node(const Key &key) const
		{
			Node *n = this->root;

			while (n != nullptr)
			{
				if (this->comp(key, n->key))
				{
					n = n->left;
				}
				else if (this->comp(n->key, key))
				{
					n = n->right;
				}
				else
				{
					return n;
				}
			}
			return nullptr;
		}

		Node *insert_rec(Node *n, Node *parent, const Key &key, const Value &value, bool &inserted)
		{
			if (n == nullptr)
			{
				inserted = true;
				return new Node(key, value);
			}
			if (this->comp(key, n->key))
			{
				n->left = this->insert_rec(n->left, n, key, value, inserted);
				if (!inserted) return n;
				if (n->left != nullptr) n->left->parent = n;
			}
			else if (this->comp(n->key, key))
			{
				n->right = this->insert_rec(n->right, n, key, value, inserted);
				if (!inserted) return n;
				if (n->right != nullptr) n->right->parent = n;
			}
			else
			{
				inserted = false;
				return n;
			}
			return this->rebalance(n);
		}

		Node *insert_move_rec(Node *n, Node *parent, Key &key, Value &value, bool &inserted)
		{
			if (n == nullptr)
			{
				inserted = true;
				return new Node(std::move(key), std::move(value));
			}
			if (this->comp(key, n->key))
			{
				n->left = this->insert_move_rec(n->left, n, key, value, inserted);
				if (!inserted) return n;
				if (n->left != nullptr) n->left->parent = n;
			}
			else if (this->comp(n->key, key))
			{
				n->right = this->insert_move_rec(n->right, n, key, value, inserted);
				if (!inserted) return n;
				if (n->right != nullptr) n->right->parent = n;
			}
			else
			{
				inserted = false;
				return n;
			}
			return this->rebalance(n);
		}

		Node *insert_or_assign_rec(Node *n, Node *parent, const Key &key, const Value &value, bool &inserted)
		{
			if (n == nullptr)
			{
				inserted = true;
				return new Node(key, value);
			}
			if (this->comp(key, n->key))
			{
				n->left = this->insert_or_assign_rec(n->left, n, key, value, inserted);
				if (!inserted) return n;
				if (n->left != nullptr) n->left->parent = n;
			}
			else if (this->comp(n->key, key))
			{
				n->right = this->insert_or_assign_rec(n->right, n, key, value, inserted);
				if (!inserted) return n;
				if (n->right != nullptr) n->right->parent = n;
			}
			else
			{
				inserted = false;
				n->value = value;
				return n;
			}
			return this->rebalance(n);
		}

		Node *insert_or_assign_move_rec(Node *n, Node *parent, Key &key, Value &value, bool &inserted)
		{
			if (n == nullptr)
			{
				inserted = true;
				return new Node(std::move(key), std::move(value));
			}
			if (this->comp(key, n->key))
			{
				n->left = this->insert_or_assign_move_rec(n->left, n, key, value, inserted);
				if (!inserted) return n;
				if (n->left != nullptr) n->left->parent = n;
			}
			else if (this->comp(n->key, key))
			{
				n->right = this->insert_or_assign_move_rec(n->right, n, key, value, inserted);
				if (!inserted) return n;
				if (n->right != nullptr) n->right->parent = n;
			}
			else
			{
				inserted = false;
				n->value = std::move(value);
				return n;
			}
			return this->rebalance(n);
		}

		Node *erase_min(Node *n, Node *&min_node)
		{
			Node *result;

			if (n->left == nullptr)
			{
				min_node = n;
				result = n->right;
				n->right = nullptr;
				n->parent = nullptr;
				return result;
			}
			n->left = this->erase_min(n->left, min_node);
			if (n->left != nullptr) n->left->parent = n;
			return this->rebalance(n);
		}

		Node *erase_rec(Node *n, const Key &key, bool &erased)
		{
			if (n == nullptr)
			{
				erased = false;
				return nullptr;
			}
			if (this->comp(key, n->key))
			{
				n->left = this->erase_rec(n->left, key, erased);
				if (!erased) return n;
				if (n->left != nullptr) n->left->parent = n;
				return this->rebalance(n);
			}
			if (this->comp(n->key, key))
			{
				n->right = this->erase_rec(n->right, key, erased);
				if (!erased) return n;
				if (n->right != nullptr) n->right->parent = n;
				return this->rebalance(n);
			}
			erased = true;
			if (n->left == nullptr)
			{
				Node *r = n->right;

				if (r != nullptr) r->parent = n->parent;
				delete n;
				return r;
			}
			if (n->right == nullptr)
			{
				Node *l = n->left;

				l->parent = n->parent;
				delete n;
				return l;
			}
			{
				Node *succ = nullptr;
				Node *new_right = this->erase_min(n->right, succ);
				Node *new_root;

				succ->left = n->left;
				if (succ->left != nullptr) succ->left->parent = succ;
				succ->right = new_right;
				if (succ->right != nullptr) succ->right->parent = succ;
				succ->parent = n->parent;
				delete n;
				new_root = this->rebalance(succ);
				return new_root;
			}
		}
	};

	// ------------------------------------------------------------------
	// Runtime payload map (G9): ordered map from tree_payload keys to
	// tree_payload values, backed by Ctree_map<tree_payload, tree_payload,
	// Ctree_payload_map_key_less>.
	//
	// Default key order is tree_payload's canonical total order (numeric
	// cross-type equality/order, Udata bridged; custom via ops compare;
	// pointer/object by address). A custom comparator can be supplied for
	// semantic key order (e.g. Object name or custom struct fields); compare
	// must be a strict weak ordering and return 0 for equivalent keys.
	// Keys/values are independent owned payload copies (owned custom payloads
	// clone on copy; borrowed raw pointers stay borrowed). Stored payloads are
	// copied into the map on insert and returned by copy from queries; find_value
	// returns a pointer valid until the next mutation/clear.
	// ------------------------------------------------------------------
	typedef int (*tree_payload_key_cmp)(const tree_payload &a, const tree_payload &b, void *ctx);

	struct Ctree_payload_map_key_less
	{
		tree_payload_key_cmp cmp;
		void *ctx;

		Ctree_payload_map_key_less() : cmp(nullptr), ctx(nullptr) {}
		Ctree_payload_map_key_less(tree_payload_key_cmp c, void *x) : cmp(c), ctx(x) {}
		bool operator () (const tree_payload &a, const tree_payload &b) const
		{
			if (this->cmp != nullptr) return this->cmp(a, b, this->ctx) < 0;
			return a.compare(b) < 0;
		}
	};

	class Ctree_payload_map : public Object
	{
	public:
		typedef Ctree_map<tree_payload, tree_payload, Ctree_payload_map_key_less> map_type;

		Ctree_payload_map();
		explicit Ctree_payload_map(tree_payload_key_cmp cmp, void *ctx = nullptr);
		Ctree_payload_map(const Ctree_payload_map &other);
		Ctree_payload_map(Ctree_payload_map &&other);
		Ctree_payload_map &operator = (const Ctree_payload_map &other);
		Ctree_payload_map &operator = (Ctree_payload_map &&other);
		~Ctree_payload_map();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_payload_map); }

		tree_payload_key_cmp key_comparator() const;
		void *key_comparator_ctx() const;

		bool insert(const tree_payload &key, const tree_payload &value);
		bool insert(tree_payload &&key, tree_payload &&value);
		bool insert_or_assign(const tree_payload &key, const tree_payload &value);
		bool insert_or_assign(tree_payload &&key, tree_payload &&value);
		bool erase(const tree_payload &key);
		bool contains(const tree_payload &key) const;
		// Copies the mapped value into out; false when key is absent. Named
		// get_value to avoid hiding Object::get(void*).
		bool get_value(const tree_payload &key, tree_payload &out) const;
		// Pointer to the mapped value; valid until the next mutation/clear.
		const tree_payload *find_value(const tree_payload &key) const;
		tree_payload *find_value(const tree_payload &key);
		tree_payload &operator [] (const tree_payload &key);
		size_t count(const tree_payload &key) const;
		bool empty() const;
		size_t size() const;
		int height() const;

		bool min(tree_payload &key, tree_payload &value) const;
		bool max(tree_payload &key, tree_payload &value) const;
		bool floor(const tree_payload &key, tree_payload &out_key, tree_payload &out_value) const;
		bool ceil(const tree_payload &key, tree_payload &out_key, tree_payload &out_value) const;
		bool predecessor(const tree_payload &key, tree_payload &out_key, tree_payload &out_value) const;
		bool successor(const tree_payload &key, tree_payload &out_key, tree_payload &out_value) const;
		bool kth(size_t k, tree_payload &out_key, tree_payload &out_value) const;
		size_t rank(const tree_payload &key) const;

		void inorder(std::vector<std::pair<tree_payload, tree_payload> > &out) const;
		void inorder_keys(std::vector<tree_payload> &out) const;
		void inorder_values(std::vector<tree_payload> &out) const;
		bool validate() const;
		void clear();

	private:
		map_type tree;
	};

}

using namespace n_tree_map;

#endif // TREE_MAP_H
