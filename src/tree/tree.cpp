#include "tree.h"

#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <utility>
#include <vector>

int Ctree::my_init(void *p)
{
	this->name = "Ctree";
	this->alias = "tree";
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
	this->my_init();
	for (tree_list::const_iterator it = other.list.begin(); it != other.list.end(); ++it)
	{
		if (*it == nullptr) continue;
		tree_node *copy = this->clone_subtree(*it);
		if (copy != nullptr) this->add_root(copy);
	}
}

Ctree &Ctree::operator = (const Ctree &other)
{
	if (this == &other) return *this;
	this->clear();
	for (tree_list::const_iterator it = other.list.begin(); it != other.list.end(); ++it)
	{
		if (*it == nullptr) continue;
		tree_node *copy = this->clone_subtree(*it);
		if (copy != nullptr) this->add_root(copy);
	}
	return *this;
}

tree_node *Ctree::new_node(long long value, const std::string &label)
{
	tree_node *node = new tree_node(value, label);

	this->owned_nodes.insert(node);
	return node;
}

tree_node *Ctree::new_root(long long value, const std::string &label)
{
	tree_node *node = this->new_node(value, label);

	this->add_root(node);
	return node;
}

tree_node *Ctree::new_child(tree_node *parent, long long value, const std::string &label)
{
	tree_node *node;

	if (parent == nullptr) return nullptr;
	node = this->new_node(value, label);
	if (!parent->add_sub_node(node))
	{
		this->owned_nodes.erase(node);
		delete node;
		return nullptr;
	}
	return node;
}

void Ctree::add_root(tree_node *root)
{
	if (root == nullptr) return;
	if (root->parent != nullptr) root->detach();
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

	if (node == nullptr) return false;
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
	std::set<const tree_node *> seen;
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
	std::set<const tree_node *> seen;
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
	std::set<const tree_node *> seen;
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
	std::set<const tree_node *> seen;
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
	std::set<const tree_node *> seen;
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
				const tree_node *c = (const tree_node *)n->child((size_t)i);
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
	std::set<const tree_node *> seen;

	for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
	{
		if (*it != nullptr)
		{
			seen.insert(*it);
			q.push(*it);
		}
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

tree_node *Ctree::clone_subtree(const tree_node *src)
{
	tree_node *root;
	std::vector<std::pair<const tree_node *, tree_node *> > stack;

	if (src == nullptr) return nullptr;
	root = new tree_node(src->value, src->label, src->type, src->property);
	root->data = src->data;
	this->owned_nodes.insert(root);
	stack.push_back(std::make_pair(src, root));
	while (!stack.empty())
	{
		const tree_node *sn = stack.back().first;
		tree_node *dn = stack.back().second;

		stack.pop_back();
		for (tree_sub_node::const_iterator cit = sn->sub_node.begin(); cit != sn->sub_node.end(); ++cit)
		{
			const tree_node *sc = (const tree_node *)*cit;
			tree_node *dc;

			if (sc == nullptr || sc == sn) continue;
			dc = new tree_node(sc->value, sc->label, sc->type, sc->property);
			dc->data = sc->data;
			this->owned_nodes.insert(dc);
			dn->add_sub_node(dc);
			stack.push_back(std::make_pair(sc, dc));
		}
	}
	return root;
}

void Ctree::destroy_owned_subtree(tree_node *node)
{
	std::vector<tree_node *> stack;
	std::vector<tree_node *> all;
	std::set<tree_node *> seen;
	std::set<tree_node *> external_children;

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
	for (std::set<tree_node *>::iterator it = external_children.begin(); it != external_children.end(); ++it)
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
