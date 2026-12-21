#include "tree_knowledge.h"

#include <algorithm>
#include <ctype.h>
#include <sstream>
#include <stdlib.h>

namespace n_tree {

	namespace {

		static std::string tk_trim(const std::string &s)
		{
			size_t b = 0;
			size_t e = s.size();
			while (b < e && isspace((unsigned char)s[b])) ++b;
			while (e > b && isspace((unsigned char)s[e - 1])) --e;
			return s.substr(b, e - b);
		}

		static tree_node *tk_make(Ctree &out, tree_node *parent, const std::string &kind,
			const std::string &name, const std::string &value, const std::string &role)
		{
			tree_node *n = out.create_node(parent, kind, name, value);
			if (n != nullptr) n->role = role;
			return n;
		}

		static void tk_apply_spec(Ctree &out, tree_node *n, const CtreeSpecNode &sn)
		{
			if (n == nullptr) return;
			n->type_name = sn.kind;
			n->set_time(sn.start_time, sn.at_time, sn.end_time);
			n->set_space(sn.x, sn.y, sn.z);
			if (!sn.object_uuid.empty()) n->set_attr("object_uuid", sn.object_uuid);
			for (std::map<std::string, std::string>::const_iterator it = sn.attrs.begin();
				it != sn.attrs.end(); ++it) n->set_attr(it->first, it->second);
		}

	}

	Ctree_knowledge_builder::Ctree_knowledge_builder()
	{
		this->my_init();
	}

	Ctree_knowledge_builder::~Ctree_knowledge_builder()
	{
	}

	int Ctree_knowledge_builder::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_knowledge_builder";
		this->alias = "tree_knowledge";
		return 0;
	}

	int Ctree_knowledge_builder::build(Ctree &out, const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		std::string err;
		std::map<std::string, tree_node *> by_key;
		std::map<std::string, std::string> name_to_key;
		std::vector<tree_node *> nodes;
		tree_node *root;
		std::string root_kind = spec.kind.empty() ? "KnowledgeTree" : spec.kind;
		std::string root_name = !opt.root_name.empty() ? opt.root_name : (spec.name.empty() ? "knowledge" : spec.name);

		this->last_error.clear();
		if (ctree_spec_validate(spec, &err) != 0)
		{
			this->last_error = err;
			return -1;
		}
		out.clear();
		out.kind = root_kind;
		out.name = root_name;
		out.alias = "knowledge_tree";
		out.attrs = spec.attrs;
		if (!spec.domain.empty()) out.attrs["domain"] = spec.domain;
		root = out.create_root(root_kind, root_name, root_name);
		if (root == nullptr) return -1;
		for (std::map<std::string, std::string>::const_iterator it = spec.attrs.begin(); it != spec.attrs.end(); ++it)
			root->set_attr(it->first, it->second);
		if (!spec.domain.empty()) root->set_attr("domain", spec.domain);

		for (size_t i = 0; i < spec.nodes.size(); ++i)
		{
			const CtreeSpecNode &sn = spec.nodes[i];
			std::string key = sn.id.empty() ? sn.name : sn.id;
			tree_node *n = nullptr;
			//Parent resolution (id or name) is done against previously created nodes.
			tree_node *parent = root;
			if (!sn.parent.empty())
			{
				std::map<std::string, tree_node *>::const_iterator pit = by_key.find(sn.parent);
				if (pit != by_key.end()) parent = pit->second;
				else
				{
					std::map<std::string, std::string>::const_iterator nit = name_to_key.find(sn.parent);
					if (nit != name_to_key.end())
					{
						pit = by_key.find(nit->second);
						if (pit != by_key.end()) parent = pit->second;
					}
				}
			}
			n = tk_make(out, parent, sn.kind.empty() ? "KnowledgeNode" : sn.kind,
				sn.name.empty() ? key : sn.name, sn.value, "child");
			if (n == nullptr) return -1;
			tk_apply_spec(out, n, sn);
			by_key[key] = n;
			if (!sn.name.empty()) name_to_key[sn.name] = key;
			nodes.push_back(n);
		}
		out.attrs["node_count"] = std::to_string((unsigned long long)out.node_count());
		return 0;
	}

	int Ctree_knowledge_builder::build_from_outline(Ctree &out, const std::string &text,
		const CtreeBuildOptions &opt)
	{
		std::istringstream in(text);
		std::string line;
		struct Frame { int indent; tree_node *node; };
		std::vector<Frame> stack;
		tree_node *root;
		std::string root_name = opt.root_name.empty() ? "knowledge" : opt.root_name;
		int line_no = 0;

		this->last_error.clear();
		out.clear();
		out.kind = opt.kind.empty() ? "KnowledgeTree" : opt.kind;
		out.name = root_name;
		out.alias = "knowledge_tree";
		root = out.create_root(out.kind, root_name, root_name);
		if (root == nullptr) return -1;
		root->set_attr("format", "outline");
		stack.push_back(Frame{-1, root});
		while (std::getline(in, line))
		{
			int indent = 0;
			size_t p = 0;
			std::string content;
			std::string kind = "KnowledgeNode";
			std::string name;
			std::string value;

			++line_no;
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			while (p < line.size() && (line[p] == ' ' || line[p] == '\t'))
			{
				indent += (line[p] == '\t') ? 4 : 1;
				++p;
			}
			content = tk_trim(line.substr(p));
			if (content.empty()) continue;
			if (content == "---" || content == "***") continue;
			//Markdown heading: one or more '#'
			{
				size_t h = 0;
				while (h < content.size() && content[h] == '#') ++h;
				if (h > 0 && h <= 6 && (h == content.size() || content[h] == ' ' || content[h] == '\t'))
				{
					indent = (int)h - 1;
					content = tk_trim(content.substr(h));
					kind = "Heading";
				}
			}
			//Bullets / numbered lists
			if (kind == "KnowledgeNode")
			{
				if (content.size() >= 2 && (content[0] == '-' || content[0] == '*' || content[0] == '+') &&
					isspace((unsigned char)content[1]))
				{
					content = tk_trim(content.substr(2));
					kind = "Item";
				}
				else
				{
					size_t q = 0;
					while (q < content.size() && isdigit((unsigned char)content[q])) ++q;
					if (q > 0 && q + 1 < content.size() && (content[q] == '.' || content[q] == ')') &&
						isspace((unsigned char)content[q + 1]))
					{
						content = tk_trim(content.substr(q + 2));
						kind = "Item";
					}
				}
			}
			//[Kind] label
			if (!content.empty() && content[0] == '[')
			{
				size_t close = content.find(']');
				if (close != std::string::npos && close > 1)
				{
					std::string k = tk_trim(content.substr(1, close - 1));
					if (!k.empty())
					{
						kind = k;
						content = tk_trim(content.substr(close + 1));
					}
				}
			}
			//label: value / label = value (only when the delimiter has text after it)
			{
				size_t colon = content.find(':');
				size_t eq = content.find('=');
				size_t sep = std::string::npos;
				if (colon != std::string::npos && (eq == std::string::npos || colon < eq)) sep = colon;
				else if (eq != std::string::npos) sep = eq;
				if (sep != std::string::npos && sep > 0 && sep + 1 < content.size())
				{
					std::string after = tk_trim(content.substr(sep + 1));
					if (!after.empty() && content[sep] == ':' && after.size() < content.size())
					{
						//Avoid splitting URLs/times: require a space or no whitespace before colon? Keep simple:
						if (content.find("://") != std::string::npos) sep = std::string::npos;
					}
					if (sep != std::string::npos)
					{
						name = tk_trim(content.substr(0, sep));
						value = after;
					}
				}
			}
			if (name.empty()) name = content;
			if (name.empty()) name = "node";
			while (stack.size() > 1 && indent <= stack.back().indent) stack.pop_back();
			{
				tree_node *n = tk_make(out, stack.back().node, kind, name, value, "child");
				if (n == nullptr) return -1;
				n->line = line_no;
				n->col = indent + 1;
				n->set_attr("indent", std::to_string((long long)indent));
				if (kind == "Heading") n->set_attr("level", std::to_string((long long)(indent + 1)));
				stack.push_back(Frame{indent, n});
			}
		}
		out.attrs["format"] = "outline";
		out.attrs["lines"] = std::to_string((long long)line_no);
		out.attrs["node_count"] = std::to_string((unsigned long long)out.node_count());
		return 0;
	}

	int Ctree_knowledge_builder::build_from_paths(Ctree &out, const std::vector<std::string> &paths,
		const CtreeBuildOptions &opt)
	{
		std::map<std::string, tree_node *> by_path;
		tree_node *root;
		std::string root_name = opt.root_name.empty() ? "knowledge" : opt.root_name;

		this->last_error.clear();
		out.clear();
		out.kind = opt.kind.empty() ? "KnowledgeTree" : opt.kind;
		out.name = root_name;
		out.alias = "knowledge_tree";
		root = out.create_root(out.kind, root_name, root_name);
		if (root == nullptr) return -1;
		root->set_attr("format", "paths");
		by_path[""] = root;
		for (size_t pi = 0; pi < paths.size(); ++pi)
		{
			std::string path = paths[pi];
			std::string value;
			size_t eq = path.find('=');
			if (eq != std::string::npos)
			{
				value = tk_trim(path.substr(eq + 1));
				path = path.substr(0, eq);
			}
			path = tk_trim(path);
			while (!path.empty() && (path[0] == '/' || path[0] == '\\')) path.erase(0, 1);
			while (!path.empty() && (path[path.size() - 1] == '/' || path[path.size() - 1] == '\\'))
				path.erase(path.size() - 1);
			if (path.empty())
			{
				if (!value.empty()) root->set_attr("value", value);
				continue;
			}
			{
				std::string cur;
				size_t start = 0;
				while (start <= path.size())
				{
					size_t slash = path.find_first_of("/\\", start);
					std::string part = (slash == std::string::npos) ? path.substr(start) : path.substr(start, slash - start);
					if (!part.empty())
					{
						cur += (cur.empty() ? "" : "/") + part;
						if (by_path.count(cur) == 0)
						{
							size_t last = cur.find_last_of('/');
							std::string parent_path = (last == std::string::npos) ? std::string() : cur.substr(0, last);
							tree_node *parent = root;
							std::map<std::string, tree_node *>::const_iterator pit = by_path.find(parent_path);
							if (pit != by_path.end() && pit->second != nullptr) parent = pit->second;
							tree_node *n = tk_make(out, parent, "Topic", part, "", "child");
							if (n == nullptr) return -1;
							n->set_attr("path", cur);
							by_path[cur] = n;
						}
					}
					if (slash == std::string::npos) break;
					start = slash + 1;
				}
				if (!value.empty())
				{
					tree_node *leaf = by_path[path];
					leaf->value = value;
					leaf->set_attr("value", value);
				}
			}
		}
		{
			std::vector<tree_node *> all = out.preorder();
			for (size_t i = 0; i < all.size(); ++i)
			{
				if (all[i] == root) continue;
				if (all[i]->sub_node_count() > 0)
				{
					all[i]->kind = "Topic";
					all[i]->type_name = "topic";
				}
				else
				{
					all[i]->kind = "Leaf";
					all[i]->type_name = "leaf";
				}
			}
		}
		out.attrs["format"] = "paths";
		out.attrs["node_count"] = std::to_string((unsigned long long)out.node_count());
		return 0;
	}

}

using namespace n_tree;

#ifndef TREE_KNOWLEDGE_TEST
#define TREE_KNOWLEDGE_TEST 0//1
#endif

#if TREE_KNOWLEDGE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
