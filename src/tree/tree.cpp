#include "tree.h"

#include "object/object_json.h"

#include <algorithm>
#include <ctype.h>
#include <fstream>
#include <sstream>
#include <stdlib.h>
#include <string.h>

namespace n_tree {

	static void tree_json_escape(std::ostringstream &out, const std::string &in)
	{
		size_t i;
		for (i = 0; i < in.size(); ++i)
		{
			unsigned char c = (unsigned char)in[i];
			switch (c)
			{
			case '"': out << "\\\""; break;
			case '\\': out << "\\\\"; break;
			case '\n': out << "\\n"; break;
			case '\r': out << "\\r"; break;
			case '\t': out << "\\t"; break;
			case '\b': out << "\\b"; break;
			case '\f': out << "\\f"; break;
			default:
				if (c < 0x20)
				{
					char buf[8];
					snprintf(buf, sizeof(buf), "\\u%04X", (unsigned int)c);
					out << buf;
				}
				else out << (char)c;
				break;
			}
		}
	}

	static void tree_json_attr_object(std::ostringstream &out, const std::map<std::string, std::string> &attrs,
		bool pretty, int indent)
	{
		std::map<std::string, std::string>::const_iterator it;
		bool first = true;

		out << "{";
		for (it = attrs.begin(); it != attrs.end(); ++it)
		{
			if (!first) out << ",";
			first = false;
			if (pretty)
			{
				out << "\n";
				for (int i = 0; i < indent + 1; ++i) out << "  ";
			}
			out << "\"";
			tree_json_escape(out, it->first);
			out << "\":\"";
			tree_json_escape(out, it->second);
			out << "\"";
		}
		if (pretty && !attrs.empty())
		{
			out << "\n";
			for (int i = 0; i < indent; ++i) out << "  ";
		}
		out << "}";
	}

	static void tree_json_node(std::ostringstream &out, const tree_node *node, bool pretty, int indent)
	{
		std::ostringstream pad;
		size_t i;
		bool need_comma;

		for (int d = 0; d < indent; ++d) pad << "  ";
		out << "{\n";
		out << pad.str() << "  \"id\":" << node->node_id;
		out << ",\n" << pad.str() << "  \"kind\":\""; tree_json_escape(out, node->kind); out << "\"";
		if (!node->name.empty()) { out << ",\n" << pad.str() << "  \"name\":\""; tree_json_escape(out, node->name); out << "\""; }
		if (!node->value.empty()) { out << ",\n" << pad.str() << "  \"value\":\""; tree_json_escape(out, node->value); out << "\""; }
		if (!node->type_name.empty()) { out << ",\n" << pad.str() << "  \"type\":\""; tree_json_escape(out, node->type_name); out << "\""; }
		if (!node->uuid.empty()) { out << ",\n" << pad.str() << "  \"uuid\":\""; tree_json_escape(out, node->uuid); out << "\""; }
		if (!node->role.empty()) { out << ",\n" << pad.str() << "  \"role\":\""; tree_json_escape(out, node->role); out << "\""; }
		if (node->token_begin >= 0) out << ",\n" << pad.str() << "  \"token_begin\":" << node->token_begin;
		if (node->token_end >= 0) out << ",\n" << pad.str() << "  \"token_end\":" << node->token_end;
		if (node->line > 0) out << ",\n" << pad.str() << "  \"line\":" << node->line;
		if (node->col > 0) out << ",\n" << pad.str() << "  \"col\":" << node->col;
		if (node->end_line > 0) out << ",\n" << pad.str() << "  \"end_line\":" << node->end_line;
		if (node->end_col > 0) out << ",\n" << pad.str() << "  \"end_col\":" << node->end_col;
		if (node->offset > 0) out << ",\n" << pad.str() << "  \"offset\":" << (unsigned long long)node->offset;
		if (node->length > 0) out << ",\n" << pad.str() << "  \"length\":" << (unsigned long long)node->length;
		if (!node->object_uuid.empty()) { out << ",\n" << pad.str() << "  \"object_uuid\":\""; tree_json_escape(out, node->object_uuid); out << "\""; }
		if (node->x != 0) out << ",\n" << pad.str() << "  \"x\":" << node->x;
		if (node->y != 0) out << ",\n" << pad.str() << "  \"y\":" << node->y;
		if (node->z != 0) out << ",\n" << pad.str() << "  \"z\":" << node->z;
		if (node->start_time != 0) out << ",\n" << pad.str() << "  \"start_time\":" << node->start_time;
		if (node->at_time != 0) out << ",\n" << pad.str() << "  \"at_time\":" << node->at_time;
		if (node->end_time != 0) out << ",\n" << pad.str() << "  \"end_time\":" << node->end_time;
		if (!node->attrs.empty())
		{
			out << ",\n" << pad.str() << "  \"attrs\":";
			tree_json_attr_object(out, node->attrs, pretty, indent + 1);
		}
		out << ",\n" << pad.str() << "  \"children\":[";
		need_comma = false;
		for (i = 0; i < node->sub_node.size(); ++i)
		{
			const tree_node *c = node->child(i);
			if (c == nullptr) continue;
			if (need_comma) out << ",";
			need_comma = true;
			if (pretty) out << "\n" << pad.str() << "    ";
			tree_json_node(out, c, pretty, indent + 2);
		}
		if (pretty && need_comma) out << "\n" << pad.str() << "  ";
		out << "]\n" << pad.str() << "}";
	}

	static void tree_json_tree_meta(std::ostringstream &out, const Ctree &tree, bool pretty)
	{
		out << "\"schema\":\"tree/1\"";
		out << ",\"kind\":\""; tree_json_escape(out, tree.kind); out << "\"";
		out << ",\"name\":\""; tree_json_escape(out, tree.name); out << "\"";
		if (!tree.alias.empty()) { out << ",\"alias\":\""; tree_json_escape(out, tree.alias); out << "\""; }
		if (!tree.language.empty()) { out << ",\"language\":\""; tree_json_escape(out, tree.language); out << "\""; }
		if (!tree.source_path.empty()) { out << ",\"source_path\":\""; tree_json_escape(out, tree.source_path); out << "\""; }
		if (!tree.attrs.empty())
		{
			out << ",\"attrs\":";
			tree_json_attr_object(out, tree.attrs, pretty, 0);
		}
	}

	//Copy node fields (without children) into dst; helper used by clone/snapshot.
	static void tree_node_copy_shallow(const tree_node *src, tree_node *dst)
	{
		dst->type = src->type;
		dst->property = src->property;
		dst->data = src->data;
		dst->kind = src->kind;
		dst->name = src->name;
		dst->value = src->value;
		dst->type_name = src->type_name;
		dst->uuid = src->uuid;
		dst->role = src->role;
		dst->token_begin = src->token_begin;
		dst->token_end = src->token_end;
		dst->attrs = src->attrs;
		dst->line = src->line;
		dst->col = src->col;
		dst->end_line = src->end_line;
		dst->end_col = src->end_col;
		dst->offset = src->offset;
		dst->length = src->length;
		dst->object = src->object;
		dst->object_uuid = src->object_uuid;
		dst->x = src->x;
		dst->y = src->y;
		dst->z = src->z;
		dst->start_time = src->start_time;
		dst->at_time = src->at_time;
		dst->end_time = src->end_time;
	}

	Ctree::Ctree()
	{
		this->kind = "Tree";
		this->my_init();
	}

	Ctree::Ctree(const std::string &kind, const std::string &name)
	{
		this->kind = kind;
		this->my_init();
		if (!name.empty())
		{
			this->name = name;
			this->alias = name;
		}
	}

	Ctree::Ctree(const Ctree &other)
	{
		this->my_init();
		this->kind = other.kind;
		this->language = other.language;
		this->source_path = other.source_path;
		this->source_text = other.source_text;
		this->attrs = other.attrs;
		this->tokens = other.tokens;
		this->diagnostics = other.diagnostics;
		this->name = other.name;
		this->alias = other.alias;
		for (tree_list::const_iterator it = other.list.begin(); it != other.list.end(); ++it)
		{
			tree_node *copy;
			if (*it == nullptr) continue;
			copy = this->clone_node(*it);
			this->add(copy);
		}
	}

	Ctree &Ctree::operator=(const Ctree &other)
	{
		if (this != &other)
		{
			this->clear();
			this->kind = other.kind;
			this->language = other.language;
			this->source_path = other.source_path;
			this->source_text = other.source_text;
			this->attrs = other.attrs;
			this->tokens = other.tokens;
			this->diagnostics = other.diagnostics;
			this->name = other.name;
			this->alias = other.alias;
			for (tree_list::const_iterator it = other.list.begin(); it != other.list.end(); ++it)
			{
				tree_node *copy;
				if (*it == nullptr) continue;
				copy = this->clone_node(*it);
				this->add(copy);
			}
		}
		return *this;
	}

	Ctree::~Ctree()
	{
		this->clear();
	}

	int Ctree::my_init(void *p)
	{
		this->name = "Ctree";
		this->alias = "tree";
		return 0;
	}

	void Ctree::clear()
	{
		std::set<tree_node *>::iterator it;
		for (it = this->owned_nodes.begin(); it != this->owned_nodes.end(); ++it)
		{
			delete *it;
		}
		this->owned_nodes.clear();
		this->list.clear();
		this->kind.clear();
		this->language.clear();
		this->source_path.clear();
		this->source_text.clear();
		this->attrs.clear();
		this->tokens.clear();
		this->diagnostics.clear();
	}

	tree_node *Ctree::create_root(const std::string &kind, const std::string &name, const std::string &value)
	{
		tree_node *n = new tree_node(kind, name, value);
		this->owned_nodes.insert(n);
		this->list.push_back(n);
		return n;
	}

	tree_node *Ctree::create_node(tree_node *parent, const std::string &kind, const std::string &name,
		const std::string &value)
	{
		tree_node *n;

		if (parent == nullptr) return this->create_root(kind, name, value);
		n = new tree_node(kind, name, value);
		this->owned_nodes.insert(n);
		parent->add_sub_node(n);
		return n;
	}

	tree_node *Ctree::adopt(tree_node *node, tree_node *parent)
	{
		if (node == nullptr) return nullptr;
		if (this->owned_nodes.count(node) != 0) return node;
		this->owned_nodes.insert(node);
		if (parent != nullptr) parent->add_sub_node(node);
		else
		{
			node->detach();
			this->list.push_back(node);
		}
		return node;
	}

	void Ctree::add(tree_node *tree)
	{
		if (tree == nullptr) return;
		if (tree->parent != nullptr) tree->detach();
		this->list.push_back(tree);
	}

	tree_node *Ctree::root(size_t index) const
	{
		if (index >= this->list.size()) return nullptr;
		tree_list::const_iterator it = this->list.begin();
		while (index-- > 0 && it != this->list.end()) ++it;
		return (it == this->list.end()) ? nullptr : *it;
	}

	int Ctree::remove_node(tree_node *node, bool destroy)
	{
		std::vector<tree_node *> subtree;
		int removed = 0;

		if (node == nullptr) return -1;
		if (destroy)
		{
			std::vector<tree_node *> nodes;
			node->collect(nodes);
			for (size_t i = 0; i < nodes.size(); ++i)
			{
				if (this->owned_nodes.count(nodes[i]) != 0) subtree.push_back(nodes[i]);
			}
		}
		node->detach();
		for (tree_list::iterator it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it == node)
			{
				this->list.erase(it);
				break;
			}
		}
		if (destroy)
		{
			for (size_t i = 0; i < subtree.size(); ++i)
			{
				this->owned_nodes.erase(subtree[i]);
				delete subtree[i];
				++removed;
			}
		}
		else
		{
			this->owned_nodes.erase(node);
		}
		return destroy ? ((removed > 0) ? 0 : -1) : 0;
	}

	void Ctree::unlink_root(tree_node *node)
	{
		if (node == nullptr) return;
		for (tree_list::iterator it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it == node) { this->list.erase(it); return; }
		}
	}

	int Ctree::remove_root(size_t index, bool destroy)
	{
		tree_node *n = this->root(index);
		if (n == nullptr) return -1;
		return this->remove_node(n, destroy);
	}

	int Ctree::walk(Ctree_func *tree_func, int order)
	{
		std::vector<tree_node *> nodes;
		size_t i;

		if (order == 1) nodes = this->postorder();
		else if (order == 2) nodes = this->breadth_first();
		else nodes = this->preorder();
		for (i = 0; i < nodes.size(); ++i)
		{
			if (tree_func != nullptr) tree_func->runme((void *)nodes[i]);
		}
		return (int)nodes.size();
	}

	int Ctree::traversal(Ctree *tree, Ctree_func *tree_func)
	{
		Ctree *t = (tree != nullptr) ? tree : this;
		return t->walk(tree_func, 0);
	}

	std::vector<tree_node *> Ctree::preorder() const
	{
		std::vector<tree_node *> out;
		std::vector<tree_node *> stack;
		std::set<tree_node *> seen;
		tree_list::const_reverse_iterator rit;

		for (rit = this->list.rbegin(); rit != this->list.rend(); ++rit)
		{
			if (*rit != nullptr) stack.push_back(*rit);
		}
		while (!stack.empty())
		{
			tree_node *n = stack.back();
			stack.pop_back();
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			out.push_back(n);
			for (tree_sub_node::reverse_iterator it = n->sub_node.rbegin(); it != n->sub_node.rend(); ++it)
			{
				tree_node *c = (tree_node *)*it;
				if (c != nullptr && seen.count(c) == 0) stack.push_back(c);
			}
		}
		return out;
	}

	std::vector<tree_node *> Ctree::postorder() const
	{
		std::vector<tree_node *> pre = this->preorder();
		std::vector<tree_node *> out;
		size_t i;

		out.reserve(pre.size());
		for (i = pre.size(); i > 0; --i) out.push_back(pre[i - 1]);
		return out;
	}

	std::vector<tree_node *> Ctree::breadth_first() const
	{
		std::vector<tree_node *> out;
		std::vector<tree_node *> queue;
		std::set<tree_node *> seen;
		size_t head = 0;
		tree_list::const_iterator it;

		for (it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it != nullptr) queue.push_back(*it);
		}
		while (head < queue.size())
		{
			tree_node *n = queue[head++];
			if (n == nullptr || seen.count(n) != 0) continue;
			seen.insert(n);
			out.push_back(n);
			for (size_t i = 0; i < n->sub_node_count(); ++i)
			{
				tree_node *c = n->child(i);
				if (c != nullptr && seen.count(c) == 0) queue.push_back(c);
			}
		}
		return out;
	}

	size_t Ctree::node_count() const
	{
		return this->preorder().size();
	}

	size_t Ctree::leaf_count() const
	{
		std::vector<tree_node *> nodes = this->preorder();
		size_t count = 0;
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			if (nodes[i]->is_leaf()) ++count;
		}
		return count;
	}

	int Ctree::height() const
	{
		std::vector<tree_node *> nodes = this->preorder();
		int max_depth = 0;
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			int d = nodes[i]->depth();
			if (d > max_depth) max_depth = d;
		}
		return nodes.empty() ? 0 : max_depth + 1;
	}

	tree_node *Ctree::find(const std::string &kind, const std::string &name) const
	{
		std::vector<tree_node *> nodes = this->preorder();
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			if (!kind.empty() && n->kind != kind) continue;
			if (!name.empty() && n->name != name) continue;
			return n;
		}
		return nullptr;
	}

	tree_node *Ctree::find_by_id(int id) const
	{
		std::vector<tree_node *> nodes = this->preorder();
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			if (nodes[i]->node_id == id) return nodes[i];
		}
		return nullptr;
	}

	tree_node *Ctree::find_by_uuid(const std::string &uuid) const
	{
		std::vector<tree_node *> nodes = this->preorder();
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			if (nodes[i]->uuid == uuid || nodes[i]->object_uuid == uuid) return nodes[i];
		}
		return nullptr;
	}

	std::vector<tree_node *> Ctree::find_all(const std::string &kind, const std::string &name) const
	{
		std::vector<tree_node *> out;
		std::vector<tree_node *> nodes = this->preorder();
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			if (!kind.empty() && n->kind != kind) continue;
			if (!name.empty() && n->name != name) continue;
			out.push_back(n);
		}
		return out;
	}

	std::vector<tree_node *> Ctree::find_contains(const std::string &kind, const std::string &text) const
	{
		std::vector<tree_node *> out;
		std::vector<tree_node *> nodes = this->preorder();
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			if (!kind.empty() && n->kind != kind) continue;
			if (!text.empty() && n->name.find(text) == std::string::npos &&
				n->value.find(text) == std::string::npos) continue;
			out.push_back(n);
		}
		return out;
	}

	std::vector<tree_node *> Ctree::find_attr(const std::string &key, const std::string &value) const
	{
		std::vector<tree_node *> out;
		std::vector<tree_node *> nodes = this->preorder();
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			if (!n->has_attr(key)) continue;
			if (!value.empty() && n->get_attr(key) != value) continue;
			out.push_back(n);
		}
		return out;
	}

	std::string Ctree::path_of(const tree_node *node, char separator) const
	{
		return (node != nullptr) ? node->path(separator) : std::string();
	}

	//Path format matches tree_node::path: "Kind name/Kind name".
	static bool tree_parse_segment(const std::string &seg, std::string &kind, std::string &name)
	{
		size_t sp;

		kind = seg;
		name.clear();
		sp = seg.find(' ');
		if (sp != std::string::npos)
		{
			kind = seg.substr(0, sp);
			name = seg.substr(sp + 1);
		}
		return !kind.empty();
	}

	tree_node *Ctree::node_at_path(const std::string &path) const
	{
		std::vector<std::string> segments;
		std::vector<tree_node *> candidates;
		size_t start = 0;
		size_t i;

		if (path.empty()) return nullptr;
		for (i = 0; i <= path.size(); ++i)
		{
			if (i == path.size() || path[i] == '/')
			{
				if (i > start) segments.push_back(path.substr(start, i - start));
				if (i < path.size())
				{
					//A leading '/' means the path starts at the root node.
					if (i == 0)
					{
						//ignore leading separator
					}
				}
				start = i + 1;
			}
		}
		for (i = 0; i < segments.size(); ++i)
		{
			std::string kind;
			std::string name;
			std::vector<tree_node *> next;
			if (!tree_parse_segment(segments[i], kind, name)) return nullptr;
			if (i == 0)
			{
				for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
				{
					tree_node *n = *it;
					if (n == nullptr) continue;
					if (n->kind != kind && !(kind == "Root" && i == 0)) continue;
					if (!name.empty() && n->name != name) continue;
					next.push_back(n);
				}
			}
			else
			{
				for (size_t c = 0; c < candidates.size(); ++c)
				{
					tree_node *p = candidates[c];
					for (size_t k = 0; k < p->sub_node_count(); ++k)
					{
						tree_node *cn = p->child(k);
						if (cn == nullptr) continue;
						if (cn->kind != kind) continue;
						if (!name.empty() && cn->name != name) continue;
						next.push_back(cn);
					}
				}
			}
			candidates = next;
			if (candidates.empty()) return nullptr;
		}
		return candidates.empty() ? nullptr : candidates[0];
	}

	int Ctree::sort_children(bool recursive)
	{
		std::vector<tree_node *> nodes = this->preorder();
		struct tree_child_less
		{
			bool operator()(void *a, void *b) const
			{
				const tree_node *na = (const tree_node *)a;
				const tree_node *nb = (const tree_node *)b;
				if (na == nullptr || nb == nullptr) return na == nullptr && nb != nullptr;
				if (na->kind != nb->kind) return na->kind < nb->kind;
				if (na->name != nb->name) return na->name < nb->name;
				if (na->value != nb->value) return na->value < nb->value;
				return na->node_id < nb->node_id;
			}
		};
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			nodes[i]->sub_node.sort(tree_child_less());
		}
		if (!recursive) return 0;
		return 0;
	}

	std::string Ctree::source_slice(const tree_node *node) const
	{
		if (node == nullptr) return std::string();
		if (!this->source_text.empty() && node->length > 0 && node->offset <= this->source_text.size() &&
			node->offset + node->length <= this->source_text.size())
		{
			return this->source_text.substr(node->offset, node->length);
		}
		return node->value;
	}

	std::string Ctree::token_text(size_t begin, size_t end) const
	{
		std::string out;
		size_t i;

		if (begin > end || end >= this->tokens.size()) return out;
		for (i = begin; i <= end; ++i) out += this->tokens[i].text;
		return out;
	}

	int Ctree::validate(std::string *err) const
	{
		std::vector<tree_node *> nodes = this->preorder();
		std::set<tree_node *> seen;
		size_t i;

		if (err) err->clear();
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			if (seen.count(n) != 0)
			{
				if (err) *err = "duplicate node pointer " + std::to_string((long long)n->node_id);
				return -1;
			}
			seen.insert(n);
		}
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			for (size_t k = 0; k < n->sub_node_count(); ++k)
			{
				tree_node *c = n->child(k);
				if (c == nullptr)
				{
					if (err) *err = "null child under node " + std::to_string((long long)n->node_id);
					return -1;
				}
				if (c->parent != n)
				{
					if (err) *err = "parent pointer mismatch at node " + std::to_string((long long)c->node_id);
					return -1;
				}
				if (c == n || n->is_ancestor_of(c) == false)
				{
					if (err) *err = "cycle or broken ancestry at node " + std::to_string((long long)c->node_id);
					return -1;
				}
			}
		}
		{
			std::set<const tree_node *> roots_seen;
			for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
			{
				if (*it == nullptr) continue;
				if (roots_seen.count(*it) != 0)
				{
					if (err) *err = "duplicate root: " + std::to_string((long long)(*it)->node_id);
					return -1;
				}
				roots_seen.insert(*it);
				if ((*it)->parent != nullptr)
				{
					if (err) *err = "root has a parent: " + std::to_string((long long)(*it)->node_id);
					return -1;
				}
			}
		}
		//Token/span consistency when a token stream is present.
		if (!this->tokens.empty())
		{
			for (i = 0; i < nodes.size(); ++i)
			{
				tree_node *n = nodes[i];
				if (n->token_begin < 0) continue;
				if (n->token_end < n->token_begin || n->token_end >= (int)this->tokens.size())
				{
					if (err) *err = "invalid token range at node " + std::to_string((long long)n->node_id);
					return -1;
				}
				{
					size_t off = this->tokens[(size_t)n->token_begin].offset;
					size_t end_off = this->tokens[(size_t)n->token_end].offset +
						this->tokens[(size_t)n->token_end].length;
					if (n->offset != off || n->length != (end_off >= off ? end_off - off : 0))
					{
						if (err) *err = "span/token mismatch at node " + std::to_string((long long)n->node_id);
						return -1;
					}
				}
			}
		}
		return 0;
	}

	static bool tree_node_active_at(const tree_node *n, long long t)
	{
		if (n->start_time == 0 && n->end_time == 0) return true;
		if (n->start_time != 0 && t < n->start_time) return false;
		if (n->end_time != 0 && t > n->end_time) return false;
		return true;
	}

	static bool tree_node_has_active_descendant(const tree_node *n, long long t)
	{
		std::vector<tree_node *> desc;
		size_t i;

		n->collect(desc);
		for (i = 1; i < desc.size(); ++i)
		{
			if (tree_node_active_at(desc[i], t)) return true;
		}
		return false;
	}

	//Clone src into out when src is active at t or has an active descendant.
	//Inactive containers on a path to an active descendant are kept and marked.
	static tree_node *tree_snapshot_add(Ctree &out, const tree_node *src, long long t, tree_node *parent)
	{
		bool active;
		tree_node *dst;
		size_t i;

		if (src == nullptr) return nullptr;
		active = tree_node_active_at(src, t);
		if (!active && !tree_node_has_active_descendant(src, t)) return nullptr;
		dst = (parent != nullptr) ? out.create_node(parent, src->kind, src->name, src->value)
			: out.create_root(src->kind, src->name, src->value);
		tree_node_copy_shallow(src, dst);
		if (!active) dst->set_attr("snapshot_container", "1");
		for (i = 0; i < src->sub_node_count(); ++i)
		{
			tree_snapshot_add(out, src->child(i), t, dst);
		}
		return dst;
	}

	int Ctree::snapshot_at(long long time_point, Ctree &out) const
	{
		tree_list::const_iterator it;

		out.clear();
		out.kind = this->kind;
		out.language = this->language;
		out.source_path = this->source_path;
		out.source_text = this->source_text;
		out.name = this->name;
		out.alias = this->alias;
		out.attrs = this->attrs;
		out.attrs["snapshot_time"] = std::to_string(time_point);
		for (it = this->list.begin(); it != this->list.end(); ++it)
		{
			tree_snapshot_add(out, *it, time_point, nullptr);
		}
		return 0;
	}

	tree_node *Ctree::clone_node(const tree_node *node)
	{
		tree_node *dst;
		size_t i;

		if (node == nullptr) return nullptr;
		dst = new tree_node();
		this->owned_nodes.insert(dst);
		tree_node_copy_shallow(node, dst);
		for (i = 0; i < node->sub_node_count(); ++i)
		{
			const tree_node *sc = node->child(i);
			tree_node *child;
			if (sc == nullptr) continue;
			child = this->clone_node(sc);
			if (child != nullptr) dst->add_sub_node(child);
		}
		return dst;
	}

	int Ctree::clone(Ctree &out) const
	{
		if (&out == this) return 0;
		out.clear();
		out.kind = this->kind;
		out.language = this->language;
		out.source_path = this->source_path;
		out.source_text = this->source_text;
		out.name = this->name;
		out.alias = this->alias;
		out.attrs = this->attrs;
		for (tree_list::const_iterator it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it != nullptr) out.add(out.clone_node(*it));
		}
		return 0;
	}

	int Ctree::merge(const Ctree &other, bool under_root)
	{
		tree_node *target = (under_root && !this->list.empty()) ? this->list.front() : nullptr;
		int added = 0;

		for (tree_list::const_iterator it = other.list.begin(); it != other.list.end(); ++it)
		{
			tree_node *n;
			if (*it == nullptr) continue;
			n = this->clone_node(*it);
			if (target != nullptr) target->add_sub_node(n);
			else this->add(n);
			++added;
		}
		(void)added;
		return 0;
	}

	//------------------------------ JSON writer ------------------------------

	std::string Ctree::to_json(bool pretty, bool include_source, bool include_tokens) const
	{
		std::ostringstream out;
		tree_list::const_iterator it;
		bool first = true;

		out << "{";
		if (pretty) out << "\n  ";
		tree_json_tree_meta(out, *this, pretty);
		if (include_source && !this->source_text.empty())
		{
			out << ",\"source\":\"";
			tree_json_escape(out, this->source_text);
			out << "\"";
		}
		if (include_tokens && !this->tokens.empty())
		{
			size_t ti;
			out << ",\"tokens\":[";
			for (ti = 0; ti < this->tokens.size(); ++ti)
			{
				const CtreeToken &t = this->tokens[ti];
				if (ti) out << ",";
				out << "{\"kind\":\""; tree_json_escape(out, ctree_token_kind_name(t.kind)); out << "\"";
				out << ",\"text\":\""; tree_json_escape(out, t.text); out << "\"";
				out << ",\"line\":" << t.line << ",\"col\":" << t.col;
				out << ",\"end_line\":" << t.end_line << ",\"end_col\":" << t.end_col;
				out << ",\"offset\":" << (unsigned long long)t.offset;
				out << ",\"length\":" << (unsigned long long)t.length << "}";
			}
			out << "]";
		}
		if (!this->diagnostics.empty())
		{
			size_t di;
			out << ",\"diagnostics\":[";
			for (di = 0; di < this->diagnostics.size(); ++di)
			{
				const CtreeDiagnostic &d = this->diagnostics[di];
				if (di) out << ",";
				out << "{\"severity\":\""; tree_json_escape(out, d.severity); out << "\"";
				out << ",\"code\":\""; tree_json_escape(out, d.code); out << "\"";
				out << ",\"message\":\""; tree_json_escape(out, d.message); out << "\"";
				out << ",\"line\":" << d.line << ",\"col\":" << d.col;
				out << ",\"offset\":" << (unsigned long long)d.offset;
				out << ",\"length\":" << (unsigned long long)d.length << "}";
			}
			out << "]";
		}
		out << ",\"roots\":[";
		for (it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it == nullptr) continue;
			if (!first) out << ",";
			first = false;
			if (pretty) out << "\n    ";
			tree_json_node(out, *it, pretty, 2);
		}
		if (pretty && !first) out << "\n  ";
		out << "]";
		if (pretty) out << "\n";
		out << "}";
		return out.str();
	}

	//------------------------------ JSON reader ------------------------------

	static std::string tree_jstr(const n_object_json::JsonValue &v, const char *key, const std::string &fallback = "")
	{
		const n_object_json::JsonValue *m = n_object_json::json_member(v, key);
		if (m != nullptr && m->type == n_object_json::JsonType::string_) return m->str;
		return fallback;
	}

	static long long tree_jint(const n_object_json::JsonValue &v, const char *key, long long fallback = 0)
	{
		const n_object_json::JsonValue *m = n_object_json::json_member(v, key);
		if (m == nullptr || m->type != n_object_json::JsonType::number_) return fallback;
		if (m->is_uint) return (long long)m->u;
		return (long long)m->num;
	}

	static double tree_jdouble(const n_object_json::JsonValue &v, const char *key, double fallback = 0)
	{
		const n_object_json::JsonValue *m = n_object_json::json_member(v, key);
		if (m == nullptr || m->type != n_object_json::JsonType::number_) return fallback;
		return m->num;
	}

	static void tree_read_attrs(const n_object_json::JsonValue &v, const char *key, std::map<std::string, std::string> &attrs)
	{
		const n_object_json::JsonValue *a = n_object_json::json_member(v, key);
		if (a == nullptr || a->type != n_object_json::JsonType::object_) return;
		for (size_t i = 0; i < a->obj.size(); ++i)
		{
			const n_object_json::JsonValue &val = a->obj[i].second;
			if (val.type == n_object_json::JsonType::string_) attrs[a->obj[i].first] = val.str;
			else if (val.type == n_object_json::JsonType::number_)
			{
				if (val.is_uint) attrs[a->obj[i].first] = std::to_string((unsigned long long)val.u);
				else attrs[a->obj[i].first] = std::to_string((long long)val.num);
			}
			else if (val.type == n_object_json::JsonType::bool_) attrs[a->obj[i].first] = val.b ? "true" : "false";
		}
	}

	static int tree_parse_node(const n_object_json::JsonValue &v, Ctree &out, tree_node *parent, int depth,
		size_t &node_count, std::string *err)
	{
		const n_object_json::JsonValue *kids;
		tree_node *n;
		size_t i;
		long long line;
		long long col;
		long long end_line;
		long long end_col;
		long long offset;
		long long length;

		if (v.type != n_object_json::JsonType::object_)
		{
			if (err) *err = "tree node is not an object";
			return -1;
		}
		if (depth > 4096)
		{
			if (err) *err = "tree JSON nesting exceeds 4096";
			return -1;
		}
		n = out.create_node(parent, tree_jstr(v, "kind", "Node"), tree_jstr(v, "name"), tree_jstr(v, "value"));
		n->type_name = tree_jstr(v, "type");
		n->uuid = tree_jstr(v, "uuid");
		n->role = tree_jstr(v, "role");
		n->token_begin = (int)tree_jint(v, "token_begin", -1);
		n->token_end = (int)tree_jint(v, "token_end", -1);
		n->object_uuid = tree_jstr(v, "object_uuid");
		line = tree_jint(v, "line", 0); n->line = (int)line;
		col = tree_jint(v, "col", 0); n->col = (int)col;
		end_line = tree_jint(v, "end_line", 0); n->end_line = (int)end_line;
		end_col = tree_jint(v, "end_col", 0); n->end_col = (int)end_col;
		offset = tree_jint(v, "offset", 0); n->offset = (offset > 0) ? (size_t)offset : 0;
		length = tree_jint(v, "length", 0); n->length = (length > 0) ? (size_t)length : 0;
		n->x = tree_jdouble(v, "x", 0);
		n->y = tree_jdouble(v, "y", 0);
		n->z = tree_jdouble(v, "z", 0);
		n->start_time = tree_jint(v, "start_time", 0);
		n->at_time = tree_jint(v, "at_time", 0);
		n->end_time = tree_jint(v, "end_time", 0);
		tree_read_attrs(v, "attrs", n->attrs);
		++node_count;
		kids = n_object_json::json_member(v, "children");
		if (kids != nullptr)
		{
			if (kids->type != n_object_json::JsonType::array_)
			{
				if (err) *err = "children is not an array";
				return -1;
			}
			for (i = 0; i < kids->arr.size(); ++i)
			{
				if (0 != tree_parse_node(kids->arr[i], out, n, depth + 1, node_count, err)) return -1;
			}
		}
		return 0;
	}

	static int tree_parse_legacy_json(const n_object_json::JsonValue &v, Ctree &out, std::string *err)
	{
		const n_object_json::JsonValue *nodes = n_object_json::json_member(v, "nodes");
		std::vector<tree_node *> built;
		std::string language;
		size_t i;

		if (nodes == nullptr || nodes->type != n_object_json::JsonType::array_)
		{
			if (err) *err = "legacy code_tree JSON has no nodes array";
			return -1;
		}
		out.kind = "CodeTree";
		language = tree_jstr(v, "language");
		out.language = language;
		out.name = "module";
		built.resize(nodes->arr.size(), nullptr);
		for (i = 0; i < nodes->arr.size(); ++i)
		{
			const n_object_json::JsonValue &nv = nodes->arr[i];
			tree_node *n;
			long long parent;
			if (nv.type != n_object_json::JsonType::object_) continue;
			parent = tree_jint(nv, "parent", -1);
			if (parent >= 1 && (size_t)parent < i && built[(size_t)parent] != nullptr)
			{
				n = out.create_node(built[(size_t)parent], tree_jstr(nv, "kind", "Node"),
					tree_jstr(nv, "name"), tree_jstr(nv, "value"));
			}
			else
			{
				n = out.create_root(tree_jstr(nv, "kind", "Node"), tree_jstr(nv, "name"), tree_jstr(nv, "value"));
			}
			n->type_name = tree_jstr(nv, "type");
			n->line = (int)tree_jint(nv, "line", 0);
			n->col = (int)tree_jint(nv, "col", 0);
			n->set_attr("path", tree_jstr(nv, "path"));
			built[i] = n;
		}
		if (built.empty())
		{
			if (err) *err = "legacy code_tree JSON has no objects";
			return -1;
		}
		return 0;
	}

	int Ctree::from_json(const std::string &json, std::string *err)
	{
		n_object_json::JsonValue root;
		std::string schema;
		size_t count = 0;

		if (err) err->clear();
		if (!n_object_json::json_parse(json, root))
		{
			if (err) *err = "invalid JSON";
			return -1;
		}
		if (root.type != n_object_json::JsonType::object_)
		{
			if (err) *err = "tree JSON root is not an object";
			return -1;
		}
		schema = tree_jstr(root, "schema");
		this->clear();
		if (schema == "code_tree/1" || (schema.empty() && n_object_json::json_member(root, "nodes") != nullptr))
		{
			return tree_parse_legacy_json(root, *this, err);
		}
		this->kind = tree_jstr(root, "kind", "Tree");
		this->name = tree_jstr(root, "name", "Tree");
		this->alias = tree_jstr(root, "alias", this->name);
		this->language = tree_jstr(root, "language");
		this->source_path = tree_jstr(root, "source_path");
		this->source_text = tree_jstr(root, "source");
		tree_read_attrs(root, "attrs", this->attrs);
		{
			const n_object_json::JsonValue *tv = n_object_json::json_member(root, "tokens");
			if (tv != nullptr && tv->type == n_object_json::JsonType::array_)
			{
				for (size_t ti = 0; ti < tv->arr.size(); ++ti)
				{
					const n_object_json::JsonValue &t = tv->arr[ti];
					CtreeToken tok;
					std::string k = tree_jstr(t, "kind", "identifier");
					for (int kk = 0; kk <= (int)CtreeTokenKind::eof; ++kk)
					{
						if (k == ctree_token_kind_name(kk)) { tok.kind = kk; break; }
					}
					tok.text = tree_jstr(t, "text");
					tok.line = (int)tree_jint(t, "line", 0);
					tok.col = (int)tree_jint(t, "col", 0);
					tok.end_line = (int)tree_jint(t, "end_line", tok.line);
					tok.end_col = (int)tree_jint(t, "end_col", tok.col);
					tok.offset = (size_t)tree_jint(t, "offset", 0);
					tok.length = (size_t)tree_jint(t, "length", 0);
					this->tokens.push_back(tok);
				}
			}
			const n_object_json::JsonValue *dv = n_object_json::json_member(root, "diagnostics");
			if (dv != nullptr && dv->type == n_object_json::JsonType::array_)
			{
				for (size_t di = 0; di < dv->arr.size(); ++di)
				{
					const n_object_json::JsonValue &d = dv->arr[di];
					CtreeDiagnostic diag;
					diag.severity = tree_jstr(d, "severity");
					diag.code = tree_jstr(d, "code");
					diag.message = tree_jstr(d, "message");
					diag.line = (int)tree_jint(d, "line", 0);
					diag.col = (int)tree_jint(d, "col", 0);
					diag.offset = (size_t)tree_jint(d, "offset", 0);
					diag.length = (size_t)tree_jint(d, "length", 0);
					this->diagnostics.push_back(diag);
				}
			}
			const n_object_json::JsonValue *roots = n_object_json::json_member(root, "roots");
			if (roots != nullptr)
			{
				if (roots->type != n_object_json::JsonType::array_)
				{
					if (err) *err = "roots is not an array";
					this->clear();
					return -1;
				}
				for (size_t i = 0; i < roots->arr.size(); ++i)
				{
					if (0 != tree_parse_node(roots->arr[i], *this, nullptr, 0, count, err))
					{
						this->clear();
						return -1;
					}
				}
			}
			else
			{
				const n_object_json::JsonValue *single = n_object_json::json_member(root, "root");
				if (single != nullptr)
				{
					if (0 != tree_parse_node(*single, *this, nullptr, 0, count, err))
					{
						this->clear();
						return -1;
					}
				}
			}
		}
		(void)count;
		return 0;
	}

	int Ctree::save_json(const std::string &path, bool pretty) const
	{
		std::ofstream out;

		if (path.empty()) return -1;
		out.open(path.c_str(), std::ios::binary | std::ios::trunc);
		if (!out.is_open()) return -1;
		out << this->to_json(pretty, false);
		out.close();
		return out ? 0 : -1;
	}

	int Ctree::load_json(const std::string &path, std::string *err)
	{
		std::ifstream in(path.c_str(), std::ios::binary);
		std::string text;
		char buf[4096];

		if (err) err->clear();
		if (!in.is_open())
		{
			if (err) *err = "cannot open tree JSON: " + path;
			return -1;
		}
		while (in.read(buf, sizeof(buf)) || in.gcount() > 0) text.append(buf, (size_t)in.gcount());
		in.close();
		return this->from_json(text, err);
	}

	std::string Ctree::to_legacy_json() const
	{
		std::vector<tree_node *> nodes = this->preorder();
		std::map<const tree_node *, int> node_index;
		std::ostringstream out;
		size_t i;

		for (i = 0; i < nodes.size(); ++i) node_index[nodes[i]] = (int)i;
		out << "{\"schema\":\"code_tree/1\",\"language\":\"";
		tree_json_escape(out, this->language);
		out << "\",\"nodes\":[";
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			if (i) out << ",";
			out << "{\"index\":" << (long long)i;
			out << ",\"kind\":\""; tree_json_escape(out, n->kind); out << "\"";
			out << ",\"name\":\""; tree_json_escape(out, n->name); out << "\"";
			out << ",\"type\":\""; tree_json_escape(out, n->type_name); out << "\"";
			out << ",\"value\":\""; tree_json_escape(out, n->value); out << "\"";
			out << ",\"path\":\""; tree_json_escape(out, this->path_of(n)); out << "\"";
			out << ",\"line\":" << n->line;
			out << ",\"col\":" << n->col;
			out << ",\"depth\":" << n->depth();
			out << ",\"parent\":";
			if (n->parent == nullptr)
			{
				out << -1;
			}
			else
			{
				std::map<const tree_node *, int>::const_iterator pit = node_index.find(n->parent);
				out << ((pit == node_index.end()) ? -1 : pit->second);
			}
			out << ",\"kids\":[";
			{
				bool first_kid = true;
				for (size_t k = 0; k < n->sub_node_count(); ++k)
				{
					tree_node *c = n->child(k);
					int ci = -1;
					if (c == nullptr) continue;
					{
						std::map<const tree_node *, int>::const_iterator cit = node_index.find(c);
						if (cit != node_index.end()) ci = cit->second;
					}
					if (ci < 0) continue;
					if (!first_kid) out << ",";
					first_kid = false;
					out << ci;
				}
			}
			out << "]}";
		}
		out << "]}";
		return out.str();
	}

	std::string Ctree::to_text() const
	{
		std::ostringstream out;
		tree_list::const_iterator it;

		out << "Tree kind=" << this->kind << " name=" << this->name;
		if (!this->language.empty()) out << " language=" << this->language;
		if (!this->source_path.empty()) out << " source=" << this->source_path;
		out << "\n";
		for (it = this->list.begin(); it != this->list.end(); ++it)
		{
			if (*it != nullptr) (*it)->print(out, 0);
		}
		return out.str();
	}

	std::string Ctree::to_dot() const
	{
		std::ostringstream out;
		std::vector<tree_node *> nodes = this->preorder();
		size_t i;

		out << "digraph tree {\n  rankdir=TB;\n";
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			std::string label = n->kind;
			if (!n->name.empty()) label += "\\n" + n->name;
			out << "  n" << (unsigned long long)(unsigned long long)n->node_id << " [label=\"";
			for (size_t k = 0; k < label.size(); ++k)
			{
				char c = label[k];
				if (c == '\\' && k + 1 < label.size() && label[k + 1] == 'n') { out << "\\n"; ++k; }
				else if (c == '"' || c == '\\') { out << '\\' << c; }
				else if (c == '\n') out << "\\n";
				else out << c;
			}
			out << "\"];\n";
		}
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *n = nodes[i];
			for (size_t k = 0; k < n->sub_node_count(); ++k)
			{
				tree_node *c = n->child(k);
				if (c != nullptr)
				{
					out << "  n" << (unsigned long long)n->node_id << " -> n" << (unsigned long long)c->node_id << ";\n";
				}
			}
		}
		out << "}\n";
		return out.str();
	}

	void Ctree::print(std::ostream &out) const
	{
		out << this->to_text();
	}

}

using namespace n_tree;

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
