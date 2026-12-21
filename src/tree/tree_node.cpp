#include "tree_node.h"

#include <set>
#include <sstream>

int total_node_id = 0;

tree_node::tree_node()
{
	this->node_id = ++total_node_id;
	this->type = 0;
	this->property = 0;
	this->parent = nullptr;
	this->line = 0;
	this->col = 0;
	this->end_line = 0;
	this->end_col = 0;
	this->offset = 0;
	this->length = 0;
	this->object = nullptr;
	this->token_begin = -1;
	this->token_end = -1;
	this->x = 0;
	this->y = 0;
	this->z = 0;
	this->start_time = 0;
	this->at_time = 0;
	this->end_time = 0;
}

tree_node::tree_node(const std::string &kind, const std::string &name, const std::string &value)
	: tree_node()
{
	this->kind = kind;
	this->name = name;
	this->value = value;
}

tree_node::~tree_node()
{
	//Children are intentionally not deleted here: nodes may be stack objects and
	//ownership is managed by Ctree (owned_nodes) or by the caller.
}

tree_node *tree_node::child(size_t index) const
{
	size_t i = 0;
	for (tree_sub_node::const_iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it, ++i)
	{
		if (i == index) return (tree_node *)*it;
	}
	return nullptr;
}

std::vector<tree_node *> tree_node::children() const
{
	std::vector<tree_node *> out;
	out.reserve(this->sub_node.size());
	for (tree_sub_node::const_iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
	{
		if (*it) out.push_back((tree_node *)*it);
	}
	return out;
}

bool tree_node::can_add_child(const tree_node *node) const
{
	if (node == nullptr || node == this) return false;
	//Adding node under this creates a cycle when this is already in node's subtree.
	if (node->is_ancestor_of(this)) return false;
	return true;
}

void tree_node::add_sub_node(tree_node *node)
{
	if (node == nullptr || node == this) return;
	if (node->is_ancestor_of(this)) return;
	if (node->parent != nullptr && node->parent != this)
	{
		node->parent->remove_child(node);
	}
	if (node->parent == this)
	{
		//avoid adding the same child twice
		for (tree_sub_node::iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
		{
			if (*it == node) return;
		}
	}
	node->parent = this;
	this->sub_node.push_back((void *)node);
}

void tree_node::remove_child(tree_node *node)
{
	if (node == nullptr) return;
	for (tree_sub_node::iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
	{
		if (*it == node)
		{
			this->sub_node.erase(it);
			if (node->parent == this) node->parent = nullptr;
			return;
		}
	}
}

void tree_node::remove_all_children()
{
	for (tree_sub_node::iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
	{
		tree_node *n = (tree_node *)*it;
		if (n != nullptr && n->parent == this) n->parent = nullptr;
	}
	this->sub_node.clear();
}

void tree_node::detach()
{
	if (this->parent != nullptr)
	{
		tree_node *p = this->parent;
		this->parent = nullptr;
		p->remove_child(this);
	}
}

tree_node *tree_node::root()
{
	tree_node *n = this;
	int guard = 0;
	while (n->parent != nullptr && guard++ < 1000000) n = n->parent;
	return n;
}

const tree_node *tree_node::root() const
{
	const tree_node *n = this;
	int guard = 0;
	while (n->parent != nullptr && guard++ < 1000000) n = n->parent;
	return n;
}

bool tree_node::is_ancestor_of(const tree_node *node) const
{
	const tree_node *n = node;
	int guard = 0;
	while (n != nullptr && guard++ < 1000000)
	{
		if (n == this) return true;
		n = n->parent;
	}
	return false;
}

int tree_node::depth() const
{
	int d = 0;
	const tree_node *n = this->parent;
	int guard = 0;
	while (n != nullptr && guard++ < 1000000)
	{
		++d;
		n = n->parent;
	}
	return d;
}

std::string tree_node::path(char separator) const
{
	std::vector<const tree_node *> chain;
	const tree_node *n = this;
	std::string out;
	int guard = 0;

	while (n != nullptr && guard++ < 1000000)
	{
		chain.push_back(n);
		n = n->parent;
	}
	for (size_t i = chain.size(); i > 0; --i)
	{
		const tree_node *item = chain[i - 1];
		if (!out.empty()) out += separator;
		out += item->kind;
		if (!item->name.empty())
		{
			out += " ";
			out += item->name;
		}
	}
	return out;
}

std::string tree_node::get_attr(const std::string &key, const std::string &fallback) const
{
	std::map<std::string, std::string>::const_iterator it = this->attrs.find(key);
	return (it == this->attrs.end()) ? fallback : it->second;
}

void tree_node::set_attr(const std::string &key, const std::string &value)
{
	this->attrs[key] = value;
}

bool tree_node::has_attr(const std::string &key) const
{
	return this->attrs.count(key) != 0;
}

void tree_node::remove_attr(const std::string &key)
{
	this->attrs.erase(key);
}

void tree_node::set_time(long long start, long long at, long long end)
{
	this->start_time = start;
	this->at_time = at;
	this->end_time = end;
}

void tree_node::set_space(double x, double y, double z)
{
	this->x = x;
	this->y = y;
	this->z = z;
}

void tree_node::set_object(void *object, const std::string &object_uuid)
{
	this->object = object;
	this->object_uuid = object_uuid;
}

tree_node *tree_node::find(const std::string &kind, const std::string &name)
{
	std::vector<tree_node *> nodes;
	this->collect(nodes);
	for (size_t i = 0; i < nodes.size(); ++i)
	{
		tree_node *n = nodes[i];
		if (!kind.empty() && n->kind != kind) continue;
		if (!name.empty() && n->name != name) continue;
		return n;
	}
	return nullptr;
}

void tree_node::collect(std::vector<tree_node *> &out) const
{
	std::vector<const tree_node *> stack;
	std::set<const tree_node *> seen;
	stack.push_back(this);
	while (!stack.empty())
	{
		const tree_node *n = stack.back();
		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		out.push_back(const_cast<tree_node *>(n));
		for (tree_sub_node::const_reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
		{
			const tree_node *c = (const tree_node *)*it;
			if (c != nullptr && seen.count(c) == 0) stack.push_back(c);
		}
	}
}

int tree_node::get_id(bool display)
{
	if (display)
	{
		std::cout << "node_id=" << this->node_id << endl;
	}
	return this->node_id;
}

int tree_node::traversal(tree_node *node, Ctree_func *tree_func)
{
	tree_node *start = (node != nullptr) ? node : this;
	std::vector<tree_node *> stack;
	std::set<tree_node *> seen;
	int count = 0;

	stack.push_back(start);
	while (!stack.empty())
	{
		tree_node *n = stack.back();
		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		if (tree_func != nullptr) tree_func->runme((void *)n);
		++count;
		for (tree_sub_node::reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
		{
			tree_node *c = (tree_node *)*it;
			if (c != nullptr && seen.count(c) == 0) stack.push_back(c);
		}
	}
	return count;
}

void tree_node::print(std::ostream &out, int indent) const
{
	std::vector<std::pair<const tree_node *, int> > stack;
	std::set<const tree_node *> seen;
	stack.push_back(std::make_pair(this, indent));
	while (!stack.empty())
	{
		const tree_node *n = stack.back().first;
		int ind = stack.back().second;
		stack.pop_back();
		if (n == nullptr) continue;
		if (seen.count(n) != 0)
		{
			for (int i = 0; i < ind; ++i) out << "  ";
			out << "(cycle to " << n->kind << " " << n->name << ")\n";
			continue;
		}
		seen.insert(n);
		for (int i = 0; i < ind; ++i) out << "  ";
		out << n->kind;
		if (!n->name.empty()) out << " " << n->name;
		if (!n->type_name.empty()) out << " : " << n->type_name;
		if (!n->value.empty()) out << " = " << n->value;
		if (n->line > 0) out << " @" << n->line << ":" << n->col;
		if (!n->attrs.empty())
		{
			out << " [";
			{
				bool first = true;
				for (std::map<std::string, std::string>::const_iterator it = n->attrs.begin();
					it != n->attrs.end(); ++it)
				{
					if (!first) out << ", ";
					first = false;
					out << it->first << "=" << it->second;
				}
			}
			out << "]";
		}
		out << "\n";
		for (tree_sub_node::const_reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
		{
			const tree_node *c = (const tree_node *)*it;
			if (c != nullptr) stack.push_back(std::make_pair(c, ind + 1));
		}
	}
}

std::string tree_node::to_text(int indent) const
{
	std::ostringstream out;
	this->print(out, indent);
	return out.str();
}

int Ctree_node::my_init(void *p)
{
	this->name = "Ctree_node";
	this->alias = "tree_node";
	return 0;
}

Ctree_node::Ctree_node()
{
	this->my_init();
}

Ctree_node::~Ctree_node()
{
}

#ifndef TREE_NODE_TEST
#define TREE_NODE_TEST 0//1
#endif

#if TREE_NODE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
