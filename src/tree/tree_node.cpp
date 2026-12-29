#include "tree_node.h"

#include <set>
#include <utility>

int total_node_id = 0;

tree_node::tree_node()
{
	this->node_id = ++total_node_id;
	this->type = 0;
	this->property = 0;
	this->value = 0;
	this->label.clear();
	this->parent = nullptr;
}

tree_node::tree_node(long long value, const std::string &label)
{
	this->node_id = ++total_node_id;
	this->type = 0;
	this->property = 0;
	this->value = value;
	this->label = label;
	this->parent = nullptr;
}

tree_node::tree_node(long long value, const std::string &label, int type, int property)
{
	this->node_id = ++total_node_id;
	this->type = type;
	this->property = property;
	this->value = value;
	this->label = label;
	this->parent = nullptr;
}

tree_node::tree_node(const tree_payload &payload, const std::string &label)
{
	this->node_id = ++total_node_id;
	this->type = 0;
	this->property = 0;
	this->value = 0;
	this->label = label;
	this->payload = payload;
	this->parent = nullptr;
}

tree_node::tree_node(const tree_payload &payload, const std::string &label, int type, int property)
{
	this->node_id = ++total_node_id;
	this->type = type;
	this->property = property;
	this->value = 0;
	this->label = label;
	this->payload = payload;
	this->parent = nullptr;
}

tree_node::tree_node(tree_payload &&payload, const std::string &label)
{
	this->node_id = ++total_node_id;
	this->type = 0;
	this->property = 0;
	this->value = 0;
	this->label = label;
	this->payload = std::move(payload);
	this->parent = nullptr;
}

tree_node::tree_node(tree_payload &&payload, const std::string &label, int type, int property)
{
	this->node_id = ++total_node_id;
	this->type = type;
	this->property = property;
	this->value = 0;
	this->label = label;
	this->payload = std::move(payload);
	this->parent = nullptr;
}

bool tree_node::set_payload(const tree_payload &p)
{
	if (&p == &this->payload) return true;
	this->payload = p;
	return true;
}

bool tree_node::set_payload(tree_payload &&p)
{
	if (&p == &this->payload) return true;
	this->payload = std::move(p);
	return true;
}

void tree_node::clear_payload()
{
	this->payload.clear();
}

bool tree_node::has_payload() const
{
	return !this->payload.is_none();
}

bool tree_node::set_udata(const Udata &u)
{
	if (!udata_type_valid(u.type))
	{
		this->payload.clear();
		return false;
	}
	this->payload = tree_payload::make_udata(u);
	return true;
}

bool tree_node::get_udata(Udata &out) const
{
	return this->payload.get_udata(out);
}

bool tree_node::set_user_data(void *data, const tree_payload_ops *ops, size_t size, bool owned)
{
	if (ops == nullptr)
	{
		if (owned) return false;
		this->payload = tree_payload::make_pointer(data);
		return true;
	}
	{
		bool ok = false;
		tree_payload p = tree_payload::make_custom(data, size, ops, owned, &ok);

		if (!ok) return false;
		this->payload = std::move(p);
		return true;
	}
}

void *tree_node::user_data() const
{
	return this->payload.address();
}

bool tree_node::set_object_data(Object *object)
{
	this->payload = tree_payload::make_object(object);
	return true;
}

Object *tree_node::object_data() const
{
	return this->payload.object();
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

	for (tree_sub_node::const_iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
	{
		if (*it != nullptr) out.push_back((tree_node *)*it);
	}
	return out;
}

int tree_node::depth() const
{
	std::set<const tree_node *> seen;
	const tree_node *cur = this->parent;
	int d = 0;

	while (cur != nullptr && seen.count(cur) == 0)
	{
		seen.insert(cur);
		++d;
		cur = cur->parent;
	}
	return d;
}

tree_node *tree_node::root()
{
	std::set<const tree_node *> seen;
	tree_node *cur = this;
	tree_node *next;

	while (cur->parent != nullptr && seen.count(cur) == 0)
	{
		seen.insert(cur);
		cur = cur->parent;
	}
	next = cur;
	return next;
}

const tree_node *tree_node::root() const
{
	std::set<const tree_node *> seen;
	const tree_node *cur = this;

	while (cur->parent != nullptr && seen.count(cur) == 0)
	{
		seen.insert(cur);
		cur = cur->parent;
	}
	return cur;
}

bool tree_node::is_ancestor_of(const tree_node *node) const
{
	std::set<const tree_node *> seen;
	const tree_node *cur;

	if (node == nullptr) return false;
	cur = node->parent;
	while (cur != nullptr && seen.count(cur) == 0)
	{
		if (cur == this) return true;
		seen.insert(cur);
		cur = cur->parent;
	}
	return false;
}

bool tree_node::add_sub_node(tree_node *node)
{
	if (node == nullptr || node == this) return false;
	//A node with no children cannot be an ancestor of this (node==this already
	//rejected), so fresh leaves skip the parent-chain walk: building a deep
	//chain with new_child() stays O(n) instead of O(n^2).
	if (!node->sub_node.empty() && node->is_ancestor_of(this)) return false;//node is an ancestor of this -> cycle
	//Duplicate children are detected through the maintained parent link; a
	//fresh node (parent==nullptr) cannot already be in this child list unless
	//the caller corrupted the invariant by editing sub_node directly.
	if (node->parent == this)
	{
		for (tree_sub_node::iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
		{
			if (*it == (void *)node) return false;//already attached to this parent
		}
	}
	if (node->parent != nullptr) node->detach();
	node->parent = this;
	this->sub_node.push_back((void *)node);
	return true;
}

bool tree_node::add_sub_node(void *node)
{
	return this->add_sub_node((tree_node *)node);
}

bool tree_node::remove_sub_node(tree_node *node)
{
	if (node == nullptr) return false;
	for (tree_sub_node::iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
	{
		if (*it == (void *)node)
		{
			this->sub_node.erase(it);
			node->parent = nullptr;
			return true;
		}
	}
	return false;
}

void tree_node::clear_sub_nodes()
{
	for (tree_sub_node::iterator it = this->sub_node.begin(); it != this->sub_node.end(); ++it)
	{
		tree_node *c = (tree_node *)*it;
		if (c != nullptr && c->parent == this) c->parent = nullptr;
	}
	this->sub_node.clear();
}

void tree_node::detach()
{
	tree_node *p = this->parent;

	if (p == nullptr) return;
	this->parent = nullptr;
	for (tree_sub_node::iterator it = p->sub_node.begin(); it != p->sub_node.end(); ++it)
	{
		if (*it == (void *)this)
		{
			p->sub_node.erase(it);
			break;
		}
	}
}

int tree_node::get_id(bool display)
{
	if (display)
	{
		std::cout << "node_id=" << this->node_id << std::endl;
	}
	return this->node_id;
}

int tree_node::traversal(tree_node *node, Ctree_func *tree_func)
{
	tree_node *start = (node != nullptr) ? node : this;
	std::vector<tree_node *> stack;
	std::set<const tree_node *> seen;
	int count = 0;

	if (start == nullptr) return 0;
	stack.push_back(start);
	while (!stack.empty())
	{
		tree_node *n = stack.back();

		stack.pop_back();
		if (n == nullptr || seen.count(n) != 0) continue;
		seen.insert(n);
		++count;
		if (tree_func != nullptr) tree_func->runme((void *)n);
		for (tree_sub_node::reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
		{
			tree_node *c = (tree_node *)*it;
			if (c != nullptr) stack.push_back(c);
		}
	}
	return count;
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
	tree_node root(1, "root");
	tree_node left(2, "left");
	tree_node right(3, "right");

	root += &left;
	root += &right;
	std::cout << "tree_nodes=" << root.traversal(&root) << std::endl;
	return 0;
}
#endif
