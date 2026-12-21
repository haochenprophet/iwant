#include "tree_spec.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <set>

namespace n_tree {

	const char *ctree_category_name(CtreeCategory category)
	{
		switch (category)
		{
		case CtreeCategory::file: return "FileTree";
		case CtreeCategory::source: return "SourceTree";
		case CtreeCategory::code: return "CodeTree";
		case CtreeCategory::knowledge: return "KnowledgeTree";
		case CtreeCategory::object: return "ObjectTree";
		case CtreeCategory::time: return "TimeTree";
		case CtreeCategory::power: return "PowerTree";
		case CtreeCategory::clock: return "ClockTree";
		case CtreeCategory::reset: return "ResetTree";
		case CtreeCategory::voltage: return "VoltageTree";
		case CtreeCategory::data: return "DataTree";
		case CtreeCategory::dependency: return "DependencyTree";
		case CtreeCategory::decision: return "DecisionTree";
		case CtreeCategory::custom: return "CustomTree";
		case CtreeCategory::generic:
		default: return "Tree";
		}
	}

	CtreeCategory ctree_category_from_name(const std::string &name)
	{
		std::string s = name;
		for (size_t i = 0; i < s.size(); ++i) s[i] = (char)tolower((unsigned char)s[i]);
		if (s == "file" || s == "filetree" || s == "file_tree") return CtreeCategory::file;
		if (s == "source" || s == "sourcetree" || s == "source_tree") return CtreeCategory::source;
		if (s == "code" || s == "codetree" || s == "code_tree") return CtreeCategory::code;
		if (s == "knowledge" || s == "knowledgetree" || s == "knowledge_tree") return CtreeCategory::knowledge;
		if (s == "object" || s == "objecttree" || s == "object_tree") return CtreeCategory::object;
		if (s == "time" || s == "timetree" || s == "time_tree" || s == "timeline") return CtreeCategory::time;
		if (s == "power" || s == "powertree" || s == "power_tree") return CtreeCategory::power;
		if (s == "clock" || s == "clocktree" || s == "clock_tree") return CtreeCategory::clock;
		if (s == "reset" || s == "resettree" || s == "reset_tree") return CtreeCategory::reset;
		if (s == "voltage" || s == "voltagetree" || s == "voltage_tree") return CtreeCategory::voltage;
		if (s == "data" || s == "datatree" || s == "data_tree") return CtreeCategory::data;
		if (s == "dependency" || s == "dependencytree" || s == "dependency_tree") return CtreeCategory::dependency;
		if (s == "decision" || s == "decisiontree" || s == "decision_tree") return CtreeCategory::decision;
		if (s == "custom" || s == "customtree" || s == "custom_tree") return CtreeCategory::custom;
		return CtreeCategory::generic;
	}


	const char *ctree_token_kind_name(int kind)
	{
		switch ((CtreeTokenKind)kind)
		{
		case CtreeTokenKind::identifier: return "identifier";
		case CtreeTokenKind::keyword: return "keyword";
		case CtreeTokenKind::number: return "number";
		case CtreeTokenKind::string: return "string";
		case CtreeTokenKind::operator_: return "operator";
		case CtreeTokenKind::punct: return "punct";
		case CtreeTokenKind::comment: return "comment";
		case CtreeTokenKind::newline: return "newline";
		case CtreeTokenKind::indent: return "indent";
		case CtreeTokenKind::dedent: return "dedent";
		case CtreeTokenKind::error: return "error";
		case CtreeTokenKind::eof: return "eof";
		default: return "?";
		}
	}

	static std::string spec_trim(const std::string &s)
	{
		size_t b = 0;
		size_t e = s.size();
		while (b < e && isspace((unsigned char)s[b])) ++b;
		while (e > b && isspace((unsigned char)s[e - 1])) --e;
		return s.substr(b, e - b);
	}

	//Tokenize one spec line, keeping key=value pairs together; quoted strings
	//may contain spaces and escapes. Returns false on an unterminated quote.
	static bool spec_split(const std::string &line, std::vector<std::string> &out)
	{
		size_t i = 0;

		out.clear();
		while (i < line.size())
		{
			while (i < line.size() && isspace((unsigned char)line[i])) ++i;
			if (i >= line.size()) break;
			std::string tok;
			while (i < line.size() && !isspace((unsigned char)line[i]))
			{
				char c = line[i++];
				if (c == '"')
				{
					bool closed = false;
					while (i < line.size())
					{
						char q = line[i++];
						if (q == '\\' && i < line.size())
						{
							char e = line[i++];
							if (e == 'n') tok += '\n';
							else if (e == 't') tok += '\t';
							else tok += e;
						}
						else if (q == '"') { closed = true; break; }
						else tok += q;
					}
					if (!closed) return false;
					continue;
				}
				if (c == '#') return true;//rest of line is a comment
				tok += c;
			}
			if (!tok.empty()) out.push_back(tok);
		}
		return true;
	}

	static bool spec_parse_ll(const std::string &v, long long &out)
	{
		char *end = nullptr;
		long long n;

		if (v.empty()) return false;
		n = strtoll(v.c_str(), &end, 10);
		if (end == v.c_str() || *end != '\0') return false;
		out = n;
		return true;
	}

	static bool spec_parse_double(const std::string &v, double &out)
	{
		char *end = nullptr;
		double n;

		if (v.empty()) return false;
		n = strtod(v.c_str(), &end);
		if (end == v.c_str() || *end != '\0') return false;
		out = n;
		return true;
	}

	int ctree_spec_parse_text(const std::string &text, CtreeSpec &out, std::string *err)
	{
		size_t pos = 0;
		int line_no = 0;
		bool header_seen = false;

		out = CtreeSpec();
		if (err) err->clear();
		while (pos <= text.size())
		{
			size_t nl = text.find('\n', pos);
			std::string line = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
			std::vector<std::string> toks;
			size_t i;

			++line_no;
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			line = spec_trim(line);
			if (!line.empty() && line[0] == '#') { if (nl == std::string::npos) break; pos = nl + 1; continue; }
			if (!line.empty())
			{
				if (!spec_split(line, toks))
				{
					if (err) *err = "unterminated quote at line " + std::to_string((long long)line_no);
					return -1;
				}
				if (!toks.empty())
				{
					std::string head = toks[0];
					if (!header_seen && (head == "tree" || head == "kind"))
					{
						if (toks.size() < 2)
						{
							if (err) *err = "tree header needs a kind at line " + std::to_string((long long)line_no);
							return -1;
						}
						out.kind = toks[1];
						if (toks.size() >= 3) out.name = toks[2];
						header_seen = true;
					}
					else if (head == "attr" || head == "root")
					{
						for (i = 1; i < toks.size(); ++i)
						{
							size_t eq = toks[i].find('=');
							if (eq == std::string::npos || eq == 0)
							{
								if (err) *err = "attr expects key=value at line " + std::to_string((long long)line_no);
								return -1;
							}
							out.attrs[toks[i].substr(0, eq)] = toks[i].substr(eq + 1);
						}
					}
					else if (head == "node")
					{
						CtreeSpecNode node;
						if (toks.size() < 2)
						{
							if (err) *err = "node needs an id at line " + std::to_string((long long)line_no);
							return -1;
						}
						node.id = toks[1];
						for (i = 2; i < toks.size(); ++i)
						{
							size_t eq = toks[i].find('=');
							std::string key;
							std::string val;
							if (eq == std::string::npos || eq == 0)
							{
								if (node.value.empty()) node.value = toks[i];
								else node.value += " " + toks[i];
								continue;
							}
							key = toks[i].substr(0, eq);
							val = toks[i].substr(eq + 1);
							if (key == "parent") node.parent = val;
							else if (key == "kind") node.kind = val;
							else if (key == "name") node.name = val;
							else if (key == "value") node.value = val;
							else if (key == "uuid" || key == "object_uuid") node.object_uuid = val;
							else if (key == "x") { if (!spec_parse_double(val, node.x)) node.attrs[key] = val; }
							else if (key == "y") { if (!spec_parse_double(val, node.y)) node.attrs[key] = val; }
							else if (key == "z") { if (!spec_parse_double(val, node.z)) node.attrs[key] = val; }
							else if (key == "start" || key == "start_time") { if (!spec_parse_ll(val, node.start_time)) node.attrs[key] = val; }
							else if (key == "at" || key == "at_time") { if (!spec_parse_ll(val, node.at_time)) node.attrs[key] = val; }
							else if (key == "end" || key == "end_time") { if (!spec_parse_ll(val, node.end_time)) node.attrs[key] = val; }
							else node.attrs[key] = val;
						}
						if (node.kind.empty()) node.kind = "Node";
						if (node.name.empty()) node.name = node.id;
						out.nodes.push_back(node);
					}
					else
					{
						if (err) *err = "unknown spec line: " + head + " at line " + std::to_string((long long)line_no);
						return -1;
					}
				}
			}
			if (nl == std::string::npos) break;
			pos = nl + 1;
		}
		if (out.kind.empty()) out.kind = "Tree";
		return ctree_spec_validate(out, err);
	}

	int ctree_spec_validate(const CtreeSpec &spec, std::string *err)
	{
		std::set<std::string> keys;
		std::map<std::string, std::string> parent_of;
		std::map<std::string, size_t> index_of;
		size_t i;

		if (err) err->clear();
		for (i = 0; i < spec.nodes.size(); ++i)
		{
			const CtreeSpecNode &n = spec.nodes[i];
			std::string key = n.id.empty() ? n.name : n.id;
			if (key.empty())
			{
				if (err) *err = "node without id/name at index " + std::to_string((long long)i);
				return -1;
			}
			if (keys.count(key))
			{
				if (err) *err = "duplicate node id: " + key;
				return -1;
			}
			keys.insert(key);
			parent_of[key] = n.parent;
			index_of[key] = i;
		}
		std::map<std::string, std::string> name_of;
		for (i = 0; i < spec.nodes.size(); ++i)
		{
			const CtreeSpecNode &n = spec.nodes[i];
			std::string key = n.id.empty() ? n.name : n.id;
			if (!n.name.empty()) name_of[n.name] = key;
		}
		//Resolve parent references (id or name) to canonical keys before cycle checks.
		std::map<std::string, std::string> canonical_parent;
		for (i = 0; i < spec.nodes.size(); ++i)
		{
			const CtreeSpecNode &n = spec.nodes[i];
			std::string key = n.id.empty() ? n.name : n.id;
			std::string parent = n.parent;
			if (!parent.empty() && !keys.count(parent))
			{
				std::map<std::string, std::string>::const_iterator it = name_of.find(parent);
				if (it != name_of.end()) parent = it->second;
				else
				{
					if (err) *err = "missing parent '" + n.parent + "' for node: " + key;
					return -1;
				}
			}
			if (parent == key)
			{
				if (err) *err = "node is its own parent: " + key;
				return -1;
			}
			canonical_parent[key] = parent;
		}
		for (i = 0; i < spec.nodes.size(); ++i)
		{
			const CtreeSpecNode &n = spec.nodes[i];
			std::string key = n.id.empty() ? n.name : n.id;
			std::set<std::string> seen;
			std::string cur = canonical_parent[key];
			while (!cur.empty())
			{
				if (seen.count(cur) || cur == key)
				{
					if (err) *err = "parent cycle at node: " + key;
					return -1;
				}
				seen.insert(cur);
				std::map<std::string, std::string>::const_iterator it = canonical_parent.find(cur);
				if (it == canonical_parent.end()) break;
				cur = it->second;
			}
		}
		return 0;
	}

}

using namespace n_tree;

using namespace n_tree;

#ifndef TREE_SPEC_TEST
#define TREE_SPEC_TEST 0//1
#endif

#if TREE_SPEC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
