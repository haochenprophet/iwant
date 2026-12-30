#include "tree.h"
#include "tree_action.i"

#include <algorithm>
#include <climits>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <map>
#include <queue>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>

#if WINDOWS_OS
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

int Ctree::my_init(void *p)
{
	this->name = "Ctree";
	this->alias = "tree";
	this->cli_args.clear();
	this->cli_file.clear();
	this->cli_recursive = false;
	return 0;
}

Ctree::Ctree()
{
	this->my_init();
}

Ctree::~Ctree()
{
	this->clear();
}

Ctree::Ctree(const Ctree &other)
{
	std::unordered_set<const tree_node *> seen;

	this->my_init();
	try
	{
		for (tree_list::const_iterator it = other.list.begin(); it != other.list.end(); ++it)
		{
			tree_node *copy;

			if (*it == nullptr || seen.count(*it) != 0) continue;
			copy = this->clone_subtree(*it, seen);
			if (copy != nullptr) this->list.push_back(copy);
		}
	}
	catch (...)
	{
		//Constructor failure: release every node already cloned before rethrowing.
		this->clear();
		throw;
	}
}

void Ctree::swap_state(Ctree &other) noexcept
{
	this->list.swap(other.list);
	this->owned_nodes.swap(other.owned_nodes);
}

Ctree &Ctree::operator = (const Ctree &other)
{
	if (this != &other)
	{
		//Copy-and-swap: if cloning throws, *this keeps its original forest.
		Ctree tmp(other);

		this->swap_state(tmp);
	}
	return *this;
}

tree_node *Ctree::new_node(long long value, const std::string &label)
{
	tree_node *node = new tree_node(value, label);

	try
	{
		this->owned_nodes.insert(this->owned_nodes.end(), node);//hinted O(1) when addresses ascend
	}
	catch (...)
	{
		delete node;
		throw;
	}
	return node;
}

tree_node *Ctree::new_root(long long value, const std::string &label)
{
	tree_node *node = this->new_node(value, label);

	//Freshly allocated root: it cannot already be in list and has no parent, so
	//append directly (add_root() keeps its duplicate scan for external roots).
	this->list.push_back(node);
	return node;
}

tree_node *Ctree::new_child(tree_node *parent, long long value, const std::string &label)
{
	tree_node *node;

	if (parent == nullptr) return nullptr;
	node = this->new_node(value, label);
	try
	{
		if (!parent->add_sub_node(node))
		{
			this->owned_nodes.erase(node);
			delete node;
			return nullptr;
		}
	}
	catch (...)
	{
		this->owned_nodes.erase(node);
		delete node;
		throw;
	}
	return node;
}

tree_node *Ctree::new_node(const tree_payload &payload, const std::string &label)
{
	tree_node *node = new tree_node(payload, label);

	try
	{
		this->owned_nodes.insert(node);
	}
	catch (...)
	{
		delete node;
		throw;
	}
	return node;
}

tree_node *Ctree::new_node(tree_payload &&payload, const std::string &label)
{
	tree_node *node = new tree_node(std::move(payload), label);

	try
	{
		this->owned_nodes.insert(node);
	}
	catch (...)
	{
		delete node;
		throw;
	}
	return node;
}

tree_node *Ctree::new_root(const tree_payload &payload, const std::string &label)
{
	tree_node *node = this->new_node(payload, label);

	this->list.push_back(node);
	return node;
}

tree_node *Ctree::new_root(tree_payload &&payload, const std::string &label)
{
	tree_node *node = this->new_node(std::move(payload), label);

	this->list.push_back(node);
	return node;
}

tree_node *Ctree::new_child(tree_node *parent, const tree_payload &payload, const std::string &label)
{
	tree_node *node;

	if (parent == nullptr) return nullptr;
	node = this->new_node(payload, label);
	try
	{
		if (!parent->add_sub_node(node))
		{
			this->owned_nodes.erase(node);
			delete node;
			return nullptr;
		}
	}
	catch (...)
	{
		this->owned_nodes.erase(node);
		delete node;
		throw;
	}
	return node;
}

tree_node *Ctree::new_child(tree_node *parent, tree_payload &&payload, const std::string &label)
{
	tree_node *node;

	if (parent == nullptr) return nullptr;
	node = this->new_node(std::move(payload), label);
	try
	{
		if (!parent->add_sub_node(node))
		{
			this->owned_nodes.erase(node);
			delete node;
			return nullptr;
		}
	}
	catch (...)
	{
		this->owned_nodes.erase(node);
		delete node;
		throw;
	}
	return node;
}

void Ctree::add_root(tree_node *root)
{
	if (root == nullptr) return;
	if (root->parent != nullptr) root->detach();
	if (this->list.empty())
	{
		this->list.push_back(root);
		return;
	}
	for (tree_list::iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it == root) return;
	}
	this->list.push_back(root);
}

void Ctree::add(tree_node *tree)
{
	this->add_root(tree);
}

bool Ctree::remove_root(tree_node *root, bool destroy)
{
	if (root == nullptr) return false;
	for (tree_list::iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it == root)
		{
			this->list.erase(it);
			root->parent = nullptr;
			if (destroy && this->owned_nodes.count(root) != 0) this->destroy_owned_subtree(root);
			return true;
		}
	}
	return false;
}

bool Ctree::remove_node(tree_node *node, bool destroy)
{
	tree_node *p;
	bool allowed;

	if (node == nullptr) return false;
	//Owned nodes may be detached/deleted wherever they are attached (including a
	//mixed-ownership external parent). External nodes are only removable when
	//they are reachable from this Ctree's forest: never let remove_node mutate a
	//node belonging to a different Ctree.
	allowed = this->owned_nodes.count(node) != 0;
	if (!allowed)
	{
		std::set<const tree_node *> seen;
		const tree_node *root = node;

		while (root->parent != nullptr && seen.count(root) == 0)
		{
			seen.insert(root);
			root = root->parent;
		}
		for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it == root)
			{
				allowed = true;
				break;
			}
		}
	}
	if (!allowed) return false;
	p = node->parent;
	if (p != nullptr)
	{
		if (!p->remove_sub_node(node)) return false;
	}
	else
	{
		bool found = false;
		for (tree_list::iterator it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it == node)
			{
				this->list.erase(it);
				found = true;
				break;
			}
		}
		if (!found) return false;
	}
	if (destroy && this->owned_nodes.count(node) != 0) this->destroy_owned_subtree(node);
	return true;
}

void Ctree::clear()
{
	std::set<tree_node *> external_children;

	//Detach children that are not owned by this tree so they are not left
	//pointing at a soon-to-be-deleted parent.
	for (std::set<tree_node *>::iterator it = this->owned_nodes.begin(); it != this->owned_nodes.end(); ++it)
	{
		tree_node *n = *it;
		if (n == nullptr) continue;
		if (n->parent != nullptr && this->owned_nodes.count(n->parent) == 0)
		{
			//Owned node attached under an external parent: remove it from that
			//parent's child list before it is deleted.
			n->detach();
		}
		for (tree_sub_node::iterator cit = n->sub_node.begin(); cit != n->sub_node.end(); ++cit)
		{
			tree_node *c = (tree_node *)*cit;
			if (c != nullptr && this->owned_nodes.count(c) == 0) external_children.insert(c);
		}
	}
	for (std::set<tree_node *>::iterator it = external_children.begin(); it != external_children.end(); ++it)
	{
		(*it)->parent = nullptr;
	}
	this->list.clear();
	for (std::set<tree_node *>::iterator it = this->owned_nodes.begin(); it != this->owned_nodes.end(); ++it)
	{
		tree_node *n = *it;
		if (n == nullptr) continue;
		n->sub_node.clear();
		n->parent = nullptr;
		delete n;
	}
	this->owned_nodes.clear();
}

bool Ctree::empty() const
{
	return this->list.empty();
}

size_t Ctree::size() const
{
	std::unordered_set<const tree_node *> seen;
	std::vector<const tree_node *> stack;
	size_t count = 0;

	for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it != nullptr) stack.push_back(*it);
	}
	while (!stack.empty())
	{
		const tree_node *n = stack.back();

		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		++count;
		for (tree_sub_node::const_iterator cit = n->sub_node.begin(); cit != n->sub_node.end(); ++cit)
		{
			const tree_node *c = (const tree_node *)*cit;
			if (c != nullptr) stack.push_back(c);
		}
	}
	return count;
}

size_t Ctree::root_count() const
{
	return this->list.size();
}

tree_node *Ctree::root(size_t index) const
{
	size_t i = 0;

	for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it, ++i)
	{
		if (i == index) return *it;
	}
	return nullptr;
}

int Ctree::height() const
{
	int best = 0;
	std::unordered_set<const tree_node *> seen;
	std::vector<std::pair<const tree_node *, int> > stack;

	for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it != nullptr) stack.push_back(std::make_pair(*it, 1));
	}
	while (!stack.empty())
	{
		const tree_node *n = stack.back().first;
		int d = stack.back().second;

		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		if (d > best) best = d;
		for (tree_sub_node::const_iterator cit = n->sub_node.begin(); cit != n->sub_node.end(); ++cit)
		{
			const tree_node *c = (const tree_node *)*cit;
			if (c != nullptr) stack.push_back(std::make_pair(c, d + 1));
		}
	}
	return best;
}

bool Ctree::contains(const tree_node *node) const
{
	if (node == nullptr) return false;
	std::unordered_set<const tree_node *> seen;
	std::vector<const tree_node *> stack;

	for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it != nullptr) stack.push_back(*it);
	}
	while (!stack.empty())
	{
		const tree_node *n = stack.back();

		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		if (n == node) return true;
		seen.insert(n);
		for (tree_sub_node::const_iterator cit = n->sub_node.begin(); cit != n->sub_node.end(); ++cit)
		{
			const tree_node *c = (const tree_node *)*cit;
			if (c != nullptr) stack.push_back(c);
		}
	}
	return false;
}

int Ctree::traversal(Ctree *tree, Ctree_func *tree_func)
{
	Ctree *target = (tree != nullptr) ? tree : this;
	int count = 0;

	for (tree_list::iterator it = target->list.begin(); it != target->list.end(); ++it)
	{
		tree_node *node = *it;
		if (node != nullptr) count += node->traversal(node, tree_func);
	}
	return count;
}

std::vector<tree_node *> Ctree::preorder() const
{
	std::vector<tree_node *> out;
	std::unordered_set<const tree_node *> seen;
	std::vector<const tree_node *> stack;

	for (tree_list::const_reverse_iterator it = this->list.rbegin(); it != this->list.rend(); ++it)
	{
		if (*it != nullptr) stack.push_back(*it);
	}
	while (!stack.empty())
	{
		const tree_node *n = stack.back();

		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		out.push_back(const_cast<tree_node *>(n));
		for (tree_sub_node::const_reverse_iterator cit = n->sub_node.rbegin(); cit != n->sub_node.rend(); ++cit)
		{
			const tree_node *c = (const tree_node *)*cit;
			if (c != nullptr) stack.push_back(c);
		}
	}
	return out;
}

std::vector<tree_node *> Ctree::postorder() const
{
	std::vector<tree_node *> out;
	std::unordered_set<const tree_node *> seen;
	std::vector<std::pair<const tree_node *, bool> > stack;

	for (tree_list::const_reverse_iterator it = this->list.rbegin(); it != this->list.rend(); ++it)
	{
		if (*it != nullptr) stack.push_back(std::make_pair(*it, false));
	}
	while (!stack.empty())
	{
		const tree_node *n = stack.back().first;
		bool expanded = stack.back().second;

		stack.pop_back();
		if (n == nullptr) continue;
		if (!expanded)
		{
			if (seen.count(n) != 0) continue;
			seen.insert(n);
			stack.push_back(std::make_pair(n, true));
			for (int i = (int)n->sub_node.size() - 1; i >= 0; --i)
			{
				const tree_node *c = static_cast<const tree_node *>(n->child((size_t)i));
				if (c != nullptr) stack.push_back(std::make_pair(c, false));
			}
		}
		else
		{
			out.push_back(const_cast<tree_node *>(n));
		}
	}
	return out;
}

std::vector<tree_node *> Ctree::level_order() const
{
	std::vector<tree_node *> out;
	std::queue<const tree_node *> q;
	std::unordered_set<const tree_node *> seen;

	for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it != nullptr && seen.insert(*it).second) q.push(*it);
	}
	while (!q.empty())
	{
		const tree_node *n = q.front();

		q.pop();
		out.push_back(const_cast<tree_node *>(n));
		for (tree_sub_node::const_iterator cit = n->sub_node.begin(); cit != n->sub_node.end(); ++cit)
		{
			const tree_node *c = (const tree_node *)*cit;
			if (c == nullptr || seen.count(c) != 0) continue;
			seen.insert(c);
			q.push(c);
		}
	}
	return out;
}

//Deep-clone one root subtree. `seen` is shared across the whole forest copy and
//records source nodes already cloned: cycles and shared/DAG nodes are cloned on
//their first occurrence and skipped afterwards (the same cycle/shared safety
//used by Ctree traversal/size/generic algorithms). New nodes are inserted into
//owned_nodes right after allocation so a later allocation/copy failure can be
//cleaned up by the caller's clear().
tree_node *Ctree::clone_subtree(const tree_node *src, std::unordered_set<const tree_node *> &seen)
{
	tree_node *root;
	std::vector<std::pair<const tree_node *, tree_node *> > stack;

	if (src == nullptr || seen.count(src) != 0) return nullptr;
	root = new tree_node(src->value, src->label, src->type, src->property);
	try
	{
		this->owned_nodes.insert(this->owned_nodes.end(), root);
	}
	catch (...)
	{
		delete root;
		throw;
	}
	root->data = src->data;
	root->payload = src->payload;
	seen.insert(src);
	stack.push_back(std::make_pair(src, root));
	while (!stack.empty())
	{
		const tree_node *sn = stack.back().first;
		tree_node *dn = stack.back().second;

		stack.pop_back();
		{
			std::vector<std::pair<const tree_node *, tree_node *> > children;
			size_t ci;

			for (tree_sub_node::const_iterator cit = sn->sub_node.begin(); cit != sn->sub_node.end(); ++cit)
			{
				const tree_node *sc = (const tree_node *)*cit;
				tree_node *dc;

				if (sc == nullptr || seen.count(sc) != 0) continue;
				dc = new tree_node(sc->value, sc->label, sc->type, sc->property);
				try
				{
					this->owned_nodes.insert(this->owned_nodes.end(), dc);
				}
				catch (...)
				{
					delete dc;
					throw;
				}
				dc->data = sc->data;
				dc->payload = sc->payload;
				if (!dn->add_sub_node(dc))
				{
					this->owned_nodes.erase(dc);
					delete dc;
					continue;
				}
				seen.insert(sc);
				children.push_back(std::make_pair(sc, dc));
			}
			//Push in reverse so the stack visits children in preorder (first
			//occurrence of a shared/DAG node follows forward child order).
			for (ci = children.size(); ci > 0; --ci)
			{
				stack.push_back(children[ci - 1]);
			}
		}
	}
	return root;
}

void Ctree::destroy_owned_subtree(tree_node *node)
{
	std::vector<tree_node *> stack;
	std::vector<tree_node *> all;
	std::unordered_set<tree_node *> seen;
	std::unordered_set<tree_node *> external_children;

	if (node == nullptr) return;
	stack.push_back(node);
	while (!stack.empty())
	{
		tree_node *n = stack.back();

		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		all.push_back(n);
		for (tree_sub_node::iterator cit = n->sub_node.begin(); cit != n->sub_node.end(); ++cit)
		{
			tree_node *c = (tree_node *)*cit;
			if (c == nullptr) continue;
			if (this->owned_nodes.count(c) != 0) stack.push_back(c);
			else external_children.insert(c);
		}
	}
	for (std::unordered_set<tree_node *>::iterator it = external_children.begin(); it != external_children.end(); ++it)
	{
		(*it)->parent = nullptr;
	}
	for (size_t i = 0; i < all.size(); ++i)
	{
		tree_node *n = all[i];

		if (this->owned_nodes.count(n) == 0) continue;
		n->sub_node.clear();
		n->parent = nullptr;
		this->owned_nodes.erase(n);
		delete n;
	}
}


// ---------------------------------------------------------------------------
// Command surface: six-step deal_cmd + BITn action table (tree_action.i).
// The command object is Ctree itself; an invocation uses a local Ctree_db
// (loaded from --file when present, saved back after mutations) and local
// temporary Ctree containers for codec conversion.  The container members of
// this object are not touched by CLI actions.
// ---------------------------------------------------------------------------

static void tree_cli_error(const std::string &msg)
{
	printf("error: %s\n", msg.c_str());
}

// Built-in CLI custom payload type `point`: text "x,y", hex token on the wire
// (`custom.point <hex>`), owned allocations for decoded values.
struct CliPoint
{
	int x;
	int y;
};

static int tree_cli_point_compare(const void *a, size_t asize, const void *b, size_t bsize)
{
	const CliPoint *pa = (const CliPoint *)a;
	const CliPoint *pb = (const CliPoint *)b;

	if (asize != sizeof(CliPoint) || bsize != sizeof(CliPoint) || pa == nullptr || pb == nullptr)
	{
		return 0;
	}
	if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
	if (pa->y != pb->y) return (pa->y < pb->y) ? -1 : 1;
	return 0;
}

static bool tree_cli_point_equal(const void *a, size_t asize, const void *b, size_t bsize)
{
	return tree_cli_point_compare(a, asize, b, bsize) == 0;
}

static unsigned long long tree_cli_point_hash(const void *a, size_t asize)
{
	const CliPoint *p = (const CliPoint *)a;

	if (asize != sizeof(CliPoint) || p == nullptr) return 0;
	return tree_payload::hash_combine((unsigned long long)(unsigned int)p->x,
		(unsigned long long)(unsigned int)p->y);
}

static bool tree_cli_point_text(const void *a, size_t asize, std::string &out)
{
	const CliPoint *p = (const CliPoint *)a;
	char buf[64];
	int n;

	if (asize != sizeof(CliPoint) || p == nullptr) return false;
	n = snprintf(buf, sizeof(buf), "%d,%d", p->x, p->y);
	if (n <= 0) return false;
	out.assign(buf, (size_t)n);
	return true;
}

//Strict signed 32-bit decimal coordinate: optional '-', digits only, range
//[INT_MIN, INT_MAX], no whitespace/plus/trailing bytes. Used with the text
//length (never NUL-terminated assumptions) so embedded NUL bytes are rejected.
static bool tree_cli_parse_point_coord(const std::string &text, size_t &pos, int &out)
{
	size_t start = pos;
	size_t digits;
	std::string token;
	char *end = nullptr;
	long long v;

	if (pos < text.size() && text[pos] == '-') ++pos;
	digits = pos;
	while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
	if (pos == digits) return false;
	if (pos - digits > 19) return false;
	token.assign(text, start, pos - start);
	errno = 0;
	v = strtoll(token.c_str(), &end, 10);
	if (errno == ERANGE || end != token.c_str() + token.size()) return false;
	if (v < (long long)INT_MIN || v > (long long)INT_MAX) return false;
	out = (int)v;
	return true;
}

static bool tree_cli_point_from_text(const std::string &text, void **out, size_t &out_size)
{
	size_t pos = 0;
	int x = 0;
	int y = 0;

	if (out == nullptr) return false;
	if (!tree_cli_parse_point_coord(text, pos, x)) return false;
	if (pos >= text.size() || text[pos] != ',') return false;
	++pos;
	if (!tree_cli_parse_point_coord(text, pos, y)) return false;
	if (pos != text.size()) return false;
	{
		CliPoint *p = new CliPoint();

		p->x = x;
		p->y = y;
		*out = p;
		out_size = sizeof(CliPoint);
	}
	return true;
}

static void *tree_cli_point_clone(const void *a, size_t asize)
{
	const CliPoint *p = (const CliPoint *)a;

	if (asize != sizeof(CliPoint) || p == nullptr) return nullptr;
	{
		CliPoint *copy = new CliPoint();

		copy->x = p->x;
		copy->y = p->y;
		return copy;
	}
}

static void tree_cli_point_destroy(void *a, size_t asize)
{
	(void)asize;
	delete (CliPoint *)a;
}

static const tree_payload_ops tree_cli_point_ops = {
	"point",
	tree_cli_point_compare,
	tree_cli_point_equal,
	tree_cli_point_hash,
	tree_cli_point_text,
	tree_cli_point_from_text,
	tree_cli_point_clone,
	tree_cli_point_destroy
};

// Registry used by every CLI payload operation (set/find payload, DB load,
// codec v2 decode). Only `point` is registered by default; other custom tags
// require the C++ API with an application registry.
static tree_payload_registry &tree_cli_payload_registry()
{
	static tree_payload_registry registry;

	if (registry.find("point") == nullptr) registry.add(&tree_cli_point_ops);
	return registry;
}

static void tree_cli_usage()
{
	printf("usage: tree_cli <action> [args] [--file <db>] [--recursive]\n");
	printf("  --file <path> : load tree-db before the action and save after mutations\n");
	printf("                  (a missing file starts as an empty database)\n");
	printf("  --recursive   : remove the whole subtree (remove action only)\n");
	printf("examples:\n");
	printf("  tree_cli add-root 10 \"root label\" --file tree.db\n");
	printf("  tree_cli add-child 1 20 child --file tree.db\n");
	printf("  tree_cli get 2 --file tree.db\n");
	printf("  tree_cli path 2 --file tree.db\n");
	printf("  tree_cli set-payload 2 i64 42 --file tree.db\n");
	printf("  tree_cli find-payload i64 42 --file tree.db\n");
	printf("  tree_cli to-codec out.tree --file tree.db   (auto v1/v2)\n");
	printf("  tree_cli from-codec out.tree --file copy.db\n");
}

static bool tree_cli_parse_ll(const std::string &s, long long &out)
{
	char *end = nullptr;
	long long v;
	size_t i = 0;

	if (s.empty()) return false;
	if (s[0] == '-')
	{
		if (s.size() < 2) return false;
		i = 1;
	}
	if (s[i] < '0' || s[i] > '9') return false;
	for (; i < s.size(); ++i)
	{
		if (s[i] < '0' || s[i] > '9') return false;
	}
	errno = 0;
	v = strtoll(s.c_str(), &end, 10);
	if (errno == ERANGE || end != s.c_str() + s.size()) return false;
	out = v;
	return true;
}

static bool tree_cli_parse_int(const std::string &s, int &out)
{
	long long v;

	if (!tree_cli_parse_ll(s, v)) return false;
	if (v < (long long)INT_MIN || v > (long long)INT_MAX) return false;
	out = (int)v;
	return true;
}

static bool tree_cli_parse_id(const std::string &s, long long &out)
{
	if (!tree_cli_parse_ll(s, out)) return false;
	return out > 0;
}

static std::string tree_cli_hex_label(const std::string &label)
{
	static const char digits[] = "0123456789abcdef";
	std::string out;

	if (label.empty()) return "-";
	out.reserve(label.size() * 2);
	for (size_t i = 0; i < label.size(); ++i)
	{
		unsigned char c = (unsigned char)label[i];

		out.push_back(digits[(c >> 4) & 0x0f]);
		out.push_back(digits[c & 0x0f]);
	}
	return out;
}

static void tree_cli_print_ids(const std::vector<long long> &ids)
{
	for (size_t i = 0; i < ids.size(); ++i)
	{
		if (i != 0) printf(" ");
		printf("%lld", ids[i]);
	}
	printf("\n");
}

// Missing --file is an empty database; an existing unreadable/corrupt file is
// an error.  No --file keeps the database in memory only.
static bool tree_cli_load_db(Ctree_db &db, const std::string &path, std::string &err)
{
	FILE *probe;

	if (path.empty()) return true;
	errno = 0;
	probe = fopen(path.c_str(), "rb");
	if (probe == nullptr)
	{
		if (errno == ENOENT) return true;
		err = "cannot open database file: " + path;
		return false;
	}
	fclose(probe);
	return db.load_file(path, &err, &tree_cli_payload_registry());
}

static bool tree_cli_save_db(Ctree_db &db, const std::string &path, std::string &err)
{
	if (path.empty()) return true;
	return db.save_file(path, &err);
}

static bool tree_cli_write_all(FILE *f, const char *data, size_t size)
{
	size_t offset = 0;

	while (offset < size)
	{
		size_t put = fwrite(data + offset, 1, size - offset, f);

		if (put == 0)
		{
			if (ferror(f) && errno == EINTR)
			{
				clearerr(f);
				continue;
			}
			return false;
		}
		offset += put;
	}
	return true;
}

static std::string tree_cli_temp_path(const std::string &path, int attempt)
{
	char suffix[64];
	unsigned long long pid =
#if WINDOWS_OS
		(unsigned long long)(unsigned int)_getpid();
#else
		(unsigned long long)(unsigned int)getpid();
#endif

	snprintf(suffix, sizeof(suffix), ".tmp.%llu.%d", pid, attempt);
	return path + suffix;
}

static FILE *tree_cli_open_exclusive_temp(const std::string &temp, int &code)
{
	int fd;
	FILE *f;

	code = 0;
#if WINDOWS_OS
	fd = _open(temp.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY,
		_S_IREAD | _S_IWRITE);
#else
	fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
#endif
	if (fd < 0)
	{
		code = errno;
		return nullptr;
	}
#if WINDOWS_OS
	f = _fdopen(fd, "wb");
#else
	f = fdopen(fd, "wb");
#endif
	if (f == nullptr)
	{
		code = errno;
#if WINDOWS_OS
		_close(fd);
#else
		close(fd);
#endif
		std::remove(temp.c_str());
	}
	return f;
}

//Atomic text write: serialize output is already in memory; write it to an
//exclusive same-directory temp file, flush/fsync/close, then rename over the
//target. Symlinks at the target path are replaced rather than followed and a
//failed write never truncates an existing target.
static bool tree_cli_write_text(const std::string &path, const std::string &text, std::string &err)
{
	std::string temp;
	FILE *f = nullptr;
	int attempt;
	int code = 0;
	int sync_rc;

	if (path.empty())
	{
		err = "empty output path";
		return false;
	}
	for (attempt = 0; attempt < 128; ++attempt)
	{
		temp = tree_cli_temp_path(path, attempt);
		f = tree_cli_open_exclusive_temp(temp, code);
		if (f != nullptr) break;
		if (code != EEXIST)
		{
			err = "cannot open output file: " + path;
			return false;
		}
	}
	if (f == nullptr)
	{
		err = "cannot open output file: " + path;
		return false;
	}
	if (!tree_cli_write_all(f, text.data(), text.size()))
	{
		code = errno;
		fclose(f);
		std::remove(temp.c_str());
		err = "write failed: " + path;
		return false;
	}
	if (fflush(f) != 0)
	{
		code = errno;
		fclose(f);
		std::remove(temp.c_str());
		err = "write failed: " + path;
		return false;
	}
#if WINDOWS_OS
	sync_rc = _commit(_fileno(f));
#else
	sync_rc = fsync(fileno(f));
#endif
	if (sync_rc != 0)
	{
		code = errno;
		fclose(f);
		std::remove(temp.c_str());
		err = "write failed: " + path;
		return false;
	}
	if (fclose(f) != 0)
	{
		code = errno;
		std::remove(temp.c_str());
		err = "write failed: " + path;
		return false;
	}
#if WINDOWS_OS
	if (!MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		std::remove(temp.c_str());
		err = "write failed: " + path;
		return false;
	}
#else
	if (std::rename(temp.c_str(), path.c_str()) != 0)
	{
		code = errno;
		std::remove(temp.c_str());
		err = "write failed: " + path;
		return false;
	}
#endif
	(void)code;
	return true;
}

static bool tree_cli_read_text(const std::string &path, std::string &out, std::string &err)
{
	FILE *f;
	char buf[65536];
	const size_t cap = 256u * 1024u * 1024u;
	bool ok = true;

	out.clear();
	if (path.empty())
	{
		err = "empty input path";
		return false;
	}
	f = fopen(path.c_str(), "rb");
	if (f == nullptr)
	{
		err = "cannot open input file: " + path;
		return false;
	}
	for (;;)
	{
		size_t n = fread(buf, 1, sizeof(buf), f);

		if (n > 0)
		{
			if (out.size() + n > cap)
			{
				err = "file too large: " + path;
				ok = false;
				break;
			}
			out.append(buf, n);
		}
		if (n < sizeof(buf))
		{
			if (ferror(f))
			{
				err = "read failed: " + path;
				ok = false;
			}
			break;
		}
	}
	if (fclose(f) != 0 && ok)
	{
		err = "close failed: " + path;
		ok = false;
	}
	return ok;
}

// Convert a Ctree_db forest into a temporary Ctree, preserving root/child
// order, legacy fields and generic payloads (node ids are not preserved).
static bool tree_cli_db_to_ctree(const Ctree_db &db, Ctree &out, std::string &err,
	std::map<long long, tree_node *> *id_map = nullptr)
{
	std::vector<long long> roots;
	std::map<long long, tree_node *> map;

	out.clear();
	if (!db.roots(roots))
	{
		err = "cannot read roots";
		return false;
	}
	for (size_t ri = 0; ri < roots.size(); ++ri)
	{
		std::vector<long long> ids;

		if (!db.subtree(roots[ri], ids))
		{
			err = "cannot read subtree";
			return false;
		}
		for (size_t i = 0; i < ids.size(); ++i)
		{
			long long id = ids[i];
			Ctree_db_node rec;
			tree_node *node = nullptr;

			if (!db.get_node(id, rec))
			{
				err = "cannot read node";
				return false;
			}
			if (rec.parent == 0)
			{
				node = rec.payload.is_none() ? out.new_root(rec.value, rec.label) :
					out.new_root(rec.payload, rec.label);
			}
			else
			{
				std::map<long long, tree_node *>::iterator it = map.find(rec.parent);

				if (it == map.end())
				{
					err = "missing parent while converting";
					return false;
				}
				node = rec.payload.is_none() ? out.new_child(it->second, rec.value, rec.label) :
					out.new_child(it->second, rec.payload, rec.label);
			}
			if (node == nullptr)
			{
				err = "cannot allocate tree node";
				return false;
			}
			node->value = rec.value;
			node->type = rec.type;
			node->property = rec.property;
			map[id] = node;
			if (id_map != nullptr) (*id_map)[id] = node;
		}
	}
	return true;
}

static long long tree_cli_lookup_id(const std::map<long long, tree_node *> &id_map,
	const tree_node *node)
{
	for (std::map<long long, tree_node *>::const_iterator it = id_map.begin();
		it != id_map.end(); ++it)
	{
		if (it->second == node) return it->first;
	}
	return -1;
}

template <typename Tree>
static bool tree_cli_demo_ordered(Tree &tree)
{
	const long long keys[] = {5, 2, 8, 1, 3};
	const long long want[] = {1, 3, 5, 8};
	std::vector<long long> out;

	for (int i = 0; i < 5; ++i)
	{
		if (!tree.insert(keys[i])) return false;
	}
	if (tree.size() != 5 || !tree.contains(3) || !tree.validate()) return false;
	if (!tree.erase(2) || tree.size() != 4 || tree.contains(2)) return false;
	tree.inorder(out);
	if (out.size() != 4) return false;
	for (int i = 0; i < 4; ++i)
	{
		if (out[(size_t)i] != want[i]) return false;
	}
	return tree.validate();
}

static bool tree_cli_demo()
{
	bool ok = true;
	int checks = 0;
	bool ordered_ok = true;
	bool containers_ok = true;
	bool algorithms_ok = true;
	bool storage_ok = true;

	{
		Ctree_bst bst;
		Ctree_avl avl;
		Ctree_rb rb;
		Ctree_btree btree(3);
		Ctree_bplus bplus(3);
		Ctree_treap treap;
		Ctree_splay splay;

		if (!tree_cli_demo_ordered(bst)) ordered_ok = false;
		if (!tree_cli_demo_ordered(avl)) ordered_ok = false;
		if (!tree_cli_demo_ordered(rb)) ordered_ok = false;
		if (!tree_cli_demo_ordered(btree)) ordered_ok = false;
		if (!tree_cli_demo_ordered(bplus)) ordered_ok = false;
		if (!tree_cli_demo_ordered(treap)) ordered_ok = false;
		if (!tree_cli_demo_ordered(splay)) ordered_ok = false;
	}
	if (ordered_ok) checks += 7; else ok = false;
	printf("demo: ordered trees %s (bst avl rb btree bplus treap splay)\n", ordered_ok ? "ok" : "FAIL");

	{
		Ctree_heap heap;
		long long top = 0;
		std::vector<long long> values;
		std::vector<long long> sorted;

		heap.push(3);
		heap.push(1);
		heap.push(2);
		values.push_back(3);
		values.push_back(1);
		values.push_back(2);
		sorted = Ctree_heap::heap_sort(values, true);
		if (!heap.top(top) || top != 1 || !heap.validate() || sorted.size() != 3 ||
			sorted[0] != 1 || sorted[1] != 2 || sorted[2] != 3) containers_ok = false;
	}
	{
		Ctree_trie trie;

		if (!trie.insert("tree") || !trie.insert("trie") || !trie.insert("to") ||
			!trie.contains("trie") || !trie.starts_with("tr") || trie.count() != 3 ||
			!trie.erase("to") || trie.count() != 2) containers_ok = false;
	}
	{
		Ctree_segment seg;
		std::vector<long long> values;
		long long out = 0;

		for (int i = 1; i <= 5; ++i) values.push_back((long long)i);
		seg.build(values);
		if (!seg.range_add(1, 3, 10) || !seg.range_sum(0, 4, out) || out != 45 ||
			!seg.range_min(0, 4, out) || out != 1 || !seg.range_max(0, 4, out) || out != 14)
			containers_ok = false;
	}
	{
		Ctree_fenwick fenwick;
		std::vector<long long> values;

		for (int i = 1; i <= 4; ++i) values.push_back((long long)i);
		fenwick.build(values);
		{
			long long out = 0;

			if (!fenwick.range_sum(1, 3, out) || out != 9 || fenwick.lower_bound(7) != 3)
				containers_ok = false;
		}
	}
	{
		Ctree_union_find uf(4);

		if (!uf.unite(0, 1) || !uf.unite(2, 3) || !uf.connected(0, 1) ||
			!uf.unite(1, 2) || uf.count() != 1) containers_ok = false;
	}
	{
		Ctree_leftist lh;
		Ctree_leftist lh2;
		Ctree_skew sh;
		Ctree_skew sh2;
		long long top = 0;

		lh.push(3);
		lh.push(1);
		lh.push(2);
		lh2.push(4);
		lh2.push(0);
		sh.push(3);
		sh.push(1);
		sh.push(2);
		sh2.push(4);
		sh2.push(0);
		if (!lh.top(top) || top != 1 || !lh.merge(lh2) || !lh2.empty() ||
			!lh.pop(top) || top != 0 || !lh.validate()) containers_ok = false;
		if (!sh.top(top) || top != 1 || !sh.merge(sh2) || !sh2.empty() ||
			!sh.pop(top) || top != 0 || !sh.validate()) containers_ok = false;
	}
	if (containers_ok) checks += 7; else ok = false;
	printf("demo: containers %s (heap trie segment fenwick union-find leftist skew)\n",
		containers_ok ? "ok" : "FAIL");

	{
		Ctree c;
		tree_node *r = c.new_root(1, "r");
		tree_node *a = c.new_child(r, 2, "a");
		tree_node *b = c.new_child(r, 3, "b");
		tree_node *cc = c.new_child(r, 4, "c");
		tree_node *d = c.new_child(a, 5, "d");
		tree_node *e = c.new_child(a, 6, "e");
		tree_node *f = c.new_child(cc, 7, "f");
		tree_node *g = c.new_child(e, 8, "g");
		long long lca_value = 0;
		int dist = -1;
		long long hld_sum = 0;
		long long lct_sum = 0;
		bool lct_linked = true;
		Ctree_lct lct;

		{
			Ctree_lca idx(r);
			tree_node *l = idx.lca(d, f);

			if (l != nullptr) lca_value = l->value;
			dist = idx.distance(d, f);
			if (lca_value != 1 || dist != 4) algorithms_ok = false;
		}
		{
			Ctree_hld hld(r);

			if (!hld.path_sum(d, g, hld_sum) || hld_sum != 21) algorithms_ok = false;
		}
		if (!lct.link(a, r) || !lct.link(b, r) || !lct.link(cc, r) || !lct.link(d, a) ||
			!lct.link(e, a) || !lct.link(f, cc) || !lct.link(g, e)) lct_linked = false;
		if (!lct_linked || !lct.path_sum(g, d, lct_sum) || lct_sum != 21) algorithms_ok = false;
		if (algorithms_ok) checks += 5; else ok = false;
		printf("demo: algorithms %s (lca=%lld distance=%d hld_sum=%lld lct_sum=%lld)\n",
			algorithms_ok ? "ok" : "FAIL", lca_value, dist, hld_sum, lct_sum);
	}

	{
		Ctree_db db;
		long long root = db.add_root(10, "root");
		long long child = db.add_child(root, 20, "child");
		bool db_ok = root == 1 && child == 2 && db.size() == 2 && db.validate();
		std::string text;
		Ctree_db db2;
		bool db_rt = db.serialize(text) && db2.deserialize(text) && db2.size() == 2 &&
			db2.child_count(root) == 1;
		Ctree tmp;
		std::string err;
		std::string codec_text;
		Ctree tmp2;
		bool codec_rt = tree_cli_db_to_ctree(db, tmp, err) &&
			Ctree_codec::encode(tmp, codec_text) && Ctree_codec::decode(codec_text, tmp2) &&
			tmp2.size() == 2;
		bool storage_check = db_ok && db_rt && codec_rt && db.validate();

		if (storage_check) checks += 4; else ok = false;
		storage_ok = storage_check;
		printf("demo: storage %s (db=2 codec=2)\n", storage_ok ? "ok" : "FAIL");
	}

	if (ok && checks == 23)
	{
		printf("demo=ok checks=%d\n", checks);
		return true;
	}
	printf("demo=FAIL checks=%d\n", checks);
	return false;
}

// Convert a Ctree forest into a fresh Ctree_db (ids assigned in preorder).
static bool tree_cli_ctree_to_db(const Ctree &tree, Ctree_db &db, std::string &err)
{
	std::vector<long long> root_ids;

	db.clear();
	for (size_t ri = 0; ri < tree.root_count(); ++ri)
	{
		const tree_node *root = tree.root(ri);
		long long id;

		if (root == nullptr)
		{
			err = "null root while converting";
			return false;
		}
		id = root->payload.is_none() ? db.add_root(root->value, root->label, root->type, root->property) :
			db.add_root(root->payload, root->label, root->type, root->property);
		if (id < 0)
		{
			err = "cannot add root while converting";
			return false;
		}
		if (!root->payload.is_none() && root->value != 0) db.set_value(id, root->value);
		root_ids.push_back(id);
	}
	for (size_t ri = 0; ri < root_ids.size(); ++ri)
	{
		const tree_node *root = tree.root(ri);
		std::vector<std::pair<const tree_node *, long long> > stack;

		stack.push_back(std::make_pair(root, root_ids[ri]));
		while (!stack.empty())
		{
			const tree_node *n = stack.back().first;
			long long nid = stack.back().second;

			stack.pop_back();
			for (size_t ci = 0; ci < n->sub_node_count(); ++ci)
			{
				const tree_node *c = n->child(ci);
				long long cid;

				if (c == nullptr)
				{
					err = "null child while converting";
					return false;
				}
				cid = c->payload.is_none() ? db.add_child(nid, c->value, c->label, c->type, c->property) :
					db.add_child(nid, c->payload, c->label, c->type, c->property);
				if (cid < 0)
				{
					err = "cannot add child while converting";
					return false;
				}
				if (!c->payload.is_none() && c->value != 0) db.set_value(cid, c->value);
				stack.push_back(std::make_pair(c, cid));
			}
		}
	}
	return true;
}

static bool tree_cli_ctree_has_payload(const Ctree &tree)
{
	for (size_t ri = 0; ri < tree.root_count(); ++ri)
	{
		const tree_node *root = tree.root(ri);
		std::vector<const tree_node *> stack;

		if (root == nullptr) continue;
		stack.push_back(root);
		while (!stack.empty())
		{
			const tree_node *n = stack.back();

			stack.pop_back();
			if (!n->payload.is_none()) return true;
			for (size_t ci = 0; ci < n->sub_node_count(); ++ci)
			{
				if (n->child(ci) != nullptr) stack.push_back(n->child(ci));
			}
		}
	}
	return false;
}

static bool tree_cli_db_has_payload(const Ctree_db &db)
{
	std::vector<long long> roots;
	size_t i;

	if (!db.roots(roots)) return false;
	for (i = 0; i < roots.size(); ++i)
	{
		std::vector<long long> ids;
		size_t k;

		if (!db.subtree(roots[i], ids)) continue;
		for (k = 0; k < ids.size(); ++k)
		{
			const tree_payload *p = db.payload_of(ids[k]);

			if (p != nullptr && !p->is_none()) return true;
		}
	}
	return false;
}

static bool tree_cli_all_ids(const Ctree_db &db, std::vector<long long> &ids)
{
	std::vector<long long> roots;
	size_t i;

	ids.clear();
	if (!db.roots(roots)) return false;
	for (i = 0; i < roots.size(); ++i)
	{
		std::vector<long long> sub;

		if (!db.subtree(roots[i], sub)) return false;
		ids.insert(ids.end(), sub.begin(), sub.end());
	}
	std::sort(ids.begin(), ids.end());
	return true;
}

int Ctree::set_action_parameter(int argc, char *argv[])
{
	this->cli_args.clear();
	this->cli_file.clear();
	this->cli_recursive = false;
	for (int i = 2; i < argc; ++i)
	{
		std::string a = (argv[i] != nullptr) ? argv[i] : "";

		if (a == "--file" || a == "-f")
		{
			if (i + 1 >= argc)
			{
				tree_cli_error("missing value after --file");
				return -1;
			}
			this->cli_file = (argv[i + 1] != nullptr) ? argv[i + 1] : "";
			++i;
			if (this->cli_file.empty())
			{
				tree_cli_error("empty value after --file");
				return -1;
			}
			continue;
		}
		if (a == "--recursive" || a == "-r")
		{
			if (this->action != (ACTION_T)TreeAtcion::remove)
			{
				tree_cli_error("--recursive is only valid for remove");
				return -1;
			}
			this->cli_recursive = true;
			continue;
		}
		if (a.size() > 2 && a[0] == '-' && a[1] == '-')
		{
			tree_cli_error("unknown option: " + a);
			return -1;
		}
		this->cli_args.push_back(a);
	}
	return 0;
}

int Ctree::do_action(void *a)
{
	Ctree_db db;
	std::string err;
	bool need_load = true;

	(void)a;
	if (this->action == (ACTION_T)TreeAtcion::help)
	{
		this->action_help(tree_action, (int)TREE_ACTION_COUNT);
		tree_cli_usage();
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::demo)
	{
		bool ok;

		if (!this->cli_args.empty())
		{
			tree_cli_error("usage: demo");
			return this->set_main_ret(-1);
		}
		ok = tree_cli_demo();
		return this->set_main_ret(ok ? 0 : -1);
	}
	if (this->action == (ACTION_T)TreeAtcion::init || this->action == (ACTION_T)TreeAtcion::import ||
		this->action == (ACTION_T)TreeAtcion::from_codec) need_load = false;
	if (need_load && !tree_cli_load_db(db, this->cli_file, err))
	{
		tree_cli_error(err);
		return this->set_main_ret(-1);
	}

	if (this->action == (ACTION_T)TreeAtcion::init)
	{
		if (!this->cli_args.empty())
		{
			tree_cli_error("usage: init");
			return this->set_main_ret(-1);
		}
		db.clear();
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::add_root)
	{
		long long value;
		int type = 0, property = 0;
		long long id;

		if (this->cli_args.size() < 1 || this->cli_args.size() > 4 ||
			!tree_cli_parse_ll(this->cli_args[0], value))
		{
			tree_cli_error("usage: add-root <value> [label] [type] [property]");
			return this->set_main_ret(-1);
		}
		if (this->cli_args.size() >= 3 && !tree_cli_parse_int(this->cli_args[2], type))
		{
			tree_cli_error("invalid type: " + this->cli_args[2]);
			return this->set_main_ret(-1);
		}
		if (this->cli_args.size() >= 4 && !tree_cli_parse_int(this->cli_args[3], property))
		{
			tree_cli_error("invalid property: " + this->cli_args[3]);
			return this->set_main_ret(-1);
		}
		{
			std::string label = (this->cli_args.size() >= 2) ? this->cli_args[1] : "";

			id = db.add_root(value, label, type, property);
		}
		if (id < 0)
		{
			tree_cli_error("cannot add root");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("%lld\n", id);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::add_child)
	{
		long long parent, value;
		int type = 0, property = 0;
		long long id;

		if (this->cli_args.size() < 2 || this->cli_args.size() > 5 ||
			!tree_cli_parse_id(this->cli_args[0], parent) ||
			!tree_cli_parse_ll(this->cli_args[1], value))
		{
			tree_cli_error("usage: add-child <parent> <value> [label] [type] [property]");
			return this->set_main_ret(-1);
		}
		if (this->cli_args.size() >= 4 && !tree_cli_parse_int(this->cli_args[3], type))
		{
			tree_cli_error("invalid type: " + this->cli_args[3]);
			return this->set_main_ret(-1);
		}
		if (this->cli_args.size() >= 5 && !tree_cli_parse_int(this->cli_args[4], property))
		{
			tree_cli_error("invalid property: " + this->cli_args[4]);
			return this->set_main_ret(-1);
		}
		{
			std::string label = (this->cli_args.size() >= 3) ? this->cli_args[2] : "";

			id = db.add_child(parent, value, label, type, property);
		}
		if (id < 0)
		{
			tree_cli_error("cannot add child (missing parent or limit reached)");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("%lld\n", id);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::get)
	{
		long long id;
		Ctree_db_node rec;
		std::string hex;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: get <id>");
			return this->set_main_ret(-1);
		}
		if (!db.get_node(id, rec))
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		hex = tree_cli_hex_label(rec.label);
		printf("id=%lld parent=%lld value=%lld type=%d property=%d label=%s\n",
			rec.id, rec.parent, rec.value, rec.type, rec.property, hex.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::update)
	{
		long long id, value;
		int type = 0, property = 0;

		if (this->cli_args.size() < 2 || this->cli_args.size() > 5 ||
			!tree_cli_parse_id(this->cli_args[0], id) ||
			!tree_cli_parse_ll(this->cli_args[1], value))
		{
			tree_cli_error("usage: update <id> <value> [label] [type] [property]");
			return this->set_main_ret(-1);
		}
		if (this->cli_args.size() >= 4 && !tree_cli_parse_int(this->cli_args[3], type))
		{
			tree_cli_error("invalid type: " + this->cli_args[3]);
			return this->set_main_ret(-1);
		}
		if (this->cli_args.size() >= 5 && !tree_cli_parse_int(this->cli_args[4], property))
		{
			tree_cli_error("invalid property: " + this->cli_args[4]);
			return this->set_main_ret(-1);
		}
		{
			std::string label = (this->cli_args.size() >= 3) ? this->cli_args[2] : "";

			if (!db.update_node(id, value, label, type, property))
			{
				tree_cli_error("cannot update id");
				return this->set_main_ret(-1);
			}
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::set_value)
	{
		long long id, value;

		if (this->cli_args.size() != 2 || !tree_cli_parse_id(this->cli_args[0], id) ||
			!tree_cli_parse_ll(this->cli_args[1], value))
		{
			tree_cli_error("usage: set-value <id> <value>");
			return this->set_main_ret(-1);
		}
		if (!db.set_value(id, value))
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::set_label)
	{
		long long id;

		if (this->cli_args.size() != 2 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: set-label <id> <label>");
			return this->set_main_ret(-1);
		}
		if (!db.set_label(id, this->cli_args[1]))
		{
			tree_cli_error("cannot set label (unknown id or label too large)");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::move)
	{
		long long id, new_parent;

		if (this->cli_args.size() != 2 || !tree_cli_parse_id(this->cli_args[0], id) ||
			!tree_cli_parse_ll(this->cli_args[1], new_parent) || new_parent < 0)
		{
			tree_cli_error("usage: move <id> <new_parent>");
			return this->set_main_ret(-1);
		}
		if (!db.move_node(id, new_parent))
		{
			tree_cli_error("cannot move (unknown id/parent or cycle)");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::remove)
	{
		long long id;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: remove <id> [--recursive]");
			return this->set_main_ret(-1);
		}
		if (!db.remove_node(id, this->cli_recursive))
		{
			tree_cli_error("cannot remove id (missing or has children; use --recursive)");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::roots)
	{
		std::vector<long long> ids;

		if (!this->cli_args.empty())
		{
			tree_cli_error("usage: roots");
			return this->set_main_ret(-1);
		}
		db.roots(ids);
		tree_cli_print_ids(ids);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::children)
	{
		long long id;
		std::vector<long long> ids;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: children <id>");
			return this->set_main_ret(-1);
		}
		if (!db.children(id, ids))
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		tree_cli_print_ids(ids);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::parent)
	{
		long long id, p;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: parent <id>");
			return this->set_main_ret(-1);
		}
		p = db.parent_of(id);
		if (p < 0)
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		printf("%lld\n", p);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::path || this->action == (ACTION_T)TreeAtcion::subtree)
	{
		long long id;
		std::vector<long long> ids;
		bool ok;
		const char *usage = (this->action == (ACTION_T)TreeAtcion::path) ? "usage: path <id>" :
			"usage: subtree <id>";

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error(usage);
			return this->set_main_ret(-1);
		}
		ok = (this->action == (ACTION_T)TreeAtcion::path) ? db.path(id, ids) : db.subtree(id, ids);
		if (!ok)
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		tree_cli_print_ids(ids);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::depth)
	{
		long long id;
		int d;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: depth <id>");
			return this->set_main_ret(-1);
		}
		d = db.depth(id);
		if (d < 0)
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		printf("%d\n", d);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::find_label)
	{
		std::vector<long long> ids;

		if (this->cli_args.size() != 1)
		{
			tree_cli_error("usage: find-label <label>");
			return this->set_main_ret(-1);
		}
		db.find_label(this->cli_args[0], ids);
		tree_cli_print_ids(ids);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::find_value)
	{
		long long value;
		std::vector<long long> ids;

		if (this->cli_args.size() != 1 || !tree_cli_parse_ll(this->cli_args[0], value))
		{
			tree_cli_error("usage: find-value <value>");
			return this->set_main_ret(-1);
		}
		db.find_value(value, ids);
		tree_cli_print_ids(ids);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::count)
	{
		if (!this->cli_args.empty())
		{
			tree_cli_error("usage: count");
			return this->set_main_ret(-1);
		}
		printf("nodes=%zu roots=%zu\n", db.size(), db.root_count());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::validate)
	{
		if (!this->cli_args.empty())
		{
			tree_cli_error("usage: validate");
			return this->set_main_ret(-1);
		}
		if (db.validate(&err))
		{
			printf("ok\n");
			return this->set_main_ret(0);
		}
		tree_cli_error(err.empty() ? "invalid store" : err);
		return this->set_main_ret(-1);
	}
	if (this->action == (ACTION_T)TreeAtcion::get_payload)
	{
		long long id;
		const tree_payload *payload;
		std::string tag;
		std::string text;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: get-payload <id>");
			return this->set_main_ret(-1);
		}
		payload = db.payload_of(id);
		if (payload == nullptr)
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		if (!tree_payload_codec::encode(*payload, tag, text, &err))
		{
			tree_cli_error(err.empty() ? "payload is not serializable" :
				"payload is not serializable: " + err);
			return this->set_main_ret(-1);
		}
		printf("id=%lld tag=%s text=%s\n", id, tag.c_str(), text.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::set_payload)
	{
		long long id;
		tree_payload payload;

		if (this->cli_args.size() != 3 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: set-payload <id> <tag> <text>");
			return this->set_main_ret(-1);
		}
		if (!tree_payload_codec::decode(this->cli_args[1], this->cli_args[2], payload,
			&tree_cli_payload_registry(), &err))
		{
			tree_cli_error(err.empty() ? "invalid payload" : err);
			return this->set_main_ret(-1);
		}
		if (!db.set_payload(id, std::move(payload)))
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::clear_payload)
	{
		long long id;

		if (this->cli_args.size() != 1 || !tree_cli_parse_id(this->cli_args[0], id))
		{
			tree_cli_error("usage: clear-payload <id>");
			return this->set_main_ret(-1);
		}
		if (!db.clear_payload(id))
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::find_payload)
	{
		tree_payload target;
		std::vector<long long> ids;
		std::vector<long long> found;
		size_t i;

		if (this->cli_args.size() != 2)
		{
			tree_cli_error("usage: find-payload <tag> <text>");
			return this->set_main_ret(-1);
		}
		if (!tree_payload_codec::decode(this->cli_args[0], this->cli_args[1], target,
			&tree_cli_payload_registry(), &err))
		{
			tree_cli_error(err.empty() ? "invalid payload" : err);
			return this->set_main_ret(-1);
		}
		if (!tree_cli_all_ids(db, ids))
		{
			tree_cli_error("cannot enumerate nodes");
			return this->set_main_ret(-1);
		}
		for (i = 0; i < ids.size(); ++i)
		{
			const tree_payload *p = db.payload_of(ids[i]);

			if (p != nullptr && *p == target) found.push_back(ids[i]);
		}
		tree_cli_print_ids(found);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::dump)
	{
		std::string text;

		if (!this->cli_args.empty())
		{
			tree_cli_error("usage: dump");
			return this->set_main_ret(-1);
		}
		if (!(tree_cli_db_has_payload(db) ? db.serialize_v2(text) : db.serialize(text)))
		{
			tree_cli_error("serialize failed");
			return this->set_main_ret(-1);
		}
		printf("%s", text.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::export_)
	{
		if (this->cli_args.size() != 1 || this->cli_args[0].empty())
		{
			tree_cli_error("usage: export <path>");
			return this->set_main_ret(-1);
		}
		if (!db.save_file(this->cli_args[0], &err))
		{
			tree_cli_error(err.empty() ? "export failed" : err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::import)
	{
		Ctree_db loaded;

		if (this->cli_args.size() != 1 || this->cli_args[0].empty())
		{
			tree_cli_error("usage: import <path>");
			return this->set_main_ret(-1);
		}
		if (!loaded.load_file(this->cli_args[0], &err, &tree_cli_payload_registry()))
		{
			tree_cli_error(err.empty() ? "import failed" : err);
			return this->set_main_ret(-1);
		}
		db = loaded;
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::to_codec)
	{
		Ctree temp;
		std::string text;

		if (this->cli_args.size() != 1 || this->cli_args[0].empty())
		{
			tree_cli_error("usage: to-codec <path>");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_db_to_ctree(db, temp, err) ||
			!(tree_cli_ctree_has_payload(temp) ? Ctree_codec::encode_v2(temp, text) :
				Ctree_codec::encode(temp, text)))
		{
			tree_cli_error(err.empty() ? "encode failed" : err);
			return this->set_main_ret(-1);
		}
		if (!tree_cli_write_text(this->cli_args[0], text, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::from_codec)
	{
		Ctree temp;
		Ctree_db ndb;
		std::string text;

		if (this->cli_args.size() != 1 || this->cli_args[0].empty())
		{
			tree_cli_error("usage: from-codec <path>");
			return this->set_main_ret(-1);
		}
		if (!tree_cli_read_text(this->cli_args[0], text, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		if (!Ctree_codec::decode_auto(text, temp, &err, 1000000, &tree_cli_payload_registry()))
		{
			tree_cli_error(err.empty() ? "decode failed" : err);
			return this->set_main_ret(-1);
		}
		if (!tree_cli_ctree_to_db(temp, ndb, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		db = ndb;
		if (!tree_cli_save_db(db, this->cli_file, err))
		{
			tree_cli_error(err);
			return this->set_main_ret(-1);
		}
		printf("ok\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)TreeAtcion::lca || this->action == (ACTION_T)TreeAtcion::distance ||
		this->action == (ACTION_T)TreeAtcion::path_stats)
	{
		long long aid, bid;
		Ctree temp;
		std::map<long long, tree_node *> id_map;
		std::map<long long, tree_node *>::iterator ita;
		std::map<long long, tree_node *>::iterator itb;
		bool is_lca = this->action == (ACTION_T)TreeAtcion::lca;
		bool is_distance = this->action == (ACTION_T)TreeAtcion::distance;

		if (this->cli_args.size() != 2 || !tree_cli_parse_id(this->cli_args[0], aid) ||
			!tree_cli_parse_id(this->cli_args[1], bid))
		{
			tree_cli_error(is_lca ? "usage: lca <a> <b>" :
				(is_distance ? "usage: distance <a> <b>" : "usage: path-stats <a> <b>"));
			return this->set_main_ret(-1);
		}
		if (!tree_cli_db_to_ctree(db, temp, err, &id_map))
		{
			tree_cli_error(err.empty() ? "cannot load tree layout" : err);
			return this->set_main_ret(-1);
		}
		ita = id_map.find(aid);
		itb = id_map.find(bid);
		if (ita == id_map.end() || itb == id_map.end())
		{
			tree_cli_error("unknown id");
			return this->set_main_ret(-1);
		}
		if (is_lca || is_distance)
		{
			for (size_t ri = 0; ri < temp.root_count(); ++ri)
			{
				Ctree_lca idx(temp.root(ri));
				bool ha = idx.contains(ita->second);
				bool hb = idx.contains(itb->second);

				if (!ha && !hb) continue;
				if (!ha || !hb)
				{
					tree_cli_error("nodes are not in the same tree");
					return this->set_main_ret(-1);
				}
				if (is_lca)
				{
					tree_node *l = idx.lca(ita->second, itb->second);
					long long lid = (l == nullptr) ? -1 : tree_cli_lookup_id(id_map, l);

					if (lid < 0)
					{
						tree_cli_error("cannot resolve lca id");
						return this->set_main_ret(-1);
					}
					printf("%lld\n", lid);
					return this->set_main_ret(0);
				}
				{
					int d = idx.distance(ita->second, itb->second);

					if (d < 0)
					{
						tree_cli_error("nodes are not connected");
						return this->set_main_ret(-1);
					}
					printf("%d\n", d);
					return this->set_main_ret(0);
				}
			}
			tree_cli_error("nodes are not in the same tree");
			return this->set_main_ret(-1);
		}
		{
			for (size_t ri = 0; ri < temp.root_count(); ++ri)
			{
				Ctree_hld hld(temp.root(ri));
				bool ha = hld.contains(ita->second);
				bool hb = hld.contains(itb->second);
				long long sum = 0, mn = 0, mx = 0;

				if (!ha && !hb) continue;
				if (!ha || !hb)
				{
					tree_cli_error("nodes are not in the same tree");
					return this->set_main_ret(-1);
				}
				if (!hld.path_sum(ita->second, itb->second, sum) ||
					!hld.path_min(ita->second, itb->second, mn) ||
					!hld.path_max(ita->second, itb->second, mx))
				{
					tree_cli_error("path query failed");
					return this->set_main_ret(-1);
				}
				printf("sum=%lld min=%lld max=%lld\n", sum, mn, mx);
				return this->set_main_ret(0);
			}
			tree_cli_error("nodes are not in the same tree");
			return this->set_main_ret(-1);
		}
	}
	tree_cli_error("action not implemented");
	return this->set_main_ret(-1);
}

int Ctree::deal_cmd(int argc, char *argv[])
{
	if (argc < 2)
	{
		this->action_help(tree_action, (int)TREE_ACTION_COUNT);
		tree_cli_usage();
		return -1;
	}
	this->cmd.argc = argc;
	this->cmd.argv = argv;
	{
		ACTION_T found = this->get_action(tree_action, (int)TREE_ACTION_COUNT, argv[1]);

		if (found == 0)
		{
			tree_cli_error(std::string("unknown action: ") + argv[1]);
			this->action_help(tree_action, (int)TREE_ACTION_COUNT);
			return -1;
		}
		this->action = found;
	}
	if (this->set_action_parameter(argc, argv) != 0) return -1;
	this->do_action();
	return 0;
}

#ifndef TREE_TEST
#define TREE_TEST 0//1
#endif

#if TREE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	Ctree tree;
	std::cout << "Ctree size=" << tree.my_size() << "-Ctree uuid=" << tree.my_uuid() << endl;

	tree_node node[5];
	tree_node sub_node[5];
	Ctree_func tree_func;

	for (int n = 0; n < 5; n++)
	{
		node[n] += &sub_node[n];
		tree += &node[n];
	}

	tree.traversal(&tree, &tree_func);
	return 0;
}
#endif
